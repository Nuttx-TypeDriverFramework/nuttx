# 强类型实时时钟外设族（`OS_FAMILY_RTC`）与 STM32H7 RTC 设计规范

> **文档状态**：**Gate A Design Specification v2（已 100% 闭环 Round 1 双独立资深架构师全部 8 P1 / 8 P2 / 10 P3 审查意见）**  
> **对齐基线**：[PRODUCT-ARCHITECTURE.md](../PRODUCT-ARCHITECTURE.md)、[v2-requirements.md](../v2-requirements.md)（DEC-1..17）、[nuttx/AGENTS.md](../../../../AGENTS.md)、[devicetree-dsl-v3.md](devicetree-dsl-v3.md)  
> **锁定框架标识**：**`OS_FAMILY_RTC = 21u`**（预留序列 `19=JPEG / 20=INPUT / 21=RTC / 22=WDT / 23=CRC`）、错误域 **`OS_DOMAIN_RTC = 14u`**（已预留于 `nuttx/include/nuttx/typed/types.h:58`）、片上启动层级 **`OS_INIT_LEVEL_SOC_INFRA = 20u`**（片外 I2C/SPI RTC 为 `OS_INIT_LEVEL_EXTERNAL = 40u`）、卸载秩 **`TeardownOrder = 28`**（逆序卸载早于 `i2c=22 / spi=21 / gpio=10`，正序 `post_boot` 早于 `block=31` 自动挂载）、常驻时钟 **`IsSessionParked = false`**  
> **核心原则**：**纯 UTC 64 位防 Y2038 历法契约 · 共享多会话 + 严格单调锁序 · 逐闹钟代际号防双发与零丢唤醒 · VBAT/热复位零擦除保时（不侵占 32 个用户后备寄存器）· 100% ST 官方 `HAL_RTC_*` / `HAL_RTCEx_*` 与 `LL_RTC_*` / `LL_RCC_*`（零裸寄存器写）· 经 `Chosen.Policies`（`PosixClock.SyncFrom`）零侵入同步 NuttX `CLOCK_REALTIME` · 零 `boot.c` / `dtb_decode.c` / `NuttXFamilyRegistry.cs` / 上游 NuttX 改动**。

---

## 0. Gate A Round 1 评审闭环矩阵

Round 1 基线：Auditor #1 `8.8/10`（0 P0 / 4 P1 / 4 P2 / 5 P3）；Auditor #2 `8.7/10`（0 P0 / 4 P1 / 4 P2 / 5 P3）。全部意见已在 v2 闭环：

| ID | 级别 | 问题摘要 | v2 落点 | 闭环方案 |
|---|---|---|---|---|
| **A1-P1-1** | P1 | `set_alarm`/`cancel_alarm` 与 ISR 三路竞态及 `already_due` 双发 | §3.2, §4.2 | `hw_lock` 下引入逐闹钟代际号 `alarm_gen[id]` 与 `alarm_fired_in_gen[id]`；重设前先 `cancel_alarm`；`rtc_dispatch_alarm_event_gen(dev, id, arm_gen)` 验代际防双发；`cancel_alarm` 先停硬件再清掩码并递增 `alarm_gen[id]` |
| **A1-P1-2** | P1 | 栈上 `rtc_alarm_waiter` 唤醒后 UAF 与超时/唤醒丢事件 | §3.2 | 唤醒者在 `priv->lock` 下摘链填事件并挂局部 `wake_head`，解锁后**先读 `wake_next` 再 `nxsem_post`**；超时路径回锁见 `!w.linked` 则 `nxsem_wait_uninterruptible` 排空后再销毁 `sem`，若 `w.has_event` 返 `OS_OK` |
| **A1-P1-3** | P1 | `set_time` 亚秒截断致 `CLOCK_REALTIME` 偏斜 & `ONCE_AT` 亚秒边界 | §2.3, §3.2–3.3 | `set_time` 校验 `subsec_ns < 1e9` 并按整秒契约传 `norm.subsec_ns = 0u` 至硬件与 `os_rtc_wallclock_apply(sec, 0u)`；`ONCE_AT` 无 `CAP_SUBSECOND` 时拒非零 `subsec_ns`（`OS_UNSUPPORTED`），有能力时按上取整量化校验 |
| **A1-P1-4** | P1 | Watcher 跨设备 `owner_id` 劫持 & `register_device`/`family_reset` 生命周期 | §3.2, §4.1 | `add_watcher` 拒 `owner_id != 0`（`OS_ALREADY_EXISTS`）且仅 `OS_OK` 后置 `owner_id`/`watcher_count++`；`remove_watcher` 持 `active_ops`、先 `detach` 清 `owner_id=0` 再 `drain` 减计数；`register_device` 判重注册/打开返 `OS_BUSY`；`family_reset` 停闹钟、清 `hw->owner`、唤醒等待者、排空并清 `owner_id`、释放全会话 |
| **A2-P1-1** | P1 | ISR 改 `RTC_WPR`/`RTC->CR` 撕裂、读影子撕裂与 `already_due` 竞态 | §5.3 | 全部线程态写寄存器序列及 `set_alarm` 装填+复读以 `HAL_NVIC_DisableIRQ(RTC_Alarm_IRQn); __DSB(); __ISB();` 保护；`get_time` 用 `spin_lock_irqsave(&st->lock)` 保护 `GetTime+GetDate`；`set_alarm` 先停旧闹钟并仅清目标 `ALRxF` 后再改 `alarm_target[id]` |
| **A2-P1-2** | P1 | `HSE_DIV` 热复位误触发后备域复位与丢失 `RCC->CFGR.RTCPRE` | §5.2, §6.2 | 热判定与失配比较均掩码 `(expected_hal_src & RCC_BDCR_RTCSEL)`；`HseDiv` 校验 `HseCrystalHz > 0` 与 `RCC_FLAG_HSERDY`，热接管先恢复 `__HAL_RCC_RTC_CLKPRESCALER(expected_hal_src)` 再 `WaitForSynchro` |
| **A2-P1-3** | P1 | `HAL_RTC_WaitForSynchro` 在 `RTC_WPR` 上锁下超时 & 热接管漏验 `LSI` | §5.2 | `HAL_RTC_WaitForSynchro` 前后包 `__HAL_RTC_WRITEPROTECTION_DISABLE/ENABLE`；热接管 `LSI` 先 `LL_RCC_LSI_Enable()` + 有界轮询 `LL_RCC_LSI_IsReady()`；初始化 `hrtc.Init`/`Lock` 并核查 `BYPSHAD == 0` |
| **A2-P1-4** | P1 | `INITS == 1` 时 `HAL_RTC_Init` 静默跳过 `PRER`/格式写入 | §5.2 | 确定最终 `(target_hal_src, prediv_a, prediv_s)` 后复判热接管（含 2000 年 `INITS==0, BKP==1` 场景）；若非热接管且未 `BDRST` 且 `INITS != 0`，先 `HAL_RTC_DeInit`（保 `32×BKPxR`）再 `HAL_RTC_Init`；冷热路径均清理残留 Alarm A/B 与 EXTI17 |
| **A1-P2-1** | P2 | `PosixClock.SyncFrom` 与 `PosixVfs.Block` 编译器契约齐平 | §6.1 | 补齐 `RecordReplacement`、循环首 `MarkPolicyHandled`、局部 `boardRtcCtx`、`DiagnosticFormatter.NormalizeSourceRef`、空/重名/别名歧义/`is not RtcNodeBase` 守卫、`WithCompiledSyncWallClock`、`ConfigSchema`、`", wallclock"` 及 Gate 1 指纹不变性 |
| **A1-P2-2** | P2 | 逆向历法公式、64 位乘法、越界边界与非致命 `clock_settime` | §2.3, §3.3 | 补齐 `civil_from_days(z)`、`(int64_t)days * INT64_C(86400)`、`unix_to_time` 边界、`out_nsec = NULL`、`weekday <= 7`、`0u` 错返、`sizeof(time_t) < 8u` 无告警守卫、`clock_settime` 失败仅日志 |
| **A1-P2-3** | P2 | `OS_RTC_ERR_UNINITIALIZED` 语义模糊 | §2.1, §3.1 | 锁定 fail-closed：`!d->calendar_valid` 时 `get_time` 与 `set_alarm(ONCE_AT)` 返 `OS_UNAVAILABLE` + `OS_RTC_ERR_UNINITIALIZED`；`get_state` / `set_time` / `backup_*` / `calib_*` / `MATCH` 正常可用 |
| **A1-P2-4** | P2 | `post_boot` 截止期、原子 `close`、ISR 表、`wait_alarm` 掩码与饱和计数 | §2.1, §3.1–3.3 | `post_boot` 用 `OS_DEADLINE_MS(200)` 与 Gate 6 多源守卫；`close` 原子判 `watcher_count > 0 \|\| close_in_progress`；`OS_RTC_EV_ALARM` 强转 `uint32_t`；补 ISR 安全表、`wait_alarm` 清最低命中位与 `out_event=NULL`、`os_typed_sat_add_u32`、严禁跨锁持 `g_rtc_registry.lock` |
| **A2-P2-1** | P2 | 逆向 `subsec_ns -> ALRMxSSR` 量化进位与 `MASKSS` 选择 | §5.3 | 明确 `RTC_ALARMSUBSECONDMASK_ALL` vs `NONE`、上取整 `ticks` 满秒 `+1 s` 进位、`already_due` 按量化后 `(sec_q, alrm_ss)` 比较及 `MATCH \| SUBSECOND` 规则 |
| **A2-P2-2** | P2 | 零栈 `BDRST` + `LL_RCC_LSI_Enable` + 停闹钟后清 `ALRxF` | §5.2–5.4 | 弃用 192 B `RCC_PeriphCLKInitTypeDef` / 76 B `RCC_OscInitTypeDef`，全改零栈官方 HAL/LL 宏；`DeactivateAlarm` 后显式 `__HAL_RTC_ALARM_CLEAR_FLAG` + `__HAL_RTC_ALARM_EXTI_CLEAR_FLAG` |
| **A2-P2-3** | P2 | `SetTime`+`SetDate` 在 `23:59:59` 跨午夜竞态 | §5.3 | 设置 `23:59:59` 后回读 `TR`，若小时翻转至 `0` 则重试一次 |
| **A2-P2-4** | P2 | RM0433 `Pclk4Hz >= 7 * rtcClkHz`、Gate 6 DTB 校验与 EXTI17 RMW | §5.2–5.3, §6.2 | `Rtc.Validate()` 强制 `Clock.Pclk4Hz >= 7u * rtcClkHz`；列全 `probe()` Gate 6 校验；EXTI17 `IMR1`/`RTSR1` 配置用短 `up_irq_save()` 防 GPIO EXTI 抢占撕裂 |
| **A1/A2-P3** | P3 | 10 项细节精修（零冗余字段、栈账本、文档与 WP 清理） | §2–8 | 删 `os_rtc_family_config_t.reserved[3]`；删 WP3 误列 `typed_uart_test_main.c` 并补 `API-INDEX.md`/`check_typed_doc_symbols.py` 与 Gate B `>= 9.5/10`；注 `19u/20u` 预留；修正 `sizeof`/栈账本与 `open_count`；禁旧 `CONFIG_RTC` 并存；LSI 兜底刷新 `info`；M7 ISR `__DSB()`；`get_calibration_ppb` 读 `LL_RTC_CAL_GetPeriod`；`probe` 失败回滚解绑 IRQ 不 `BDRST` |

---

## 1. 架构定位、正交边界与跨平台映射

### 1.1 职责边界

| 关注点 | 归属决策 | 架构理由 |
|---|---|---|
| **UTC 历法读写、亚秒读取、纯 C 64 位 Unix 纪元互转、硬件闹钟（单次/模式匹配）、32 位后备寄存器读写、数字平滑频率校准（ppb）** | **属于 `OS_FAMILY_RTC = 21u`** | 覆盖片上 SoC RTC 与片外 I2C/SPI RTC 的最小正交语义核；驱动层严格无时区/无夏令时，杜绝历法策略污染内核。 |
| **将指定 RTC 绑定为 NuttX POSIX `CLOCK_REALTIME` 墙钟源** | **属于 OS 桥接策略（`Chosen.Policies` → `PosixClock.SyncFrom` + `post_boot`）** | 对齐 `PosixVfs.Block` 硬件/OS 策略正交原则；硬件 `Rtc` 节点不含 OS 概念，开机 `post_boot` 与 `os_rtc_set_time` 自动调用 `clock_settime(CLOCK_REALTIME, ...)`，使 FAT 时间戳与 `date` 零侵入工作。 |
| **本地时区（TZ）、夏令时（DST）、NTP/PTP 校时协议** | **不属于**（应用 / 服务层） | 属于用户态或网络时间同步服务，通过 `os_rtc_set_time` / `os_rtc_set_calibration_ppb` 驱动硬件。 |
| **入侵检测（Tamper）、时间戳引脚、低功耗唤醒定时器编排** | **不属于 Phase 1** | 按总纲 §2.5 不为假想需求预留复杂接口；能力位 `OS_RTC_CAP_WAKEUP_TIMER` 预留给未来低功耗子系统。 |

### 1.2 总体分层架构

```mermaid
flowchart TB
  subgraph App["应用与系统服务（100% 芯片无关，零 void*）"]
    USER["业务任务 / CLI / NTP 客户端 / typed_rtc_test\n(OS_ALIAS_RTC -> os_rtc_open / get_time / set_time / alarm / backup / calib)"]
    POSIX["POSIX / FATFS / date\n(只读标准 CLOCK_REALTIME，上游零改动)"]
  end

  subgraph Core["OS_FAMILY_RTC = 21u 族运行时 (<nuttx/typed/rtc.h>, drivers/typed/rtc/rtc.c)"]
    API["共享多会话 (动态 os_rtc_session) · PI 互斥锁 hw_lock\n纯 C 防 Y2038 日历<->Unix64 数学 (1970..9999)\n逐闹钟代际防双发 + 防丢唤醒 + os_typed_watcher_list"]
    SYNC["可选墙钟同步桥 (config.sync_wall_clock)\nos_rtc_post_boot() (秩 28 < block 31) & set_time -> clock_settime()"]
  end

  subgraph Backends["异构后端（零 void* os_rtc_backend_ops，全部线程态带 deadline）"]
    H7["STM32H7 片上 RTC (Stage 20)\n100% HAL_RTC_* / HAL_RTCEx_* + LL_RTC_* / LL_RCC_*\nLSE/LSI/HSE_DIV · VBAT 零擦除 · 32x BKPxR\nAlarm A/B (EXTI17 IRQ 41) · Smooth Calib"]
    EXT["片外 I2C/SPI RTC (Stage 40)\nDS3231 / PCF8563 / RX8025T\n(II2cDeviceNode + os_i2c_* + 可选 GPIO INT#)"]
    OTHER["未来后端: NXP i.MX RT SNVS / RISC-V / x86 CMOS / Host Mock"]
  end

  USER --> API
  API --> SYNC
  SYNC -.->|"clock_settime(CLOCK_REALTIME)"| POSIX
  API --> H7
  API -.-> EXT
  API -.-> OTHER
```

### 1.3 跨芯片与片外器件可移植性矩阵

| 抽象能力 | STM32H743 / H723 片上 RTC | 片外 I2C（DS3231 / PCF8563 / RX8025T） | NXP i.MX RT SNVS LP | RISC-V / x86 CMOS | Host Mock |
|---|---|---|---|---|---|
| `OS_RTC_CAP_SUBSECOND` | 支持（`SSR / (PREDIV_S + 1)`） | 视芯片（多数不支持，填 `0`） | 支持（47-bit 32768 Hz） | 可选 | 可配置 |
| `OS_RTC_CAP_ALARM` | 2 路（Alarm A/B，IRQ 41） | 1–2 路（经可选 GPIO `INT#` 边沿回调） | 1 路（SNVS IRQ） | 1 路 | 1–4 路 |
| `OS_RTC_CAP_BACKUP_REG` | 32 × 32-bit（`BKP0R..31R`） | 0（或外置电池 SRAM） | 4 × 32-bit（`LPGPR0..3`） | NVRAM（可选） | 可配置 |
| `OS_RTC_CAP_CALIBRATION` | 平滑校准 `[-487328..+488281] ppb` | DS3231 Aging `[-12800..+12700] ppb` | `[-62500..+62500] ppb` | 不支持 | 可配置 |
| `OS_RTC_CAP_EXTERNAL_I2C` | 否 | **是**（`II2cDeviceNode`，`deadline` 透传 `os_i2c`） | 否 | 否 | 可配置 |
| 年份范围 `[min..max]` | `2000..2099` | `2000..2099` | `1970..2099`（或更高） | `2000..2099` | `1970..9999` |

---

## 2. 公开 C 契约（`<nuttx/typed/rtc.h>`）与纯 C 历法数学

### 2.1 类型、常量与错误细节（严格零 `void*`）

`nuttx/include/nuttx/typed/types.h` 中 `os_family_kind` 显式保留空位并追加：
```c
  /* 19u reserved for OS_FAMILY_JPEG; 20u reserved for OS_FAMILY_INPUT */
  OS_FAMILY_RTC = 21u
```
公开头文件 `<nuttx/typed/rtc.h>`：

```c
#ifndef __INCLUDE_NUTTX_TYPED_RTC_H
#define __INCLUDE_NUTTX_TYPED_RTC_H

#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_device_desc;

typedef struct os_rtc
{
  uint32_t v; /* (generation << 16) | session_id */
} os_rtc;

_Static_assert(sizeof(os_rtc) == 4u, "os_rtc handle must be 4 bytes");
#define OS_RTC_INVALID    ((os_rtc){ 0u })
#define OS_RTC_MAX_ALARMS 4u

typedef struct os_rtc_alias
{
  const char *name;
  bool        optional;
} os_rtc_alias;

typedef enum os_rtc_caps
{
  OS_RTC_CAP_NONE         = 0u,
  OS_RTC_CAP_SUBSECOND    = 1u << 0, /* os_rtc_time.subsec_ns populated */
  OS_RTC_CAP_ALARM        = 1u << 1, /* Hardware alarm(s), alarm_count >= 1 */
  OS_RTC_CAP_WAKEUP_TIMER = 1u << 2, /* Reserved for low-power wakeup timer */
  OS_RTC_CAP_BACKUP_REG   = 1u << 3, /* Battery-backed 32-bit registers */
  OS_RTC_CAP_CALIBRATION  = 1u << 4, /* Smooth digital frequency calibration */
  OS_RTC_CAP_EXTERNAL_I2C = 1u << 5  /* External I2C bus-attached RTC chip */
} os_rtc_caps;

typedef enum os_rtc_clock_source
{
  OS_RTC_CLK_UNKNOWN  = 0u,
  OS_RTC_CLK_LSE      = 1u, /* 32.768 kHz external crystal / oscillator */
  OS_RTC_CLK_LSI      = 2u, /* Internal low-speed RC oscillator */
  OS_RTC_CLK_HSE_DIV  = 3u, /* High-speed crystal divided down for RTC */
  OS_RTC_CLK_EXTERNAL = 4u  /* External RTC chip own crystal / TCXO */
} os_rtc_clock_source;

typedef enum os_rtc_error_detail
{
  OS_RTC_ERR_NONE            = 0u,
  OS_RTC_ERR_INVALID_TIME    = 1u, /* Malformed date/time or subsec_ns >= 1e9 */
  OS_RTC_ERR_YEAR_RANGE      = 2u, /* Valid date outside backend [min_year..max_year] */
  OS_RTC_ERR_CLOCK_NOT_READY = 3u, /* Oscillator startup or shadow/init sync timeout */
  OS_RTC_ERR_ALARM_INVALID   = 4u, /* alarm_id >= alarm_count or illegal mode/mask */
  OS_RTC_ERR_ALARM_IN_PAST   = 5u, /* ONCE_AT target <= current RTC time */
  OS_RTC_ERR_BACKUP_OOB      = 6u, /* Backup register index >= backup_reg_count */
  OS_RTC_ERR_CALIB_RANGE     = 7u, /* ppb outside [min_calib_ppb..max_calib_ppb] */
  OS_RTC_ERR_BUS_IO          = 8u, /* External bus (I2C/SPI) NACK or bus error */
  OS_RTC_ERR_UNINITIALIZED   = 9u  /* Calendar unset since cold reset (fail-closed) */
} os_rtc_error_detail;

static inline os_rtc_error_detail os_rtc_result_detail(os_result res)
{
  return res.domain == OS_DOMAIN_RTC
           ? (os_rtc_error_detail)res.detail
           : OS_RTC_ERR_NONE;
}

/* Strictly UTC Gregorian calendar timestamp (zero timezone/DST in driver).
 * weekday is ISO-8601 (1=Monday .. 7=Sunday): populated on read and unix_to_time;
 * auto-derived from (year, month, day) on set_time (callers may leave 0).
 */
typedef struct os_rtc_time
{
  uint16_t year;      /* Full Gregorian year (1970..9999; backend narrows) */
  uint8_t  month;     /* 1..12 */
  uint8_t  day;       /* 1..31 (strictly validated per month & leap year) */
  uint8_t  hour;      /* 0..23 */
  uint8_t  minute;    /* 0..59 */
  uint8_t  second;    /* 0..59 */
  uint8_t  weekday;   /* 0..7 on input (ignored on set_time); 1..7 ISO-8601 output */
  uint32_t subsec_ns; /* 0..999,999,999 (0 if !OS_RTC_CAP_SUBSECOND) */
} os_rtc_time;

_Static_assert(sizeof(os_rtc_time) == 12u, "os_rtc_time must be 12 bytes");

typedef enum os_rtc_alarm_mode
{
  OS_RTC_ALARM_ONCE_AT = 1u, /* Fire once at absolute UTC timestamp; auto-disarms */
  OS_RTC_ALARM_MATCH   = 2u  /* Fire repeatedly whenever match_mask fields match */
} os_rtc_alarm_mode;

typedef enum os_rtc_alarm_match_mask
{
  OS_RTC_MATCH_NONE      = 0u,
  OS_RTC_MATCH_SECOND    = 1u << 0,
  OS_RTC_MATCH_MINUTE    = 1u << 1,
  OS_RTC_MATCH_HOUR      = 1u << 2,
  OS_RTC_MATCH_DAY       = 1u << 3, /* Day-of-month 1..31 (mutex with WEEKDAY) */
  OS_RTC_MATCH_WEEKDAY   = 1u << 4, /* ISO weekday 1..7 (mutex with DAY) */
  OS_RTC_MATCH_SUBSECOND = 1u << 5  /* Sub-second match (requires CAP_SUBSECOND) */
} os_rtc_alarm_match_mask;

typedef struct os_rtc_alarm_config
{
  os_rtc_alarm_mode mode;       /* ONCE_AT (1) or MATCH (2); 0 rejected */
  uint32_t          match_mask; /* Must be 0 for ONCE_AT; non-zero for MATCH */
  os_rtc_time       time;       /* Target UTC time (ONCE_AT) or match fields (MATCH) */
} os_rtc_alarm_config;

typedef enum os_rtc_event_mask
{
  OS_RTC_EV_NONE    = 0u,
  OS_RTC_EV_ALARM_0 = 1u << 0,
  OS_RTC_EV_ALARM_1 = 1u << 1,
  OS_RTC_EV_ALARM_2 = 1u << 2,
  OS_RTC_EV_ALARM_3 = 1u << 3
} os_rtc_event_mask;

#define OS_RTC_EV_ALARM(id)  (UINT32_C(1) << (uint32_t)(id))
#define OS_RTC_EV_ALL_ALARMS (OS_RTC_EV_ALARM_0 | OS_RTC_EV_ALARM_1 | \
                              OS_RTC_EV_ALARM_2 | OS_RTC_EV_ALARM_3)

typedef struct os_rtc_alarm_event
{
  uint64_t monotonic_ns; /* os_typed_now_ns() at trigger time */
  uint32_t seq;          /* Per-device monotonic alarm sequence number */
  uint8_t  alarm_id;     /* 0..alarm_count-1 */
  uint8_t  reserved[3];
} os_rtc_alarm_event;

/* Intrusive multi-watcher callback (zero void*, zero heap, ISR/atomic context).
 * Zero-initialize before os_rtc_add_watcher(); callback MUST NOT block or call
 * os_rtc_remove_watcher()/os_rtc_close()/blocking hardware APIs.
 */
typedef struct os_rtc_watcher
{
  void (*on_alarm)(struct os_rtc_watcher *self,
                   const os_rtc_alarm_event *event);
  os_watcher_node node;     /* Framework-managed */
  uint32_t        owner_id; /* Framework-managed session ownership tag */
} os_rtc_watcher;

typedef struct os_rtc_info
{
  uint32_t            caps;             /* Bitmask of os_rtc_caps */
  os_rtc_clock_source clock_source;     /* Active hardware oscillator */
  uint32_t            clock_hz;         /* Nominal RTC clock rate in Hz */
  uint32_t            subsec_res_ns;    /* Sub-second tick step in ns (0 if none) */
  int32_t             min_calib_ppb;    /* Min smooth calibration in ppb (0 if none) */
  int32_t             max_calib_ppb;    /* Max smooth calibration in ppb (0 if none) */
  uint16_t            min_year;         /* Inclusive min year (e.g. 2000) */
  uint16_t            max_year;         /* Inclusive max year (e.g. 2099) */
  uint8_t             alarm_count;      /* Hardware alarm count (0..4) */
  uint8_t             backup_reg_count; /* 32-bit backup register count (e.g. 32) */
  bool                sync_wall_clock;  /* Bound via Chosen PosixClock.SyncFrom */
  uint8_t             reserved;
} os_rtc_info;

typedef struct os_rtc_state
{
  uint32_t alarm_armed_mask;      /* Bit i set while alarm i is armed */
  uint32_t alarm_fired_mask;      /* Bit i set while unconsumed alarm i event latched */
  uint32_t alarm_fire_count;      /* Cumulative alarm triggers (saturating u32) */
  uint32_t alarm_seq;             /* Latest monotonic alarm sequence */
  uint32_t set_time_count;        /* Cumulative os_rtc_set_time() calls (saturating) */
  uint32_t error_count;           /* Cumulative backend errors (saturating) */
  bool     calendar_valid;        /* True once set and preserved across reset/VBAT */
  bool     clock_fallback_active; /* True if primary LSE timed out -> LSI fallback */
  uint8_t  open_sessions;         /* Active open sessions (clamped at 255) */
  uint8_t  reserved;
} os_rtc_state;
```

### 2.2 公开函数接口与上下文安全表

```c
/* Lifecycle (shared multi-session; unlimited open sessions via bounded metadata alloc) */
os_result os_rtc_open(const os_rtc_alias *alias, os_rtc *out);
os_result os_rtc_open_path(const char *path, os_rtc *out);
os_result os_rtc_open_device(const struct os_device_desc *dev, os_rtc *out);
os_result os_rtc_close(os_rtc rtc, os_deadline deadline);
os_result os_rtc_abort(os_rtc rtc);

/* Metadata & status snapshots */
os_result os_rtc_get_info(os_rtc rtc, os_rtc_info *out);
os_result os_rtc_get_state(os_rtc rtc, os_rtc_state *out);

/* Calendar time (UTC; set_time programs whole seconds and resets subsec to 0) */
os_result os_rtc_get_time(os_rtc rtc, os_rtc_time *out, os_deadline deadline);
os_result os_rtc_set_time(os_rtc rtc, const os_rtc_time *time, os_deadline deadline);

/* Hardware alarms (wait_alarm is lost-wakeup-free; out_event may be NULL) */
os_result os_rtc_set_alarm(os_rtc rtc,
                           uint8_t alarm_id,
                           const os_rtc_alarm_config *cfg,
                           os_deadline deadline);
os_result os_rtc_cancel_alarm(os_rtc rtc, uint8_t alarm_id, os_deadline deadline);
os_result os_rtc_wait_alarm(os_rtc rtc,
                            uint32_t alarm_mask,
                            os_rtc_alarm_event *out_event,
                            os_deadline deadline);
os_result os_rtc_add_watcher(os_rtc rtc,
                             os_rtc_watcher *watcher,
                             uint32_t alarm_mask);
os_result os_rtc_remove_watcher(os_rtc rtc, os_rtc_watcher *watcher);

/* Battery-backed 32-bit registers (requires OS_RTC_CAP_BACKUP_REG) */
os_result os_rtc_backup_read(os_rtc rtc,
                             uint32_t index,
                             uint32_t *out_value,
                             os_deadline deadline);
os_result os_rtc_backup_write(os_rtc rtc,
                              uint32_t index,
                              uint32_t value,
                              os_deadline deadline);

/* Smooth frequency calibration in ppb (requires OS_RTC_CAP_CALIBRATION) */
os_result os_rtc_set_calibration_ppb(os_rtc rtc, int32_t ppb, os_deadline deadline);
os_result os_rtc_get_calibration_ppb(os_rtc rtc, int32_t *out_ppb, os_deadline deadline);

/* Pure-C lossless UTC calendar <-> 64-bit Unix epoch helpers (Y2038-proof, 1970..9999) */
bool      os_rtc_is_leap_year(uint16_t year);
uint8_t   os_rtc_days_in_month(uint16_t year, uint8_t month);
uint8_t   os_rtc_weekday(uint16_t year, uint8_t month, uint8_t day);
bool      os_rtc_time_is_valid(const os_rtc_time *t);
os_result os_rtc_time_to_unix(const os_rtc_time *t,
                              int64_t *out_unix_sec,
                              uint32_t *out_nsec);
os_result os_rtc_unix_to_time(int64_t unix_sec,
                              uint32_t nsec,
                              os_rtc_time *out);
```

| 上下文类别 | 允许调用的 API | 禁止调用（返 `OS_INVALID_CONTEXT`） |
|---|---|---|
| **线程态（Task）** | 全部 API | 无 |
| **ISR / `on_alarm` 回调** | `os_rtc_abort`、`os_rtc_get_info`、`os_rtc_get_state` 及全部 6 个纯 C 历法数学函数 | `open*`、`close`、`get_time`、`set_time`、`set_alarm`、`cancel_alarm`、`wait_alarm`、`add_watcher`、`remove_watcher`、`backup_*`、`*_calibration_ppb` |

### 2.3 纯 C 防 Y2038 历法/纪元算法与契约细节

- **零 `libc` `mktime`/`gmtime` 依赖**：彻底隔离 32 位 `time_t`（2038-01-19 溢出）及 `TZ` 副作用。
- **范围与边界**：
  - `os_rtc_days_in_month(year, month)`：非法月份（`month < 1 || month > 12`）或 `year < 1970 || year > 9999` 返 `0u`；闰年判定 `(y % 4 == 0 && y % 100 != 0) || (y % 400 == 0)`（拒 `1900`/`2100`/`2025` 的 2 月 29 日，受 `2000`/`2024`/`2400`）。
  - `os_rtc_weekday(year, month, day)`：日期非法返 `0u`，合法返 ISO-8601 `1..7`（Mon..Sun）。
  - `os_rtc_time_is_valid(t)`：校验 `t != NULL`、`year ∈ [1970..9999]`、`month ∈ [1..12]`、`day ∈ [1..days_in_month]`、`hour <= 23`、`minute <= 59`、`second <= 59`、`weekday <= 7`（`0` 或 `1..7` 均接受，不因读-改-写旧星期误拒）、`subsec_ns <= 999999999u`。
  - `os_rtc_time_to_unix(t, out_unix_sec, out_nsec)`：`t == NULL || out_unix_sec == NULL` 返 `OS_INVALID_ARGUMENT`；`!os_rtc_time_is_valid(t)` 返 `OS_INVALID_ARGUMENT` + `OS_RTC_ERR_INVALID_TIME`；`out_nsec` **可选**（非空时写入 `t->subsec_ns`）。
  - `os_rtc_unix_to_time(unix_sec, nsec, out)`：`out == NULL` 返 `OS_INVALID_ARGUMENT`；`unix_sec < 0 || unix_sec > INT64_C(253402300799) || nsec > UINT32_C(999999999)` 返 `OS_INVALID_ARGUMENT` + `OS_RTC_ERR_INVALID_TIME`。
- **Howard Hinnant $O(1)$ 正逆整数算法**（全程 64 位无溢出、无浮点）：
  - 正向 `days_from_civil(y, m, d)`：`y -= (m <= 2); era = y / 400; yoe = y - era * 400; doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1; doe = yoe * 365 + yoe / 4 - yoe / 100 + doy; days = era * 146097 + doe - 719468`。`unix_sec = (int64_t)days * INT64_C(86400) + (int64_t)hour * 3600 + (int64_t)min * 60 + sec`；`weekday = (uint8_t)((days + 3) % 7 + 1)`。
  - 逆向 `civil_from_days(z)`（`z = (int64_t)(unix_sec / 86400) + 719468`）：`era = z / 146097; doe = (uint32_t)(z - era * 146097); yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365; y = (int64_t)yoe + era * 400; doy = doe - (365 * yoe + yoe / 4 - yoe / 100); mp = (5 * doy + 2) / 153; d = doy - (153 * mp + 2) / 5 + 1; m = mp < 10 ? mp + 3 : mp - 9; y += (m <= 2)`。
- **整秒设置契约（`os_rtc_set_time`）**：校验 `os_rtc_time_is_valid(time)`（含 `subsec_ns < 1e9`）与 `year ∈ [info.min_year..info.max_year]`（越界返 `OS_INVALID_ARGUMENT` + `OS_RTC_ERR_YEAR_RANGE`）；复制规范化 `norm = *time`，自动派生 `norm.weekday = os_rtc_weekday(...)` 并清零 **`norm.subsec_ns = 0u`** 后传给 `hw->ops->set_time()`（STM32H7 及绝大多数硬件 RTC 写历法均重载亚秒至 `.000 s`），从而保证 `os_rtc_wallclock_apply(unix_sec, 0u)` 与硬件时钟严格零偏斜。

---

## 3. 族运行时并发模型、唤醒防丢与零侵入 `CLOCK_REALTIME` 同步

### 3.1 共享多会话、未初始化门控与严格锁序

- **多会话动态元数据**：遵循“资源树 + CSConfig 优先”原则，严禁 `static os_rtc_session g_sessions[MAX_N]`；`os_rtc_open*()` 低频路径调用 `os_typed_zalloc(sizeof(os_rtc_session))`，经 `os_handle_next_gen()` 分配 `(gen << 16) | session_id` 代际句柄，并在 `d->open_count`（`uint32_t`）递增（`os_rtc_state.open_sessions` 饱和截断至 `255u`）；I/O 热路径与 ISR **0 堆分配**；全部统计计数器使用 `os_typed_sat_add_u32()` 饱和递增。
- **未初始化 Fail-Closed 门控（`OS_RTC_ERR_UNINITIALIZED`）**：在冷启动或 VBAT 掉电后、首次 `os_rtc_set_time()` 成功之前（`!d->calendar_valid`），`os_rtc_get_time()` 与 `os_rtc_set_alarm(..., OS_RTC_ALARM_ONCE_AT)` 严格返回 **`OS_UNAVAILABLE` + `OS_RTC_ERR_UNINITIALIZED`**（绝不向应用交付 `2000-01-01` 伪 UTC 时间）；`os_rtc_get_info()`、`os_rtc_get_state()`（报 `calendar_valid = false`）、`os_rtc_set_time()`（成功后置 `d->calendar_valid = true`）、`os_rtc_backup_read/write()`、`os_rtc_*_calibration_ppb()` 及相对模式 `OS_RTC_ALARM_MATCH` 正常可用。
- **严格单调锁层级**（所有路径严禁逆序；**绝不在持有 `g_rtc_registry.lock` 时获取 `lifecycle_lock` 或 `hw_lock`**，设备查表后立即释放 `g_rtc_registry.lock`）：
  ```text
  lifecycle_lock (os_typed_pi_lock, 串行化 open/close 会话链表变更)
    < hw_lock (os_typed_pi_lock, 串行化全部后端硬件访问，支持 deadline 超时)
      < g_rtc_registry.lock (spinlock, 仅 O(N) 查槽/注册，拿完即放)
        < priv->lock (spinlock, 保护 active_ops / 闹钟状态与代际 / waiters / watchers)
          < backend->lock (spinlock, 仅后端短临界区；调用 on_alarm 前必须释放)
  ```
- **原子安全关闭与取消**：
  - `os_rtc_close(rtc, deadline)` 持有 `lifecycle_lock` 后进入 `priv->lock`，**原子检查** `session->closing || session->close_in_progress`（已关返 `OS_NOT_FOUND`）与 `session->watcher_count > 0u`（返 `OS_BUSY`，阻断释放栈上 `os_rtc_watcher` 引发 UAF）；通过后在同一临界区内设 `session->closing = true; session->close_in_progress = true; session->abort_seq++;`，唤醒本会话全部阻塞等待者返 `OS_CANCELLED`，解锁等待 `session->active_ops == 0u`（超时则原子回滚 `closing = false; close_in_progress = false;` 返 `OS_TIMEOUT`），排空后摘链并 `os_typed_free(session)`。
  - `os_rtc_abort(rtc)` 在 `priv->lock` 下递增 `session->abort_seq` 并唤醒该会话全部 `rtc_alarm_waiter` 返 `OS_CANCELLED`。

### 3.2 逐闹钟代际防双发、零 UAF 等待者与多观察者

1. **合法性校验**：
   - `alarm_id >= info.alarm_count` 或无 `OS_RTC_CAP_ALARM` → `OS_UNSUPPORTED`（无能力）或 `OS_INVALID_ARGUMENT` + `OS_RTC_ERR_ALARM_INVALID`；`cfg == NULL` 或 `mode` 非 `ONCE_AT`/`MATCH` → `OS_INVALID_ARGUMENT` + `OS_RTC_ERR_ALARM_INVALID`。
   - `OS_RTC_ALARM_ONCE_AT`：要求 `match_mask == 0u`、`d->calendar_valid`（否则 `OS_UNAVAILABLE` + `OS_RTC_ERR_UNINITIALIZED`）、`os_rtc_time_is_valid(&cfg->time)`、`year ∈ [min_year..max_year]`；无 `OS_RTC_CAP_SUBSECOND` 时若 `cfg->time.subsec_ns != 0u` 返 `OS_UNSUPPORTED`；持有 `hw_lock` 先读 `now`：无亚秒能力比较 `target_sec <= now_sec`，有亚秒能力比较 `(target_sec, target_ns) <= (now_sec, now_ns)`，不大于当前时间返 `OS_INVALID_ARGUMENT` + `OS_RTC_ERR_ALARM_IN_PAST`。
   - `OS_RTC_ALARM_MATCH`：要求 `match_mask != 0u`、无未定义位、互斥禁同时置 `OS_RTC_MATCH_DAY` 与 `OS_RTC_MATCH_WEEKDAY`；若含 `OS_RTC_MATCH_SUBSECOND` 须具备 `OS_RTC_CAP_SUBSECOND`；**仅校验 `match_mask` 置位对应字段范围**（未置位字段忽略不校）；`os_rtc_set_time()` 步进时间不自动重算已装填闹钟（与 Linux `rtc(4)` 一致）。
2. **逐闹钟代际协议（根治 `set_alarm`/`cancel_alarm`/ISR 三路竞态与 `already_due` 双发）**：
   - `os_rtc_set_alarm()` 持有 `hw_lock`：
     1. 若 `(d->alarm_armed_mask & bit) != 0u`，先调 `hw->ops->cancel_alarm(hw, id, deadline)` 停旧闹钟（后端 `set_alarm()` 亦须先关旧闹钟中断再重载）。
     2. 在 `priv->lock` 下原子提交新状态：`d->alarm_mode[id] = (uint8_t)cfg->mode; d->alarm_armed_mask |= bit; d->alarm_fired_mask &= ~bit; uint32_t arm_gen = ++d->alarm_gen[id]; d->alarm_fired_in_gen[id] = false;`。
     3. 无 spinlock 调用 `hw->ops->set_alarm(hw, id, &norm_cfg, deadline, &already_due)`。
     4. 回 `priv->lock` 收尾：若调用失败，清除 `d->alarm_armed_mask &= ~bit`（后端保证出错时硬件闹钟处于禁用态），且仅在 `!d->alarm_fired_in_gen[id]` 时清 `d->alarm_fired_mask &= ~bit`；若 `OS_OK && !already_due`，**不再覆写 `alarm_armed_mask`**（避免抹掉早到 ISR 对 `ONCE_AT` 的自动撤防）；若 `OS_OK && already_due`，先释放 `hw_lock` 再调 `rtc_dispatch_alarm_event_gen(d, id, arm_gen)`。
   - `os_rtc_cancel_alarm()` 持有 `hw_lock`：先调 `hw->ops->cancel_alarm(hw, id, deadline)`，再于 `priv->lock` 下清 `d->alarm_armed_mask &= ~bit; d->alarm_fired_mask &= ~bit; d->alarm_gen[id]++;`。
   - `rtc_dispatch_alarm_event_gen(d, id, expected_gen)`（ISR 调用传 `expected_gen = 0` 表示不限代际；`already_due` 传 `arm_gen`）：在 `priv->lock` 下，若 `expected_gen != 0 && (d->alarm_gen[id] != expected_gen || d->alarm_fired_in_gen[id])` 则直接返回（**杜绝 `already_due` 与 ISR 双发**）；否则置 `d->alarm_fired_in_gen[id] = true`，递增 `alarm_seq` 与 `alarm_fire_count`，若 `alarm_mode[id] == OS_RTC_ALARM_ONCE_AT` 则清 `alarm_armed_mask &= ~bit`，唤醒等待者并派发观察者；**仅当无等待者消费时**置 `alarm_fired_mask |= bit` 并缓存 `last_alarm_event[id]`。
3. **栈上 `rtc_alarm_waiter` 零 UAF / 零丢事件协议**：
   - `os_rtc_wait_alarm(rtc, alarm_mask, out_event, deadline)`：校验 `alarm_mask != 0u && (alarm_mask & ~valid_mask) == 0u`（`out_event` 允许 `NULL`）。先在 `priv->lock` 下检查 `hit = d->alarm_fired_mask & alarm_mask`：若非零，取**最低置位位** `id = ctz32(hit)`，清 `d->alarm_fired_mask &= ~(1u << id)`，拷出 `last_alarm_event[id]` 立即返 `OS_OK`。
   - 否则初始化栈上 `rtc_alarm_waiter w`（含 `sem_t sem`、`linked = true`、`has_event = false`、`aborted = false`）并入队 `priv->waiters_head`，解锁调用 `os_typed_sem_wait_deadline(&w.sem, deadline, OS_DOMAIN_RTC)`。
   - **唤醒方（ISR / `abort` / `close`）**：在 `priv->lock` 下摘除匹配节点（`w->linked = false`）、写入 `w->event` + `w->has_event = true`（或 `w->aborted = true`）并挂至局部 `wake_head`；**释放 `priv->lock` 后**循环：`next = w->wake_next; (void)nxsem_post(&w->sem); w = next;`（先读 `wake_next` 后 `post`，100% 杜绝被唤醒线程先销毁栈帧导致 UAF）。
   - **等待方返回后**：重获 `priv->lock`：
     - 若 `w.linked`：仍挂在链上，摘链置 `w.linked = false`、解锁、销毁 `w.sem`，返 `OS_TIMEOUT`；
     - 若 `!w.linked && wait_res.code != OS_OK`：说明唤醒方正在执行无锁 `nxsem_post(&w.sem)`，解锁后调用 `nxsem_wait_uninterruptible(&w.sem)` 排空该必然到达的信号量后再 `nxsem_destroy(&w.sem)`；
     - 若 `w.has_event` 拷出 `w.event` 返 `OS_OK`（**彻底消灭超时/唤醒窗口丢事件**），否则返 `OS_CANCELLED`。
4. **侵入式多观察者（`os_typed_watcher_list`）**：
   - `os_rtc_add_watcher()`：拒 ISR、拒空参数/`on_alarm == NULL`、拒无 `CAP_ALARM`（`OS_UNSUPPORTED`）、拒非法 `alarm_mask`（`OS_INVALID_ARGUMENT` + `OS_RTC_ERR_ALARM_INVALID`）；在 `priv->lock` 下**拒 `watcher->owner_id != 0u`（`OS_ALREADY_EXISTS`，拦截同设备与跨设备复用劫持）**，调 `os_typed_watcher_list_add_locked()`，**仅 `OS_OK` 后**写入 `watcher->owner_id = rtc.v` 并递增 `session->watcher_count++`。
   - `os_rtc_remove_watcher()`：拒 ISR，先递增 `session->active_ops`（防并发 `close` 释放 `session`），在 `priv->lock` 下校验 `watcher->owner_id == rtc.v`（否则 `OS_NOT_FOUND`），先调 `os_typed_watcher_list_detach_locked()`、清 `watcher->owner_id = 0u`，再调 `os_typed_watcher_list_drain_node_locked()` 等待该节点在途回调归零，最后递减 `session->watcher_count--` 并释放 `active_ops`。

### 3.3 零侵入 NuttX `CLOCK_REALTIME` 墙钟同步桥

- **正交声明**：板级在 `Chosen.Policies` 声明 `PosixClock.SyncFrom("rtc0")`（设备名或别名）；Host 编译为 `os_rtc_family_config_t.sync_wall_clock = true`。
- **开机同步（`os_rtc_post_boot`）**：由 `RtcFamily.PostBootFunction => "os_rtc_post_boot"` 接入 `boot.c:1852`（**`boot.c` 0 行改动**），秩 `28 < block (31)` 确保 FAT 自动挂载前墙钟就绪。遍历 `g_rtc_registry` 时按 **Gate 6 不可信 DTB 防御**规则：若多个节点误设 `sync_wall_clock = true`，确定性选取首个已注册且 `calendar_valid == true` 的节点并打印诊断告警；调用 `os_rtc_get_time(..., OS_DEADLINE_MS(200))` 读取时间，经 `os_rtc_wallclock_apply(unix_sec, subsec_ns)` 调用 `clock_settime(CLOCK_REALTIME, &ts)`。
- **运行期同步、32 位 `time_t` 守卫与禁用旧 `CONFIG_RTC`**：
  - `os_rtc_set_time()` 成功后，若 `d->config.sync_wall_clock` 为真，调用 `os_rtc_wallclock_apply(unix_sec, 0u)`；若 `clock_settime()` 失败仅记诊断日志，**不覆盖已成功的硬件 `OS_OK` 返回值**。
  - 32 位 `time_t` 守卫采用无符号宽比较（规避 64 位编译告警）：`if (sizeof(time_t) < 8u && unix_sec > (int64_t)INT32_MAX)` 跳过 `clock_settime()` 并记告警，绝不截断。
  - 在 `nuttx/drivers/typed/rtc/family.cmake` 中强制守卫：`if(CONFIG_OS_RTC AND CONFIG_RTC) message(FATAL_ERROR ...)`，从构建期杜绝上游旧 `CONFIG_RTC` 与强类型 RTC 并存回环。

---

## 4. 后端侵入式契约（`<nuttx/typed/backend/rtc.h>` & `rtc_storage.h>`）

### 4.1 后端操作表与注册/重置不变量

```c
typedef struct os_rtc_family_config_t
{
  bool sync_wall_clock; /* Compiled from Chosen.Policies PosixClock.SyncFrom */
} os_rtc_family_config_t;

typedef struct os_rtc_backend os_rtc_backend;

/* All ops run in THREAD context, NO spinlock held, serialized under dev hw_lock.
 * Backends may freely execute blocking I2C/SPI transactions honoring deadline.
 */
typedef struct os_rtc_backend_ops
{
  /* Required */
  os_result (*get_time)(os_rtc_backend *backend,
                        os_rtc_time *out,
                        os_deadline deadline);
  os_result (*set_time)(os_rtc_backend *backend,
                        const os_rtc_time *time,
                        os_deadline deadline);

  /* Optional: required iff OS_RTC_CAP_ALARM is set */
  os_result (*set_alarm)(os_rtc_backend *backend,
                         uint8_t alarm_id,
                         const os_rtc_alarm_config *cfg,
                         os_deadline deadline,
                         bool *out_already_due);
  os_result (*cancel_alarm)(os_rtc_backend *backend,
                            uint8_t alarm_id,
                            os_deadline deadline);

  /* Optional: required iff OS_RTC_CAP_BACKUP_REG is set */
  os_result (*backup_read)(os_rtc_backend *backend,
                           uint32_t index,
                           uint32_t *out_value,
                           os_deadline deadline);
  os_result (*backup_write)(os_rtc_backend *backend,
                            uint32_t index,
                            uint32_t value,
                            os_deadline deadline);

  /* Optional: required iff OS_RTC_CAP_CALIBRATION is set */
  os_result (*set_calibration_ppb)(os_rtc_backend *backend,
                                   int32_t ppb,
                                   os_deadline deadline);
  os_result (*get_calibration_ppb)(os_rtc_backend *backend,
                                   int32_t *out_ppb,
                                   os_deadline deadline);
} os_rtc_backend_ops;

struct os_rtc_backend
{
  const os_rtc_backend_ops *ops;
  os_rtc_info               info;                   /* Populated before register */
  bool                      initial_calendar_valid; /* Preserved across VBAT/reset */
  bool                      clock_fallback_active;  /* LSE timeout -> LSI fallback */
  struct os_rtc_dev        *owner;                  /* Bound by register_device */
};

os_result os_rtc_register_device(const os_device_desc *dev,
                                 os_rtc_backend *backend);
void      os_rtc_family_reset(void);
void      os_rtc_post_boot(void);

/* ISR-safe alarm notification (backend MUST release its own spinlock first) */
void      os_rtc_backend_on_alarm(os_rtc_backend *backend, uint8_t alarm_id);
```

- **注册与重置契约**：
  - `os_rtc_register_device()`：拒 `backend->owner != NULL && backend->owner != d` 及 `d->initialized && d->open_count > 0u`（返 `OS_BUSY`）；校验必填 `get_time`/`set_time` 及能力位与可选槽位 1:1 匹配（`CAP_ALARM` 须 `1..4` + `set/cancel_alarm`；`CAP_BACKUP_REG` 须 `backup_reg_count > 0` + 读写槽位；`CAP_CALIBRATION` 须 `min_calib_ppb <= 0 <= max_calib_ppb` + 读写槽位；`1970 <= min_year <= max_year <= 9999`）。
  - `os_rtc_family_reset()`：遍历已注册 `os_rtc_dev`：对已装填闹钟调 `hw->ops->cancel_alarm()`、置 `hw->owner = NULL`、唤醒所有阻塞 `rtc_alarm_waiter` 返 `OS_CANCELLED`、调 `os_typed_watcher_list_drain_all_locked()` 并逐一清零观察者 `owner_id = 0u`、遍历 `sessions_head` `os_typed_free()` 释放全部动态会话、销毁 `lifecycle_lock` / `hw_lock` / `watchers` 并重置 `g_rtc_registry`。

### 4.2 族静态对象池（`<nuttx/typed/backend/rtc_storage.h>`）

- 仅生成物 `typed_firmware.c` 与 `rtc.c` 可包含（`#ifndef OS_TYPED_ALLOW_STORAGE_HEADERS #error` 守卫）。
- `struct os_rtc_dev` 精确存放：`dev`、`hw`、`config`、`info`、`sessions_head`、`open_count`（`uint32_t`）、`initialized`、`registered`、`calendar_valid`、`clock_fallback_active`、`alarm_armed_mask`、`alarm_fired_mask`、`alarm_fire_count`、`alarm_seq`、`set_time_count`、`error_count`、`alarm_gen[OS_RTC_MAX_ALARMS]`（`16 B`）、`alarm_mode[OS_RTC_MAX_ALARMS]`（`4 B`）、`alarm_fired_in_gen[OS_RTC_MAX_ALARMS]`（`4 B`）、`last_alarm_event[OS_RTC_MAX_ALARMS]`（`64 B`）以及 `_Alignas(uint64_t) uint64_t sync_storage[24]`（`192 B`，存放 `spinlock_t`、`os_typed_pi_lock lifecycle_lock`、`os_typed_pi_lock hw_lock`、`os_typed_reg_node`、`os_typed_watcher_list` 与 `waiters_head`，实占 ≤ 136 B，由 `_Static_assert` 守护）。单实例约 **`~344 B`** `.bss`（32-bit），由 CSConfig 按实配精确生成 `g_os_rtc_devs[EXACT_N]`。

---

## 5. STM32H7 后端实现规范（`stm32h7_rtc.c` — 100% HAL/LL）

### 5.1 实仓核实的 STM32H743 / H723 硅片真相

| 物理属性 | STM32H743XI（RM0433） | STM32H723ZG（RM0468） | 驱动处理 |
|---|---|---|---|
| **IP 版本与基址** | RTC2（无 `TAMP`），`RTC_BASE = 0x58004000` | RTC2（无 `TAMP`），`RTC_BASE = 0x58004000` | 100% 共享 `stm32h7_rtc.c`，零型号 `#ifdef` |
| **APB4 寄存器门控** | `STM32H7_LL_BUS_APB4_GRP1 (9)` · `LL_APB4_GRP1_PERIPH_RTCAPB (0x00010000)` | 相同 | `Stm32H7Providers.Rcc`；`IsSessionParked = false` 常开；Host 验 `Pclk4Hz >= 7 * rtcClkHz` |
| **中断线** | `RTC_Alarm_IRQn = 41`（EXTI17）、`RTC_WKUP_IRQn = 3`（EXTI19） | 相同 | `Stm32H7Providers.Irq` 挂载 IRQ 41；`HAL_RTC_AlarmIRQHandler` 统一清 EXTI17 + `ALRAF/ALRBF` |
| **后备寄存器** | `RTC_BKP_NUMBER = 32`（`RTC_BKP_DR0..31`） | 相同 | 全部 32 个归用户使用，**零侵占** |
| **板载晶振实况** | `ics-stm32h743xi`：`HasLseCrystal = true`（32.768 kHz `Y2`） | `ics-stm32h723zg`：`HasLseCrystal = false`（8 MHz HSE） | DSL 按 `Clock.HasLseCrystal` 自动推导默认源（H743→`Lse`，H723→`Lsi`，可选 `HseDiv`） |

### 5.2 VBAT / 热复位保时状态机、后备域与 Gate 6 校验

1. **Gate 6 不可信 DTB 校验（`stm32h7_rtc_probe()` 入口）**：校验 `cfg != NULL`、`cfg->instance == RTC`、`cfg->clock_hz > 0u`、`cfg->asynch_prediv ∈ [3..127]`、`cfg->synch_prediv <= 32767u`、`cfg->lse_startup_timeout_ms ∈ [100..5000]`、`cfg->clock_source_kind` 为合法 `LSE`/`LSI`/`HSE_DIV`、`cfg->hal_clock_source` 与 `clock_source_kind` 匹配（`HSE_DIV` 校验 `RTCPRE ∈ [2..63]`）、`cfg->lse_drive` 为合法 `RCC_LSEDRIVE_*`；违者立返 `OS_INVALID_ARGUMENT`。
2. **零侵占 `calendar_valid`（修复 `INITS` 2000 年边界坑）**：`set_time` 传 `StoreOperation = RTC_STOREOPERATION_SET` 置位 `RTC_CR.BKP`，读取 `(__HAL_RTC_IS_CALENDAR_INITIALIZED(&st->hrtc) != 0u) || (LL_RTC_TIME_IsDayLightStoreEnabled(RTC) != 0u)`，全覆盖 `2000..2099` 且不侵占任何 `BKP0R..31R`。
3. **保持 `PWR_CR1.DBP = 1`（防止 EXTI17 无限中断风暴）**：`probe()` 调 `HAL_PWR_EnableBkUpAccess()` 并以 `HAL_GetTick()` 有界等待 `LL_PWR_IsEnabledBkUpAccess()`；运行期保持 `DBP = 1` 使 ISR 清 `ALRAF/ALRBF` 与 `HAL_RTCEx_BKUPWrite()` 生效，RTC 寄存器写保护由每笔 `HAL_RTC_*` 的 `RTC_WPR` 密钥原子守卫。
4. **零栈冷/热初始化状态机（修复 `HSE_DIV`、`WPR` 同步与 `INITS==1` 跳过坑）**：
   ```text
   probe():
     1. Gate 6 校验 cfg；HAL_PWR_EnableBkUpAccess() + 有界等待 LL_PWR_IsEnabledBkUpAccess()
     2. 解析最终目标振荡器 (target_hal_src, target_a, target_s, target_kind, target_hz, fallback):
        - 若期望 LSE:
            若 !LL_RCC_LSE_IsReady():
              __HAL_RCC_LSEDRIVE_CONFIG(cfg->lse_drive); LL_RCC_LSE_Enable();
              以 HAL_GetTick() 轮询 LL_RCC_LSE_IsReady() 至多 cfg->lse_startup_timeout_ms
            超时 -> LL_RCC_LSE_Disable();
              若 cfg->fallback_to_lsi: 切换目标至 LSI (127, 249, 32000 Hz, subsec_res_ns=4000000), fallback=true
              否则: 返 OS_UNAVAILABLE / OS_RTC_ERR_CLOCK_NOT_READY
        - 若目标为 LSI: LL_RCC_LSI_Enable() + 有界轮询 LL_RCC_LSI_IsReady()（无 BDRST，零栈）
        - 若目标为 HSE_DIV: 校验 __HAL_RCC_GET_FLAG(RCC_FLAG_HSERDY) != 0u（否则 OS_RTC_ERR_CLOCK_NOT_READY）
     3. 构造完整 st->hrtc (Instance=RTC, Init={24H, target_a, target_s, DISABLE...}, Lock=HAL_UNLOCKED)
     4. 判定热接管（按最终解析目标与掩码 BDCR.RTCSEL 比较，覆盖 LSE 兜底 LSI 后热复位与 2000 年 BKP==1）:
        active_sel = __HAL_RCC_GET_RTC_SOURCE(); /* 仅 BDCR[9:8] */
        target_sel = target_hal_src & RCC_BDCR_RTCSEL;
        is_warm = LL_RCC_IsEnabledRTC()
                  && (active_sel == target_sel)
                  && (LL_RTC_GetAsynchPrescaler(RTC) == target_a)
                  && (LL_RTC_GetSynchPrescaler(RTC) == target_s)
                  && (LL_RTC_GetHourFormat(RTC) == LL_RTC_HOURFORMAT_24HOUR);
     5. 若 is_warm:
        - 若 target_kind == HSE_DIV: 先 __HAL_RCC_RTC_CLKPRESCALER(target_hal_src) 恢复系统复位清零的 CFGR.RTCPRE
        - 若 LL_RTC_IsShadowRegBypassEnabled(RTC): 调 HAL_RTCEx_DisableBypassShadow(&st->hrtc)
        - st->hrtc.State = HAL_RTC_STATE_READY;
        - __HAL_RTC_WRITEPROTECTION_DISABLE(&st->hrtc);
          HAL_RTC_WaitForSynchro(&st->hrtc);
          __HAL_RTC_WRITEPROTECTION_ENABLE(&st->hrtc);
     6. 若 !is_warm (冷启动 / 切源 / PRER 或 12h 失配):
        - bool did_bdrst = false;
        - 若 active_sel != target_sel:
            * 若 active_sel != RCC_RTCCLKSOURCE_NO_CLK: /* 切既有非零源必须零栈 BDRST */
                __HAL_RCC_BACKUPRESET_FORCE(); __HAL_RCC_BACKUPRESET_RELEASE(); did_bdrst = true;
                按 target_kind 重启目标振荡器 (LSE+drive 或 LSI) 并等待 Ready（零栈）
            * __HAL_RCC_RTC_CONFIG(target_hal_src); /* 同时写 CFGR.RTCPRE 与 BDCR.RTCSEL */
        - 否则若 target_kind == HSE_DIV: __HAL_RCC_RTC_CLKPRESCALER(target_hal_src);
        - __HAL_RCC_RTC_ENABLE();
        - 若 !did_bdrst && __HAL_RTC_IS_CALENDAR_INITIALIZED(&st->hrtc) != 0u:
            HAL_RTC_DeInit(&st->hrtc); /* 清除 INITS/BKP，按 HAL 规范 100% 保留 32x BKP0R..31R */
        - HAL_RTC_Init(&st->hrtc); /* 编写 24h + PRER + OutPut=DISABLE + 等 RSF */
     7. 冷热两条路径统一清理残留闹钟: HAL_RTC_DeactivateAlarm(A/B) + __HAL_RTC_ALARM_CLEAR_FLAG(ALRAF/ALRBF)
        + __HAL_RTC_ALARM_EXTI_CLEAR_FLAG()
     8. 挂载并使能 RTC_Alarm_IRQn (41)，填充 backend.info (按最终目标更新 clock_source/clock_hz/subsec_res_ns)
        与 initial_calendar_valid / clock_fallback_active，调用 os_rtc_register_device()
        （若注册失败：解绑并禁能 RTC_Alarm_IRQn，严禁触发 BDRST 破坏 BKPxR）
   ```

### 5.3 影子读取、整点设置、闹钟量化、校准与中断安全

- **线程-ISR 写隔离（根治 `RTC_WPR`/`RTC->CR` 竞态）**：对全部线程态写路径（`set_time`、`set_alarm`、`cancel_alarm`、`set_calibration_ppb`），使用单线 NVIC 屏蔽守卫：
  ```c
  HAL_NVIC_DisableIRQ(st->alarm_irqn); __DSB(); __ISB();
  /* HAL_RTC_* / HAL_RTCEx_* 临界序列；EXTI17 PR1 与 ALRxF 硬件锁存零丢失 */
  HAL_NVIC_EnableIRQ(st->alarm_irqn);
  ```
  其中 `HAL_RTC_SetAlarm_IT()` 内配置 `EXTI->IMR1`/`RTSR1` 时在外部叠加短 `up_irq_save()` 保护，防止与并发 GPIO EXTI 配置竞争 `IMR1/RTSR1` RMW。
- **原子读取（`get_time`）**：在 `spin_lock_irqsave(&st->lock)` 内紧接执行 `HAL_RTC_GetTime(&st->hrtc, &sTime, RTC_FORMAT_BIN)` 与 `HAL_RTC_GetDate(&st->hrtc, &sDate, RTC_FORMAT_BIN)`（耗时 `< 0.5 us`，防止 ISR 读影子解锁撕裂）。亚秒转换：`ssr = min(sTime.SubSeconds, ps); subsec_ns = (uint32_t)(((uint64_t)(ps - ssr) * 1000000000ULL) / (ps + 1u))`。
- **整点设置与午夜重试（`set_time`）**：先 `HAL_RTC_SetTime()`（`StoreOperation = RTC_STOREOPERATION_SET`，重载 `SSR = PREDIV_S`）再 `HAL_RTC_SetDate()`；若输入为 `23:59:59`，写完后回读 `TR`，若小时翻转至 `0` 则重试一次，消除理论午夜进位裂变。
- **闹钟 A/B 亚秒上取整量化与 `ONCE_AT` 防误发**：
  - `set_alarm` 在 NVIC 屏蔽下先 `HAL_RTC_DeactivateAlarm()` 并仅清除目标 `alarm_id` 的 `ALRxF`，再更新 `st->alarm_mode[id]` 与 `st->alarm_target[id]`。
  - **亚秒掩码与上取整量化**：当 `ONCE_AT` 且 `subsec_ns == 0` 或 `MATCH` 未设 `OS_RTC_MATCH_SUBSECOND` 时，使用 `RTC_ALARMSUBSECONDMASK_ALL`（整秒触发）；当需要亚秒匹配时，使用 `RTC_ALARMSUBSECONDMASK_NONE` 并按上取整计算：
    ```c
    uint64_t ticks = ((uint64_t)subsec_ns * (uint64_t)(ps + 1u) + UINT64_C(999999999)) /
                     UINT64_C(1000000000);
    if (ticks >= (uint64_t)(ps + 1u)) { /* 满秒进位: 对 ONCE_AT 令 sec_q = target_sec + 1, alrm_ss = ps; MATCH 钳位 alrm_ss = 0 */ }
    else { alrm_ss = ps - (uint32_t)ticks; }
    ```
    装填后复读当前 `(now_sec, now_ssr)` 与量化目标 `(sec_q, alrm_ss)` 比较（`SSR` 递减故到期条件为 `now_sec > sec_q || (now_sec == sec_q && now_ssr <= alrm_ss)`）：若已跨过且目标 `ALRxF == 0`，撤防并再次清除目标 `ALRxF`，置 `*out_already_due = true`。
  - **ISR 回调（零全局单例 + M7 `__DSB()`）**：`HAL_RTC_AlarmIRQHandler(&st->hrtc)` 回调中以 `OS_CONTAINER_OF(hrtc, stm32h7_rtc_state, hrtc)` 还原实例；对 `ONCE_AT` 读 `GetTime+GetDate` 按字典序比较 `(year, month, day)`，若 `current_date < target_date`（跨月等待中间月）则忽略保持装填；到达目标则关停该闹钟与中断并清标志；退出 ISR 前执行 `__DSB()`（确保 Cortex-M7 APB4 写缓冲排空，杜绝伪重入），释放 `st->lock` 后调 `os_rtc_backend_on_alarm()`。
- **平滑校准（`set_calibration_ppb` / `get_calibration_ppb`）**：
  - 写入固定 32 s 窗口 `RTC_SMOOTHCALIB_PERIOD_32SEC`（分母 $2^{20} = 1\,048\,576$，范围 `[-487328, +488281] ppb`）：`steps = round(ppb * 1048576 / 1e9)` 钳位 `[-511, +512]`；`steps > 0` → `CALP = SET, CALM = 512 - steps`；`steps <= 0` → `CALP = RESET, CALM = -steps`；调 `HAL_RTCEx_SetSmoothCalib()`。
  - 回读读取 `LL_RTC_CAL_GetPeriod(RTC)`（区分 32 s→`2^20` / 16 s→`2^19` / 8 s→`2^18`）、`LL_RTC_CAL_IsPulseInserted(RTC)` 与 `LL_RTC_CAL_GetMinus(RTC)`，换算精确 `ppb`。
- **后备寄存器**：直接调用 `HAL_RTCEx_BKUPRead(&st->hrtc, index)` / `HAL_RTCEx_BKUPWrite(&st->hrtc, index, value)`。

### 5.4 驱动配置结构体、私有存储与 `sizeof` / 栈帧预算

```c
/* modules/ST/soc/stm32/h7/native/include/stm32h7_rtc.h (与 Rtc.cs HwConfig 1:1 锁定) */
struct stm32h7_rtc_driver_config
{
  RTC_TypeDef *instance;               /* RTC_BASE (0x58004000, CIntKind.UIntPtr) */
  uint32_t     clock_hz;               /* Nominal RTCCLK Hz (32768 / 32000 / <=1000000) */
  uint32_t     hal_clock_source;       /* RCC_RTCCLKSOURCE_LSE / LSI / HSE_DIVx */
  uint32_t     lse_drive;              /* RCC_LSEDRIVE_* (ignored unless LSE) */
  uint16_t     asynch_prediv;          /* PREDIV_A (3..127; e.g. 127 or 124) */
  uint16_t     synch_prediv;           /* PREDIV_S (0..32767; e.g. 255 / 249 / 7999) */
  uint16_t     lse_startup_timeout_ms; /* 100..5000 (default 2000) */
  uint8_t      clock_source_kind;      /* os_rtc_clock_source (LSE/LSI/HSE_DIV) */
  bool         fallback_to_lsi;        /* Fallback to LSI (127/249) on LSE timeout */
};

typedef struct stm32h7_rtc_priv_storage
{
  _Alignas(8) uint8_t opaque[224];     /* ~188 B stm32h7_rtc_state (_Static_assert) */
} stm32h7_rtc_priv_storage;
```

- **零静态池**：`OS_DRIVER_WITH_PRIV(stm32h7_rtc_driver, struct stm32h7_rtc_driver_config, stm32h7_rtc_priv_storage, stm32h7_rtc_probe)`。
- **精确体量与栈帧预算**（全线远低于 `1024 B` 红线）：
  - 体量：`os_rtc = 4 B`、`os_rtc_time = 12 B`、`os_rtc_alarm_event = 16 B`、`os_rtc_alarm_config = 20 B`、`os_rtc_watcher = 20 B`（32-bit）/ `32 B`（64-bit）、`os_rtc_info = 32 B`、`os_rtc_state = 28 B`、`os_rtc_family_config_t = 1 B`、`os_rtc_dev ≈ 344 B`、`stm32h7_rtc_priv_storage = 224 B`。
  - 栈帧：全部热路径 API 单帧 **≤ 160 B**；`stm32h7_rtc_probe()` 因采用零栈 `BDRST`/LL 宏单帧 **≤ 160 B**；ISR 路径（`stm32h7_rtc_irq` → `HAL_RTC_AlarmIRQHandler` → `os_rtc_backend_on_alarm` 含 `os_typed_watcher_cursor` 88 B @ 32-bit / 128 B @ 64-bit）单帧 **≤ 160 B**、累计调用链 **~256–320 B**。

---

## 6. DSL v3 设备树契约与 Host / 构建集成

### 6.1 `RtcFamily.cs`（`nuttx/tools/CSConfig/Hosts/NuttX/Families/RtcFamily.cs`）

- **自动发现**：`public static RtcFamily Package { get; } = new();`，由 `NuttXFamilyRegistry.cs` 反射发现（`NuttXFamilyRegistry.cs` / `boot.c` / `dtb_decode.c` **0 行改动**）。
- **元数据与 Schema**：`FamilyKind = "rtc"`、`ConfigSymbol = "OS_RTC"`、`CFamilyEnumMacro = "OS_FAMILY_RTC"`、`IsSessionParked = false`、`TeardownOrder = 28`、`ResetFunction = "os_rtc_family_reset"`、`PostBootFunction = "os_rtc_post_boot"`；`FamilyConfigSchemaPrototype` 包含单一字段 `new CField("sync_wall_clock", new CBool(false))`。
- **OS 策略分离（`PosixClock.SyncFrom`，与 `PosixVfs.Block` 100% 契约齐平）**：
  ```csharp
  public sealed record WallClockSyncPolicy(string Target, SourceRef? Source = null) : IChosenPolicy;

  public static class PosixClock
  {
      public static WallClockSyncPolicy SyncFrom(
          string target,
          [CallerFilePath] string file = "",
          [CallerMemberName] string member = "") =>
          new(target, new SourceRef(file, member));
  }
  ```
  `RtcFamily.CompilePlatformDevices()` 严格遵循 `BlockFamily.cs:528-660` 范式：
  1. 对每条 `WallClockSyncPolicy` 在循环首即调用 `compileCtx.MarkPolicyHandled(policy)`；规范化诊断来源 `DiagnosticFormatter.NormalizeSourceRef(policy.Source, compileCtx.SourceRootDirectory)`（衍生板外源回落 `fallbackSrc`）；
  2. 每板局部 `var boardRtcCtx = new ValidationContext()` 隔离校验，再将诊断转发外层 `ctx`；
  3. 仅允许至多一条 `WallClockSyncPolicy`（重复报 `OSCFG_CONFIG_CONFLICT`）；拦截空/空白 `Target`、`ambiguousNames`、`ambiguousAliases`、`hasName && hasAlias && aliasTarget != devices[nameIdx].Name` 歧义、未解析目标及 `result[targetIndex] is not RtcNodeBase` 类型不匹配；
  4. 调用 `rtcDev.WithCompiledSyncWallClock(true)` 生成新克隆节点，写入 `result[targetIndex]` 并调用 `compileCtx.RecordReplacement(rtcDev, updated)`；
  5. `DescribeDevice()` 对绑定节点追加 `", wallclock"` 后缀；**Gate 1 衍生板指纹不变性**：`sync_wall_clock` 仅进入单板 `.dtb`，不改变 `firmware_fingerprint.h`（衍生板可自由切换 `PosixClock.SyncFrom("ext_rtc0")` 而不重编固件）。
- **`RtcNodeBase`**：继承 `DeviceNode, IRtcNode, IBindableDeviceNode`，显式覆写 `public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);`（通过 T2 反射守卫），提供 `internal bool CompiledSyncWallClock { get; init; }` 与 `internal RtcNodeBase WithCompiledSyncWallClock(bool sync)`。

### 6.2 `Rtc.cs`（`modules/ST/soc/stm32/h7/host/Rtc.cs`）与双板极简声明

- `public sealed record Rtc : RtcNodeBase`（显式覆写 `GetHashCode()`，默认 `Level => InitLevel.SocInfra`）：`ClockSource`（`Stm32H7RtcClockSource?`，`null` 按 `Clock.HasLseCrystal` 自动推导 `Lse`/`Lsi`）、`LseDrive`（`MediumLow`）、`LseStartupTimeoutMs`（`2000`，范围 `100..5000`）、`FallbackToLsi`（`true`）、`NvicPriority`（`12`，范围 `8..15`）。
- **Host 构建期物理校验与自动求解**：
  1. `EffectiveClockSource == Lse` 且 `!Clock.HasLseCrystal` → `OSCFG_CLOCK_CONFLICT`；
  2. `EffectiveClockSource == Lse` 自动 `Claim("pin", "PC14")` 与 `Claim("pin", "PC15")`；
  3. `EffectiveClockSource == HseDiv` 校验 `Clock.HseCrystalHz > 0` 并自动求解满足 `HseCrystalHz / div <= 1_000_000`、`div ∈ [2..63]`、`PREDIV_A ∈ [3..127]`、`PREDIV_S ∈ [0..32767]` 且精确整除 1 Hz 的 `(hse_div, asynch_prediv, synch_prediv)`（8 MHz→`8, 124, 7999`；25 MHz→`25, 124, 7999`），无解报 `OSCFG_CLOCK_CONFLICT`；
  4. **RM0433 时钟比约束**：校验 `Clock.Pclk4Hz >= 7u * rtcClkHz`（否则报 `OSCFG_CLOCK_CONFLICT`）；
  5. `Claim("rtc", Instance.Name)` 防重复实例，自动发射 `stm32h7_rcc`（`APB4 RTCAPB`）与 `stm32h7_irq`（`RTC_Alarm_IRQn = 41`）。
- **H743 & H723 `board.cs`**（每板核心仅 **1 行** 设备声明）：
  ```csharp
  // H743 (HasLseCrystal = true -> LSE 32.768 kHz + LSI 兜底) & H723 (HasLseCrystal = false -> LSI 32 kHz)
  new Rtc("rtc0", H743.RTC), // H723: new Rtc("rtc0", H723.RTC),
  // Aliases: Alias.Optional("rtc", "rtc0"),
  // Chosen:  Policies = [PosixVfs.Block("sd0"), PosixClock.SyncFrom("rtc0")],
  ```

### 6.3 构建与配置接线清单

| 文件 | 变更内容 |
|---|---|
| `nuttx/include/nuttx/typed/types.h` | 新增 `OS_FAMILY_RTC = 21u`（注 `19u`/`20u` 预留；`OS_DOMAIN_RTC = 14u` 已存在） |
| `nuttx/drivers/typed/rtc/{rtc.c,family.cmake,CSConfig.cs,Kconfig}` | 新建族运行时、`CONFIG_OS_RTC && CONFIG_RTC` 互斥守卫与无提示 `OS_RTC` 符号 |
| `nuttx/drivers/typed/{CSConfig.cs,Kconfig}` | 引入 `RtcMenu` / `rtc/Kconfig` |
| `modules/ST/soc/stm32/h7/CSConfig.cs` | 新增无提示 `STM32H7_RTC` 符号 |
| `modules/ST/soc/stm32/h7/native/chip/stm32h7xx_hal_conf.h` | `#ifdef CONFIG_STM32H7_RTC` 定义 `HAL_RTC_MODULE_ENABLED`、`USE_HAL_RTC_REGISTER_CALLBACKS 0U` 并 `#include <stm32h7xx_hal_rtc.h>` |
| `modules/ST/soc/stm32/h7/native/chip/CMakeLists.txt` | 条件编译 `typed/stm32h7_rtc.c`、`stm32h7xx_hal_rtc.c`、`stm32h7xx_hal_rtc_ex.c` |
| `modules/ST/soc/stm32/h7/{devicetree/STM32H7/Resources.cs,STM32H7.cs,host/Stm32H7BaseRoutes.cs}` | 补充 `RTCPeripheral` 路由属性（`0x58004000`、IRQ `41`/`3`、`APB4 RTCAPB`、`32` BKP） |
| **明确零改动** | `boot.c`、`dtb_decode.c`、`NuttXFamilyRegistry.cs`、上游 `sched/`/`fs/`/`mm/`/`net/`/`libs/` |

---

## 7. 分层验证矩阵与实板测试

1. **Host Clang ASan 单元测试（`nuttx/drivers/typed/tests/test_rtc_family.c`）**：
   - 历法与纪元：闰年（`2000`/`2024`/`2400` vs `1900`/`2100`/`2025`）、Y2038 翻越、`9999-12-31T23:59:59Z` 正逆无损、非法日期/亚秒拒收、`out_nsec = NULL`、ISO 星期派生；
   - 未初始化与边界：`!calendar_valid` 下 `get_time` / `ONCE_AT` 返 `OS_UNAVAILABLE + OS_RTC_ERR_UNINITIALIZED`、`[min_year..max_year]` / `BACKUP_OOB` / `CALIB_RANGE` / 缺能力位 `OS_UNSUPPORTED`；
   - 并发、代际与 UAF 防线：多会话并发读写、重设闹钟与早到 ISR / `already_due` 代际防双发、超时与唤醒竞态零丢事件与零 UAF（ASan 验证）、`close()` 活跃 watcher 返 `OS_BUSY`、跨设备/跨会话 `watcher->owner_id` 拦截、`register_device` 重注册拒收、`family_reset` 全资源回收零泄漏；
   - 墙钟同步：`post_boot` 跳过未初始化设备、多 `sync_wall_clock` 确定性选首项、`set_time` 传 `nsec = 0u` 且 `clock_settime` 失败不破坏 `OS_OK`。
2. **Host CSConfig 验证（`nuttx/tools/CSConfig/Tests/RtcFamilyChecks.cs` & `BlockFamilyChecks.cs`）**：
   - 注册表秩序（`rtc` @ 28）、`OS_FAMILY_RTC` 映射、`GetHashCode()` 反射不变量、`PosixClock.SyncFrom`（名称/别名/重复/歧义/类型错/衍生板指纹不变性）、`Lse` 缺晶振与 `PC14/PC15` 冲突、`HseDiv` 求解（8 MHz / 25 MHz / 不可整除负例）、`Pclk4Hz >= 7 * rtcClkHz` 校验、容量越界与 `AlsoSupport`。
3. **真实单板 NSH 测试应用（`apps/testing/typed_rtc_test/`，命令 `rtc_test`）**：
   - `rtc_test info` / `get` / `set <YYYY-MM-DD> <HH:MM:SS>`（核对 `clock_gettime(CLOCK_REALTIME)` 与 `date`）/ `alarm [sec]`（`ONCE_AT` + watcher + `wait_alarm` + `cancel`）/ `backup [idx] [val]`（32 槽读写 + 软复位热接管零擦除实证）/ `calib [ppb]` / `drift [sec]`（对比 `CLOCK_MONOTONIC` 测晶振/RC ppm）。

---

## 8. 解耦工作包切分（`RTC-WP1..3`）与签收门禁

| 工作包 | 职责与精确文件范围 | 依赖 | 验收标准 |
|---|---|---|---|
| **RTC-WP1**：核心契约与族运行时 | `nuttx/include/nuttx/typed/types.h`、`rtc.h`、`backend/rtc.h`、`backend/rtc_storage.h`；`nuttx/drivers/typed/rtc/{rtc.c,family.cmake,CSConfig.cs,Kconfig}`；`nuttx/drivers/typed/{CSConfig.cs,Kconfig}`；`nuttx/drivers/typed/tests/{test_rtc_family.c,CMakeLists.txt}` | 无 | Host Clang `-Wall -Wextra -Werror -fsanitize=address` 全绿；`sizeof` / `_Static_assert` 全命中；0 裸 `void*`、0 静态池、0 孤儿宏 |
| **RTC-WP2**：Host 族包与 STM32H7 驱动 | `nuttx/tools/CSConfig/Hosts/NuttX/Families/RtcFamily.cs`；`nuttx/tools/CSConfig/Tests/{RtcFamilyChecks.cs,BlockFamilyChecks.cs}`；`modules/ST/soc/stm32/h7/{CSConfig.cs,devicetree/STM32H7/Resources.cs,devicetree/STM32H7/STM32H7.cs,host/Stm32H7BaseRoutes.cs,host/Rtc.cs,native/include/stm32h7_rtc.h,native/chip/stm32h7xx_hal_conf.h,native/chip/CMakeLists.txt,native/chip/typed/stm32h7_rtc.c}` | WP1 | `dotnet test` + `check_architecture_boundaries.py` 全绿；`boot.c`/`dtb_decode.c`/`NuttXFamilyRegistry.cs` 0 行改动；`stm32h7_rtc.c` 100% HAL/LL 零裸寄存器写 |
| **RTC-WP3**：双板接入、NSH 测试、文档与板级实证 | `modules/ICS/boards/{ics-stm32h743xi,ics-stm32h723zg}/devicetree/board.cs`；`apps/testing/typed_rtc_test/{CMakeLists.txt,CSConfig.cs,Kconfig,typed_rtc_test_main.c}`；同步 `nuttx/Documentation/design/typed-driver-framework/API-INDEX.md` | WP2 | H743 与 H723 固件 + DTB 零警告编过；`python nuttx/tools/check_typed_doc_symbols.py` 0 错；`.su` 栈审全部 `< 1024 B`；实板 `rtc_test` 与软复位保时全通；通过独立 Gate B 设计评审委员会 **`>= 9.5/10 APPROVE`** |
