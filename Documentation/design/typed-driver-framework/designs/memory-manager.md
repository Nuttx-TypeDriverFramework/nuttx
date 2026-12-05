# OS 多内存管理器（Multi-Memory-Domain Manager）设计规范

> **文档状态**：终版权威设计规范（资深架构师评审定稿，可直接实施）  
> **对齐基线**：[PRODUCT-ARCHITECTURE.md](../PRODUCT-ARCHITECTURE.md)、[v2-requirements.md](../v2-requirements.md)（ADR-005 全可缓存内存 + 内核全托管 DMA）  
> **配套文档**：  
> - 片外 SDRAM 路径 B 运行期切分规范见 **[designs/sdram-runtime-partitioning.md](sdram-runtime-partitioning.md)**；  
> - STM32H7 24 槽统一 DMA/BDMA Provider 见 **[designs/bdma-memory.md](bdma-memory.md)**；  
> - 主要消费方见 [designs/eth.md](eth.md)、[designs/octospi.md](octospi.md)、[designs/adc.md](adc.md)。

---

## 1. 设计哲学：三层职责彻底正交 + Post-Link ELF 自动推导 + Delete-First

多核/多总线域 MCU（如 STM32H7 的 ITCM/DTCM、AXI SRAM、D2 SRAM、D3 SRAM4、FMC SDRAM、OCTOSPI XIP，或任意具备非均匀片上 RAM 的国产芯片）存在三类完全不同的内存事实：
1. **物理硬件地址地图**（DTB `/memory-windows`）：哪些地址存在、哪些 DMA 主控可达、权限与 Cache Line 策略是什么；
2. **片上空闲 RAM 净余量**（Post-Link ELF `SHF_ALLOC` 自动推导 → `g_os_onchip_heaps`）：链接器放完所有静态段（含任何无符号自定义段）和主堆 `KRN_HEAP` 之后，各片上 RW+DMA 可达窗口还剩哪些连续空闲区间；
3. **片外大容量 RAM 运行期动态划分**（路径 B `os_dma_register_heap()` / `os_dma_unregister_heap()`）：FMC SDRAM 等片外内存由启动后运行期加载器（如 SD 卡动态加载 NativeAOT/客户负载）确定精确边界后，把剩余子区间动态移交 OS 建独立堆。

```mermaid
flowchart TB
  subgraph Build["Host 构建 + Post-Link ELF 自动推导"]
    CS["CSConfig（board.cs + 衍生板）<br/>生成 board.dtb（纯 /memory-windows）<br/>+ onchip_heap_spec.json<br/>+ typed_firmware.c（含 g_os_onchip_heaps 占位）"]
    LD["链接器 ld（-Wl,-u,g_os_onchip_heaps）→ nuttx ELF"]
    PATCH["nuttx/tools/patch_onchip_heaps.py（POST_BUILD）<br/>1. 扫描全部 SHF_ALLOC 段 ∪ krn_heap_range<br/>2. 对全部 RW & DMA 可达片上窗口做精确区间减法<br/>3. 核验主板+衍生板 OSCFG_MEMORY_BUDGET<br/>4. 原位回填 v3 无名自适应 g_os_onchip_heaps（24 + capacity*40 B）+ IEEE CRC-32"]
    OUT["nuttx.hex / nuttx.bin / nuttx.elf"]
    CS --> LD --> PATCH --> OUT
  end

  subgraph Runtime["固件运行期：两张彻底正交的动态内存表（零硬编码静态上限与名字封顶）"]
    T1["表 1：g_windows（动态物理地址地图，来自 DTB /memory-windows，精确长度紧致字符串块）<br/>判别 buf 合格性 + CPU↔DMA 转换 + D-Cache 维护 + 原地策略热更新"]
    T2["表 2：g_dma_heaps_head（动态侵入式链表挂载多独立 mm_heap_s，dma_heap_slot 柔性数组 char name[]）<br/>• pref=0：axi_heap / KRN_HEAP（片上高速主力）<br/>• pref=1：sdram_heap（路径 B 运行期 os_dma_register_heap 移交子区间）<br/>• pref=2：os_dma_apply_onchip_heaps() 验签 v3 表并从 /memory-windows 派生堆名（三阶段 g_topology_updating 原子发布）"]
    T3["活跃映射：调用者持有 os_dma_mapping 值结构体 + g_active_mappings O(1) 活跃计数<br/>彻底消除静态映射/窗口/堆数组与 OS_CFG_MAX_DMA_* 宏"]
  end

  OUT --> Runtime
```

### 1.1 Delete-First 清理铁律（六项零包袱收敛）
1. **彻底删除 DTB `/memory-heaps` 节点与 `os_platform_memory_heaps()`**：资源树（`board.dtb`）回归 100% 纯净的硬件物理事实表 `/memory-windows`，彻底消灭“同一份片上 RAM 既在链接脚本被静态段占用、又在 DTB 里手填建堆地址”的双源漂移风险；
2. **彻底删除 `os_dma_heap_flags` 枚举与 `OS_DMA_HEAP_FLAG_DEFERRED`**：片上空闲堆由 Post-Link ELF 精确推导，片外 SDRAM 由运行期直接调 `os_dma_register_heap()` 挂载，再无“先在静态表占个 DEFERRED 坑再运行期激活”的冗余状态机；
3. **彻底删除 `OS_MEMORY_ACCESS_DMA_ALLOC`（位 `0x8`）**：`os_memory_access` 恢复纯粹，仅含 `NONE / READ / WRITE / RW / EXECUTE`，传入废弃 `0x8` 位直接拒收（`OS_INVALID_ARGUMENT`）；
4. **彻底消灭固定块静态 Bounce 池**：删除 `os_dma_bounce_pool`、`g_bounce_used_mask[]` 与 `g_stm32h7_axi_bounce[4096]`（立省 4 KB 常驻 `.bss`，彻底摆脱 512 B 单块上限与 8 块并发硬顶），不合格用户 `buf` 统一走多域独立堆动态 Bounce（`release` 自动 `os_dma_free`）；
5. **彻底消灭强制自定义链接器段**：不要求板包/SoC 为片上 DMA 池手写 `.d2_sram_bss` / `.sram4_bdma`；若某客户工程确实在链接脚本中放入了任意奇葩自定义 `SHF_ALLOC` 段（哪怕无符号、`SHT_NOBITS`），Post-Link 推导器照样自动扣减绝不踩踏；
6. **100% 芯片无关（Zero Chip Hardcoding）**：`patch_onchip_heaps.py` 与内核 `dma.c` 中不出现任何 STM32 / `D2_SRAM` / `D3_SRAM4` 字符串，完全依据 `onchip_windows` 的 `access`、`master_mask`、`cache_line_bytes` 属性驱动，适配任意国产/通用芯片（如 `A2_RAM` / `A3_RAM`）；
7. **零孤儿 `OS_CFG_MAX_DMA_*` 与零名字长度封顶（Wave 1 + Zero-Name-Cap v3 全动态化）**：`dma.c` 彻底消除 `OS_CFG_MAX_DMA_MAPPINGS`、`OS_CFG_MAX_DMA_WINDOWS`、`OS_CFG_MAX_DMA_HEAPS` 以及任何固定名字长度或片上表容量封顶——`g_windows` 按 DTB 窗口数与精确长度紧致字符串块从 `KRN_HEAP` 精确分配，`g_dma_heaps_head` 采用动态侵入式链表按需挂接无限堆节点（`dma_heap_slot` 末尾采用 C99 柔性数组 `char name[];` 按精确长度分配，绝无名字截断），`os_dma_mapping` 改为调用者持有的不透明值结构体（32-bit ARM 32 B / 64-bit Host 48 B，零全局静态映射池，仅维护 `g_active_mappings` O(1) 活跃计数），片上堆名直接由 `os_dma_apply_onchip_heaps()` 从 `/memory-windows` 资源树派生。

---

## 2. STM32H723 两张正交表实景（以实际链接产物为唯一事实源）

### 2.1 表 1：`windows[]`（全局物理地址地图，DTB `/memory-windows`）

| 窗口名 | 物理基址 | 容量 | `master_mask`（真实硬件可达性） | `access` 标记（纯硬件权限） | MPU / 初始 Cache |
| --- | --- | --- | --- | --- | --- |
| `FLASH` | `0x08000000` | 1 MB | `DMA1\|DMA2\|MDMA\|SDMMC1/2\|USB1` | `ReadExecute` | R2 WT 32B |
| `ITCM` / `DTCM` | `0x00000000` / `0x20000000` | 64 KB / 128 KB | `0`（仅 CPU，DMA 必走动态 Bounce） | `RWX` / `RW` | R1 / R4 NC |
| `AXI_SRAM` | `0x24000000` | 320 KB | `DMA1\|DMA2\|MDMA\|SDMMC1/2\|ETH\|USB1` | `ReadWrite` | R5 WBWA 32B |
| `D2_SRAM` | `0x30000000` | **32 KB**（连续 SRAM1+2） | `DMA1\|DMA2\|MDMA\|SDMMC2\|ETH\|USB1` | `ReadWrite` | R6 WBWA 32B |
| `D3_SRAM4` | `0x38000000` | **16 KB** | `BDMA\|MDMA` | `ReadWrite` | R7 WBWA 32B |
| `FMC_SDRAM1` | `0xC0000000` | 32 MB（`Stm32H7FmcSdram` 贡献） | `DMA1\|DMA2\|MDMA\|SDMMC1/2\|ETH\|USB1` | 初始 `NONE`（R0 守卫）；Stage 10 刷新为 `ReadWrite` | R10 WBWA 32B |
| `OCTOSPI1` / `OCTOSPI2` | `0x90000000` / `0x70000000` | 64 MB（`Stm32H7OspiFlash` 贡献） | `MDMA` | 初始 `NONE`（R0 守卫）；XIP 时热升 `RX` | R12 / R13 WT 32B |

### 2.2 表 2：`heaps[]`（多独立 NuttX `mm_heap_s`，三级优先级）

物理不连续的内存（片上 AXI vs 片外 SDRAM vs D2 SRAM vs D3 SRAM4）**严禁混并成单一堆**，各自作为独立 `struct mm_heap_s` 管理：

| 独立堆名 | 来源与地址区间 | `preference` | 堆 `master_mask` | 定位与职责 |
| --- | --- | --- | --- | --- |
| **`axi_heap`** (`KRN_HEAP`) | 绑定 NuttX 主堆 **`KRN_HEAP`**（仅管片上 AXI 剩余，不混入片外 SDRAM） | **`0`**（片上高速主力） | `DMA1\|DMA2\|MDMA\|SDMMC1/2\|USB1`（排除 `ETH_DMA` 与 `BDMA`） | 最低延迟优先服务 DMA1/2、SDMMC1/2、USB1 动态 Bounce 与短小缓冲 |
| **`sdram_heap`** | **路径 B 运行期动态挂载**：Stage 10 FMC SDRAM 就绪且 SD 卡动态负载确定占用 `[0xC0000000, split)` 后，调用 `os_dma_register_heap()` 移交 `[split, 0xC2000000)`，详见 [sdram-runtime-partitioning.md](sdram-runtime-partitioning.md) | **`1`**（片外大容量堆） | `DMA1\|DMA2\|MDMA\|SDMMC1/2\|USB1` | 承接 `axi_heap` 溢出回退及 `os_dma_alloc_from_heap("sdram_heap", ...)` 定向申请的大帧缓冲，0 触碰前段保留区 |
| **`D2_SRAM`** | **Post-Link `g_os_onchip_heaps` 自动推导**（无自定义段占坑时为 `0x30000000`, 32 KB；有自定义段占坑时自动扣减净剩余，`cfg.heap = KRN_HEAP`） | **`2`**（专有片上小堆） | `DMA1\|DMA2\|MDMA\|SDMMC2\|ETH\|USB1`（`ETH_DMA` 独占落此） | 100% 确定性承接 `ETH_DMA` 32B 描述符环与帧缓冲（~18.8 KB） |
| **`D3_SRAM4`** | **Post-Link `g_os_onchip_heaps` 自动推导**（`0x38000000`, 16 KB，`cfg.heap = KRN_HEAP`） | **`2`**（专有片上小堆） | `BDMA\|MDMA` | 100% 确定性承接 `BDMA`（`ADC3` 连续流环 + `ADC3`/`I2C4`/`SPI6` 动态 Bounce） |

> **`cfg.heap = KRN_HEAP` 的零挤占优势**：NuttX `struct mm_heap_s` 控制头约数百字节；通过 `mm_heap_config_s.heap = KRN_HEAP` 分配在主堆，`D2_SRAM`、`D3_SRAM4` 与 `sdram_heap` 本体 **0 字节被控制头挤占**。

---

## 3. 公开内核契约与 Post-Link 固定二进制 ABI（`<nuttx/typed/dma.h>`）

### 3.1 极简堆描述符与核心 API

```c
typedef enum os_memory_access
{
  OS_MEMORY_ACCESS_NONE    = 0u,
  OS_MEMORY_ACCESS_READ    = 1u << 0,
  OS_MEMORY_ACCESS_WRITE   = 1u << 1,
  OS_MEMORY_ACCESS_RW      = 3u,
  OS_MEMORY_ACCESS_EXECUTE = 1u << 2
} os_memory_access;

typedef struct os_dma_heap_desc
{
  const char *name;
  uintptr_t   cpu_base;
  uintptr_t   dma_base;
  size_t      size;
  uint64_t    master_mask;
  /* 0 = primary fast on-chip heap (KRN_HEAP),
   * 1 = large external RAM heap (sdram_heap),
   * 2 = dedicated small on-chip heap (post-link derived).
   * Selection: preference ASC -> popcount(master_mask) ASC -> size DESC.
   */
  uint8_t     preference;
  bool        use_krn_heap;
} os_dma_heap_desc;

/* Post-link 校验与原子挂载 + 运行期动态挂载/卸载（路径 B SDRAM 与片上堆逃生口） */
os_result os_dma_validate_onchip_heap_table(
    const os_onchip_heap_table_header *hdr);
os_result os_dma_apply_onchip_heaps(
    const os_onchip_heap_table_header *hdr);
os_result os_dma_register_heap(const os_dma_heap_desc *desc);
os_result os_dma_unregister_heap(const char *heap_name);

/* 多堆路由分配 / 按名定向分配 / 统一释放 / 观测 / 缓存行与只读拓扑视图 / 原地策略更新 */
const os_memory_topology *os_dma_get_memory_topology(void);
uint32_t  os_dma_cache_line_bytes(void);
os_result os_dma_alloc(uint8_t master_id, size_t bytes, size_t align,
                       uint8_t **out_cpu_addr, uintptr_t *out_dma_addr);
os_result os_dma_alloc_from_heap(const char *heap_name, size_t bytes, size_t align,
                                 uint8_t **out_cpu_addr, uintptr_t *out_dma_addr);
os_result os_dma_free(uint8_t *cpu_addr);
uint32_t  os_dma_heap_count(void);
os_result os_dma_get_heap_info(uint32_t index,
                               os_dma_heap_info *out,
                               char *name_buf,
                               size_t name_buf_size);
void      os_dma_reset_heaps(void);
os_result os_dma_update_window_policy(uintptr_t cpu_base, size_t size,
                                      uint8_t access, uint8_t cache_policy,
                                      uint16_t cache_line_bytes);
```

- **无 UAF 并发安全观测与只读拓扑视图**：
  - `os_dma_get_heap_info(index, out, name_buf, name_buf_size)` 采用调用方自备缓冲区 `name_buf` 拷贝堆名（`name_buf != NULL && name_buf_size > 0` 时保证 NUL 结尾，并将 `out->window_name` 指向 `name_buf`；省略时置 `NULL`），同时在 `out->name_len` 回填未截断真实字节长度，彻底消除锁外悬空指针与堆卸载后的 UAF 风险；
  - `os_dma_get_memory_topology()` 仅返回启动期固化的不可变物理窗口与 `cache_ops` 只读视图（`heaps = NULL`、`heap_count = 0`），动态独立堆统一通过 `os_dma_heap_count()` + `os_dma_get_heap_info()` 线程安全查询；
  - `os_dma_cache_line_bytes()` 返回当前已安装内存拓扑中全部可缓存窗口的最大 D-Cache 行宽（与编译期 `CONFIG_OS_DCACHE_LINE_BYTES` 对齐），供各外设族与驱动运行期零硬编码查询对齐边界。

### 3.2 Post-Link 原位回填表 v3 芯片自适应无名二进制 ABI（32/64 位零填充差异）

`typed_firmware.c` 在 `.rodata` 中发射按芯片片上窗口数精确缩放的 `g_os_onchip_heaps`（`header` 初始化为 `magic = 0x48454150`、`version = 3`、`capacity = N`、`count = 0`、`crc32 = 0`、紧随无名 `entries[N]`，总长 `24 + capacity * 40` 字节；STM32H723ZG 上 `capacity = 8` 时 `g_os_onchip_heaps` 仅占 **344 B**，彻底消除定长名字数组与容量封顶宏），由链接选项 `-Wl,-u,g_os_onchip_heaps` 强制保留：

```c
#define OS_ONCHIP_HEAP_TABLE_MAGIC   UINT32_C(0x48454150) /* "HEAP" */
#define OS_ONCHIP_HEAP_TABLE_VERSION UINT32_C(3)

typedef struct os_onchip_heap_entry
{
  uint64_t cpu_base;    /* offset  0.. 7 (8 B) */
  uint64_t dma_base;    /* offset  8..15 (8 B) */
  uint64_t size;        /* offset 16..23 (8 B) */
  uint64_t master_mask; /* offset 24..31 (8 B) */
  uint8_t  preference;  /* offset 32     (1 B) */
  uint8_t  reserved[7]; /* offset 33..39 (7 B) */
} os_onchip_heap_entry;

_Static_assert(sizeof(os_onchip_heap_entry) == 40u,
               "os_onchip_heap_entry ABI size mismatch");

typedef struct os_onchip_heap_table_header
{
  uint32_t magic;       /* offset  0.. 3 (4 B) */
  uint32_t version;     /* offset  4.. 7 (4 B) */
  uint32_t crc32;       /* offset  8..11 (4 B) CRC-32 over [12 .. 24 + capacity*40 - 1] */
  uint32_t capacity;    /* offset 12..15 (4 B) CSConfig 按当前芯片窗口精确生成的容量 */
  uint32_t count;       /* offset 16..19 (4 B) */
  uint32_t reserved;    /* offset 20..23 (4 B) 保证 entries[] 8 字节对齐 */
} os_onchip_heap_table_header;

_Static_assert(sizeof(os_onchip_heap_table_header) == 24u,
               "os_onchip_heap_table_header ABI size mismatch");

static inline const os_onchip_heap_entry *
os_onchip_heap_table_entries(const os_onchip_heap_table_header *hdr);
```

- **强完整性校验（`os_dma_validate_onchip_heap_table()`）**：
  - 校验 `magic == 0x48454150`、`version == 3`、`capacity >= 1`（仅受 `SIZE_MAX` 乘法防溢出保护，无任何硬编码容量上限）、`count <= capacity`、`reserved == 0`；
  - 对偏移 `[12 .. 24 + capacity * 40 - 1]` 共 `12 + capacity * 40` 字节计算标准 IEEE 802.3 CRC-32（多项式 `0xEDB88320u`，与 Python `zlib.crc32(payload[12:]) & 0xFFFFFFFF` 逐位一致），任何未执行 post-build 回填（`crc32 == 0`）或 Flash 篡改立刻返回 `OS_CONFIG_CONFLICT`；
  - 逐项校验 `cpu_base != 0`、`size >= 64`、`master_mask != 0`、`reserved[0..6] == 0`、地址无溢出且所有条目区间互不重叠。
- **资源树派生堆名与三阶段原子发布（`os_dma_apply_onchip_heaps()`）**：
  - **Phase 1（持 `g_dma_lock`）**：校验拓扑已就绪且 `g_topology_updating == false`，置 `g_topology_updating = true` 锁定窗口与堆拓扑快照；
  - **Phase 2（释锁执行）**：对每条无名 v3 切片定位其所属 `/memory-windows` 资源树窗口并按窗口内碎片顺序直接派生精确堆名（首段 `<window>`，后续切分段 `<window>_<frag_idx>`），按精确字符串长度分配带 C99 柔性数组 `char name[];` 的未发布 `dma_heap_slot` 并初始化独立 `mm_heap_s` 后端；任一条失败立即完整回滚销毁已建后端，零半吊子状态；
  - **Phase 3（重获 `g_dma_lock`）**：一次性把全部就绪节点原子挂入 `g_dma_heaps_head`、同步刷新描述符快照数组并清除 `g_topology_updating = false`。

### 3.3 调用者持有 `os_dma_mapping` 与全动态无封顶元数据

- **`os_dma_mapping` 值结构体（零全局静态映射表）**：由调用者在栈或 `os_dma_stream` 中内联持有（32 位 ARM 上仅 32 B / 64 位 Host 48 B），`dma.c` 仅以 `g_active_mappings` O(1) 计数追踪活跃映射数，不再存在 `OS_CFG_MAX_DMA_MAPPINGS` 硬顶；
- **动态窗口表 `g_windows`（精确长度紧致字符串块）与侵入式堆链表 `g_dma_heaps_head`（C99 柔性数组）**：`os_dma_set_memory_topology()` 按 DTB 窗口数及各窗口名精确字节总和单次从 `KRN_HEAP` 分配 `g_windows` + 紧致 NUL 字符串块，`os_dma_register_heap()` 与 `os_dma_apply_onchip_heaps()` 按需分配末尾携带 `char name[];` 柔性数组的 `dma_heap_slot` 并挂入侵入式链表 `g_dma_heaps_head`（同架构范式亦应用于 `block_automount_slot` 的 `char fstype[];`），彻底消灭 `OS_CFG_MAX_DMA_WINDOWS`、`OS_CFG_MAX_DMA_HEAPS` 以及所有人为名字长度封顶。

---

## 4. Post-Link ELF `SHF_ALLOC` 推导器与 CMake 集成

### 4.1 推导规范 JSON（`onchip_heap_spec.json`）

由 CSConfig 在生成目录发射，并被 `nuttx/cmake/nuttx_module_native.cmake` 列为 `_required` 与 `CMAKE_CONFIGURE_DEPENDS`：

```json
{
  "version": 1,
  "krn_heap_range": { "cpu_base": 603979776, "size": 327680 },
  "onchip_windows": [
    {
      "name": "D2_SRAM",
      "cpu_base": 805306368,
      "dma_base": 805306368,
      "size": 32768,
      "master_mask": 940,
      "access": 3,
      "cache_line_bytes": 32
    }
  ],
  "manual_heap_windows": [],
  "board_budgets": [
    {
      "board": "ics-stm32h723zg",
      "budgets": [
        { "owner": "eth0", "master_id": 8, "bytes": 18816, "align_bytes": 32, "purpose": "ETH DMA descriptors & rings" }
      ]
    }
  ]
}
```

### 4.2 精确推导与安全回填流水线（`nuttx/tools/patch_onchip_heaps.py`）

纯 Python 3 标准库实现（零第三方依赖），同时支持 **ELF32 / ELF64 小端**，挂接在 `nuttx` 目标的 `POST_BUILD` 阶段（严格早于 `nuttx_generate_outputs` 生成 `nuttx.hex` / `nuttx.bin` / `nuttx.elf`）：

1. **收集真实占用区间**：扫描 ELF Section Header Table 中**全部 `sh_flags & SHF_ALLOC (0x2)` 且 `sh_size > 0` 的段**（无论段名、无论 `SHT_PROGBITS` 或 `SHT_NOBITS`），与 `krn_heap_range` 合并规范化为互不相交的 `occupied` 区间集；
2. **芯片无关窗口精确减法**：遍历 `onchip_windows`，跳过非 RW（`(access & 3) != 3`）、纯 CPU（`master_mask == 0`）或列在 `manual_heap_windows`（忽略大小写）中的窗口；执行 `[cpu_base, cpu_base + size) - occupied`；
3. **Cache Line 向内对齐与碎片过滤**：每段空闲子区间按 `eff_align = max(32, cache_line_bytes)` 向内对齐（`align_up` 起点、`align_down` 终点），丢弃 `< 512 B` 的碎片；`dma_base` 按相对偏移精确平移，`preference = 2`（日志展示名与运行期 `os_dma_apply_onchip_heaps()` 规则一致：单段为 `<window>`，切分多段为 `<window>_<frag_idx>`，二进制 v3 条目本身不冗余存储字符串）；总条数超过目标符号声明的 `capacity` 立即报错；
4. **Post-Link 全板预算守门（`OSCFG_MEMORY_BUDGET`）**：对 `board_budgets` 中每一块板（主板 + 全部衍生板），在推导出的净剩余片上堆集合上按 `popcount(master_mask) ASC -> size DESC -> index ASC` 逐条扣减 `ALIGN_UP(bytes, max(32, align)) + 32`（跳过已由 `manual_heap_windows` 显式接管的窗口预算），任一板超容即报 `OSCFG_MEMORY_BUDGET` 并以非零码阻断构建，ELF 保持未改动；
5. **多重防护原位回填**：在 `.symtab` 定位 `g_os_onchip_heaps`，读取原内容前 24 字节校验 `magic == 0x48454150`、`version == 3`、`capacity >= 1`、`reserved == 0`、`st_size == 24 + capacity * 40`、所在段为 `SHT_PROGBITS` 且文件偏移未越界，防止任何误写；打包 `24 + capacity * 40` 字节与 IEEE CRC-32（覆盖 `[12 .. 24 + capacity * 40 - 1]`）回填 ELF 并打印一行清晰摘要。

### 4.3 双逃生口设计（编译期 Opt-Out + 运行期接管）

当个别应用或驱动需要自行裸管某块片上 RAM（例如在 `D3_SRAM4` 前端划出专有硬件邮箱或自管零拷贝池）时，提供两层优雅逃生口：
- **编译期逃生口**：在 `board.cs` 声明 `ManualHeapWindows`（发射至 `onchip_heap_spec.json` 的 `manual_heap_windows`），Post-Link 推导器直接跳过该窗口不自动建堆；
- **运行期逃生口**：固件保持默认自动建堆，待业务需要接管时（在无活跃分配的前提下）调用 `os_dma_unregister_heap("D3_SRAM4")` 卸载自动堆，随后可按需对保留区之外的剩余子区间调用 `os_dma_register_heap(&custom_subheap)` 重新挂回 OS。

---

## 5. 核心工程机制与安全铁律

### 5.1 32B Cache-Line 严密隔离原理（避开前后 `mm_allocnode_s`）

```text
Cache Line N-1 (32B)            Cache Line N .. N+K-1 (独占载荷区)           Cache Line N+K (32B)
┌──────────────────────┬──────┬───────────────────────────────────────────┬──────────────────────┐
│ ... | mm_allocnode_s │ (对齐)│ p (eff_align 对齐) ... p + aligned_bytes  │ next mm_allocnode_s  │
└──────────────────────┴──────┴───────────────────────────────────────────┴──────────────────────┘
       ▲ 不被触碰                     ▲ 100% 独占完整 32B Cache Line                 ▲ 不被触碰
```

- 统一配方：`eff_align = max(align, win->cache_line_bytes)`、`aligned_bytes = ALIGN_UP(bytes, eff_align)` → `mm_memalign(heap, eff_align, aligned_bytes)` → `memset(p, 0, aligned_bytes)` → WBWA 窗口立即执行 TX 刷出（优先调用 `cache_ops->clean(p, aligned_bytes)`；若平台仅提供合并原语即 `cache_ops->clean == NULL` 且 `cache_ops->clean_invalidate != NULL`，自动回退至 `cache_ops->clean_invalidate`——该回退策略统一覆盖 `os_dma_alloc`、`os_dma_prepare_tx`、`os_dma_prepare_fixed_byte` 及全部 WBWA TX 路径）；
- `os_dma_alloc` 与 `os_dma_alloc_from_heap` 严格共用同一配方；`os_dma_free(p)` 按 `[cpu_base, cpu_base + size)` 定位归属堆归还。

### 5.2 三级路由优先级算法（`preference` → `popcount` → `size`）
- `preference = 0`：片上高速主力堆（`axi_heap` / `KRN_HEAP`）；
- `preference = 1`：片外大容量独立堆（路径 B 运行期移交的 `sdram_heap`）；
- `preference = 2`：Post-Link 推导的专有片上小堆（`D2_SRAM` / `D3_SRAM4` 等）；
- `axi_heap` 与 `sdram_heap` 的 `master_mask` 显式排除 `ETH_DMA` 与 `BDMA`，确保 `ETH_DMA → D2_SRAM`、`BDMA → D3_SRAM4` 100% 确定性直达，常规 `DMA1/2/SDMMC/USB` 优先 `axi_heap`、不足时溢出 `sdram_heap`。

### 5.3 中断上下文防护、锁序与原地窗口热更新
- **ISR 防护红线**：`os_dma_register_heap()`、`os_dma_unregister_heap()`、`os_dma_alloc()`、`os_dma_alloc_from_heap()`、`os_dma_free()` 及进入动态 Bounce 的 `os_dma_prepare_tx/rx()` 均在入口检查 `up_interrupt_context()`，中断态立即返回 `OS_INVALID_CONTEXT`；
- **严禁持自旋锁调堆函数**：`dma.c` 在定位元数据或递增 `active_ops` 后必须先释放 `g_dma_lock` 再调用 `mm_*` 接口，杜绝自旋锁内睡眠死锁；
- **原地窗口热更新（`os_dma_update_window_policy`）**：Stage 10 FMC SDRAM 就绪或 OCTOSPI 进/出 XIP 更新 MPU 策略时，仅在 `g_dma_lock` 下原地刷新匹配窗口及旗下已挂载堆的 `access` / `cache_policy` / `cache_line_bytes`——不替换拓扑指针、永不返回 `OS_BUSY`、绝不隐式建堆；实况窗口未具备 `RW` 权限时 `os_dma_register_heap()` 返回 `OS_PERMISSION_DENIED`。

---

## 6. 全外设族统一对接矩阵

| 外设族 | 主控 `master_id` | 常驻/会话环分配路径 | 应用 `buf` 合格（零拷贝） | 应用 `buf` 不合格（动态 Bounce 堆） | 特殊协同 |
| --- | --- | --- | --- | --- | --- |
| **UART** (`OS_FAMILY_UART`) | `DMA1/2` (`2/3`) | 静态池（AXI 32B 循环环） | AXI / D2 / SDRAM | `axi_heap` (`pref=0`) → `sdram_heap` (`pref=1`) | DTCM 栈缓冲自动中转 |
| **SPI** (`OS_FAMILY_SPI`) | `DMA1/2` / `BDMA` (`SPI6`) | — | 对应域可达 + 32B 对齐 | `SPI1..5` → `axi_heap`/`sdram_heap`；`SPI6` → `D3_SRAM4` | 定值填充字节同走动态分配 |
| **I2C** (`OS_FAMILY_I2C`) | `DMA1/2` / `BDMA` (`I2C4`) | — | 对应域可达 + 32B 对齐 | `I2C1..3,5` → `axi_heap`/`sdram_heap`；`I2C4` → `D3_SRAM4` | `<16 B` 仍走 `step_irq` 快径 |
| **SDMMC** (`OS_FAMILY_BLOCK`) | `SDMMC1/2_IDMA` (`6/7`) | 族层扇区对齐缓冲 | AXI / SDRAM（SDMMC2 含 D2） | `axi_heap` (`pref=0`) → `sdram_heap` (`pref=1`) | 零 DTCM 崩溃风险 |
| **USB** (`OS_FAMILY_USB_*`) | `USB1_DMA` (`9`) | 固件端点静态池（AXI 32B） | AXI / D2 / SDRAM | `axi_heap` (`pref=0`) → `sdram_heap` (`pref=1`) | 32 KB MSC Ping-Pong 零拷贝 |
| **ADC / STREAM** (`13/14`) | `DMA1/2` (`ADC1/2`) / `BDMA` (`ADC3`) | `ADC1/2` 走静态池；**`ADC3` 走 `os_dma_alloc(BDMA)`** | `ADC1/2`: AXI/D2/SDRAM；`ADC3`: `D3_SRAM4` | `ADC1/2` → `axi_heap`/`sdram_heap`；**`ADC3` → `D3_SRAM4`** | 关流 `os_dma_free` 归还 D3 |
| **ETH** (`OS_FAMILY_ETH`) | `ETH_DMA` (`8`) | **`ifup` 调 `os_dma_alloc(ETH_DMA)` → `D2_SRAM`** | 32B 描述符与帧环 | `D2_SRAM`（`pref=2`，确定性独占） | `ifdown` 调 `os_dma_free` 归还 |
| **OCTOSPI1/2** (`OS_FAMILY_MTD`) | `MDMA` (`5`) | — | XIP 期 `0x90000000` / `0x70000000` 只读直访 | — | 进/出 XIP 调 `os_dma_update_window_policy`（R12/R13） |
| **路径 B 动态负载 / 大帧缓冲** | 任意 | **`os_dma_alloc_from_heap("sdram_heap", ...)`** | SDRAM 运行期移交子区间 | — | 前段动态负载保留区 0 触碰，见 [sdram-runtime-partitioning.md](sdram-runtime-partitioning.md) |

---

## 7. 终版六项拍板决策（Locked Decisions）

1. **DTB 回归纯净表 1 `/memory-windows`**：彻底删除 `/memory-heaps`、`os_dma_heap_flags`、`OS_DMA_HEAP_FLAG_DEFERRED` 与 `os_platform_memory_heaps()`，资源树只描述硬件物理拓扑。
2. **片上空闲 RAM 100% 由 Post-Link ELF `SHF_ALLOC` 精确推导**：`patch_onchip_heaps.py` 在链接后、`.hex`/`.bin` 生成前自动扣减全部 `SHF_ALLOC` 段与 `krn_heap_range`，经 **v3** 芯片自适应无名 `os_onchip_heap_table_header`（`24 + capacity * 40 B` + IEEE CRC-32；STM32H723ZG 上仅 344 B）原位回填 `g_os_onchip_heaps`，内核启动经 `os_dma_apply_onchip_heaps()` 验签、直接从 `/memory-windows` 资源树派生 `<window>` / `<window>_<frag_idx>` 堆名并以三阶段 `g_topology_updating` 原子发布到侵入式链表 `g_dma_heaps_head`（`dma_heap_slot` 使用 `char name[];` 柔性数组），全过程 100% 芯片无关、零硬编码静态上限且零名字长度封顶。
3. **Post-Link 全板预算守门**：`patch_onchip_heaps.py` 直接基于链接后真实净剩余容量校验主板与全部衍生板的 `board_budgets`，超容立即报 `OSCFG_MEMORY_BUDGET` 阻断构建。
4. **双逃生口机制**：支持编译期 `ManualHeapWindows`（跳过自动建堆）与运行期 `os_dma_unregister_heap()` + `os_dma_register_heap()` 接管/重划。
5. **片外 SDRAM 严格采用路径 B 运行期动态切分**：不在 `board.cs`/DTB 中硬编码 SDRAM 切分，也不混入 `KRN_HEAP`；Stage 10 FMC SDRAM 就绪后先刷新窗口策略为 `RW`，待 SD 卡动态负载确定运行期占用边界后再由 `os_dma_register_heap()` 移交剩余子区间（详见 [sdram-runtime-partitioning.md](sdram-runtime-partitioning.md)）。
6. **三级路由 + 32B Cache-Line 隔离 + ISR 防护**：`0 = axi_heap (KRN_HEAP)`、`1 = sdram_heap`、`2 = Post-Link 片上专有堆`，全路径遵循 `mm_memalign` 32B 隔离、锁外调堆与中断态拒绝红线。
