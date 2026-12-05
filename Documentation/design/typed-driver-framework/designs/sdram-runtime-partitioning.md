# 片外 SDRAM 运行期动态切分规范（路径 B：固定 Flash Runtime + SD 卡动态加载）

> **文档状态**：终版权威设计规范（资深架构师评审定稿）  
> **对齐基线**：[PRODUCT-ARCHITECTURE.md](../PRODUCT-ARCHITECTURE.md)、[v2-requirements.md](../v2-requirements.md)、**[OS 多内存管理器设计规范（memory-manager.md）](memory-manager.md)**  
> **适用场景**：固定片内 Flash Runtime（NuttX + 强类型驱动框架）+ 片外大容量 FMC SDRAM（例如 32 MB `0xC0000000..0xC2000000`）+ 启动后从 SD 卡动态加载不确定体量的客户应用/托管运行期负载（如 NativeAOT 镜像与托管堆）。

---

## 1. 为什么选择路径 B（彻底否决编译期/DTB 静态硬切）

在“固定 Flash 固件 + SD 卡动态加载”产品形态中，片外 SDRAM 的占用体量**在编译固件和烧录 DTB 时根本无法预知**：
- 不同现场、不同客户从 SD 卡加载的镜像代码段、只读数据段与托管堆大小各不相同（可能是 4 MB、12 MB 或 20 MB），且可能随 SD 卡文件热更新而变化；
- 若将 SDRAM 静态切分写死在 `board.cs` 或 DTB `/memory-heaps` 中，每改一次 SD 卡应用体量就得重烧 DTB 或重编固件，彻底违背单固件多场景演进初衷；
- 若把整块片外 SDRAM 直接混并入 NuttX 主堆 `KRN_HEAP`，内核小对象、驱动控制块与动态加载区就会交叉分配、互相污染，既无法保证连续物理大块给动态加载器，也会拉慢片上 AXI 主堆延迟。

因此本框架确立 **路径 B 铁律**：
1. **表 1（DTB `/memory-windows`）只宣告物理存在**：`Stm32H7FmcSdram` 向 `/memory-windows` 贡献完整的 `FMC_SDRAM1` 物理窗口（例如 `0xC0000000`, `32 MB`），初始权限为 `OS_MEMORY_ACCESS_NONE`（由 MPU R0 背景守卫，防止硬件初始化前误访问引发总线挂死）；
2. **绝不自动混入 `KRN_HEAP`，也绝不由 `patch_onchip_heaps.py` 自动建堆**：`onchip_windows` 只覆盖片上 RAM，片外 SDRAM 启动期保持 0 堆占用；
3. **运行期按真实边界一次切分并移交剩余区**：Stage 10 FMC SDRAM 初始化就绪后刷新窗口策略为 `RW`，动态加载器从 SD 卡载入负载并确定精确分界 `split_addr`（向上按 Cache Line / 未来 MPU 粒度对齐）后，把剩余区间 `[split_addr, sdram_end)` 通过 **`os_dma_register_heap()`** 动态注册为独立堆 `sdram_heap`（`preference = 1`）。

---

## 2. 端到端启动与移交时序

```mermaid
sequenceDiagram
  participant Boot as os_platform_boot_late
  participant FMC as Stage 10 FMC SDRAM 驱动
  participant DMA as OS 多内存管理器 (dma.c)
  participant Loader as SD 卡动态加载器 / 应用入口

  Boot->>DMA: Step 1 memory_init: 挂载 KRN_HEAP(pref=0) + 验签挂载 g_os_onchip_heaps(pref=2)
  Note over DMA: 此时 FMC_SDRAM1 窗口存在但 access=NONE，无 sdram_heap
  Boot->>FMC: Stage 10 probe: 初始化 SDRAM 时序与 MPU R10 (WBWA 32B)
  FMC->>DMA: os_dma_update_window_policy(0xC0000000, 32MB, RW, WBWA, 32B)
  Note over DMA: 原地刷新表 1 策略，绝不隐式建堆，不返 OS_BUSY
  Boot->>Loader: Stage 50/60 或应用启动（SD 卡已挂载）
  Loader->>Loader: 从 SD 卡读取镜像并载入 [0xC0000000, split_addr)
  Loader->>DMA: os_dma_register_heap("sdram_heap", [split_addr, 0xC2000000), pref=1)
  Note over DMA: cfg.heap = KRN_HEAP（0 字节挤占 SDRAM）<br/>前段 [0xC0000000, split_addr) 100% 零触碰！
  Loader->>DMA: os_dma_alloc_from_heap("sdram_heap", ...) / 自动溢出 pref=0→1
```

### 2.1 完整参考实现代码

```c
#include <nuttx/typed/dma.h>
#include <nuttx/typed/platform.h>

#define SDRAM_BASE_ADDR   UINTPTR_C(0xC0000000)
#define SDRAM_TOTAL_BYTES ((size_t)(32u * 1024u * 1024u))

/* 最小移交对齐：至少 32 B（Cache Line）；如需后续接入 MPU 分区保护，可按
 * ARMv7-M MPU 2^N 区域/子区域粒度（如 4 KB / 64 KB / 1 MB）向上对齐。
 */
#define SDRAM_SPLIT_ALIGN ((size_t)4096u)

static uintptr_t align_up_ptr(uintptr_t v, size_t align)
{
  return (v + (uintptr_t)(align - 1u)) & ~(uintptr_t)(align - 1u);
}

/* Step A: Stage 10 FMC SDRAM 控制器与 MPU R10 就绪后调用（芯片驱动侧） */
os_result fmc_sdram_publish_window(void)
{
  return os_dma_update_window_policy(SDRAM_BASE_ADDR,
                                     SDRAM_TOTAL_BYTES,
                                     OS_MEMORY_ACCESS_RW,
                                     OS_CACHE_POLICY_WRITE_BACK,
                                     32u);
}

/* Step B: SD 卡动态加载器载入负载后，将剩余子区间移交 OS 建独立堆 */
os_result handoff_remaining_sdram_to_os(size_t payload_reserved_bytes,
                                        uint64_t sdram_master_mask)
{
  uintptr_t split_addr = align_up_ptr(SDRAM_BASE_ADDR + payload_reserved_bytes,
                                      SDRAM_SPLIT_ALIGN);
  uintptr_t sdram_end  = SDRAM_BASE_ADDR + SDRAM_TOTAL_BYTES;
  os_dma_heap_desc desc;

  if (split_addr >= sdram_end || (sdram_end - split_addr) < 4096u)
    {
      return os_typed_res(OS_NO_MEMORY, OS_DOMAIN_MEMORY, 0u, 0u);
    }

  memset(&desc, 0, sizeof(desc));
  desc.name         = "sdram_heap";
  desc.cpu_base     = split_addr;
  desc.dma_base     = split_addr;        /* 或传 0u 由窗口自动换算 */
  desc.size         = (size_t)(sdram_end - split_addr);
  /* 显式排除 ETH_DMA 与 BDMA，保持 D2_SRAM / D3_SRAM4 确定性路由 */
  desc.master_mask  = sdram_master_mask;
  desc.preference   = 1u;                /* Tier 1：位于 KRN_HEAP(0) 与片上专有堆(2)之间 */
  desc.use_krn_heap = false;

  return os_dma_register_heap(&desc);
}

/* Step C: 业务定向申请大帧缓冲 / 统一释放 / 可选卸载重载 */
os_result alloc_video_frame(uint8_t **out_cpu, uintptr_t *out_dma)
{
  return os_dma_alloc_from_heap("sdram_heap",
                                1024u * 1024u,
                                32u,
                                out_cpu,
                                out_dma);
}
```

---

## 3. 内核强制守护与安全契约

1. **硬件未就绪拦截**：若调用方在 Stage 10 `os_dma_update_window_policy(..., RW, ...)` 之前错误调用 `os_dma_register_heap()`，内核检查归属窗口无 `OS_MEMORY_ACCESS_RW` 权限，立即返回 **`OS_PERMISSION_DENIED`**；
2. **越界与重叠拦截**：`os_dma_register_heap()` 强制校验：
   - `[cpu_base, cpu_base + size)` 完整落在表 1 某条 `windows[]` 内（允许真子区间）；
   - `(desc->master_mask & ~win->master_mask) == 0ULL`（不允许夸大主控可达性）；
   - 与已注册全部堆不重名（忽略大小写）且 CPU 地址区间零重叠（否则返回 `OS_CONFIG_CONFLICT`）；
   - 严禁在中断上下文调用（`up_interrupt_context()` 返回 `OS_INVALID_CONTEXT`）；
3. **前段保留区 100% 零触碰**：
   - `mm_heap_s` 控制头通过 `cfg.heap = KRN_HEAP` 分配在片上主堆，`sdram_heap` 元数据不越界向低地址写入；
   - 每次分配经 `mm_memalign(heap, max(align, 32), ALIGN_UP(bytes, eff_align))` 严密按 32 B Cache Line 隔离，配合归零 + `clean()`，杜绝相邻 Cache Line 脏回写越过 `split_addr` 边界；
   - Host ASan 单测 `typed_dma_canary`（Test 14）对前段保留区全字节填入 `0xA5` 金丝雀，覆盖注册、大块分配、三级溢出回退、释放、卸载与重注册全周期，逐字节验证 100% 零污染；
4. **安全卸载与槽位复用**：需停止业务或重划 SDRAM 边界时，先归还全部从 `sdram_heap` 分配的缓冲再调用 `os_dma_unregister_heap("sdram_heap")`（只要存在任意活跃分配即返回 `OS_BUSY` 拒绝销毁），卸载成功后可立即用新的 `split_addr` 重新调用 `os_dma_register_heap()` 无缝复用槽位。

---

## 4. 前瞻性 MPU 隔离预留（Forward-Looking MPU Reservation）

当前阶段全片遵循 ADR-005 保持单区域 WBWA 32 B 配置（R10 覆盖整个 32 MB `FMC_SDRAM1`），**不为尚未落地的动态代码保护机制在内核提前堆砌无用代码（遵守 YAGNI 准则）**；但在地址对齐与架构接缝上已为未来 MPU 细粒度保护做好前瞻预留：

| 未来演进需求 | 物理布局规划（32 MB SDRAM 示例） | ARMv7-M MPU 与框架配合方式 |
| --- | --- | --- |
| **动态代码段 W^X（只读可执行）** | `[0xC0000000, code_end)`：RO + XN=0（WBWA） | 载入并执行 `I-Cache Invalidate` + `D-Cache Clean` 后，SoC 侧按 2^N 对齐边界拆分 MPU 区域并设只读可执行 |
| **托管数据/堆区 NX（不可执行）** | `[code_end, split_addr)`：RW + XN=1（WBWA） | 与代码区共享或独立 MPU 区域，防止数据区代码注入 |
| **越界隔离 Guard Page** | `[split_addr - 4 KB, split_addr)`：No-Access | 只需将传给 `os_dma_register_heap()` 的 `split_addr` 上移 4 KB 留空（并按 MPU 区域/子区域粒度对齐），无需改动任何 `dma.c` 契约 |
| **OS 独立 `sdram_heap`** | `[split_addr, 0xC2000000)`：RW + XN=1（WBWA） | `os_dma_register_heap()` 原生接收任意子区间；若未来拆分多窗口，直接调用 `os_dma_update_window_policy()` 原地刷新对应窗口权限与 Cache 策略 |

> **对齐建议**：动态加载器在选择 `split_addr` 时，优先按 **ARMv7-M MPU 子区域对齐粒度**（例如 32 MB 的 1/8 = 4 MB，或 1 MB / 64 KB 级对齐）向上取整；如此将来启用硬件 MPU 子区域禁用（SRD）或独立高编号覆盖区域时，软件架构与 `os_dma_register_heap()` 调用签名保持 **100% 零变更**。
