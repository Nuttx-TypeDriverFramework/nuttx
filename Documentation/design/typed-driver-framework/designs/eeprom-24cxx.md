# 芯片无关 `24Cxx` I2C EEPROM 强类型驱动设计规范（`Memory.at24cxx`）

> **文档状态**：**DESIGN SPEC v2（Gate A Round 1 双独立审计员全部问题 100% 闭环，待 Round 2 签收）**  
> **对齐基线**：[PRODUCT-ARCHITECTURE.md](../PRODUCT-ARCHITECTURE.md)、[v2-requirements.md](../v2-requirements.md)（DEC-1..17 & ADR-005）、[nuttx/AGENTS.md](../../../../AGENTS.md)、[designs/i2c.md](i2c.md)（`OS_FAMILY_I2C = 3u`）、[designs/devicetree-dsl-v3.md](devicetree-dsl-v3.md)（`II2cDeviceNode` & `I2c.Devices`）  
> **覆盖目标**：**全系列工业标准 `24Cxx` I2C EEPROM（`AT24C01`..`AT24C512`、`AT24C1024` 及上海贝岭 `BL24C16F`）**；首个真板落地目标为 **`ics-stm32h743xi` 板载 `U10 BL24C16F`（2 KB，`I2C4` `PD12/PD13` @ 400 kHz，`WP = GND`）**。  
> **核心架构裁决**：
> - **零新内核外设族**：直接复用既有 **`OS_FAMILY_MTD = 4u`**（`<nuttx/typed/mtd.h>`，仅增 1 个语义能力位 `OS_MTD_CAP_NO_ERASE = 1u << 1`；`nuttx/drivers/typed/mtd/mtd.c` 与 `boot.c` **0 行改动**），开箱即用 `mtd_test -d eeprom` 与 `OS_ALIAS_EEPROM`；
> - **100% 芯片无关树外独立器件包**：新建厂商中立类别包 **`modules/Memory/`**（模块规范 ID **`Memory.at24cxx`**），仅依赖 `<nuttx/typed/{mtd,backend/mtd,i2c,gpio,driver,platform,types}.h>`，**零 `ST.` / `stm32` / `HAL_` / `LL_` 引用**；
> - **第一性原理统一寻址与总线级防呆**：由 `(total_bytes, addr_bytes)` 数学推导 `block_bytes` 与 `addr_count`（`1/2/4/8`），消灭冗余字段；Host `Validate()` + `II2cBus.ValidateSlaveRange()` + `I2cFamily.ValidateBoard()` 实现 `0x50..0x57` 独占声明、单次速率校验、跨节点总线会话总和校验（`sum(RequiredI2cSessions) <= bus.MaxSessions`）；
> - **零栈爆炸、零热路径堆分配与跨操作状态自愈**：预开 `addr_count` 个 `os_i2c` 句柄（I/O 热路径 0 堆分配、0 时钟/IRQ 抖动），258 B 页写缓冲常驻 `drv_priv`（`OS_DRIVER_WITH_PRIV`），所有函数栈帧 `< 128 B`；ACK Polling 将 `page_limit_ns` 预算与单次 `os_i2c_probe()` 线级 `deadline` 彻底解耦以免疫 100 Hz NuttX tick 量化误判；通过退出清理 `abort_requested` 根除 `close()` 超时回滚中毒，通过 `write_pending` 排空根除未完成 `t_WR` 遗留竞态；可选 `WP` 引脚通过逻辑 `IGpioNode?` 全程受保护。

---

## 0. Gate A Round 1 评审闭环矩阵（v1 → v2）

> 对应 Gate A Round 1 两位独立评审员（Auditor #1 `8.7/10` + Auditor #2 `8.4/10`）全部 P0 / P1 / P2 / P3 发现项的 100% 闭环台账：

| 发现编号 | 严重度 | 核心问题摘要 | v2 闭环方案与落实章节 | 验证载体 |
| --- | :---: | --- | --- | --- |
| **R2-P0-1** | **P0** | 100 Hz NuttX 周期 tick 下 `os_typed_sleep_us(250..500)` 向上取整至 10–20 ms，原 `20 ms` `page_timeout_ms` 传入 `os_i2c_probe()` 可致单次 sleep 后直接超时误判 `OS_IO_ERROR` | 彻底解耦 `page_limit_ns` 预算与单次 `os_i2c_probe()` 线级 `probe_dl`；`page_timeout_ms = max(60u, write_cycle_ms * 4u + 40u)`；仅在完成真实 NACK 探针后以单次采样 `now_ns >= page_limit_ns` 判错；准确标注 100 Hz tick 下 abort 延迟为 `<= 2 * USEC_PER_TICK`（~20 ms）→ **§3.3** | `test_at24cxx.c`（模拟 10 ms 量化时钟 + 紧 deadline + 永久 NACK） |
| **R1-P0-1** | **P0** | `MtdFamily.Support(...)` 插入可选 `extraConfigSymbols` 会破坏 3 处位置实参调用（`W25qxx.cs:184`、`OspiFlash.cs:625`、`QspiFlash.cs:862`），v1 声称“100% 源码兼容”失实 | 保留单一洁净签名，删除失实声称，将 3 处调用点改用命名参数 `(file: file, member: member)` 明确纳入 **`EEPROM-WP1`**（`extraConfigSymbols` 仍为 `null`，Gate 1 指纹 100% 不变）→ **§2.3, §7** | `SpiW25qxxChecks.cs`、`QspiFlashChecks.cs`、`OspiFlashChecks.cs` |
| **R1-P1-1 / R2-P2-2** | **P1** | `At24cxx.Validate()` 缺少 `Parent is null` 独立校验、未对齐/非法 `AddrCount` 导致循环级联自冲突或越界循环、逐地址调 `ValidateSlave` 产生 8× 重复速率报错 | 新增 `Parent is null`（`OSCFG_TOPOLOGY`）+ 独立 7-bit 范围校验；多地址声明严格门控于 `addrCountValid && baseAddrAligned`；在 `II2cBus` / `I2cBusNodeBase` 新增 `ValidateSlaveRange()`（速率只检 1 次，逐 `baseAddr + b` 声明）→ **§2.3, §5.2** | `At24cxxChecks.cs`（未对齐、超范围、无父总线、超速仅 1 条诊断） |
| **R1-P1-2 / R2-P3-4** | **P1** | 单节点校验 `Parent.MaxSessions < AddrCount` 无法捕获同总线多从机会话总和超标（如 `BL24C16F @ 0x50` (8) + 兄弟器件 `@ 0x48` (1) = 9 > 默认 8） | 在 `II2cDeviceNode` 增默认属性 `uint RequiredI2cSessions => 1u;`（`At24cxx` 覆写返回 `AddrCount`）；实现 `I2cFamily.ValidateBoard(IPlatform, ValidationContext)` 汇总每条 `II2cBus` 下总会话数并对比 `bus.MaxSessions` → **§2.3, §5.1, §5.2** | `At24cxxChecks.cs`（`BL24C16F + @0x48` 在默认 8 失败、在 9 通过） |
| **R1-P1-3** | **P1** | §5.1 缺少 `DriverConfigSchema`（含 `CRefNode(null!)`）、空安全 `HwConfig`、`FamilyConfig`、`ParentNode`、`Resources` 与完整 `Bind(NodeBindContext)` 契约 | §5.1 完整锁定全部 DSL v3 必需成员与双目标（`Parent` + `WpPin`）`Bind()` 实现（遵循 `IsRemapOnly` 且始终返回新 `this with { ... }` 副本）→ **§5.1** | `At24cxxChecks.cs`（Gate 1 衍生板 `WpPin` 切换 + `Spec=null` 不抛 NRE） |
| **R2-P1-1** | **P1** | `os_mtd_close()` 超时回滚时 `mtd.c` 已调 `ops->abort()` 置位 `abort_requested = true` 但保持会话打开，后续所有 I/O 被永久中毒返回 `OS_CANCELLED` | 在 `read`/`write`/`erase` 退出路径（以及 `open`/`close`）持 `st->lock` 清零 `st->abort_requested = false`；每个 read 分片顶部与 `write_pages()` 解除 `WP` 前均检查 `abort_requested` → **§3.4, §3.5** | `test_at24cxx.c`（`close()` 超时回滚后继续读写恢复成功用例） |
| **R2-P1-2** | **P1** | `os_i2c_write()` 成功后若 `wait_write_ready()` 因超时/取消提前退出，芯片仍在执行内部 `t_WR`，紧随其后的 `read()`/`write()` 将意外撞 NACK 失败 | `at24cxx_dev_state` 新增 `bool write_pending` + `uint8_t pending_block`（0 字节额外体积）；`os_i2c_write()` 成功后置位、仅当 `wait_write_ready()` 返回 `OS_OK` 时清除；每次 `read()` 与 `write_pages()`（解除 `WP` 前）若 `write_pending` 为真先排空 → **§3.3, §3.4, §4.2** | `test_at24cxx.c`（超时/取消后立即可衔接 `read()`/`write()` 自动排空用例） |
| **R1-P1-4 / R2-P3-1** | **P1** | `mtd_test unaligned` 在 `BL24C16F` 默认 `offset = 2048 - 16 = 0x7F0` 叠加 `window_bytes = 32` 越界至 `0x810`；`overwrite` 未对 `< 512 B` 小器件（`AT24C01/02`）做边界保护 | 参数化 `resolve_test_offset(info, window_bytes, ...)`，默认 `offset = total_bytes - window_bytes`（`BL24C16F` 为 `0x7E0..0x7FF`）；`cmd_overwrite` 保护 `if (total_bytes >= 256 + len) ... else offset = total_bytes - len` → **§6.1** | `typed_mtd_test_main.c`（`BL24C16F` 与 `<512 B` 几何边界核验） |
| **R1-P1-5** | **P1** | WP2/WP3 回归、边界、文档符号、包加载与纯头文件独立编译门禁不够完整 | 补齐 `BootArtifactsChecks`、`BoardProfileChecks`、`QspiFlashChecks`、`DriverInclusionChecks`、`test_project_init.py`、`test_module_catalog.py`、`check_architecture_boundaries.py`、`generate_typed_api_index.py --check`、`check_typed_doc_symbols.py`、`DiscoverPromptlessDriverSymbols`、`GetHashCode()` 反射守卫、`registry.read_package()`、纯头 `arm-none-eabi-gcc` 编译门禁 → **§6.2, §7** | WP1 / WP2 / WP3 验收门禁清单 |
| **R1-P2-1** | **P2** | `at24cxx_dev_state` 存在只写不读的影子字段 `bool probed` 与 `os_mtd_port *mtd_port` | 彻底删除 `probed` 与 `mtd_port` → **§4.2** | 静态结构审阅 + `-Wall -Wextra -Werror` |
| **R1-P2-2** | **P2** | `WpPin` 未对非 `Active` 初始电平发出启动窗口告警；`os_gpio_write(INACTIVE)` 未用 `OS_TRY`；退出恢复 `ACTIVE` 错误被丢弃 | `Validate()` 在 `wp.InitialLevel != GpioLevel.Active` 时发射 `ctx.Warning(...)`；`write_pages()` 写前 `OS_TRY(os_gpio_write(..., INACTIVE))`，退出捕获 `wp_res = os_gpio_write(..., ACTIVE)` 且写成功时透传恢复错误 → **§3.5, §5.2** | `At24cxxChecks.cs` + `test_at24cxx.c` |
| **R1-P2-3** | **P2** | `csconfig-package.json` 缺少 `displayName` / `modules` 规范字段；`AT24CXX_DEBUG` 为未消费死配置项 | 锁定 `csconfig-package.json` 完整 JSON 契约；删除死配置 `AT24CXX_DEBUG`，`CSConfig.cs` 仅定义无提示 `AT24CXX` → **§2.1** | `test_project_init.py`（`registry.read_package()`）+ `DiscoverPromptlessDriverSymbols` |
| **R1-P2-4** | **P2** | `I2cFamily.cs` 中 `8u`/`16u` 为魔法数字 | 提取具名常量 `I2cFamily.DefaultMaxSessions = 8u` 与 `I2cFamily.MaxSupportedSessions = 16u` → **§2.3** | `I2cFamilyChecks.cs` / `At24cxxChecks.cs` |
| **R2-P2-1** | **P2** | `probe()` 缺少 `dev->family != OS_FAMILY_MTD` 前置校验、未锁定单次 probe `deadline` 与 close `deadline`、未明确非 NACK 错误立即透传 | 明确 `probe()` 首行校验 `dev->family != OS_FAMILY_MTD -> OS_TYPE_MISMATCH`；单次 `os_i2c_probe()` 使用 `OS_DEADLINE_MS(50)`、非 `NACK_ADDR` 错误立即透传不重试；`os_i2c_close`/`os_gpio_close` 统一使用 `OS_DEADLINE_MS(200)` → **§3.3, §4.3** | `test_at24cxx.c` |
| **R1-P3-1** | **P3** | 未明确 `spin_lock_init(&st->lock)` 与 `close()` 锁内句柄快照语义 | 明确 `probe()` 调用 `spin_lock_init(&st->lock)`；`close()` 持锁快照并清零 `st->i2c[]` / `st->wp_gpio` 后锁外关闭 → **§3.4, §4.3** | `test_at24cxx.c` + 代码评审 |
| **R1-P3-2** | **P3** | Layer 1 单测未覆盖 `AT24C1024`（2 B 寻址 + 跨 64 KB 块切换 + 满 256 B 页写） | 增补 `AT24C1024`（`131072 B`, 256 B 页, `0x50..0x51`）跨 64 KB 块与 256 B 满页（`258 B` `tx_buf` 上界）仿真用例 → **§6.2** | `test_at24cxx.c` |
| **R1-P3-3** | **P3** | `ics-stm32h743xi/README.md` §4 与 §5 需同步更新 `Memory.at24cxx` 依赖及 `mtd_test -d eeprom` 命令 | 明确纳入 `EEPROM-WP3` 范围与验收 → **§7** | `ics-stm32h743xi/README.md` |
| **R2-P3-2 / R2-P3-3** | **P3** | `at24cxx_dev_state` 小字节标志放在 `tx_buf` 之前造成填充碎片；`at24cxx.c` 须显式包含 `<nuttx/spinlock.h>` 与防御性范围边界断言 | 将 `tx_buf[AT24CXX_TX_BUF_BYTES]` 置于尾部小字节/bool 标志之前；显式声明 `<nuttx/spinlock.h>` 并在 `read`/`write`/`erase` 入口做防御性越界与 `block_idx` 检查 → **§4.2, §4.3** | `-Wall -Wextra -Werror` + `test_at24cxx.c` |

---

## 1. 第一性原理外设族裁决：复用 `OS_FAMILY_MTD` vs 新增 `OS_FAMILY_EEPROM`

### 1.1 逐行核验既有 `OS_FAMILY_MTD = 4u` 运行时语义

动笔设计前已逐行审阅 [`nuttx/include/nuttx/typed/mtd.h`](../../../../include/nuttx/typed/mtd.h)、[`nuttx/include/nuttx/typed/backend/mtd.h`](../../../../include/nuttx/typed/backend/mtd.h)、[`nuttx/drivers/typed/mtd/mtd.c`](../../../../drivers/typed/mtd/mtd.c)（L1–L1038）及 [`nuttx/tools/CSConfig/Hosts/NuttX/Families/MtdFamily.cs`](../../../../tools/CSConfig/Hosts/NuttX/Families/MtdFamily.cs)，核实结果如下：

| 核验维度 | `mtd.c` / `MtdFamily.cs` 实况 | 对 `24Cxx` EEPROM 的适配度 |
| --- | --- | --- |
| **字节粒度读 (`os_mtd_read`)** | `mtd.c:716-774`：仅校验 `offset <= total_bytes && len <= total_bytes - offset`，**无任何对齐限制** | **100% 契合** |
| **直接字节粒度覆写 (`os_mtd_write`)** | `mtd.c:776-834`：**不要求前置 `os_mtd_erase()`**，不检查 `erase_size` 对齐，允许任意 `[offset, offset + len)` 字节直接覆写 | **100% 契合**（EEPROM 硬件内部写前自擦，天然支持任意字节就地覆写） |
| **显式擦除 (`os_mtd_erase`)** | `mtd.c:864-875`：校验 `info.erase_size != 0` 且 `offset % erase_size == 0`、`len % erase_size == 0`；`mtd.c:414` 要求 `hw->ops->erase != NULL` | **100% 契合**：令 `erase_size = page_size`（如 `BL24C16F` 为 `16 B`），`erase()` 写入全 `0xFF`（出厂空白态），单页仅耗 1 次写周期 |
| **XIP 槽位 (`xip_enter/xip_exit`)** | `mtd.c:925, 1001`：`ops->xip_enter == NULL && ops->xip_exit == NULL` 时直接返回 `OS_UNSUPPORTED` | **100% 契合**（`xip_base = 0`，不置 `OS_MTD_CAP_XIP`） |
| **会话互斥与 `close()` 排空/`abort`** | `mtd.c:194-341, 585-669`：单会话代际句柄、FIFO I/O 互斥、`close()` 遇在途 I/O 自动调 `ops->abort()` 并等待 `wait_quiesce` 后再调 `ops->close()`（超时则回滚 `closing = false` 保持会话打开） | **100% 契合**（配合 §3.4 `abort_requested` 退出清理，关闭排空与超时回滚均无竞态、无中毒） |
| **卸载序 (`TeardownOrder`)** | `MtdFamily.TeardownOrder = 30` > `I2cFamily = 22` > `SpiFamily = 21` > `GpioFamily = 10` | **100% 契合**（`boot.c` 逆序卸载时 MTD 严格先于 I2C 与 GPIO 关闭并释放下层会话） |
| **启动阶段 (`InitLevel`)** | 片外器件统一 `InitLevel.External (40u)`，严格晚于 `Gpio (20u)` 与 `I2C (30u)` | **100% 契合** |
| **通用信息结构 (`os_mtd_info`)** | `total_bytes`, `erase_size`, `page_size`, `jedec_id (= 0)`, `xip_base (= 0)`, `caps` | **仅需新增 1 个能力位 `OS_MTD_CAP_NO_ERASE = 1u << 1`** 向应用诚实宣告“支持免擦除直接字节覆写” |

### 1.2 方案对比与最终拍板

| 对比维度 | **方案 A：复用 `OS_FAMILY_MTD = 4u` + `OS_MTD_CAP_NO_ERASE`（采纳）** | **方案 B：新建 `OS_FAMILY_EEPROM`** |
| --- | --- | --- |
| **内核代码增量** | **`mtd.c` 0 行、`boot.c` 0 行、`types.h` 0 行**；仅 `mtd.h` +1 枚举常量（并同步重生成 `API-INDEX.md`） | 新增 `eeprom.h`、`backend/eeprom*.h`、`eeprom.c`（~600 行）、`EepromFamily.cs`（~200 行）、新枚举号、`eeprom_test`（~400 行） |
| **抽象本质（第一性原理）** | EEPROM 与 NOR Flash、FRAM、MRAM 同属“无内部 FTL 的扁平字节寻址非易失存储器（MTD）”，唯一物理差异是“写入前是否必须整块擦除”——用 `OS_MTD_CAP_NO_ERASE` 正交表达（与 Linux MTD `MTD_NO_ERASE`、NuttX 上游 `at24xx` 归属 MTD 完全同构） | 把与 `os_mtd_read/write/get_info/get_state` 100% 同构的 5 个接口复制成第二套平行存储族，违反 DRY 与正交极简铁律 |
| **既有设计一致性** | 严格落实 [`designs/i2c.md`](i2c.md) §1.1 已拍板条款（*“标准 I2C 器件如 `AT24Cxx` EEPROM 归属 `OS_FAMILY_MTD`”*） | 与 `designs/i2c.md` 冲突 |
| **应用与测试生态复用** | 应用层 NVS/参数表/配置存储通过同一套 `<nuttx/typed/mtd.h>` 同时兼容片外 NOR Flash、EEPROM、FRAM；既有 `mtd_test -d eeprom` 直接复用（零冗余测试 App） | 所有上层组件与测试工具被迫维护两套存储适配代码 |
| **语义摩擦点检查** | 零摩擦：`os_mtd_write` 直接任意字节覆写；`os_mtd_erase` 以 `erase_size = page_size` 写入 `0xFF`；`jedec_id = 0`（不适用）；`os_mtd_xip_enter` 返回 `OS_UNSUPPORTED` | 无额外收益（EEPROM 并不需要 MTD 之外的任何新操作原语） |

> **拍板决策（Locked）**：采用 **方案 A（复用 `OS_FAMILY_MTD = 4u`）**。  
> 唯一内核公开头增量为 [`nuttx/include/nuttx/typed/mtd.h`](../../../../include/nuttx/typed/mtd.h) 新增 1 个能力标志（同步运行 `python nuttx/tools/generate_typed_api_index.py` 更新 [`API-INDEX.md`](../API-INDEX.md)）：
> ```c
> typedef enum os_mtd_caps
> {
>   OS_MTD_CAP_NONE     = 0u,
>   OS_MTD_CAP_XIP      = 1u << 0,
>   OS_MTD_CAP_NO_ERASE = 1u << 1 /* Byte-granular overwrite without prior os_mtd_erase() */
> } os_mtd_caps;
> ```
> **为什么 `erase_size = page_size` 而非 `1`**：  
> 1. 需任意字节覆写的应用应直接调用 `os_mtd_write()`（通过检查 `info.caps & OS_MTD_CAP_NO_ERASE` 可在运行期自省）；  
> 2. 显式调用 `os_mtd_erase()` 用于清空/恢复出厂全 `0xFF`（或对接通用 MTD 工具 `mtd_test` / 轻型键值库），以物理写页 `page_size` 作为最小擦除单位确保每次擦除按整页提交（16 B 仅消耗 1 次 `t_WR` 而非 16 次磨损），且天然为 2 的幂次并整除 `total_bytes`。

---

## 2. 树外模块布局、分层边界与零芯片耦合

### 2.1 包放置裁决：`modules/Memory/`（模块 ID `Memory.at24cxx`）

`24Cxx` 是跨全行业通用的 I2C EEPROM 协议族——Microchip/Atmel (`AT24Cxx`)、上海贝岭 (`BL24C16F`，H743 实板器件)、ST (`M24Cxx`)、ON Semi (`CAT24Cxx`)、聚辰 (`GT24Cxx`)、复旦微 (`FM24Cxx`) 共享同一总线协议。参照工作区既有的类别中立包 `modules/Panels/`（聚合 Goodix `gt9xx`、FocalTech `ft5446u` 等多厂商器件），建立厂商中立的 **`modules/Memory/`** 包：

```text
modules/Memory/
├── .gitignore
├── csconfig-package.json            # 严格匹配全仓包清单 schema（见下）
└── devices/
    └── at24cxx/
        ├── module.json              # id: "Memory.at24cxx", kind: "driver" (4 行)
        ├── CMakeLists.txt           # 3 行: if(CONFIG_AT24CXX) nuttx_add_driver(SOURCES native/at24cxx.c) endif()
        ├── CSConfig.cs              # 仅定义无提示 AT24CXX (default false)；零死配置项
        ├── host/
        │   └── At24cxx.cs           # 零 .csproj! 由 BoardTreeLoader 通过 Roslyn 直接编译
        ├── native/
        │   ├── at24cxx.c            # 100% SoC 无关 C11 驱动实现 (OS_DRIVER_WITH_PRIV)
        │   └── include/
        │       └── at24cxx/
        │           └── at24cxx.h    # 驱动配置结构体、私有存储体与 OS_DRIVER_DECLARE
        └── tests/
            └── test_at24cxx.c       # Host Clang ASan 确定性仿真单测
```

- **锁定 `modules/Memory/csconfig-package.json` 完整 schema**（与 `modules/Panels/csconfig-package.json` 及 `nuttx/tools/CSConfig/ProjectInit/registry.py` 的 `read_package()` 100% 一致）：
  ```json
  {
    "id": "Memory",
    "kind": "modules",
    "version": "1.0.0",
    "displayName": "External Memory & Storage Devices",
    "modules": [
      "devices/at24cxx",
      "devices/w25qxx"
    ]
  }
  ```
- **锁定 `modules/Memory/devices/at24cxx/CSConfig.cs` 极简定义**（删除 v1 提及但无消费方的死配置 `AT24CXX_DEBUG`，仅保留无提示驱动符号 `AT24CXX`）：
  ```csharp
  using CSConfig.Runtime;

  namespace Memory.Devices.At24cxx.ConfigDescriptions;

  internal sealed class At24cxxMenu : Menu
  {
      public Config<bool> At24cxx { get; private set; } = null!;

      internal At24cxxMenu()
      {
          if (Symbols.TypedDriverFramework.Value)
          {
              At24cxx = this.Config<bool>("AT24CXX")
                  .Default(false);
          }
      }
  }
  ```
- **严格零芯片耦合约束**：`modules/Memory/` 全部文件禁止出现任何 `ST.`、`stm32`、`HAL_`、`LL_` 或芯片头文件路径；`BoardTreeLoader.LoadDeviceAssembly()` 编译出的 Roslyn 程序集引用集合禁止包含任何 SoC 程序集（由 `At24cxxChecks.cs` 与 `check_architecture_boundaries.py` 强制自动化门禁）。
- **包发现与便携工程兼容**：`project.py resolve` 与 `registry.read_package()` 通过 `modules/Memory/csconfig-package.json` 与 `module.json` 自动识别 `Memory.at24cxx`，板包仅需在 `module.json` 的 `depends` 数组中加入 `"Memory.at24cxx"`（与 `"Memory.w25qxx"`、`"Panels.gt9xx"` 100% 同构）。

### 2.2 总体分层数据流

```mermaid
flowchart TB
  subgraph App["应用与板测工具（100% 芯片与介质无关）"]
    USER["业务参数 / NVS / 标定数据\nos_mtd_open(OS_ALIAS_EEPROM, &mtd)\nos_mtd_read / os_mtd_write (免擦直写)"]
    TEST["apps/testing/typed_mtd_test (mtd_test -d eeprom)\ninfo · rw · unaligned · overwrite"]
  end

  subgraph Core["既有内核外设族层（0 行逻辑改动）"]
    MTD["OS_FAMILY_MTD = 4u (nuttx/drivers/typed/mtd/mtd.c)\n代际句柄 · FIFO 互斥 · 越界/对齐校验 · close→abort 排空\n(仅 mtd.h 新增 OS_MTD_CAP_NO_ERASE)"]
  end

  subgraph Drv["100% 芯片无关器件驱动 (modules/Memory/devices/at24cxx/)"]
    AT["at24cxx_driver (OS_DRIVER_WITH_PRIV, InitLevel.External = 40)\n• 统一 1B+块选位 / 2B 大端寻址引擎\n• 页边界严格切分 (防页回绕) + 256 B 读分片\n• 预开 addr_count 个 os_i2c 句柄 (I/O 热路径 0 堆)\n• drv_priv 内置 258 B TX 缓冲 (函数栈帧 < 128 B)\n• 预算与线级 deadline 解耦的 os_i2c_probe() ACK Polling\n• write_pending 跨操作自动排空 + 退出清 abort_requested\n• 可选 WP GPIO (空闲常保 ACTIVE，错误传播)"]
  end

  subgraph Infra["既有强类型下层总线/引脚族"]
    I2C["OS_FAMILY_I2C = 3u (<nuttx/typed/i2c.h>)\n如 H743 I2C4 (PD12/PD13, 400 kHz, IRQ)"]
    GPIO["OS_FAMILY_GPIO = 11u (<nuttx/typed/gpio.h>)\n可选 WP 输出脚 (H743 WP=GND -> null)"]
  end

  USER --> MTD
  TEST --> MTD
  MTD --> AT
  AT --> I2C
  AT -. "可选 (wp_gpio_dev != NULL)" .-> GPIO
```

### 2.3 对既有宿主族包的最小化外科增量（0 侵入通用 `Config`/`Hardware`/`Codegen`）

1. **`nuttx/tools/CSConfig/Hosts/NuttX/Families/MtdFamily.cs`**：
   - 将 `MtdFamily.Support(...)` 统一为单一洁净签名（与 `InputFamily.Support` 同构）：
     ```csharp
     public static DriverSupport Support(
         DriverRef driver,
         uint maxDevices = 1,
         IReadOnlyList<string>? extraConfigSymbols = null,
         [CallerFilePath] string file = "",
         [CallerMemberName] string member = "")
     ```
     并将 `extraConfigSymbols` 传入 `new DriverSupport(driver, maxDevices, null, extraConfigSymbols, new SourceRef(file, member))`。
   - **同步更新全部 3 处既有位置调用方（纳入 `EEPROM-WP1`）**：
     因新增可选第 3 参数会改变位置实参 `(file, member)` 的绑定位置，在 `EEPROM-WP1` 中同步将以下 3 处调用改为命名实参 `(file: file, member: member)`（`extraConfigSymbols` 仍保持 `null`，既有板子 Gate 1 `firmware-fingerprint` 100% 逐字节不变）：
     - [`modules/Memory/devices/w25qxx/host/W25qxx.cs`](../../../../../modules/Memory/devices/w25qxx/host/W25qxx.cs#L184)
     - [`modules/ST/soc/stm32/h7/host/OspiFlash.cs`](../../../../../modules/ST/soc/stm32/h7/host/OspiFlash.cs#L625)
     - [`modules/ST/soc/stm32/h7/host/QspiFlash.cs`](../../../../../modules/ST/soc/stm32/h7/host/QspiFlash.cs#L862)
2. **`nuttx/tools/CSConfig/Hosts/NuttX/Families/I2cFamily.cs`**：
   - **消灭魔法数字**：新增具名常量 `public const uint DefaultMaxSessions = 8u;` 与 `public const uint MaxSupportedSessions = 16u;`（用于 `FamilyConfigSchemaPrototype`、`I2cBusNodeBase.MaxSessions` 默认值与 `I2cBusNodeBase.Validate()` 范围检查 `MaxSessions is 0u or > I2cFamily.MaxSupportedSessions`）；既有板子默认仍为 `8u`，**DTB 与固件指纹 0 字节变化**；
   - **公开 `II2cBus.MaxSessions` 与 `ValidateSlaveRange()`**：
     ```csharp
     public interface II2cBus : IDeviceNode
     {
         uint SpeedHz { get; }
         uint MaxSessions { get; }
         bool AutoRecover { get; }
         ResourceKey ClaimSlaveAddress(ushort addr, SourceRef owner);
         void ValidateSlave(ushort addr, uint maxHz, SourceRef owner, ValidationContext ctx);
         void ValidateSlaveRange(ushort baseAddr, uint addrCount, uint maxHz, SourceRef owner, ValidationContext ctx);
     }
     ```
     `I2cBusNodeBase.ValidateSlaveRange()` 仅检查 `maxHz == 0u || maxHz < SpeedHz` **一次**（根除多地址器件 8× 重复 `OSCFG_CLOCK_CONFLICT` 刷屏），再对每个 `b ∈ [0, addrCount)` 检查 `IsValid7BitAddress((ushort)(baseAddr + b))` 并独占声明 `ClaimSlaveAddress((ushort)(baseAddr + b), owner)`；`ValidateSlave(addr, maxHz, owner, ctx)` 直接委托为 `ValidateSlaveRange(addr, 1u, maxHz, owner, ctx)`（单点实现，零重复）；
   - **总线级多从机会话总和校验（`II2cDeviceNode.RequiredI2cSessions` + `I2cFamily.ValidateBoard()`）**：
     ```csharp
     public interface II2cDeviceNode : IDeviceNode
     {
         uint RequiredI2cSessions => 1u;
     }
     ```
     在 `I2cFamily` 实现 `IFamilyPackage.ValidateBoard(IPlatform platform, ValidationContext ctx)`：遍历 `platform.Devices` 中的所有 `II2cBus`，统计其直接挂载（`d.ParentNode == bus`）的全部 `II2cDeviceNode` 的 `RequiredI2cSessions` 总和 `totalSessions`；若 `totalSessions > bus.MaxSessions`，发射 `OSCFG_CONFIG_MISSING` 诊断并指出具体所需最小 `MaxSessions`（同时拦截单器件如 `BL24C16F` 在 `MaxSessions=4` 及多器件如 `BL24C16F @ 0x50` (8) + 兄弟从机 `@ 0x48` (1) = 9 在默认 `MaxSessions=8` 下的总线会话超额）。

---

## 3. `24Cxx` 硬件寻址与硅片级协议严密性

### 3.1 全家族硅片参数矩阵与第一性原理统一公式

| 预设型号 (`At24cxxSpec`) | 容量 (`TotalBytes`) | 字地址宽 (`AddrBytes`) | 块跨度 (`BlockBytes`) | I2C 地址块选位 | 占用 7-bit 地址数 (`AddrCount`) | 合法基址掩码（标准 `0x50..0x57`） | 物理写页 (`PageSize`) | 标称上限 (`MaxHz`) | 最大 `t_WR` (`WriteCycleMs`) |
| --- | ---: | :---: | ---: | --- | :---: | --- | ---: | ---: | ---: |
| `AT24C01` | 128 B | **1 B** | 256 B | 无（`A2:A0` 全引脚） | **1** | 任意 `0x50..0x57` | 8 B | 400 kHz | 5 ms |
| `AT24C02` | 256 B | **1 B** | 256 B | 无（`A2:A0` 全引脚） | **1** | 任意 `0x50..0x57` | 8 B | 400 kHz | 5 ms |
| `AT24C04` | 512 B | **1 B** | 256 B | 1 bit (`A8` → bit 0) | **2** | 偶数 `0x50/52/54/56` (`(addr & 1) == 0`) | 16 B | 400 kHz | 5 ms |
| `AT24C08` | 1024 B | **1 B** | 256 B | 2 bits (`A9:A8` → bits 1:0) | **4** | `0x50` 或 `0x54` (`(addr & 3) == 0`) | 16 B | 400 kHz | 5 ms |
| `AT24C16` | 2048 B | **1 B** | 256 B | 3 bits (`A10:A8` → bits 2:0) | **8** | **仅 `0x50`** (`(addr & 7) == 0`，占 `0x50..0x57`) | 16 B | 400 kHz | 5 ms |
| **`BL24C16F`** *(H743 U10)* | **2048 B** | **1 B** | **256 B** | **3 bits (`A10:A8` → bits 2:0)** | **8** | **仅 `0x50`**（占 **`0x50..0x57`**） | **16 B** | **1 MHz** *(2.5–5.5 V)* | **5 ms** |
| `AT24C32` | 4096 B | **2 B** (BE) | 65536 B | 无 | **1** | 任意 `0x50..0x57` | 32 B | 400 kHz | 5 ms |
| `AT24C64` | 8192 B | **2 B** (BE) | 65536 B | 无 | **1** | 任意 `0x50..0x57` | 32 B | 400 kHz | 5 ms |
| `AT24C128` | 16384 B | **2 B** (BE) | 65536 B | 无 | **1** | 任意 `0x50..0x57` | 64 B | 400 kHz | 5 ms |
| `AT24C256` | 32768 B | **2 B** (BE) | 65536 B | 无 | **1** | 任意 `0x50..0x57` | 64 B | 400 kHz | 5 ms |
| `AT24C512` | 65536 B | **2 B** (BE) | 65536 B | 无 | **1** | 任意 `0x50..0x57` | 128 B | 400 kHz | 5 ms |
| `AT24C1024` | 131072 B | **2 B** (BE) | 65536 B | 1 bit (`A16` → bit 0) | **2** | 偶数 `0x50/52/54/56` (`(addr & 1) == 0`) | 256 B | 400 kHz | 5 ms |

**统一无特例数学映射（Host 与 C 固件共用同一单一真相公式）**：

$$\text{block\_bytes} = \begin{cases} 256 & \text{if } \text{addr\_bytes} = 1 \\ 65536 & \text{if } \text{addr\_bytes} = 2 \end{cases}, \qquad \text{addr\_count} = \max\!\left(1,\; \frac{\text{total\_bytes}}{\text{block\_bytes}}\right)$$

对任意合法字节偏移 $\text{off} \in [0, \text{total\_bytes})$：
- **块索引**：$\text{block\_idx} = \text{off} / \text{block\_bytes} \in [0, \text{addr\_count})$（因 $\text{block\_bytes}$ 为 $2^8$ 或 $2^{16}$，等价于位右移）；
- **7-bit I2C 从机地址**：$\text{slave\_addr} = \text{i2c\_addr} + \text{block\_idx}$（因基址按 $\text{addr\_count}$ 对齐，等价于 `i2c_addr | block_idx`）；
- **块内字偏移**：$\text{word\_off} = \text{off} \bmod \text{block\_bytes}$：
  - `addr_bytes == 1`：发送 1 字节 `[ (uint8_t)(word_off & 0xFFu) ]`；
  - `addr_bytes == 2`：按**大端序（MSB first）**发送 2 字节 `[ (uint8_t)((word_off >> 8) & 0xFFu), (uint8_t)(word_off & 0xFFu) ]`。

> **架构洁癖说明**：`block_addr_bits` 与 `addr_count` 完全由 `(total_bytes, addr_bytes)` 唯一确定，因此**不写入** C 配置结构体 `struct at24cxx_driver_config` 与 DTB，从根源消灭自相矛盾配置的可能性。

### 3.2 页边界严防回绕（Page-Write Splitting）与块边界分片读

1. **写入 / 擦除严格页切分**：
   `24Cxx` 内部页地址计数器仅低 $\log_2(\text{page\_size})$ 位自增；单次 I2C 写事务一旦跨越物理页边界，器件会静默**回绕覆盖本页开头字节**。因此驱动层按如下循环切分任意 `[offset, offset + len)`：
   ```c
   uint32_t cur_addr = (uint32_t)(offset + written);
   uint32_t page_off = cur_addr & (page_size - 1u);
   uint32_t page_rem = page_size - page_off;
   uint32_t chunk    = (len - written) < page_rem ? (len - written) : page_rem;
   ```
   因 `page_size` 必为 2 的幂且 `page_size <= block_bytes`（如 `16 <= 256`、`256 <= 65536`），任意页切片**数学保证永不跨越 `block_bytes` 块边界**，单页内 `block_idx` 恒定不变。
2. **连续写帧拼接策略（单缓冲 `os_i2c_write` 而非 `OS_I2C_MSG_NO_START`）**：
   每页写入先在实例私有缓冲 `st->tx_buf[2 + 256]` 中顺序拼装 `[word_addr (1..2 B)] + [payload (chunk B)]`（擦除时 `src == NULL` 直接 `memset(..., 0xFF, chunk)`），再调用**单次连续 `os_i2c_write(st->i2c[block_idx], st->tx_buf, addr_len + chunk, deadline)`**。选择单缓冲而非 2 段 `OS_I2C_MSG_NO_START` 的四条第一性原理理由：
   - 100% 跨 SoC 兼容（不依赖目标芯片 I2C 硬件必须支持无毛刺中段 `RELOAD` 拼接）；
   - `write()` 与 `erase()` 共享同一 `at24cxx_write_pages()` 代码路径（零重复逻辑）；
   - 规避 2 段传输在 DMA 模式下拆成 `step_irq (1-2 B)` + `step_dma` 的双状态机切换开销；
   - 拷贝 16..256 B 仅耗 `< 0.3 µs`，相对 `5000 µs` 内部写周期可忽略不计（`< 0.006%`），且 `st->tx_buf` 位于静态 `drv_priv`，**零栈占用**。
3. **跨块读与公平分片（`AT24CXX_MAX_READ_CHUNK = 256u`）**：
   `at24cxx_mtd_read()` 直接零拷贝读入调用方 `buf`（不经过 `st->tx_buf`），先排空可能未结束的 `st->write_pending`（见 §3.3 & §3.4），再按 `chunk = min(len - done, min(block_rem, 256u))` 循环执行：
   - 每次分片顶部检查 `st->abort_requested` → `AT24_RES(OS_CANCELLED)`；
   - 校验 `block_idx < st->addr_count` 后调用 `os_i2c_write_read(st->i2c[block_idx], addr_buf, addr_len, buf + done, chunk, deadline)`；
   - 严格在 `256 B` 块边界切换 `st->i2c[block_idx]`（消除不同厂商 `24C04/08/16` 克隆片跨块自动递增行为差异）；
   - 单次总线事务 ≤ 256 B（@ 400 kHz 约 5.8 ms），在共享 I2C 总线上不饿死并发从机，且保证大块读每 ~6 ms 响应一次跨任务 `abort`。

### 3.3 规范 ACK Polling（`os_i2c_probe`）、100 Hz Tick 量化免疫与 `write_pending` 排空

已逐行核验 [`nuttx/drivers/typed/i2c/i2c.c`](../../../../drivers/typed/i2c/i2c.c)（L229-236, L1432-1445, L1941-2008）与 [`modules/ST/soc/stm32/h7/native/chip/typed/stm32h7_i2c.c`](../../../../modules/ST/soc/stm32/h7/native/chip/typed/stm32h7_i2c.c)（L348-351, L532-648, L893-1139）：

1. **线序 100% 等价于数据手册 Acknowledge Polling**：
   `os_i2c_probe(i2c, probe_dl)` 发出单段 0 字节 `OS_I2C_DIR_WRITE | OS_I2C_MSG_STOP`（即 **`START + SLA+W + STOP`**）：
   - `I2C` 处于 `Poll` / `Irq` / `Dma` 三种传输模式时均受原生支持（`Dma` 模式下 `len == 0` 自动路由至 `step_irq`，回退 `step_poll`）；
   - **器件写忙（NACK）**：STM32H7 I2C 置 `NACKF` 并自动发 `STOPF`，`classify_nack_detail()` 返回 **`OS_I2C_ERR_NACK_ADDR`**；`i2c.c:1949` 识别为 `clean_nack = is_nack && !bus_busy`，**绝不误触发 `abort` 或 9-clock 总线恢复**，干净返回 `{ OS_IO_ERROR, OS_DOMAIN_I2C, 0, OS_I2C_ERR_NACK_ADDR }`；
   - **写周期完成（ACK）**：STM32H7 硬件因 `NBYTES=0, AUTOEND=1` 立即发 `STOPF`，干净返回 **`OS_RESULT_OK`**。
2. **解耦预算与线级 `deadline` 的 ACK Polling 算法（`at24cxx_wait_write_ready`）**：
   在 NuttX 默认 `CONFIG_USEC_PER_TICK = 10000`（100 Hz 周期 tick）下，`os_typed_sleep_us(250..500)` 会向上取整休眠 `10–20 ms`；若直接把不断逼近的 `page_limit_deadline` 传给 `os_i2c_probe()`，1 次休眠后剩余预算即可耗尽，导致驱动**未发二次真实探针就提前返回 `OS_IO_ERROR`**。v2 彻底解耦二者：
   - **硬件故障上界预算**：
     ```c
     uint32_t page_timeout_ms = (uint32_t)cfg->write_cycle_ms * 4u + 40u;
     if (page_timeout_ms < 60u)
       {
         page_timeout_ms = 60u;
       }
     const uint64_t page_limit_ns = os_typed_deadline_after_ms(page_timeout_ms).monotonic_ns;
     ```
     （对 5 ms `t_WR` 芯片为 **60 ms**，保证在 100 Hz 周期 tick 下至少容纳 `2–3` 个完整 10 ms 休眠 tick + `t_WR` + 总线竞争裕量，同时防止调用方传入 `OS_DEADLINE_INFINITE` 时因芯片脱焊/掉线导致无限空轮询。）
   - **严格循环契约**：
     1. 锁内检查 `st->abort_requested` → 立即返回 `AT24_RES(OS_CANCELLED)`；
     2. 在触碰 I2C 总线**之前**检查 `os_typed_deadline_expired(caller_deadline)` → 立即返回 `AT24_RES(OS_TIMEOUT)`；
     3. 构造新鲜的**单次线级探针截止时间**（**严禁**把即将过期的 `page_limit_ns` 传入 `os_i2c_probe()`）：
        ```c
        const os_deadline wire_dl  = os_typed_deadline_after_ms(50u);
        const os_deadline probe_dl =
          (caller_deadline.monotonic_ns < wire_dl.monotonic_ns) ? caller_deadline : wire_dl;
        os_result res = os_i2c_probe(i2c, probe_dl);
        ```
     4. 分类处理 `res`：
        - `res.code == OS_OK` → 清除 `st->write_pending = false`，返回 `OS_RESULT_OK`；
        - `res.code == OS_IO_ERROR && os_i2c_result_detail(res) == OS_I2C_ERR_NACK_ADDR` → 芯片仍忙，进入步骤 5；
        - `res.code == OS_TIMEOUT` → 若 `os_typed_deadline_expired(caller_deadline)` 则返 `AT24_RES(OS_TIMEOUT)`，否则返 `AT24_RES(OS_IO_ERROR)`（单字节探针 50 ms 线级超时属总线/控制器异常）；
        - 其余任何错误（`OS_CANCELLED`、`OS_I2C_ERR_BUS_STUCK`、`OS_I2C_ERR_ARBITRATION_LOST`、`OS_I2C_ERR_BUS_ERROR` 等）→ **立即透传返回，不重试**；
     5. 仅在完成一次真实 NACK 探针后，**单次采样** `const uint64_t now_ns = os_typed_now_ns();` 并复用该时间戳：
        - 锁内复查 `st->abort_requested` → `AT24_RES(OS_CANCELLED)`；
        - 若 `caller_deadline.monotonic_ns != UINT64_MAX && now_ns >= caller_deadline.monotonic_ns` → 返回 `AT24_RES(OS_TIMEOUT)`；
        - 若 `now_ns >= page_limit_ns` → 返回 `AT24_RES(OS_IO_ERROR)`（数学保证至少在 `t >= page_limit_ns` 时刻完成过一次真实 I2C 探针后才判器件故障）；
     6. **无下溢休眠退避**：
        - `backoff_us` 从 `250 µs` 步进至上限 `500 µs`；
        - 计算调用方剩余微秒数（基于已确认 `now_ns < caller_deadline.monotonic_ns` 的同一次 `now_ns`，零无符号下溢）：若 `caller_deadline.monotonic_ns != UINT64_MAX`，令 `rem_us = (caller_deadline.monotonic_ns - now_ns) / 1000u` 并钳位 `wait_us = min(backoff_us, rem_us)`；若 `wait_us > 0u` 调用 `os_typed_sleep_us(wait_us)` 让出 CPU。
   - **实诚的中止唤醒延迟指标**：
     - Tickless 内核 / Host 仿真环境：abort 唤醒延迟 **≤ 500 µs**；
     - 100 Hz 周期 tick NuttX（`USEC_PER_TICK = 10000`）：因 `os_typed_sleep_us()` 按周期 tick 向上取整，abort 唤醒延迟为 **`<= 2 * USEC_PER_TICK`（约 ≤ 20 ms）**（远小于典型 `os_mtd_close()` 截止时间 `200–2000 ms`）。
3. **跨操作未结算 `t_WR` 自动排空（`write_pending` 状态）**：
   当某次 `os_i2c_write()` 返回 `OS_OK` 后，EEPROM 硬件已启动不可中止的内部编程周期 `t_WR`；若随后 `at24cxx_wait_write_ready()` 因调用方紧 `deadline`（`OS_TIMEOUT`）或跨任务 `abort`（`OS_CANCELLED`）提前返回，器件在接下来数毫秒内仍处于写忙 NACK 状态：
   - `os_i2c_write()` 返回 `OS_OK` 时立即记录：`st->write_pending = true; st->pending_block = (uint8_t)block_idx;`；
   - 仅当 `at24cxx_wait_write_ready()` 返回 `OS_OK` 时清零 `st->write_pending = false`（以及 `open()`/`close()` 会话边界重置）；
   - **每次 `at24cxx_mtd_read()` 开头、以及 `at24cxx_write_pages()` 开头（在解除 `WP` 写保护之前）**：若 `st->write_pending` 为真，先执行 `OS_TRY(at24cxx_wait_write_ready(st, st->i2c[st->pending_block], deadline))` 排空前序内部写周期，再开展本次读/写事务。
4. **热复位防误报（`at24cxx_probe()` 启动探测）**：
   若 MCU 在 EEPROM 正在执行内部写周期时发生看门狗/软件复位，重启后 1–4 ms 内 `at24cxx_probe()` 访问总线可能恰好遇到最后一段 `t_WR` 写忙 NACK。因此 `probe()` 的存在性探测统一使用单次线级截止时间 **`OS_DEADLINE_MS(50)`**：
   - `res.code == OS_OK` → 器件在线，继续注册；
   - `res.code == OS_IO_ERROR && os_i2c_result_detail(res) == OS_I2C_ERR_NACK_ADDR` → 最多重试 **2 次**（每次间隔 `os_typed_sleep_us((uint32_t)cfg->write_cycle_ms * 1000u)`，3 次全 NACK 返回 `AT24_RES(OS_NOT_FOUND)`）；
   - **其余任何非 NACK 错误**（`OS_TIMEOUT`、`OS_I2C_ERR_BUS_STUCK`、`OS_I2C_ERR_ARBITRATION_LOST` 等）→ **立即透传返回，不重试**；
   - 临时打开的 `os_i2c` / `os_gpio` 句柄在所有退出路径严格使用 **`OS_DEADLINE_MS(200)`** 关闭，零泄漏。

### 3.4 多地址 `os_i2c` 会话管理、锁契约与 `close()` 超时回滚防中毒

| 策略对比 | **预开 `addr_count` 句柄（采纳）** | 懒切换单句柄（否决） |
| --- | --- | --- |
| **I/O 热路径堆分配** | **0 次**（仅控制面 `open()` 分配，100% 遵守架构总纲 §5.9） | 每次跨 256 B 块调 `os_i2c_open_device` → 触发 `i2c_session_zalloc()`，**违反 §5.9** |
| **外设时钟/IRQ 抖动** | **0 次** | 总线无其它会话时每跨 256 B 触发 `open_count: 1→0→1`，反复 `shutdown` + `HAL_I2C_Init` |
| **跨任务 `abort()` 安全** | `open()` 完成后整个打开期 `st->i2c[0..addr_count-1]` 稳定不变，`abort()` 持 `st->lock` 置 `abort_requested = true` 并拷贝句柄快照后锁外逐一 `os_i2c_abort()` | 需额外读写锁保护动态切换中的句柄，显著复杂化并发模型 |
| **总线会话槽位预算** | `BL24C16F` 占 8 槽（刚好匹配 `DefaultMaxSessions = 8`）；若同总线另挂从机，`MaxSupportedSessions = 16` 且 `I2cFamily.ValidateBoard()` 静态强制校验全总线会话总和 | 仅省 7 个微元数据节点，却破坏零热路径堆铁律 |

**严格并发与生命周期不变量**：
1. **锁初始化**：`at24cxx_probe()` 必须调用 `spin_lock_init(&st->lock)`（`#include <nuttx/spinlock.h>`，Host 仿真测试头提供轻量等价 `spinlock_t` 桩）；
2. **根除 `close()` 超时回滚中毒（`R2-P1-1`）**：
   `mtd.c` 在 `os_mtd_close(mtd, tight_dl)` 等待在途 I/O 排空时先调 `ops->abort()`（置位 `st->abort_requested = true`），若 `wait_quiesce` 超时则会回滚 `closing = false` 并保留会话打开。因 `mtd.c` 已通过 FIFO I/O 互斥严格串行化同一会话的每次 `read`/`write`/`erase`，**本驱动在 `at24cxx_mtd_read()`、`at24cxx_mtd_write()`、`at24cxx_mtd_erase()` 的统一退出路径上持 `st->lock` 清零 `st->abort_requested = false`**（同时在 `open()` 入口与 `close()` 入口清零），保证本次中止事件被在途 I/O 消费后不会永久毒害回滚后的后续操作；
3. **`close()` 锁内快照与锁外关闭**：
   `at24cxx_mtd_close()` 持 `st->lock` 将 `st->i2c[0..addr_count-1]` 与 `st->wp_gpio` 拷贝至栈局部快照并全部清零（同时清零 `abort_requested` 与 `write_pending`），释放 `st->lock` 后再逐一先写 `WP = ACTIVE` 并以 **`OS_DEADLINE_MS(200)`** 关闭 `wp_gpio` 与各 `i2c` 句柄（锁内零阻塞 I/O）。

### 3.5 可选写保护引脚（`WpPin`）安全契约

- **极性由 `OS_FAMILY_GPIO` 全权吸收**：`at24cxx.c` 零 `wp_active_low` 标志位；逻辑语义唯一锁定为 **`OS_GPIO_ACTIVE` = 写保护开启（安全空闲态）**、**`OS_GPIO_INACTIVE` = 允许写入**（常规直连高有效 `WP` 脚声明 `GpioMode.Output(initialActive: true)`；若板级经反相器接入则对引脚加 `.ActiveLow()`）。
- **构建期上电窗口保护提醒**：`At24cxx.Validate()` 对配置了 `WpPin` 的节点若检测到 `wp.InitialLevel != GpioLevel.Active`，发射 `ctx.Warning(Source, "OSCFG_CONFIG_MISSING", ...)` 警告上电至 `at24cxx_probe()` 之间存在未保护窗口，推荐改为 `GpioMode.Output(initialActive: true)`。
- **全生命周期保护不变量**：
  1. `at24cxx_probe()`：若 `cfg->wp_gpio_dev != NULL`，核验 `family == OS_FAMILY_GPIO` 且 `state == READY`，临时打开后经 `os_gpio_get_info()` 确认 `direction == OS_GPIO_DIR_OUTPUT`，立即 `OS_TRY(os_gpio_write(tmp_wp, OS_GPIO_ACTIVE))` 并以 `OS_DEADLINE_MS(200)` 关闭临时句柄；
  2. `at24cxx_mtd_open()`：打开 `st->wp_gpio` 并 `OS_TRY(os_gpio_write(st->wp_gpio, OS_GPIO_ACTIVE))`（失败则完整回滚关闭已打开的全部 `st->i2c[]` 与 `st->wp_gpio`）；
  3. `at24cxx_write_pages()`（同时服务 `write` 与 `erase`）：
     - 先检查 `st->abort_requested`（已取消直接返回 `AT24_RES(OS_CANCELLED)`，**绝不解除 `WP`**）；
     - 若 `st->write_pending` 为真，先在 **`WP` 保持 `ACTIVE` 状态下** 排空前序内部写周期；
     - 排空成功后再执行 **`OS_TRY(os_gpio_write(st->wp_gpio, OS_GPIO_INACTIVE))`** 解除写保护；
     - 完成所有页写入及末页 ACK Polling 后，**在所有退出路径无条件执行 `wp_res = os_gpio_write(st->wp_gpio, OS_GPIO_ACTIVE)`**；若写/擦本身返回 `OS_OK` 而恢复 `WP` 失败，**必须向上传播 `wp_res`**（`if (res.code == OS_OK && wp_res.code != OS_OK) res = wp_res;`），绝不静默吞掉写保护失效故障；
  4. `at24cxx_mtd_close()`：再次写入 `OS_GPIO_ACTIVE`（纵深防御）并以 `OS_DEADLINE_MS(200)` 关闭 `st->wp_gpio`。
- **零 GPIO 裁剪编译**：参照 `ft5446u.c` / `gt9xx.c`，使用 `#if !defined(__NuttX__) || defined(CONFIG_OS_GPIO)` 与测试宏 `AT24CXX_FORCE_NO_GPIO` 隔离 `<nuttx/typed/gpio.h>`；当 `AT24CXX_HAVE_GPIO == 0` 且 DTB 传入非空 `wp_gpio_dev` 时 `probe()` 返回 `AT24_RES(OS_UNSUPPORTED)`。

---

## 4. C 驱动数据契约与零大栈临时对象证明

### 4.1 公开驱动头（`modules/Memory/devices/at24cxx/native/include/at24cxx/at24cxx.h`）

```c
#ifndef __MODULES_MEMORY_AT24CXX_INCLUDE_AT24CXX_H
#define __MODULES_MEMORY_AT24CXX_INCLUDE_AT24CXX_H

#include <nuttx/typed/driver.h>
#include <nuttx/typed/platform.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Parent I2C bus is obtained directly from dev->parent (zero redundant field).
 * wp_gpio_dev decodes via OS_DTB_FIELD_REF_NODE (NULL when WP is tied to GND).
 * block_bytes and addr_count are derived mathematically from (total_bytes, addr_bytes).
 */
struct at24cxx_driver_config
{
  const os_device_desc *wp_gpio_dev;    /* Optional write-protect output GPIO (NULL = unwired) */
  uint32_t              total_bytes;    /* Capacity in bytes: power of 2 in [128, 131072] */
  uint16_t              i2c_addr;       /* 7-bit I2C base address (0x08..0x77, block-aligned) */
  uint16_t              page_size;      /* Hardware write page size: power of 2 in [8, 256] */
  uint8_t               addr_bytes;     /* Word address width on wire: 1 or 2 */
  uint8_t               write_cycle_ms; /* Datasheet max t_WR in ms (default 5, range 1..50) */
};

typedef struct at24cxx_driver_config at24cxx_driver_config_t;

typedef struct at24cxx_priv_storage
{
  _Alignas(8) uint8_t opaque[sizeof(uintptr_t) == 4u ? 416u : 480u];
} at24cxx_priv_storage;

_Static_assert(sizeof(at24cxx_priv_storage) ==
                 (sizeof(uintptr_t) == 4u ? 416u : 480u),
               "at24cxx_priv_storage size mismatch");
_Static_assert(_Alignof(at24cxx_priv_storage) >= 8u,
               "at24cxx_priv_storage must be at least 8-byte aligned");

OS_DRIVER_DECLARE(at24cxx_driver, struct at24cxx_driver_config);

#ifdef __cplusplus
}
#endif

#endif /* __MODULES_MEMORY_AT24CXX_INCLUDE_AT24CXX_H */
```

> **纯头文件自包含保证**：`at24cxx.h` 仅依赖 `<nuttx/typed/driver.h>`、`<nuttx/typed/platform.h>`、`<stdint.h>`，在 `EEPROM-WP1` 中以 `arm-none-eabi-gcc -fsyntax-only -std=c11 -Wall -Wextra -Werror` 单独校验自包含编译。

### 4.2 驱动私有运行态（`at24cxx.c`）与栈安全预算

`at24cxx.c` 显式包含 `<nuttx/spinlock.h>`（Host 测试环境由统一仿真桩提供），所有驱动级结果宏定义为 `#define AT24_RES(c) ((os_result){ (c), OS_DOMAIN_STORAGE, 0u, 0u })`（与 `w25qxx.c` 同构）。私有运行态结构体已删除只写不读的 `probed` 与 `mtd_port`，并将 `tx_buf` 置于小字节/bool 标志之前消除内部对齐填充碎片：

```c
#define AT24CXX_MAX_ADDR_SLOTS 8u
#define AT24CXX_MAX_PAGE_BYTES 256u
#define AT24CXX_TX_BUF_BYTES   (2u + AT24CXX_MAX_PAGE_BYTES) /* 258 B */
#define AT24CXX_MAX_READ_CHUNK 256u
#define AT24CXX_PROBE_WIRE_MS  50u
#define AT24CXX_CLOSE_MS       200u

typedef struct at24cxx_dev_state
{
  os_mtd_backend                       backend;
  const os_device_desc                *dev;
  const struct at24cxx_driver_config  *cfg;
  spinlock_t                           lock;
  os_mtd_info                          info;
  os_i2c                               i2c[AT24CXX_MAX_ADDR_SLOTS];
#if AT24CXX_HAVE_GPIO
  os_gpio                              wp_gpio;
#endif
  uint32_t                             block_bytes;
  uint8_t                              tx_buf[AT24CXX_TX_BUF_BYTES];
  uint8_t                              addr_count;
  uint8_t                              pending_block;
  bool                                 abort_requested;
  bool                                 write_pending;
} at24cxx_dev_state;

_Static_assert(sizeof(at24cxx_dev_state) <= sizeof(at24cxx_priv_storage),
               "at24cxx_priv_storage too small for at24cxx_dev_state");
_Static_assert(_Alignof(at24cxx_dev_state) <= _Alignof(at24cxx_priv_storage),
               "at24cxx_priv_storage alignment insufficient");
```

- **精准尺寸核算**：
  - 32-bit ARM Cortex-M7：主体 ~`92 B` + `tx_buf[258]` + 4 B 标志 + 尾部对齐 ≈ **`360 B`** ≤ `416 B`（`56 B` 安全裕量）；
  - 64-bit Host Clang：`~120 B` + `tx_buf[258]` + 4 B 标志 + 尾部对齐 ≈ **`384 B`** ≤ `480 B`（`96 B` 安全裕量）；
  - **无影子状态**：以 `st->i2c[0].v != 0u` 作为会话打开的单一真相，不设冗余 `session_open` / `probed` / `mtd_port`。
- **零大栈临时对象证明**：
  - 所有页写拼接均使用 `st->tx_buf`（常驻 CSConfig 精确生成的 `g_os_drv_priv_at24cxx_driver[EXACT_N]`）；
  - `at24cxx_mtd_read()` 栈局部仅 `uint8_t addr_buf[2]` + 若干标量（`< 64 B`）；
  - `at24cxx_mtd_abort()` / `at24cxx_mtd_close()` 栈局部仅 `os_i2c handles[8]`（`32 B`）+ `os_gpio wp` + 标量（`< 64 B`）；
  - `at24cxx_write_pages()` / `at24cxx_wait_write_ready()` 仅标量（`< 80 B`）；
  - 全 TU 无任何聚合值初始化临时体或 `>= 128 B` 局部数组，交付前通过 `-fstack-usage` 核验所有函数 `.su` 帧 `< 128 B`。

### 4.3 不可信 DTB 运行期防线与热路径防御性检查

遵循“运行期必须把 DTB 当作不可信输入完整校验”（总纲 §2.3 & Gate 6），`at24cxx_probe()` 绝不省略 Host 已做过的校验：
1. `dev == NULL || cfg == NULL || dev->parent == NULL` → `AT24_RES(OS_INVALID_ARGUMENT)`；
2. `dev->family != OS_FAMILY_MTD` → `AT24_RES(OS_TYPE_MISMATCH)`（显式前置校验，不依赖底层静默失败）；
3. `dev->drv_priv == 0u` → `AT24_RES(OS_UNAVAILABLE)`；
4. `dev->parent->family != OS_FAMILY_I2C` → `AT24_RES(OS_TYPE_MISMATCH)`；`dev->parent->state != OS_DEVICE_STATE_READY` → `AT24_RES(OS_DEPENDENCY_FAILED)`；
5. `cfg->addr_bytes != 1u && cfg->addr_bytes != 2u` → `AT24_RES(OS_INVALID_ARGUMENT)`；
6. `cfg->total_bytes < 128u || cfg->total_bytes > 131072u || !is_pow2(cfg->total_bytes)` → `AT24_RES(OS_INVALID_ARGUMENT)`；
7. `cfg->page_size < 8u || cfg->page_size > AT24CXX_MAX_PAGE_BYTES || !is_pow2(cfg->page_size)` → `AT24_RES(OS_INVALID_ARGUMENT)`；
8. `block_bytes = (cfg->addr_bytes == 1u) ? 256u : 65536u`，检查 `cfg->page_size <= cfg->total_bytes && cfg->page_size <= block_bytes`；
9. `addr_count = (cfg->total_bytes <= block_bytes) ? 1u : (cfg->total_bytes / block_bytes)`，检查 `addr_count >= 1u && addr_count <= AT24CXX_MAX_ADDR_SLOTS && is_pow2(addr_count)`；
10. 检查 `(cfg->i2c_addr & (addr_count - 1u)) == 0u` 且 `cfg->i2c_addr >= 0x08u && (uint32_t)cfg->i2c_addr + addr_count - 1u <= 0x77u`；
11. 检查 `cfg->write_cycle_ms >= 1u && cfg->write_cycle_ms <= 50u`；
12. 可选 `cfg->wp_gpio_dev` 检查（含 `AT24CXX_HAVE_GPIO` 门控、方向 `OUTPUT` 检查、初始写保护 `OS_TRY(os_gpio_write(..., OS_GPIO_ACTIVE))` 与 `OS_DEADLINE_MS(200)` 关闭）；
13. `base_addr` 硬件存在性探测（`OS_DEADLINE_MS(50)`、热复位仅对 `NACK_ADDR` 重试 2 次、非 NACK 立即透传、`OS_DEADLINE_MS(200)` 关闭临时句柄）；
14. 初始化状态：`memset(st, 0, sizeof(*st))`、`spin_lock_init(&st->lock)`、填入 `st->info = { total_bytes, erase_size = page_size, page_size, jedec_id = 0, xip_base = 0, caps = OS_MTD_CAP_NO_ERASE }`、调用 `os_mtd_backend_register(dev, &st->backend)`（返回 `NULL` 时返回 `AT24_RES(OS_NO_MEMORY)`）。

**热路径防御性边界检查（纵深防御）**：
除 `mtd.c` 前端校验外，`at24cxx_mtd_read()`、`at24cxx_mtd_write()`、`at24cxx_mtd_erase()` 入口均显式校验 `offset <= st->info.total_bytes && len <= st->info.total_bytes - offset`、`st->addr_count >= 1u && st->addr_count <= AT24CXX_MAX_ADDR_SLOTS`，并在每片事务前断言 `block_idx < st->addr_count` 及（写/擦时）`chunk <= AT24CXX_MAX_PAGE_BYTES`，杜绝任何绕过或内部算术失误导致的越界访问。

---

## 5. DSL v3 C# 设备模型与构建期物理校验（`At24cxx.cs`）

### 5.1 完整类型契约与预设规格（`modules/Memory/devices/at24cxx/host/At24cxx.cs`）

```csharp
using System.Numerics;
using System.Runtime.CompilerServices;
using CSConfig.Hardware;
using CSConfig.NuttX.Families;

namespace Memory.Devices.At24cxx;

public sealed record At24cxxSpec(
    string Name,
    uint TotalBytes,
    ushort PageSize,
    byte AddrBytes,
    uint MaxHz = 400_000u,
    byte WriteCycleMs = 5)
{
    public uint BlockBytes => AddrBytes == 1 ? 256u : AddrBytes == 2 ? 65536u : 0u;
    public uint AddrCount => BlockBytes == 0u ? 0u : Math.Max(1u, TotalBytes / BlockBytes);

    public static At24cxxSpec AT24C01   { get; } = new("AT24C01",     128,   8, AddrBytes: 1, MaxHz:   400_000, WriteCycleMs: 5);
    public static At24cxxSpec AT24C02   { get; } = new("AT24C02",     256,   8, AddrBytes: 1, MaxHz:   400_000, WriteCycleMs: 5);
    public static At24cxxSpec AT24C04   { get; } = new("AT24C04",     512,  16, AddrBytes: 1, MaxHz:   400_000, WriteCycleMs: 5);
    public static At24cxxSpec AT24C08   { get; } = new("AT24C08",    1024,  16, AddrBytes: 1, MaxHz:   400_000, WriteCycleMs: 5);
    public static At24cxxSpec AT24C16   { get; } = new("AT24C16",    2048,  16, AddrBytes: 1, MaxHz:   400_000, WriteCycleMs: 5);
    public static At24cxxSpec BL24C16F  { get; } = new("BL24C16F",   2048,  16, AddrBytes: 1, MaxHz: 1_000_000, WriteCycleMs: 5);
    public static At24cxxSpec AT24C32   { get; } = new("AT24C32",    4096,  32, AddrBytes: 2, MaxHz:   400_000, WriteCycleMs: 5);
    public static At24cxxSpec AT24C64   { get; } = new("AT24C64",    8192,  32, AddrBytes: 2, MaxHz:   400_000, WriteCycleMs: 5);
    public static At24cxxSpec AT24C128  { get; } = new("AT24C128",  16384,  64, AddrBytes: 2, MaxHz:   400_000, WriteCycleMs: 5);
    public static At24cxxSpec AT24C256  { get; } = new("AT24C256",  32768,  64, AddrBytes: 2, MaxHz:   400_000, WriteCycleMs: 5);
    public static At24cxxSpec AT24C512  { get; } = new("AT24C512",  65536, 128, AddrBytes: 2, MaxHz:   400_000, WriteCycleMs: 5);
    public static At24cxxSpec AT24C1024 { get; } = new("AT24C1024", 131072, 256, AddrBytes: 2, MaxHz:   400_000, WriteCycleMs: 5);
}

public sealed record At24cxx : DeviceNode, II2cDeviceNode, IBindableDeviceNode, IExtraConfigNode
{
    public const ushort DefaultI2cAddress = 0x50;
    private const string At24cxxHeader = "<at24cxx/at24cxx.h>";

    /* CRITICAL for Gate 1 derived boards: wp_gpio_dev MUST use CRefNode(null!) in DriverConfigSchema
     * so the firmware DTB schema always emits OS_DTB_FIELD_REF_NODE even when the main board leaves WpPin null.
     */
    private static readonly CStruct DriverConfigSchema = new(
        new CType("at24cxx_driver_config_t", At24cxxHeader),
        [
            new CField("wp_gpio_dev", new CRefNode(null!)),
            new CField("total_bytes", new CInt(2048u, CIntKind.U32)),
            new CField("i2c_addr", new CInt(DefaultI2cAddress, CIntKind.U16)),
            new CField("page_size", new CInt(16u, CIntKind.U16)),
            new CField("addr_bytes", new CInt(1u, CIntKind.U8)),
            new CField("write_cycle_ms", new CInt(5u, CIntKind.U8))
        ]);

    public static DriverRef DriverRef { get; } = new(
        Symbol: "at24cxx_driver",
        Compatible: "atmel,24cxx",
        Header: At24cxxHeader,
        ConfigSymbol: "AT24CXX",
        Family: MtdFamily.Ref,
        ConfigSchema: DriverConfigSchema,
        PrivStateType: new CType("at24cxx_priv_storage", At24cxxHeader));

    public At24cxx(
        string name,
        [CallerFilePath] string callerFile = "",
        [CallerMemberName] string callerMember = "")
        : base(name, callerFile, callerMember)
    {
    }

    public required At24cxxSpec Spec { get; init; }
    public ushort Address { get; init; } = DefaultI2cAddress;
    public IGpioNode? WpPin { get; init; }
    public II2cBus? Parent { get; init; }
    protected override IDeviceNode? ParentNode => Parent;

    public override FamilyRef Family => MtdFamily.Ref;
    public override DriverRef Driver => DriverRef;
    public override InitLevel Level => InitLevel.External;
    public override IEnumerable<ResourceUse> Resources => [];

    public uint RequiredI2cSessions =>
        Spec is not null && Spec.AddrCount is >= 1u and <= 8u ? Spec.AddrCount : 1u;

    IEnumerable<IDeviceNode> IBindableDeviceNode.DeclaredReferences =>
        WpPin is not null ? [WpPin] : [];

    public IReadOnlyList<string> ExtraConfigSymbols =>
        WpPin is not null ? ["OS_I2C", "OS_GPIO"] : ["OS_I2C"];

    public override CValue FamilyConfig => new CStruct(
        MtdFamily.Ref.FamilyConfigType,
        [
            new CField("flags", new CInt(0, CIntKind.U32))
        ]);

    /* Null-safe so BoardProfiles validation pipeline never throws NRE when Spec is null. */
    public override CValue HwConfig => new CStruct(
        Driver.ConfigType,
        [
            new CField("wp_gpio_dev", WpPin is not null ? new CRefNode(WpPin) : CNull.Value),
            new CField("total_bytes", new CInt(Spec?.TotalBytes ?? 0u, CIntKind.U32)),
            new CField("i2c_addr", new CInt(Address, CIntKind.U16)),
            new CField("page_size", new CInt(Spec?.PageSize ?? 0u, CIntKind.U16)),
            new CField("addr_bytes", new CInt(Spec?.AddrBytes ?? 0u, CIntKind.U8)),
            new CField("write_cycle_ms", new CInt(Spec?.WriteCycleMs ?? 0u, CIntKind.U8))
        ]);

    public IDeviceNode Bind(NodeBindContext ctx)
    {
        ArgumentNullException.ThrowIfNull(ctx);

        var remappedWp = ctx.ResolveOrNull(WpPin);
        var effectiveParent = ctx.AssignedParent ?? (IDeviceNode?)Parent;

        if (effectiveParent is null)
        {
            if (!ctx.IsRemapOnly)
            {
                ctx.Error(Source, "OSCFG_TOPOLOGY",
                    $"AT24Cxx EEPROM device '{Name}' requires a parent I2C bus.");
            }

            return this with { WpPin = remappedWp };
        }

        if (effectiveParent is not II2cBus i2cParent)
        {
            if (!ctx.IsRemapOnly)
            {
                ctx.Error(Source, "OSCFG_TOPOLOGY",
                    $"AT24Cxx EEPROM device '{Name}' requires a parent I2C bus, got '{effectiveParent.GetType().Name}'.");
            }

            return this with { WpPin = remappedWp };
        }

        var resolvedParent = ctx.Resolve(i2cParent);
        return this with
        {
            Parent = resolvedParent,
            WpPin = remappedWp
        };
    }

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);

    public static DriverSupport Support(
        uint maxDevices = 1,
        bool withGpio = false,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "") =>
        MtdFamily.Support(
            DriverRef,
            maxDevices,
            withGpio ? ["OS_I2C", "OS_GPIO"] : ["OS_I2C"],
            file: file,
            member: member);
}
```

### 5.2 Host 构建期物理校验规则清单（`At24cxx.Validate` + `I2cFamily.ValidateBoard`）

| 序号 | 校验项与门控条件 | 报错/告警类别 | 示例诊断与行为保证 |
| :---: | --- | --- | --- |
| 1 | `Parent is null`（即使 `Spec` 合法也独立执行） | `OSCFG_TOPOLOGY` | `AT24Cxx EEPROM device 'eeprom0' requires a parent I2C bus.`；同时在 `Parent is null` 分支对 `Address`（及合法对齐下的 `Address + AddrCount - 1`）执行独立 7-bit 范围检查（`OSCFG_VALUE_RANGE`） |
| 2 | `Spec is null` | `OSCFG_CONFIG_MISSING` | `AT24Cxx 'eeprom0' requires a non-null Spec.`（若为 null 则提前跳过后续 `Spec` 字段检查，不抛 NRE，但仍完成 `Parent`/`WpPin` 检查） |
| 3 | `Spec.AddrBytes is not (1 or 2)` | `OSCFG_VALUE_RANGE` | 仅支持 1 字节或 2 字节字地址宽度 |
| 4 | `Spec.TotalBytes` 须为 2 的幂且在 `[128, 131072]` | `OSCFG_VALUE_RANGE` | 拦截非法容量 |
| 5 | `Spec.PageSize` 须为 2 的幂且在 `[8, 256]`，且 `<= TotalBytes` 及 `<= BlockBytes` | `OSCFG_VALUE_RANGE` | 拦截页大过块或非 2 幂页宽 |
| 6 | `addrCountValid`：`Spec.AddrCount is >= 1u and <= 8u && BitOperations.IsPow2(Spec.AddrCount)` | `OSCFG_VALUE_RANGE` | 拦截超出 3-bit 块选上限或非法的组合（如 `AddrBytes=1, TotalBytes=4096 -> AddrCount=16`），**同时阻断后续多地址循环** |
| 7 | `Spec.WriteCycleMs is < 1 or > 50` | `OSCFG_VALUE_RANGE` | 拦截 0 ms 或异常大 `t_WR` |
| 8 | **基址块对齐**（仅在 `addrCountValid` 时评估）：`baseAddrAligned = (Address & (Spec.AddrCount - 1u)) == 0u` | `OSCFG_VALUE_RANGE` | 例如 `BL24C16F` (`AddrCount=8`) 配 `Address=0x51` 仅报此 1 条清晰对齐错；`AT24C04` (`AddrCount=2`) 配奇数地址报对齐错 |
| 9 | **全地址段独占声明与单次速率校验**：仅当 `Parent is not null && addrCountValid && baseAddrAligned` 时调用 `Parent.ValidateSlaveRange(Address, Spec.AddrCount, Spec.MaxHz, Source, ctx)`（否则当 `Parent is not null` 且 `!addrCountValid \|\| !baseAddrAligned` 时不再跑多地址循环，消除级联自冲突与 8× 速率刷屏） | `OSCFG_RESOURCE_CONFLICT` / `OSCFG_VALUE_RANGE` / `OSCFG_CLOCK_CONFLICT` | **`BL24C16F` 自动独占 `i2c4:0x50..0x57` 全部 8 个地址**；总线速率超 `Spec.MaxHz` **仅发射 1 条** `OSCFG_CLOCK_CONFLICT`；任何其它器件占用 `0x51..0x57` 精准报 `OSCFG_RESOURCE_CONFLICT` |
| 10 | **全总线会话总和校验（`I2cFamily.ValidateBoard`）**：对每条 `II2cBus` 汇总所有子 `II2cDeviceNode.RequiredI2cSessions`，校验 `totalSessions <= bus.MaxSessions` | `OSCFG_CONFIG_MISSING` | 单点同时拦截单器件超标（`BL24C16F` 在 `MaxSessions=4`）与多器件总和超标（`BL24C16F @ 0x50` (8) + 兄弟器件 `@ 0x48` (1) = 9 > 默认 `8`），零重复报错 |
| 11 | **可选 `WpPin` 校验**：须 `Direction == GpioDirection.Output`、声明 `ResourceKey("gpio-consumer", wp.Name)`；若 `wp.InitialLevel != GpioLevel.Active` 发射 `ctx.Warning(...)` | `OSCFG_CONFIG_MISSING`（Error/Warning）/ `OSCFG_RESOURCE_CONFLICT` | 拦截输入脚误作 WP 脚、双器件争用同一 WP 脚；并对非 `initialActive: true` 发出启动窗口未保护告警 |

### 5.3 板级声明人体工学（`modules/ICS/boards/ics-stm32h743xi/devicetree/board.cs`）

```csharp
using Memory.Devices.At24cxx;
...
new I2c("i2c4", H743.I2C4)
{
    Scl = H743.PD12, Sda = H743.PD13, SpeedHz = 400_000,
    Devices =
    [
        new At24cxx("eeprom0") { Spec = At24cxxSpec.BL24C16F },
    ],
},
...
public override Aliases Aliases =>
[
    ...
    Alias.Optional("storage", "qspi0"),
    Alias.Optional("eeprom", "eeprom0"),
    ...
];
```

`ics-stm32h743xi` 其余硬件零改动：`qspi0` 与 `eeprom0` 共存 `OS_FAMILY_MTD`，CSConfig 自动将 `g_os_mtd_devs` 扩容为 `[2u]`，生成 `g_os_drv_priv_at24cxx_driver[1u]`，并在 `devices.h` 导出 `OS_ALIAS_EEPROM`。

---

## 6. `mtd_test` 轻量增强与 3 层验证矩阵

### 6.1 `apps/testing/typed_mtd_test/typed_mtd_test_main.c` 增强（零冗余新 App）

既有 `mtd_test`（`CONFIG_TESTING_TYPED_MTD_TEST` 已在 H743 基线启用）仅做三处极简通用增强，同时惠及 NOR Flash 与 EEPROM/FRAM：

1. **`mtd_test [-d <alias>] info`**：容量 `< 1 MB` 时优雅打印 `KB` / `B`（避免 `2048 B` 显示 `0 MB`），并打印 `NO_ERASE=yes/no`；
2. **参数化 `resolve_test_offset()` 与 `mtd_test [-d <alias>] unaligned [offset]` 边界修正**：
   - 将辅助函数签名升级为：
     ```c
     static bool resolve_test_offset(const os_mtd_info *info,
                                     uint32_t window_bytes,
                                     bool has_explicit,
                                     uint64_t explicit_offset,
                                     uint64_t *out_offset)
     ```
     校验 `info->erase_size != 0u && window_bytes != 0u && (window_bytes % info->erase_size) == 0u && info->total_bytes >= (uint64_t)window_bytes`；未指定偏移时默认取 **`offset = info->total_bytes - (uint64_t)window_bytes`**；显式偏移校验 `(offset % info->erase_size) == 0u && offset <= info->total_bytes && (uint64_t)window_bytes <= info->total_bytes - offset`；
   - `cmd_rw` 传入 `window_bytes = info.erase_size`（行为 100% 不变）；
   - `cmd_unaligned` 计算 `window_bytes = max(info.erase_size, info.page_size * 2u)`（向上对齐至 `erase_size` 倍数且 `<= info.total_bytes`）并传入 `resolve_test_offset(&info, window_bytes, ...)`：对 `BL24C16F`（`total=2048, erase=16, page=16`），`window_bytes = 32`，默认基址精确落在 **`0x7E0`（测试区间 `0x7E0..0x7FF`）**，永不越界，且完整运行 `+1/1B`、`+3/(page+3)B`、`+2/(page+1)B` 与左右哨兵保护用例；
3. **新增 `mtd_test [-d <alias>] overwrite [offset]`（含 `< 512 B` 小器件边界保护）**：
   - 检查 `info.caps & OS_MTD_CAP_NO_ERASE`，先写入 Pattern A 并校验，再**不调用 `os_mtd_erase()` 直接就地覆写反相 Pattern B（包含大量 `0 -> 1` 位翻转）** 并逐字节回读比对；
   - 测试长度 `len = (info.total_bytes >= (uint64_t)info.page_size * 2u) ? (info.page_size * 2u) : (uint32_t)info.total_bytes`；
   - 默认偏移保护（兼容 `AT24C01` 128 B / `AT24C02` 256 B 等 `< 512 B` 小器件，零下溢）：
     ```c
     if (!has_offset)
       {
         if (info.total_bytes >= UINT64_C(256) + (uint64_t)len)
           {
             offset = info.total_bytes - UINT64_C(256) - (uint64_t)info.page_size;
           }
         else
           {
             offset = info.total_bytes - (uint64_t)len;
           }
       }
     ```
     对 `BL24C16F`（`total=2048, page=16, len=32`），`2048 >= 288` 命中跨块安全区 **`0x6F0..0x70F`**，一次性同时覆盖**页边界 + `0x56`/`0x57` 256 B I2C 块切换边界 + 免擦直写**，且不触碰低地址区。

### 6.2 三层端到端验证策略

| 验证层 | 测试载体与运行命令 | 必测场景与负面用例 |
| --- | --- | --- |
| **Layer 1：Host Clang ASan C 仿真单测 + 纯头编译** | `modules/Memory/devices/at24cxx/tests/test_at24cxx.c`（接入 `nuttx/drivers/typed/tests/CMakeLists.txt`，新增 `typed_at24cxx` + `typed_at24cxx_no_gpio_check`）+ `arm-none-eabi-gcc -fsyntax-only` 校验 `at24cxx.h` | 1. **1-byte 多地址仿真 (`BL24C16F`, `0x50..0x57`, 2048 B, 16 B 页)**：跨页写（`off=13, len=25`）、跨 256 B 块边界写/读（`off=250, len=20` 横跨 `0x50`→`0x51` 及 `off=2030, len=18` 触达末字节 `2047`）、模拟页回绕陷阱检测（单帧跨页即回绕覆盖并断言失败）；<br>2. **2-byte 大端地址仿真 (`AT24C256`, `0x52`, 32768 B, 64 B 页)**：高地址读写（`off=0x7FC0, len=64`；跨页 `off=0x1035, len=150`）、`>256 B` 分片读（`len=600`）；<br>3. **`AT24C1024` 满页 + 跨 64 KB 块仿真 (`0x50..0x51`, 131072 B, 256 B 页)**：256 B 整页写（覆盖 `tx_buf[2 + 256]` 满容量边界）+ 跨 `0xFFFF → 0x10000` 块切换写/读（`off=0xFF80, len=256`）；<br>4. **免擦覆写 & `os_mtd_erase`**：先写 `0x00` 再不擦直接覆写 `0xFF/0xA5`；`os_mtd_erase` 写入全 `0xFF` 及非页对齐返回 `OS_ALIGNMENT_ERROR`；<br>5. **解耦式 ACK Polling 与 100 Hz 量化时钟仿真**：模拟每次 sleep 推进 10 ms、前 2 次 NACK 第 3 次 ACK 在 `60 ms` 预算内稳健成功；模拟永久 NACK 须在 `t >= page_limit_ns` 完成真实探针后返回 `OS_IO_ERROR`；模拟紧 `caller_deadline` 返回 `OS_TIMEOUT`；模拟 `OS_I2C_ERR_BUS_STUCK` / 非 NACK 错误立即透传不重试；<br>6. **热复位 `probe()` 重试 & 离线检测**：`probe()` 首次 NACK 第二次 ACK 成功；非 NACK 错误立即透传；全 NACK 返回 `OS_NOT_FOUND` 且临时句柄无泄漏；<br>7. **可选 `WP` GPIO 与错误传播**：`probe`/`open`/空闲期间 `WP == ACTIVE`、写/擦期间切 `INACTIVE`、写前解除失败立即中止、无论成功/报错/取消退出必恢复 `ACTIVE`、写成功但恢复 `ACTIVE` 失败时向上透传错误；非 `OUTPUT` 脚拒绝 `probe`；<br>8. **`close()` 超时回滚恢复 + `write_pending` 排空 + 双实例隔离**：模拟 `os_mtd_close()` 超时回滚后，紧接着 `os_mtd_read()`/`os_mtd_write()` 正常成功（无 `abort_requested` 中毒）；模拟 ACK Polling 超时/取消遗留未结算 `t_WR` 后，后续 `read()`/`write()` 自动排空 `write_pending` 成功（且 `write()` 排空期间 `WP` 保持 `ACTIVE`）；同进程并发 `eeprom0 (24C16)` + `eeprom1 (24C256)` 互不串扰；<br>9. **不可信 DTB 负面矩阵 & 零 GPIO 编译检查**：`dev->family != OS_FAMILY_MTD -> OS_TYPE_MISMATCH`、非法 `addr_bytes`/`total_bytes`/`page_size`/未对齐 `i2c_addr` 全被 `probe()` 拒绝；`AT24CXX_FORCE_NO_GPIO=1` 零警告编译。 |
| **Layer 2：CSConfig C# Host 校验、回归与仓库门禁** | `nuttx/tools/CSConfig/Tests/At24cxxChecks.cs` + 全套回归 & Python 门禁 | 1. 零 `.csproj`、零 `ST.`/`stm32`/`HAL_` 字符串与零 SoC 程序集引用守卫；<br>2. **`BL24C16F` 8 地址冲突与单次速率门禁**：主板挂 `BL24C16F @ 0x50` 后，同总线在 `0x51`/`0x54`/`0x57` 任意位置挂第二器件均报 `OSCFG_RESOURCE_CONFLICT`；速率超限仅发射 **1 条** `OSCFG_CLOCK_CONFLICT`（无 8× 刷屏）；<br>3. **多从机 `RequiredI2cSessions` 总和门禁**：`BL24C16F @ 0x50` (8) + 兄弟器件 `@ 0x48` (1) 在默认 `MaxSessions = 8` 下由 `I2cFamily.ValidateBoard()` 拦截报 `OSCFG_CONFIG_MISSING`，调大至 `MaxSessions = 9` 后顺利通过；<br>4. 完整负面矩阵：`Parent is null`（`OSCFG_TOPOLOGY`）、`Spec is null`（不抛 NRE）、基址未对齐（无级联自冲突）、非法 `AddrCount`（不越界循环）、`WpPin` 为 Input 脚报错、双器件共用 `WpPin` 冲突、`WpPin.InitialLevel != Active` 触发 Warning；<br>5. **DSL v3 合约守卫**：`GetHashCode()` 引用语义反射不变量守卫、`BoardProfiles.DiscoverPromptlessDriverSymbols`（全仓可见 `AT24CXX`、限定作用域未选 `Memory.at24cxx` 时不可见）；<br>6. **Gate 1 单固件多板验证**：主板无 EEPROM 但 `Firmware.AlsoSupport = [At24cxx.Support(maxDevices: 1, withGpio: true)]`（以及主板 `BL24C16F` 无 `WpPin`、衍生板换 `AT24C256 + WpPin`），核验双 DTB `firmware-fingerprint` 逐字节一致、`OS_MTD=y`/`OS_I2C=y`/`AT24CXX=y` 只读锁定；<br>7. **真板与全仓回归门禁**：`ics-stm32h743xi` 加载/DTB 解码/`g_os_mtd_devs[2u]`/`g_os_drv_priv_at24cxx_driver[1u]`/`OS_ALIAS_EEPROM`；同步全绿运行 `BootArtifactsChecks.cs`、`BoardProfileChecks.cs`、`QspiFlashChecks.cs`、`OspiFlashChecks.cs`、`I2cFamilyChecks.cs`、`SpiW25qxxChecks.cs`、`InputFamilyChecks.cs`、`DriverInclusionChecks.cs`；以及 Python 门禁 `test_project_init.py`（含 `registry.read_package()` 校验 `modules/Memory/csconfig-package.json`）、`test_module_catalog.py`、`check_architecture_boundaries.py`（全仓扫描 + `--self-test`）、`generate_typed_api_index.py --check`、`check_typed_doc_symbols.py`。 |
| **Layer 3：真板 H743 实硅验证** | `cmake -S . -B build-h743 -G Ninja -DBOARD=ics-stm32h743xi && cmake --build build-h743` + `-fstack-usage` 审计 + 烧录实测 | 1. `lsdev` 显示 `eeprom0` (`mtd`, `READY`, alias `eeprom`) 与 `qspi0` (`mtd`, `READY`, alias `storage`) 双 MTD 共存；<br>2. `mtd_test -d eeprom info`：`total_bytes=2048 (2 KB)`, `erase_size=16 B`, `page_size=16 B`, `NO_ERASE=yes`, `XIP=no`；<br>3. `mtd_test -d eeprom rw`：末页擦除全 `0xFF` → 写入 → 校验 PASS；<br>4. `mtd_test -d eeprom unaligned`：默认 `0x7E0..0x7FF` 窗口下 `+1/1B`、`+3/19B`（跨页）、`+2/17B`（跨页）+ 左右哨兵完好 PASS；<br>5. `mtd_test -d eeprom overwrite`：免擦直接覆写跨 `0x56`/`0x57` 256 B 块边界（`0x6F0..0x70F`）+ 掉电重启回读验证非易失持久性 PASS；<br>6. 同步回归 `mtd_test -d storage info` 确认 Dual-Flash QSPI NOR 无回归，且 `ics-stm32h723zg` 固件零回归。 |

---

## 7. 正交无重叠工作包拆解（`EEPROM-WP1..3`）

| 工作包 | 职责与独占文件范围 | 依赖 | 完成验收标准 |
| --- | --- | --- | --- |
| **`EEPROM-WP1`：内核能力位 + 族包外科更新 + 驱动包 + Host ASan 单测** | • `nuttx/include/nuttx/typed/mtd.h`（仅增 `OS_MTD_CAP_NO_ERASE`）与重生成 `nuttx/Documentation/design/typed-driver-framework/API-INDEX.md`<br>• `nuttx/tools/CSConfig/Hosts/NuttX/Families/MtdFamily.cs`（`Support` 增 `extraConfigSymbols`）<br>• 同步更新 3 处 `MtdFamily.Support` 调用点为命名参数：`modules/Memory/devices/w25qxx/host/W25qxx.cs:184`、`modules/ST/soc/stm32/h7/host/OspiFlash.cs:625`、`modules/ST/soc/stm32/h7/host/QspiFlash.cs:862`<br>• `nuttx/tools/CSConfig/Hosts/NuttX/Families/I2cFamily.cs`（`DefaultMaxSessions`/`MaxSupportedSessions`、`II2cBus.MaxSessions`、`ValidateSlaveRange()`、`II2cDeviceNode.RequiredI2cSessions`、`I2cFamily.ValidateBoard()`）<br>• 新建 `modules/Memory/` 全部文件（`.gitignore`、`csconfig-package.json`、`devices/at24cxx/{module.json,CMakeLists.txt,CSConfig.cs,host/At24cxx.cs,native/include/at24cxx/at24cxx.h,native/at24cxx.c,tests/test_at24cxx.c}`）<br>• `nuttx/drivers/typed/tests/CMakeLists.txt`（接入 `typed_at24cxx` 与 `typed_at24cxx_no_gpio_check`） | 无（Gate A 签收后立即可动工） | `ctest` 下 `typed_at24cxx` + 既有 `typed_mtd_xip` / `typed_i2c_family` / `typed_spi_family` 全绿（Clang ASan 零泄漏、`-Wall -Wextra -Werror` 零警告、`AT24CXX_FORCE_NO_GPIO=1` 通过）；`arm-none-eabi-gcc -fsyntax-only` 纯头校验 `at24cxx.h` 通过；`python nuttx/tools/generate_typed_api_index.py --check` 通过 |
| **`EEPROM-WP2`：CSConfig C# Host 校验、Gate 1 套件与全仓静态门禁** | • 新建 `nuttx/tools/CSConfig/Tests/At24cxxChecks.cs`<br>• 如有既有测试脚本索引同步登记 | `EEPROM-WP1` | `At24cxxChecks.cs` + `BootArtifactsChecks.cs` / `BoardProfileChecks.cs` / `QspiFlashChecks.cs` / `OspiFlashChecks.cs` / `I2cFamilyChecks.cs` / `SpiW25qxxChecks.cs` / `InputFamilyChecks.cs` / `DriverInclusionChecks.cs` 全绿；`test_project_init.py`、`test_module_catalog.py`、`check_architecture_boundaries.py`（全仓 + `--self-test`）、`check_typed_doc_symbols.py` 全绿 |
| **`EEPROM-WP3`：H743 实板集成 + `mtd_test` 增强 + 固件构建与实硅验证** | • `modules/ICS/boards/ics-stm32h743xi/{module.json,devicetree/board.cs}`<br>• `modules/ICS/boards/ics-stm32h743xi/README.md`（同步更新 §4 模块依赖与 `board.cs` 摘要、§5 增补 `mtd_test -d eeprom` 实板验证命令）<br>• `apps/testing/typed_mtd_test/typed_mtd_test_main.c`（`info` 容量单位 + `NO_ERASE`、参数化 `resolve_test_offset` 修正 `unaligned` 边界、新增带 `<512 B` 保护的 `overwrite`） | `EEPROM-WP1`, `EEPROM-WP2` | `ics-stm32h743xi` 完整固件 + DTB 零警告编出、`at24cxx.c` 全部函数 `.su` 栈帧 `< 128 B`、`BootArtifactsChecks.cs` 与既有 `ics-stm32h723zg` 零回归、实板 `mtd_test -d eeprom {info,rw,unaligned,overwrite}` 与 `mtd_test -d storage info` 实测闭环 |

---

## 8. 架构优雅度与铁律自检矩阵

| 审阅维度 | 自检结果 |
| --- | --- |
| **Gate 1 新板子** | 主板预留 `At24cxx.Support()` 后，衍生板自由增删 `At24cxx` 或切换型号/地址/`WpPin`（`DriverConfigSchema` 强制含 `CRefNode(null!)`），零固件重编，指纹一致 |
| **Gate 3 芯片无关器件** | `modules/Memory/` 零 `ST.`/`HAL_` 引用；CSConfig 通用层（`Config`/`Hardware`/`Codegen`）0 行改动 |
| **零向后兼容 / Delete-First** | 无新建平行 `OS_FAMILY_EEPROM`、无新建冗余 `eeprom_test`、无冗余 `block_addr_bits`/`wp_active_low`/`session_open`/`probed`/`mtd_port` 影子字段、无死配置 `AT24CXX_DEBUG` |
| **零 `MAX_N` 静态池与孤儿宏** | `OS_DRIVER_WITH_PRIV` 按实配精确生成实例槽位；`AT24CXX` 进 `CSConfig.cs`，零孤儿 `OS_CFG_*`；`I2cFamily.ValidateBoard()` 以总线级静态核算替代人工猜测 |
| **零大栈临时与热路径零堆** | `tx_buf[258]` 驻 `drv_priv`，全 TU 栈帧 `< 128 B`；`open()` 预开 `addr_count` 个 I2C 会话，I/O 热路径 0 堆分配 |
| **生产级鲁棒性** | 100 Hz NuttX tick 量化免疫（预算与线级 `deadline` 解耦）、`close()` 超时回滚零中毒、跨操作 `write_pending` 自动排空、`WP` 写保护恢复错误显式传播 |
| **真板物理闭环** | 精确匹配 `ics-stm32h743xi` 原理图 `U10 BL24C16F`（`I2C4` `PD12/PD13`, 400 kHz, `WP = GND`, 8 地址独占 `0x50..0x57`） |
