# 强类型零堆 I/O 多路复用引擎（`os_waitset`）设计规范

> **文档状态**：**Design Specification v2**（已闭环 Gate A Round 1 全部 20 项评审意见：1 P0 / 8 P1 / 6 P2 / 5 P3，待 Gate A Round 2 终审）
> **对齐基线**：[PRODUCT-ARCHITECTURE.md](../PRODUCT-ARCHITECTURE.md)、[v2-requirements.md](../v2-requirements.md)（DEC-1..17）、[nuttx/AGENTS.md](../../../../AGENTS.md)、[designs/timer.md](timer.md)（栈局部等待者零 UAF / 锁序约定）、[designs/rtc.md](rtc.md)（多观察者 Detach → Drain 契约）
> **模块定位**：强类型驱动框架核心运行时原语（**非硬件外设族**）——不新增 `OS_FAMILY_*`、不新增 `os_error_domain`（复用 `OS_DOMAIN_CORE = 1u`）、不修改 `boot.c` / `dtb_decode.c` / `NuttXFamilyRegistry.cs` / 上游 NuttX 核心、**零修改任何 `modules/` 芯片或片外器件驱动**。
> **核心原则**：**零 VFS · 零 `fd` · 零堆分配（`malloc`）· 零裸 `void*` · 零 `MAX_N` 静态上限 · 零后台框架线程 · $O(1)$ ISR 安全发信 · $O(k)$ 公平 FIFO 就绪队列消费 · 零丢边沿 / 零丢唤醒 · 多等待者栈局部零 UAF 会合协议 · 无损原生族事件位掩码 · 头文件纯 `static inline` 全 17 个产事件外设族正交适配器（零未用符号链接膨胀）· 精确 24 B 零填充 Blittable ABI（原生支持 .NET NativeAOT `async`/`await`）**。

### 修订历史（v1 → v2 Gate A Round 1 闭环清单）

| 评审意见编号 | 严重度 | 闭环内容摘要 | 对应章节 |
|---|---|---|---|
| `R2-P0-1`、`R1-P1-3` | P0 / P1 | `.NET NativeAOT` P/Invoke 绑定实际导出 C 符号 `os_waitset_signal`（替换 `static inline` 的 `os_waitset_user_signal`）；补充 `[StructLayout(LayoutKind.Sequential)] OsDeadline` 严格对齐 `os_deadline`；明确核心导出符号直连 P/Invoke 与外设族绑定走极小 C 胶水 TU | §5、§5.1 |
| `R1-P1-1`、`R2-P1-5` | P1 | `os_waitset_<fam>_unbind()` 严格 Fail-Closed：仅白名单放行 `OS_OK` / `OS_NOT_FOUND`（移除 `OS_UNAVAILABLE`）；全族 `set_listener` / `remove_watcher` 在会话处于关闭态（`closing`）或复位态时一律返回 `OS_CANCELLED`，对 `OS_CANCELLED`、`OS_UNAVAILABLE`、`OS_INVALID_CONTEXT` 及任何其他错误一律 Fail-Closed，绝不提前 `detach` 或清 `bound`；并校验 `os_waitset_detach()` 返回值 | §3.4、§4.3 |
| `R1-P1-2` | P1 | `waitset.h` 全部外部 C 函数原型严格置于 `static inline` 辅助函数之前；WP2 同步修复 `nuttx/tools/generate_typed_api_index.py`（修复 `static inline` 语句边界及既有 `os_dac_listener` 吞并缺陷并索引公开 `static inline` API）；WP3 纳入三大文档/架构门禁脚本 | §2.3、§7 |
| `R2-P1-2` | P1 | 明确 `os_waitset_wait()` 会合后三步精确状态机（中止优先 → 收割 + 接力唤醒 → 仅在无就绪且无 `wake_pending` 时判超时或重入队） | §3.3 |
| `R2-P1-3` | P1 | 明确 `os_waitset_abort()` 锁外批量唤醒循环必须在 `nxsem_post(&cur->sem)` 前保存 `next` 并清空 `cur->next/prev`（对齐 `core.c:943-949`，零栈 UAF） | §2.4、§3.3 |
| `R2-P1-4` | P1 | 全 API 锁前 `magic` 快检 + 锁内复检；`signal`/`rearm`/`detach` 锁前读取 `ep->ws` + 锁内 `magic && ep->ws == ws` 双检；四步销毁协议补齐软件信号/`wake`/`abort` 静默前置；§5.1 强制要求 `CancellationTokenRegistration.Dispose()` 同步排空后再 `detach`/`destroy` | §2.4、§3.3、§3.4、§5.1 |
| `R2-P1-6` | P1 | 全部 16 个带 `event_mask` 适配器严格校验未知位 `(event_mask & ~(uint32_t)OS_<FAM>_EV_ALL) != 0u`（含 `OS_RTC_EV_ALL_ALARMS` 实仓精确宏名）并返回 `OS_INVALID_ARGUMENT` | §4.1、§4.2、§4.3 |
| `R1-P2-1` | P2 | `typed_waitset_link_iso` 明确精确源文件集合（`core.c + waitset.c + platform/{dtb_decode,boot,dma_topology,dma_heap,dma_map}.c + uart.c + timer.c`，排除其余 15 个产事件族 `.c`） | §6.1、§6.2、§7 |
| `R1-P2-2`、`R2-P2-8`、`R1-P3-8` | P2 / P3 | 明确收割优先级 `aborted > wake_pending > ready_head`；线程态所有非 `OS_OK` 返回均清零 `*out_count = 0u`（`OS_INVALID_CONTEXT` 绝不触碰）；写出每条 `out_events[i]` 显式零初始化含 `_entry_pad = 0u`；明确 `active_waiters` 计数区间与 `UINT32_MAX` 返回 `OS_BUSY`；`attach()` 拒绝保留 `source_kind` 区间 `0x102..0x0FFF` | §2.4、§3.2 |
| `R1-P2-3`、`R2-P3-10`、`R2-P3-12` | P2 / P3 | `waitset_adapters.h` 显式 `#include <string.h>`、提供 `_os_waitset_core_res()`、以 `enum os_waitset_wdt_event_mask` 替代宏、明确 3 处遥测字段零体积增长排布（`uart` 48 B / `can` 64 B / `adc_stream` 24 B）、明确零初始化前置条件/`block` 会话 `memset(&w->listener)`/蹦床空指针与 `alarm_id` 边界守卫/`w->bound = true` 先置后滚 | §3.4、§4.2、§4.3 |
| `R2-P2-7` | P2 | `block_watch` / `usb_dev_watch` 按值存储 `os_block_alias` / `os_usb_dev_alias`（明确 `alias.name`/`path` 生命周期至 `unbind`），并在参数校验失败返回前清零非空 `*out_initial` | §4.3 |
| `R2-P2-9` | P2 | 强化会合排空循环以抵御 NuttX `-ECANCELED`：`while (nxsem_wait_uninterruptible(&w.sem) != 0 && nxsem_trywait(&w.sem) != 0) { os_typed_sleep_us(100u); }` | §3.3 |
| `R1-P3-7` | P3 | 修正 64-bit Host 下 `waitset_priv` 精确尺寸注释为 `72 B <= 80 B`，修正 RAM 账本 `sizeof(os_waitset_rtc)` 为 `72 B (ARM32) / 88 B (64-bit Host)` | §3.1、§3.6 |
| `R2-P3-11` | P3 | 扩充 §6.2 Host ASan 测试矩阵（`WS-T01..T12`），新增接力唤醒、`wake_pending` 防饿死、`abort`/`reset_abort` 竞态、并发 `detach` vs `signal` 与重复 `detach`、全适配器未知 `event_mask` 位拦截、以及并发 `close()` 致 `unbind()` 返回 `OS_CANCELLED` Fail-Closed 专项用例 | §6.2、§7 |

---

## 1. 架构定位、第一性原理与宪章边界

### 1.1 为什么需要 `os_waitset`？为何不与 DEC-17 冲突？

在工业控制与 .NET NativeAOT 应用中，单线程事件循环（Embedded Reactor）经常需要同时等待多类异构硬件与软件事件源——例如同时监控 1 路硬件定时器节拍（`OS_FAMILY_TIMER`）、2 路物理按键中断（`OS_FAMILY_GPIO`）、1 路串口/CAN 协议口（`OS_FAMILY_UART` / `OS_FAMILY_CAN`）、1 路触摸屏（`OS_FAMILY_INPUT`）、1 路 SD 卡热插拔（`OS_FAMILY_BLOCK`）以及跨线程取消/命令信号。若没有统一多路等待原语，应用被迫为每个外设各开一条 NuttX 任务线程（每条线程消耗 2–4 KB 栈 + TCB + 频繁上下文切换），或者在每个监听回调中手写易错的自旋锁、事件位图和信号量胶水代码。

[v2-requirements.md](../v2-requirements.md) 的 `DEC-17` 禁止的是 **POSIX `poll()` / `select()`** 机制，根本原因是 POSIX `poll`/`select` 强绑定 VFS 文件描述符（`fd`）、`struct filep` / `struct pollfd`、每次等待 $O(N)$ 全表线性扫描、为物理外设制造字符设备节点与弱类型 `ioctl`/`void*`。

`os_waitset` 从第一性原理彻底走另一条正交路线，是对 `DEC-2`（零后台线程侵入式底层事件回调）与 `DEC-16`（零裸 `void*` 侵入式容器还原）的自然收敛：

| 对比维度 | 被禁的 POSIX `poll()` / `select()` | 本设计 `os_waitset`（强类型嵌入式 Reactor） |
|---|---|---|
| **VFS / `fd` / 上游侵入** | 依赖 `/dev/*`、`struct filep`、上游 `fs/vfs` | **0 行 VFS、0 个 `fd`、0 行上游 NuttX 修改** |
| **复杂度与公平性** | 每次 `poll()` 均 $O(N)$ 扫描全部注册源 | **$O(1)$ ISR 入队、$O(k)$ 公平 FIFO 出队**（$k \le \text{max\_events}$ 为实际就绪数） |
| **内存与容量模型** | 依赖 FD 表上限或动态堆分配 | **零 `malloc`、零 `MAX_N`**；调用者持有侵入式 `os_waitset_entry`，容量无硬编码上限 |
| **类型安全与事件保真** | 压扁为 `POLLIN`/`POLLOUT`/`POLLERR` 丢失语义，靠 `fd` 查表 | **零裸 `void*`**；透传 **100% 无损原生族事件位掩码**（`OS_UART_EV_*`、`OS_TIMER_EV_*`、`OS_DAC_EV_*` 等）+ `source_kind` + `uint64_t user_key` |
| **驱动改造代价** | 需每个驱动实现 `file_operations.poll` | **0 行 SoC / 器件驱动修改**；100% 复用既有 17 个外设族的 `set_listener` / `add_watcher` / `watch` |
| **托管运行时（NativeAOT）** | 无法直接零拷贝映射到 C# `Task` | **精确 24 B Blittable `os_waitset_event`**，1 条 C# 泵线程零 GC 分配桥接 `TaskCompletionSource` / `CancellationToken` |

> **宪章修订说明（DEC-17 澄清）**：实施本设计时，在 WP3 同步将 [v2-requirements.md](../v2-requirements.md) `DEC-17` 与 [PRODUCT-ARCHITECTURE.md](../PRODUCT-ARCHITECTURE.md) §5.10 精确澄清为：“禁止为物理外设引入 POSIX VFS `poll`/`select` 及 `fd` 多路等待；多事件源汇聚统一使用零 VFS、零堆、强类型 $O(1)$ 侵入式 `os_waitset`（`<nuttx/typed/waitset.h>`）。”

### 1.2 分层架构与单向依赖拓扑

`os_waitset` 严格遵循正交双层分离：**核心引擎零族耦合，族适配层零链接膨胀**。

```mermaid
flowchart TB
  subgraph Caller["应用层 / .NET NativeAOT 托管层（零 void*，零 ISR 托管重入）"]
    CAPP["C 业务任务 / Reactor 循环 / typed_waitset_test"]
    CSHARP["NativeAOT C# Reactor 泵线程\n(Span<OsWaitsetEvent> -> TaskCompletionSource / CancellationToken)"]
  end

  subgraph Adapters["正交族适配层（纯头文件 static inline，按需编译零链接膨胀）"]
    WA["<nuttx/typed/waitset_adapters.h>\n全 17 个产事件外设族强类型绑定 (os_waitset_<fam>_bind / unbind)\n+ 初始就绪快照防丢边沿 + OS_CONTAINER_OF 零 void* 还原"]
  end

  subgraph Engine["核心引擎（零族头文件依赖，零族符号引用，叶自旋锁）"]
    WH["<nuttx/typed/waitset.h>\nos_waitset · os_waitset_entry · os_waitset_event (24 B)"]
    WC["drivers/typed/core/waitset.c\nO(1) ISR 信号入队 · O(k) FIFO 消费 · ONESHOT 重武装\n多等待者栈局部零 UAF 会合 · wake / abort / 软件信号源"]
  end

  subgraph Families["既有 17 个产事件强类型外设族（零 SoC/器件驱动改动）"]
    F1["缓冲流族 (6): uart · can · adc_stream · input · usb_serial · usb_bulk"]
    F2["边沿/定时/DMA 族 (5): gpio · timer · wdt · dac · display"]
    F3["状态/多观察者族 (6): rtc · block(session+watch) · usb_dev · usb_net · usb_msc · eth"]
  end

  CAPP --> WA
  CAPP --> WH
  CSHARP --> WH
  WA --> WH
  WA --> F1
  WA --> F2
  WA --> F3
  WH -.实现.- WC
  F1 -.ISR/线程回调调用 os_waitset_signal().-> WC
  F2 -.ISR 回调调用 os_waitset_signal().-> WC
  F3 -.ISR/工作队列回调调用 os_waitset_signal().-> WC
```

### 1.3 零框架污染与零死代码膨胀保证

| 边界检查项 | 结论 | 说明 |
|---|---|---|
| `os_family_kind`（`types.h`） | **0 改动** | `os_waitset` 不是设备族；其 `source_kind` 直接镜像既有 `os_family_kind` 枚举值（`1..255`） |
| `os_error_domain`（`types.h`） | **0 改动** | 统一使用既有 `OS_DOMAIN_CORE = 1u` |
| `boot.c` / `dtb_decode.c` / `NuttXFamilyRegistry.cs` | **0 改动** | 运行期对象由调用者在栈/静态段/业务结构体中声明，不经 DTB 解码 |
| `Kconfig` / `CSConfig.cs` | **0 新增配置项** | 随 `CONFIG_TYPED_DRIVER_FRAMEWORK=y` 在 `drivers/typed/CMakeLists.txt` 编译 `core/waitset.c`；借助 ARM 固件 `-ffunction-sections -Wl,--gc-sections`，未调用 `os_waitset_*` 的固件自动剥离至 **0 B Flash / 0 B RAM** |
| `modules/ST/`、`modules/Memory/`、`modules/Network/`、`modules/Panels/`、`modules/ICS/` | **0 行改动** | 所有芯片驱动与片外器件驱动完全无感知 |
| 上游 NuttX（`sched/`、`fs/`、`mm/`、`net/`、`libs/`、`arch/`） | **0 行改动** | 仅使用既有 `spin_lock_irqsave`、`nxsem_*`、`os_typed_sem_wait_deadline`、`os_typed_sleep_us` |

---

## 2. 核心引擎公开契约（`<nuttx/typed/waitset.h>`）

### 2.1 公开头文件隔离铁律

`<nuttx/typed/waitset.h>` 属于应用公开头文件（[v2-requirements.md](../v2-requirements.md) §6.1）：
- **仅包含** `<nuttx/typed/types.h>`、`<stdbool.h>`、`<stddef.h>`、`<stdint.h>`；
- **严禁包含** `<nuttx/spinlock.h>`、`<nuttx/semaphore.h>`、`<nuttx/typed/backend/sync.h>` 或任何具体外设族头（如 `<nuttx/typed/uart.h>`）；
- `os_waitset` 与 `os_waitset_entry` 的内核态同步字段通过 8 字节对齐的不透明存储数组封装（对齐 `types.h` `os_watcher_node` 与 `*_storage.h` 惯例），在 `waitset.c` 内以 `_Static_assert` 严格校验尺寸与对齐。

### 2.2 精确公开类型定义与字节级 ABI 布局

```c
#ifndef __INCLUDE_NUTTX_TYPED_WAITSET_H
#define __INCLUDE_NUTTX_TYPED_WAITSET_H

#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Opaque caller-owned storage sizing:
 * - os_waitset:       64 B on 32-bit MCU (ILP32), 80 B on 64-bit Host (LP64/LLP64)
 * - os_waitset_entry: 40 B on 32-bit MCU (ILP32), 48 B on 64-bit Host (LP64/LLP64)
 */
#define OS_WAITSET_STORAGE_WORDS       (sizeof(uintptr_t) == 4u ? 8u : 10u)
#define OS_WAITSET_ENTRY_STORAGE_WORDS (sizeof(uintptr_t) == 4u ? 5u : 6u)

/* Event source kind:
 * - 1..255 mirror os_family_kind verbatim (e.g. OS_FAMILY_UART == 1u) so there
 *   is ZERO translation table and ZERO drift when new families are added.
 * - 0x100 (WAKE) is synthetic; 0x101 (SIGNAL) is attachable software signal.
 * - 0x102..0x0FFF are reserved and rejected by os_waitset_attach().
 * - 0x1000+ are reserved for caller-defined custom sources.
 */
typedef enum os_waitset_source_kind
{
  OS_WAITSET_SOURCE_NONE       = 0u,
  OS_WAITSET_SOURCE_WAKE       = 0x100u, /* Synthetic event from os_waitset_wake() */
  OS_WAITSET_SOURCE_SIGNAL     = 0x101u, /* Attached software signal entry */
  OS_WAITSET_SOURCE_CUSTOM_MIN = 0x1000u /* Caller-defined custom source kinds */
} os_waitset_source_kind;

_Static_assert(sizeof(os_waitset_source_kind) == 4u,
               "os_waitset_source_kind must be 4 bytes");

/* Synthetic event bit delivered with OS_WAITSET_SOURCE_WAKE */
typedef enum os_waitset_wake_event
{
  OS_WAITSET_EV_WAKE = 1u << 0
} os_waitset_wake_event;

/* Per-entry delivery behavior flags */
typedef enum os_waitset_flags
{
  OS_WAITSET_FLAG_NONE    = 0u,
  OS_WAITSET_FLAG_ONESHOT = 1u << 0 /* Auto-disarm on delivery; re-arm via os_waitset_rearm() */
} os_waitset_flags;

#define OS_WAITSET_FLAG_ALL ((uint32_t)OS_WAITSET_FLAG_ONESHOT)

_Static_assert(sizeof(os_waitset_flags) == 4u,
               "os_waitset_flags must be 4 bytes");

/* Caller-allocated zero-heap waitset object (opaque; init via os_waitset_init) */
typedef struct os_waitset
{
  _Alignas(8) uint64_t _priv[OS_WAITSET_STORAGE_WORDS];
} os_waitset;

_Static_assert(sizeof(uintptr_t) != 4u || sizeof(os_waitset) == 64u,
               "os_waitset must be 64 bytes on 32-bit targets");
_Static_assert(sizeof(uintptr_t) != 8u || sizeof(os_waitset) == 80u,
               "os_waitset must be 80 bytes on 64-bit targets");
_Static_assert(_Alignof(os_waitset) == 8u,
               "os_waitset must be 8-byte aligned");

/* Caller-allocated intrusive entry node (zero-init before first attach; never access _priv) */
typedef struct os_waitset_entry
{
  _Alignas(8) uint64_t _priv[OS_WAITSET_ENTRY_STORAGE_WORDS];
} os_waitset_entry;

_Static_assert(sizeof(uintptr_t) != 4u || sizeof(os_waitset_entry) == 40u,
               "os_waitset_entry must be 40 bytes on 32-bit targets");
_Static_assert(sizeof(uintptr_t) != 8u || sizeof(os_waitset_entry) == 48u,
               "os_waitset_entry must be 48 bytes on 64-bit targets");
_Static_assert(_Alignof(os_waitset_entry) == 8u,
               "os_waitset_entry must be 8-byte aligned");

/* Fixed 24-byte zero-padding output event record across ALL 32-bit & 64-bit ISAs.
 * 100% blittable for .NET NativeAOT P/Invoke and C OS_CONTAINER_OF recovery.
 */
typedef struct os_waitset_event
{
  _Alignas(8) uint64_t user_key;    /* Offset  0..7 : Caller opaque key (0 for SOURCE_WAKE) */
  uint32_t             events;      /* Offset  8..11: Lossless native family/user event mask */
  uint32_t             source_kind; /* Offset 12..15: os_family_kind or os_waitset_source_kind */
  os_waitset_entry    *entry;       /* Offset 16..19 (32b) / 16..23 (64b): NULL for SOURCE_WAKE */
#if UINTPTR_MAX == UINT32_MAX
  uint32_t             _entry_pad;  /* Offset 20..23 on 32-bit: always zero-filled */
#endif
} os_waitset_event;

_Static_assert(sizeof(os_waitset_event) == 24u,
               "os_waitset_event must be exact 24 bytes across all ISAs");
_Static_assert(_Alignof(os_waitset_event) == 8u,
               "os_waitset_event must be 8-byte aligned");
_Static_assert(offsetof(os_waitset_event, user_key) == 0u &&
               offsetof(os_waitset_event, events) == 8u &&
               offsetof(os_waitset_event, source_kind) == 12u &&
               offsetof(os_waitset_event, entry) == 16u,
               "os_waitset_event field offsets must be ABI-invariant");

/* O(1) ISR-safe diagnostic telemetry snapshot (exact 24 B, zero implicit padding) */
typedef struct os_waitset_state
{
  uint32_t bound_count;    /* Offset  0..3 : Currently attached entries */
  uint32_t ready_count;    /* Offset  4..7 : Entries currently queued in FIFO ready list */
  uint32_t active_waiters; /* Offset  8..11: Threads currently inside os_waitset_wait() */
  uint32_t signal_count;   /* Offset 12..15: Cumulative os_waitset_signal() calls (saturating) */
  uint32_t wake_count;     /* Offset 16..19: Cumulative os_waitset_wake() calls (saturating) */
  bool     wake_pending;   /* Offset 20    : True if an unconsumed wake event is latched */
  bool     aborted;        /* Offset 21    : True while latched abort barrier is active */
  uint8_t  reserved[2];    /* Offset 22..23: Explicit zero padding */
} os_waitset_state;

_Static_assert(sizeof(os_waitset_state) == 24u,
               "os_waitset_state must be exact 24 bytes");
```

### 2.3 公开核心 API 签名（声明排序规则）

> **头文件声明顺序铁律**：所有外部导出 C 函数原型严格集中在头文件前半段，所有 `static inline` 便捷封装统一置于末尾，既保持清晰的 ABI 导出目录，也杜绝旧解析器将 `static inline` 函数体与后续声明拼接。

```c
/* Lifecycle (thread-only; destroy fails closed with OS_BUSY if bound_count > 0 or active_waiters > 0) */
os_result os_waitset_init(os_waitset *ws);
os_result os_waitset_destroy(os_waitset *ws);

/* Entry binding (thread-only; entry MUST be zero-initialized before first attach) */
os_result os_waitset_attach(os_waitset *ws,
                            os_waitset_entry *entry,
                            uint32_t source_kind,
                            uint64_t user_key,
                            uint32_t flags);
os_result os_waitset_detach(os_waitset_entry *entry);

/* Signaling & ONESHOT re-arm (100% ISR-safe and thread-safe, O(1), non-blocking) */
os_result os_waitset_signal(os_waitset_entry *entry, uint32_t events);
os_result os_waitset_rearm(os_waitset_entry *entry);

/* Multi-waiter FIFO event harvesting (thread-only; OS_OK strictly guarantees *out_count >= 1) */
os_result os_waitset_wait(os_waitset *ws,
                          os_waitset_event *out_events,
                          uint32_t max_events,
                          uint32_t *out_count,
                          os_deadline deadline);

/* Waitset-level wakeup, latched abort barrier & telemetry (100% ISR-safe and thread-safe) */
os_result os_waitset_wake(os_waitset *ws);
os_result os_waitset_abort(os_waitset *ws);
os_result os_waitset_reset_abort(os_waitset *ws);
os_result os_waitset_get_state(os_waitset *ws, os_waitset_state *out);

/* ===== Inline C convenience helpers (strictly after all external C prototypes) ===== */

/* Attach a software signal source (source_kind = OS_WAITSET_SOURCE_SIGNAL) */
static inline os_result os_waitset_attach_signal(os_waitset *ws,
                                                 os_waitset_entry *entry,
                                                 uint64_t user_key,
                                                 uint32_t flags)
{
  return os_waitset_attach(ws, entry, (uint32_t)OS_WAITSET_SOURCE_SIGNAL,
                           user_key, flags);
}

/* Emit events on an attached software signal source (C alias for exported os_waitset_signal) */
static inline os_result os_waitset_user_signal(os_waitset_entry *entry,
                                               uint32_t events)
{
  return os_waitset_signal(entry, events);
}

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_WAITSET_H */
```

### 2.4 上下文合法性与错误码规范矩阵

所有错误返回值均携带 `domain = OS_DOMAIN_CORE`（`detail = 0u`）。

**通用魔数与双检守卫铁律**：
- 所有接收 `os_waitset *ws` 的 API（`destroy`/`attach`/`wait`/`wake`/`abort`/`reset_abort`/`get_state`）必须在获取 `spin_lock_irqsave(&priv->lock)` **之前**快检 `priv->magic != OS_WAITSET_MAGIC`（防止对未初始化的非零栈内存加自旋锁死锁），并在获取 `ws->lock` **之后**再次复检 `priv->magic != OS_WAITSET_MAGIC`（串行化防御并发 `destroy()`）。
- 所有接收 `os_waitset_entry *entry` 的 API（`signal`/`rearm`/`detach`）在获取 `ws->lock` **之前**读取 `os_waitset *ws = ep->ws;` 并快检 `ws == NULL || priv->magic != OS_WAITSET_MAGIC`（返 `OS_NOT_FOUND`），在获取 `ws->lock` **之后**必须双检 `priv->magic == OS_WAITSET_MAGIC && ep->ws == ws`（不匹配则解锁返回 `OS_NOT_FOUND`，彻底杜绝已摘除节点被重入队或重复 `detach()` 致 `bound_count` 下溢）。

| API | 允许上下文 | 关键边界校验与返回码 |
|---|---|---|
| `os_waitset_init(ws)` | 仅线程态（开中断） | ISR/关中断 → `OS_INVALID_CONTEXT`；`ws == NULL` → `OS_INVALID_ARGUMENT`；清零存储、初始化 `spinlock_t` 并写入 `OS_WAITSET_MAGIC` → `OS_OK` |
| `os_waitset_destroy(ws)` | 仅线程态（开中断） | ISR/关中断 → `OS_INVALID_CONTEXT`；`ws == NULL` 或锁前/锁内魔数无效 → `OS_INVALID_ARGUMENT`；`bound_count != 0 \|\| active_waiters != 0` → **`OS_BUSY`**（Fail-Closed）；否则锁内清零 `magic = 0u`、解锁 → `OS_OK` |
| `os_waitset_attach(ws, entry, kind, key, flags)` | 仅线程态（开中断） | ISR/关中断 → `OS_INVALID_CONTEXT`；`ws/entry == NULL`、魔数无效、`(kind == OS_WAITSET_SOURCE_NONE) \|\| (kind > 0xFFu && kind != (uint32_t)OS_WAITSET_SOURCE_SIGNAL && kind < (uint32_t)OS_WAITSET_SOURCE_CUSTOM_MIN)`（拦截 `NONE`、`WAKE=0x100` 及保留区 `0x102..0x0FFF`）、或 `(flags & ~OS_WAITSET_FLAG_ALL) != 0u` → `OS_INVALID_ARGUMENT`；锁内先检 `bound_count == UINT32_MAX` → `OS_NO_MEMORY`；再以原子 CAS（`__atomic_compare_exchange_n(&ep->ws, NULL -> ws, ACQ_REL/ACQUIRE)`）独占认领 `ep->ws`，失败返 **`OS_ALREADY_EXISTS`**（杜绝跨 `ws1`/`ws2` 并发双绑竞态）；认领成功后仍在 `ws->lock` 下初始化 `user_key`/`source_kind`/`flags` 并递增 `bound_count` → `OS_OK` |
| `os_waitset_detach(entry)` | 仅线程态（开中断） | ISR/关中断 → `OS_INVALID_CONTEXT`；`entry == NULL` → `OS_INVALID_ARGUMENT`；锁前 `ws == NULL` / 魔数无效或锁内 `priv->magic != OS_WAITSET_MAGIC \|\| ep->ws != ws` → **`OS_NOT_FOUND`**；否则锁内 $O(1)$ 摘除就绪队列、`bound_count--`、**先清零除 `ws` 外的全部节点字段，再以 `__ATOMIC_RELEASE` 写入 `ep->ws = NULL`**（确保并发重绑的 CAS 绝不观测到延迟清零踩踏） → `OS_OK` |
| `os_waitset_signal(entry, events)` | **ISR 安全 + 线程安全** | `entry == NULL` → `OS_INVALID_ARGUMENT`；`events == 0u` → 幂等 `OS_OK`；锁前 `ws == NULL` / 魔数无效或锁内 `priv->magic != OS_WAITSET_MAGIC \|\| ep->ws != ws` → `OS_NOT_FOUND`；否则原子合并 `ep->pending_events \|= events`、饱和递增 `signal_count`、若 `!ep->in_ready_queue && !ep->disarmed` 则尾插 `ready_tail` 并锁外唤醒至多 1 个等待者 → `OS_OK` |
| `os_waitset_rearm(entry)` | **ISR 安全 + 线程安全** | `entry == NULL` → `OS_INVALID_ARGUMENT`；锁前 `ws == NULL` / 魔数无效或锁内 `priv->magic != OS_WAITSET_MAGIC \|\| ep->ws != ws` → `OS_NOT_FOUND`；清除 `ep->disarmed = 0`，若 `ep->pending_events != 0u && !ep->in_ready_queue` 则尾插 `ready_tail` 并锁外唤醒至多 1 个等待者；对非 `ONESHOT` 或已武装节点幂等返回 `OS_OK` |
| `os_waitset_wait(ws, out, max, out_cnt, dl)` | 仅线程态（开中断） | ISR/关中断 → `OS_INVALID_CONTEXT`（**绝不触碰** `*out_cnt` 或 `out`）；其余一切非 `OS_OK` 返回均保证置 `*out_cnt = 0u`（当 `out_cnt != NULL`）：参数非法（`ws/out/out_cnt == NULL`、`max == 0` 或魔数无效）→ `OS_INVALID_ARGUMENT`；慢路径进入前 `active_waiters == UINT32_MAX` → `OS_BUSY`；`aborted == true` → **`OS_CANCELLED`**（不消耗 `ready_head`/`wake_pending`）；成功收割 $1 \dots \text{max}$ 条（每条写出前显式清零含 `_entry_pad = 0u`）→ **`OS_OK`**（保证 `*out_cnt >= 1`）；到期无事件（含 `OS_DEADLINE_IMMEDIATE`）→ **`OS_TIMEOUT`** |
| `os_waitset_wake(ws)` | **ISR 安全 + 线程安全** | `ws == NULL` 或锁前/锁内魔数无效 → `OS_INVALID_ARGUMENT`；置 `wake_pending = true`、饱和递增 `wake_count`，若存在休眠等待者则锁外唤醒 1 个 → `OS_OK` |
| `os_waitset_abort(ws)` | **ISR 安全 + 线程安全** | `ws == NULL` 或锁前/锁内魔数无效 → `OS_INVALID_ARGUMENT`；置 `aborted = true`（持久中止屏障），锁内一次性摘下整个等待者链表并标记每个节点 `linked = false; woken = true; aborted = true;`，锁外按 `next` 预存快照逐一 `nxsem_post` → `OS_OK` |
| `os_waitset_reset_abort(ws)` | **ISR 安全 + 线程安全** | `ws == NULL` 或锁前/锁内魔数无效 → `OS_INVALID_ARGUMENT`；清除 `aborted = false`（保留未消费就绪事件与 `wake_pending`）→ `OS_OK` |
| `os_waitset_get_state(ws, out)` | **ISR 安全 + 线程安全** | `ws/out == NULL` 或锁前/锁内魔数无效 → 若 `out != NULL` 先清零并返 `OS_INVALID_ARGUMENT`；锁下原子拷贝状态快照（`reserved[2]` 置 0）→ `OS_OK` |

---

## 3. 并发协议、内存安全与形式化不变量

### 3.1 内部私有结构与尺寸校验（`drivers/typed/core/waitset.c`）

```c
#define OS_WAITSET_MAGIC UINT32_C(0x57534554) /* 'WSET' */

typedef struct waitset_waiter
{
  struct waitset_waiter *next;
  struct waitset_waiter *prev;
  sem_t                  sem;
  bool                   linked;
  bool                   woken;
  bool                   aborted;
} waitset_waiter;

typedef struct waitset_entry_priv
{
  _Alignas(8) uint64_t       user_key;       /* 0..7 */
  os_waitset                *ws;             /* 8..11 (32b) / 8..15 (64b) */
  struct waitset_entry_priv *ready_next;     /* 12..15 (32b) / 16..23 (64b) */
  struct waitset_entry_priv *ready_prev;     /* 16..19 (32b) / 24..31 (64b) */
  uint32_t                   source_kind;    /* 20..23 (32b) / 32..35 (64b) */
  uint32_t                   flags;          /* 24..27 (32b) / 36..39 (64b) */
  uint32_t                   pending_events; /* 28..31 (32b) / 40..43 (64b) */
  uint8_t                    in_ready_queue; /* 32 (32b) / 44 (64b) */
  uint8_t                    disarmed;       /* 33 (32b) / 45 (64b) */
  uint8_t                    reserved[2];    /* 34..35 (32b) / 46..47 (64b) */
} waitset_entry_priv; /* 40 B on ILP32, 48 B on LP64/LLP64 */

typedef struct waitset_priv
{
  spinlock_t          lock;           /* 1..8 B */
  waitset_entry_priv *ready_head;     /* 4 B (32b) / 8 B (64b) */
  waitset_entry_priv *ready_tail;     /* 4 B / 8 B */
  waitset_waiter     *waiters_head;   /* 4 B / 8 B */
  waitset_waiter     *waiters_tail;   /* 4 B / 8 B */
  uint32_t            magic;          /* 4 B */
  uint32_t            bound_count;    /* 4 B */
  uint32_t            ready_count;    /* 4 B */
  uint32_t            active_waiters; /* 4 B */
  uint32_t            signal_count;   /* 4 B */
  uint32_t            wake_count;     /* 4 B */
  bool                aborted;        /* 1 B */
  bool                wake_pending;   /* 1 B */
  uint8_t             reserved[2];    /* 2 B */
} waitset_priv; /* <= 52 B on ILP32 (<= 64 B), 72 B on LP64/LLP64 (<= 80 B) */

_Static_assert(sizeof(waitset_priv) <= sizeof(os_waitset) &&
               _Alignof(waitset_priv) <= _Alignof(os_waitset),
               "os_waitset storage too small or under-aligned for waitset_priv");
_Static_assert(sizeof(waitset_entry_priv) <= sizeof(os_waitset_entry) &&
               _Alignof(waitset_entry_priv) <= _Alignof(os_waitset_entry),
               "os_waitset_entry storage too small or under-aligned");
```

**关键数据结构选择依据**：
- **双向就绪链表（`ready_prev` / `ready_next`）**：
  - `os_waitset_signal()` 尾插（`ready_tail`）：严格 **$O(1)$**，保证先就绪先服务（公平 FIFO，杜绝高频率定时器饿死低频率 UART/GPIO）；
  - `os_waitset_wait()` 头摘（`ready_head`）：严格 **$O(k)$**；
  - `os_waitset_detach()` 任意位置摘除：严格 **$O(1)$**，避免线性遍历就绪队列。
- **双向等待者链表（`waiters_prev` / `waiters_next`）**：
  - 唤醒从 `waiters_head` 弹出（公平 FIFO 等待者调度），超时自摘除严格 **$O(1)$**；
  - `os_waitset` 本体**不内嵌 `sem_t`**，既把 `os_waitset` 体积压缩至 64 B（Cortex-M7），又避免 Host Win32 内核句柄泄漏与单信号量令牌窃取（token theft）。

### 3.2 确定性收割优先级、零丢边沿与零丢唤醒证明

#### 确定性收割优先级与输出记录规范（`os_waitset_wait()` 锁内收割规则）

在 `ws->lock` 保护下，每次收割严格遵守三层优先级：
1. **最高优先级：`priv->aborted`**（中止屏障）：直接返回 `OS_CANCELLED`（`*out_count = 0u`），**绝不消耗** `priv->wake_pending` 或 `priv->ready_head` 中的挂起事件，以便 `os_waitset_reset_abort()` 后仍可无损恢复收割；
2. **第二优先级：`priv->wake_pending`**（防饿死合成唤醒）：若 `priv->wake_pending == true` 且已收割数 `count < max_events`，先清零 `out_events[count]` 并写入 1 条合并的合成事件 `{ .user_key = 0u, .events = (uint32_t)OS_WAITSET_EV_WAKE, .source_kind = (uint32_t)OS_WAITSET_SOURCE_WAKE, .entry = NULL }`，清零 `priv->wake_pending = false`，`count++`。该顺序确保即便高频硬件 ISR 持续填满 `ready_head`，线程侧发起的 `os_waitset_wake()` 也绝不会被持续硬件中断饿死；
3. **第三优先级：`priv->ready_head`**（公平 FIFO 硬件/软件条目队列）：当 `count < max_events && priv->ready_head != NULL` 时循环从队头摘除节点 `ep`，显式零初始化 `out_events[count]`（含 32 位目标上的 `_entry_pad = 0u`），填入 `user_key`、`events = ep->pending_events`、`source_kind = ep->source_kind`、`entry = (os_waitset_entry *)ep`，清零 `ep->pending_events = 0u`、`ep->in_ready_queue = 0u`，`priv->ready_count--`；若 `(ep->flags & OS_WAITSET_FLAG_ONESHOT) != 0u` 则同步置 `ep->disarmed = 1u`，`count++`。

**`active_waiters` 计数精确作用域**：
- 快路径（首次加锁即满足 `aborted`、`wake_pending || ready_head != NULL` 或 `OS_DEADLINE_IMMEDIATE`）无需增减 `active_waiters`；
- 进入慢路径（准备首次解锁等待）前，必须在 `ws->lock` 内校验 `if (priv->active_waiters == UINT32_MAX)` → 解锁返回 `OS_BUSY`（`*out_count = 0u`）；否则执行 `priv->active_waiters++`；
- 整个慢路径循环期间（含超时会合排空与重新挂链重等）始终保持计数，**仅在最终返回前的最后一次 `ws->lock` 临界区内执行 `priv->active_waiters--`**，确保 `os_waitset_destroy()` 在任何在途会合窗口内都能观测到 `active_waiters > 0` 并 Fail-Closed 返回 `OS_BUSY`。

#### 场景 A：常规重复触发（`OS_WAITSET_FLAG_NONE`）
1. `os_waitset_wait()` 在持有 `ws->lock` 时**先**从 `ready_head` 摘除 `ep`（`ep->in_ready_queue = 0`）并原子收割 `ev = ep->pending_events; ep->pending_events = 0;`，**然后**释放 `ws->lock` 返回给调用者。
2. 调用者在锁外排空外设（例如循环调用 `os_uart_read(..., OS_DEADLINE_IMMEDIATE)` 直至 `OS_TIMEOUT`）。
3. 若排空期间或排空后的任意时刻硬件触发新 ISR：ISR 调用 `os_waitset_signal()`，获取 `ws->lock`，执行 `ep->pending_events |= new_ev`，见 `ep->in_ready_queue == 0` 立即尾插 `ready_tail`。
4. 下一次 `os_waitset_wait()` 立即无阻塞收割该新边沿 → **数学上不可能丢失任何新边沿**。
5. 若排空期间新数据恰好已被当次排空读走，则下一次 `wait()` 会收到至多 1 次无害的空读唤醒（标准边沿触发 Reactor 语义：`OS_DEADLINE_IMMEDIATE` 返回 `OS_TIMEOUT` 后直接继续循环）。

#### 场景 B：多工作线程 `OS_WAITSET_FLAG_ONESHOT` 自动解除武装 + 重武装
1. 线程 1 从 `os_waitset_wait()` 收割 `ep` 时，在 `ws->lock` 下原子置 `ep->disarmed = 1`、`ep->pending_events = 0`、`ep->in_ready_queue = 0`。
2. 线程 1 排空设备期间，若 ISR 到达并调用 `os_waitset_signal(entry, new_ev)`：
   - 仍在 `ws->lock` 下执行 **`ep->pending_events |= new_ev`**（**绝不丢弃事件位**）；
   - 因 `ep->disarmed == 1`，**暂不入队** `ready_tail`，因此线程 2 绝不会并发抢占同一设备句柄导致 `OS_BUSY`！
3. 线程 1 排空完成后调用 `os_waitset_rearm(entry)`：
   - 获取 `ws->lock` 并通过 `magic && ep->ws == ws` 双检后，置 `ep->disarmed = 0`；
   - 若 `ep->pending_events != 0u && !ep->in_ready_queue`：立即尾插 `ready_tail`，并弹出 1 个休眠等待者于锁外 `nxsem_post`！
4. **结论**：即使新 ISR 精确落在“排空刚返回空”与“调用 `rearm()`”之间的 10 ns 窗口，该边沿已保存在 `ep->pending_events` 中并由 `rearm()` 立即激活 → **零丢边沿 + 零多线程并发读冲突**。

### 3.3 多等待者栈局部零 UAF 会合协议与精确状态机（核心并发不变量）

`os_waitset_wait()` 在快路径（`aborted`、`wake_pending`、`ready_head != NULL` 或 `OS_DEADLINE_IMMEDIATE`）下**完全不初始化 `sem_t`**，直接锁内完成返回；仅在确需阻塞休眠时惰性初始化栈局部 `waitset_waiter w`（每次 `os_waitset_wait()` 至多初始化一次 `w.sem` 并复用直至返回）。

为彻底消灭“等待者超时返回退栈瞬间，ISR 刚弹出 `w` 正准备 `nxsem_post(&w->sem)`”以及“NuttX 线程取消导致 `nxsem_wait_uninterruptible` 返回 `-ECANCELED` 提前退栈”两类栈 UAF 陷阱，强制执行如下**等待者所有权会合协议**：

```mermaid
sequenceDiagram
  participant W as Waiter Thread (stack-local w)
  participant L as ws->lock (Leaf Spinlock)
  participant P as Producer (ISR / signal / wake / abort)

  W->>L: lock; active_waiters++; push w to waiters_tail (w.linked = true); unlock
  W->>W: wres = os_typed_sem_wait_deadline(&w.sem, deadline)
  par Concurrent Race Window
    W-->>W: deadline expires (wres = OS_TIMEOUT)
  and
    P->>L: lock; pop w from waiters_head (w.linked = false, w.woken = true); unlock
    Note over P: P now OWNS obligation to call nxsem_post(&w.sem) exactly once
  end
  W->>L: lock; inspect w.linked
  alt w.linked == true (Waiter won race)
    W->>L: O(1) unlink w; w.linked = false
    Note over W: Enter Post-Rendezvous State Machine (Steps 1-3)
  else w.linked == false && wres.code != OS_OK (Producer won race!)
    W->>L: unlock (MUST NOT destroy w.sem yet!)
    P->>W: nxsem_post(&w.sem)
    W->>W: Hardened Drain: while (nxsem_wait_uninterruptible(&w.sem)!=0 && nxsem_trywait(&w.sem)!=0) os_typed_sleep_us(100)
    W->>L: lock; Enter Post-Rendezvous State Machine (Steps 1-3)
  else w.linked == false && wres.code == OS_OK (Normal wakeup)
    Note over W: Post already consumed; Enter Post-Rendezvous State Machine (Steps 1-3)
  end
```

#### 会合排空抗 `-ECANCELED` 加固

当 `w.linked == false && wres.code != OS_OK`（生产者已弹出 `w` 但尚未或刚刚执行 `nxsem_post(&w.sem)`）时，等待者必须解锁并执行加固排空循环，绝不可在收到 NuttX `-ECANCELED` 时提前跳出销毁 `w.sem`：

```c
/* Producer owns exactly one in-flight nxsem_post(&w.sem); drain it unconditionally
 * even if NuttX pthread cancellation makes nxsem_wait_uninterruptible return -ECANCELED.
 */
while (nxsem_wait_uninterruptible(&w.sem) != 0 &&
       nxsem_trywait(&w.sem) != 0)
  {
    os_typed_sleep_us(100u);
  }
```

#### 会合后精确三步状态机（持有 `ws->lock`）

无论等待者是正常被唤醒、超时后自行摘链、还是完成上述会合排空重新拿回 `ws->lock`，均统一进入如下无歧义三步状态机：
1. **步骤 1（中止优先）**：检查 `if (w.aborted || priv->aborted)` → `priv->active_waiters--`，解锁 `ws->lock`，`nxsem_destroy(&w.sem)`，返回 `OS_CANCELLED`（`*out_count` 保持 `0u`）；
2. **步骤 2（优先收割 + 接力唤醒）**：按 §3.2 优先级尝试收割 `wake_pending` 与 `ready_head`；若 `count > 0u`：
   - 检查是否需要接力唤醒：`waitset_waiter *relay = ((priv->ready_head != NULL || priv->wake_pending) && priv->waiters_head != NULL) ? pop_waiter_head_locked(priv) : NULL;`；
   - 执行 `priv->active_waiters--`，解锁 `ws->lock`；
   - 若 `relay != NULL`，在锁外执行 `(void)nxsem_post(&relay->sem)`；
   - 执行 `nxsem_destroy(&w.sem)`，写 `*out_count = count`，返回 `OS_OK`；
3. **步骤 3（仅当 `priv->ready_head == NULL && !priv->wake_pending`）**：
   - 若 `wres.code != OS_OK || os_typed_deadline_expired(deadline)`：执行 `priv->active_waiters--`，解锁 `ws->lock`，`nxsem_destroy(&w.sem)`，返回 `(wres.code != OS_OK) ? wres : OS_TIMEOUT`（`OS_DOMAIN_CORE`，`*out_count` 保持 `0u`）；
   - 否则（例如被另一条并发消费者抢先收割导致虚假唤醒，但截止时间尚未到达）：重置 `w.woken = false; w.aborted = false; w.linked = true;`，重新尾插 `w` 到 `priv->waiters_tail`，解锁 `ws->lock`，返回外层循环继续执行 `os_typed_sem_wait_deadline(&w.sem, deadline)`。

#### `os_waitset_abort()` 锁外批量唤醒防 UAF `next` 快照铁律

`os_waitset_abort()` 在 `ws->lock` 下将整条 `waiters_head..waiters_tail` 链表摘入局部变量 `waitset_waiter *cur`（清零 `priv->waiters_head = priv->waiters_tail = NULL`，并为每个节点置 `linked = false; woken = true; aborted = true;`），释放 `ws->lock` 后**必须先读取 `next` 并清空 `cur->next/prev`，最后再调用 `nxsem_post(&cur->sem)`**（严格对齐 `core.c:943-949`）：

```c
while (cur != NULL)
  {
    waitset_waiter *next = cur->next;
    cur->next = NULL;
    cur->prev = NULL;
    (void)nxsem_post(&cur->sem);
    cur = next;
  }
```

> **零 UAF 证明**：一旦 `nxsem_post(&cur->sem)` 执行，目标线程可在另一核心或抢占调度后立即销毁栈帧释放 `cur`；预先将 `cur->next` 存入局部变量后，`nxsem_post` 之后循环体绝不再解引用 `cur`。

**四项并发硬性保证总结**：
1. **单次所有权移交 + 抗取消排空**：谁在 `ws->lock` 下将 `w.linked` 从 `true` 置为 `false`，谁就拥有 `w` 的唤醒责任；生产者置 `w.linked = false` 后无条件承诺且仅执行一次 `nxsem_post(&w.sem)`，之后绝不再解引用 `w`；等待者经加固排空循环消费完该次在途 post 后方可销毁 `w.sem` 退栈 → **100% 免疫栈 UAF**。
2. **零惊群（Zero Thundering Herd）**：`os_waitset_signal()` 与 `os_waitset_wake()` 每次至多从 `waiters_head` 弹出 **1 个**等待者；若同一条目已在就绪队列（`in_ready_queue == 1`），后续重复信号仅合并位掩码，不重复唤醒多余线程。
3. **接力唤醒防滞留（Baton-Pass Relay）**：步骤 2 在收割 `max_events` 条后，若仍残留就绪事件或 `wake_pending` 且存在其他休眠等待者，自动顺手弹出 1 个等待者于锁外 `nxsem_post` → 即使 `max_events == 1` 且积压多条事件，也绝不发生滞留无人处理。
4. **中止优先（Abort Priority）**：快路径与会合后步骤 1 均以 `aborted` 为最高优先级，配合持久中止屏障与全量唤醒，保证高频中断下优雅关停确定性退出。

### 3.4 生命周期、拆卸顺序与 Fail-Closed 守卫

1. **严格绑定顺序（Attach Before Enable & Bound Before Install）**：
   - 前置条件：调用者在首次 `bind` 前必须对 `os_waitset_<fam>` 结构体执行零初始化（如 `memset(&w, 0, sizeof(w))` 或 `= {0}`）；
   - 步骤 1：校验入参（含 `event_mask != 0u` 与未知位拦截）及 `!w->bound`；
   - 步骤 2：`os_waitset_attach(ws, &w->entry, ...)` 写入稳定的 `ep->ws = ws`；
   - 步骤 3：置 `w->bound = true` 与监听器/句柄字段，**然后**安装外设族监听器（`os_<fam>_set_listener` / `add_watcher` / `watch`）；若安装失败，立即执行回滚 `w->bound = false`、清理句柄并调用 `os_waitset_detach(&w->entry)`；
   - 步骤 4：读取初始就绪状态快照（§4.2），若已有未读数据则调用 `os_waitset_signal(&w->entry, init_ev)` 合成首条事件。
   - **结果**：任何 ISR 触发回调时 `ep->ws` 与 `w->bound` 均已完全就绪且在整个回调生命周期内不可变。
2. **严格解绑顺序与 Fail-Closed 白名单（Drain Before Detach）**：
   - 步骤 1：调用外设族注销接口（`set_listener(NULL)` / `remove_watcher` / `unwatch`），由族层执行完整 **Detach → Drain**（等待所有在途 ISR 回调退出 `listener_slot` / `watcher_list`）；
   - 步骤 2：**严格白名单校验**（`_os_waitset_unbind_code_safe`）——**仅当**族注销返回 **`OS_OK`**（已排空）或 **`OS_NOT_FOUND`**（会话已关闭且代际号已递增，所有回调早已排空）时，方可继续摘除 `&w->entry`；
   - **对 `OS_CANCELLED`（并发 `os_<fam>_close()` 正在关闭中、监听器尚未排空！全族 `set_listener` / `remove_watcher` 在会话 `open && closing` 时统一返回 `OS_CANCELLED` 而非 `OS_NOT_FOUND`）、`OS_UNAVAILABLE`（`usb_dev` / `block` 正在复位或未就绪，不能证明零在途回调）、`OS_INVALID_CONTEXT`（误从 ISR 调用）或任何其他错误一律 Fail-Closed**：立即原样返回 `res`，**绝不**调用 `os_waitset_detach(&w->entry)`，**绝不**清零 `w->bound`！
   - 步骤 3：调用 `os_result dres = os_waitset_detach(&w->entry);`；若 `dres.code != OS_OK && dres.code != OS_NOT_FOUND`，立即返回 `dres` 且**不清零 `w->bound`**；否则清理句柄、置 `w->bound = false` 并返回 `OS_OK`。
   - **先关设备后解绑边界（Close-Before-Unbind Safety）**：在 `os_<fam>_close()` **完全返回之后**再调用 `os_waitset_<fam>_unbind()` 是完全安全的（族注销返回 `OS_NOT_FOUND`，命中白名单并干净释放 `bound_count`）；相反，若在 `os_<fam>_close()` **仍在进行中**并发调用 `unbind()`（无论 `close()` 先于还是晚于 `unbind()` 启动），族层均返回 `OS_CANCELLED`，适配器严格 Fail-Closed 保护在途 ISR 不产生 UAF，待 `close()` 返回后再次调用 `unbind()` 即可成功清理。
3. **Waitset 四步无竞态销毁协议**：
   ```text
   1. os_waitset_abort(&ws);        // 置持久 aborted 屏障并唤醒全部休眠等待者返回 OS_CANCELLED
   2. 等待/join 全部等待者线程退出     // active_waiters 归零
   3. 静默全部软件生产者并逐一解绑     // (a) 静默所有并发调用 os_waitset_signal(sig) / os_waitset_wake(&ws) / os_waitset_abort(&ws) 的线程与自定义 ISR
                                     //     （.NET NativeAOT 中必须先对每个 CancellationTokenRegistration 调用 Dispose() 同步排空回调）
                                     // (b) 逐一调用 os_waitset_<fam>_unbind() 与 os_waitset_detach(sig)，排空全部硬件在途 ISR 使 bound_count 归零
   4. os_waitset_destroy(&ws);      // 校验 bound_count == 0 && active_waiters == 0，否则 Fail-Closed 返回 OS_BUSY
   ```
   > **并发生产者静默铁律**：`os_waitset_signal()` / `os_waitset_wake()` / `os_waitset_abort()` 通过锁前 `magic` 与锁内双检保护并发 `detach()` 竞态，但 `os_waitset_destroy(&ws)` 之后调用者将释放或复用 `ws` 内存本身，因此步骤 3(a) 必须在步骤 4 `os_waitset_destroy(&ws)` 之前确保所有并发软件信号源（`OS_WAITSET_SOURCE_SIGNAL`）、`os_waitset_wake(&ws)` 与 `os_waitset_abort(&ws)` 生产者已彻底静默停止。

### 3.5 全局锁序证明（数学无死锁）

全框架既有锁序为：`family->ctrl_lock (PI) < family->session.lock (spinlock) < hw->lock (spinlock)`。

本设计确立 **`ws->lock` 为全局最底层叶子自旋锁（Strict Leaf Spinlock）**：
1. 持有 `ws->lock` 期间，**绝不调用**任何外设族 API、回调函数、动态内存分配或 `nxsem_post()`（所有 `nxsem_post()` 严格推迟至 `spin_unlock_irqrestore(&ws->lock, flags)` 之后）；
2. 全 17 个既有外设族均在**释放自身 `session.lock` 之后**（仅持有 `listener_slot` / `watcher_list` 计数护栏）调用监听器回调，因此正常路径甚至不存在双自旋锁嵌套；即使未来外部自定义驱动在持锁时调用 `os_waitset_signal()`，锁序 `driver->lock < ws->lock` 依然构成严格无环有向图（DAG）；
3. `bind` / `unbind` 串行调用 `attach` 与 `set_listener`（以及 `set_listener(NULL)` 与 `detach`），两者互不嵌套持锁。

**结论**：在单核 UP、多核 SMP、嵌套硬中断及多线程高并发压测下均**数学无死锁**。

### 3.6 栈帧与 RAM 体积账本（ARM Cortex-M7 ILP32）

| 对象 / 函数 | 32-bit ARM Cortex-M7 | 64-bit Host (x86_64) | 说明 |
|---|---|---|---|
| `sizeof(os_waitset)` | **64 B** | **80 B** | 内部 `waitset_priv` <= 52 B (ILP32) / 72 B (64-bit Host)；零 `sem_t`、零堆、零 `MAX_N` |
| `sizeof(os_waitset_entry)` | **40 B** | **48 B** | 含 `user_key` + 双向链表指针 + 位掩码 + 标志 |
| `sizeof(os_waitset_event)` | **24 B** | **24 B** | 跨 ISA 精确一致，零隐式填充 |
| `sizeof(os_waitset_uart)`（典型单监听适配器） | **56 B** | **64 B** | `entry` + `listener` + `handle` + `bound` |
| `sizeof(os_waitset_rtc)`（多观察者适配器） | **72 B** | **88 B** | `entry` (40/48 B) + `os_rtc_watcher` (20/32 B 含 `os_watcher_node` + `owner_id`) + `handle` (4 B) + `bound` (1 B) 对齐至 8 B |
| `os_waitset_signal()` ISR 峰值栈帧 | **~24–32 B** | ~48 B | 仅 `flags` + `waiter *wake` + 寄存器保存 |
| `os_waitset_wait()` 峰值栈帧 | **~88–104 B (< 128 B)** | ~144 B | `waitset_waiter w`（~44 B 含 32 B NuttX `sem_t`）+ 局部变量；快路径零 `sem_t` 初始化 |
| 10 路异构外设单 Reactor 总 RAM | **~670 B** | ~790 B | 对比开 10 条任务线程节省 **> 30 KB 栈 RAM** |

---

## 4. 全 17 个产事件外设族正交适配器（`<nuttx/typed/waitset_adapters.h>`）

### 4.1 架构权衡：为什么采用纯头文件 `static inline` 适配器 + 无损原生事件位掩码？

| 设计决策 | 候选方案对比 | 采用方案与理由 |
|---|---|---|
| **事件位编码** | 归一化 `POLLIN/POLLOUT/POLLERR` vs **无损原生族位掩码** | **无损原生族位掩码**：`os_waitset_event.source_kind` 携带 `OS_FAMILY_*`，`events` 原样透传 `OS_UART_EV_*` / `OS_CAN_EV_*` / `OS_TIMER_EV_*` / `OS_DAC_EV_*` / `OS_RTC_EV_ALARM_*` 等原生位掩码。零翻译表、零信息丢失（如区分 DAC `HALF_COMPLETE` vs `COMPLETE`、CAN `ERROR_WARNING` vs `BUS_OFF`、RTC `ALARM_0..3`）。 |
| **适配代码封装形态** | A) 修改 17 个族 `.h`/`.c`；B) 17 个分散小头文件；C) **单一头文件 `<nuttx/typed/waitset_adapters.h>`（全 `static inline`）** | **方案 C**：全部 17 个公开族头均始终存在于 `nuttx/include/nuttx/typed/` 且无 `config.h` 依赖；适配器函数与回调蹦床均声明为 ISO C11 `static inline`（允许取地址、在 `-Wall -Wextra -Werror` 下无 `-Wunused-function` 告警、未调用族在 `-O0/-Og/-O2/-Os` 下均产生 **0 B 代码与 0 条外部符号重定位**）。固件仅启用 `OS_UART + OS_TIMER + OS_GPIO` 时链接 **0 未定义符号报错**，且无 `#include` 顺序陷阱！ |
| **掩码严格校验（防 0 与防未知位）** | 透传各族（实仓中各族对 `0` 与未定义位的校验存在细微差异） | **统一 Fail-Closed**：全部 16 个带 `event_mask` 的 `os_waitset_<fam>_bind*()` 在入口统一拦截 `event_mask == 0u \|\| (event_mask & ~(uint32_t)OS_<FAM>_EV_ALL) != 0u`（RTC 使用 `OS_RTC_EV_ALL_ALARMS`）→ 返回 `OS_INVALID_ARGUMENT`，彻底杜绝静默接受无效事件位。 |

### 4.2 全 17 个产事件外设族实仓逐一审计总表（100% 代码实证）

经逐文件核查 `nuttx/include/nuttx/typed/*.h` 与 `nuttx/drivers/typed/*/*.c`，当前仓库全部产事件外设族共 **17 个**（涵盖全部 16 个带掩码族与 1 个无掩码预警族 `wdt`，且 `block` 同时覆盖会话模式与非独占热插拔观察模式共 **18 组适配器**）：

| # | 外设族 (`source_kind`) | 实仓监听器类型与注册/排空 API | 排空保证（实仓核验） | 掩码合法位宏（实仓精确宏名）与无损事件位 | 初始就绪快照策略（防绑定前数据滞留死锁） | 消费排空纪律（Edge vs Level） |
|---|---|---|---|---|---|---|
| 1 | `OS_FAMILY_UART` (`1u`) | `os_uart_listener` (`on_event`)<br>`os_uart_set_listener` (`uart.c:1596`) | `listener_slot` Detach → Drain | **`OS_UART_EV_ALL`** (`RX_READY \| TX_DONE \| ERROR`) | **缓冲流**：**增补 `os_uart_state.rx_unread_bytes`**（`uart.c:3327` 已调 `sync_dma_rx_progress_locked`）；`> 0` 时合成 `RX_READY` | 循环 `os_uart_read(..., IMMEDIATE)` 直至 `OS_TIMEOUT` |
| 2 | `OS_FAMILY_CAN` (`15u`) | `os_can_listener` (`on_event`)<br>`os_can_set_listener` (`can.c:2148`) | `listener_slot` Detach → Drain | **`OS_CAN_EV_ALL`** (`RX_READY \| TX_COMPLETE \| ERROR_WARNING \| ERROR_PASSIVE \| BUS_OFF \| RX_OVERRUN`) | **缓冲流**：**增补 `os_can_state.rx_queued_frames`**（源自 `st->rx_count`）；`> 0` 合成 `RX_READY`，`bus_state == BUS_OFF` 合成 `BUS_OFF` | 循环 `os_can_read_batch(..., IMMEDIATE)` 直至 `OS_TIMEOUT` |
| 3 | `OS_FAMILY_ADC_STREAM` (`14u`) | `os_adc_stream_listener` (`on_event`)<br>`os_adc_stream_set_listener` (`adc_stream.c:840`) | `listener_slot` Detach → Drain | **`OS_ADC_STREAM_EV_ALL`** (`DATA_READY \| OVERRUN \| ERROR`) | **缓冲流**：**增补 `os_adc_stream_state.queued_frames`**（源自 `(produced - consumed) / ch_cnt`）；`> 0` 合成 `DATA_READY` | 循环 `os_adc_stream_read(..., IMMEDIATE)` 直至 `OS_TIMEOUT` |
| 4 | `OS_FAMILY_INPUT` (`20u`) | `os_input_listener` (`on_event`)<br>`os_input_set_listener` (`input.c:1775`) | `listener_slot` Detach → Drain | **`OS_INPUT_EV_ALL`** (`DATA \| OVERFLOW \| ERROR`) | **缓冲流（既有字段就绪）**：`os_input_get_state()` → `queued_events > 0` 合成 `DATA`；`faulted` 合成 `ERROR` | 循环 `os_input_read(..., IMMEDIATE)` 直至 `OS_TIMEOUT` |
| 5 | `OS_FAMILY_USB_SERIAL` (`7u`) | `os_usb_serial_listener` (`on_event`)<br>`os_usb_serial_set_listener` (`usb_serial.c:1774`) | `listener_slot` Detach → Drain | **`OS_USB_SERIAL_EV_ALL`** (`RX_READY \| TX_DONE \| LINE_STATE \| LINE_CODING \| CONNECTED \| DISCONNECTED`) | **缓冲流（既有字段就绪）**：`os_usb_serial_get_state()` → `rx_buffered > 0` 合成 `RX_READY` | 循环 `os_usb_serial_read(..., IMMEDIATE)` 直至 `OS_TIMEOUT` |
| 6 | `OS_FAMILY_USB_BULK` (`8u`) | `os_usb_bulk_listener` (`on_event`)<br>`os_usb_bulk_set_listener` (`usb_bulk.c:1467`) | `listener_slot` Detach → Drain | **`OS_USB_BULK_EV_ALL`** (`RX_READY \| TX_DONE \| CONNECTED \| DISCONNECTED`) | **缓冲流（既有字段就绪）**：`os_usb_bulk_get_state()` → `rx_packet_ready` 合成 `RX_READY` | 调用 `os_usb_bulk_recv_packet(..., IMMEDIATE)` 直至 `OS_TIMEOUT` |
| 7 | `OS_FAMILY_RTC` (`21u`) | `os_rtc_watcher` (`on_alarm`, 含 `node`/`owner_id`)<br>`os_rtc_add_watcher` / `remove_watcher` (`rtc.c:2164`) | `watcher_list` 节点级 Detach → Drain | **`OS_RTC_EV_ALL_ALARMS`** (`ALARM_0 .. ALARM_3`；回调校验 `event != NULL && event->alarm_id < OS_RTC_MAX_ALARMS` 后转 `OS_RTC_EV_ALARM(event->alarm_id)`) | **锁存报警（既有字段就绪）**：`os_rtc_get_state()` → `(st.alarm_fired_mask & mask) != 0` 合成对应位 | 按 `events` 位号处理报警，必要时调 `os_rtc_get_time()` / `set_alarm()` |
| 8 | `OS_FAMILY_GPIO` (`11u`) | `os_gpio_listener` (`on_edge`)<br>`os_gpio_set_listener` (`gpio.c:1066`) | `listener_slot` Detach + 停 EXTI → Drain | **`OS_GPIO_EV_ALL`** (`OS_GPIO_EDGE_ACTIVATE \| OS_GPIO_EDGE_DEACTIVATE`；回调校验 `event != NULL` 后透传 `(uint32_t)event->edge`) | **纯硬件边沿**：EXTI 仅在安装监听器后开启；绑定后可调 `os_gpio_read()` 读初态电平 | 边沿通知；必要时调 `os_gpio_read()` 确认实时电平 |
| 9 | `OS_FAMILY_TIMER` (`26u`) | `os_timer_listener` (`on_event`)<br>`os_timer_set_listener` (`timer.c:1263`) | `ctrl_lock` + `listener_slot` Detach → Drain | **`OS_TIMER_EV_ALL`** (`EXPIRE \| CAPTURE \| OVERFLOW \| OVERCAPTURE`；回调校验 `event != NULL` 后透传 `event->events`) | **纯硬件边沿**：推荐在 `os_timer_start*()` 前绑定；Capture 模式可调 `os_timer_capture_read()` | Counter 读 `get_state()`；Capture 调 `capture_read()`；Encoder 调 `encoder_read()` |
| 10 | `OS_FAMILY_WDT` (`22u`) | `os_wdt_pretimeout_listener` (`on_pretimeout`)<br>`os_wdt_set_pretimeout_listener` (`wdt.c:972`) | `lifecycle_lock` + `listener_slot` Detach → Drain | **无掩码入参**；枚举 **`OS_WAITSET_WDT_EV_PRETIMEOUT = 1u << 0`**（`enum os_waitset_wdt_event_mask`） | **纯预警中断**：预超时仅在运行期间触发；当前状态可调 `os_wdt_get_state()` | 收到预警立即记录现场、紧急落盘或喂狗 |
| 11 | `OS_FAMILY_DAC` (`25u`) | `os_dac_listener` (`on_event`)<br>`os_dac_stream_set_listener` (`dac.c:1211`) | `ctrl_lock` + `listener_slot` Detach → Drain | **`OS_DAC_EV_ALL`** (`HALF_COMPLETE \| COMPLETE \| UNDERRUN \| DMA_ERROR`) | **纯 DMA 边沿**：推荐在 `os_dac_stream_start_*()` 前绑定；若流已异常停止可查 `os_dac_get_state()` | `HALF_COMPLETE` 填前半缓冲 + `commit_region`；`COMPLETE` 填后半缓冲；错误时 `stream_stop` |
| 12 | `OS_FAMILY_DISPLAY` (`17u`) | `os_display_listener` (`on_event`)<br>`os_display_set_listener` (`display.c:2611`) | `listener_slot` Detach → Drain | **`OS_DISPLAY_EV_ALL`** (`VSYNC \| RELOAD_DONE \| UNDERRUN \| ERROR`) | **纯扫描边沿**：周期 VSYNC / Reload 中断，无未读数据队列 | 收到 `VSYNC` / `RELOAD_DONE` 推进渲染帧与 `os_display_commit()` |
| 13 | `OS_FAMILY_ETH` (`16u`) | `os_eth_listener` (`on_event`)<br>`os_eth_set_listener` (`eth.c:1350`) | `listener_slot` Detach → Drain | **`OS_ETH_EV_ALL`** (`LINK_UP \| LINK_DOWN`) | **状态迁移**：绑定后可调 `os_eth_get_state()` 查当前 `link_up` / `speed_mbps` | 状态变化通知；查 `os_eth_get_state()` 获取最新协商速率与双工 |
| 14 | `OS_FAMILY_USB_NET` (`10u`) | `os_usb_net_listener` (`on_event`)<br>`os_usb_net_set_listener` (`usb_net.c:2202`) | `listener_slot` Detach → Drain | **`OS_USB_NET_EV_ALL`** (`LINK_UP \| LINK_DOWN`) | **状态迁移**：绑定后可调 `os_usb_net_get_state()` 查当前 `link_up` / `configured` | 状态变化通知 |
| 15 | `OS_FAMILY_USB_MSC` (`9u`) | `os_usb_msc_listener` (`on_event`)<br>`os_usb_msc_set_listener` (`usb_msc.c:4715`) | `listener_slot` Detach → Drain | **`OS_USB_MSC_EV_ALL`** (`ATTACHED \| DETACHED \| EJECTED \| MEDIA_LOST \| DISCONNECTED`) | **状态迁移**：绑定后可调 `os_usb_msc_get_state()` 查 `media_attached` / `host_ejected` | 处理介质弹出、掉卡或主机断开状态机 |
| 16 | `OS_FAMILY_USB_DEV` (`6u`) | `os_usb_dev_listener` (`on_event`, 含 `node`)<br>`os_usb_dev_watch*` / `unwatch*` (`usb_dev.c:1592`) | `watcher_list` 节点级 Detach → Drain | **`OS_USB_DEV_EV_ALL`** (`CONNECTED \| RESET \| CONFIGURED \| DISCONNECTED \| SUSPENDED \| RESUMED`) | **原子初态返回**：`os_waitset_usb_dev_watch_bind*` 透传可选 `os_usb_dev_state_info *out_initial`（锁内原子捕获；参数校验失败前先清零非空 `*out_initial`） | 非独占观察，与 `os_usb_dev_open` 共存；按 `events` 更新 USB 状态机 |
| 17a | `OS_FAMILY_BLOCK` (`5u`, 会话) | `os_block_listener` (`on_event`, 含 `node`)<br>`os_block_set_listener` (`block.c:2369`) | `listener_slot` Detach → Drain | **`OS_BLOCK_EV_ALL`** (`MEDIA_INSERTED \| MEDIA_REMOVED \| IO_ERROR`) | **会话态**：绑定前 `memset(&w->listener, 0, sizeof(w->listener))`；绑定后可调 `os_block_get_state()` 查 `media_stale` | 裸块独占会话错误/热插拔通知 |
| 17b | `OS_FAMILY_BLOCK` (`5u`, 观察) | `os_block_listener` (`on_event`, 含 `node`)<br>`os_block_watch_media*` / `unwatch_media*` (`block.c:2827`) | `watcher_list` 节点级 Detach → Drain | **`OS_BLOCK_EV_ALL`** (`MEDIA_INSERTED \| MEDIA_REMOVED \| IO_ERROR`) | **原子初态返回**：`bind` / `bind_path` 透传可选 `os_block_media_state *out_initial`（失败前清零；`bind_device` 按 `block.h:162` 签名无此参） | **非独占观察，与 FAT32 VFS 挂载共存**！收到插拔事件驱动挂载/卸载逻辑 |

> **关键审计发现（仅 3 处极小内核族增补，0 驱动改动，0 字节结构体膨胀）**：
> 上表 #4–#6（`input`、`usb_serial`、`usb_bulk`）的 `os_*_state` 均已暴露未读计数，而 #1–#3（`uart`、`can`、`adc_stream`）当前 `os_*_state` 仅暴露累计总量、缺失当前未读计数，导致 `open()` 自动启动后台 RX 后至 `bind()` 之间到达的数据可能失去初始就绪通知。
> 本设计在 WP1 对这 3 个内核族做精确零空洞增补（零芯片驱动修改，且 **3 个结构体 `sizeof` 均保持 0 B 增长**）：
> - **`nuttx/include/nuttx/typed/uart.h` (`os_uart_state`) + `uart.c:3328`**：将 `uint32_t rx_unread_bytes;` 置于 **`bool open;` 之前**（offset `40..43`，`open` 移至 `44`，利用原 `41..47` 尾填充，**保持 `sizeof(os_uart_state) == 48 B`、0 B 内部空洞**）；`uart.c` 赋值 `out->rx_unread_bytes = port->rx_unread_bytes;`；
> - **`nuttx/include/nuttx/typed/can.h` (`os_can_state`) + `can.c:2481`**：将 `uint8_t tdc_value;` 紧随 `uint8_t rec;` 排布（offset `10`），将 `uint32_t rx_queued_frames;` 置于 **`os_can_lec data_last_error;` 之后、`uint64_t rx_frames;` 之前**（offset `20..23`，完整填平原 `rx_frames` 8 字节对齐前的 4 B 间隙，**保持 `sizeof(os_can_state) == 64 B`、0 B 增长**）；`can.c` 赋值 `out->rx_queued_frames = st->rx_count;`；
> - **`nuttx/include/nuttx/typed/adc_stream.h` (`os_adc_stream_state`) + `adc_stream.c:824`**：将 `uint32_t queued_frames;` 置于 **`bool calibrated;` 之前**（offset `16..19`，`calibrated` 移至 `20`，利用原 `17..23` 尾填充，**保持 `sizeof(os_adc_stream_state) == 24 B`、0 B 内部空洞**）；`adc_stream.c` 赋值 `out->queued_frames = (st->produced_samples > st->consumed_samples && st->config.channel_count > 0u) ? (uint32_t)((st->produced_samples - st->consumed_samples) / st->config.channel_count) : 0u;`。

### 4.3 三大适配器原型与头文件卫生规范（`<nuttx/typed/waitset_adapters.h>`）

**头文件通用卫生规范**：
- `<nuttx/typed/waitset_adapters.h>` 必须显式包含 `<string.h>`（供 `memset` 使用）以及 `<nuttx/typed/waitset.h>` 与 17 个公开外设族头；
- 定义私有内联辅助函数消除重复复合字面量：
  ```c
  static inline os_result _os_waitset_core_res(uint16_t code)
  {
    return (os_result){ code, OS_DOMAIN_CORE, 0u, 0u };
  }
  ```
- **统一前置条件**：调用者在首次调用任何 `os_waitset_<fam>_bind*()` 之前，必须将 `os_waitset_<fam>` 包装结构体清零（`memset(&w, 0, sizeof(w))` 或 `= {0}`），以保证 `w.bound == false` 且嵌入的 `entry` / `os_watcher_node` 处于全零初态。

所有 18 组适配器严格遵循以下 3 个正交原型，**零 `void*`、全 `static inline`、统一单参 `unbind(&w)`**：

#### 原型 1：缓冲流 / 状态单监听器族（以 `uart` 为代表；同构于 `can` / `adc_stream` / `input` / `usb_serial` / `usb_bulk` / `eth` / `usb_net` / `usb_msc` / `dac` / `display` / `block` 会话模式）

> **注意 `block` 会话模式**：由于 `os_block_listener` 内嵌 `os_watcher_node node`，`os_waitset_block_bind()` 亦必须在设置 `on_event` 前执行 `memset(&w->listener, 0, sizeof(w->listener))`。

```c
typedef struct os_waitset_uart
{
  os_waitset_entry entry;
  os_uart_listener listener;
  os_uart          handle;
  bool             bound;
} os_waitset_uart;

static inline void _os_waitset_uart_on_event(os_uart_listener *self,
                                             uint32_t events)
{
  os_waitset_uart *w = OS_CONTAINER_OF(self, os_waitset_uart, listener);
  (void)os_waitset_signal(&w->entry, events);
}

static inline os_result os_waitset_uart_bind(os_waitset *ws,
                                             os_waitset_uart *w,
                                             os_uart uart,
                                             uint32_t event_mask,
                                             uint64_t user_key,
                                             uint32_t flags)
{
  os_result res;

  if (ws == NULL || w == NULL ||
      event_mask == 0u || (event_mask & ~(uint32_t)OS_UART_EV_ALL) != 0u)
    {
      return _os_waitset_core_res(OS_INVALID_ARGUMENT);
    }

  if (w->bound)
    {
      return _os_waitset_core_res(OS_ALREADY_EXISTS);
    }

  res = os_waitset_attach(ws, &w->entry, (uint32_t)OS_FAMILY_UART,
                          user_key, flags);
  if (res.code != OS_OK)
    {
      return res;
    }

  memset(&w->listener, 0, sizeof(w->listener));
  w->listener.on_event = _os_waitset_uart_on_event;
  w->handle = uart;
  w->bound = true; /* Set before install so state is coherent upon immediate ISR */

  res = os_uart_set_listener(uart, &w->listener, event_mask);
  if (res.code != OS_OK)
    {
      w->bound = false;
      w->handle = OS_UART_INVALID;
      (void)os_waitset_detach(&w->entry);
      return res;
    }

  /* Initial-readiness snapshot: synthesize RX_READY if bytes already queued */
  if ((event_mask & (uint32_t)OS_UART_EV_RX_READY) != 0u)
    {
      os_uart_state st;
      if (os_uart_get_state(uart, &st).code == OS_OK &&
          st.rx_unread_bytes > 0u)
        {
          (void)os_waitset_signal(&w->entry, (uint32_t)OS_UART_EV_RX_READY);
        }
    }

  return OS_RESULT_OK;
}

static inline os_result os_waitset_uart_unbind(os_waitset_uart *w)
{
  os_result res;
  os_result dres;

  if (w == NULL)
    {
      return _os_waitset_core_res(OS_INVALID_ARGUMENT);
    }

  if (!w->bound)
    {
      return OS_RESULT_OK;
    }

  /* Strict Fail-Closed teardown:
   * Only OS_OK (drained) and OS_NOT_FOUND (session already closed & drained)
   * prove zero in-flight ISR. OS_CANCELLED (concurrent close() still draining!),
   * OS_UNAVAILABLE (device resetting/uninitialized), OS_INVALID_CONTEXT,
   * or any other error MUST fail closed WITHOUT detaching entry or clearing bound.
   */
  res = os_uart_set_listener(w->handle, NULL, 0u);
  if (!_os_waitset_unbind_code_safe(res.code))
    {
      return res;
    }

  dres = os_waitset_detach(&w->entry);
  if (dres.code != OS_OK && dres.code != OS_NOT_FOUND)
    {
      return dres;
    }

  w->handle = OS_UART_INVALID;
  w->bound = false;
  return OS_RESULT_OK;
}
```

#### 原型 2：富载荷单监听器族（`gpio` / `timer` / `wdt`）

- **`gpio`**：`bind` 校验 `event_mask == 0u || (event_mask & ~(uint32_t)OS_GPIO_EV_ALL) != 0u`；蹦床校验 `if (event != NULL)` 后调用 `(void)os_waitset_signal(&w->entry, (uint32_t)event->edge);`。
- **`timer`**：`bind` 校验 `event_mask == 0u || (event_mask & ~(uint32_t)OS_TIMER_EV_ALL) != 0u`；蹦床校验 `if (event != NULL)` 后调用 `(void)os_waitset_signal(&w->entry, event->events);`。
- **`wdt`**：在 `<nuttx/typed/waitset_adapters.h>` 中定义强类型 C 枚举（禁止裸宏）：
  ```c
  typedef enum os_waitset_wdt_event_mask
  {
    OS_WAITSET_WDT_EV_PRETIMEOUT = 1u << 0
  } os_waitset_wdt_event_mask;
  ```
  蹦床执行 `(void)os_waitset_signal(&w->entry, (uint32_t)OS_WAITSET_WDT_EV_PRETIMEOUT);`，且 `os_waitset_wdt_bind(ws, w, wdt, user_key, flags)` 不带冗余 `event_mask` 参数；`unbind` 遵循与原型 1 完全一致的 Fail-Closed 白名单。

#### 原型 3：多观察者族（`rtc` / `block_watch` / `usb_dev_watch`）

- **`rtc`**：
  - `bind` 校验 `event_mask == 0u || (event_mask & ~(uint32_t)OS_RTC_EV_ALL_ALARMS) != 0u`；
  - 每次 `bind` 前显式 `memset(&w->watcher, 0, sizeof(w->watcher))`（清零 `os_watcher_node` 与 `owner_id`），先置 `w->bound = true` 再调 `os_rtc_add_watcher()`，失败回滚；
  - 蹦床严格防护：`if (event != NULL && event->alarm_id < OS_RTC_MAX_ALARMS) { (void)os_waitset_signal(&w->entry, OS_RTC_EV_ALARM(event->alarm_id)); }`；
  - 初始锁存快照：调用 `os_rtc_get_state()`，若 `(st.alarm_fired_mask & event_mask) != 0u` 合成对应位；
  - `unbind` 遵循原型 1 严格 Fail-Closed 白名单（仅 `OS_OK` / `OS_NOT_FOUND`）与 `detach` 错误检查。
- **`block_watch` / `usb_dev_watch`**：
  - 结构体内使用 `os_waitset_target_kind`（`ALIAS` / `PATH` / `DEVICE`）与目标联合体，**按值存储 `os_block_alias` / `os_usb_dev_alias`**（避免调用者栈上临时 `os_*_alias` 结构体在 `bind` 返回后悬垂！同时在 API 注释中明确：调用者须保证 `alias.name` 与 `path` 所指字符串存储在 `unbind()` 完成前保持有效）：
    ```c
    typedef enum os_waitset_target_kind
    {
      OS_WAITSET_TARGET_NONE   = 0u,
      OS_WAITSET_TARGET_ALIAS  = 1u,
      OS_WAITSET_TARGET_PATH   = 2u,
      OS_WAITSET_TARGET_DEVICE = 3u
    } os_waitset_target_kind;
    ```
  - 全部 `os_waitset_block_watch_bind*()` 与 `os_waitset_usb_dev_watch_bind*()`：
    1. 若传入了非空 `out_initial`，必须在任何前置参数校验失败（如 `ws == NULL`、`w == NULL`、目标为空、`event_mask` 含 0 或未知位 `OS_BLOCK_EV_ALL` / `OS_USB_DEV_EV_ALL`、或 `w->bound` 为真）返回之前执行 `memset(out_initial, 0, sizeof(*out_initial))`，杜绝调用者读取未初始化输出结构体；
    2. 每次 `bind` 前 `memset(&w->listener, 0, sizeof(w->listener))`，先置 `w->bound = true` 再调 `watch*()`，失败回滚；
    3. `os_waitset_block_watch_unbind(&w)` 与 `os_waitset_usb_dev_watch_unbind(&w)` 保持统一单参签名，并执行原型 1 严格 Fail-Closed 白名单与 `detach` 错误检查。

### 4.4 标准 C 单线程 Reactor 用法示例

```c
#include <nuttx/typed/waitset_adapters.h>
#include <generated/typed/devices.h>
#include <string.h>

enum { KEY_TIMER = 1u, KEY_KEY0 = 2u, KEY_UART = 3u, KEY_STOP = 4u };

os_result run_reactor(os_timer timer, os_gpio key0, os_uart uart,
                      os_waitset *ws, os_waitset_entry *stop_sig)
{
  os_waitset_timer w_tim;
  os_waitset_gpio  w_key;
  os_waitset_uart  w_uart;
  os_waitset_event evs[8];
  uint32_t count = 0u;
  uint8_t rx_buf[128];

  memset(&w_tim, 0, sizeof(w_tim));
  memset(&w_key, 0, sizeof(w_key));
  memset(&w_uart, 0, sizeof(w_uart));

  OS_TRY(os_waitset_init(ws));
  OS_TRY(os_waitset_attach_signal(ws, stop_sig, KEY_STOP, OS_WAITSET_FLAG_NONE));
  OS_TRY(os_waitset_timer_bind(ws, &w_tim, timer, OS_TIMER_EV_EXPIRE, KEY_TIMER, OS_WAITSET_FLAG_NONE));
  OS_TRY(os_waitset_gpio_bind(ws, &w_key, key0, OS_GPIO_EDGE_ACTIVATE, KEY_KEY0, OS_WAITSET_FLAG_NONE));
  OS_TRY(os_waitset_uart_bind(ws, &w_uart, uart, OS_UART_EV_RX_READY | OS_UART_EV_ERROR, KEY_UART, OS_WAITSET_FLAG_NONE));
  OS_TRY(os_timer_start_periodic(timer, UINT64_C(100000000))); /* 100 ms */

  for (; ; )
    {
      os_result r = os_waitset_wait(ws, evs, 8u, &count, OS_DEADLINE_MS(5000));
      if (r.code == OS_TIMEOUT)
        {
          continue; /* Heartbeat / idle housekeeping */
        }
      if (r.code != OS_OK)
        {
          break; /* OS_CANCELLED on os_waitset_abort() */
        }

      for (uint32_t i = 0u; i < count; i++)
        {
          if (evs[i].source_kind == OS_WAITSET_SOURCE_SIGNAL && evs[i].user_key == KEY_STOP)
            {
              goto teardown;
            }
          else if (evs[i].source_kind == OS_FAMILY_UART &&
                   (evs[i].events & OS_UART_EV_RX_READY) != 0u)
            {
              os_uart_rx_info info;
              /* Drain-until-empty loop */
              while (os_uart_read(uart, rx_buf, sizeof(rx_buf),
                                  OS_DEADLINE_IMMEDIATE, &info).code == OS_OK)
                {
                  /* Process rx_buf[0..info.bytes_read) */
                }
            }
          else if (evs[i].source_kind == OS_FAMILY_TIMER)
            {
              /* 100 ms periodic tick */
            }
          else if (evs[i].source_kind == OS_FAMILY_GPIO)
            {
              /* Button pressed */
            }
        }
    }

teardown:
  (void)os_timer_stop(timer);
  (void)os_waitset_uart_unbind(&w_uart);
  (void)os_waitset_gpio_unbind(&w_key);
  (void)os_waitset_timer_unbind(&w_tim);
  (void)os_waitset_detach(stop_sig);
  return os_waitset_destroy(ws);
}
```

---

## 5. .NET NativeAOT C# `async`/`await` 互操作蓝图

在嵌入式 .NET NativeAOT 中，**严禁从硬件 ISR 直接逆向调用托管 C# 委托**（会破坏 GC 安全点、栈边界与不可重入运行时状态）。`os_waitset` 提供了零托管 ISR 重入、零每帧 GC 分配的桥接范式：

```mermaid
sequenceDiagram
  participant ISR as MCU Hardware ISRs (UART / CAN / TIM / GPIO)
  participant C as Native C waitset.c (O(1), Zero Managed Re-entry)
  participant Pump as 1x C# Dedicated Reactor Thread (NativeAOT)
  participant Task as C# async/await Tasks (ValueTask / TCS)

  ISR->>C: os_waitset_signal(&w.entry, OS_UART_EV_RX_READY)
  Note over ISR,C: Pure C (~10 instructions); ZERO managed code executed in ISR
  C-->>Pump: os_waitset_wait(ws, stackalloc OsWaitsetEvent[16], &count, dl)
  Pump->>Task: Dispatch ev.UserKey -> TrySetResult(ev.Events)
  Note over Task: Caller drains via os_uart_read(..., IMMEDIATE) in managed thread context
  Task-->>C: CancellationToken.Register -> os_waitset_signal(&cancelSig, 1)
```

### 5.1 Blittable C# P/Invoke 定义与零 GC 分配泵循环

**C 导出符号边界说明**：
- **核心引擎 11 个外部 C 符号**（`os_waitset_init` / `destroy` / `attach` / `detach` / `signal` / `rearm` / `wait` / `wake` / `abort` / `reset_abort` / `get_state`）均由 `waitset.c` 直接导出，托管层可直接通过 `[LibraryImport("*")]` P/Invoke 调用（注意：`os_waitset_user_signal` 与 `os_waitset_attach_signal` 是 C 头文件 `static inline` 辅助函数，没有链接符号，P/Invoke 必须绑定实际导出符号 **`os_waitset_signal`** 与 **`os_waitset_attach`**）；
- **外设族适配器**（`os_waitset_<fam>_bind*` / `unbind`）为 `waitset_adapters.h` 中的纯 `static inline` 函数，NativeAOT 应用仅需在自身极小 C 胶水编译单元（例如 `app_waitset_glue.c`）中按需包装所用的外设族 `bind` / `unbind` 导出函数，既保持固件零未用族链接膨胀，又完全避免托管代码触碰 ISR 回调。

```csharp
[StructLayout(LayoutKind.Sequential)]
public struct OsDeadline
{
    public ulong MonotonicNs; // Strict ABI parity with C struct os_deadline
}

[StructLayout(LayoutKind.Sequential, Size = 24)]
public struct OsWaitsetEvent
{
    public ulong UserKey;    // Offset  0..7
    public uint  Events;     // Offset  8..11 (native OS_<FAM>_EV_* bitmask)
    public uint  SourceKind; // Offset 12..15 (OS_FAMILY_* or OS_WAITSET_SOURCE_*)
    public nint  Entry;      // Offset 16..19 (+ 4 B zero pad on ARM32) / 16..23 (x64)
}

internal static partial class WaitsetNative
{
    [LibraryImport("*", EntryPoint = "os_waitset_wait")]
    internal static unsafe partial OsResult os_waitset_wait(
        OsWaitset* ws, OsWaitsetEvent* outEvents, uint maxEvents,
        out uint outCount, OsDeadline deadline);

    [LibraryImport("*", EntryPoint = "os_waitset_wake")]
    internal static unsafe partial OsResult os_waitset_wake(OsWaitset* ws);

    [LibraryImport("*", EntryPoint = "os_waitset_signal")]
    internal static unsafe partial OsResult os_waitset_signal(
        OsWaitsetEntry* entry, uint events);

    [LibraryImport("*", EntryPoint = "os_waitset_abort")]
    internal static unsafe partial OsResult os_waitset_abort(OsWaitset* ws);
}
```

**关键工程约束**：
1. **固定地址对象**：托管侧将 `os_waitset` 与 `os_waitset_<fam>` 分配在 `NativeMemory.AllocZeroed`（仅启动/绑定期分配一次，热路径零堆分配）或 `GCHandle.Alloc(..., Pinned)` 固定内存，确保 C 侧侵入式链表指针在 GC 压缩期间永不移动；
2. **零每帧分配收割**：泵线程在栈上声明 `OsWaitsetEvent* batch = stackalloc OsWaitsetEvent[16];`（384 B），单次 P/Invoke 批量取回就绪事件，按 `ev.UserKey` 索引固定槽位数组 `IWaitsetSlot[]`（$O(1)$ 数组下标，零装箱、零字典哈希）触发 `ManualResetValueTaskSourceCore<uint>.SetResult(ev.Events)`；
3. **`CancellationToken` 无竞态集成与同步排空铁律**：注册 `CancellationTokenRegistration reg = ct.Register(static s => WaitsetNative.os_waitset_signal((OsWaitsetEntry*)s, 1u), cancelEntryPtr);`（或对整泵关停调用 `WaitsetNative.os_waitset_abort(ws)`），即使在进入 `os_waitset_wait()` 前 1 µs 取消，锁存事件也能保证零丢取消唤醒。**拆卸时必须在 `os_waitset_detach()` / `os_waitset_destroy()` 之前调用 `reg.Dispose()`**（`Dispose()` 会同步等待任何在途取消回调执行完毕；**严禁**以 `reg.Unregister()` 替代，因为 `Unregister()` 不会等待正在并发执行 `os_waitset_signal()` 的取消回调返回，会导致 UAF）。

---

## 6. 构建接线与验证计划

### 6.1 构建集成（最小改动）

| 文件 | 变更内容 |
|---|---|
| `nuttx/drivers/typed/CMakeLists.txt` | 将 `"${CMAKE_CURRENT_LIST_DIR}/core/waitset.c"` 加入 `TYPED_FAMILY_SRCS`（与 `core/core.c` 并列，自动继承 `-Wall -Wextra -Werror`） |
| `nuttx/drivers/typed/tests/CMakeLists.txt` | 将 `"${NUTTX_DIR}/drivers/typed/core/waitset.c"` 加入 `TYPED_FAMILY_SRCS`；新增 `typed_waitset`（全量测试）与 `typed_waitset_link_iso`（仅链接 `core.c + waitset.c + platform/{dtb_decode,boot,dma_topology,dma_heap,dma_map}.c + uart.c + timer.c`，**显式排除其余 15 个产事件族 `.c`**，验证零未用族符号泄漏）两个 Host ASan 目标 |

### 6.2 Host Clang ASan + 多线程压测矩阵（`nuttx/drivers/typed/tests/test_waitset.c`）

| 编号 | 测试用例 | 验证目标 |
|---|---|---|
| `WS-T01` | ABI 布局、魔数双检与参数边界校验 | 静态断言 `sizeof`/`_Alignof`/`offsetof`；测试 NULL、未初始化非零栈内存（验证锁前 `magic` 快检零死锁）、魔数破坏、`max_events == 0`、非法保留 `source_kind`（`NONE`/`WAKE`/`0x102..0x0FFF`）、重复 `attach`（`OS_ALREADY_EXISTS`）、未绑定 `detach`（`OS_NOT_FOUND`）、模拟 ISR 上下文拒调线程态 API（`OS_INVALID_CONTEXT` 且绝不触碰 `*out_count`）、非 `OS_OK` 返回均清零 `*out_count` 与 `_entry_pad == 0` |
| `WS-T02` | FIFO 公平顺序与位掩码合并 | 依次发信 `E1, E2, E3` 并重复发信 `E1` 新事件位：验证输出严格按 `[E1(merged), E2, E3]` 顺序返回，且 `max_events = 2` 分两批收割零丢事件 |
| `WS-T03` | `OS_WAITSET_FLAG_ONESHOT` 与 `rearm` 竞态 | 交付后自动 `disarmed`；在 `disarmed` 期间持续注入新事件位验证不被第二线程抢收；调用 `os_waitset_rearm()` 后立即重新入队零丢边沿 |
| `WS-T04` | `wake_pending` + `ready_head` 优先级与防饿死 | 同时存在多条 `ready_head` 就绪条目与 `wake_pending == true` 时，验证 `os_waitset_wait(..., max_events = 1)` 优先交付 `OS_WAITSET_SOURCE_WAKE`（`user_key == 0, events == OS_WAITSET_EV_WAKE, entry == NULL`），在高频持续硬件事件流下 `wake()` 永不被饿死；以及 `attach_signal` + `os_waitset_signal` 独立 32 位掩码 |
| `WS-T05` | 接力唤醒（Baton-Pass Relay）专项验证 | 2 条线程阻塞在 `os_waitset_wait(..., max_events = 1)`，单次注入 2 条就绪条目（或 1 条就绪 + 1 次 `wake`）：验证线程 1 收割第 1 条后确定性接力唤醒线程 2 收割第 2 条，零滞留 |
| `WS-T06` | `abort()` + `reset_abort()` 与唤醒等待者并发竞态 | 4 个并发等待者休眠时调用 `os_waitset_abort()` 验证全部返回 `OS_CANCELLED` 且不消耗挂起就绪事件；高并发交替 `abort()` / `reset_abort()` / `signal()` / `wait()` 验证 `next` 预存快照零 UAF 及状态恢复后正常收割 |
| `WS-T07` | 并发 `detach()` vs `signal()` / `rearm()` 与重复 `detach()` | 生产者高频调用 `os_waitset_signal()` / `rearm()` 同时消费者反复 `detach()` + 重复 `detach()`：验证锁内 `magic && ep->ws == ws` 双检彻底杜绝已摘除节点重入队、`bound_count` 永不下溢且二次 `detach()` 返回 `OS_NOT_FOUND` |
| `WS-T07b` | 并发双 `waitset` CAS `attach()` 与高速 `detach`/`reattach` 释放序压测 | 双线程跨 `ws1`/`ws2` 竞争绑定同一 `entry`（1,500 轮）验证原子 CAS 严格单赢家（`OS_OK` / `OS_ALREADY_EXISTS`）与元数据完整性；叠加高速跨 `ws` `attach`/`signal`/`detach` 并发压测验证“先清字段再 release 置空 `ep->ws`”零踩踏、零 ASan 告警 |
| `WS-T08` | 栈局部等待者超时-vs-ISR 高频竞态（ASan 零 UAF） | 4 条生产者线程 + 4 条消费者线程高频交替 `OS_DEADLINE_MS(1)` 超时与 `signal()` / `abort()` 持续 10,000+ 轮，配合 Clang `-fsanitize=address` 实证会合排空协议零栈 UAF、零接力漏唤醒、零死锁 |
| `WS-T09` | `destroy` Fail-Closed 与四步关停协议 | 存在已绑定条目或活跃等待者时 `os_waitset_destroy()` 确定性返回 `OS_BUSY`；完成 `abort → join → quiesce & unbind/detach → destroy` 后返回 `OS_OK` |
| `WS-T10` | 全 16 个带掩码适配器未知 `event_mask` 位拦截 + `*out_initial` 清零 | 逐一验证 16 个带掩码外设族适配器对 `event_mask == 0u` 及未知高位（`~(uint32_t)OS_<FAM>_EV_ALL` / `~(uint32_t)OS_RTC_EV_ALL_ALARMS`）一律返回 `OS_INVALID_ARGUMENT`；验证 `block_watch` / `usb_dev_watch` 失败路径清零非空 `*out_initial` |
| `WS-T11` | 全 17 族适配器端到端、初始就绪快照与 `unbind()` Fail-Closed | 使用各族 Host Mock 后端验证全部 18 组 `bind`/`unbind`、绑定前预塞数据（`uart`/`can`/`adc_stream`/`input`/`usb_serial`/`usb_bulk`/`rtc`）自动合成初始就绪事件；验证 `close()` **返回后**再 `unbind()` 干净释放 `bound_count`（`OS_OK`）；以及模拟并发 `close()` 仍在途致族注销返回 `OS_CANCELLED` 时 `unbind()` 严格 Fail-Closed 返回 `OS_CANCELLED` 且保持 `w->bound == true` 与 `bound_count` 不变 |
| `WS-T11b` | Vector A 专项回归：ISR 在途时 `close()` 先锁存 `closing=true` 后再调 `unbind()` | ISR 阻塞于 `listener_slot`，`close()` 线程先行启动并锁存 `closing = true` 后，主线程调用 `os_waitset_uart_unbind()`：验证直接返回 `OS_CANCELLED` Fail-Closed（保持 `w.bound == true`、`bound_count == 1`），放行 ISR 并 join `close()` 后重调 `unbind()` 干净返回 `OS_OK` 与零泄漏 |
| `WS-T12` | 局部族链接隔离测试（`typed_waitset_link_iso`） | 仅链接 `core.c + waitset.c + platform/{dtb_decode,boot,dma_topology,dma_heap,dma_map}.c + uart.c + timer.c`（**显式排除其余 15 个产事件族 `.c`**），源码 `#include <nuttx/typed/waitset_adapters.h>` 并仅调用 `uart` 与 `timer` 适配器，验证零警告编译、零未定义符号链接 |

### 6.3 真实硬件 NSH 实测计划（`apps/testing/typed_waitset_test/` → `waitset_test`）

面向真实板卡 **`ics-stm32h743xi`**（核验自 `modules/ICS/boards/ics-stm32h743xi/devicetree/board.cs`）：
- **注意板级事实**：`ics-stm32h743xi` 上 `uart0`（`OS_ALIAS_DEBUG`）已被 `Chosen.Console = "uart0"` 的 `/dev/console` 独占打开，因此在保留 NSH 串口交互的默认实测中，**不抢占 `uart0`**，改为单线程同时多路复用：
  1. `OS_ALIAS_TIMER`（`timer0` / 32-bit `TIM5`，100 ms 周期硬件定时器中断）；
  2. `OS_ALIAS_KEY0` + `OS_ALIAS_WKUP`（`PA8` / `PA2` 物理按键 EXTI 中断，带 20 ms 消抖）；
  3. `OS_ALIAS_RTC`（`rtc0` 1 秒硬件闹钟多观察者）；
  4. `OS_ALIAS_USB_CDC0`（`usb_cdc0` USB VCOM 接收流，或在具备第二串口如 `ics-stm32h723zg` `uart1` 时复用 `uart`）；
  5. 独立辅助线程触发的 `OS_WAITSET_SOURCE_SIGNAL` 软件信号源与关停 `os_waitset_abort()`。
- **验收判据**：1 条 Reactor 线程同时稳定响应定时节拍、实时按键按下、RTC 闹钟、VCOM/UART 报文与软件停止命令；退出时 `os_waitset_get_state()` 核实 `bound_count == 0 && active_waiters == 0`，`os_waitset_destroy()` 返回 `OS_OK`，连续运行 3 轮无泄漏、无硬错误。

---

## 7. 实施工作包（Work Packages）

| 工作包 | 范围与交付文件 | 依赖 | 验收门禁 |
|---|---|---|---|
| **WS-WP1：核心引擎 + 3 族零增长遥测 + 核心 ASan 压测** | 1. 新增 `nuttx/include/nuttx/typed/waitset.h`（外部原型严格先于 `static inline`）、`nuttx/drivers/typed/core/waitset.c`<br>2. 零增长增补 `os_uart_state.rx_unread_bytes`（48 B）、`os_can_state.rx_queued_frames`（64 B）、`os_adc_stream_state.queued_frames`（24 B）及对应 `get_state` 赋值<br>3. 接线 `nuttx/drivers/typed/CMakeLists.txt` 与 `tests/CMakeLists.txt`<br>4. 新增 `nuttx/drivers/typed/tests/test_waitset.c`（覆盖 `WS-T01..T09`） | Gate A Round 2 通过 | Host Clang ASan 全部既有测试 + `typed_waitset` (`WS-T01..T09`) 100% 通过，`-Wall -Wextra -Werror` 零警告 |
| **WS-WP2：全 17 族纯头文件正交适配器 + 索引工具修复 + 链接隔离测试** | 1. 新增 `nuttx/include/nuttx/typed/waitset_adapters.h`（全 17 族 / 18 组 `bind`/`unbind` + 未知掩码位校验 + Fail-Closed `unbind` + 初始就绪快照）<br>2. 修复 `nuttx/tools/generate_typed_api_index.py`：使顶层 `static inline ... { ... }` 块独立终止语句边界并索引公开非 `_` 前缀 `static inline` API（同步修复既有 `dac.h` 中 `os_dac_listener` 被吞并缺陷）<br>3. 扩充 `test_waitset.c` 覆盖 `WS-T10..T11`<br>4. 新增 `typed_waitset_link_iso` 目标（仅链接 `core.c + waitset.c + platform/{dtb_decode,boot,dma_topology,dma_heap,dma_map}.c + uart.c + timer.c`）覆盖 `WS-T12` | WS-WP1 | 全 17 族适配器 Host ASan (`WS-T01..T11`) 100% 通过；`typed_waitset_link_iso` (`WS-T12`) 零警告零未定义符号；`generate_typed_api_index.py` 正确索引 `waitset.h` / `waitset_adapters.h` 与 `os_dac_listener` |
| **WS-WP3：真实硅片 NSH 演示应用、H743 上板验收与文档/架构门禁** | 1. 新增 `apps/testing/typed_waitset_test/`（`waitset_test` 命令 + `CSConfig.cs` / `Kconfig` / `CMakeLists.txt`）<br>2. 同步 [v2-requirements.md](../v2-requirements.md) `DEC-17` 澄清、[PRODUCT-ARCHITECTURE.md](../PRODUCT-ARCHITECTURE.md) §5.10 并重新生成 [API-INDEX.md](../API-INDEX.md)<br>3. 编译并烧录 `ics-stm32h743xi` 实测 `waitset_test` | WS-WP2 | 1. `python nuttx/tools/generate_typed_api_index.py --check` 通过<br>2. `python nuttx/tools/check_typed_doc_symbols.py` 通过<br>3. `python nuttx/tools/CSConfig/Tests/check_architecture_boundaries.py` 通过<br>4. STM32H743 实机单线程多路复用 `timer0 + key0/wkup + rtc0 + usb_cdc0 + sw_signal` 实测通过且退场零泄漏 |
