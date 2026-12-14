# 强类型硬件看门狗外设族（`OS_FAMILY_WDT`）与 STM32H7 IWDG/WWDG 设计规范

> **文档状态**：**Gate A Design Specification v2（已 100% 闭环 Round 1 双独立评审全部 3 P0 / 5 P1 / 3 P2 / 1 P3 缺陷）**  
> **对齐基线**：[PRODUCT-ARCHITECTURE.md](../PRODUCT-ARCHITECTURE.md)、[v2-requirements.md](../v2-requirements.md)（DEC-1..17）、[nuttx/AGENTS.md](../../../../AGENTS.md)、[devicetree-dsl-v3.md](devicetree-dsl-v3.md)  
> **锁定标识**：**`OS_FAMILY_WDT = 22u`**（`<nuttx/typed/types.h>`，与 `19u=JPEG` / `20u=INPUT` / `21u=RTC` / `23u=CRC` 正交无冲突）、错误域 **`OS_DOMAIN_WDT = 15u`**（已在 `types.h:59` 预留）、启动层级 **`OS_INIT_LEVEL_BUS = 30u`**、会话停泊 **`IsSessionParked = true`**、逆序卸载秩 **`TeardownOrder = 52`**（逆序复位时先于全部总线/显示/外设停止可停看门狗）  
> **核心原则**：**安全优先（Fail-Closed）**、**100% 跨 ISA 中立与零 `void *`**、**单叶自旋锁 `session.lock` + 零死锁生命周期全序**、**双计数零 UAF 预警回调**、**100% ST 官方 `HAL_IWDG_*` / `HAL_WWDG_*` / `__HAL_DBGMCU_*` / `LL_RCC_GetAPB3Prescaler()`（零裸寄存器写入、零未编符号依赖）**、**`boot.c` / `dtb_decode.c` / `NuttXFamilyRegistry.cs` 零行改动**。

---

## 0. Gate A Round 1 评审闭环矩阵（Closure Matrix）

Round 1 基线：Auditor #1（Public C ABI / Concurrency / DSL v3）`7.9/10`（3 P0, 4 P1, 2 P2, 1 P3）；Auditor #2（STM32H7 HAL / Solvers / Stage 0 Latch / DBGMCU）`9.3/10`（0 P0, 1 P1, 2 P2, 1 P3）。以下全部 12 项缺陷已在 **v2** 100% 闭环：

| ID | 级别 | 问题摘要 | v2 落点 | 具体闭环方案 |
| --- | --- | --- | --- | --- |
| **C-01** | **P0** | 双自旋锁（`priv->lock` vs `session.lock`）死锁与 `close()`/`on_pretimeout` 竞态 | §2.4, §3.2 | 删除 `priv->lock`，全族统一单叶自旋锁 `priv->session.lock`；`on_pretimeout` 在有监听器时双计数进入 `session` + `listener_slot`（第二项失败即回滚第一项），无监听器直接 `pretimeout_count++` 返回；确立严格零死锁全序（任何路径持 `active_ops` 时绝不申请 `lifecycle_lock`）与 4 步 `close()` 协议。 |
| **C-02** | **P0** | 跨 ISA 对齐、`os_wdt_dev` 缺失及 LP64 `sync_storage` 过小 | §2.1–2.2, §3.3 | `os_wdt_state.last_feed_us` 与 `os_wdt_pretimeout_event.timestamp_ns` 加 `_Alignas(8)`；补齐显式 `reserved[]` 与全套 `sizeof`/`_Alignof` `_Static_assert`；补全 `<nuttx/typed/backend/wdt_storage.h>` 并按 `sizeof(uintptr_t)` 分档 `OS_WDT_SYNC_STORAGE_WORDS`（`32u` = 256 B @ 32-bit / `40u` = 320 B @ 64-bit，覆盖 LP64 NuttX PI `sem_t == 56 B`）。 |
| **C-03** | **P0** | 公开内核头文件注释残留芯片/厂商专有术语 | §2.1–2.3, §3.1 | 彻底清除 `<nuttx/typed/wdt.h>` 与 `<nuttx/typed/backend/wdt.h>` 注释中所有 `STM32`/`IWDG`/`WWDG`/`EWI`/`LSI`/`PCLK3` 字样，替换为跨 ISA 中立措辞。 |
| **C-04** | **P1** | `LL_RCC_CALC_PCLK3_FREQ()` 引用未编译的 `LL_RCC_PrescTable` 必致链接失败 | §1.2, §4.1, §4.4 | 改用 `HAL_RCC_GetHCLKFreq() >> shift` 配合 5 分支 `switch (LL_RCC_GetAPB3Prescaler())`（`LL_RCC_APB3_DIV_1..16`），纯 `__STATIC_INLINE`，0 新增 `.c`、0 裸寄存器、0 B 栈。 |
| **C-05** | **P1** | `os_wdt_info.actual_timeout_us` 与 `os_wdt_state.timeout_us` 重复且破坏不可变性 | §2.2, §3.1, §3.3 | 删除 `os_wdt_info.actual_timeout_us`，`os_wdt_info` 收敛为纯不可变 **24 B** 能力快照；运行期定时值唯一归属 `os_wdt_state`。 |
| **C-06** | **P1** | Host 单测下 `os_typed_irqs_disabled()` 恒为 `false` 导致 ISR 拦截失效 | §2.4, §3.2 | 所有线程态 API（`open*`/`close`/`start`/`stop`/`set_pretimeout_listener`）统一使用 `up_interrupt_context() || os_typed_irqs_disabled()`。 |
| **C-07** | **P1** | `WDT-WP1` 漏列 `Gfx2dFamilyChecks.cs` / `API-INDEX.md` 及 §5 DSL v3 契约细节 | §5.1–5.2, §6.1–6.2 | `WDT-WP1` 纳入 `Gfx2dFamilyChecks.cs`（放宽末位断言为 `idxGfx2d > idxUsbNet`）与 `API-INDEX.md` 重生/校核；§5 补全 `Bind()`、`IsRemapOnly`、无哑元 `CIdent` 的 `ConfigSchema`、`Support()`、`ValidateStandaloneDeviceName`、`Flags != 0u`、`MergeCapacity` 溢出/零值守卫。 |
| **C-08** | **P1** | 边界与失败语义未闭环（live reconfig 失败、`family_reset`、`set_listener`、`stop` 判序、WWDG 求解错误码） | §2.4, §3.1–3.2, §4.4 | 逐项锁定：live reconfig 失败清 `reconfiguring` 并保留原 `running`/定时；`family_reset` 置 `resetting=true`、停可停狗、排空监听器、仅 `!running && hw_powered` 时 `session_close`；`set_listener` 校验 `on_pretimeout != NULL` 且允许 `start()` 前预装；`stop()` 先判 `CAP_STOPPABLE` 再判 `running`；WWDG 超最大 1-tick 预警返 `OS_INVALID_ARGUMENT / OS_WDT_ERR_PRETIMEOUT_UNSUP`，明晰 `OS_UNSUPPORTED` vs `OS_INVALID_ARGUMENT`。 |
| **C-09** | **P2** | WWDG `os_device_irq_attach()`、`EWIMode` 赋值与失败回滚未显式落笔 | §4.4 | `probe()` 一次性 `os_device_irq_attach`（保持 NVIC 屏蔽）；`start()` 显式写 `EWIMode` 并在 `HAL_WWDG_Init()` 失败时调 `os_device_irq_disable()`；`session_close()` 仅在 `!running` 时屏蔽 IRQ（不解挂）。 |
| **C-10** | **P2** | `stm32h7_iwdg.h`/`stm32h7_wwdg.h` 缺 `#ifdef USE_HAL_DRIVER` 守卫与句柄 `Instance` 赋值 | §4.5 | 显式要求 `#ifdef USE_HAL_DRIVER` 守卫并要求在 `probe()` 中初始化 `st->hiwdg.Instance = cfg->instance` / `st->hwwdg.Instance = cfg->instance`。 |
| **C-11** | **P2** | `start()` / `stop()` 对遥测计数器的保留语义未明文锁定 | §2.4 | 明确 `start()` 仅更新 `last_feed_us = now_us`（不清零累计 `feed_count`/`pretimeout_count`）；`stop()` 清零 `running`/当前定时同时保留累计计数与 `last_feed_us`。 |
| **C-12** | **P3** | 杂项清理（`apps/testing/CSConfig.cs`、`hal_periph_clk = 0UL`、`HAL_IWDG_DEFAULT_TIMEOUT` 说明） | §4.4, §5.2, §6.2 | 删除不存在的 `apps/testing/CSConfig.cs`；注明 `Wwdg.Resources` `hal_periph_clk = 0UL`；注明 `HAL_IWDG_DEFAULT_TIMEOUT`（因 `LSI_STARTUP_TIME=130U` 宏算约 6145 ms，实测寄存器同步约 40 ms）与 `__HAL_IWDG_START` 立即开启 LSI 行为。 |

---

## 1. 产品定位、正交边界与跨 SoC 映射

### 1.1 职责边界

`OS_FAMILY_WDT` 严格收敛为**硬件看门狗定时器控制（启动、窗口约束、O(1) 喂狗、可选停止、预超时紧急预警中断）与单实例复位归因自省**，严禁混入软件多任务心跳聚合、电源模式管理或全芯片复位控制器：

| 关注点 | 归属决策 | 架构理由 |
| --- | --- | --- |
| 硬件看门狗启动/喂狗/可选停止、时间窗约束、预警中断、本实例复位归因（`caused_last_reset`） | **属于 `OS_FAMILY_WDT = 22u`** | 硬件看门狗最小安全原语核；允许同板并存长周期独立看门狗（IWDG）与严格短窗看门狗（WWDG）。 |
| 多任务软件健康监控聚合器（Task Watchdog Supervisor） | **不属于**（应用 / 服务层） | 应由上层唯一监督服务汇总各业务线程心跳后统一喂 `os_wdt`，内核不建后台框架线程（DEC-2）。 |
| 全芯片复位源总览（BOR / POR / NRST / SW / LPWR）与主动软复位 | **不属于**（平台/电源服务） | `OS_FAMILY_WDT` 仅报告“是否由**本看门狗实例**触发上次复位”；SoC 底层通过芯片级 `stm32h7_boot_reset_flags()` 共享复位锁存，避免多看门狗互相冲刷 `RCC->RSR`。 |
| 启动期自动武装看门狗（`probe()` 即开始倒计时） | **显式禁止（安全默认）** | `probe()` 绝不自动启动硬件倒计时，确保交互式 NSH、烧录、板测与单元测试永不被意外复位；武装权严格归属运行期 `os_wdt_start()`。 |

### 1.2 总体分层架构

```mermaid
flowchart TB
  subgraph App["应用与监督服务（100% 跨 ISA，零 void*）"]
    SUP["系统监督服务 / apps/testing/typed_wdt_test\nos_wdt_open(OS_ALIAS_WDT) -> start / feed / get_state / pretimeout"]
  end

  subgraph Core["内核外设族层 OS_FAMILY_WDT = 22u (drivers/typed/wdt/wdt.c)"]
    FAM["单叶自旋锁 session.lock · 生命周期锁 lifecycle_lock (os_typed_pi_lock)\nISR 安全 O(1) feed() · 双计数 UAF-proof 预警槽 (session + listener_slot)\n非可停看门狗安全 detach/re-open 交接 · 严格能力与边界校验"]
  end

  subgraph Backends["异构看门狗后端 (os_wdt_backend_ops，零 void*)"]
    IWDG["STM32H7 IWDG (stm32h7_iwdg.c)\nLSI 32 kHz · 125 us..32.768 s · WINR 窗口\n100% HAL_IWDG_* + __HAL_DBGMCU_*"]
    WWDG["STM32H7 WWDG (stm32h7_wwdg.c)\nAPB3 PCLK3 (HAL_RCC_GetHCLKFreq + LL_RCC_GetAPB3Prescaler)\n59/68 us..244/280 ms · 严格窗口 + EWI IRQ · 100% HAL_WWDG_*"]
    OTHER["未来后端: NXP WDOG32 / ESP32 TWDT\nRISC-V WDT / Host Mock (可停 & 可重配)"]
  end

  subgraph Soc["STM32H7 芯片共享基础设施"]
    RST["Stage 0 复位原因一次性锁存\nstm32h7_boot_reset_flags() (HAL_RCC_GET_FLAG + CLEAR)"]
    PROV["stm32h7_rcc (APB3 WWDG1EN) · stm32h7_irq (WWDG_IRQn = 0)"]
  end

  SUP --> FAM
  FAM --> IWDG
  FAM --> WWDG
  FAM -.-> OTHER
  IWDG --> RST
  WWDG --> RST
  WWDG --> PROV
```

### 1.3 跨 SoC 可移植性证明矩阵

| 能力 / 语义 | STM32H7 `IWDG1` | STM32H7 `WWDG1` | NXP i.MX RT `WDOG32` | ESP32-P4 `TWDT` | Host Mock |
| --- | --- | --- | --- | --- | --- |
| `OS_WDT_CAP_WINDOW` | 支持（`IWDG_WINR`） | 支持（`WWDG_CFR.W`） | 支持（`WIN`） | 不支持 | 可配置 |
| `OS_WDT_CAP_PRETIMEOUT_IRQ` | 不支持 | 支持（`EWI` @ `T=0x40`） | 支持（`INT`） | 支持（Stage 0 IRQ） | 可配置 |
| `OS_WDT_CAP_STOPPABLE` | **否**（启动即锁定） | **否**（启动即锁定） | 支持（unlock 可停） | 支持 | 可配置 |
| `OS_WDT_CAP_RECONFIGURE_RUNNING` | **否**（防运行期窗险） | **否**（`CR` 先于 `CFR` 窗险） | 支持 | 支持 | 可配置 |
| `OS_WDT_CAP_DEBUG_FREEZE` | 支持（`DBGMCU->APB4FZ1`） | 支持（`DBGMCU->APB3FZ1`） | 支持（`CS.DBG`） | 支持 | 可配置 |
| `OS_WDT_CAP_RESET_CAUSE` | 支持（`RCC_FLAG_IWDG1RST`） | 支持（`RCC_FLAG_WWDG1RST`） | 支持（`SRC_SRSR`） | 支持 | 可配置 |

---

## 2. 公开 C API 与安全状态机（`<nuttx/typed/wdt.h>`）

### 2.1 类型、能力位与诊断码

公开头仅依赖 `<nuttx/typed/types.h>`、`<stdbool.h>`、`<stdint.h>`，**零 `void *`、零 ISA/SoC 宏、零厂商/芯片术语注释、零 `#include "../..."`**：

```c
typedef struct os_wdt
{
  uint32_t v; /* (generation << 16) | slot_index */
} os_wdt;

_Static_assert(sizeof(os_wdt) == 4u, "os_wdt handle must be 4 bytes");
#define OS_WDT_INVALID ((os_wdt){ 0u })

typedef struct os_wdt_alias
{
  const char *name;
  bool        optional;
} os_wdt_alias;

typedef enum os_wdt_caps
{
  OS_WDT_CAP_NONE                = 0u,
  OS_WDT_CAP_WINDOW              = 1u << 0, /* Supports lower feed window (window_min_us > 0) */
  OS_WDT_CAP_PRETIMEOUT_IRQ      = 1u << 1, /* Supports pre-timeout warning interrupt */
  OS_WDT_CAP_STOPPABLE           = 1u << 2, /* Hardware can be disarmed after start */
  OS_WDT_CAP_RECONFIGURE_RUNNING = 1u << 3, /* Safe live reconfiguration while armed */
  OS_WDT_CAP_DEBUG_FREEZE        = 1u << 4, /* Debugger halt freeze supported */
  OS_WDT_CAP_RESET_CAUSE         = 1u << 5  /* Last-reset cause attribution supported */
} os_wdt_caps;

#define OS_WDT_CAP_ALL_MASK \
  (OS_WDT_CAP_WINDOW | OS_WDT_CAP_PRETIMEOUT_IRQ | OS_WDT_CAP_STOPPABLE | \
   OS_WDT_CAP_RECONFIGURE_RUNNING | OS_WDT_CAP_DEBUG_FREEZE | \
   OS_WDT_CAP_RESET_CAUSE)

typedef enum os_wdt_error_detail
{
  OS_WDT_ERR_NONE              = 0u,
  OS_WDT_ERR_TIMEOUT_RANGE     = 1u, /* timeout_us == 0 or outside [min_timeout_us..max_timeout_us] */
  OS_WDT_ERR_WINDOW_INVALID    = 2u, /* window unsupported, >= timeout_us, or below 1 hardware tick */
  OS_WDT_ERR_PRETIMEOUT_UNSUP  = 3u, /* pre-timeout unsupported, >= timeout_us, or exceeds HW margin */
  OS_WDT_ERR_ALREADY_RUNNING   = 4u, /* start() while running without reconfigure, or close() on armed stoppable WDT */
  OS_WDT_ERR_NOT_RUNNING       = 5u, /* feed() or stop() when watchdog is disarmed */
  OS_WDT_ERR_NON_STOPPABLE     = 6u, /* stop() on hardware without OS_WDT_CAP_STOPPABLE */
  OS_WDT_ERR_HW_SYNC_TIMEOUT   = 7u  /* Hardware clock-domain register synchronization timed out */
} os_wdt_error_detail;

static inline os_wdt_error_detail os_wdt_result_detail(os_result res)
{
  return res.domain == OS_DOMAIN_WDT
           ? (os_wdt_error_detail)res.detail
           : OS_WDT_ERR_NONE;
}
```

### 2.2 跨 ISA 稳定值结构体（配置、不可变能力快照、运行态快照与预警监听器）

所有含 `uint64_t` 的公开值结构体统一标注 `_Alignas(8)` 并以显式 `reserved[]` 填充尾字节，确保在 ARMv7-M、LP64 与 i686 SysV ABI 下尺寸与对齐 100% 恒等：

```c
typedef struct os_wdt_config
{
  uint32_t timeout_us;    /* Required: [min_timeout_us..max_timeout_us] */
  uint32_t window_min_us; /* Optional: 0 = window off; else 0 < window_min_us < timeout_us */
  uint32_t pretimeout_us; /* Optional: 0 = off; else 0 < pretimeout_us < timeout_us (1 = HW min) */
} os_wdt_config;

_Static_assert(sizeof(os_wdt_config) == 12u, "os_wdt_config must be 12 bytes");

/* Pure immutable hardware capability & boot-time attribution snapshot */
typedef struct os_wdt_info
{
  uint32_t min_timeout_us;       /* Shortest programmable timeout in microseconds */
  uint32_t max_timeout_us;       /* Longest programmable timeout in microseconds */
  uint32_t clock_hz;             /* Nominal watchdog input clock frequency in Hz */
  uint32_t caps;                 /* Bitmask of os_wdt_caps */
  uint32_t clock_tolerance_ppm;  /* Worst-case input clock drift in ppm (0 for crystal/PLL) */
  bool     caused_last_reset;    /* True if this watchdog triggered the most recent system reset */
  bool     debug_freeze_enabled; /* True if debug-halt freeze was enabled by hardware config */
  uint8_t  reserved[2];          /* Explicit zero-initialized ABI padding */
} os_wdt_info;

_Static_assert(sizeof(os_wdt_info) == 24u, "os_wdt_info must be 24 bytes");

/* Live runtime status & cumulative telemetry snapshot */
typedef struct os_wdt_state
{
  _Alignas(8) uint64_t last_feed_us; /* Monotonic timestamp of last start/feed in us (0 if never started) */
  uint64_t             feed_count;       /* Cumulative successful os_wdt_feed() calls since boot */
  uint32_t             timeout_us;       /* Achieved hardware timeout in us (0 while disarmed) */
  uint32_t             window_min_us;    /* Achieved lower feed window in us (0 if disabled/disarmed) */
  uint32_t             pretimeout_us;    /* Achieved pre-timeout warning margin in us (0 if off/disarmed) */
  uint32_t             pretimeout_count; /* Cumulative pre-timeout warning interrupts since boot */
  bool                 running;          /* True while hardware downcounter is armed */
  uint8_t              reserved[7];      /* Explicit zero-initialized ABI padding */
} os_wdt_state;

_Static_assert(sizeof(os_wdt_state) == 40u, "os_wdt_state must be 40 bytes");
_Static_assert(_Alignof(os_wdt_state) == 8u, "os_wdt_state must be 8-byte aligned");

typedef struct os_wdt_pretimeout_event
{
  _Alignas(8) uint64_t timestamp_ns; /* Monotonic timestamp when pre-timeout interrupt fired */
  uint32_t             remaining_us; /* Estimated time left before hardware reset (= achieved pretimeout_us) */
  uint32_t             seq;          /* Monotonic pre-timeout sequence number (1, 2, ...) */
} os_wdt_pretimeout_event;

_Static_assert(sizeof(os_wdt_pretimeout_event) == 16u,
               "os_wdt_pretimeout_event must be 16 bytes");
_Static_assert(_Alignof(os_wdt_pretimeout_event) == 8u,
               "os_wdt_pretimeout_event must be 8-byte aligned");

typedef struct os_wdt_pretimeout_listener
{
  void (*on_pretimeout)(struct os_wdt_pretimeout_listener *self,
                        const os_wdt_pretimeout_event *event);
} os_wdt_pretimeout_listener;
```

### 2.3 函数契约（共 10 个接口，精简正交）

```c
/* Exclusive single-supervisor session lifecycle (thread context only) */
os_result os_wdt_open(const os_wdt_alias *alias, os_wdt *out);
os_result os_wdt_open_path(const char *path, os_wdt *out);
os_result os_wdt_open_device(const struct os_device_desc *dev, os_wdt *out);
os_result os_wdt_close(os_wdt wdt, os_deadline deadline);

/* Immutable capability & live telemetry snapshots (O(1), ISR-safe) */
os_result os_wdt_get_info(os_wdt wdt, os_wdt_info *out);
os_result os_wdt_get_state(os_wdt wdt, os_wdt_state *out);

/* Watchdog control */
os_result os_wdt_start(os_wdt wdt, const os_wdt_config *cfg); /* Thread-only */
os_result os_wdt_feed(os_wdt wdt);                            /* O(1), ISR-safe, non-blocking */
os_result os_wdt_stop(os_wdt wdt);                            /* Thread-only; OS_UNSUPPORTED if non-stoppable */

/* Intrusive pre-timeout emergency hook (thread-only Detach->Drain->Install; invoked in ISR) */
os_result os_wdt_set_pretimeout_listener(os_wdt wdt,
                                         os_wdt_pretimeout_listener *listener);
```

### 2.4 核心安全语义与工业裁决

1. **独占会话与上下文守卫**：
   - 每个物理实例同一时刻仅允许**一个监督者**打开（重复 `open*` 返 `OS_BUSY`），不引入只读/读写双模式句柄。
   - 全部线程态 API（`open*`、`close`、`start`、`stop`、`set_pretimeout_listener`）入口强制检查 **`if (up_interrupt_context() || os_typed_irqs_disabled()) return wdt_res(OS_INVALID_CONTEXT);`**，保证 NuttX 真机与 Host 单测（其 `os_typed_irqs_disabled()` 恒为 `false`）均可靠拦截 ISR 误用。
2. **`os_wdt_close()` 安全分流（永不静默关狗）**：
   - **可停看门狗（`CAP_STOPPABLE == 1`）且 `running == true`**：Fail-Closed 立即返回 `OS_BUSY`（`OS_WDT_ERR_ALREADY_RUNNING`），**绝不置位 `session.closing`**（不干扰并发 `os_wdt_feed()`）；调用者必须显式 `os_wdt_stop()` 后再关闭。
   - **非可停看门狗（`CAP_STOPPABLE == 0`）且 `running == true`**：执行**安全剥离（Safe Detach）**——① 硬件保持武装，绝不调用 `session_close()` 断电/屏蔽中断；② 待进行中操作与预警回调排空后卸载 `listener`（零 UAF）；③ 递增代际号失效旧句柄并释放槽位，完整保留 `running = true` 与全部遥测供后续监督进程 `os_wdt_open()` 接管喂狗；若无人接管，到期硬复位（完整实现 `nowayout` 故障安全）。
   - **未武装状态（`running == false`）**：排空后卸载 `listener`、若 `hw_powered` 则调 `session_close()` 停泊时钟与中断、回收句柄。
3. **能力缺失 vs 参数非法错误码契约**：
   - **能力位缺失**一律返 **`OS_UNSUPPORTED`**（如无 `CAP_STOPPABLE` 调 `stop()` → `OS_UNSUPPORTED / OS_WDT_ERR_NON_STOPPABLE`；无 `CAP_WINDOW` 传 `window_min_us > 0` → `OS_UNSUPPORTED / OS_WDT_ERR_WINDOW_INVALID`；无 `CAP_PRETIMEOUT_IRQ` 传 `pretimeout_us > 0` 或安装非空监听器 → `OS_UNSUPPORTED / OS_WDT_ERR_PRETIMEOUT_UNSUP`）。
   - **能力位存在但参数越界/非法**一律返 **`OS_INVALID_ARGUMENT`** 搭配精确 `os_wdt_error_detail`（`TIMEOUT_RANGE`、`WINDOW_INVALID`、`PRETIMEOUT_UNSUP`、`NOT_RUNNING`）。
   - **`os_wdt_stop()` 判序**：先验 `CAP_STOPPABLE`（返 `OS_UNSUPPORTED / OS_WDT_ERR_NON_STOPPABLE`），再验 `running`（返 `OS_INVALID_ARGUMENT / OS_WDT_ERR_NOT_RUNNING`）。
4. **安全取整、重配失败回滚与遥测保留**：
   - `timeout_us` 向上取整（`actual >= requested`）；`window_min_us` 向下取整且须满足 `1 <= prohibit_ticks < reload_ticks`（`actual <= requested` 且开窗 `>= 1` 拍）；`pretimeout_us` 向上满足 `requested <= actual < actual_timeout_us`（传 `1u` 选硬件最小预警拍）。
   - **`CAP_RECONFIGURE_RUNNING` 实时重配**：未具该能力且 `running == true` 时二次 `start()` 返 `OS_BUSY / OS_WDT_ERR_ALREADY_RUNNING`；具该能力时在 `lifecycle_lock` 下置 `reconfiguring = true` 后调 `ops->start()`（期间并发 `feed()` 返 `OS_BUSY`），若 `ops->start()` 失败则清除 `reconfiguring = false` 并**完整保留先前的 `running = true` 与旧定时快照**。
   - **遥测保留**：`os_wdt_start()` 仅将 `last_feed_us` 置为 `now_us`，**不清零累计 `feed_count` 与 `pretimeout_count`**；`os_wdt_stop()` 清零 `running`/`timeout_us`/`window_min_us`/`pretimeout_us`，同时**保留累计 `feed_count`、`pretimeout_count` 与 `last_feed_us`**。
   - **监听器预装**：`os_wdt_set_pretimeout_listener()` 允许在 `os_wdt_start()` 之前安装（且跨 `start()` 持续保留）；若 `listener != NULL && listener->on_pretimeout == NULL` 立即返 `OS_INVALID_ARGUMENT`；传 `NULL` 永远合法卸载（即使硬件无 `CAP_PRETIMEOUT_IRQ`）。

```mermaid
stateDiagram-v2
  [*] --> ClosedIdle : probe() (NEVER auto-armed)
  ClosedIdle --> OpenIdle : os_wdt_open*()
  OpenIdle --> ClosedIdle : os_wdt_close() [park clock/IRQ]
  OpenIdle --> OpenArmed : os_wdt_start() [running=true]
  OpenArmed --> OpenArmed : os_wdt_feed() [O(1), ISR-safe]
  OpenArmed --> OpenIdle : os_wdt_stop() [CAP_STOPPABLE==1]
  OpenArmed --> OpenArmed : os_wdt_close() [CAP_STOPPABLE==1 -> OS_BUSY, closing untouched]
  OpenArmed --> ClosedArmed : os_wdt_close() [CAP_STOPPABLE==0 -> Safe Detach, HW live]
  ClosedArmed --> OpenArmed : os_wdt_open*() [supervisor handoff, state preserved]
  ClosedArmed --> [*] : Hardware Reset (if not re-opened & fed)
  OpenArmed --> [*] : Hardware Reset (timeout or window violation)
```

---

## 3. 后端契约、单叶锁全序与内存/栈预算

### 3.1 后端接口（`<nuttx/typed/backend/wdt.h>`）

后端头完全芯片无关、零 `void *`、零厂商术语注释，严格正交拆分线程态控制面与 ISR 安全 O(1) 喂狗：

```c
typedef struct os_wdt_family_config_t
{
  uint32_t flags; /* Reserved (0); satisfies ISO C11 non-empty struct */
} os_wdt_family_config_t;

typedef struct os_wdt_hw_timing
{
  uint32_t actual_timeout_us;
  uint32_t actual_window_min_us;
  uint32_t actual_pretimeout_us;
} os_wdt_hw_timing;

typedef struct os_wdt_backend_ops
{
  /* Optional (NULL allowed). Thread context under lifecycle_lock.
   * Core invokes session_open() ONLY when !hw_powered (idempotent across
   * non-stoppable detach/re-open), and session_close() ONLY when
   * hw_powered && !running (never gates clock/IRQ of an armed watchdog).
   */
  os_result (*session_open)(os_wdt_backend *backend);
  void      (*session_close)(os_wdt_backend *backend);

  /* Required. Thread context ONLY, NO spinlock held (may poll HW sync flags).
   * Validates HW bounds, programs registers, arms HW, fills *out_timing.
   */
  os_result (*start)(os_wdt_backend *backend,
                     const os_wdt_config *cfg,
                     os_wdt_hw_timing *out_timing);

  /* Required. O(1), non-blocking, ISR-safe (invoked under session.lock). */
  os_result (*feed)(os_wdt_backend *backend);

  /* Required iff OS_WDT_CAP_STOPPABLE is set; MUST be NULL otherwise. Thread-only. */
  os_result (*stop)(os_wdt_backend *backend);
} os_wdt_backend_ops;

struct os_wdt_backend
{
  const os_wdt_backend_ops *ops;
  os_wdt_info               info;  /* Immutable hardware capability & reset-cause snapshot */
  struct os_wdt_dev        *owner; /* Bound by os_wdt_register_device() */
};

os_result os_wdt_register_device(const os_device_desc *dev,
                                 os_wdt_backend *backend);
void      os_wdt_family_reset(void);
void      os_wdt_backend_on_pretimeout(os_wdt_backend *backend); /* ISR-safe */
```

**注册期 Fail-Closed 校验**（`os_wdt_register_device()`）：校验 `dev->family == OS_FAMILY_WDT`、`ops->start != NULL`、`ops->feed != NULL`、`((caps & OS_WDT_CAP_STOPPABLE) != 0) == (ops->stop != NULL)`、`info.min_timeout_us > 0u && info.min_timeout_us <= info.max_timeout_us`、`info.clock_hz > 0u`、`info.reserved[0..1] == 0` 及 `(info.caps & ~OS_WDT_CAP_ALL_MASK) == 0u`。

### 3.2 单叶自旋锁与零死锁 / 零 UAF 并发证明

全族**不设第二个族级自旋锁**，复用 **`priv->session.lock`** 作为唯一叶自旋锁（与 `gpio.c`/`uart.c`/`can.c` 完全对齐）。全局锁序严格全序：**`priv->lifecycle_lock` (`os_typed_pi_lock`) `<` `priv->session.lock` `<` 后端可选 `st->lock`**（后端调 `os_wdt_backend_on_pretimeout()` 前须先释放 `st->lock`）。

**核心不变量**：**任何路径持 `active_ops > 0` 时绝不申请 `lifecycle_lock`**，彻底根除 `lifecycle_lock` ↔ `wait_quiesce` 死锁环：

1. **`open*` / `start` / `stop`（全走 `lifecycle_lock`）**：
   - 先验 `up_interrupt_context() || os_typed_irqs_disabled()`；
   - 申请 `lifecycle_lock` → 在 `session.lock` 下校验句柄/`!closing`/`!resetting` 与前置状态（不增 `active_ops`）→ 解锁 `session.lock` 执行 `ops->session_open` / `ops->start` / `ops->stop` → 在 `session.lock` 下原子提交状态（`start` 失败时清 `reconfiguring` 保留旧态）→ 释放 `lifecycle_lock`。
2. **`os_wdt_set_pretimeout_listener(wdt, listener)`**：
   - 先验上下文、非空监听器 `on_pretimeout != NULL` 与能力位；
   - 申请 `lifecycle_lock` → `os_typed_listener_slot_begin_update(&priv->listener_slot, &priv->session.lock, &priv->session.closing, &dev->resetting, &flags)` → 校验句柄有效 → 先摘除 `dev->listener = NULL` → `os_typed_listener_slot_drain_locked(&priv->listener_slot, &priv->session.lock, &flags)` 等待所有进行中 ISR 回调退出 → 安装 `dev->listener = listener` → `os_typed_listener_slot_end_update` → 释放 `lifecycle_lock`。
3. **`os_wdt_close(wdt, deadline)` 四步精确协议**：
   1. 校验上下文，执行 `os_typed_pi_lock_acquire(&priv->lifecycle_lock, deadline, OS_DOMAIN_WDT)`；
   2. 持 `session.lock` 校验句柄有效性：**若 `(dev->info.caps & OS_WDT_CAP_STOPPABLE) != 0u && dev->running`** → 解锁 `session.lock`，释放 `lifecycle_lock`，直接返 `OS_BUSY`（`OS_WDT_ERR_ALREADY_RUNNING`），**全程不触碰 `session.closing`**；
   3. 否则在 `session.lock` 下置 `priv->session.closing = true`（**等待期间保持 `dev->listener` 原样**），解锁后调 `os_typed_session_wait_quiesce(&priv->session, deadline, OS_DOMAIN_WDT)`；若超时，`wait_quiesce` 原子恢复 `closing = false`（完整保留 `dev->listener`），释放 `lifecycle_lock` 返 `OS_TIMEOUT`；
   4. `active_ops == 0` 达成后（因双计数，`listener_slot.active_callbacks` 必然已为 `0`）：清 `dev->listener = NULL`；仅当 `!dev->running && dev->hw_powered` 时调 `ops->session_close(dev->hw)` 并置 `dev->hw_powered = false`；调 `os_typed_session_finish_close(&priv->session)`（递增代际号、置 `open = false`，非可停武装态下保留 `running` 与遥测）；释放 `lifecycle_lock` 返 `OS_OK`。
4. **`os_wdt_feed()` / `get_info()` / `get_state()`（O(1) ISR 安全，不碰 `lifecycle_lock`）**：
   - 经 `os_typed_session_acquire_op(&priv->session, wdt.v, OS_DOMAIN_WDT, true, NULL)` 增 `active_ops`；
   - `feed()` 在 `session.lock` 下校验 `dev->running && !dev->reconfiguring` 后调 `ops->feed()`，成功则 `feed_count++` 并更新 `last_feed_us`；最后 `os_typed_session_release_op`。
5. **`os_wdt_backend_on_pretimeout(backend)`（双计数零 UAF + 回调内重入 `feed()` 零死锁）**：
   - 持 `session.lock`：`dev->pretimeout_count++`；若 `dev->listener == NULL || !priv->session.open || priv->session.closing || dev->resetting`（含 `ClosedArmed` 态），立即解锁返回；
   - 否则依次申请 `os_typed_session_try_enter_op_locked(&priv->session)` 与 `os_typed_listener_slot_enter_locked(&priv->listener_slot)`（若后者失败则立刻回滚 `session_leave_op_locked` 并在解锁后 `session_notify_quiesce` 后返回）；抓取 `cb = dev->listener` 与 `ev = { os_typed_now_ns(), dev->actual_pretimeout_us, dev->pretimeout_count }`，**完全释放 `session.lock`**；
   - 无锁调用 `cb->on_pretimeout(cb, &ev)`（回调内调用 `os_wdt_feed()` 将 `active_ops` 安全递增 `1 -> 2 -> 1`，绝不死锁）；
   - 返回后重持 `session.lock` 同时执行 `os_typed_listener_slot_leave_locked` 与 `os_typed_session_leave_op_locked`，解锁后唤醒所有 `listener_slot` 与 `session` 的 quiesce 等待者。
6. **`os_wdt_family_reset()`**：
   - 在 `session.lock` 下置 `dev->resetting = true`、摘除 `dev->listener = NULL` 并排空 `listener_slot`；若 `dev->running && (dev->info.caps & OS_WDT_CAP_STOPPABLE) != 0u`，调 `ops->stop()` 并置 `dev->running = false`；仅当 `!dev->running && dev->hw_powered` 时调 `ops->session_close()`；销毁 `listener_slot`、`lifecycle_lock`、`session` 并清零运行态标志。

### 3.3 内部存储定义（`<nuttx/typed/backend/wdt_storage.h>`）与栈预算

`wdt_storage.h` 仅允许生成物与 `wdt.c` 包含（`OS_TYPED_ALLOW_STORAGE_HEADERS` 守卫），按指针宽度自适应 `sync_storage` 尺寸（LP64 NuttX 下启用优先级继承时 `sem_t == 56 B`，`wdt_sync_state` 包含 `reg_node` + `session` + `lifecycle_lock` + `listener_slot` 共 `~224 B`，320 B 留足余量）：

```c
#define OS_WDT_SYNC_STORAGE_WORDS (sizeof(uintptr_t) == 4u ? 32u : 40u)

struct os_wdt_dev
{
  const os_device_desc       *dev;
  os_wdt_backend             *hw;
  os_wdt_pretimeout_listener *listener;
  uint64_t                    last_feed_us;
  uint64_t                    feed_count;
  os_wdt_info                 info;
  os_wdt_family_config_t      config;
  uint32_t                    actual_timeout_us;
  uint32_t                    actual_window_min_us;
  uint32_t                    actual_pretimeout_us;
  uint32_t                    pretimeout_count;
  bool                        initialized;
  bool                        registered;
  bool                        running;
  bool                        hw_powered;
  bool                        reconfiguring;
  bool                        resetting;
  _Alignas(uint64_t) uint64_t sync_storage[OS_WDT_SYNC_STORAGE_WORDS];
};
```

| 对象 / 函数 | 32-bit 尺寸 | 64-bit 尺寸 | 存放位置 / 约束 |
| --- | --- | --- | --- |
| `os_wdt` / `os_wdt_config` | `4 B` / `12 B` | `4 B` / `12 B` | 值句柄 / 只读配置（`_Static_assert`） |
| `os_wdt_info` / `os_wdt_state` / `os_wdt_pretimeout_event` | `24 B` / `40 B` / `16 B` | `24 B` / `40 B` / `16 B` | 跨 ISA 全等 ABI（`_Static_assert` + `_Alignas(8)`） |
| `struct os_wdt_dev` (`wdt_storage.h`) | `~336 B`（`sync_storage` `256 B`） | `~416 B`（`sync_storage` `320 B`） | CSConfig `g_os_wdt_devs[EXACT_N]`（零 `MAX_N`） |
| `stm32h7_iwdg_priv_storage` / `stm32h7_wwdg_priv_storage` | `96 B`（实态 `~64 B`）/ `112 B`（实态 `~80 B`） | — | `OS_DRIVER_WITH_PRIV`（`_Static_assert` 守卫） |
| 任一核内/后端函数栈帧（含 ISR） | **`<= 96 B`** | — | 远低于 1024 B `.su` 红线，热路径零堆分配 |

---

## 4. STM32H7 双后端设计（`IWDG1` & `WWDG1`，H743/H723 零分支共用）

### 4.1 硅片实证表（已核对 `stm32h743xx.h`、`stm32h723xx.h` 与 HAL/LL 源码）

| 属性 | `IWDG1` (`stm32h7_iwdg.c`) | `WWDG1` (`stm32h7_wwdg.c`) |
| --- | --- | --- |
| 基址（H743 & H723 相同） | `IWDG1_BASE = 0x58004800`（D3 APB4） | `WWDG1_BASE = 0x50003000`（D1 APB3） |
| 输入时钟 | **LSI**（`LSI_VALUE = 32000 Hz`，硬件启动时强制开启；`clock_tolerance_ppm = 70000` 覆全温 ±7%） | **PCLK3**（`HAL_RCC_GetHCLKFreq() >> shift` 经 `switch (LL_RCC_GetAPB3Prescaler())` 推导；H743 120 MHz / H723 137.5 MHz；不调 `LL_RCC_CALC_PCLK3_FREQ` 防 `LL_RCC_PrescTable` 链接缺符号） |
| RCC 门控 | **无**（D3 APB4 常通，零 RCC 资源） | `STM32H7_LL_BUS_APB3_GRP1` (`8`) + `LL_APB3_GRP1_PERIPH_WWDG1` (`0x40`) |
| 中断 | 无 | **`WWDG_IRQn = 0`**（`stm32h7_irq_provider.c:19` 已支持 `>= 0`；Host 校验须判 `>= 0`） |
| 超时范围 | `125 us .. 32,768,000 us`（`32.768 s`） | `68 us .. 279,620 us` @ 120 MHz；`59 us .. 244,032 us` @ 137.5 MHz |
| 能力位 | `WINDOW \| DEBUG_FREEZE \| RESET_CAUSE` | `WINDOW \| PRETIMEOUT_IRQ \| DEBUG_FREEZE \| RESET_CAUSE` |
| 官方 HAL/LL API | `HAL_IWDG_Init`、`HAL_IWDG_Refresh`、`__HAL_DBGMCU_FREEZE_IWDG1` / `__HAL_DBGMCU_UnFreeze_IWDG1` | `HAL_WWDG_Init`、`HAL_WWDG_Refresh`、`HAL_WWDG_IRQHandler`、`__HAL_WWDG_CLEAR_FLAG`、`__HAL_DBGMCU_FREEZE_WWDG1` / `UnFreeze_WWDG1`、`LL_RCC_GetAPB3Prescaler`、`LL_WWDG_IsActiveFlag_EWKUP` |
| 裸寄存器写入 | **0 处** | **0 处** |

### 4.2 `RCC->RSR` 复位原因一次性锁存（多看门狗零互冲）

STM32H7 的 `RCC->RSR` 复位标志跨软复位粘滞且仅有全局 `RMVF` 清除位（`__HAL_RCC_CLEAR_RESET_FLAGS()`）。在 `stm32h7_start.c` / `<arch/chip/stm32h7_variant.h>` 中新增芯片级锁存：
- 定义位掩码 `STM32H7_RESET_FLAG_{IWDG1, WWDG1, SFT, PIN, POR, BOR, LPWR1}` 与只读查询 `uint32_t stm32h7_boot_reset_flags(void)`。
- Stage 0 完成 `.bss`/`.data` 初始化后调用一次 `stm32h7_latch_boot_reset_flags()`：通过官方 `__HAL_RCC_GET_FLAG(RCC_FLAG_*)` 锁存全部标志至 `g_stm32h7_boot_reset_flags`，随即调 `__HAL_RCC_CLEAR_RESET_FLAGS()` 清除硬件粘滞位。
- `stm32h7_iwdg_probe()` 与 `stm32h7_wwdg_probe()` 仅只读查询 `stm32h7_boot_reset_flags()`，完全解耦 probe 顺序且零软复位假阳性。

### 4.3 `DBGMCU` 调试冻结对称策略

`probe()` 在短关中断临界区内显式同步 `DBGMCU`：
- `cfg->freeze_on_debug == true` → `__HAL_DBGMCU_FREEZE_IWDG1()` / `__HAL_DBGMCU_FREEZE_WWDG1()`，`info.debug_freeze_enabled = true`；
- `cfg->freeze_on_debug == false` → `__HAL_DBGMCU_UnFreeze_IWDG1()` / `__HAL_DBGMCU_UnFreeze_WWDG1()`，`info.debug_freeze_enabled = false`（防止跨暖复位残留旧冻结位）。
- DSL v3 中 `FreezeOnDebug` 默认 **`false`**（量产安全默认；开发板显式设置 `{ FreezeOnDebug = true }`）。

### 4.4 纯整数分频与窗口求解器（零浮点、零 `uint64_t` 溢出）

#### A. IWDG 求解器（`stm32h7_iwdg_solve`）
- 预分频 `P[7] = { 4, 8, 16, 32, 64, 128, 256 }` 对应 `IWDG_PRESCALER_4..256`，有效拍数 `N = RLR + 1 ∈ [1..4096]`。
- 边界：`min_us = max(1, floor(4 * 10^6 / f_lsi))`（`125 us`），`max_us = floor(4096 * 256 * 10^6 / f_lsi)`（`32,768,000 us`）。
- 升序遍历 `P`：
  - `denom = (uint64_t)P * 1000000ULL`；`ticks = ((uint64_t)timeout_us * f_lsi + denom - 1ULL) / denom`（分子 `<= 1.05e12 << UINT64_MAX`）；若 `ticks > 4096` 则升档 `P`；
  - `rlr = (uint32_t)(ticks - 1ULL)`，`actual_timeout_us = (uint32_t)((ticks * denom) / f_lsi)`（恒等定理：`floor(ticks * denom / f_lsi) >= timeout_us` 恒成立，且 `max_us` 必满足 `ticks <= 4096`）；
  - `window_min_us == 0` → `winr = IWDG_WINDOW_DISABLE (0x0FFF)`，`actual_window_min_us = 0`；
  - `window_min_us > 0` → `prohibit_ticks = ((uint64_t)window_min_us * f_lsi) / denom`（Floor），须满足 `1 <= prohibit_ticks < ticks`（否则返 `OS_INVALID_ARGUMENT / OS_WDT_ERR_WINDOW_INVALID`），`winr = rlr - (uint32_t)prohibit_ticks`，`actual_window_min_us = (uint32_t)((prohibit_ticks * denom) / f_lsi)`。
- **HAL 同步说明**：`HAL_IWDG_Init()` 首步通过 `__HAL_IWDG_START` 立即强制开启 LSI，并用 `HAL_GetTick()`（由 `stm32h7_start.c:1394` DWT `CYCCNT` 驱动）轮询 `IWDG_SR`；真实硬件同步最长约 40 ms（`6 * 256 / 32000 s`），HAL 上限宏 `HAL_IWDG_DEFAULT_TIMEOUT`（受 `LSI_STARTUP_TIME = 130U` 影响约 `6145 ms`）仅作异常兜底，返回 `HAL_TIMEOUT` 时映射为 `OS_TIMEOUT / OS_WDT_ERR_HW_SYNC_TIMEOUT`。

#### B. WWDG 求解器（`stm32h7_wwdg_solve`）与 `PCLK3` 安全查询
- **`PCLK3` 零链接依赖查询**（禁止调用依赖未编译 `LL_RCC_PrescTable` 的 `LL_RCC_CALC_PCLK3_FREQ`）：
  ```c
  static uint32_t stm32h7_wwdg_pclk3_hz(void)
  {
    uint32_t hclk = HAL_RCC_GetHCLKFreq();
    switch (LL_RCC_GetAPB3Prescaler())
      {
        case LL_RCC_APB3_DIV_1:  return hclk;
        case LL_RCC_APB3_DIV_2:  return hclk >> 1u;
        case LL_RCC_APB3_DIV_4:  return hclk >> 2u;
        case LL_RCC_APB3_DIV_8:  return hclk >> 3u;
        case LL_RCC_APB3_DIV_16: return hclk >> 4u;
        default:                 return 0u;
      }
  }
  ```
- 预分频 `P[8] = { 1, 2, 4, 8, 16, 32, 64, 128 }` 对应 `WWDG_PRESCALER_1..128`，基分频 `4096`，`Counter ∈ [0x41..0x7F]`，`N = Counter - 0x3F ∈ [2..64]`。
- 边界：`min_us = max(1, floor(2 * 4096 * 10^6 / f_pclk3))`（`N = 2` 精确可达），`max_us = floor(64 * 4096 * 128 * 10^6 / f_pclk3)`（恒满足 `ticks <= 64`）。
- 升序遍历 `P`：
  - `denom = 4096ULL * (uint64_t)P * 1000000ULL`；`ticks = max(2, ceil(timeout_us * f_pclk3 / denom))`；若 `ticks > 64` 则升档；
  - `tick_us = (uint32_t)(denom / f_pclk3)`；若 `pretimeout_us > 0` 且 `tick_us < pretimeout_us` 则升档 `P`；
  - `counter = (uint32_t)(0x3FULL + ticks)`；
  - `window_min_us == 0` → `window = 0x7Fu`；`window_min_us > 0` → `prohibit_ticks = floor(window_min_us * f_pclk3 / denom)`，须满足 `1 <= prohibit_ticks < ticks`（自然保证 `window = counter - prohibit_ticks ∈ [0x40..counter-1]` 满足 `IS_WWDG_WINDOW`），否则返 `OS_INVALID_ARGUMENT / OS_WDT_ERR_WINDOW_INVALID`。
  - **遍历穷尽错误码精确区分**：若全部 8 档 `P` 均不满足且 `pretimeout_us > 0`（超出 `P = 128` 下硬件最大 1-tick 提前量），返回 **`OS_INVALID_ARGUMENT / OS_WDT_ERR_PRETIMEOUT_UNSUP`**；否则返回 `OS_INVALID_ARGUMENT / OS_WDT_ERR_TIMEOUT_RANGE`。
- **中断挂接、原子武装与失败回滚**：
  - `stm32h7_wwdg_probe()` 一次性调用 `os_device_irq_attach(dev, &st->irq_listener)`（`on_irq = stm32h7_wwdg_isr`，保持 NVIC 屏蔽，绝不提前使能）。
  - `stm32h7_wwdg_start()` 按严格原子顺序执行：① 纯整数求解（失败不碰硬件）；② 写 `st->hwwdg.Init.Prescaler/Window/Counter` 与 **`st->hwwdg.Init.EWIMode = (cfg->pretimeout_us > 0u) ? WWDG_EWI_ENABLE : WWDG_EWI_DISABLE`**；③ `__HAL_WWDG_CLEAR_FLAG(&st->hwwdg, WWDG_FLAG_EWIF)`；④ 若启用 EWI 则先 `os_device_irq_enable(st->dev)`（失败立返，硬件未武装）；④.5 调用 `LL_RCC_WWDG1_EnableSystemReset()`（RM0433/RM0468 §8.7.36：`RCC->GCR.WW1RSC` 复位默认 `0` 仅复位 D1 域，会遗留 D2/D3 域 `DMA1`/`USART1` 保持使能导致重启 `uart0` DMA 预留报 `OS_BUSY`；置 `1` 升级为 D1+D2+D3 全系统复位且保持 VBAT/RTC 零擦除）；⑤ 调 `HAL_WWDG_Init(&st->hwwdg)`，若返回非 `HAL_OK` 且已使能 EWI 则立即调用 `os_device_irq_disable(st->dev)` 回滚并返回 `OS_IO_ERROR`。
  - `stm32h7_wwdg_isr()` 调 `HAL_WWDG_IRQHandler(&st->hwwdg)` 后执行 `(void)LL_WWDG_IsActiveFlag_EWKUP(st->hwwdg.Instance); __DSB();`（RM0433 APB3 写缓冲回读 + AN321 防尾链重入）；覆写 `HAL_WWDG_EarlyWakeupCallback()` 通过 `OS_CONTAINER_OF(hwwdg, stm32h7_wwdg_state, hwwdg)` 派发至 `os_wdt_backend_on_pretimeout(&st->backend)`（零全局单例）。
  - `stm32h7_wwdg_session_close()` 仅在 `!st->running` 时调 `os_device_irq_disable(st->dev)`（不解挂 `irq_listener`）并停 APB3 时钟；一旦武装，`session_close` 不被核心调用。

### 4.5 头文件守卫、HAL 句柄初始化与构建集成

- `modules/ST/soc/stm32/h7/native/include/{stm32h7_iwdg.h, stm32h7_wwdg.h}`：对含 `IWDG_TypeDef *` / `WWDG_TypeDef *` 的配置结构体与 `OS_DRIVER_DECLARE` 加 **`#ifdef USE_HAL_DRIVER`** 守卫（对齐 `stm32h7_dma2d.h:13`）；两驱动的 `probe()` 分别初始化 `st->hiwdg.Instance = cfg->instance` / `st->hwwdg.Instance = cfg->instance` 并用 `OS_DRIVER_WITH_PRIV` 零静态池绑定。
- `modules/ST/soc/stm32/h7/CSConfig.cs`：新增无提示符号 `STM32H7_IWDG`、`STM32H7_WWDG`（由 `board.cs` 推导，DEC-8）。
- `modules/ST/soc/stm32/h7/native/chip/stm32h7xx_hal_conf.h`：条件定义 `HAL_IWDG_MODULE_ENABLED`、`HAL_WWDG_MODULE_ENABLED`（`USE_HAL_WWDG_REGISTER_CALLBACKS = 0U`）并包含对应 HAL 头。
- `modules/ST/soc/stm32/h7/native/chip/CMakeLists.txt`：条件编入 `typed/stm32h7_iwdg.c` + `stm32h7xx_hal_iwdg.c` 与 `typed/stm32h7_wwdg.c` + `stm32h7xx_hal_wwdg.c`。

---

## 5. DeviceTree C# DSL v3 与 CSConfig 族包

### 5.1 `WdtFamily` 族包（`nuttx/tools/CSConfig/Hosts/NuttX/Families/WdtFamily.cs`）

- 实现 `IFamilyPackage` 并公开 `public static WdtFamily Package { get; } = new();`，由 `NuttXFamilyRegistry.cs` 反射自动发现（**零手工注册表改动**）。
- 属性：`FamilyKind = "wdt"`、`ConfigSymbol = "OS_WDT"`、`CFamilyEnumMacro = "OS_FAMILY_WDT"`、`IsSessionParked = true`、`ResetFunction = "os_wdt_family_reset"`、`TeardownOrder = 52`。
- `WdtFamily.MergeCapacity(...)` 与 `WdtFamily.Support(...)` 严格拒收 `maxDevices == 0u`（`OSCFG_CONFIG_MISSING`）并在累加 `MainBoard + AlsoSupport` 时执行 `ulong` 溢出守卫（`<= uint.MaxValue`），按容量生成唯一设备池 `g_os_wdt_devs[EXACT_N]`。
- `public abstract record WdtNodeBase : DeviceNode, IWdtNode, IBindableDeviceNode`：
  - 覆写 `public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);`（DSL v3 T2 铁律）与 `public virtual IDeviceNode Bind(NodeBindContext ctx) => this with { };`；不实现 `IDmaTransportNode`；
  - `Validate(ValidationContext ctx)` 调用 `FamilyDmaValidation.ValidateStandaloneDeviceName(Name, "Wdt", Source, ctx)` 并拒收 `Flags != 0u`（`OSCFG_VALUE_RANGE`）。

### 5.2 STM32H7 路由与 DSL v3 节点（`Iwdg.cs`、`Wwdg.cs`）

在 `Resources.cs` / `Stm32H7BaseRoutes.cs` / `STM32H7.cs` 为 `IWDG1` 与 `WWDG1` 补齐共享系列路由元数据（`WWDGPeripheral.InterruptNumber` 默认 `-1`，`WWDG1` 为 `0` 对应 `WWDG_IRQn`），新增两个 `sealed record`：

```csharp
// board.cs 声明示例（极简声明式，零 chip/clock 冗余传参）
new Iwdg("iwdg0", H743.IWDG1) { FreezeOnDebug = true },
new Wwdg("wwdg0", H743.WWDG1) { FreezeOnDebug = true, NvicPriority = 8 },

// Aliases（主板可选别名，零双写）：
Alias.Optional("wdt", "iwdg0"),
Alias.Optional("wwdt", "wwdg0"),
```

- **共同 DSL v3 契约**：
  - `Bind(NodeBindContext ctx)`：`var clone = (T)base.Bind(ctx); if (ctx.IsRemapOnly) return clone; return clone with { BoundPart = Stm32H7BindHelpers.BindPart(ctx, Source, Name) };`；
  - 显式覆写 `public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);`；
  - **纯化 `ConfigSchema`**（零哑元 `CIdent`）：`instance` 为 `new CInt(0UL, CIntKind.UIntPtr)`，`freeze_on_debug` 为 `new CBool(false)`；
  - 均提供静态 `Support(uint maxDevices = 1, [CallerFilePath] ..., [CallerMemberName] ...)` 转发 `WdtFamily.Support(DriverRef, maxDevices, ...)`。
- **`Iwdg : WdtNodeBase`**：`IWDGPeripheral Instance { get; init; }`、`bool FreezeOnDebug { get; init; } = false;`；`DriverRef` 绑定 `stm32h7_iwdg_driver` / `"st,stm32h7-iwdg"` / `"STM32H7_IWDG"` / `PrivStateType = stm32h7_iwdg_priv_storage`；`Resources` 为空；`Validate()` 校验 `ReferenceEquals(Instance.Part, Part)`、`Instance.RegisterBase != 0u` 并登记 `ResourceKey("iwdg", Instance.Name)`。
- **`Wwdg : WdtNodeBase`**：`WWDGPeripheral Instance { get; init; }`、`bool FreezeOnDebug { get; init; } = false;`、`byte NvicPriority { get; init; } = 8;`（`[8..15]`）；`DriverRef` 绑定 `stm32h7_wwdg_driver` / `"st,stm32h7-wwdg"` / `"STM32H7_WWDG"` / `PrivStateType = stm32h7_wwdg_priv_storage`；`Resources` 声明 `Stm32H7Providers.Rcc`（APB3 `WWDG1`，`hal_periph_clk = 0UL` 固定 PCLK3）与 `Stm32H7Providers.Irq`（`WWDG_IRQn = 0`）；`Validate()` 校验 **`Instance.InterruptNumber >= 0`**（严禁判 `> 0`）、`NvicPriority ∈ [8..15]` 并登记 `ResourceKey("wwdg", Instance.Name)`。

---

## 6. 验证计划与正交工作包（`WDT-WP1..3`）

### 6.1 三层验证矩阵

1. **Host Clang ASan 单元测试（`nuttx/drivers/typed/tests/test_wdt_family.c`）**：
   - 注册 Fail-Closed（缺 `feed`/`start`、`CAP_STOPPABLE` 与 `ops->stop` 失配、`min > max`、非法保留能力位）；
   - 独占 `open`（双开返 `OS_BUSY`）、代际号防旧句柄、Host ISR 模拟上下文下全部线程态 API 返回 `OS_INVALID_CONTEXT`；
   - 参数与能力分流（`OS_UNSUPPORTED` 能力缺失 vs `OS_INVALID_ARGUMENT` 值越界；`stop()` 先验 `CAP_STOPPABLE` 再验 `running`；`set_listener` 拦截 `on_pretimeout == NULL` 及支持 `start()` 前预装）；
   - 可停 vs 非可停看门狗：`close()` 武装可停返 `OS_BUSY` 且不干扰并发 `feed()`、`close()` 超时回滚保留 `listener`、武装非可停安全剥离并支持重开接管且遥测完整保留；live reconfig 失败清除 `reconfiguring` 并保留原状态；`start()`/`stop()` 累计计数器保留语义；
   - `feed()` 计数与 `last_feed_us` 单调更新、ISR `feed()`、双计数 `on_pretimeout` + 回调内重入 `feed()` 零死锁 + `ClosedArmed` 仅自增计数 + `Detach -> Drain` 零 UAF + `os_wdt_family_reset()` 全清理；
   - **纯整数求解器边界单测**（IWDG `125 us`/`32.768 s`/越界/窗边界；WWDG @ 120 & 137.5 MHz 最小 `68/59 us`/最大 `279620/244032 us`/EWI 升档与超最大 1-tick 返回 `OS_WDT_ERR_PRETIMEOUT_UNSUP`）。
2. **Host CSConfig、文档与架构边界测试**：
   - `WdtFamilyChecks.cs`、`BlockFamilyChecks.cs`、`Gfx2dFamilyChecks.cs`（放宽 `idxGfx2d == orderedNames.Count - 1` 为 `idxGfx2d > idxUsbNet`）、`HardwareContractsChecks.cs`（T2 `GetHashCode` 反射不变量）、`check_architecture_boundaries.py`、`generate_typed_api_index.py` + `check_typed_doc_symbols.py`。
3. **NSH 真板测试工具（`apps/testing/typed_wdt_test/`，命令 `wdt_test`）**：
   - `wdt_test info [alias]`：100% 只读自省（永不武装硬件），打印不可变 `os_wdt_info` 与实时 `os_wdt_state`；
   - `wdt_test feed <timeout_ms> <count> [window_ms] [--confirm] [alias]`：武装、连续喂狗并验证剥离-重开交接；**防误复位守卫**：`CAP_STOPPABLE == 0` 时强制要求 `--confirm`（可停硬件退出前自动 `stop()`）；
   - `wdt_test ewi <timeout_ms> [--confirm] [alias]`（适用于 `wwdt`）：非可停硬件同样要求 `--confirm`；安装 `os_wdt_pretimeout_listener`，触发 EWI 并在 ISR 回调内安全喂狗，验证 `pretimeout_count >= 1`；
   - `wdt_test reset <timeout_ms> --confirm [alias]`：强制 `--confirm`，故意停喂验证真实硬件复位，复位后 `wdt_test info` 验证 `caused_last_reset == true`，二次软复位验证 `caused_last_reset == false`。

### 6.2 正交工作包划分

| 工作包 | 严格文件范围（零重叠） | 核心验收门禁 |
| --- | --- | --- |
| **`WDT-WP1`：核内族层 + CSConfig 族包 + Host 单测** | `nuttx/include/nuttx/typed/{types.h, wdt.h, backend/wdt.h, backend/wdt_storage.h}`；`nuttx/drivers/typed/wdt/{wdt.c, family.cmake, CSConfig.cs, Kconfig}`；`nuttx/drivers/typed/{CSConfig.cs, Kconfig}`；`nuttx/tools/CSConfig/Hosts/NuttX/Families/WdtFamily.cs`；`nuttx/drivers/typed/tests/{test_wdt_family.c, CMakeLists.txt}`；`nuttx/tools/CSConfig/Tests/{WdtFamilyChecks.cs, BlockFamilyChecks.cs, Gfx2dFamilyChecks.cs}`；重生 `nuttx/Documentation/design/typed-driver-framework/API-INDEX.md`（`boot.c`、`dtb_decode.c`、`NuttXFamilyRegistry.cs` **0 行改动**） | Host Clang ASan `ctest` 全绿（0 warning, 0 leak）；CSConfig 全部测试、`check_architecture_boundaries.py` 与 `check_typed_doc_symbols.py` 全绿 |
| **`WDT-WP2`：STM32H7 `IWDG1`/`WWDG1` 驱动与 DSL v3 节点** | `modules/ST/soc/stm32/h7/native/include/{stm32h7_variant.h, stm32h7_iwdg.h, stm32h7_wwdg.h}`；`modules/ST/soc/stm32/h7/native/chip/{stm32h7_start.c, stm32h7xx_hal_conf.h, CMakeLists.txt}`；`modules/ST/soc/stm32/h7/native/chip/typed/{stm32h7_iwdg.c, stm32h7_wwdg.c}`；`modules/ST/soc/stm32/h7/CSConfig.cs`；`modules/ST/soc/stm32/h7/devicetree/STM32H7/{Resources.cs, STM32H7.cs}`；`modules/ST/soc/stm32/h7/host/{Stm32H7BaseRoutes.cs, Iwdg.cs, Wwdg.cs}`；求解器 Host 单测 | H743 & H723 零 `#ifdef` 共用；100% HAL/LL（零裸寄存器、零 `LL_RCC_PrescTable` 依赖）；求解器全边界单测与 `HardwareContractsChecks` 全绿 |
| **`WDT-WP3`：`typed_wdt_test` 应用 + 板级接入 + 真板闭环** | `apps/testing/typed_wdt_test/{typed_wdt_test_main.c, CMakeLists.txt, CSConfig.cs, Kconfig, Make.defs, Makefile}`；`modules/ICS/boards/{ics-stm32h743xi, ics-stm32h723zg}/devicetree/board.cs` | 固件交叉编译 0 warning；`-fstack-usage` 确认全部 WDT 函数栈帧 `<= 96 B`；真板通过 `info`、`feed`、`ewi` 及 `--confirm` 两阶段复位归因验证 |
