# 强类型硬件真随机数外设族（`OS_FAMILY_RNG`）与 STM32H7 TRNG 设计规范

> **文档状态**：**Gate A Design Specification v2（Gate A Round 1 双独立评审全量闭环版）**  
> **对齐基线**：[PRODUCT-ARCHITECTURE.md](../PRODUCT-ARCHITECTURE.md)、[v2-requirements.md](../v2-requirements.md)（DEC-1..17）、[nuttx/AGENTS.md](../../../../AGENTS.md)、[designs/crc.md](crc.md)（无状态/共享多会话同步加速族黄金样板）、[designs/rtc.md](rtc.md)（OS 桥接策略正交分离参考）  
> **锁定框架标识**：**`OS_FAMILY_RNG = 24u`**（`nuttx/include/nuttx/typed/types.h` 紧接 `OS_FAMILY_CRC = 23u`）、**`OS_DOMAIN_RNG = 23u`**（紧接 `OS_DOMAIN_INPUT = 22u`）、启动层级 **`OS_INIT_LEVEL_BUS = 30u`**、卸载秩 **`TeardownOrder = 51`**（位于 `crc = 50` 与 `wdt = 52` 之间）、**`IsSessionParked = true`**（零活跃会话时彻底门控关闭外设与 AHB2 时钟，零待机功耗）  
> **核心原则**：**共享多会话动态元数据（控制面 `open` 调 `os_typed_zalloc`，热路径 0 堆分配）· PI 互斥锁 `hw_lock` + 256 B 抢占分片 + 有限 `deadline` + 跨任务 `os_rng_abort()` + 锁外排空 `os_rng_close()` · 失败全量强制防优化清零（Zeroize，杜绝半填充弱熵与 `.bss`/栈残留泄露）· 100% 实仓核实 STM32H743（RM0433 经典 TRNG）与 STM32H723（RM0468 `RNG_VER_3_2` NIST SP800-90B 调理 TRNG）硅片及 ST HAL 8 项缺陷/陷阱封堵 · 100% ST 官方 `HAL_RNG_*`（零裸寄存器写，物理剔除缺陷 `stm32h7xx_hal_rng_ex.c`）· 零 `void*` 跨 ISA 中立 API · 零 `boot.c`/`dtb_decode.c`/`NuttXFamilyRegistry.cs`/上游 NuttX 改动**。

---

## 0. Gate A Round 1 评审问题闭环矩阵

本版（v2）100% 闭环两位独立资深架构师（Auditor #1 `8.7/10` + Auditor #2 `9.0/10`）在 Gate A Round 1 提出的全部 P0/P1/P2/P3 审查意见：

| 评审编号 | 严重度 | 根因摘要 | v2 精确闭环方案 | 落位章节 |
|---|---|---|---|---|
| **A1-P0-1 / A2-P1-1** | P0 / P1 | `AlsoSupport = [Rng.Support()]` + `RngSource = null` 在 `FirmwareFingerprintEmitter` 与 `ValidateDerivedDevices` 中未透传 `AlsoSupport`，导致固件指纹与 `g_stm32h7_clock_config.rng_source` 失同步且衍生板未校验主板实际 RNG 时钟 | ① 在 `IClockPlan`（`PlatformContracts.cs`）新增默认重载 `BuildFirmwareObject(firmwareDevices, alsoSupport)`（零架构边界违规）；② `FirmwareFingerprintEmitter.cs:251` 透传 `mainPlatform.Firmware.AlsoSupport`；③ `Stm32H7Chip.cs` → `Stm32H7ClockPlan.Host.cs`（`BuildFirmwareObjectAndApply` & `ValidateDerivedDevices`）全链路透传 `AlsoSupport`，在 `Stm32H7FirmwareClockContext` 新增 `EffectiveRngSource` 并由 `Rng.ValidateFirmwareClock()` 覆写校验；④ WP2 纳入上述两文件并在 `RngFamilyChecks.cs` 增指纹恒等 Gate 1 测试 | §3.2、§6.2、§6.3、§7.1、§7.2 |
| **A1-P1-1 / A2-P1-3** | P1 | `OS_DEADLINE_IMMEDIATE` 先查 `DRDY` 会将硬件时钟/种子故障掩盖为 `OS_BUSY`，或误入阻塞的 `DeInit+Init`；HAL 超时路径未先判有限 `deadline` 到期 | 在 §2.3 与 §4.3 同步锁定每字严格顺序：① 检 `CEIS`/`CECS`（`clock_errors++` → `OS_IO_ERROR + CLOCK_ERROR`）；② 检 `SEIS`/`SECS`（`seed_errors++`；`IMMEDIATE` 下仅当 `SECS == 0` 非阻塞清 `SEIS`，否则立返 `OS_IO_ERROR + SEED_ERROR` 绝不阻塞恢复；有限/无限期下先查超期再有界 `DeInit+Init` 最多 3 次）；③ 检 `IMMEDIATE` + `DRDY == RESET` → `OS_BUSY`、有限期超期 → `OS_TIMEOUT`；④ `HAL_TIMEOUT` 先查有限期超期再递增停滞看门狗 | §2.3、§4.3、§7.1 |
| **A2-P1-2** | P1 | 漏堵 4 项实仓 ST `HAL_RNG` 陷阱：`HAL_RNG_Init` 失败未先检实时标志 / 成功未复检、`HAL_RNG_DeInit != HAL_OK` 残留开启与错误态、`HAL_RNG_ERROR_SEED \| HAL_RNG_ERROR_RECOVERSEED` 未入恢复路径、`hrng.RandomNumber` `.bss` 残留明文随机字 | 扩展 §4.2 审计表为 H1..H8 并在 §4.3 全量落实：① `HAL_RNG_Init != HAL_OK` 先读 live `CEI/CECS/SEI/SECS` 再 `DeInit`，成功亦复检清零；② `HAL_RNG_DeInit != HAL_OK` 必补 `__HAL_RNG_DISABLE` + `__HAL_RNG_RESET_HANDLE_STATE` 后再关时钟；③ 识别 `HAL_RNG_ERROR_SEED \| HAL_RNG_ERROR_RECOVERSEED`（`#if defined(RNG_CR_CONDRST)`）进入有界 `DeInit+Init`；④ 在 `generate()` 每字、`probe_silicon()`（含栈上 `w0`/`w1`）及 `session_close()` 显式防优化清零 `st->hrng.RandomNumber` | §4.2、§4.3 |
| **A1-P1-2** | P1 | `rng.h` 与 §2.4 对失败清零时机、`up_interrupt_context()` 顺序及出参清零未完全统一 | 统一契约：`os_rng_fill()` 最先检 `up_interrupt_context()`（`OS_INVALID_CONTEXT` 绝不触碰 `buf`），之后任何非 `OS_OK` 返回在 `buf != NULL && len > 0u` 时无条件 `rng_zeroize(buf, len)`；`read_u32/u64` 入口非空先 `*out = 0u`，先检 `up_interrupt_context()` 再检 `out == NULL`，返回前恒清零栈上 `raw`；强制 `open*`/`get_info`/`get_state` 入口清零 `*out` | §1.1、§2.2、§2.4、§7.1 |
| **A1-P1-3 / A2-P2-2** | P1 / P2 | WP3 启用双板 `rng0` 后会触发既有回归基线 `BootArtifactsChecks.cs` 与 `OspiFlashChecks.cs` 断言变更 | 将 `BootArtifactsChecks.cs`（`38 -> 39`、`g_os_drv_priv_stm32h7_rng_driver[1u]`、精确 DTB 字节数与池/arena 余量）与 `OspiFlashChecks.cs`（`38u -> 39u`）纳入 WP3 文件清单与验收门禁 | §7.1、§7.2 |
| **A1-P2-1..3 / A2-P2-1** | P2 | `backend/rng.h` 缺 `typedef struct os_rng_dev os_rng_dev;`；§2.3 缺完整 `struct os_rng_dev` 与 Host 回退宏；§2.4 缺 `hw_lock` 遥测与 `os_typed_norm_res` 规范；时钟校验缺集中入口、有理数向上取整及 `Hsi48` 的 `16 * HclkHz >= 48 MHz` 检查；`Rng.Validate()` 缺 `PeriphClk*`/`BoundClock` 校验 | ① §2.3 补 `typedef struct os_rng_dev os_rng_dev;` 与完整 `backend/rng_storage.h`（含 `#ifndef CONFIG_OS_RNG_SLICE_BYTES` Host 回退与 `struct os_rng_dev`）；② §2.4 明示 `hw_lock` 失败按 `timeout_count`/`error_count` 记账（`OS_BUSY` 不计）与 `os_typed_norm_res(res, OS_DOMAIN_RNG)` 包装；③ `Stm32H7ClockPlan.ValidateCommon()` 在 `CpuDivider`/`AhbDivider` 之后集中调 `ValidateRngClockConstraints()`（`Enum.IsDefined`、`(VcoHz + div - 1UL) / div <= MaxRngKernelHz`、`16UL * HclkHz >= Hsi48Hz`）；④ `Rng.Validate()` 补齐 `PeriphClkVal`/`PeriphClkMacro` 与 `BoundClock` 校验 | §2.3、§2.4、§3.2、§6.2、§7.1 |
| **A1-P3-1 / A2-P3-1..2** | P3 | 编入未使用的 `stm32h7xx_hal_rng_ex.c` 留有误链缺陷 API 风险；`Kconfig`/`CSConfig.cs` 缺 4 字节对齐提示；`rng.h` 注释泄露内部 `hw_lock`/`CONFIG_OS_RNG_SLICE_BYTES`；`stm32h7_clock_common.c` 与 `stm32h7_start.c` 缺 fail-closed 守卫 | ① `native/chip/CMakeLists.txt` 剔除 `stm32h7xx_hal_rng_ex.c`（物理阻断链接缺陷 `HAL_RNGEx_RecoverSeedError`）；② `CSConfig.cs`/`Kconfig` 帮文档加 `"Must be a multiple of 4 bytes"`；③ 中性化 `rng.h` `slice_bytes` 注释；④ `stm32h7_clock_common.c` 加 `if (!use_pll1)` + `default:`，`stm32h7_start.c` 加 `NONE -> 0u` 及 `HSI48RDY`/`LSERDY`/`LSIRDY` 就绪检查 | §2.2、§3.2、§4.3、§7.2 |

---

## 1. 产品定位、正交边界与跨 SoC 可移植性

### 1.1 职责边界与铁律落位

`OS_FAMILY_RNG` 专注**硬件真随机数发生器（TRNG）及硬件 NIST/FIPS 调理随机数发生器（HRBG）**的强类型同步字节流提取，面向 TLS/DTLS 会话密钥、AES/ChaCha20 IV 与 Nonce、ECDSA/Ed25519 临时标量、工业总线抗重放挑战值（Challenge-Response）及 UUIDv4 生成等密码学与安全场景。

| 关注点 | 归属决策 | 架构理由 |
|---|---|---|
| **硬件熵源字节流提取（`os_rng_fill` / `read_u32` / `read_u64`）、抢占分片、种子/时钟健康监测与有界自愈、空载时钟停泊** | **属于 `OS_FAMILY_RNG = 24u`** | 覆盖所有 MCU 片上 TRNG 与片外安全熵芯片的最小正交语义核；调用方与芯片硬件完全解耦。 |
| **软件 CSPRNG 扩展（ChaCha20 / CTR_DRBG / Hash_DRBG）或非密码学 `rand()`** | **不属于**（应用 / 密码库层） | 由 mbedTLS / 应用层调用 `os_rng_fill()` 获取 256-bit 真熵种子后自行扩展，不污染内核驱动框架。 |
| **DMA 自动后台搬运** | **不属于** | STM32H7 RNG 为 4 字（16 B）FIFO 同步输出引擎（~1.8–4.8 MB/s），CPU 按 256 B 分片轮询仅占 ~50–140 µs；强上 DMA 反增通道争用与 D-Cache/Bounce 复杂度。 |
| **POSIX `/dev/random`、`/dev/urandom` 字符设备桥接** | **Phase 1 不提供**（严格遵循总纲 §5.10 与 §6） | 实仓核实 `nuttx/tools/CSConfig/Convert/product-scope.json:997-1003` 已显式剔除上游 `ARCH_HAVE_RNG`/`DEV_RANDOM`/`DEV_URANDOM_ARCH`，且总纲 §5.10/§6 禁止新增字符设备与未经批准的上游接缝。若未来需要为内核 `CRYPTO_RANDOM_POOL` 喂熵，可参照 [designs/rtc.md](rtc.md) 的 `Chosen.Policies` 正交范式，以独立策略（如 `PosixEntropy.SeedFrom("rng0")` + `PostBootFunction`）零侵入扩展，**绝不污染硬件 `Rng` 节点与 `<nuttx/typed/rng.h>`**。同时在 `rng/family.cmake` 中构建期拦截 `CONFIG_OS_RNG` 与遗留 `CONFIG_DEV_RANDOM`/`CONFIG_DEV_URANDOM_ARCH` 共存。 |

| 工程铁律 | 本设计落位 |
|---|---|
| **第一性原理 & 1 行板级声明** | `board.cs` 仅需 **1 行** `new Rng("rng0", H743.RNG)` + `Alias.Optional("rng", "rng0")`；0 GPIO、0 IRQ、0 DMA；`Stm32H7ClockPlan.RngSource` 为可空 `RngClockSource?`（省略时只要固件通过 `Devices` 或 `Firmware.AlsoSupport` 收录了 `Rng`，Host 与 `FirmwareFingerprintEmitter` 全链路统一解析为 `Hsi48` 48 MHz；未收录 `Rng` 的板子解析为 `None`，零额外功耗）。 |
| **零防呆标志 & 零 `void*` & 密码学清零** | 字节缓冲统一 `uint8_t *buf, size_t len`；无须手工清零的 `_reserved` 字段；`os_rng_fill()` 最先检查 `up_interrupt_context()`（ISR 绝不触碰 `buf`），此后的任何非 `OS_OK` 返回只要 `buf != NULL && len > 0u` 均无条件执行**抗编译器消除的强制清零（`rng_zeroize`）**并回滚统计，杜绝半填充或陈旧缓冲被上层误作密钥；`os_rng_read_u32/u64` 入口非空置 `*out = 0u` 且恒清零栈上临时字节；`open*`/`get_info`/`get_state` 入口统一清零 `*out`。 |
| **绝对正交 & 平台零侵入** | 公开头与后端头零厂商/ISA 概念与 `#ifdef`；`boot.c`、`dtb_decode.c`、`NuttXFamilyRegistry.cs` 与上游 NuttX 核心 **0 行改动**；`RngFamily` 由 `NuttXFamilyRegistry` 反射自动发现。 |
| **优先官方 HAL，零裸寄存器** | `stm32h7_rng.c` **100% 调用 ST 官方 `HAL_RNG_Init` / `HAL_RNG_DeInit` / `HAL_RNG_GenerateRandomNumber` / `HAL_RNG_GetError` / `__HAL_RNG_*`** 与 `os_device_clock_enable/disable`（经 `stm32h7_rcc` 门控 `LL_AHB2_GRP1_PERIPH_RNG`）；同时显式封堵实仓 ST HAL 源码中查出的 **8 项真实缺陷/陷阱（H1..H8，§4.2）**，并在 `CMakeLists.txt` 中彻底剔除缺陷文件 `stm32h7xx_hal_rng_ex.c`。 |
| **资源树 & CSConfig 优先** | ① 唯一软件调优参数 `CONFIG_OS_RNG_SLICE_BYTES`（默认 `256`，范围 `16..4096`，help 明示 `"Must be a multiple of 4 bytes"`）声明于 `nuttx/drivers/typed/rng/{CSConfig.cs,Kconfig}`，零孤儿 `OS_CFG_*` 宏；② 零 `static g_*[MAX_N]` 数组（族层 `os_typed_registry` + CSConfig 精确生成 `g_os_rng_devs[EXACT_N]`，底层 `OS_DRIVER_WITH_PRIV`）；③ 无限多会话（控制面 `open` 调 `os_typed_zalloc`，热路径 0 堆分配）。 |

### 1.2 跨 SoC 映射矩阵

| 抽象能力 (`os_rng_caps`) | STM32H743 (RM0433) | STM32H723 (RM0468 `RNG_VER_3_2`) | NXP i.MX RT (`TRNG` / `CAAM`) | ESP32 / RISC-V / Host Mock |
|---|---|---|---|---|
| `OS_RNG_CAP_TRNG` | **是**（模拟环形振荡器熵源） | **是**（三路模拟熵源） | 是 | 视硬件 / Host 可配置 |
| `OS_RNG_CAP_HEALTH_MONITOR` | **是**（`SECS`/`SEIS` 连续自检） | **是**（`SECS`/`SEIS` + `HTCR` 实时健康测试） | 是（统计健康测试） | 视硬件 / Host 可配置 |
| `OS_RNG_CAP_CLOCK_MONITOR` | **是**（`CED=0` / `CECS`/`CEIS`） | **是**（`CED=0` / `CECS`/`CEIS`） | 按型号报告 | 视硬件 / Host 可配置 |
| `OS_RNG_CAP_FIPS_CONDITIONED` | **否**（经典未调理 TRNG） | **是**（`CONDRST` + `HTCR=0x00007274` NIST SP800-90B 调理） | 是（硬件 DRBG） | 视硬件 / Host 可配置 |
| 原生输出字宽 `word_bytes` | `4` B（32-bit `RNG->DR`） | `4` B（32-bit `RNG->DR`，4 字 FIFO） | `4` B | `4` 或 `8` B（`1..16`） |

---

## 2. 公开 C API、后端契约与并发不变量

### 2.1 框架枚举扩充（`nuttx/include/nuttx/typed/types.h`）

实仓核实当前 `nuttx/include/nuttx/typed/types.h` 末尾槽位为 `OS_DOMAIN_INPUT = 22u`（第 66 行）与 `OS_FAMILY_CRC = 23u`（第 104 行），本族严格顺序追加：

```c
/* os_error_domain */
  OS_DOMAIN_RNG      = 23u

/* os_family_kind */
  OS_FAMILY_RNG      = 24u
```

### 2.2 公开应用头文件（`nuttx/include/nuttx/typed/rng.h`）

```c
#ifndef __INCLUDE_NUTTX_TYPED_RNG_H
#define __INCLUDE_NUTTX_TYPED_RNG_H

#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_device_desc;

typedef struct os_rng
{
  uint32_t v; /* (generation << 16) | session_id */
} os_rng;

_Static_assert(sizeof(os_rng) == 4u, "os_rng handle must be 4 bytes");
#define OS_RNG_INVALID ((os_rng){ 0u })

typedef struct os_rng_alias
{
  const char *name;
  bool        optional;
} os_rng_alias;

typedef enum os_rng_caps
{
  OS_RNG_CAP_NONE             = 0u,
  OS_RNG_CAP_TRNG             = 1u << 0, /* True physical entropy noise source */
  OS_RNG_CAP_HEALTH_MONITOR   = 1u << 1, /* Continuous hardware seed/health monitoring */
  OS_RNG_CAP_CLOCK_MONITOR    = 1u << 2, /* Hardware kernel-clock ratio/fault detection */
  OS_RNG_CAP_FIPS_CONDITIONED = 1u << 3  /* Hardware NIST SP800-90B / FIPS conditioning */
} os_rng_caps;

typedef enum os_rng_error_detail
{
  OS_RNG_ERR_NONE         = 0u,
  OS_RNG_ERR_SEED_ERROR   = 1u, /* Entropy noise / health fault not recovered */
  OS_RNG_ERR_CLOCK_ERROR  = 2u, /* Kernel clock missing, stopped, or below monitor ratio */
  OS_RNG_ERR_HW_FAULT     = 3u, /* Startup/runtime repetition fault or peripheral hang */
  OS_RNG_ERR_RECOVER_FAIL = 4u  /* Hardware seed-error recovery sequence failed */
} os_rng_error_detail;

static inline os_rng_error_detail os_rng_result_detail(os_result res)
{
  return res.domain == OS_DOMAIN_RNG
           ? (os_rng_error_detail)res.detail
           : OS_RNG_ERR_NONE;
}

typedef struct os_rng_info
{
  uint32_t caps;        /* Bitmask of os_rng_caps */
  uint32_t clock_hz;    /* Hardware RNG kernel clock in Hz (0 if host mock / unknown) */
  uint32_t word_bytes;  /* Native hardware output word width in bytes (e.g. 4) */
  uint32_t slice_bytes; /* Max bytes extracted per preemption slice (4-byte multiple) */
} os_rng_info;

_Static_assert(sizeof(os_rng_info) == 16u, "os_rng_info must be 16 bytes");

typedef struct os_rng_state
{
  uint64_t total_bytes;       /* Cumulative random bytes committed on OS_OK */
  uint64_t op_count;          /* Cumulative successful non-empty fill operations */
  uint64_t slice_count;       /* Cumulative backend generate() slice invocations */
  uint32_t open_sessions;     /* Active open sessions */
  uint32_t seed_error_count;  /* Cumulative seed/health errors seen (incl. recovered) */
  uint32_t clock_error_count; /* Cumulative clock monitor errors seen */
  uint32_t error_count;       /* Cumulative failed operations (HW/seed/clock fault) */
  uint32_t cancel_count;      /* Cumulative OS_CANCELLED operations */
  uint32_t timeout_count;     /* Cumulative OS_TIMEOUT operations */
} os_rng_state;

_Static_assert(sizeof(os_rng_state) == 48u, "os_rng_state must be 48 bytes");

/* Shared multi-session lifecycle (thread-only except os_rng_abort).
 * On entry, open* sets *out = OS_RNG_INVALID (if non-NULL), and get_info /
 * get_state zero *out (if non-NULL) before returning any error.
 */
os_result os_rng_open(const os_rng_alias *alias, os_rng *out);
os_result os_rng_open_path(const char *path, os_rng *out);
os_result os_rng_open_device(const struct os_device_desc *dev, os_rng *out);
os_result os_rng_close(os_rng rng, os_deadline deadline);
os_result os_rng_abort(os_rng rng);
os_result os_rng_get_info(os_rng rng, os_rng_info *out);
os_result os_rng_get_state(os_rng rng, os_rng_state *out);

/* Preemption-sliced cryptographic entropy extraction (thread-only).
 * Context check runs FIRST: ISR calls return OS_INVALID_CONTEXT without
 * touching buf. For any subsequent non-OS_OK return when buf != NULL and
 * len > 0, the entire buf[0..len-1] is unconditionally securely zeroized
 * before returning.
 */
os_result os_rng_fill(os_rng rng,
                      uint8_t *buf,
                      size_t len,
                      os_deadline deadline);

/* Convenience word extraction (thread-only).
 * Sets *out = 0 on entry if non-NULL, checks thread context before validating
 * out != NULL, and always zeroizes internal stack temporaries before returning.
 */
os_result os_rng_read_u32(os_rng rng,
                          uint32_t *out,
                          os_deadline deadline);
os_result os_rng_read_u64(os_rng rng,
                          uint64_t *out,
                          os_deadline deadline);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_RNG_H */
```

### 2.3 后端侵入式契约与存储头（`backend/rng.h` & `backend/rng_storage.h`）

```c
/* nuttx/include/nuttx/typed/backend/rng.h */
#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_RNG_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_RNG_H

#include <nuttx/typed/platform.h>
#include <nuttx/typed/rng.h>
#include <nuttx/typed/types.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct os_rng_dev     os_rng_dev;
typedef struct os_rng_backend os_rng_backend;

typedef struct os_rng_family_config_t
{
  uint32_t flags; /* Reserved (0); satisfies ISO C11 non-empty struct */
} os_rng_family_config_t;

typedef struct os_rng_slice_diag
{
  uint32_t seed_errors;  /* Seed/health errors seen during slice (recovered or fatal) */
  uint32_t clock_errors; /* Clock errors seen during slice */
} os_rng_slice_diag;

typedef struct os_rng_backend_ops
{
  /* Optional; thread context serialized under lifecycle_lock (open_count 0->1 / 1->0).
   * Backends with IsSessionParked=true enable peripheral clock & RNG core in
   * session_open and DeInit + gate off peripheral clock in session_close.
   */
  os_result (*session_open)(os_rng_backend *backend);
  void      (*session_close)(os_rng_backend *backend);

  /* Required; thread context serialized under hw_lock (PI mutex):
   * Fill buf[0..len-1] (0 < len <= slice_bytes) with hardware entropy bytes.
   * Per-word fault-first & deadline ordering contract:
   *   1. Check clock fault (CEIS/CECS) FIRST -> diag->clock_errors++ and
   *      return OS_IO_ERROR + OS_RNG_ERR_CLOCK_ERROR (never masked as OS_BUSY).
   *   2. Check seed/health fault (SEIS/SECS) SECOND -> diag->seed_errors++:
   *      - Under OS_DEADLINE_IMMEDIATE (0): MUST NOT perform blocking recovery;
   *        clear latched SEIS non-blockingly only if current SECS == 0, else
   *        return OS_IO_ERROR + OS_RNG_ERR_SEED_ERROR immediately.
   *      - Under finite/infinite deadline: check finite deadline expiry first,
   *        then run bounded DeInit+Init recovery (max 3 retries).
   *   3. Check OS_DEADLINE_IMMEDIATE + DRDY == RESET -> OS_BUSY; or finite
   *      deadline expired -> OS_TIMEOUT.
   *   4. On HAL/HW wait timeout: check finite deadline expiry BEFORE advancing
   *      the bounded internal stall watchdog (never infinite spin under
   *      OS_DEADLINE_INFINITE -> OS_IO_ERROR + OS_RNG_ERR_HW_FAULT).
   * Populate *diag (if non-NULL) with transient or fatal seed/clock error counts.
   */
  os_result (*generate)(os_rng_backend *backend,
                        uint8_t *buf,
                        size_t len,
                        os_deadline deadline,
                        os_rng_slice_diag *diag);
} os_rng_backend_ops;

struct os_rng_backend
{
  const os_rng_backend_ops *ops;
  os_rng_info               info;  /* Core overwrites slice_bytes; validates caps & word_bytes */
  struct os_rng_dev        *owner; /* Bound by os_rng_register_device() */
};

os_result os_rng_register_device(const os_device_desc *dev,
                                 os_rng_backend *backend);
void      os_rng_family_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_RNG_H */
```

存储头（`nuttx/include/nuttx/typed/backend/rng_storage.h`）完整定义与 Host 回退宏：

```c
/* nuttx/include/nuttx/typed/backend/rng_storage.h */
#ifndef __INCLUDE_NUTTX_TYPED_BACKEND_RNG_STORAGE_H
#define __INCLUDE_NUTTX_TYPED_BACKEND_RNG_STORAGE_H

#ifndef OS_TYPED_ALLOW_STORAGE_HEADERS
#  error "<nuttx/typed/backend/rng_storage.h> may only be included by generated firmware code or the kernel rng family runtime."
#endif

#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#include <nuttx/typed/backend/rng.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifndef CONFIG_OS_RNG_SLICE_BYTES
#  define CONFIG_OS_RNG_SLICE_BYTES 256u
#endif

_Static_assert((CONFIG_OS_RNG_SLICE_BYTES >= 16u) &&
                 (CONFIG_OS_RNG_SLICE_BYTES <= 4096u),
               "CONFIG_OS_RNG_SLICE_BYTES must be in [16..4096]");
_Static_assert((CONFIG_OS_RNG_SLICE_BYTES % 4u) == 0u,
               "CONFIG_OS_RNG_SLICE_BYTES must be a multiple of 4 bytes");

#ifdef __cplusplus
extern "C" {
#endif

struct os_rng_session;

struct os_rng_dev
{
  const os_device_desc   *dev;
  os_rng_backend         *hw;
  struct os_rng_session  *sessions_head;
  os_rng_family_config_t  config;
  os_rng_info             info;

  /* Cumulative runtime telemetry (guarded by priv->lock) */
  uint64_t                total_bytes;
  uint64_t                op_count;
  uint64_t                slice_count;
  uint32_t                seed_error_count;
  uint32_t                clock_error_count;
  uint32_t                error_count;
  uint32_t                cancel_count;
  uint32_t                timeout_count;

  uint16_t                open_count;
  bool                    initialized;
  bool                    registered;

  _Alignas(uint64_t) uint64_t sync_storage[24];
};

_Static_assert(sizeof(((struct os_rng_dev *)0)->sync_storage) ==
                 24u * sizeof(uint64_t),
               "os_rng_dev.sync_storage must be 192 bytes");
_Static_assert((offsetof(struct os_rng_dev, sync_storage) %
                _Alignof(uint64_t)) == 0u,
               "os_rng_dev.sync_storage must be 8-byte aligned");

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_BACKEND_RNG_STORAGE_H */
```

- **`os_rng_register_device()` Fail-Closed 校验**：
  1. 拒 `dev == NULL || dev->runtime == NULL || dev->family_config == NULL || dev->family != OS_FAMILY_RNG || backend == NULL || backend->ops == NULL || backend->ops->generate == NULL`（`OS_INVALID_ARGUMENT`）；
  2. 拒 `fcfg->flags != 0u || (backend->info.caps & ~RNG_KNOWN_CAPS_MASK) != 0u || backend->info.word_bytes == 0u || backend->info.word_bytes > 16u`（`OS_CONFIG_CONFLICT`，`RNG_KNOWN_CAPS_MASK = TRNG | HEALTH_MONITOR | CLOCK_MONITOR | FIPS_CONDITIONED`）；
  3. 拒 `backend->owner != NULL && backend->owner != d` 及 `d->initialized && d->open_count > 0u`（`OS_BUSY`）；
  4. 初始化 `priv->lock`、`priv->lifecycle_lock`、`priv->hw_lock`，设置 `d->info = backend->info; d->info.slice_bytes = CONFIG_OS_RNG_SLICE_BYTES; backend->info.slice_bytes = d->info.slice_bytes; backend->owner = d;`，挂入 `os_typed_reg_add(&g_rng_registry, &priv->reg_node)`（任一步失败确定性回滚锁与 `owner`）。
- **`os_rng_family_reset()` 清理序**（严格镜像 `crc.c:319-376`）：`os_typed_reg_reset(&g_rng_registry)` 并清零 `g_rng_next_session_id/gen`；逐设备在 `priv->lock` 下摘除 `sessions_head`、记录 `was_open = (d->open_count > 0u)`、置 `initialized = false / open_count = 0`，锁外按需调 `hw->ops->session_close(d->hw)`、逐个 `os_typed_free(s)`、清 `d->hw->owner = NULL`、销毁 `hw_lock` 与 `lifecycle_lock` 并清 `registered = false`。
- **`rng.c` 附加尺寸断言**：`sizeof(rng_sync_priv) <= sizeof(sync_storage)`、`_Alignof(rng_sync_priv) <= _Alignof(uint64_t)` 以及 `sizeof(struct os_rng_dev) == 272u`（32-bit）/ `288u`（64-bit）断言。

### 2.4 运行期并发、锁序、取消排空与安全清零不变量

1. **单调锁层次（零死锁，严格对齐 `crc.c` / `gfx2d.c`）**：
   ```text
   lifecycle_lock (os_typed_pi_lock)
     < hw_lock (os_typed_pi_lock)
       < g_rng_registry.lock (spinlock_t)
         < priv->lock (spinlock_t)
   ```
   - `os_rng_abort`、`os_rng_get_info`、`os_rng_get_state`、`acquire_session_op` 及 `os_rng_close` Phase 1 均只持 `g_rng_registry.lock < priv->lock`，绝不触碰 `lifecycle_lock` 或 `hw_lock`。
   - **入口出参强制清零纪律（`open*` / `get_info` / `get_state`）**：
     - `os_rng_open` / `os_rng_open_path` / `os_rng_open_device`：入口先判 `if (out != NULL) { *out = OS_RNG_INVALID; }`，保证任何失败路径（含 `OS_INVALID_ARGUMENT`、`OS_INVALID_CONTEXT`、`OS_NOT_FOUND`、后端 `session_open` 失败）均不遗留未初始化句柄；
     - `os_rng_get_info` / `os_rng_get_state`：入口先判 `if (out != NULL) { memset(out, 0, sizeof(*out)); }`，再校验 `out == NULL` 与 `up_interrupt_context()`（严格对齐 `crc.c:912-975`）。
   - **后端返回值域规范化**：凡调用后端 `d->hw->ops->session_open(d->hw)` 与 `d->hw->ops->generate(...)` 的返回结果，一律经 **`os_typed_norm_res(res, OS_DOMAIN_RNG)`** 包装，确保错误域与 detail 严格合法（完全对齐 `crc.c:549,1330`）。
   - **`os_rng_close(rng, deadline)` 三阶段协议**（100% 对齐 `crc.c:699-894`）：
     - *Phase 1*（`g_rng_registry.lock < priv->lock`）：验 `sess->open`（否则 `OS_NOT_FOUND`）与 `!sess->close_in_progress`（否则 `OS_BUSY`）；置 `sess->close_in_progress = true; sess->closing = true; sess->abort_seq++;`；若 `sess->active_ops > 0u`，挂载栈上 `rng_close_waiter cw`（含 `sem` + `poster_claiming` 防 UAF 围栏），随后释放两把自旋锁；
     - *Phase 2*（**完全在 `lifecycle_lock` 之外**）：以 `os_typed_sem_wait_deadline(&cw.sem, deadline, OS_DOMAIN_RNG)` 排空 `active_ops`（兄弟会话 `open`/`fill` 零阻塞）；若排空超时且 `still_busy`，**保留 `sess->closing = true`** 并复位 `sess->close_in_progress = false` 返回 `OS_TIMEOUT`（重调 `os_rng_close` 可无缝续排）；
     - *Phase 3*：持 `lifecycle_lock`（超时则复位 `close_in_progress = false` 返回错误），在 `g_rng_registry.lock < priv->lock` 下摘链并递减 `d->open_count`，锁外 `os_typed_free(sess)`；当 `open_count == 0u` 时调用 `hw->ops->session_close(d->hw)` 关停硬件与时钟，最后释放 `lifecycle_lock`。
2. **每片截止期、`OS_DEADLINE_IMMEDIATE`、取消双检与统一安全清零**：
   - **`os_rng_fill()` 入口校验顺序与无条件清零合同**：
     1. **最先**检查 `up_interrupt_context()` → 立返 `OS_INVALID_CONTEXT`，**绝不触碰 `buf`**；
     2. 检查 `len > 0u && buf == NULL` → 返 `OS_INVALID_ARGUMENT`；
     3. 后续**任何**非 `OS_OK` 返回路径（包括 `acquire_session_op()` 返 `OS_NOT_FOUND`/`OS_CANCELLED`、锁获取失败、分片中途故障/超时/取消/忙），只要 `buf != NULL && len > 0u`，**无条件**调用 `rng_zeroize(buf, len)`（通过 `volatile uint8_t *` 写入 `0`，防 `-O2`/`-Os` 死存储消除）后再返回；
     4. `acquire_session_op()` 通过后（保证非法/已关闭句柄即使 `len == 0u` 亦返回 `OS_NOT_FOUND`），若 `len == 0u` 则短路释放 `active_ops` 并返回 `OS_OK`。
   - **每片循环**（片长 `min(len - off, d->info.slice_bytes)`，默认 `256 B` ≈ 53–140 µs @ 48 MHz）：
     1. *取消预检*（`priv->lock`）：`!d->initialized || sess->closing || sess->abort_seq != start_abort_seq` → 饱和递增 `cancel_count`，置 `res = OS_CANCELLED` 并退出循环；
     2. *有限截止期检查*（含 slice 0）：`deadline != 0 && deadline != UINT64_MAX && os_typed_now_ns() >= deadline` → 饱和递增 `timeout_count`，置 `res = OS_TIMEOUT` 并退出循环；
     3. *获取 `hw_lock` 及其失败遥测*：`res = os_typed_pi_lock_acquire(&priv->hw_lock, deadline, OS_DOMAIN_RNG)`；若 `res.code != OS_OK`：
        - `res.code == OS_TIMEOUT` → 在 `priv->lock` 下饱和递增 `d->timeout_count`；
        - `res.code == OS_BUSY`（如 `OS_DEADLINE_IMMEDIATE` 遇锁争用）→ **不递增** `error_count` 或 `timeout_count`；
        - 其他非 `OS_OK` 错误 → 在 `priv->lock` 下饱和递增 `d->error_count`；
        随后立即退出循环（并触发 `rng_zeroize(buf, len)`）；
     4. *持 `hw_lock` 后取消复检*（`priv->lock`）：等待期间若被 `abort`/`close` 标记，立即释放 `hw_lock`、递增 `cancel_count` 并置 `res = OS_CANCELLED`；
     5. *后端熵抽取*：清零 `os_rng_slice_diag diag = { 0u, 0u }`，调 `res = os_typed_norm_res(d->hw->ops->generate(d->hw, buf + off, slice_len, deadline, &diag), OS_DOMAIN_RNG)`，立即释放 `hw_lock`；
     6. *遥测记账*（`priv->lock`）：`d->slice_count++`；若 `diag.seed_errors > 0` 饱和累加至 `d->seed_error_count`（若 `diag.seed_errors == 0` 但返回错误细节为 `SEED_ERROR`/`RECOVER_FAIL` 则兜底 `+1`）；若 `diag.clock_errors > 0` 饱和累加至 `d->clock_error_count`（若 `diag.clock_errors == 0` 但细节为 `CLOCK_ERROR` 则兜底 `+1`）；非 `OS_OK` 时按错误码分别饱和递增 `timeout_count` / `cancel_count` / `error_count`（`OS_BUSY` 不计入错误或超时）并退出循环；成功则 `off += slice_len`。
   - **强原子安全提交 / 失败全量清零**：
     - 仅当 `res.code == OS_OK` 时在 `priv->lock` 下提交 `d->total_bytes += (uint64_t)len; d->op_count++;`；
     - 若 `res.code != OS_OK` 且 `buf != NULL && len > 0u`，统一经 `rng_zeroize(buf, len)` 清零全部 `buf[0..len-1]`。
   - **`os_rng_read_u32` / `os_rng_read_u64` 实现纪律**：
     1. 入口若 `out != NULL` 立即置 `*out = 0u`；
     2. **先检查 `up_interrupt_context()`** → `OS_INVALID_CONTEXT`；**再检查 `out == NULL`** → `OS_INVALID_ARGUMENT`（严格对齐 `crc.c:1392-1405`）；
     3. 经局部 `uint8_t raw[4]` / `uint8_t raw[8]` 调 `os_rng_fill(rng, raw, sizeof(raw), deadline)`；
     4. 成功时以 `memcpy(out, raw, sizeof(*out))` 拷贝（零对齐 UB），**无论成败返回前均恒对 `raw` 执行 `rng_zeroize(raw, sizeof(raw))`**，绝不留残余熵在任务栈上。
   - *诚实延迟边界*：与 `crc.c` 一致，`os_typed_pi_lock` 等待期间不被 `os_rng_abort()` 立即打断，高争用下唤醒延迟受限于前方每个已入队等待者最多 1 个分片（默认 256 B ≈ ~50–140 µs @ 48 MHz），或由调用方有限 `deadline` 约束。
3. **调用上下文安全表**：

| 上下文类别 | 允许调用的 API | 禁止调用（返 `OS_INVALID_CONTEXT`） |
|---|---|---|
| **线程态（Task）** | 全部 API | 无 |
| **ISR 上下文** | `os_rng_abort` | `os_rng_open*`、`os_rng_close`、`os_rng_get_info`、`os_rng_get_state`、`os_rng_fill`（不触碰 `buf`）、`os_rng_read_u32`、`os_rng_read_u64` |

---

## 3. STM32H743 vs STM32H723 硅片真相与时钟架构

### 3.1 实仓核实的双型号硅片对照表

以下所有基址、位定义、IP 版本宏与 HAL 行为均已从仓库真实 CMSIS/HAL 文件逐行核实：

| 物理属性 | STM32H743XI（RM0433 §34） | STM32H723ZG（RM0468 §35） | 仓库代码实证 |
|---|---|---|---|
| **寄存器基址** | `RNG_BASE = D2_AHB2PERIPH_BASE + 0x1800UL` = **`0x48021800UL`** | 完全相同（`0x48021800UL`） | `stm32h743xx.h:2150`, `stm32h723xx.h:2150` |
| **AHB2 总线门控** | `STM32H7_LL_BUS_AHB2_GRP1 (2u)` · `LL_AHB2_GRP1_PERIPH_RNG = RCC_AHB2ENR_RNGEN`（**`0x00000040UL`**, bit 6） | 完全相同 | `stm32h743xx.h:15378`, `stm32h723xx.h:15397`, `stm32h7xx_ll_bus.h:160`, `stm32h7_start.c:773` |
| **内核时钟 MUX** | `RCC->D2CCIP2R.RNGSEL[9:8]`（`RCC_PERIPHCLK_RNG = 0x00020000ULL`）：`00=HSI48 (48 MHz)`、`01=PLL1Q`、`10=LSE`、`11=LSI` | 完全相同 | `stm32h7xx_hal_rcc_ex.h:428,919-923`, `stm32h743xx.h:15081`, `stm32h723xx.h:15108` |
| **中断线** | `RNG_IRQn = 80`（`HASH_RNG_IRQn`）— 同步轮询模式不使能 `RNG_CR_IE`，无需挂 IRQ | 完全相同 | `stm32h743xx.h:135`, `stm32h723xx.h:135` |
| **IP 版本与寄存器** | **经典 TRNG**：仅 `{CR, SR, DR}`（无 `RNG_CR_CONDRST`，无 `HTCR`，无 `RNG_VER_*`） | **`RNG_VER_3_2`（NIST SP800-90B 调理 TRNG）**：增 `HTCR`（偏移 `0x10`）、`RNG_CR_CONDRST`（bit 30）、`RNG_CR_CONFIGLOCK`（bit 31）、`RNG_CR_NISTC`、`RNG_CR_CLKDIV`、`RNG_CR_RNG_CONFIG1..3` | `stm32h743xx.h:1759-1764,16387-16413` vs `stm32h723xx.h:1667-1674,16432-16485` |
| **HAL 初始化行为** | `HAL_RNG_Init()` 仅配 `CED` + 置 `RNGEN=1` + 检 `SEIS` + 等 `DRDY` | `HAL_RNG_Init()` 自动执行：`RNGEN=0` → `CONDRST=1\|CED` → 写 `HTCR` 魔数 `0x17590ABC` + AN4230 推荐值 `RNG_HTCFG = 0x00007274` → `CONDRST=0` 等完成 → `RNGEN=1` → 检 `SEIS` → 等 `DRDY` | `stm32h7xx_hal_rng.c:117-122,210-282` |
| **能力位差异** | `TRNG \| HEALTH_MONITOR \| CLOCK_MONITOR` | `TRNG \| HEALTH_MONITOR \| CLOCK_MONITOR \| FIPS_CONDITIONED` | 以官方 CMSIS IP 特性宏 `#if defined(RNG_CR_CONDRST)` 判定，**零型号 `#ifdef STM32H723xx`** |
| **理论熵吞吐 (@ 48 MHz)** | ~40 RNG cycles / word ≈ **~4.8 MB/s**（256 B/片 ≈ **~53 µs**） | ~216–420 RNG cycles / 4-word 调理块 ≈ **~1.8–3.5 MB/s**（256 B/片 ≈ **~75–140 µs**） | RM0433 §34.3.2 / RM0468 §35.3.2 |

### 3.2 RNG 内核时钟硬性物理约束、`AlsoSupport` 全链路透传与 `Stm32H7ClockPlan` 演进

1. **为什么本设计只开放 `RngClockSource = { None, Hsi48, Pll1Q }` 而类型级封禁 32 kHz `LSE`/`LSI`**：
   - **CED 时钟监测比率硬约束**（RM0433 §34.3.7 & RM0468 §35.3.7）：开启 `RNG_CED_ENABLE`（`CED = 0`）后，硬件要求 **`f_RNG > f_HCLK / 32`**（且要求 **`16 * f_HCLK >= f_RNG`** 以避免 AHB 总线读取阻塞）。双板实算：
     - `ics-stm32h743xi`：`f_HCLK = 240 MHz` → `f_HCLK / 32 = 7.5 MHz`；选 `HSI48 = 48 MHz` 时 `48 MHz >> 7.5 MHz` 且 `16 * 240 MHz >> 48 MHz`（巨大余量）；
     - `ics-stm32h723zg`：`f_HCLK = 275 MHz` → `f_HCLK / 32 = 8.59 MHz`；选 `HSI48 = 48 MHz` 时 `48 MHz >> 8.59 MHz` 且 `16 * 275 MHz >> 48 MHz`（巨大余量）；
     - 若选 `LSE (32.768 kHz)` 或 `LSI (32 kHz)`，在任何 `f_HCLK >= 1.05 MHz` 系统中均必然立即触发 `CECS`/`CEIS` 时钟错误！
   - **上限与 `CLKDIV = /1` 一致性**：RM0433 §34.3.2 与 RM0468 §35.3.2 / AN4230（在 `HAL_RNG_Init` 默认 `CLKDIV = /1` 下）均要求 **`f_RNG <= 48 MHz`**（注意两块板当前 `PLL1Q` 分别为 `240 MHz` 与 `137.5 MHz`，均超 `48 MHz`，故 `HSI48` 为最优默认源）。
   - **ST HAL 2 ms 硬超时冲突**：32 kHz 下 H723 `RNG_VER_3_2` 单次调理块耗时 6.75–13.1 ms，超过 `stm32h7xx_hal_rng.c:131` 硬编码 `RNG_TIMEOUT_VALUE = 2U` ms，必然导致 `HAL_RNG_Init()` 与 `HAL_RNG_GenerateRandomNumber()` 永久失败！
2. **可空 `RngSource?` 自动推导、集中式 `ValidateRngClockConstraints()` 与 `AlsoSupport` 固件指纹/衍生板全链路同步**：
   - **`PartSelection.cs`**：追加 `public enum RngClockSource { None = 0, Hsi48 = 1, Pll1Q = 2 }`。
   - **`Stm32H7ClockPlan.cs`**：
     - 追加 `public const uint MaxRngKernelHz = 48_000_000u;`、`public RngClockSource? RngSource { get; init; }`、`EffectiveRngSource(bool rngEnabled)`（`RngSource ?? (rngEnabled ? RngClockSource.Hsi48 : RngClockSource.None)`）与 `RngKernelHz(RngClockSource source)` / `RngKernelHz(RNGPeripheral)`；
     - 在 `ValidateCommon()` 头部枚举检查中增加 `if (RngSource is { } rawRng && !Enum.IsDefined(rawRng))`（拒非法裸转型枚举值）；
     - **在 `ValidateCommon()` 的 `CpuDivider`/`AhbDivider` 合法性校验之后**（确保 `HclkHz` 有效非零），集中调用 `ValidateRngClockConstraints(RngClockSource source)`（当 `RngSource is { } explicitRng && explicitRng != RngClockSource.None` 时即校验）：
       - 验 `Enum.IsDefined(source)`；
       - `RngClockSource.Hsi48`：强制 **`16UL * HclkHz >= Hsi48Hz`**（即 `HclkHz >= 3 MHz`）且 **`32UL * Hsi48Hz > HclkHz`**（CED 门限）；
       - `RngClockSource.Pll1Q`：强制 `SystemSource == SystemClockSource.Pll1P`、`Pll1QHz > 0u`、**精确有理数向上取整 `(VcoHz + EffectivePll1Q - 1UL) / EffectivePll1Q <= MaxRngKernelHz`**（杜绝整除截断漏放超 48 MHz 分数频率）、**`16UL * HclkHz >= Pll1QHz`** 且 **`32UL * Pll1QHz > HclkHz`**（CED 门限）；违者一律抛 `OSCFG_CLOCK_CONFLICT`；
     - 当主板（或 `Firmware.AlsoSupport`）收录了 `Rng` 但显式写 `RngSource = RngClockSource.None` 时报 `OSCFG_CLOCK_CONFLICT`；未收录 `Rng` 且未显式写 `RngSource` 时解析为 `None`（不开启 HSI48，既有全部板子与单测 100% 不受扰动）。
   - **通用 `IClockPlan` 合同与 `FirmwareFingerprintEmitter` / 衍生板同步（彻底闭环 A1-P0-1 / A2-P1-1）**：
     - **`nuttx/tools/CSConfig/Hardware/PlatformContracts.cs`**：在 `IClockPlan` 上新增通用默认方法重载（`DriverSupport` 同处 `CSConfig.Hardware`，**零架构边界违规**）：
       ```csharp
       CObjectDecl? BuildFirmwareObject(
           IReadOnlyList<IDeviceNode> firmwareDevices,
           IReadOnlyList<DriverSupport>? alsoSupport) =>
           BuildFirmwareObject(firmwareDevices);
       ```
       同步将 `IChip.BuildFirmwareObjects` 默认实现升级为 `mainPlatform.Clock.BuildFirmwareObject(firmwareDevices, mainPlatform.Firmware.AlsoSupport)`。
     - **`nuttx/tools/CSConfig/Hosts/NuttX/Emitters/FirmwareFingerprintEmitter.cs:251`**：改为透传 `mainPlatform.Firmware.AlsoSupport`：
       ```csharp
       AppendCValue(
           mainPlatform.Clock.BuildFirmwareObject(
               mainPlatform.Devices,
               mainPlatform.Firmware.AlsoSupport)?.Value
           ?? mainPlatform.Clock.Config);
       ```
       保证仅声明 `AlsoSupport = [Rng.Support()]` 且省略 `RngSource` 的主板，其 `firmware-fingerprint` 计算所使用的时钟结构与 `typed_firmware.c` 发射的 `g_stm32h7_clock_config`（`rng_source = STM32H7_RNG_CLK_HSI48`）**比特级一致**！
     - **`modules/ST/soc/stm32/h7/host/Stm32H7Chip.cs`**：
       - `BuildFirmwareObjects()` 将 `mainPlatform.Firmware.AlsoSupport` 透传至 `clkPlan.BuildFirmwareObjectAndApply(firmwareDevices, mainPlatform.Firmware.AlsoSupport)`（`else if` 分支透传至 `mainPlatform.Clock.BuildFirmwareObject(firmwareDevices, mainPlatform.Firmware.AlsoSupport)`）；
       - `ValidateDerivedDevices()` 将 `mainPlatform.Firmware.AlsoSupport` 透传至 `clkPlan.ValidateDerivedDevices(mainPlatform.Devices, derivedDevices, ctx, mainPlatform.Firmware.AlsoSupport)`。
     - **`modules/ST/soc/stm32/h7/host/Stm32H7ClockPlan.Host.cs` & `IStm32H7ClockConsumer.cs`**：
       - 覆写 `BuildFirmwareObject(IReadOnlyList<IDeviceNode> firmwareDevices, IReadOnlyList<DriverSupport>? alsoSupport)` 与 `BuildFirmwareObjectAndApply(firmwareDevices, alsoSupport)`，按 `bool rngEnabled = firmwareDevices.Any(d => d is IRngNode) || HasRngAlsoSupport(alsoSupport)` 解析 `RngClockSource effectiveRngSource = EffectiveRngSource(rngEnabled)`，在 `effectiveRngSource != None` 时执行 `ValidateRngClockConstraints(effectiveRngSource)`，并传入 `BuildClockStruct(...)` 发射 `rng_source`；
       - 在 `Stm32H7FirmwareClockContext` 新增 **`public RngClockSource EffectiveRngSource { get; }`**；`ValidateCompatibleFirmwareDevices()` 按 `allFirmwareDevices + alsoSupport` 解析、`ValidateDerivedDevices()` **严格仅按主板 `mainDevices + mainPlatform.Firmware.AlsoSupport` 解析**（绝不因衍生板擅加 `Rng` 而篡改主板固定时钟），使 `Rng.ValidateFirmwareClock()` 能在主板未预配 RNG 时钟时精准拦截衍生板 `Rng`！
3. **`stm32h7_clock_config_t`、`stm32h7_clock_common.c` 与 `stm32h7_start.c` 三处关键协同修正**：
   - **`stm32h7_variant.h`**：追加 `stm32h7_rng_clock_source`（`STM32H7_RNG_CLK_NONE=0 / HSI48=1 / PLL1Q=2`），在 `stm32h7_clock_config_t` 中紧随 `fdcan_source` 之后、**`vos_scale` 之前**新增 `uint32_t rng_source;`（严格维持 `fmc_source` 紧跟 `usb_source`，满足 `H723FmcSdramChecks.cs:170` 约束）。
   - **`stm32h7_clock_common.c`（关键防踩坑 + Fail-Closed 修正）**：
     - 实仓 `stm32h7_clock_common.c:216,533,601` 当前假设只有 USB 使用 `HSI48`（`if (use_hsi48)` 直接配 `RCC_PERIPHCLK_USB`）。必须精准解耦：
       - `use_hsi48 = (cfg->usb_source == STM32H7_USB_CLK_HSI48) || (cfg->rng_source == STM32H7_RNG_CLK_HSI48);`（控制 `RCC_OSCILLATORTYPE_HSI48` 开启）；
       - USB 外设 MUX 改为 `if (cfg->usb_source == STM32H7_USB_CLK_HSI48)`，CRS 同步改为 `if (cfg->usb_source == STM32H7_USB_CLK_HSI48 && cfg->usb_crs_sync)`，确保无 USB 但有 RNG 的板子**不会误配 USB 时钟或 CRS**；
       - 新增 Fail-Closed `switch (cfg->rng_source)`：
         - `case STM32H7_RNG_CLK_NONE: break;`
         - `case STM32H7_RNG_CLK_HSI48:` 置 `RCC_PERIPHCLK_RNG` 与 `RCC_RNGCLKSOURCE_HSI48`；
         - `case STM32H7_RNG_CLK_PLL1Q:` 先检查 **`if (!use_pll1) { clock_failed(CLOCK_STAGE_PERIPH_MUX); }`**，再置 `RCC_PERIPHCLK_RNG` 与 `RCC_RNGCLKSOURCE_PLL`；
         - **`default: clock_failed(CLOCK_STAGE_PERIPH_MUX);`**。
   - **`stm32h7_start.c`（补全 ST HAL 缺失的 RNG 频率查询 + 就绪标志 Fail-Closed 检查）**：
     - 实仓核实 `stm32h7xx_hal_rcc_ex.c:1881-2900` 中 `HAL_RCCEx_GetPeriphCLKFreq()` **完全缺失 `RCC_PERIPHCLK_RNG` 分支**（调用即返 `0`）。必须在 `stm32h7_periph_clock_hz()` 中（仿 `RCC_PERIPHCLK_USB` 第 1101–1121 行）新增 `if (hal_periph_clk == RCC_PERIPHCLK_RNG)` 分支：
       - 在 `#ifdef CONFIG_TYPED_DRIVER_FRAMEWORK` 下先判 **`if (g_stm32h7_clock_config.rng_source == STM32H7_RNG_CLK_NONE) { return 0u; }`**；
       - `switch (__HAL_RCC_GET_RNG_SOURCE())` 逐分支验证硬件振荡器就绪标志：
         - `RCC_RNGCLKSOURCE_HSI48` → `__HAL_RCC_GET_FLAG(RCC_FLAG_HSI48RDY) ? (uint32_t)HSI48_VALUE : 0u`；
         - `RCC_RNGCLKSOURCE_PLL` → `hal_pll1_q_hz()`；
         - `RCC_RNGCLKSOURCE_LSE` → `__HAL_RCC_GET_FLAG(RCC_FLAG_LSERDY) ? (uint32_t)LSE_VALUE : 0u`；
         - `RCC_RNGCLKSOURCE_LSI` → `__HAL_RCC_GET_FLAG(RCC_FLAG_LSIRDY) ? (uint32_t)LSI_VALUE : 0u`；
         - `default` → `0u`。
       使 `os_device_clock_rate_hz(dev, 0u, &hz)` 在时钟就绪时返回精准 `48000000 Hz`，未配置或未就绪时确定性返回 `0u` 触发 fail-closed 拦截。

---

## 4. STM32H7 后端实现（`stm32h7_rng.c` — 100% ST 官方 HAL）

### 4.1 驱动头与私有状态（`modules/ST/soc/stm32/h7/native/include/stm32h7_rng.h`）

```c
#ifndef __MODULES_ST_STM32H7_INCLUDE_STM32H7_RNG_H
#define __MODULES_ST_STM32H7_INCLUDE_STM32H7_RNG_H

#include <arch/chip/stm32h7_variant.h>
#include <nuttx/typed/driver.h>
#include <nuttx/typed/types.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifdef USE_HAL_DRIVER

struct stm32h7_rng_driver_config
{
  RNG_TypeDef *instance; /* RNG_BASE (0x48021800, CIntKind.UIntPtr) */
};

typedef struct stm32h7_rng_driver_config stm32h7_rng_driver_config_t;

typedef struct stm32h7_rng_priv_storage
{
  _Alignas(8) uint8_t opaque[96]; /* ~68 B (guarded by _Static_assert in stm32h7_rng.c) */
} stm32h7_rng_priv_storage;

OS_DRIVER_DECLARE(stm32h7_rng_driver, struct stm32h7_rng_driver_config);

#endif /* USE_HAL_DRIVER */

#ifdef __cplusplus
}
#endif

#endif /* __MODULES_ST_STM32H7_INCLUDE_STM32H7_RNG_H */
```

### 4.2 实仓 ST HAL 缺陷审计与 100% 官方 HAL 封堵方案（H1..H8）

逐行审阅本仓 `stm32h7xx_hal_rng.h`、`stm32h7xx_hal_rng.c` 与 `stm32h7xx_hal_rng_ex.c` 后，识别并全量封堵以下 **8 项真实 ST HAL 缺陷/陷阱**：

| # | 实仓 HAL 位置 | 根因与风险 | 本驱动 100% 官方 HAL 封堵方案 |
|---|---|---|---|
| **H1** | `stm32h7xx_hal_rng.c:666-681, 705-721` | `HAL_RNG_GenerateRandomNumber()` 中的 `RNG_IT_SEI` 检错完全包在 `#if defined(RNG_CR_CONDRST)` 内；**H743 上完全不检查 `SEIS`/`SECS`/`CEIS`/`CECS`**，可能把低熵坏字直接交付给调用方（违反 RM0433 §34.3.7）！ | `stm32h7_rng_generate()` 在调用 `HAL_RNG_GenerateRandomNumber()` **前后**均用官方宏 `__HAL_RNG_GET_IT(CEI/SEI)` 与 `__HAL_RNG_GET_FLAG(CECS/SECS)` 双检；一旦检测到 `SEIS`/`SECS` 立即**丢弃并清零该字**后执行恢复重试！ |
| **H2** | `stm32h7xx_hal_rng.c:997, 1025` | `RNG_RecoverSeedError()` 用 `count = RNG_TIMEOUT_VALUE`（**`2U` 次空循环** ≈ 550 MHz 下 ~7 ns！）等待 `CONDRST` 与 `SECS` 清零，远短于 4 个 RNG 时钟周期（~83 ns），导致 H723 `SECS=1` 恢复几乎必然误报超时！ | **严禁调用 `HAL_RNGEx_RecoverSeedError()`**（且构建系统物理不编入 `stm32h7xx_hal_rng_ex.c`）；种子错误恢复统一采用官方 **`HAL_RNG_DeInit(&st->hrng)` + `HAL_RNG_Init(&st->hrng)`**（二者内部均使用真实 `HAL_GetTick()` 2 ms 毫秒级超时完成 `CONDRST=1 → HTCR → CONDRST=0` 复位，双型号完全一致，上限 `3` 次重试）！ |
| **H3** | `stm32h7xx_hal_rng_ex.c:319-336` | `HAL_RNGEx_RecoverSeedError()` 入口置 `hrng->State = HAL_RNG_STATE_BUSY`，成功返回 `HAL_OK` 时**忘记恢复 `HAL_RNG_STATE_READY`**，直接将句柄永久锁死在 `BUSY`！ | 同 H2：物理剔除 `stm32h7xx_hal_rng_ex.c`，统一使用 `HAL_RNG_DeInit()` + `HAL_RNG_Init()` 完成恢复。 |
| **H4** | `stm32h7xx_hal_rng.c:260, 687` | `HAL_RNG_GenerateRandomNumber()` 内部忙等 `DRDY`（无非阻塞入口），且 `HAL_RNG_DeInit()` 在 H723 上需要操作 `CONDRST`（要求 AHB2 与 RNG 内核时钟仍处于开启状态）。 | ① `OS_DEADLINE_IMMEDIATE` 在故障预检通过后检 `__HAL_RNG_GET_FLAG(&st->hrng, RNG_FLAG_DRDY) == RESET`（无数据立返 `OS_BUSY`，绝不进 HAL 阻塞）；② 有限 `deadline` 每字及每次重试前检 `os_typed_now_ns() >= deadline`；③ `session_close` 与 `probe` 清理均严格遵守 **先 `HAL_RNG_DeInit()`、后 `os_device_clock_disable()`**。 |
| **H5** | `stm32h7xx_hal_rng.c:210-282` | `HAL_RNG_Init()` 返回错误后若直接调用 `HAL_RNG_DeInit()`，会清空 `CR/SR` 抹除实时故障原因；且在 H743 上 `HAL_RNG_Init() == HAL_OK` 并不校验 `CEIS`/`CECS`。 | ① 当 `HAL_RNG_Init(&st->hrng) != HAL_OK` 时，**先在 `DeInit` 之前**读取实时 `__HAL_RNG_GET_IT(CEI/SEI)`、`__HAL_RNG_GET_FLAG(CECS/SECS)` 与 `HAL_RNG_GetError()` 精确归因（`CLOCK_ERROR` / `SEED_ERROR` / `HW_FAULT`），再清理；② 当 `HAL_RNG_Init() == HAL_OK` 后亦立即复核 `CEI`/`CECS`/`SEI`/`SECS` 全部清零。 |
| **H6** | `stm32h7xx_hal_rng.c:302-364` | 当 `HAL_RNG_DeInit()` 因时钟停摆或 `CONDRST` 超时返回非 `HAL_OK` 时，可能未清除 `RNGEN` 且将 `hrng->State` 留在 `ERROR`/`BUSY`，导致后续 `session_open` 永久失败。 | 任何清理路径只要 `HAL_RNG_DeInit(&st->hrng) != HAL_OK`，必须**紧接调用 `__HAL_RNG_DISABLE(&st->hrng)` + `__HAL_RNG_RESET_HANDLE_STATE(&st->hrng)`**，之后再执行 `os_device_clock_disable(st->dev)`。 |
| **H7** | `stm32h7xx_hal_rng.h:179-183`, `stm32h7xx_hal_rng.c:668-718` | H723 上 `HAL_RNG_GenerateRandomNumber()` 遇种子错时可能先内部自调有缺陷的 `RNG_RecoverSeedError()` 失败并置 `HAL_RNG_ERROR_SEED` 或 `HAL_RNG_ERROR_RECOVERSEED`（`#if defined(RNG_CR_CONDRST)`），而 `SEIS` 可能已被 HAL 清除。 | `stm32h7_rng_generate()` 检查错误掩码 `HAL_RNG_GetError() & (HAL_RNG_ERROR_SEED | HAL_RNG_ERROR_RECOVERSEED)`（后者置 `#if defined(RNG_CR_CONDRST)` 守卫），将其与实时 `SEI`/`SECS` 一并识别为可恢复种子错，递增 `diag->seed_errors` 并按截止期规则进入有界 `DeInit+Init`（非 `IMMEDIATE`）或立返 `OS_IO_ERROR + SEED_ERROR`（`IMMEDIATE`）。 |
| **H8** | `stm32h7xx_hal_rng.h:95`, `stm32h7xx_hal_rng.c:729` | `HAL_RNG_GenerateRandomNumber()` 会把最近生成的 32-bit 真随机字缓存在 `st->hrng.RandomNumber`（常驻 `.bss`），违背密码学前向保密（Forward Secrecy）。 | 定义防优化清零辅助 `stm32h7_rng_zeroize_u32(volatile uint32_t *p)`：在 **`generate()` 每次读字后**（无论成功或出错丢弃）、**`probe_silicon()` 结束后**（同时清零栈上 `w0`/`w1`）以及 **`session_close()` 关停时**，均显式清零 `st->hrng.RandomNumber`（及 `st->prev_word`）。 |

### 4.3 `probe()` 启动自检、`session_open/close` 与 `generate()` 状态机

1. **`stm32h7_rng_probe()`**：
   - Gate 6 校验：`dev != NULL`、`cfg != NULL`、`dev->family == OS_FAMILY_RNG`、`dev->family_config != NULL`、`dev->drv_priv != 0u`、`cfg->instance == RNG`（否则 `OS_INVALID_ARGUMENT` / `OS_UNAVAILABLE` / `OS_CONFIG_CONFLICT`）。
   - 查询实时核时钟 `os_device_clock_rate_hz(dev, 0u, &hz)`：若失败、`hz == 0u` 或 `hz > 48000000u`，立即 fail-closed 返回 `OS_UNAVAILABLE` + `OS_RNG_ERR_CLOCK_ERROR`。
   - 清零 `st`，绑定 `st->dev = dev; st->cfg = cfg; st->hrng.Instance = cfg->instance;`（先赋值 `Instance` 再做任何 HAL 调用）。
   - **硅片上电自检（`stm32h7_rng_probe_silicon`）**：
     1. `os_device_clock_enable(st->dev)` 开启 AHB2 `RNGEN`；
     2. `__HAL_RNG_RESET_HANDLE_STATE(&st->hrng); st->hrng.Init.ClockErrorDetection = RNG_CED_ENABLE;`；
     3. 调 `HAL_RNG_Init(&st->hrng)`：
        - 若返回非 `HAL_OK`，**先于 `DeInit`** 检查实时 `CEI`/`CECS`/`SEI`/`SECS` 与 `HAL_RNG_GetError()`（符合 H5）；若属瞬态种子错允许最多 1 次 `DeInit + Init` 重试（每次 `DeInit != HAL_OK` 均按 H6 补 `__HAL_RNG_DISABLE` + `__HAL_RNG_RESET_HANDLE_STATE`）；
        - 若返回 `HAL_OK`，按 H5 复核 `CEI`/`CECS`/`SEI`/`SECS` 均清零；
     4. **FIPS 140-2 §4.9.2 连续随机数发生器自检（CRNGT）**：经 `HAL_RNG_GenerateRandomNumber()` 连续抽取 2 个 32-bit 字 `w0`、`w1`（每字均经 H1 双检无 `CECS`/`CEIS`/`SECS`/`SEIS`），断言 **`w0 != w1`**（真随机误报概率 $2^{-32} \approx 2.33 \times 10^{-10}$，立即拦截卡死/全 0/全 `0xFFFFFFFF`/未供时钟故障）；
     5. **前向保密清零 + 停泊时钟（无论成功或失败均必执行）**：按 H8 防优化清零栈上 `w0`、`w1` 及 `st->hrng.RandomNumber`；调 `HAL_RNG_DeInit(&st->hrng)`（失败按 H6 补 `__HAL_RNG_DISABLE(&st->hrng)` + `__HAL_RNG_RESET_HANDLE_STATE(&st->hrng)`）→ `os_device_clock_disable(st->dev)`（确保 `probe()` 完成后 RNG 与 AHB2 时钟彻底关闭，零待机功耗！）。自检失败时 `memset(st, 0, sizeof(*st))` 并返回 `OS_IO_ERROR` + 对应 detail。
   - 填充 `st->backend.info`：`caps = OS_RNG_CAP_TRNG | OS_RNG_CAP_HEALTH_MONITOR | OS_RNG_CAP_CLOCK_MONITOR`（`#if defined(RNG_CR_CONDRST)` 追加 `| OS_RNG_CAP_FIPS_CONDITIONED`）、`clock_hz = (uint32_t)hz`、`word_bytes = 4u`；调 `os_rng_register_device(dev, &st->backend)`（失败则 `memset(st, 0, sizeof(*st))`）。
2. **`stm32h7_rng_session_open()` / `stm32h7_rng_session_close()`**：
   - `session_open`（`open_count 0 → 1`）：`os_device_clock_enable(st->dev)` → `__HAL_RNG_RESET_HANDLE_STATE` → `ClockErrorDetection = RNG_CED_ENABLE` → `HAL_RNG_Init(&st->hrng)`（严格落实 H5：失败先检 live `CEI`/`CECS`/`SEI`/`SECS` 再按 H6 `DeInit` + 兜底 disable/reset 后关时钟，成功亦复检无残留错误标志）→ 复位运行时重复检测状态 `has_prev_word = false, prev_word = 0, repeat_run = 0` → `st->clock_enabled = true`。
   - `session_close`（`open_count 1 → 0`）：若 `st->clock_enabled`，先执行 `if (HAL_RNG_DeInit(&st->hrng) != HAL_OK) { __HAL_RNG_DISABLE(&st->hrng); __HAL_RNG_RESET_HANDLE_STATE(&st->hrng); }`（H6），再调用 `os_device_clock_disable(st->dev)`，置 `clock_enabled = false`；**防优化清零 `st->hrng.RandomNumber` 与 `st->prev_word`**（H8，同时清 `has_prev_word = false, repeat_run = 0`）。
3. **`stm32h7_rng_generate()`（运行期热路径，严格遵循故障优先 & 非阻塞契约，支持任意非对齐 `buf` 与任意 `len`）**：
   - 每字循环**严格按以下 4 步顺序**执行：
     1. **① 时钟错误优先检错（`CEIS`/`CECS`）**：若 `__HAL_RNG_GET_IT(&st->hrng, RNG_IT_CEI) || __HAL_RNG_GET_FLAG(&st->hrng, RNG_FLAG_CECS)`，递增 `diag->clock_errors` 并立返 `OS_IO_ERROR + OS_RNG_ERR_CLOCK_ERROR`（即使在 `OS_DEADLINE_IMMEDIATE` 下也优先报告时钟故障，不被掩盖为 `OS_BUSY`）。
     2. **② 种子/健康错误优先检错（`SEIS`/`SECS`）**：若 `__HAL_RNG_GET_IT(&st->hrng, RNG_IT_SEI) || __HAL_RNG_GET_FLAG(&st->hrng, RNG_FLAG_SECS)`，递增 `diag->seed_errors`：
        - 若 `deadline == OS_DEADLINE_IMMEDIATE`：若 `__HAL_RNG_GET_FLAG(&st->hrng, RNG_FLAG_SECS) == RESET`（仅历史瞬态 `SEIS` 锁存），非阻塞执行 `__HAL_RNG_CLEAR_IT(&st->hrng, RNG_IT_SEI)` 后继续；若 `SECS != RESET`，**严禁调用阻塞 `DeInit+Init`**，立返 `OS_IO_ERROR + OS_RNG_ERR_SEED_ERROR`；
        - 若为有限/无限 `deadline`：先对有限期检查超期（`os_typed_now_ns() >= deadline` → `OS_TIMEOUT`），再执行有界 `DeInit + Init` 恢复（最多 3 次重试；每次重试前复检有限 `deadline`；每次 `DeInit != HAL_OK` 按 H6 兜底；`Init` 遵守 H5 实时标志检查；耗尽仍失败返 `OS_IO_ERROR + OS_RNG_ERR_RECOVER_FAIL`）。
     3. **③ 非阻塞 `DRDY` / 有限截止期检查**：
        - 若 `deadline == OS_DEADLINE_IMMEDIATE` 且 `__HAL_RNG_GET_FLAG(&st->hrng, RNG_FLAG_DRDY) == RESET` → 立返 `OS_BUSY`（绝不进入阻塞 HAL）；
        - 若为有限 `deadline` 且 `os_typed_now_ns() >= deadline` → 立返 `OS_TIMEOUT`。
     4. **④ `HAL_RNG_GenerateRandomNumber(&st->hrng, &word)` 及其后置故障/超时/前向保密处理**：
        - 若返回 `HAL_TIMEOUT`：**先检查有限 `deadline` 是否已超期**（超期立返 `OS_TIMEOUT`），未超期（或 `OS_DEADLINE_INFINITE`）才推进停滞看门狗计数（单字最多 5 次 × 2 ms = 10 ms 仍无 `DRDY` → 返 `OS_IO_ERROR + OS_RNG_ERR_HW_FAULT`，杜绝无限死循环）；
        - 若返回非 `HAL_OK`（如 `HAL_ERROR`）：检查实时 `CEI`/`CECS`、`SEI`/`SECS` 及 `HAL_RNG_GetError()`（含 H7 `HAL_RNG_ERROR_SEED` 与 `#if defined(RNG_CR_CONDRST)` 下的 `HAL_RNG_ERROR_RECOVERSEED`），并按 ①/② 路径归因或执行有界恢复（`OS_DEADLINE_IMMEDIATE` 下立返错误不阻塞）；
        - 若返回 `HAL_OK`：立即后置复检 `CEI`/`CECS` 与 `SEI`/`SECS`（H1）；若检出错误，**防优化清零 `word` 与 `st->hrng.RandomNumber`**（H8）并丢弃该字进入 ①/② 路径；无错则执行 **NIST RCT 3 连字卡死检测（$C = 3$）**（连续 3 个 32-bit 字完全相等即 `repeat_run >= 2`，健康真随机误报率 $2^{-64} \approx 5.4 \times 10^{-20}$，清零 `word`/`RandomNumber` 并返 `OS_IO_ERROR + OS_RNG_ERR_HW_FAULT`）；通过后 `memcpy(buf + off, &word, min(4, len - off))`，**立即防优化清零局部 `word` 与 `st->hrng.RandomNumber`**（H8，多余尾字节直接丢弃，绝不跨调用缓存熵）。
4. **HAL 编译开关（物理剔除缺陷 `stm32h7xx_hal_rng_ex.c`）**：`stm32h7xx_hal_conf.h` 在 `#ifdef CONFIG_STM32H7_RNG` 下定义 `HAL_RNG_MODULE_ENABLED`、`USE_HAL_RNG_REGISTER_CALLBACKS 0U` 并 `#include <stm32h7xx_hal_rng.h>`；`native/chip/CMakeLists.txt` 在 `CONFIG_TYPED_DRIVER_FRAMEWORK AND CONFIG_STM32H7_RNG` 下**仅编入 `typed/stm32h7_rng.c` 与 `stm32h7xx_hal_rng.c`，明确省略未使用的 `stm32h7xx_hal_rng_ex.c`**，从链接期物理阻断误调缺陷 `HAL_RNGEx_RecoverSeedError()`（H2/H3）。

---

## 5. 内存布局、结构体尺寸与任务栈预算

| 结构体 / 栈帧 | 32-bit ARM / x86-32 SysV | 64-bit LP64 | 归属与审计结论 |
|---|---|---|---|
| `os_rng`（值句柄） | **4 B** | **4 B** | `_Static_assert(sizeof == 4u)` |
| `os_rng_info` | **16 B** | **16 B** | `_Static_assert(sizeof == 16u)`（`4 × uint32_t`，零填充） |
| `os_rng_state` | **48 B** | **48 B** | `_Static_assert(sizeof == 48u)`（`3 × u64 + 6 × u32`，全 ABI 零填充） |
| `struct os_rng_dev` | **272 B** | **288 B** | CSConfig `g_os_rng_devs[EXACT_N]`（32-bit 零空洞，含 192 B `sync_storage`） |
| `stm32h7_rng_priv_storage` | **96 B** | — | `OS_DRIVER_WITH_PRIV`（实际 `stm32h7_rng_state` ≈ 68 B，含 24 B `RNG_HandleTypeDef`） |
| `rng.c` / `stm32h7_rng.c` 单函数帧 | **< 128 B** | — | 零栈上大结构体，WP3 附 `-fstack-usage` `.su` 复核 |

---

## 6. DeviceTree DSL v3 节点与 CSConfig 族包

### 6.1 族包（`nuttx/tools/CSConfig/Hosts/NuttX/Families/RngFamily.cs`）

- 实现 `IFamilyPackage` 并声明 `public static RngFamily Package { get; } = new();`（由 `NuttXFamilyRegistry` 反射自动发现，**零修改 `NuttXFamilyRegistry.cs`**）：
  - `FamilyKind = "rng"`、`ConfigSymbol = "OS_RNG"`、`CFamilyEnumMacro = "OS_FAMILY_RNG"`；
  - `PublicHeader = "<nuttx/typed/rng.h>"`、`StorageHeader = "<nuttx/typed/backend/rng_storage.h>"`、`ConfigSchema = { flags: U32(0) }`；
  - `IsSessionParked => true`、`ResetFunction => "os_rng_family_reset"`、`TeardownOrder => 51`（位于 `crc=50` 与 `wdt=52` 之间）；
  - `DescribeDevice(IDeviceNode node) => node is IRngNode ? "hardware TRNG" : null;`
  - `Support(DriverRef driver, uint maxDevices = 1, ...)`（校验 `maxDevices > 0` 与族归属，不注入 `OS_DMA`）与 `Max(uint devices, ...)`；
  - **`MergeCapacity()` 溢出安全**：在 `ulong` 中饱和累加 `mainDevices + alsoSupport` 设备预算，超过 `uint.MaxValue` 报 `OSCFG_VALUE_RANGE`；显式 `Capacity` 小于下限报 `OSCFG_CONFIG_MISSING`；
  - `BuildStoragePools()` 生成 `g_os_rng_devs`（`os_rng_dev`, `IsDevicePool: true`, `CFamilyEnumMacro: "OS_FAMILY_RNG"`）；
  - `public abstract record RngNodeBase : DeviceNode, IRngNode, IBindableDeviceNode`：`Level => InitLevel.Bus`，校验 `ValidateStandaloneDeviceName` 与 `Flags == 0u`，并显式覆写 `public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);`（遵守 DSL v3 T2 反射守卫）。

### 6.2 STM32H7 DSL v3 节点（`modules/ST/soc/stm32/h7/host/Rng.cs`）

```csharp
public sealed record Rng : RngNodeBase, IStm32H7ClockConsumer
{
    private const string VariantHeader = Stm32H7Providers.VariantHeader;
    private const string RngHeader = "<arch/chip/stm32h7_rng.h>";
    private const string HalHeader = Stm32H7Providers.HalHeader;
    private const string LlBusHeader = Stm32H7Providers.LlBusHeader;

    private static readonly CStruct RngDriverConfigSchema = new(
        new CType("stm32h7_rng_driver_config_t", RngHeader),
        [new CField("instance", new CInt(0UL, CIntKind.UIntPtr))]);

    public static DriverRef DriverRef { get; } = new(
        Symbol: "stm32h7_rng_driver",
        Compatible: "st,stm32h7-rng",
        Header: RngHeader,
        ConfigSymbol: "STM32H7_RNG",
        Family: RngFamily.Ref,
        ConfigSchema: RngDriverConfigSchema,
        SupportsPoll: true, SupportsIrq: false, SupportsDma: false,
        PrivStateType: new CType("stm32h7_rng_priv_storage", RngHeader));

    public Rng(string name, RNGPeripheral instance,
        [CallerFilePath] string callerFile = "", [CallerMemberName] string callerMember = "")
        : base(name, null, callerFile, callerMember)
    {
        ArgumentNullException.ThrowIfNull(instance);
        Instance = instance;
    }

    public RNGPeripheral Instance { get; init; }
    private PartSelection? BoundPart { get; init; }
    private Stm32H7ClockPlan? BoundClock { get; init; }
    public PartSelection Part => BoundPart ?? Instance.Part;
    public override DriverRef Driver => DriverRef;

    public override IDeviceNode Bind(NodeBindContext ctx) =>
        ctx.IsRemapOnly ? (Rng)base.Bind(ctx)
            : ((Rng)base.Bind(ctx)) with
            {
                BoundPart = Stm32H7BindHelpers.BindPart(ctx, Source, Name),
                BoundClock = Stm32H7BindHelpers.BindClock(ctx, Source, Name),
            };

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);

    public override IEnumerable<ResourceUse> Resources
    {
        get
        {
            var clockCfg = new CStruct(
                Stm32H7Providers.Rcc.ConfigType,
                [
                    new CField("bus_group", new CIdent(Instance.BusGroupMacro, VariantHeader, Instance.BusGroupVal, CIntKind.U32)),
                    new CField("ll_bus_periph", new CIdent(Instance.BusPeriphMacro, LlBusHeader, Instance.BusPeriphVal, CIntKind.Hex32)),
                    new CField("hal_periph_clk", new CIdent(Instance.PeriphClkMacro, HalHeader, Instance.PeriphClkVal, CIntKind.Hex64))
                ]);
            yield return new ResourceUse(
                Stm32H7Providers.Rcc, clockCfg,
                [
                    new ResourceKey("clock", Instance.Name),
                    new ResourceKey("clock-gate", $"{Instance.BusGroupVal}:0x{Instance.BusPeriphVal:X}")
                ]);
        }
    }

    public override CValue HwConfig => new CStruct(
        Driver.ConfigType,
        [new CField("instance", new CIdent(Instance.RegisterBaseMacro, HalHeader, Instance.RegisterBase, CIntKind.UIntPtr))]);

    public static DriverSupport Support(
        uint maxDevices = 1,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "") =>
        RngFamily.Support(DriverRef, maxDevices, file: file, member: member);

    // Validate():
    //   1. Part 归属校验（OSCFG_TOPOLOGY）；
    //   2. 路由元数据完整非空：RegisterBase != 0、RegisterBaseMacro、BusGroupMacro、
    //      BusPeriphVal != 0、BusPeriphMacro、PeriphClkVal != 0、PeriphClkMacro 均有效；
    //   3. ctx.Claim(new ResourceKey("rng", Instance.Name), "OSCFG_RESOURCE_CONFLICT")；
    //   4. 若 BoundClock is not null && !BoundClock.HasZeroDivider()，调 ValidateAgainstClockPlan(BoundClock, ctx)。
    // ValidateAgainstClockPlan(plan, ctx):
    //   校验 effective = plan.EffectiveRngSource(rngEnabled: true) != None，并委托 plan.ValidateRngClockConstraints(effective)。
    // ValidateFirmwareClock(fwClock, ctx)（显式覆写，覆盖衍生板校验）:
    //   校验 fwClock.EffectiveRngSource != None 并委托 fwClock.Plan.ValidateRngClockConstraints(fwClock.EffectiveRngSource)；
    //   确保衍生板在主板既未含 Rng、未声明 AlsoSupport=[Rng.Support()]、亦未显式配 RngSource 时报 OSCFG_CLOCK_CONFLICT。
    // ValidateAlsoSupportClock(fwClock, source, ctx)（登记至 Stm32H7AlsoSupportClockRegistry）:
    //   校验 fwClock.EffectiveRngSource != None 并委托 fwClock.Plan.ValidateRngClockConstraints(fwClock.EffectiveRngSource)。
}
```

### 6.3 双板极简声明（`ics-stm32h743xi` & `ics-stm32h723zg`）

```csharp
// Devices（仅 1 行，无需修改 Clock）：
new Rng("rng0", H743.RNG),   // H723 板为 H723.RNG
// Aliases：
Alias.Optional("rng", "rng0"),
```

衍生板省略 `rng0` 时固件指纹保持 100% 不变（Gate 1），运行期 `os_rng_open(OS_ALIAS_RNG, &h)` 确定性返回 `OS_NOT_FOUND`；主板仅用 `AlsoSupport = [Rng.Support()]` 且省略 `RngSource`（`null`）而由衍生板添加 `rng0` 时，经 `IClockPlan.BuildFirmwareObject(devices, alsoSupport)`、`FirmwareFingerprintEmitter.cs:251` 与 `Stm32H7ClockPlan.BuildFirmwareObjectAndApply(devices, alsoSupport)` 全链路同步把 `g_stm32h7_clock_config.rng_source` 与指纹均解析为 `STM32H7_RNG_CLK_HSI48`，与主板显式写 `RngSource = RngClockSource.Hsi48` 指纹比特恒等，衍生板即插即用。

---

## 7. 三层验证方案与互斥工作包（`RNG-WP1..3`）

### 7.1 三层验证矩阵

| 层级 | 测试载体 | 必测核心用例 |
|---|---|---|
| **Host C (Clang ASan)** | `nuttx/drivers/typed/tests/test_rng_family.c`（`typed_rng_family`） | ① 多会话 `open`/`open_path`/`open_device`/`close`、`0→1`/`1→0` 停车回调、入口 `*out` 清零（`open*`/`get_info`/`get_state`/`read_u32`/`read_u64`）、旧代际句柄拒返 `OS_NOT_FOUND`（含 `len == 0`）；② `os_rng_fill` 覆盖 `len = 0, 1, 2, 3, 4, 5, 7, 255, 256, 257, 1024` 与非对齐指针 `buf+1..+3`、`os_rng_read_u32/u64`（先查 `up_interrupt_context()` 再查 `out == NULL`、恒清零内部栈缓冲）；③ **强原子失败清零（Zeroize）**：ISR 调 `os_rng_fill` 返 `OS_INVALID_CONTEXT` 且**不触碰 `buf`**，线程态任何非 `OS_OK`（含非法句柄与跨片中途 `SEED_ERROR`/`CLOCK_ERROR`/`HW_FAULT`/`OS_TIMEOUT`/`OS_CANCELLED`/`OS_BUSY`）均验证整个 `buf[0..len-1]` 全 0 且 `total_bytes`/`op_count` 不递增；④ `OS_DEADLINE_IMMEDIATE` 锁争用与后端空 FIFO 均返 `OS_BUSY` 且不计入 `error_count`/`timeout_count`，`hw_lock` 超时计入 `timeout_count`、其他锁失败计入 `error_count`，故障优先语义（`CEIS`/`CECS` 与 `SECS==1` 返 `OS_IO_ERROR` 而非 `OS_BUSY`）；⑤ 瞬态可恢复种子错（`diag->seed_errors > 0` 且返 `OS_OK`）精确计入 `seed_error_count` 而 `error_count == 0`；⑥ 并发 `os_rng_close()` 返 `OS_BUSY`、`close` 锁外排空不堵兄弟会话、排空超时重试成功、跨任务 `os_rng_abort()`、双线程并发抽取与 `os_rng_family_reset()` 泄漏会话 0 ASan 泄漏；⑦ 注册全量 fail-closed 与 ISR 上下文守卫。 |
| **Host C# (CSConfig)** | `nuttx/tools/CSConfig/Tests/RngFamilyChecks.cs` + `BlockFamilyChecks` / `Gfx2dFamilyChecks` / `HardwareContractsChecks` / `H723FmcSdramChecks` / `H723UsbChecks` / `BootArtifactsChecks` / `OspiFlashChecks` / `check_architecture_boundaries.py` | ① `RngFamily` 反射自发现、`OS_FAMILY_RNG`、`IsSessionParked=true`、`TeardownOrder=51`（`crc=50 < rng=51 < wdt=52`）；② `CSConfig.cs`/`Kconfig` 契约（`OS_RNG_SLICE_BYTES` 默认 `256`、范围 `16..4096`、help 含 4 字节倍数说明）；③ `Rng` 重复实例（`OSCFG_RESOURCE_CONFLICT`）、跨型号错配（`OSCFG_TOPOLOGY`）、路由字段缺失、`Flags != 0`/`MergeCapacity` 溢出（`OSCFG_VALUE_RANGE`）；④ 时钟校验：省略 `RngSource` 自动升格 `STM32H7_RNG_CLK_HSI48`（且无 USB 板不误置 `usb_source`）、无 RNG 板保持 `STM32H7_RNG_CLK_NONE`、非法裸枚举 `(RngClockSource)99` 报错、显式 `RngSource=None` 报错、`Hsi48` 且 `16 * HclkHz < 48 MHz` 报错、`Pll1Q=48 MHz` 通过而有理数向上取整超 `48 MHz`（分数溢出与 `100 MHz`）及 `Pll1Q=4 MHz`（违 CED `HCLK/32`）均报 `OSCFG_CLOCK_CONFLICT`；⑤ **Gate 1 指纹恒等与衍生板同步**：`AlsoSupport = [Rng.Support()]` + `RngSource = null` 与显式 `RngSource = RngClockSource.Hsi48` 产出**比特完全一致的 `firmware-fingerprint`** 与 `g_stm32h7_clock_config.rng_source = STM32H7_RNG_CLK_HSI48`，衍生板添加 `rng0` 通过并共享同一指纹；反之主板无 `Rng`/`AlsoSupport`/`RngSource` 时衍生板添加 `rng0` 被 `Rng.ValidateFirmwareClock()` 拒绝（`OSCFG_CLOCK_CONFLICT`）；衍生板省略 `rng0` 指纹不变；`typed_firmware.c` 产出 `g_os_rng_devs` 与 `g_os_drv_priv_stm32h7_rng_driver` 且 0 改动 `NuttXFamilyRegistry.cs`；⑥ `BootArtifactsChecks.cs` / `OspiFlashChecks.cs` 更新后全绿与架构边界扫描 0 违规。 |
| **真板 NSH 实测** | `apps/testing/typed_rng_test/`（命令 `rng_test`：`info` / `dump` / `stats` / `bench` / `all`） | ① H743 + H723 双板零警告构建与 `.su` 栈帧核验（全部 `< 128 B`）；② `rng_test info` 验证 `clock_hz == 48000000` 及能力位差异（**H743 `FIPS_CONDITIONED=0` vs H723 `FIPS_CONDITIONED=1`**）；③ `rng_test dump` 检验奇长非对齐与 `read_u32/u64`；④ `rng_test stats`（默认 16 KB = 131,072 bits）：NIST Monobit 频率检验（$|2 S_1 - n| / \sqrt{n} < 3.89$）、256 桶字节卡方检验（$\chi^2 \in [170, 360]$，$df=255$）、Shannon 熵（$H > 7.98$ bits/B）及零 3 连字卡死；⑤ `rng_test bench`（64 KB）：实测 MB/s（H743 ~4.0–4.8 MB/s，H723 ~1.8–3.5 MB/s）、双 pthread 并发抽取与关开停泊复测 `0` 硬件错。 |

### 7.2 互斥工作包拆分（可并行开发、文件边界零重叠）

| 工作包 | 职责与精确文件清单 | 验收门禁 |
|---|---|---|
| **RNG-WP1**：内核外设族运行时 + Host C ASan 单测 + API 索引 | `nuttx/include/nuttx/typed/types.h`（仅追加 `OS_DOMAIN_RNG = 23u` 与 `OS_FAMILY_RNG = 24u`）；新增 `nuttx/include/nuttx/typed/{rng.h,backend/rng.h,backend/rng_storage.h}`；新增 `nuttx/drivers/typed/rng/{rng.c,family.cmake,CSConfig.cs,Kconfig}`（`family.cmake` 含禁止与遗留 `CONFIG_DEV_RANDOM`/`CONFIG_DEV_URANDOM_ARCH` 共存守卫；`CSConfig.cs` & `Kconfig` 帮文档均明示 `"Must be a multiple of 4 bytes"`）；`nuttx/drivers/typed/{CSConfig.cs,Kconfig}` 各增 1 行 include；新增 `nuttx/drivers/typed/tests/test_rng_family.c` 并注册至 `tests/CMakeLists.txt`；运行 `nuttx/tools/generate_typed_api_index.py` 重生成 `API-INDEX.md`。**0 改动 `boot.c` / `dtb_decode.c`。** | Clang `-Wall -Wextra -Werror -fsanitize=address` 下 `ctest -R typed_rng_family` 全绿；`generate_typed_api_index.py --check` 与 `check_typed_doc_symbols.py` 全绿。 |
| **RNG-WP2**：CSConfig 族包 + 通用指纹合同 + STM32H7 时钟/DSL v3 + STM32H7 HAL 驱动 | `nuttx/tools/CSConfig/Hardware/PlatformContracts.cs`（`IClockPlan` 增默认重载 `BuildFirmwareObject(firmwareDevices, alsoSupport)`）与 `nuttx/tools/CSConfig/Hosts/NuttX/Emitters/FirmwareFingerprintEmitter.cs`（第 251 行透传 `mainPlatform.Firmware.AlsoSupport`）；新增 `nuttx/tools/CSConfig/Hosts/NuttX/Families/RngFamily.cs`（**0 改动 `NuttXFamilyRegistry.cs`**）；`modules/ST/soc/stm32/h7/devicetree/STM32H7/{PartSelection.cs,Resources.cs,STM32H7.cs,Stm32H7ClockPlan.cs}` 增 `RngClockSource`、`RNGPeripheral` 路由属性、`RngSource?` 与集中式 `ValidateRngClockConstraints()`；`modules/ST/soc/stm32/h7/host/{Stm32H7BaseRoutes.cs,Stm32H7ClockPlan.Host.cs,Stm32H7Chip.cs,IStm32H7ClockConsumer.cs,Rng.cs}` 补 `RngRoute`/`CommonRng`、`AlsoSupport` 透传、`EffectiveRngSource`、`rng_source` 发射与时钟校验；`modules/ST/soc/stm32/h7/CSConfig.cs` 增 `STM32H7_RNG`；`modules/ST/soc/stm32/h7/native/{include/stm32h7_variant.h,include/stm32h7_rng.h,chip/stm32h7_clock_common.c,chip/stm32h7_start.c,chip/stm32h7xx_hal_conf.h,chip/CMakeLists.txt,chip/typed/stm32h7_rng.c}`（`CMakeLists.txt` 明确省略 `stm32h7xx_hal_rng_ex.c`）；新增 `nuttx/tools/CSConfig/Tests/RngFamilyChecks.cs` 并同步更新 `BlockFamilyChecks.cs:62-99`。 | `RngFamilyChecks.cs`（含 `AlsoSupport` 指纹恒等 Gate 1 用例）、`BlockFamilyChecks.cs`、`Gfx2dFamilyChecks.cs`、`HardwareContractsChecks.cs`、`H723FmcSdramChecks.cs`、`H723UsbChecks.cs`、`BootArtifactsChecks.cs`、`OspiFlashChecks.cs` 与 `check_architecture_boundaries.py` 全绿。 |
| **RNG-WP3**：双板启用 + 回归基线同步 + `rng_test` 真板应用 + 实板验证 | `modules/ICS/boards/{ics-stm32h743xi,ics-stm32h723zg}/devicetree/board.cs` 各加 1 行 `new Rng("rng0", H7xx.RNG)` + `Alias.Optional("rng", "rng0")`；同步更新 `nuttx/tools/CSConfig/Tests/BootArtifactsChecks.cs`（`38 -> 39`、`g_os_drv_priv_stm32h7_rng_driver[1u]`、精确 DTB 字节数与 `g_os_resource_pool`/`g_os_config_arena` 余量）与 `nuttx/tools/CSConfig/Tests/OspiFlashChecks.cs`（`38u -> 39u`）；新增 `apps/testing/typed_rng_test/{CMakeLists.txt,CSConfig.cs,Kconfig,Make.defs,Makefile,typed_rng_test_main.c}`；在双板 `configs/nsh.csconfig` 按需启用 `TESTING_TYPED_RNG_TEST`。 | `BootArtifactsChecks.cs` 与 `OspiFlashChecks.cs` 全绿；H743 + H723 双板 Ninja 零警告编译、`.su` 栈帧 `< 128 B`、真板 `rng_test all`（含 Monobit / $\chi^2$ / 熵值 / 吞吐 / 并发 / 双型号能力位）全绿通过。 |
