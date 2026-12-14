# `lsdev` NSH 内置强类型设备检视命令设计规格

> **文档状态**：**IMPLEMENTED**（已按 Gate A v2 规范落地实现于 `apps/system/lsdev/` 与 `nuttx/drivers/typed/tests/test_lsdev.c`，并通过 Host Clang ASan、CSConfig 及目标板构建验收）。
> **规范基线**：[PRODUCT-ARCHITECTURE.md](../PRODUCT-ARCHITECTURE.md)（§2、§4.2、§5.10、§6）、[v2-requirements.md](../v2-requirements.md)（DEC-5/13/14/16、R8、Gate 1–8）、[nuttx/AGENTS.md](../../../../AGENTS.md)、[emitter-v3.md](emitter-v3.md)（`lsdev` 在 Emitter v3 之后实施）。
> **一句话定位**：在 `apps/system/lsdev/` 提供一个**外设族无关、零堆分配、零递归、零浮点、芯片/ISA 中立**的 NSH 只读诊断命令，统一替代 `typed_uart_test_main.c` 中重复且过时的平台设备转储代码。

---

## 0. Gate A Round 1 → v2 评审闭环矩阵

| 编号 | 级别 | Round 1 缺陷摘要 | v2 闭环措施 | 章节 |
|---|---|---|---|---|
| `P1-1` | **P1** | Windows UCRT `tmpfile()` 已弃用且写 `C:\` 报 `EACCES` | 改用 `LSDEV_TEST_TMPDIR="${CMAKE_CURRENT_BINARY_DIR}"` 唯一临时文件捕获辅助（`_WIN32` 用 `fopen_s`，POSIX 用 `fopen`）+ `remove()` | §9 |
| `P1-2` | **P1** | 悬空/表外 `d->parent` 解引用 UB / HardFault / ASan SEGV | `find_device_index()` 强制线性指针相等扫描（C11 §6.5.6/§6.5.8）；表外 `d->parent` 绝不解引用，仅转 `uintptr_t` 打 hex；T9 用未映射哨兵指针验证 | §4.1/4.2/4.5, §5, §9 |
| `P1-3` | **P1** | 对齐 Emitter v3 发射器及必填 `.posix_bridge_path` | 指向 `RegistryTableEmitter.cs` 无条件发射 `.posix_bridge_path = {posixBridgeExpr},`；`IFamilyPackage` 对称补 `PosixBridgePathHeader => null` 并接入 `IncludeCollector` | §2.3, §8 |
| `P2-1` | **P2** | 虚构单设备 `Boot note`，实际仅全局 `g_last_boot_error` | 改标 `Last boot err : <msg> (global)`；引用真实 `boot.c` `record_boot_errorf()`（`boot.c:1354`）格式，注明可选设备失败不写入 | §4.5 |
| `P2-2` | **P2** | 栈大小写死 `2048` 跨 ISA 不自适应 | `Kconfig` 用 `default DEFAULT_TASK_STACKSIZE`，`CSConfig.cs` 用 `Symbols.DefaultTaskStacksize.Raw` | §7, §8 |
| `P2-3` | **P2** | `lsdev info` 内存窗口判空、LP64 宽度与 IWYU `dma.h` | 仅 `topo == NULL` 回退 `boot`；`window_count == 0` 诚实输出 `(live, 0)`；防 `windows == NULL && count > 0`；`0x%0*" PRIxPTR` + `GiB/MiB/KiB/B` + 通用 3-bit `rwx`；显式 `#include <nuttx/typed/dma.h>` | §2.2, §4.4 |
| `P2-4` | **P2** | 缺少 `bd->aliases != NULL` 与 `last_boot_error()` 空守卫 | 全路径（含单测桩）显式判 `bd->aliases != NULL` 与 `berr != NULL && berr[0] != '\0'` | §3, §4, §7, §9 |
| `P3-1` | **P3** | §3 step 1 含 `'/'` 语义表述倒置 | 修正为三分支清晰条件 | §3 |
| `P3-2` | **P3** | `cmd_detail` 冗余 `path_buf[112]` + `os_platform_resolve_path` 双路径 | 收敛为单一别名优先 + `os_platform_find_by_name(leaf)` 路径，删 `path_buf[112]`（栈 `~208 B → ~96 B`） | §3, §7 |
| `P3-3` | **P3** | 补齐 `CMakeLists.txt` `PROGNAME` 与 `typed_lsdev` `-Wshadow` | 给出 `apps/system/lsdev/CMakeLists.txt` 与 `typed_lsdev` 精确 CMake 片段 | §8, §9 |
| `P3-4` | **P3** | `cmd_detail` 边界标签未完全枚举 | 明确 `POSIX` 逗号拼接 + `/dev/console (not-ready)`、`Stage : %u (unknown)`、`Driver : (none)`、`provider=?` | §4.5 |
| `P3-5` | **P3** | `check_architecture_boundaries.py` 路径、Gate B 线与 `argc <= 0` | 补全仓库相对路径、Gate B 对齐 `>= 9.5 / 10`、明确 `argc <= 0` / `argv[i] == NULL` 返 `2` | §3, §7, §9 |

---

## 1. 问题定义与非目标

- **为什么不能用 `ls /dev`**：依据 DEC-5 与 `PRODUCT-ARCHITECTURE.md §6`，强类型设备逻辑路径为 `/dev/typed/<name>`（别名 `/dev/typed/<alias>`），且 `fs/inode/fs_typed_namespace.*` **主动禁止**在 VFS `/dev/typed` 下创建 inode。NSH `ls /dev` 仅见极少数 POSIX 桥接节点（如 `/dev/console`、可选 `/dev/sd0`），无法检视拓扑、probe 状态、别名绑定、回退标志与内存窗口。
- **现状缺陷（已由 `lsdev` 取代）**：原 `apps/testing/typed_uart_test/typed_uart_test_main.c` 寄生了过时的平台转储——`family_label()`（原 `L75-98`）手写 `switch` 仅覆盖当前 26 个外设族 `os_family_kind`（`1..26`，加 `OS_FAMILY_NONE = 0`）中的 8 个（其余 18 个外设族折叠为 `"OTHER"`），每增新族都要修补 UART 测试；`cmd_info()`（原 `L179-247`）硬编码 3 个别名（`debug`/`modbus`/`storage`），缺少树视图、单设备详情与内存窗口视图，且 0 设备返回 `1`。
- **非目标**：不做写操作/热插拔/重新 probe/`open`/`ioctl`；不做族专属实时硬件遥测（如 SD CID、DMA 堆碎片、CAN 错误计数）；不在 VFS `/dev/typed` 注册伪文件或新增上游接缝；不使用 `malloc`、递归、VLA、浮点格式化或 ANSI 彩色转义。

---

## 2. 核心架构决策：绝对正交与零硬编码扇出

### 2.1 动态族名解析（零 `switch (family)`）

`lsdev` 严禁手写 `os_family_kind` 到字符串的 `switch` 表：
1. `family == OS_FAMILY_NONE`：返回 `"none"`（与 `NoneFamily.Ref.Name` 一致；固件表跳过 `OS_FAMILY_NONE`，故 `os_platform_find_family(OS_FAMILY_NONE)` 返回 `NULL`）；
2. 其余族：查 `os_platform_find_family(family)`（`<nuttx/typed/platform.h>`，`platform.h:253`），若 `fam != NULL && fam->name != NULL && fam->name[0] != '\0'` 直接返回 `fam->name`（如 `uart`、`block`、`usb_serial`）；
3. 防御兜底（未注册枚举值）：向调用方 `char fam_buf[16]` 格式化 `"fam#%u"`（无全局可变状态）。

新增第 27、28、… 个外设族时，`lsdev` **0 行改动**。仅对封闭平台枚举（`os_device_state`、`os_init_level`、`os_resource_kind`、`os_memory_access`、`os_cache_policy`）提供小型纯函数映射。

### 2.2 极简头文件集合与运行期指纹单一真相源

`apps/system/lsdev/lsdev_main.c` 严格遵守 IWYU（与 `boot.c:6-9` 对齐），仅包含平台与可选 DMA 公开头（加 C11 标准头 `<inttypes.h>` / `<stdbool.h>` / `<stddef.h>` / `<stdint.h>` / `<stdio.h>` / `<string.h>`）：

```c
#ifdef __NuttX__
#  include <nuttx/config.h>
#endif
#include <nuttx/typed/platform.h>
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
#  include <nuttx/typed/dma.h>
#endif
```

- **零**外设族头（无 `block.h` / `uart.h`）、**零** `backend/*.h` 与 `*_storage.h`、**零** `#include "../..."`；
- **零**生成头依赖（无 `<generated/typed/devices.h>` / `<generated/typed/firmware_fingerprint.h>`）：固件指纹直接从 `os_platform_current_boot_desc()->expected_fingerprint[OS_DTB_FINGERPRINT_BYTES]` 逐字节流式输出 64 位小写 hex（由 `OS_FIRMWARE_FINGERPRINT_INIT` 初始化，与 `OS_FIRMWARE_FINGERPRINT_HEX` 逐字节等价），消除构建顺序耦合且支持 Host 单测注入任意指纹。

### 2.3 POSIX 桥接路径发现：Option A vs Option B 裁决

实查代码库确认：**`os_block_get_state_path()` 在 `nuttx/include/nuttx/typed/block.h` 与 `block_{core,bridge,io,vfs,automount}.c` 中并不存在**；即便选 Option A 也须改动 `nuttx/` 新增公开 API。

| 维度 | Option A：应用侧 `#ifdef CONFIG_OS_BLOCK` 调族 API | **Option B（选定）：`os_family_entry.posix_bridge_path` 只读钩子** |
|---|---|---|
| `lsdev` 头文件耦合 | 必须 `#include <nuttx/typed/block.h>` + `#ifdef CONFIG_OS_BLOCK` | **0 个族头文件，0 个 `#ifdef CONFIG_OS_*`** |
| 新增 VFS 桥接族 | 修改 `lsdev_main.c` 增加 `#ifdef` 分支与 include | **`lsdev` 与 `boot.c` 均 0 行改动** |
| 架构一致性 | 违反“通用消费者零族扇出”铁律 | 与 `os_family_entry` 既有 `.reset` / `.post_boot` / `.console_ops`（`platform.h:102-104`）完全同构 |
| `nuttx/` 改动 | `block.h` + `block_{core,bridge,io,vfs,automount}.c` 新增公开 API | `platform.h` +2、`backend/block.h` +1、`block_{core,bridge,io,vfs,automount}.c`（`block_bridge.c`）+22（`boot.c` 0 行） |
| Host 生成器改动 | 0 行 | `Hosts/NuttX/` 5 文件共 +17 行（通用开源模块 0 行） |
| DTB / 指纹 / ABI | 无 | **无**（`os_family_entry` 仅驻留单 ELF 内，不入 FDT 与指纹） |

**裁决：采用 Option B。** 精确契约如下：

1. **`nuttx/include/nuttx/typed/platform.h`**（前置声明 `struct os_device_desc;` 避免 C11 `-Wvisibility` 告警）：
   ```c
   struct os_console_transport_ops;
   struct os_device_desc;

   typedef struct os_family_entry
   {
     ...
     const struct os_console_transport_ops *console_ops;
     const char *(*posix_bridge_path)(const struct os_device_desc *dev);
   } os_family_entry;
   ```
   - **契约**：纯只读、非阻塞、零堆、零 `void *`；返回 NUL 结尾的不可变 POSIX VFS 路径（如 `"/dev/sd0"`，有效至下一次族 `reset()`），未桥接或 `dev->state != OS_DEVICE_STATE_READY` 时返回 `NULL`；调用方禁止修改或释放；`NULL` 钩子表示该族无 VFS 路径桥接。
2. **Console 桥接保持正交**：对比 `d == os_platform_chosen_console()`（`<nuttx/typed/platform.h>`，`platform.h:254`），天然覆盖 `uart`、`usb_serial` 及任意未来 `OS_FAMILY_FLAG_CONSOLE_CAPABLE` 族，`uart.c` / `usb_serial.c` **0 行改动**。
3. **`block` 族实现**（`backend/block.h` 声明 1 行，`block_{core,bridge,io,vfs,automount}.c` 中 `block_bridge.c` 实现）：
   ```c
   const char *os_block_posix_bridge_path(const os_device_desc *dev)
   {
     const os_block_port *port;
     block_sync_priv *priv;
     const char *path = NULL;
     irqstate_t flags;

     if (dev == NULL || dev->family != OS_FAMILY_BLOCK ||
         dev->state != OS_DEVICE_STATE_READY || dev->runtime == NULL ||
         (((uintptr_t)dev->runtime) % _Alignof(os_block_dev)) != 0u)
       {
         return NULL;
       }

     port = &((const os_block_dev *)(uintptr_t)dev->runtime)->port;
     if (!os_block_port_is_ready_acq(port))
       {
         return NULL;
       }

     priv = (block_sync_priv *)(uintptr_t)port->sync_storage;
     flags = spin_lock_irqsave(&priv->sync.session.lock);
     if (block_is_port_ready_locked(port) && port->dev == dev &&
         os_block_port_is_vfs_registered(port) &&
         port->config.vfs_path != NULL && port->config.vfs_path[0] != '\0')
       {
         path = port->config.vfs_path;
       }
     spin_unlock_irqrestore(&priv->sync.session.lock, flags);
     return path;
   }
   ```
   - **生命周期与并发安全**（对齐 `block_bridge.c:929-959` 与 `block_internal.h:131-170`）：入口先通过 `os_block_port_is_ready_acq(port)`（`__ATOMIC_ACQUIRE` 读取 `sync.slot_state`）过滤未就绪槽位，再持 `spin_lock_irqsave(&priv->sync.session.lock)` 二次校验 `block_is_port_ready_locked(port) && port->dev == dev && os_block_port_is_vfs_registered(port)` 后读取 `port->config.vfs_path`（指向不可变 DTB 字符串表，于 `os_block_register_device()` 一次性写入并早于 `READY` 发布）；`block_vfs.c` 在 `CONFIG_DISABLE_MOUNTPOINT` 下保持 `os_block_port_is_vfs_registered(port) == false`，无需 `#ifdef` 即如实反映注册态。
4. **Emitter v3 集成（`P1-3`，非可选字段）**：
   - `IFamilyPackage.cs` 新增两个带默认 `null` 的属性：`string? PosixBridgePathFunction => null;` 与 `string? PosixBridgePathHeader => null;`（与 Emitter v3 `IFamilyPackage.ConsoleOpsHeader => null` 对称，见 `emitter-v3.md` §5.3）；
   - `NuttXFamilyRegistry.cs` 新增 `MapPosixBridgePathFunction(string? familyName)`（未声明时返回 `"NULL"`）；
   - `BlockFamily.cs` 声明 `PosixBridgePathFunction => "os_block_posix_bridge_path"`（`os_block_posix_bridge_path` 已由 `<nuttx/typed/backend/block.h>` 经 `StorageHeader` 导出，故 `BlockFamily.PosixBridgePathHeader` 保持 `null`；未来若某族桥接函数声明于 `StorageHeader` 之外，只需覆盖 `PosixBridgePathHeader`）；
   - `TypedFirmwareEmitter.cs`（组装 `IncludeCollector` + `NuttXIncludeTiers.Classify`）将任意非空 `pkg.PosixBridgePathHeader` 加入 `IncludeCollector`（零文件中部 `extern`）；
   - **`Emitters/Firmware/RegistryTableEmitter.cs`** 在 `g_os_families[]` 的每条记录中**无条件发射** `.posix_bridge_path = {posixBridgeExpr},`（**禁止**省略该字段，否则会静默清零 `BlockFamily` 的钩子）。
5. **`eth` / `usb_net` 与零回归**：`netdev_bridge.c` 注册的是 BSD Socket 网卡名（`eth0`/`usb0`，由 `ifconfig` 展示），非 `/dev/*` VFS 路径，v1 保持 `.posix_bridge_path = NULL`（`eth.c` / `usb_net.c` 0 行改动）。全仓 16+ 份 Host 单测均使用 C11 指定初始化器，新增尾字段自动零初始化为 `NULL`（`-Wall -Wextra -Werror` 0 告警 0 改动）；`UsbCompilerChecks.cs` 中对 `typed_firmware.c` 的 `.console_ops` 子串断言保持兼容；`FirmwareFingerprintEmitter.cs` 与 `*.dtb` 格式 **0 变化**。

---

## 3. CLI 语法、解析语义与退出码

```text
lsdev                  List all typed devices in tabular overview
lsdev tree             Display ASCII parent-child device hierarchy
lsdev aliases          List all firmware aliases and current bindings
lsdev info             Show board, clock, DTB boot state, fingerprint, memory windows
lsdev [--] <target>    Inspect one device by <name>, <alias>, or /dev/typed/<name>
lsdev -h|--help|help   Show this usage message
```

- 保留子命令：`tree`、`aliases`、`info`、`help`、`-h`、`--help`；设备/别名与保留字同名时可用 `lsdev /dev/typed/<name>` 或 `lsdev -- <name>` 消歧。
- 正常输出与帮助写往 `out`（`stdout`）；错误与用法提示写往 `err`（`stderr`）。入口先校验 `out == NULL || err == NULL || argc <= 0 || argv == NULL`，以及待访问位置 `argv[i] == NULL`（`1 <= i < argc`），任一失败立即返回 **`2`**（仅当 `err != NULL` 时打印诊断）。`-h`/`--help`/`help` 仅在 `argc == 2` 时有效；`--` 要求 `argc == 3`；其余 `-*`（含单独 `-`）报未知选项并返回 `2`。

| 退出码 | 含义 | 典型场景 |
|---:|---|---|
| `0` | 成功 | 列表/树/别名/信息输出成功（含已启动但 0 设备）、帮助（即使平台未启动）、成功检视 `READY` / `FAILED` / `UNPROBED` 设备 |
| `1` | 运行期 / 未找到 | `os_platform_current_boot_desc() == NULL`（平台未启动）、未绑定别名、目标不存在 |
| `2` | 用法 / 参数错误 | `out`/`err`/`argv` 为 `NULL`、`argc <= 0`、`argv[i] == NULL`、未知 `-*`（含 `-`）、多余参数（`lsdev tree extra`、`lsdev -h x`）、空目标 `""`、单独 `--`、非法路径（`/dev/sd0`、`/dev/typed/`、`/dev/typed/a/b`） |

**`<target>` 单一解析流水线（`P3-1` / `P3-2`，别名优先，零 `path_buf` 冗余）**：

> **为何不包装 `os_platform_resolve_path()`**：`boot.c` 的 `check_device_ready_locked()`（`boot.c:194`）强制要求 `state == OS_DEVICE_STATE_READY`，否则返回 `OS_UNAVAILABLE` 且置 `*out_dev = NULL`。先调它再回退会复制同一套别名+设备名扫描并白耗 `path_buf[112]` 栈空间。单一路径与 `resolve_alias_locked()` / `resolve_path_locked()`（`boot.c:199-233`）及 `os_platform_resolve_path()`（`boot.c:491-507`）保持**完全相同的别名优先语义**，仅去掉 `READY` 过滤以便诊断故障设备，且天然支持任意长度名称零截断：

1. **语法校验**：拒绝 `arg == NULL || arg[0] == '\0'`（返 `2`）。若前缀为 `"/dev/typed/"` 则取 `leaf = arg + 11u`；否则若含 `'/'` 则返回 `2`；否则取 `leaf = arg`。随后若 `leaf[0] == '\0'` 或 `strchr(leaf, '/') != NULL`，返回 `2`。
2. **别名优先查找**：若 `bd->aliases != NULL`，遍历 `bd->aliases[0..bd->alias_count-1]` 匹配 `ae->alias != NULL && strcmp(ae->alias, leaf) == 0`：
   - `ae->target != NULL`：打印 `ae->target` 详情（覆盖 `READY` / `FAILED` / `UNPROBED`）并返回 **`0`**；
   - `ae->target == NULL`：向 `err` 输出 `lsdev: alias '<leaf>' (family=<fam>, optional|required) is unbound` 并返回 **`1`**（与 `resolve_alias_locked()`（`boot.c:211-218`）一致，不穿透同名物理设备）。
3. **物理设备名查找**：调用 `dev = os_platform_find_by_name(leaf)`：
   - 非 `NULL`：打印 `dev` 详情（覆盖 `READY` / `FAILED` / `UNPROBED`）并返回 **`0`**；
   - `NULL`：向 `err` 输出 `lsdev: device '<arg>' not found` 并返回 **`1`**。

---

## 4. 输出规格与自洽示例

> 下述示例描述同一块芯片中立主板 `demo-board`（10 设备：9 ready / 1 failed；8 别名：7 bound / 1 unbound；9 驱动 / 4 Provider / 7 非 `none` 族），字段 100% 源自真实 C 结构体。所有空指针均安全兜底（`bd->aliases == NULL` 不解引用；`os_platform_last_boot_error()` 判 `err != NULL && err[0] != '\0'`；表外 `d->parent` **绝不解引用**）。

### 4.1 `lsdev`（默认总览表）

双遍动态列宽（零堆、零截断）：第 1 遍求宽并设软上限（`PATH<=24`、`FAMILY<=12`、`STATE<=8`、`STAGE<=5`、`PARENT<=12`、`DRIVER<=24`）；第 2 遍直接流式输出 `/dev/typed/` + `name` 并补空格（无栈路径缓冲）。`PARENT` 列规则：`d->parent == NULL` 输出 `-`；在当前设备表内（`find_device_index(d->parent, count) != LSDEV_IDX_NONE`）输出 `d->parent->name`（空则 `?`）；**表外/悬空 `d->parent` 绝不解引用**，`PARENT` 输出 `?` 并在 `NOTES` 追加 `[orphan]`。`NOTES` 依次流式输出 `alias=<a1>,<a2>`、`-> /dev/console`（非就绪 `console(not-ready)`）、`-> <posix_bridge_path>`、`[orphan]`，为空时省略 `DRIVER` 后空白（无行尾空格）。

```text
PATH                 FAMILY      STATE   STAGE  PARENT  DRIVER                NOTES
/dev/typed/sdram0    none        READY   10     -       soc_sdram_driver      alias=sdram
/dev/typed/tim3      none        READY   20     -       soc_tim_driver
/dev/typed/uart0     uart        READY   30     -       soc_uart_driver       alias=debug -> /dev/console
/dev/typed/bl0       pwm         READY   30     tim3    soc_pwm_driver        alias=bl0
/dev/typed/i2c2      i2c         READY   30     -       soc_i2c_driver
/dev/typed/sd0       block       READY   30     -       soc_sdmmc_driver      alias=sdcard -> /dev/sd0
/dev/typed/emmc0     block       READY   30     -       soc_sdmmc_driver
/dev/typed/usb0      usb_dev     READY   30     -       soc_usb_dev_driver    alias=usb0
/dev/typed/usb_cdc0  usb_serial  READY   40     usb0    os_usb_serial_driver  alias=usb_cdc0
/dev/typed/sensor0   i2c         FAILED  40     i2c2    vendor_sensor_driver  alias=sensor
Total: 10 devices (9 ready, 1 failed, 0 unprobed)
```

已启动但 0 设备时输出表头、`(no devices)` 与 `Total: 0 devices (0 ready, 0 failed, 0 unprobed)`，返 `0`。

### 4.2 `lsdev tree`（纯 ASCII 层次树）

仅用 7-bit ASCII（`|-- `、`` `-- ``、`|   `、`    `）；异常标记 **`[orphan parent=0x%" PRIxPTR "]`**（仅转 `(uintptr_t)d->parent` 打 hex，**绝不解引用**）、`[cycle]`、`[cycle -> <name>]` 及 `` `-- ... (max depth 16 reached) ``。

```text
/dev/typed
|-- sdram0 (none, READY, stage=10) alias=sdram
|-- tim3 (none, READY, stage=20)
|   `-- bl0 (pwm, READY, stage=30) alias=bl0
|-- uart0 (uart, READY, stage=30) alias=debug -> /dev/console
|-- i2c2 (i2c, READY, stage=30)
|   `-- sensor0 (i2c, FAILED, stage=40) alias=sensor
|-- sd0 (block, READY, stage=30) alias=sdcard -> /dev/sd0
|-- emmc0 (block, READY, stage=30)
`-- usb0 (usb_dev, READY, stage=30) alias=usb0
    `-- usb_cdc0 (usb_serial, READY, stage=40) alias=usb_cdc0
```

### 4.3 `lsdev aliases`（动态别名表）

`bd->alias_count == 0u` 时打印 `(no aliases)`；`bd->aliases == NULL && bd->alias_count > 0u` 时打印 `(table unavailable)` 而不解引用。

```text
ALIAS     FAMILY      KIND      TARGET               STATE
debug     uart        required  /dev/typed/uart0     READY
sdram     none        optional  /dev/typed/sdram0    READY
bl0       pwm         optional  /dev/typed/bl0       READY
sdcard    block       optional  /dev/typed/sd0       READY
storage   mtd         optional  (unbound)            -
usb0      usb_dev     optional  /dev/typed/usb0      READY
usb_cdc0  usb_serial  optional  /dev/typed/usb_cdc0  READY
sensor    i2c         optional  /dev/typed/sensor0   FAILED
Total: 8 aliases (7 bound, 1 unbound)
```

### 4.4 `lsdev info`（平台与内存窗口摘要）

- **时钟**：纯整数格式化（整除 `1000000` 附 `(N MHz)`，整除 `1000` 附 `(N kHz)`，零浮点）。
- **内存窗口回退与判空（`P2-3`）**：
  - 在 `#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)` 下先调用 `topo = os_dma_get_memory_topology()`；
  - 若 `topo != NULL`：取 `source = "live"`、`windows = topo->windows`、`win_count = topo->window_count`（当 `win_count == 0u` 时诚实输出 `Memory windows (live, 0):` 与 `  (none)`，不悄悄回退掩盖空实时拓扑）；
  - 仅当 `topo == NULL`（或未启用 `CONFIG_OS_DMA`）时回退 `source = "boot"`、`windows = os_platform_memory_windows(&win_count)`；
  - 若 `windows == NULL && win_count > 0u`，打印 `  (table unavailable)` 而不解引用；
  - *并发保证*：`os_dma_get_memory_topology()`（`dma.h:242-244`、`dma_topology.c:1047`）将当前 `dma_topo_view` 钉住为永久不可变已暴露视图并返回该指针（线程态与 ISR 态均安全）；后续 `os_dma_update_window_policy()`（`dma.h:323-326`、`dma_topology.c:1096`）仅在视图尚未暴露时原地更新标量字段，一旦已暴露则走写时复制（copy-on-write，需线程上下文）克隆新视图并退役旧视图，绝不就地改写已暴露视图内容；`os_dma_reset()` 仅在无并发读者的复位/测试清理期运行。
- **跨 ISA 格式化**：`CPU_BASE` / `DMA_BASE` 使用 `0x%0*" PRIxPTR`（宽度 `w = (int)(sizeof(uintptr_t) * 2u)`：ILP32 为 8 位 hex、LP64 为 16 位 hex，表头同步按 `2 + w` 补齐，零 `#ifdef`）；`SIZE` 整数单位阶梯为 `GiB`（`1ULL<<30`）→ `MiB`（`1ULL<<20`）→ `KiB`（`1ULL<<10`）→ `B`（`0` 记 `0 B`）；`ACCESS` 按通用 3-bit 掩码逐位输出 `r/-`、`w/-`、`x/-`（完整覆盖全部 8 种组合 `---`..`rwx`）；`CACHE` 为 `nc`/`wt`/`wb`/`?`。

```text
Board           : demo-board
System clock    : 480000000 Hz (480 MHz)
DTB source      : external flash (flags=0x00000000)
Fingerprint     : 3a9f7c10e4b2085d91c34f67a8e012b45d6e7f8091a2b3c481d04e6b22c9a711
Console         : /dev/typed/uart0 -> /dev/console
Devices         : 10 (ready=9, failed=1, unprobed=0)
Aliases         : 8 (bound=7, unbound=1)
Tables          : drivers=9, providers=4, families=7
Memory windows (live, 3):
  NAME       CPU_BASE    DMA_BASE    SIZE                 ACCESS  CACHE  LINE  MASTERS
  DTCM       0x20000000  0x20000000  0x00020000 (128 KiB) rw-     nc     0 B   0x0000000000000000
  AXI_SRAM   0x24000000  0x24000000  0x00080000 (512 KiB) rwx     wb     32 B  0x00000000000000ff
  EXT_SDRAM  0xd0000000  0xd0000000  0x02000000 (32 MiB)  rwx     wb     32 B  0x000000000000003f
```

`OS_BOOT_FLAG_FALLBACK_DTB` 显示 `fallback (embedded default)`；`OS_BOOT_FLAG_FINGERPRINT_MISMATCH` 追加 `[fingerprint-mismatch]`；`os_platform_last_boot_error()` 非 `NULL` 且非空时追加 `Last boot err   : <msg>`。

### 4.5 `lsdev <target>` 与 `lsdev -h`

```text
$ lsdev sdcard
Path          : /dev/typed/sd0
Compatible    : vendor,soc-sdmmc
Family        : block (id=5)
State         : READY
Stage         : 30 (bus)
Parent        : (root)
Driver        : soc_sdmmc_driver (hw_cfg=24 B, priv=128 B)
Aliases       : sdcard (optional)
POSIX         : /dev/sd0
Children      : (none)
Resources     : 3 (clock=1, pin=1, irq=1, dma=0)
  [0] clock  provider=soc_rcc      cfg=16 B
  [1] pin    provider=soc_pinctrl  cfg=12 B
  [2] irq    provider=soc_irq      cfg=8 B

$ lsdev sensor0   # FAILED 设备诊断仍返回 exit 0（可选设备失败通常不写入全局错误）
Path          : /dev/typed/sensor0
Compatible    : vendor,temp-sensor
Family        : i2c (id=3)
State         : FAILED
Stage         : 40 (external)
Parent        : /dev/typed/i2c2
Driver        : vendor_sensor_driver (hw_cfg=12 B, priv=32 B)
Aliases       : sensor (optional)
POSIX         : (none)
Children      : (none)
Resources     : 1 (clock=0, pin=0, irq=1, dma=0)
  [0] irq    provider=soc_irq      cfg=8 B
```

- **全局错误诚实标注（`P2-1`）**：`boot.c:73` 仅维护**单一全局** `g_last_boot_error[160]`（可选设备 probe 失败不会写单设备错误信息）。仅当 `dev->state != OS_DEVICE_STATE_READY` 且 `berr = os_platform_last_boot_error()` 非 `NULL` 非空时追加一行：
  `Last boot err : required alias '<alias>' target device failed to probe (global)`（如 `boot.c:1354` / `1363` `record_boot_errorf()` 真实记录）。
- **边界标签（`P1-2` / `P3-4`）**：`Path` 缺名用 `?`；`Compatible` 为 `NULL`/空用 `(none)`；`Stage` 未知值用 `%" PRIu32 " (unknown)`；`Parent` 表外悬空指针用 `(orphan 0x%" PRIxPTR ")`（**绝不解引用**）；`Driver` 在 `dev->driver == NULL` 时用 `(none)`（`driver->name == NULL` 用 `?`）；`POSIX` 将控制台（就绪 `/dev/console`、未就绪 `/dev/console (not-ready)`）与非空 `posix_bridge_path(dev)` 以 `", "` 拼接，均无则 `(none)`；`Resources` 未知 `kind >= 4` 归入 `other` 并打印 `kind#%u`（零越界），`r->provider == NULL || r->provider->symbol == NULL || r->provider->symbol[0] == '\0'` 打印 `provider=?`，`resources == NULL && resource_count > 0` 打印 `(table unavailable)`；**绝不**解引用或打印 `hw_config`、`family_config`、`runtime`、`drv_priv`、`r->config`。
- `lsdev -h` / `--help` / `help` 输出 §3 用法块 + `Exit: 0=ok, 1=runtime/not-found, 2=usage`，返 `0`。

---

## 5. 迭代式防环有界深度 `lsdev tree` 算法

每个 `os_device_desc` 仅有单一 `parent` 指针（出度 `<= 1`），构成**函数图**。**`find_device_index(target, count)` 强制采用线性指针相等扫描**（`os_platform_device_at(k) == target`，严禁指针相减或 `<`/`>=` 关系比较，避免 C11 §6.5.6/§6.5.8 对无关指针的 UB），找不到即返回 `LSDEV_IDX_NONE` 且**永不解引用 `target`**。借助 **Floyd 龟兔判圈算法**，可在 **`O(1)` 额外栈、零 `malloc`、零 VLA、零 `MAX_N` 上限**下对任意节点分类（涵盖孤立环 `A <-> B` 与附着尾节点 `C -> A`）：

```c
#define LSDEV_TREE_MAX_DEPTH 16u
#define LSDEV_IDX_NONE       UINT32_MAX

typedef struct lsdev_tree_frame
{
  uint32_t parent_idx; /* LSDEV_IDX_NONE = 虚拟根 /dev/typed */
  uint32_t next_idx;   /* 下一个候选下标 [0..count) */
} lsdev_tree_frame;    /* ILP32 / LP64 恒为 8 B */

_Static_assert(LSDEV_TREE_MAX_DEPTH <= 32u, "branch_mask requires <= 32 levels");

typedef enum lsdev_root_kind
{
  LSDEV_ROOT_NONE = 0u, LSDEV_ROOT_NORMAL = 1u,
  LSDEV_ROOT_ORPHAN = 2u, LSDEV_ROOT_CYCLE = 3u
} lsdev_root_kind;
```

- **终止性证明**：设 `idx` 到环入口步数为 $\mu$、环长为 $\lambda$（$\mu + \lambda \le N, \lambda \ge 1$）。龟兔相遇于最小正整数倍 $k = \lambda \lceil \mu / \lambda \rceil$（$\mu = 0$ 时 $k = \lambda \le N$；$\mu \ge 1$ 时 $k \le \mu + \lambda - 1 < N$）。`for (step = 0u; step < count; step++)`（无 `UINT32_MAX + 1u` 回绕）必然终止。相遇点 `slow` 必在环上；绕环一周（至多 `count` 步）求最小下标 `min_idx` 与 `saw_idx`，仅 `saw_idx && idx == min_idx` 返回 `LSDEV_ROOT_CYCLE`。每环恰有 **1** 个唯一入口；环外尾节点 `saw_idx == false`，在 DFS 展开环节点时被正常打印一次。
- **迭代主循环**：
  1. `stack[0] = { LSDEV_IDX_NONE, 0u }`, `depth = 0u`, `branch_mask = 0u`。
  2. `find_next_child(parent_idx, next_idx, count)`：`depth == 0` 匹配 `classify_root(j) != NONE`；`depth > 0` 匹配 `parent_index_of(j) == parent_idx`。无结果则 `if (depth == 0u) break; depth--; continue;`。
  3. 推进 `stack[depth].next_idx = (cur < count - 1u) ? (cur + 1u) : count`，前瞻 `has_more` 决定 `|-- ` 或 `` `-- ``。
  4. 按 `branch_mask` 位 `0..depth-1` 打印 `|   ` / `    ` 与当前连线。
  5. 若 `depth > 0u && is_ancestor(stack, depth, cur)`（扫 `k = 1..depth`，至多 15 项）：打印 `<name> [cycle -> <name>]` 且**不压栈**。
  6. 否则打印节点行（孤儿标 `[orphan parent=0x%" PRIxPTR "]` 绝不解引用；环入口标 `[cycle]`）；若 `cur` 有子节点：置 `branch_mask` 位 `depth` 为 `has_more`；`depth + 1u < LSDEV_TREE_MAX_DEPTH` 时压入 `stack[++depth] = { cur, 0u }`，否则打印 `0..depth` 祖先连线 + `` `-- ... (max depth 16 reached) ``。
- **复杂度**：栈 `16 × 8 B = 128 B`（ILP32/LP64 一致）；最坏时间 `O(N^2)`（典型 `N <= 64` 于 MCU 上 `< 0.1 ms`）。

---

## 6. 去重与先删除（Delete First）

全仓检索确认：**零** C / C# / Python 测试断言 `=== Typed Platform Runtime (/dev/typed) ===` 或 `typed_uart_test info`；`state_label()`、`family_label()` 与 `#include <generated/typed/firmware_fingerprint.h>`（`L7`）仅用于 `typed_uart_test_main.c:cmd_info()`。

在 `apps/testing/typed_uart_test/typed_uart_test_main.c` 直接删除（净删 **~110 LOC**）：
- 删除 `L7` 生成头 include、`L60-73` `state_label()`、`L75-98` `family_label()`、`L179-247` `cmd_info()`、`L898-901` `"info"` 分支，更新 `L923` `Usage:`；
- `cmd_selftest()`（`L666`）改为 4 行前置检查（`os_platform_device_count() == 0u` 提示 `run 'lsdev info'` 并返 `1`）+ 1 行 UART 自测标题；
- `typed_sdram_test` / `typed_sdmmc_test` / `typed_can_test` 等的 `cmd_info()` 检视族专属硬件/堆状态，予以保留。

---

## 7. 嵌入式安全、跨 ISA 纪律与栈预算

- **硬性不变量**：零堆 / 零递归 / 零 VLA / 零浮点 / 零大栈临时体（`cpp-no-large-stack-temporaries`）；零 `void *`（`DEC-16`）；零 `#include "../..."`；ILP32/LP64 及大小端安全（`PRIu32`/`PRIx32`/`PRIu64`/`PRIx64`/`PRIxPTR`，`size_t` 转 `(uint64_t)`）；全路径空指针与 `argc <= 0` / `argv[i] == NULL` 防御；严禁解引用表外 `d->parent`；100% 芯片/SoC/ISA 中立。

| 函数 | 主要局部变量 | ILP32 (`-Og`) | LP64 (`-Og`) | 备注 |
|---|---|---:|---:|---|
| `main` / `lsdev_run` | `cmd`, `bd`, saved regs | ~16 / ~40 B | ~32 / ~64 B | 单层派发 |
| `cmd_list` | `widths[6]`, `fam_buf[16]`, 计数器 | ~112 B | ~160 B | 流式输出 `PATH` 与 `NOTES` |
| `cmd_tree` | `stack[16]` (128 B), `fam_buf[16]`, 状态字 | **~208 B** | **~240 B** | **唯一最坏单帧**（无递归） |
| `find_next_child` / `classify_root` | 游标 `slow/fast/f1/step/cur/min_idx` | ~32 / ~48 B | ~48 / ~64 B | Floyd 判圈叶子 |
| `cmd_aliases` / `cmd_info` | `widths[4]`, `fam_buf[16]`, `access_str[4]` | ~88 / ~88 B | ~128 / ~128 B | 指纹逐字节流式输出（省 65 B） |
| `cmd_detail` | `fam_buf[16]`, `res_counts[4]`, `res_other` | **~96 B** | **~128 B** | 删除 `path_buf[112]` 后栈减半 |
| `print_device_notes` | 计数器、标志、指针 | ~48 B | ~64 B | 零字符串缓冲 |

- **最坏自身调用链（ILP32 `-Og`）**：`main (16) + lsdev_run (40) + cmd_tree (208) + find_next_child (32) + classify_root (48) = ~344 B`（单帧峰值 `~208 B < 256 B`）。叠加无浮点 NuttX `fprintf()`（`~450–600 B`）整任务峰值 **`< 1000 B`**——即便在 2048 B 最小栈上仍有 > 50% 余量。默认配置采用 NuttX 跨 ISA 惯例 **`DEFAULT_TASK_STACKSIZE`**（`P2-2`，自动随 ILP32/LP64 缩放；当前两块板均为 `4096 B`，余量 > 75%）。Gate B 以 `-fstack-usage`（`.su`）实测核验。

---

## 8. 精确文件清单与最小化构建集成

| 文件 | 操作 | 预估 LOC | 说明 |
|---|---|---:|---|
| `apps/system/lsdev/Kconfig` | 新增 | ~30 | `if TYPED_DRIVER_FRAMEWORK`；`bool SYSTEM_LSDEV`（`default n`）、`PROGNAME="lsdev"`、`PRIORITY=100`、`STACKSIZE=DEFAULT_TASK_STACKSIZE` |
| `apps/system/lsdev/CSConfig.cs` | 新增 | ~37 | `Nuttx.ConfigDescriptions.Apps.System.Lsdev.LsdevMenu`（`.Default(static () => Symbols.DefaultTaskStacksize.Raw)`）；自动发现，不改 `ApplicationMenus.cs` / `SidecarIndex.g.cs` |
| `apps/system/lsdev/CMakeLists.txt` | 新增 | ~12 | `nuttx_add_application(NAME ${CONFIG_SYSTEM_LSDEV_PROGNAME} ...)`，含 `-Wall -Wextra -Werror -Wshadow` |
| `apps/system/lsdev/Makefile` & `Make.defs` | 新增 | ~18 / ~8 | 对齐 `apps/system/` 上游规范（wildcard 自动收录） |
| `apps/system/lsdev/lsdev_main.c` | 新增 | 1,481 | `lsdev_run` + `#ifndef LSDEV_HOST_TEST` `main`（实装行数） |
| `nuttx/include/nuttx/typed/platform.h` | 修改 | +2 | 前置声明 `struct os_device_desc;`；`os_family_entry` 尾增 `posix_bridge_path` |
| `nuttx/include/nuttx/typed/backend/block.h` | 修改 | +1 | 声明 `os_block_posix_bridge_path` |
| `nuttx/drivers/typed/block/block_{core,bridge,io,vfs,automount}.c`（`block_bridge.c`） | 修改 | +22 | 实现 `os_block_posix_bridge_path` |
| `nuttx/tools/CSConfig/Hosts/NuttX/Families/IFamilyPackage.cs` | 修改 | +3 | `PosixBridgePathFunction => null` 与 `PosixBridgePathHeader => null` |
| `nuttx/tools/CSConfig/Hosts/NuttX/Families/NuttXFamilyRegistry.cs` | 修改 | +5 | `MapPosixBridgePathFunction()` |
| `nuttx/tools/CSConfig/Hosts/NuttX/Families/BlockFamily.cs` | 修改 | +2 | `PosixBridgePathFunction => "os_block_posix_bridge_path"` |
| `nuttx/tools/CSConfig/Hosts/NuttX/Emitters/TypedFirmwareEmitter.cs` | 修改 | +4 | 若 `pkg.PosixBridgePathHeader` 非空，加入 `IncludeCollector` |
| `nuttx/tools/CSConfig/Hosts/NuttX/Emitters/Firmware/RegistryTableEmitter.cs` | 修改 | +3 | `g_os_families[]` **无条件**发射 `.posix_bridge_path = {posixBridgeExpr},` |
| `apps/testing/typed_uart_test/typed_uart_test_main.c` | 修改 | **-110** | Delete First 删除重复 `family_label` / `state_label` / `cmd_info` 与 `info` |
| `modules/ICS/boards/ics-stm32h743xi/configs/nsh.csconfig` | 修改 | +1 | `"CONFIG_SYSTEM_LSDEV": true` |
| `modules/ICS/boards/ics-stm32h723zg/configs/nsh.csconfig` | 修改 | +1 | `"CONFIG_SYSTEM_LSDEV": true` |
| `nuttx/boards/sim/sim/sim/configs/nsh/defconfig` | **不改** | **0** | 上游非强类型基线，未启 `TYPED_DRIVER_FRAMEWORK`，无 `board.cs`/`typed_firmware.c`；自动门控关闭，保留作回归目标 |
| `nuttx/drivers/typed/tests/test_lsdev.c` | 新增 | 948 | Clang ASan 独立单测（目标名 `typed_lsdev`，T1–T13 共 13 组用例，实装行数） |
| `nuttx/drivers/typed/tests/CMakeLists.txt` | 修改 | +10 | 注册 `typed_lsdev`（见 §9） |
| `nuttx/drivers/typed/tests/test_block_family.c` | 修改 | +25 | 验证真实 `os_block_posix_bridge_path()` |
| `nuttx/Documentation/design/typed-driver-framework/API-INDEX.md` | 生成 | ~+2 | Gate B 由 `generate_typed_api_index.py` 同步 |

- **零侵入面**：`apps/system/{CMakeLists.txt,Makefile,Make.defs}`、`boot.c`、`CSConfig/{Config,Hardware,Codegen,Hosting,Cli,Wpf}/`、`nuttx/boards/sim/` 及上游 `sched/`/`fs/`/`mm/`/`net/`/`libs/`/`arch/` 均 **0 行改动**；`apps/system/lsdev` 未被 `product-scope.json` 排除，兼容 `convert.py --sync-upstream`。

```kconfig
if TYPED_DRIVER_FRAMEWORK
config SYSTEM_LSDEV
	bool "'lsdev' typed device inspector"
	default n
	---help---
		Enable the NSH 'lsdev' command for inspecting runtime /dev/typed
		devices, topology tree, aliases, POSIX bridges, boot metadata,
		and memory windows.
if SYSTEM_LSDEV
config SYSTEM_LSDEV_PROGNAME
	string "Program name"
	default "lsdev"
config SYSTEM_LSDEV_PRIORITY
	int "lsdev task priority"
	default 100
config SYSTEM_LSDEV_STACKSIZE
	int "lsdev stack size"
	default DEFAULT_TASK_STACKSIZE
endif # SYSTEM_LSDEV
endif # TYPED_DRIVER_FRAMEWORK
```

```cmake
# apps/system/lsdev/CMakeLists.txt
if(CONFIG_SYSTEM_LSDEV)
  nuttx_add_application(
    NAME ${CONFIG_SYSTEM_LSDEV_PROGNAME}
    SRCS lsdev_main.c
    STACKSIZE ${CONFIG_SYSTEM_LSDEV_STACKSIZE}
    PRIORITY ${CONFIG_SYSTEM_LSDEV_PRIORITY}
    COMPILE_FLAGS -Wall -Wextra -Werror -Wshadow)
endif()
```

---

## 9. Host 测试与 Gate B 验收矩阵

- **可测试性接缝**：`int lsdev_run(int argc, char *const argv[], FILE *out, FILE *err);`（`main` 的 `char **` 按 C11 §6.5.16.1 隐式转换，零强转、零 `-Wcast-qual` 告警）。`test_lsdev.c` 直接编译同一份 `lsdev_main.c`（零拷贝、零 `../`），提供 11 个只读 `os_platform_*` + 1 个 `os_dma_get_memory_topology` 桩函数。
- **跨平台流捕获（`P1-1`，禁用 `tmpfile()`）**：Windows MSVC UCRT `tmpfile()` 既带 `__declspec(deprecated)`（触 `-Werror`）又尝试在 `C:\` 根目录建文件（非提权 Shell 报 `EACCES`）。`test_lsdev.c` 内置极简静态捕获辅助：基于编译宏 `LSDEV_TEST_TMPDIR` 构造按用例递增的唯一临时文件路径（`<dir>/lsdev_cap_<seq>_out.txt`），在 `_WIN32` 上用 `fopen_s(&fp, path, "w+b")`、在 POSIX 上用 `fopen(path, "w+b")`（零 `_CRT_SECURE_NO_WARNINGS`，纯 `-std=c11`），测试后 `rewind()`/`fread()`、`fclose()` 并 `remove(path)`。

```cmake
# nuttx/drivers/typed/tests/CMakeLists.txt
typed_add_host_test(
  NAME typed_lsdev
  SOURCES test_lsdev.c "${REPO_ROOT}/apps/system/lsdev/lsdev_main.c"
)
target_compile_definitions(typed_lsdev PRIVATE
  LSDEV_HOST_TEST=1
  LSDEV_TEST_TMPDIR="${CMAKE_CURRENT_BINARY_DIR}"
)
target_compile_options(typed_lsdev PRIVATE -Wshadow)
```

| 编号 | 目标 | 场景与核心断言 |
|---|---|---|
| T1 | `typed_lsdev` | 未启动（`boot_desc == NULL`）：查询子命令返 `1`，`last_boot_error()` 为 `NULL`/空/非空均安全；`-h`/`--help`/`help` 返 `0` |
| T2 | `typed_lsdev` | 0 设备 / 0 别名：`lsdev` / `tree` / `aliases` 均返 `0`，打印 `(no devices)` / `(no aliases)` |
| T3 | `typed_lsdev` | 混合 `READY`/`FAILED`/`UNPROBED`、`OS_FAMILY_NONE` -> `none`、未注册族 -> `fam#99`、多别名 `alias=a,b` |
| T4 | `typed_lsdev` | 控制台 `-> /dev/console`、非就绪控制台 `console(not-ready)`、桥接块 `-> /dev/sd0`、纯裸块无 `->`、双桥接逗号拼接 |
| T5 | `typed_lsdev` | `lsdev aliases`：`required`/`optional`、`(unbound)`、`OS_FAMILY_NONE` 别名、`aliases == NULL && alias_count > 0` 打印 `(table unavailable)` |
| T6 | `typed_lsdev` | `lsdev info`：整 MHz/kHz/非整频率、`FALLBACK_DTB \| FINGERPRINT_MISMATCH`、64 位小写指纹、`live`（含 `window_count == 0` 输出 `(live, 0)`）vs `topo == NULL` 回退 `boot`、`windows == NULL && count > 0`、`GiB/MiB/KiB/B`、全部 `rwx` 组合 |
| T7 | `typed_lsdev` | `lsdev <target>`：裸名 / 别名 / `/dev/typed/<name>` / `-- tree`；`FAILED` 与 `UNPROBED`（含经别名）返 `0`；非空全局错输出 `Last boot err : ... (global)`，空时不输出；边界标签 `Stage : 25 (unknown)`、`Driver : (none)`、`provider=?` |
| T8 | `typed_lsdev` | `lsdev <target>` 失败：未绑定别名（即使存在同名设备）返 `1` 提示 `unbound`；未知目标返 `1` |
| T9 | `typed_lsdev` | `lsdev` / `tree` / `<target>` 悬空孤儿 `parent`：传入对齐的**未映射哨兵指针** `(const os_device_desc *)(uintptr_t)0xdeadbee0u`，ASan 下零崩溃，分别输出 `?`+`[orphan]`、`[orphan parent=0xdeadbee0]`、`(orphan 0xdeadbee0)` |
| T10 | `typed_lsdev` | `lsdev tree` 环检测：自环 `A->A` 与带尾双环 `C->A<->B` 均终止，每节点主条目恰打印 1 次，回边 `[cycle -> A]` |
| T11 | `typed_lsdev` | `lsdev tree` 深度截断：20 层链在第 16 层停止并输出 `` `-- ... (max depth 16 reached) `` |
| T12 | `typed_lsdev` | 超长名与空字段：120 字节名零截断；`resources == NULL && resource_count == 3`、未知 `kind=9`、`bd->aliases == NULL`、`last_boot_error() == NULL`、`name == NULL` 零崩溃 |
| T13 | `typed_lsdev` | 用法与空参错误：`out == NULL`、`err == NULL`、`argc <= 0`、`argv == NULL`、`argv[1] == NULL`、`-`、`-z`、`--bad`、`-h x`、`tree extra`、`""`、`--`、`/dev/sd0`、`/dev/typed/`、`/dev/typed/a/b` 均返 `2` |
| T14 | `typed_block_family` | 真实 `os_block_posix_bridge_path()`：桥接返 `"/dev/sd0"`；纯裸块 / `FAILED` / `UNPROBED` / `NULL` / 未对齐 / `reset()` 后返 `NULL` |

**交付门禁**：(1) Host Clang ASan 全绿（`-Wall -Wextra -Werror -Wshadow`）；(2) CSConfig C# 测试全绿（含 `RegistryTableEmitter` 无条件发射 `.posix_bridge_path` 及 `PosixBridgePathHeader` 断言）；(3) `python -B nuttx/tools/CSConfig/Tests/check_architecture_boundaries.py`、`python -B nuttx/tools/generate_typed_api_index.py --check`、`python -B nuttx/tools/check_typed_doc_symbols.py` 全绿；(4) 三目标构建全绿（`ics-stm32h743xi`、`ics-stm32h723zg` 启用 `SYSTEM_LSDEV`，`sim:nsh` 回归关闭零破坏）；(5) `.su` 核验单帧 `< 256 B`；(6) 独立 **Gate B 设计评审委员会** **`>= 9.5 / 10 APPROVE`**（`0 P0 / 0 P1`）。
