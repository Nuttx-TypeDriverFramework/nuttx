# 强类型硬件流式 CRC 加速外设族（`OS_FAMILY_CRC`）与 STM32H7 CRC 设计规范

> **文档状态**：**DESIGN DRAFT v2（已 100% 闭环 Gate A Round 1 双独立评审全部 15 项意见，待 Round 2 签收）**  
> **对齐基线**：[PRODUCT-ARCHITECTURE.md](../PRODUCT-ARCHITECTURE.md)、[v2-requirements.md](../v2-requirements.md)（DEC-1..17）、[nuttx/AGENTS.md](../../../../AGENTS.md)、[designs/devicetree-dsl-v3.md](devicetree-dsl-v3.md)（DSL v3）  
> **锁定框架标识**：**`OS_FAMILY_CRC = 23u`**（`nuttx/include/nuttx/typed/types.h`：`19u=JPEG, 20u=INPUT, 21u=RTC, 22u=WDT, 23u=CRC`）、**`OS_DOMAIN_CRC = 16u`**（已在 `types.h:60` 预留）、启动层级 **`OS_INIT_LEVEL_BUS = 30u`**、卸载秩 **`TeardownOrder = 50`**、`IsSessionParked = true`  
> **核心原则**：**调用方自持 32 B 流状态（零堆热路径、零会话池硬顶、零跨块锁持有）、数学证明的 `REV_OUT` 状态域不变量（消除多任务交错静默坏包）、4 KB 抢占分片 + 强异常原子回滚、零 `void*` 100% 跨 ISA 中立 API、100% ST 官方 `HAL_CRC_*`（零裸寄存器写入）、零 `boot.c`/`dtb_decode.c`/`NuttXFamilyRegistry.cs` 改动**。

---

## 0. Gate A Round 1 → v2 评审闭环矩阵

Round 1 评审基线：Auditor #2（`6b090a67`，STM32H7 `HAL_CRC` 与 `REV_OUT` 数学）**`9.7 / 10 APPROVE`**（0 P0, 0 P1, 2 P2, 2 P3）；Auditor #1（`4813bfc1`，公开契约、并发与 DSL v3）**`8.7 / 10 REQUEST_CHANGES`**（0 P0, 5 P1, 5 P2, 3 P3）。全部 **15 项**意见均已在 v2 精准闭环：

| ID | 级别 | 问题摘要 | v2 落点 | 具体修复 |
| --- | :---: | --- | --- | --- |
| **A1-P1-1** | **P1** | 多片循环缺每片入口 `deadline` 检查及 `OS_DEADLINE_IMMEDIATE` 语义未定 | §3.3 | 每片入口（含 slice 0）校验有限 `deadline` 超期返 `OS_TIMEOUT`（回滚 `stream` + 递增 `timeout_count`）；`OS_DEADLINE_IMMEDIATE` 每片非阻塞 `trywait`，遇竞争回滚 `stream` 返 `OS_BUSY`（对齐 `core.c:674`） |
| **A1-P1-2** | **P1** | `os_crc_close` / `abort` 锁序未与 `gfx2d.c` 对齐（`lifecycle_lock` 内排空会堵兄弟会话） | §3.3 | 完全对齐 `gfx2d.c:1831-2005`：`active_ops` 排空（`close_waiter->sem` + `poster_claiming`）在 **`lifecycle_lock` 之外** 执行；引入 `close_in_progress`（并发关返 `OS_BUSY`）与超时重试不变量；明确 `g_crc_registry.lock < priv->lock`；每片获取 `hw_lock` 前后双检 `closing \|\| abort_seq` 并诚实说明 PI-lock 唤醒边界 |
| **A1-P1-3 / A2-P3-2** | **P1 / P3** | 无 `CUSTOM_INIT` 后端在 `len > slice_bytes` 时跨片丢失中间态 | §3.3 | 当 `(caps & OS_CRC_CAP_CUSTOM_INIT) == 0u` 时，前置统一拦截 `cfg.init != default_init \|\| stream->bytes != 0u \|\| len > slice_bytes` 返 `OS_UNSUPPORTED` |
| **A1-P1-4 / A2-P2-1** | **P1 / P2** | 缺统一 `validate_crc_config`、`stream->state` 高位越界、失败清旧 `magic`、HAL bit-31 跳过 bug | §3.3, §4.2 | 抽共享 UB-safe `validate_crc_config()`；`init`/`update`/`finish` 三处均校验配置与 `(stream->state & ~mask) == 0u`；`stream_init` 入口先 `memset(stream, 0)`，各 API 入口清零非空出参；`stm32h7_crc.c` 入口 `init_state &= mask` 并拦截 ST HAL `stm32h7xx_hal_crc_ex.c:92,111` bit-31 跳过缺陷 |
| **A1-P1-5** | **P1** | 32-bit x86 SysV 下 `os_crc_state` 仅 36 B（非 40 B）且缺 `_Static_assert` | §3.1, §5 | 新增 `uint32_t timeout_count` 使 `sizeof(os_crc_state) == 40u` 跨 ARM ILP32 / x86-32 SysV / LP64 恒等（零填充）；同步补 `os_crc_info` (`24u`) 与 `os_crc_state` (`40u`) `_Static_assert` 并填满 `os_crc_dev` 4 B 空洞（保持 272 B / 288 B） |
| **A1-P2-1 / A2-P3-1** | P2 / P3 | `OS_CRC_CAP_REFLECT_OUT` 永不被族层消费（死能力位） | §1.2, §3.1, §4.1 | Delete-First 直接删除 `OS_CRC_CAP_REFLECT_OUT`，`os_crc_caps` 收敛为 3 个有效能力位 |
| **A1-P2-2** | P2 | `CRC-WP1` 漏 `API-INDEX.md` 重生成与 `check_typed_doc_symbols.py` | §7.2 | `CRC-WP1` 增补 `generate_typed_api_index.py`（含 `--check`）与 `check_typed_doc_symbols.py` 门禁 |
| **A1-P2-3** | P2 | 缺 `os_crc_register_device()` / `os_crc_family_reset()` 细节与 3 条存储 `_Static_assert` | §3.2 | 补齐注册全量 fail-closed 校验、`family_reset` 完整清理序与全部 5 条 `_Static_assert` |
| **A1-P2-4** | P2 | 缺 `Crc.Support`、`CrcFamily.Max`、`Crc.Resources` 声明及 `MergeCapacity` 溢出防护 | §6.1, §6.2 | 补齐 `Crc.Support` / `CrcFamily.Max`、显式 `("clock", ...)` + `("clock-gate", ...)` 双 Claim 与 `ulong` 累加防溢出 `OSCFG_VALUE_RANGE` |
| **A1-P2-5** | P2 | 缺 ISR 安全表、单流并发所有权规则与遥测计数语义 | §3.3 | 明确列全 ISR-safe vs 线程专用 API、单 `os_crc_stream` 非并发写契约与 6 项遥测计数触发条件 |
| **A2-P2-2 / A2-P3-2** | P2 / P3 | `stm32h7_crc.h` 缺 `#ifdef USE_HAL_DRIVER`；`probe()` 异常路径时钟与 `hcrc.Instance`；Tier-2 同步 `InitValue` | §4.2 | 补齐 `#ifdef USE_HAL_DRIVER` 守卫、`probe()` 预置 `hcrc.Instance` 及失败路径 `os_device_clock_disable` + `memset`；Tier-2 同步写 `st->hcrc.Init.InitValue = init_state` |
| **A1-P3-1..3** | P3 | 公开注释泄私有宏名；未区非法位宽 vs 不支持硬件位宽；`os_crc_config` 禁 `memcmp` 提示 | §3.1, §7.1 | 改为不透明注释；明确区分 `0`/`33`（`OS_INVALID_ARGUMENT`）与 `12`（`OS_UNSUPPORTED`）并补全全部负例；明示 `os_crc_config` 含 1 B 尾填充禁止 `memcmp` |

---

## 1. 产品定位、正交边界与跨 SoC 可移植性

### 1.1 职责边界与铁律落位

`OS_FAMILY_CRC` 专注**硬件加速循环冗余校验**（单次与多任务交错流式计算），覆盖 Modbus RTU（CRC-16）、DTB/OTA/ZIP/Ethernet（CRC-32 IEEE）、iSCSI/ext4/Btrfs（CRC-32C）、AUTOSAR/XMODEM（CRC-16-CCITT）、SMBus（CRC-8）、SD/MMC CMD（CRC-7）及自定义多项式，不承担密码学哈希（SHA/HMAC 属未来 `CRYPTO/HASH` 族）或 DMA 自动后台流控（硬件 CRC 为同步单字 4-cycle 寄存器引擎，CPU 喂数即可达百 MB/s 级吞吐，避免无意义的 DMA 通道争用与 D-Cache 同步开销）。

| 工程铁律 | 本设计落位 |
| --- | --- |
| **第一性原理 & 纯声明式真相** | `board.cs` 仅需 **1 行** `new Crc("crc0", H743.CRC)` + `Alias.Optional("crc", "crc0")`；0 GPIO、0 IRQ、0 DMA、无需传 `ClockPlan`；`CRC_BASE = 0x58024C00` 与 `AHB4` `RCC_AHB4ENR_CRCEN`（bit 19）由 `Stm32H7BaseRoutes.CommonCrc` 自动推导。 |
| **零防呆标志 & 零 `void*`** | 字节缓冲统一 `const uint8_t *data, size_t len`；`os_crc_config` 为规范 16 B 数学六元组（无与 `preset` 二重真相冲突，无须手工清零的 `_reserved`）；`os_crc_stream` 内置 32 位私有校验标签拦截未初始化栈变量；分片遇 `OS_BUSY`/`OS_TIMEOUT`/`OS_CANCELLED`/`OS_IO_ERROR` 按**强原子语义**回滚不污染 `stream`。 |
| **绝对正交 & 平台零侵入** | 公开头零 ST/ISA 概念与 `#ifdef`；`boot.c`、`dtb_decode.c`、`NuttXFamilyRegistry.cs` 与上游 NuttX 核心 **0 行改动**；`CrcFamily` 通过 `NuttXFamilyRegistry` 反射自动发现。 |
| **优先官方 HAL，零裸寄存器** | `stm32h7_crc.c` **100% 调用 ST 官方 `HAL_CRC_Init` / `HAL_CRC_Calculate` / `HAL_CRC_Accumulate` / `HAL_CRC_DeInit` / `__HAL_CRC_INITIALCRCVALUE_CONFIG`** 与 `os_device_clock_enable/disable`（经 `stm32h7_rcc` → 加锁 `stm32h7_ll_bus_clock_control`）；零手写裸寄存器位域操作。 |
| **资源树 & CSConfig 优先** | ① 唯一软件调优参数 `CONFIG_OS_CRC_SLICE_BYTES`（默认 `4096`，范围 `64..65536`）声明于 `nuttx/drivers/typed/crc/{CSConfig.cs,Kconfig}`，零孤儿 `OS_CFG_*` 宏；② 零 `static g_*[MAX_N]` 数组（族层 `os_typed_registry` + `g_os_crc_devs[EXACT_N]`，底层 `OS_DRIVER_WITH_PRIV`）；③ 无限多会话（控制面 `open` 调 `os_typed_zalloc`，热路径 0 堆分配）。 |

### 1.2 跨 SoC 映射矩阵

| 抽象能力 | STM32H7 `CRC` | NXP i.MX RT `DCP/CRC` | ESP32 `ROM/CRC` | RISC-V / PowerPC / Host Mock |
| --- | --- | --- | --- | --- |
| `width_mask` | `{7, 8, 16, 32}` | `{16, 32}` | `{8, 16, 32}` | 任意 `1..32`（软件参考模型） |
| `OS_CRC_CAP_CUSTOM_POLY` | 支持（`CRC->POL`） | 按型号报告 | 按型号报告 | 完整支持 |
| `OS_CRC_CAP_CUSTOM_INIT` | 支持（`CRC->INIT`） | 支持 | 支持 | 完整支持 |
| `OS_CRC_CAP_REFLECT_IN` | 支持（`REV_IN = BYTE`） | 支持 | 支持 | 完整支持 |
| `reflect_out` & `xor_out` | 族层 `finish()` 统一 O(1) 执行 | 同左（跨芯片 100% 一致） | 同左 | 同左 |

---

## 2. 数学模型与 `REV_OUT` 流式保存/恢复形式化证明

### 2.1 Rocksoft / RevEng 规范参数化模型

任意宽度 $W \in [1, 32]$ 的标准 CRC 由六元组 $(W, P, I, X, \text{refIn}, \text{refOut})$ 唯一确定（记掩码 $M_W = 2^W - 1$）：
- $P \in [1, M_W]$ 为**正常（非反转、隐含 $x^W$）**生成多项式，且必为奇数（$P \bmod 2 = 1$）；
- $I \in [0, M_W]$ 为**未反转（MSB-first 域）**的初始移位寄存器值（与 Greg Cook RevEng 目录完全一致，含非回文初值算法如 `CRC-16/A` $I=\texttt{0xC6C6}$ 与 `CRC-16/RIELLO` $I=\texttt{0xB2AA}$）；
- 字节流 $b_0, b_1, \dots, b_{n-1}$ 经有限状态转移 $R_{k+1} = \delta_{W,P,\text{refIn}}(R_k, b_k)$ 推进内部 $W$ 位移位寄存器 $R \in [0, M_W]$（若 $\text{refIn}=\text{true}$，先对每字节执行 8 位位反转再 MSB-first 移入）；
- 终态输出：
  $$\text{CRC}(b_0 \dots b_{n-1}) = \bigl((\text{refOut} \;?\; \operatorname{bitrev}_W(R_n) : R_n) \oplus X\bigr) \mathbin{\&} M_W$$

### 2.2 STM32H7 `REV_OUT` 硬件非对称性与流式坏包证明

STM32H7 CRC 单元（RM0433 §27.3.1 / RM0468 §27.3.1）存在**关键硬件非对称性**：`CRC->INIT` 在 `CRC_CR.RESET=1` 时向内部 $W$ 位 LFSR 装载**未反转**状态 $R_k$；而 `REV_OUT=1` 位于 `CRC->DR` 读通路组合逻辑上，读出值为 $\operatorname{bitrev}_W(R_{k+1}) \neq R_{k+1}$。以 `"1234"` + `"56789"` 两块流式输入为例（经脚本逐位验证）：

| 算法 | 块 1 内部态 $R_1$ | `REV_OUT=1` 读 `DR` | 正确恢复 `INIT = R_1` 终值 | 错误恢复 `INIT = DR` 终值 |
| --- | --- | --- | --- | --- |
| `CRC-32/IEEE` | `0x3AF83826` | `0x641C1F5C` | **`0xCBF43926`**（PASS） | `0xCFA05E69`（**静默损坏**） |
| `CRC-16/MODBUS` | `0x5D0C` | `0x30BA` | **`0x4B37`**（PASS） | `0x3DE2`（**静默损坏**） |

### 2.3 本设计的不变量解法（Canonical Un-Reflected State）

硬件**始终置 `OutputDataInversionMode = CRC_OUTPUTDATA_INVERSION_DISABLE`（`REV_OUT = 0`）**，仅在 `os_crc_stream_finish()` 末尾执行一次 $\operatorname{bitrev}_W(R) \oplus X$：
1. **领域同构零开销**：`CRC->DR`、`CRC->INIT` 与 `stream->state` 严格同处于未反转域 $R \in [0, M_W]$，分片/跨任务切换零软件反演；
2. **免疫跨芯片 `REV_OUT` 位宽差异**：彻底规避不同 MCU 在 $W \in \{7, 8, 16\}$ 时 `REV_OUT=1` 按 32 位还是按 $W$ 位反转的硅片差异；
3. **无锁 O(1) 终结与中段快照**：`os_crc_stream_finish(const os_crc_stream *stream, uint32_t *out_crc)` 无需句柄与设备锁，支持中段非破坏性窥视当前摘要；
4. **0 字节输入完备一致**：空串 `""` 经 `stream_init -> finish`、`stream_init -> update(0) -> finish` 与 `compute(len=0)` 均精确返回 $((\text{refOut} \;?\; \operatorname{bitrev}_W(I) : I) \oplus X) \mathbin{\&} M_W$（如 `CRC-16/A("") = 0x6363`、`CRC-32/IEEE("") = 0x00000000`）。

### 2.4 内置标准预设与权威校验向量（`"123456789"`）

| 枚举常量 (`os_crc_preset`) | 值 | $W$ | `poly` | `init` | `refIn` | `refOut` | `xor_out` | Check(`"123456789"`) | Empty(`""`) |
| --- | :---: | :---: | --- | --- | :---: | :---: | --- | --- | --- |
| `OS_CRC_PRESET_CRC32_IEEE` | `1u` | 32 | `0x04C11DB7` | `0xFFFFFFFF` | `true` | `true` | `0xFFFFFFFF` | **`0xCBF43926`** | `0x00000000` |
| `OS_CRC_PRESET_CRC32C_CASTAGNOLI` | `2u` | 32 | `0x1EDC6F41` | `0xFFFFFFFF` | `true` | `true` | `0xFFFFFFFF` | **`0xE3069283`** | `0x00000000` |
| `OS_CRC_PRESET_CRC32_MPEG2` | `3u` | 32 | `0x04C11DB7` | `0xFFFFFFFF` | `false` | `false` | `0x00000000` | **`0x0376E6E7`** | `0xFFFFFFFF` |
| `OS_CRC_PRESET_CRC16_MODBUS` | `4u` | 16 | `0x8005` | `0xFFFF` | `true` | `true` | `0x0000` | **`0x4B37`** | `0xFFFF` |
| `OS_CRC_PRESET_CRC16_CCITT_FALSE` | `5u` | 16 | `0x1021` | `0xFFFF` | `false` | `false` | `0x0000` | **`0x29B1`** | `0xFFFF` |
| `OS_CRC_PRESET_CRC16_XMODEM` | `6u` | 16 | `0x1021` | `0x0000` | `false` | `false` | `0x0000` | **`0x31C3`** | `0x0000` |
| `OS_CRC_PRESET_CRC8_SMBUS` | `7u` | 8 | `0x07` | `0x00` | `false` | `false` | `0x00` | **`0xF4`** | `0x00` |
| `OS_CRC_PRESET_CRC7_MMC` | `8u` | 7 | `0x09` | `0x00` | `false` | `false` | `0x00` | **`0x75`** | `0x00` |

---

## 3. 公开 C API、后端契约与并发不变量

### 3.1 公开应用头文件（`nuttx/include/nuttx/typed/crc.h`）

```c
#ifndef __INCLUDE_NUTTX_TYPED_CRC_H
#define __INCLUDE_NUTTX_TYPED_CRC_H

#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct os_device_desc;

typedef struct os_crc
{
  uint32_t v; /* (generation << 16) | session_id */
} os_crc;

_Static_assert(sizeof(os_crc) == 4u, "os_crc handle must be 4 bytes");
#define OS_CRC_INVALID ((os_crc){ 0u })

typedef struct os_crc_alias
{
  const char *name;
  bool        optional;
} os_crc_alias;

#define OS_CRC_WIDTH_BIT(bits) (UINT32_C(1) << ((uint32_t)(bits) - 1u))

typedef enum os_crc_caps
{
  OS_CRC_CAP_NONE        = 0u,
  OS_CRC_CAP_CUSTOM_POLY = 1u << 0, /* Programmable polynomial */
  OS_CRC_CAP_CUSTOM_INIT = 1u << 1, /* Programmable initial LFSR state */
  OS_CRC_CAP_REFLECT_IN  = 1u << 2  /* Byte-wise input bit reflection */
} os_crc_caps;

typedef enum os_crc_preset
{
  OS_CRC_PRESET_CRC32_IEEE        = 1u,
  OS_CRC_PRESET_CRC32C_CASTAGNOLI = 2u,
  OS_CRC_PRESET_CRC32_MPEG2       = 3u,
  OS_CRC_PRESET_CRC16_MODBUS      = 4u,
  OS_CRC_PRESET_CRC16_CCITT_FALSE = 5u,
  OS_CRC_PRESET_CRC16_XMODEM      = 6u,
  OS_CRC_PRESET_CRC8_SMBUS        = 7u,
  OS_CRC_PRESET_CRC7_MMC          = 8u
} os_crc_preset;

typedef enum os_crc_error_detail
{
  OS_CRC_ERR_NONE                 = 0u,
  OS_CRC_ERR_INVALID_PRESET       = 1u,
  OS_CRC_ERR_INVALID_WIDTH        = 2u,
  OS_CRC_ERR_EVEN_POLY            = 3u,
  OS_CRC_ERR_POLY_RANGE           = 4u,
  OS_CRC_ERR_VALUE_RANGE          = 5u,
  OS_CRC_ERR_UNINITIALIZED_STREAM = 6u,
  OS_CRC_ERR_UNSUPPORTED_FEATURE  = 7u,
  OS_CRC_ERR_HW_FAILURE           = 8u
} os_crc_error_detail;

static inline os_crc_error_detail os_crc_result_detail(os_result res)
{
  return res.domain == OS_DOMAIN_CRC
           ? (os_crc_error_detail)res.detail
           : OS_CRC_ERR_NONE;
}

/* Canonical 16-byte mathematical CRC specification (1-byte tail padding:
 * compare fields individually; do NOT compare os_crc_config via memcmp()).
 */
typedef struct os_crc_config
{
  uint32_t poly;        /* Normal (implicit x^W) polynomial; odd and <= (2^W - 1) */
  uint32_t init;        /* Un-reflected initial LFSR state; <= (2^W - 1) */
  uint32_t xor_out;     /* Final XOR mask applied after optional reflect_out; <= (2^W - 1) */
  uint8_t  width_bits;  /* Polynomial degree W in [1..32] (must match info.width_mask) */
  bool     reflect_in;  /* Reverse bit order of each input byte (LSB-first) */
  bool     reflect_out; /* Reverse bit order of final W-bit digest before xor_out */
} os_crc_config;

_Static_assert(sizeof(os_crc_config) == 16u, "os_crc_config must be 16 bytes");

/* Caller-owned 32-byte streaming context (zero heap, zero session pool cap).
 * Do not mutate fields directly; initialize with os_crc_stream_init().
 */
typedef struct os_crc_stream
{
  uint64_t      bytes; /* Cumulative bytes accumulated */
  os_crc_config cfg;   /* Immutable stream parameters */
  uint32_t      state; /* Canonical un-reflected W-bit LFSR state R */
  uint32_t      magic; /* Internal validity tag (managed by os_crc_stream_init) */
} os_crc_stream;

_Static_assert(sizeof(os_crc_stream) == 32u, "os_crc_stream must be 32 bytes");

typedef struct os_crc_info
{
  uint32_t width_mask;   /* Bitmask of OS_CRC_WIDTH_BIT(w) for w in 1..32 */
  uint32_t caps;         /* Bitmask of os_crc_caps */
  uint32_t default_poly; /* Hardware default polynomial */
  uint32_t default_init; /* Hardware default init value */
  uint32_t clock_hz;     /* Bus/engine clock in Hz (0 if host mock / unknown) */
  uint32_t slice_bytes;  /* Max bytes per hw_lock acquisition (CONFIG_OS_CRC_SLICE_BYTES) */
} os_crc_info;

_Static_assert(sizeof(os_crc_info) == 24u, "os_crc_info must be 24 bytes");

typedef struct os_crc_state
{
  uint64_t total_bytes;
  uint64_t op_count;
  uint64_t slice_count;
  uint32_t open_sessions;
  uint32_t error_count;
  uint32_t cancel_count;
  uint32_t timeout_count;
} os_crc_state;

_Static_assert(sizeof(os_crc_state) == 40u, "os_crc_state must be 40 bytes");

/* Shared multi-session lifecycle (thread-only except os_crc_abort) */
os_result os_crc_open(const os_crc_alias *alias, os_crc *out);
os_result os_crc_open_path(const char *path, os_crc *out);
os_result os_crc_open_device(const struct os_device_desc *dev, os_crc *out);
os_result os_crc_close(os_crc crc, os_deadline deadline);
os_result os_crc_abort(os_crc crc);
os_result os_crc_get_info(os_crc crc, os_crc_info *out);
os_result os_crc_get_state(os_crc crc, os_crc_state *out);

/* Preset lookup & pure lock-free stream init / finish (ISR-safe) */
os_result os_crc_config_from_preset(os_crc_preset preset,
                                    os_crc_config *out_cfg);
os_result os_crc_stream_init(os_crc_stream *stream,
                             const os_crc_config *cfg);
os_result os_crc_stream_finish(const os_crc_stream *stream,
                               uint32_t *out_crc);

/* Preemption-sliced hardware accumulation & one-shot convenience (thread-only) */
os_result os_crc_stream_update_timed(os_crc crc,
                                     os_crc_stream *stream,
                                     const uint8_t *data,
                                     size_t len,
                                     os_deadline deadline);
os_result os_crc_compute_timed(os_crc crc,
                               const os_crc_config *cfg,
                               const uint8_t *data,
                               size_t len,
                               uint32_t *out_crc,
                               os_deadline deadline);

static inline os_result os_crc_stream_update(os_crc crc,
                                             os_crc_stream *stream,
                                             const uint8_t *data,
                                             size_t len)
{
  return os_crc_stream_update_timed(crc, stream, data, len, OS_DEADLINE_INFINITE);
}

static inline os_result os_crc_compute(os_crc crc,
                                       const os_crc_config *cfg,
                                       const uint8_t *data,
                                       size_t len,
                                       uint32_t *out_crc)
{
  return os_crc_compute_timed(crc, cfg, data, len, out_crc, OS_DEADLINE_INFINITE);
}

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_CRC_H */
```

### 3.2 后端契约、注册/重置纪律与存储头（`backend/crc.h` & `backend/crc_storage.h`）

```c
/* nuttx/include/nuttx/typed/backend/crc.h */
typedef struct os_crc_family_config_t
{
  uint32_t flags; /* Reserved (0); ISO C11 non-empty struct */
} os_crc_family_config_t;

typedef struct os_crc_backend_ops
{
  /* Optional; thread context serialized under lifecycle_lock (open_count 0->1 / 1->0) */
  os_result (*session_open)(os_crc_backend *backend);
  void      (*session_close)(os_crc_backend *backend);

  /* Required; thread context serialized under hw_lock (PI mutex):
   * Load un-reflected init_state (masked to cfg->width_bits), accumulate
   * data[0..len-1] (0 < len <= slice_bytes), and write resulting un-reflected
   * W-bit LFSR state to *out_state. MUST NOT apply reflect_out or xor_out.
   */
  os_result (*accumulate)(os_crc_backend *backend,
                          const os_crc_config *cfg,
                          uint32_t init_state,
                          const uint8_t *data,
                          size_t len,
                          uint32_t *out_state);
} os_crc_backend_ops;

struct os_crc_backend
{
  const os_crc_backend_ops *ops;
  os_crc_info               info;  /* Core fills slice_bytes; validates width_mask & caps */
  struct os_crc_dev        *owner; /* Bound by os_crc_register_device() */
};

os_result os_crc_register_device(const os_device_desc *dev,
                                 os_crc_backend *backend);
void      os_crc_family_reset(void);
```

- **`os_crc_register_device()` Fail-Closed 校验**：
  1. 拒 `dev == NULL || dev->runtime == NULL || dev->family_config == NULL || dev->family != OS_FAMILY_CRC || backend == NULL || backend->ops == NULL || backend->ops->accumulate == NULL`（`OS_INVALID_ARGUMENT`）；
  2. 拒 `fcfg->flags != 0u || backend->info.width_mask == 0u || (backend->info.caps & ~CRC_KNOWN_CAPS_MASK) != 0u`（`OS_CONFIG_CONFLICT`，`CRC_KNOWN_CAPS_MASK = CUSTOM_POLY | CUSTOM_INIT | REFLECT_IN`）；若 `!(caps & CUSTOM_POLY)` 则额外校验 `default_poly` 为奇数且匹配至少一个受支持位宽；
  3. 拒 `backend->owner != NULL && backend->owner != d` 及 `d->initialized && d->open_count > 0u`（`OS_BUSY`）；
  4. 初始化 `priv->lock`、`priv->lifecycle_lock`、`priv->hw_lock`，设置 `d->info = backend->info; d->info.slice_bytes = CONFIG_OS_CRC_SLICE_BYTES; backend->owner = d;`，挂载 `os_typed_reg_add(&g_crc_registry, &priv->reg_node)`（任一步失败回滚已初始化锁与 `owner`）。
- **`os_crc_family_reset()` 清理序**（对齐 `gfx2d.c:1395-1464`）：`os_typed_reg_reset(&g_crc_registry)` 并清零 `g_crc_next_session_id/gen`；逐设备在 `priv->lock` 下摘除 `sessions_head`、记录 `was_open = (d->open_count > 0u)`、置 `initialized = false / open_count = 0`，锁外按需调 `hw->ops->session_close(d->hw)`、逐个 `os_typed_free(s)`、清 `d->hw->owner = NULL`、销毁 `hw_lock` 与 `lifecycle_lock` 并清 `registered = false`。
- **`backend/crc_storage.h` 静态断言**：受 `#ifndef OS_TYPED_ALLOW_STORAGE_HEADERS` 守卫，强制 3 条编译期断言：① `CONFIG_OS_CRC_SLICE_BYTES >= 64u && <= 65536u`；② `sizeof(((struct os_crc_dev *)0)->sync_storage) == 24u * sizeof(uint64_t)`；③ `offsetof(struct os_crc_dev, sync_storage) % _Alignof(uint64_t) == 0u`；`crc.c` 另含 2 条断言：`sizeof(crc_sync_priv) <= sizeof(sync_storage)` 与 `_Alignof(crc_sync_priv) <= _Alignof(uint64_t)`。

### 3.3 运行期并发、锁层次、截止期与校验不变量

1. **单调锁层次（零死锁，严格对齐 `gfx2d.c`）**：
   `lifecycle_lock` (`os_typed_pi_lock`) `<` `hw_lock` (`os_typed_pi_lock`) `<` `g_crc_registry.lock` (`spinlock_t`) `<` `priv->lock` (`spinlock_t`)。
   - `os_crc_abort` / `os_crc_get_info` / `os_crc_get_state` / `acquire_session_op` / `os_crc_close` Phase 1 均只持 `g_crc_registry.lock < priv->lock`，不碰 `lifecycle_lock` 或 `hw_lock`。
   - **`os_crc_close(crc, deadline)` 三阶段协议**（镜像 `gfx2d.c:1831-2005`）：
     - *Phase 1*（`g_crc_registry.lock < priv->lock`）：校验 `sess->open`（否则 `OS_NOT_FOUND`）与 `!sess->close_in_progress`（否则 `OS_BUSY` 拦截并发关闭）；置 `sess->close_in_progress = true; sess->closing = true; sess->abort_seq++;`；若 `sess->active_ops > 0u`，在栈上初始化 `crc_close_waiter cw`（含 `sem` + `poster_claiming` 防 UAF 围栏）并挂 `sess->close_waiter = &cw`，随后释放两把自旋锁。
     - *Phase 2*（**完全在 `lifecycle_lock` 之外**）：若挂载了 `cw`，以 `os_typed_sem_wait_deadline(&cw.sem, deadline, OS_DOMAIN_CRC)` 排空 `active_ops`（兄弟会话 `open`/`update` 零阻塞）；若排空超时且 `still_busy`，**保留 `sess->closing = true`**、复位 `sess->close_in_progress = false` 后返回 `OS_TIMEOUT`（调用方重调 `os_crc_close` 可无缝续排）。
     - *Phase 3*：`os_typed_pi_lock_acquire(&priv->lifecycle_lock, deadline, OS_DOMAIN_CRC)`（超时则复位 `sess->close_in_progress = false` 返回错误），在 `g_crc_registry.lock < priv->lock` 下将 `sess` 从 `sessions_head` 摘除、置 `open = false / close_in_progress = false`、`d->open_count--`，锁外 `os_typed_free(sess)`，当 `open_count` 降为 `0` 时调用 `hw->ops->session_close(d->hw)` 并释放 `lifecycle_lock`。
2. **每片截止期、`OS_DEADLINE_IMMEDIATE`、取消双检与强原子回滚**：
   - `os_crc_stream_update_timed` 在栈局部 `uint32_t cur_state = stream->state` 上迭代分片（每片 `<= d->info.slice_bytes`，默认 4 KB ≈ ~30–45 µs），仅当全部字节成功处理后才一次性提交 `stream->state = cur_state; stream->bytes += len`；遇 **`OS_BUSY` / `OS_TIMEOUT` / `OS_CANCELLED` / `OS_IO_ERROR`** 任一错误均**原样保留 `stream->state` 与 `stream->bytes`**（强原子语义）。
   - **每片循环入口（含 slice 0）**顺序执行：
     1. 取消预检（`priv->lock`）：若 `sess->closing || sess->abort_seq != start_abort_seq` → 递增 `cancel_count`，返回 `OS_CANCELLED`；
     2. 有限截止期检查：若 `deadline.monotonic_ns != 0u && deadline.monotonic_ns != UINT64_MAX && os_typed_now_ns() >= deadline.monotonic_ns` → 递增 `timeout_count`，返回 `OS_TIMEOUT`；
     3. 获取 `hw_lock`：`os_typed_pi_lock_acquire(&priv->hw_lock, deadline, OS_DOMAIN_CRC)` — 当 `deadline == OS_DEADLINE_IMMEDIATE`（`monotonic_ns == 0u`）时执行非阻塞 `trywait`，遇竞争直接返回 **`OS_BUSY`**（对齐 `core.c:674`）并回滚 `stream`；若有限截止期等待超时则返回 `OS_TIMEOUT` 并递增 `timeout_count`；
     4. 持 `hw_lock` 后取消复检（`priv->lock`）：若等待期间发生 `sess->closing || sess->abort_seq != start_abort_seq`，立即释放 `hw_lock`、递增 `cancel_count` 并返回 `OS_CANCELLED`；
     5. 调用 `hw->ops->accumulate(d->hw, &stream->cfg, cur_state, data + off, slice_len, &next_state)`，随后释放 `hw_lock` 并递增 `slice_count`（若返回错误则递增 `error_count` 并中止回滚）。
   - *诚实延迟边界*：因 `os_typed_pi_lock` 阻塞等待期间不会在 `os_crc_abort()` 时被立即打断，高争用下 `abort`/`close` 的唤醒延迟受限于前方每个已入队等待者最多 1 个分片（~30–45 µs），除非调用方传入有限 `deadline`。
3. **共享校验、`!CUSTOM_INIT` 守卫、上下文契约与遥测规则**：
   - **共享 UB-safe `validate_crc_config(cfg, &mask)`**：`width_bits < 1 || width_bits > 32` → `OS_INVALID_ARGUMENT`（`OS_CRC_ERR_INVALID_WIDTH`）；`mask = (w == 32u) ? UINT32_MAX : ((UINT32_C(1) << w) - 1u)`；`(poly & 1u) == 0u` → `OS_CRC_ERR_EVEN_POLY`；`(poly & ~mask) != 0u` → `OS_CRC_ERR_POLY_RANGE`；`(init & ~mask) != 0u || (xor_out & ~mask) != 0u` → `OS_CRC_ERR_VALUE_RANGE`。
   - **入口清零 + 三处全检**：`os_crc_stream_init` 入口立即 `memset(stream, 0, sizeof(*stream))`（即便校验失败也彻底清除旧 `magic`）；所有非空出参（`*out` / `*out_cfg` / `*out_crc`）在校验前均清零（`open*` 置 `OS_CRC_INVALID`）；`stream_update_timed` 与 `stream_finish` 均校验私有魔数、重跑 `validate_crc_config()` 并校验 **`(stream->state & ~mask) == 0u`**（拦截手工篡改高位，返 `OS_INVALID_ARGUMENT` / `OS_CRC_ERR_VALUE_RANGE`）。
   - **硬件能力前置校验（含 `!CUSTOM_INIT` 跨片防护）**：在 `len == 0u` 短路**之前**校验 `width_mask`（不支持的合法位宽如 `12` 返 `OS_UNSUPPORTED` / `OS_CRC_ERR_UNSUPPORTED_FEATURE`）、`CUSTOM_POLY`、`REFLECT_IN`，以及当 `(d->info.caps & OS_CRC_CAP_CUSTOM_INIT) == 0u` 时强制拒 **`stream->cfg.init != d->info.default_init || stream->bytes != 0u || len > d->info.slice_bytes`**（返 `OS_UNSUPPORTED`）。
   - **调用上下文、流并发所有权与遥测计数**：
     - *ISR 安全*：`os_crc_config_from_preset`、`os_crc_stream_init`、`os_crc_stream_finish`、`os_crc_abort`；*仅线程态*（ISR 返 `OS_INVALID_CONTEXT`）：`os_crc_open*`、`os_crc_close`、`os_crc_get_info`、`os_crc_get_state`、`os_crc_stream_update*`、`os_crc_compute*`。
     - *流所有权*：单个 `os_crc_stream` 不可在无外部同步下被两线程并发修改；不同 `os_crc_stream`（无论共用或分持 `os_crc` 句柄）100% 并发安全。
     - *遥测语义*：`total_bytes` / `op_count` 在非空操作完整提交时递增；`slice_count` 每执行一次 `hw->ops->accumulate` 递增；`cancel_count` / `timeout_count` / `error_count` 分别在 `OS_CANCELLED` / `OS_TIMEOUT` / 硬件 `OS_IO_ERROR` 路径递增（`OS_BUSY` 属非阻塞试探不计入 `error_count` 或 `timeout_count`）。

---

## 4. STM32H7 后端实现（`stm32h7_crc.c` — 100% ST 官方 HAL）

### 4.1 硅片核实事实（STM32H743 RM0433 & STM32H723 RM0468 100% 共用）

| 物理属性 | 实查值 | 代码仓库实证 |
| --- | --- | --- |
| 寄存器基址 | `CRC_BASE = 0x58024C00UL`（`D3_AHB1PERIPH_BASE + 0x4C00UL`） | `stm32h743xx.h:2169`, `stm32h723xx.h:2170` |
| 总线门控 | `STM32H7_LL_BUS_AHB4_GRP1` (`4u`), `LL_AHB4_GRP1_PERIPH_CRC` = `RCC_AHB4ENR_CRCEN` (`0x00080000UL`, bit 19) | `stm32h7xx_ll_bus.h:208`, `stm32h7_variant.h:52`, `stm32h7_start.c:731` |
| 内核时钟 | 固定直连 `HCLK4`（`hal_periph_clk = 0UL`；H743 240 MHz / H723 275 MHz），无核时钟 MUX | `stm32h7_rcc_provider.c:273` |
| 硬件能力 | `width_mask = {7, 8, 16, 32}`、`CUSTOM_POLY \| CUSTOM_INIT \| REFLECT_IN`、`default_poly = 0x04C11DB7`、`default_init = 0xFFFFFFFF` | `stm32h7xx_hal_crc.h:178-181`, `stm32h7xx_hal_crc_ex.h:47-59` |
| 输入格式 | `CRC_INPUTDATA_FORMAT_BYTES`：ST `CRC_Handle_8` 自动按大端 4 字节打包写 `CRC->DR`（任意非对齐 `uint8_t *` 与 `len % 4 = 1/2/3` 尾字节，与 `CRC_INPUTDATA_INVERSION_BYTE` 严格正交） | `stm32h7xx_hal_crc.c:432-473` |

### 4.2 驱动头、状态机、热路径缓存与官方 HAL 调用纪律

```c
/* modules/ST/soc/stm32/h7/native/include/stm32h7_crc.h */
#ifdef USE_HAL_DRIVER
struct stm32h7_crc_driver_config
{
  CRC_TypeDef *instance; /* CRC_BASE (0x58024C00, CIntKind.UIntPtr) */
};
typedef struct stm32h7_crc_driver_config stm32h7_crc_driver_config_t;

typedef struct stm32h7_crc_priv_storage
{
  _Alignas(8) uint8_t opaque[128]; /* sizeof(stm32h7_crc_state) <= 128 B */
} stm32h7_crc_priv_storage;

OS_DRIVER_DECLARE(stm32h7_crc_driver, struct stm32h7_crc_driver_config);
#endif /* USE_HAL_DRIVER */
```

- **`stm32h7_crc_probe()`**：
  1. 校验 `dev->family == OS_FAMILY_CRC`、`dev->drv_priv != 0`、`cfg->instance == CRC`；清零 `st` 并**先赋值 `st->hcrc.Instance = cfg->instance`** 再执行任何 `HAL_CRC_*` 调用。
  2. 执行 1 µs 硅片上电自检：经 `os_device_clock_enable(dev)`（路由至 `stm32h7_rcc` → 加锁 `stm32h7_ll_bus_clock_control(STM32H7_LL_BUS_AHB4_GRP1, LL_AHB4_GRP1_PERIPH_CRC, true, false)`）开启时钟，就地配置 `st->hcrc`（32 位 `0x04C11DB7`、`INIT = 0xFFFFFFFF`、`REV_IN = BYTE`、`REV_OUT = DISABLE`、`FORMAT_BYTES`），`HAL_CRC_Init` + `HAL_CRC_Calculate` 计算 `"123456789"`，断言 `(bitrev32(dr) ^ 0xFFFFFFFFu) == 0xCBF43926u` 后**无论成功或失败均执行 `HAL_CRC_DeInit` + `os_device_clock_disable(dev)`**（失败时再 `memset(st, 0, sizeof(*st))` 并返回 `OS_IO_ERROR`）。
  3. 通过 `os_device_clock_rate_hz(dev, 0u, &hz)`（回落 `HAL_RCC_GetHCLKFreq()`）填充 `info.clock_hz`，调用 `os_crc_register_device(dev, &st->backend)`（失败时 `memset(st, 0, sizeof(*st))`）。
- **`session_open()` / `session_close()`**：
  - `session_open`：`os_device_clock_enable(st->dev)`，`st->clock_enabled = true`，`st->hw_configured = false`，`__HAL_CRC_RESET_HANDLE_STATE(&st->hcrc)`，`st->hcrc.InputDataFormat = CRC_INPUTDATA_FORMAT_BYTES`。
  - `session_close`：若 `st->clock_enabled`，调用 `HAL_CRC_DeInit(&st->hcrc)` + `os_device_clock_disable(st->dev)`，`st->clock_enabled = false`，`st->hw_configured = false`。
- **`accumulate()` 三级零冗余快径**（100% 官方 HAL，入口先 `init_state &= mask;` 纵深防御）：
  1. **同流连续片快径**（`hw_configured && width == last_width && poly == last_poly && reflect_in == last_reflect_in && init_state == last_state`）：零寄存器重配、零 `RESET`，直接 `HAL_CRC_Accumulate(&st->hcrc, (uint32_t *)(uintptr_t)data, (uint32_t)len)`；
  2. **同多项式换流快径**（仅 `init_state != last_state`）：同步写 `st->hcrc.Init.InitValue = init_state;` 与 `__HAL_CRC_INITIALCRCVALUE_CONFIG(&st->hcrc, init_state);`，随后 `HAL_CRC_Calculate(...)`（内部自动执行 `__HAL_CRC_DR_RESET` 装载 `DR = INIT`）；
  3. **换多项式/位宽/反转配置路径**：就地改写 `st->hcrc.Init.*`（`DefaultPolynomialUse = DISABLE`、`DefaultInitValueUse = DISABLE`、`GeneratingPolynomial = cfg->poly`、`CRCLength = map_width(cfg->width_bits)`、`InitValue = init_state`、`InputDataInversionMode = reflect_in ? BYTE : NONE`、`OutputDataInversionMode = DISABLE`），调用 `HAL_CRC_Init(&st->hcrc)`（注：族层 `validate_crc_config()` 已拦截所有 `(poly & ~mask) != 0u`，顺带彻底封堵 ST HAL `HAL_CRCEx_Polynomial_Set` 在 `stm32h7xx_hal_crc_ex.c:92,111` 跳过 bit 31 的硅片库缺陷！若 `HAL_CRC_Init` 仍失败，立即 `__HAL_CRC_RESET_HANDLE_STATE(&st->hcrc); st->hw_configured = false;` 防止状态卡死在 `HAL_CRC_STATE_BUSY`），随后调用 **`HAL_CRC_Calculate(...)`**（确保变更 `POLYSIZE`/`REV_IN` 后必定触发 `CRC_CR_RESET`）；
  4. 写回 `*out_state = st->last_state = (dr & mask);`。
- **HAL 构筑开关与吞吐预估**：`stm32h7xx_hal_conf.h` 在 `#ifdef CONFIG_STM32H7_CRC` 下定义 `HAL_CRC_MODULE_ENABLED` 并 `#include <stm32h7xx_hal_crc.h>`；`native/chip/CMakeLists.txt` 编译 `typed/stm32h7_crc.c`、`stm32h7xx_hal_crc.c` 与 `stm32h7xx_hal_crc_ex.c`。预期吞吐 **~90–140 MB/s**（H743 480 MHz）/ **~100–160 MB/s**（H723 550 MHz），较 `core.c` 逐位 `os_typed_crc32_ieee`（~6–10 MB/s）提速 **~12–20×**。

---

## 5. 内存布局、结构体尺寸与任务栈预算

| 结构体 / 帧 | 32-bit ARM / x86-32 SysV | 64-bit LP64 | 归属与审计结论 |
| --- | :---: | :---: | --- |
| `os_crc`（值句柄） | **4 B** | **4 B** | `_Static_assert(sizeof == 4u)` |
| `os_crc_config` | **16 B** | **16 B** | `_Static_assert(sizeof == 16u)`（1 B 尾填充，禁 `memcmp`） |
| `os_crc_stream` | **32 B** | **32 B** | `_Static_assert(sizeof == 32u)`，调用方栈安全（`< 128 B`） |
| `os_crc_info` | **24 B** | **24 B** | `_Static_assert(sizeof == 24u)`（`6 × uint32_t`） |
| `os_crc_state` | **40 B** | **40 B** | `_Static_assert(sizeof == 40u)`（`3 × u64 + 4 × u32`，零填充） |
| `struct os_crc_dev` | **272 B** | **288 B** | CSConfig `g_os_crc_devs[EXACT_N]`（`timeout_count` 填满 4 B 空洞，0 浪费） |
| `stm32h7_crc_priv_storage` | **128 B** | — | `OS_DRIVER_WITH_PRIV`（实际 `stm32h7_crc_state` ≈ 92 B） |
| `crc.c` / `stm32h7_crc.c` 单函数帧 | **< 128 B** | — | 零栈上 `CRC_InitTypeDef`/`CRC_HandleTypeDef` 临时，WP3 附 `.su` 复核 |

---

## 6. DeviceTree DSL v3 节点与 CSConfig 族包

### 6.1 族包（`nuttx/tools/CSConfig/Hosts/NuttX/Families/CrcFamily.cs`）

- 实现 `IFamilyPackage` 并声明 `public static CrcFamily Package { get; } = new();`（由 `NuttXFamilyRegistry` 反射自动发现，**零修改 `NuttXFamilyRegistry.cs`**）：
  - `FamilyKind = "crc"`、`ConfigSymbol = "OS_CRC"`、`CFamilyEnumMacro = "OS_FAMILY_CRC"`；
  - `IsSessionParked => true`、`ResetFunction => "os_crc_family_reset"`、`TeardownOrder => 50`；
  - `Support(DriverRef driver, uint maxDevices = 1, ...)`（校验 `maxDevices > 0` 与族归属，不注入 `OS_DMA`）与 `Max(uint devices, ...)`；
  - **`MergeCapacity()` 溢出安全**：在 `ulong` 中累加 `mainDevices + alsoSupport` 的 `devices` 预算，若超过 `uint.MaxValue` 报 `OSCFG_VALUE_RANGE` 而非抛出未捕获 `OverflowException`；显式 `Capacity` 小于下限时报 `OSCFG_CONFIG_MISSING`；
  - `BuildStoragePools()` 生成 `g_os_crc_devs`（`os_crc_dev`, `IsDevicePool: true`, `CFamilyEnumMacro: "OS_FAMILY_CRC"`）；
  - `public abstract record CrcNodeBase : DeviceNode, ICrcNode, IBindableDeviceNode` 显式覆写 `public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);`（遵守 DSL v3 T2 反射守卫）。

### 6.2 STM32H7 DSL v3 节点（`modules/ST/soc/stm32/h7/host/Crc.cs`）

```csharp
public sealed record Crc : CrcNodeBase
{
    private const string CrcHeader = "<arch/chip/stm32h7_crc.h>";
    private static readonly CStruct CrcDriverConfigSchema = new(
        new CType("stm32h7_crc_driver_config_t", CrcHeader),
        [new CField("instance", new CInt(0UL, CIntKind.UIntPtr))]);

    public static DriverRef DriverRef { get; } = new(
        Symbol: "stm32h7_crc_driver",
        Compatible: "st,stm32h7-crc",
        Header: CrcHeader,
        ConfigSymbol: "STM32H7_CRC",
        Family: CrcFamily.Ref,
        ConfigSchema: CrcDriverConfigSchema,
        SupportsPoll: true, SupportsIrq: false, SupportsDma: false,
        PrivStateType: new CType("stm32h7_crc_priv_storage", CrcHeader));

    public Crc(string name, CRCPeripheral instance,
        [CallerFilePath] string callerFile = "", [CallerMemberName] string callerMember = "")
        : base(name, null, callerFile, callerMember)
    {
        ArgumentNullException.ThrowIfNull(instance);
        Instance = instance;
    }

    public CRCPeripheral Instance { get; init; }
    private PartSelection? BoundPart { get; init; }
    public PartSelection Part => BoundPart ?? Instance.Part;
    public override DriverRef Driver => DriverRef;

    public override IDeviceNode Bind(NodeBindContext ctx) =>
        ctx.IsRemapOnly ? (Crc)base.Bind(ctx)
            : ((Crc)base.Bind(ctx)) with { BoundPart = Stm32H7BindHelpers.BindPart(ctx, Source, Name) };

    public override int GetHashCode() => RuntimeHelpers.GetHashCode(this);

    public override IEnumerable<ResourceUse> Resources
    {
        get
        {
            var clockCfg = new CStruct(
                Stm32H7Providers.Rcc.ConfigType,
                [
                    new CField("bus_group", new CIdent(Instance.BusGroupMacro, Stm32H7Providers.VariantHeader, Instance.BusGroupVal, CIntKind.U32)),
                    new CField("ll_bus_periph", new CIdent(Instance.BusPeriphMacro, Stm32H7Providers.LlBusHeader, Instance.BusPeriphVal, CIntKind.Hex32)),
                    new CField("hal_periph_clk", new CInt(0UL, CIntKind.U64))
                ]);
            yield return new ResourceUse(
                Stm32H7Providers.Rcc, clockCfg,
                [
                    new ResourceKey("clock", Instance.Name),
                    new ResourceKey("clock-gate", $"{Instance.BusGroupVal}:0x{Instance.BusPeriphVal:X}")
                ]);
        }
    }

    public static DriverSupport Support(
        uint maxDevices = 1,
        [CallerFilePath] string file = "",
        [CallerMemberName] string member = "") =>
        CrcFamily.Support(DriverRef, maxDevices, file: file, member: member);
    // HwConfig: { .instance = CRC_BASE }
    // Validate: Part 归属 + 路由字段非空 + ctx.Claim(("crc", Instance.Name), OSCFG_RESOURCE_CONFLICT)
}
```

### 6.3 双板声明（`ics-stm32h743xi` & `ics-stm32h723zg`）

```csharp
// Devices:
new Crc("crc0", H743.CRC),   // H723 板为 H723.CRC
// Aliases:
Alias.Optional("crc", "crc0"),
```

衍生板省略 `crc0` 时固件指纹保持 100% 不变（Gate 1），运行期 `os_crc_open(OS_ALIAS_CRC, &h)` 确定性返回 `OS_NOT_FOUND`。

---

## 7. 验证方案与独立工作包（`CRC-WP1..3`）

### 7.1 三层验证矩阵

| 层级 | 测试载体 | 必测核心用例 |
| --- | --- | --- |
| **Host C (Clang ASan)** | `nuttx/drivers/typed/tests/test_crc_family.c`（`typed_crc_family`） | ① 全部 8 个标准预设 + 非回文 `CRC-16/A` (`0xC6C6->0xBF05`) `"123456789"` 与空串 `""`；② 1/2/3/5/7 字节奇数长度、非对齐指针 `buf+1..+3`、跨分片 `4096±1` 流式一致性；③ **双流交替并发**（`CRC32_IEEE` + `CRC16_MODBUS`，均 `reflect_out=true`）与软件参考后端验证 `REV_OUT` 域不变量；④ 多片 `deadline` 超时（含 slice 0 及中途超期）、`OS_DEADLINE_IMMEDIATE` 遇竞争返 `OS_BUSY`、跨任务 `abort` 均验证**强原子回滚**；⑤ 并发 `os_crc_close()` 返 `OS_BUSY`、`close` 排空超时后重试成功、`os_crc_family_reset()` 泄漏会话清理；⑥ 严格区分非法位宽 `0`/`33`（`OS_INVALID_ARGUMENT`）与不支持硬件位宽 `12`（`OS_UNSUPPORTED`）；⑦ `!CUSTOM_INIT` 后端拒 `init != default_init` / `bytes > 0` / `len > slice_bytes`；⑧ 偶数多项式、越界 `poly`/`init`/`xor_out`、篡改 `stream->state` 高位、`stream_init` 失败清旧 `magic`、无效句柄+`len==0` 全部 fail-closed。 |
| **Host C# (CSConfig)** | `nuttx/tools/CSConfig/Tests/CrcFamilyChecks.cs` + `HardwareContractsChecks` / `BlockFamilyChecks` / `Gfx2dFamilyChecks` / `check_architecture_boundaries.py` | ① `CrcFamily` 反射自发现、`OS_FAMILY_CRC`、`IsSessionParked=true`、`TeardownOrder=50`；② `Crc` 重复实例（`OSCFG_RESOURCE_CONFLICT`）、跨芯片错配（`OSCFG_TOPOLOGY`）、`Flags != 0` / `MergeCapacity` 溢出（`OSCFG_VALUE_RANGE`）；③ `Crc.Support()` / `CrcFamily.Max()` 与衍生板省略 `crc` 保持固件指纹不变；④ 生成 `typed_firmware.c` 含 `g_os_crc_devs` 与 `g_os_drv_priv_stm32h7_crc_driver` 且 0 改动 `NuttXFamilyRegistry.cs`；⑤ `DeviceNode.GetHashCode()` 反射不变量与架构边界扫描 0 违规。 |
| **真板 NSH 实测** | `apps/testing/typed_crc_test/`（命令 `crc_test`：`info` / `vectors` / `stream` / `bench` / `all`） | ① H743 + H723 双板零警告构建与 `.su` 栈帧核验（全部 `< 128 B`）；② 真板 `crc_test all` 验证 8 预设 + `CRC-16/A`、非对齐/奇长度分块流式、双 pthread 交错压测（`CRC32_IEEE` + `CRC16_MODBUS`）；③ 64 KB 硬件 `os_crc_compute` vs 软件 `CRC32_IEEE` 逐位比对并实测 `MB/s` 与加速比。 |

### 7.2 互斥工作包拆分（可并行开发、边界零重叠）

| 工作包 | 职责与文件范围（精确清单） | 验收门禁 |
| --- | --- | --- |
| **CRC-WP1**：内核外设族运行时 + Host C ASan 单测 + 文档索引 | `nuttx/include/nuttx/typed/types.h`（仅追加 `OS_FAMILY_CRC = 23u`）；新增 `nuttx/include/nuttx/typed/{crc.h,backend/crc.h,backend/crc_storage.h}`；新增 `nuttx/drivers/typed/crc/{crc.c,family.cmake,CSConfig.cs,Kconfig}`；`nuttx/drivers/typed/{CSConfig.cs,Kconfig}` 各加 1 行 include；新增 `nuttx/drivers/typed/tests/test_crc_family.c` 并注册至 `tests/CMakeLists.txt`；运行 `nuttx/tools/generate_typed_api_index.py` 重生成 `API-INDEX.md`。**0 改动 `boot.c` / `dtb_decode.c`。** | Clang `-Wall -Wextra -Werror -fsanitize=address` 下 `ctest -R typed_crc_family` 全绿；`generate_typed_api_index.py --check` 与 `check_typed_doc_symbols.py` 全绿。 |
| **CRC-WP2**：CSConfig 族包 + STM32H7 DSL v3 + STM32H7 HAL 驱动 | 新增 `nuttx/tools/CSConfig/Hosts/NuttX/Families/CrcFamily.cs`（**0 改动 `NuttXFamilyRegistry.cs`**）；`modules/ST/soc/stm32/h7/{devicetree/STM32H7/Resources.cs,devicetree/STM32H7/STM32H7.cs,host/Stm32H7BaseRoutes.cs}` 补 `CRCPeripheral`/`CrcRoute`/`CommonCrc`；新增 `modules/ST/soc/stm32/h7/host/Crc.cs`；`modules/ST/soc/stm32/h7/CSConfig.cs` 增 `STM32H7_CRC`；新增 `modules/ST/soc/stm32/h7/native/{include/stm32h7_crc.h,chip/typed/stm32h7_crc.c}`；`stm32h7xx_hal_conf.h` 与 `native/chip/CMakeLists.txt` 接入 `HAL_CRC_MODULE_ENABLED` 及 `stm32h7xx_hal_crc{,_ex}.c`；新增 `nuttx/tools/CSConfig/Tests/CrcFamilyChecks.cs` 并同步更新 `BlockFamilyChecks.cs:62-93` 与 `Gfx2dFamilyChecks.cs:34` 断言。 | `CrcFamilyChecks.cs`、`HardwareContractsChecks.cs`、`BlockFamilyChecks.cs`、`Gfx2dFamilyChecks.cs` 与 `check_architecture_boundaries.py` 全绿。 |
| **CRC-WP3**：双板启用 + `crc_test` 真板应用 + 实板验证 | `modules/ICS/boards/{ics-stm32h743xi,ics-stm32h723zg}/devicetree/board.cs` 各加 `new Crc("crc0", H7xx.CRC)` + `Alias.Optional("crc", "crc0")`；新增 `apps/testing/typed_crc_test/{CMakeLists.txt,CSConfig.cs,Kconfig,Make.defs,Makefile,typed_crc_test_main.c}`；按需在板级 `configs/nsh.csconfig` 启用 `TESTING_TYPED_CRC_TEST`。 | H743 + H723 双板 Ninja 零警告编译、`.su` 栈帧 `< 128 B`、真板 `crc_test all` 全绿通过。 |
