# 强类型物理以太网（`OS_FAMILY_ETH`）与统一 `netdev` 薄桥设计规范

> **文档状态**：定稿设计规范（资深架构师评审定稿，可直接实施）  
> **对齐基线**：[PRODUCT-ARCHITECTURE.md](../PRODUCT-ARCHITECTURE.md)（3.1 业务走标准 POSIX Socket）、[v2-requirements.md](../v2-requirements.md)、[designs/memory-manager.md](memory-manager.md)（两张正交表 + 零自定义段 `D2_SRAM` 独立堆分配）  
> **核心标识**：`OS_FAMILY_ETH = 16u`、错误域复用 `OS_DOMAIN_NET = 12u`；MAC 控制器 Stage 30（`OS_INIT_LEVEL_BUS`），片外 PHY 器件包 Stage 40（`OS_INIT_LEVEL_EXTERNAL`）。

---

## 1. 架构总览：统一 `netdev` 薄桥 + MAC/PHY 芯片无关解耦

### 1.1 Delete-First：统一 `os_netdev_bridge`（彻底删除 `usb_net_netdev.c`）
当前 `nuttx/drivers/typed/usb/usb_net_netdev.c` 已在实板跑通 NuttX `netdev_lowerhalf_s` 零上游改动桥接，但强耦合了 `os_usb_net_port` 单槽 TX。按“零向后兼容、先删除”铁律，将其抽离升级为内核通用薄桥，**整文件删除 `usb_net_netdev.c`**：
- **新位置**：`nuttx/include/nuttx/typed/backend/netdev_bridge.h` + `nuttx/drivers/typed/net/netdev_bridge.c`；
- **共同复用者**：`OS_FAMILY_USB_NET`（`usb_net.c`）与 `OS_FAMILY_ETH`（`eth.c`）均直接内嵌 `os_netdev_bridge`，零 `void*` 侵入式回调（`OS_CONTAINER_OF`）；
- **核心能力与并发加固**：
  1. **多槽异步 TX 回收环**：支持可配置 `tx_quota`（`1..16`，内嵌 `tx_ring[16]`；USB NCM 取 `1`，ETH MAC 取 `4`）与 `tx_reclaim_poll` 回调；**锁外释放铁律**：在 `b->lock` 自旋锁内仅摘取已完成 `netpkt_t *` 到局部数组，**解锁后再循环调用 `netpkt_free()`**，杜绝锁内重入 IOB 分配器死锁；
  2. **显式队列与优先级配置**：显式配置 `rx_quota`（ETH 取 `8`、USB 取 `4`）、`lower.rxtype = NETDEV_RX_WORK` 与 **`lower.priority`**（适配 NuttX `netdev_lowerhalf` 选路 `HPWORK`/`LPWORK`）；
  3. **合并式 `LPWORK` Carrier 状态机**：ISR/工作队列调用 `os_netdev_bridge_set_carrier(b, up)` 仅更新 `desired_carrier` 并投递 `LPWORK`，消除边沿丢失与 ISR 阻塞；
  4. **条件编译多播钩子**：`.addmac` / `.rmmac` 结构体成员与回调绑定一律使用 **`#ifdef CONFIG_NET_MCASTGROUP`** 门控，保证未开多播配置时零编译错误；
  5. **统一 Host ASan 桩**：`OS_NETDEV_BRIDGE_HOST_TEST` 覆盖 `-EBUSY` 不释放 `netpkt_t`、多槽 TX 锁外回收、RX 分配失败丢弃计数与 Carrier 合并语义；
- **上游接缝不变**：仍仅调用上游既有 `netdev_lower_register/unregister/carrier_on/off/rxready/txdone`，对 `nuttx/net/` 与 `nuttx/drivers/net/` 保持**零行改动**（实施后将 [PRODUCT-ARCHITECTURE.md](../PRODUCT-ARCHITECTURE.md) 第 6 章接缝路径更新为 `drivers/typed/net/netdev_bridge.c`）。

```c
/* <nuttx/typed/backend/netdev_bridge.h> 核心零 void* 侵入式契约 */
#define OS_NETDEV_BRIDGE_MAX_TX_SLOTS 16u

typedef struct os_netdev_bridge os_netdev_bridge;

typedef struct os_netdev_bridge_ops
{
  os_result (*ifup)(os_netdev_bridge *bridge);
  void      (*ifdown)(os_netdev_bridge *bridge);
  os_result (*tx_begin)(os_netdev_bridge *bridge, uint32_t frame_len,
                        uint8_t **out_dst, uint32_t *out_token);
  os_result (*tx_commit)(os_netdev_bridge *bridge, uint32_t frame_len,
                         uint32_t token);
  void      (*tx_abort)(os_netdev_bridge *bridge, uint32_t token);
  uint32_t  (*tx_reclaim_poll)(os_netdev_bridge *bridge); /* 返回已完成槽位掩码 */
  bool      (*rx_peek)(os_netdev_bridge *bridge, const uint8_t **out_frame,
                       uint16_t *out_len, uint32_t *out_token);
  void      (*rx_consume)(os_netdev_bridge *bridge, uint32_t token, bool delivered);
#ifdef CONFIG_NET_MCASTGROUP
  os_result (*addmac)(os_netdev_bridge *bridge, const uint8_t mac[6]); /* 可选 */
  os_result (*rmmac)(os_netdev_bridge *bridge, const uint8_t mac[6]);  /* 可选 */
#endif
} os_netdev_bridge_ops;
```

### 1.2 MAC Stage 30 + 芯片无关 PHY Stage 40 精确启动时序（闭环 RMII 50 MHz 死锁）

```mermaid
flowchart LR
  RST["Stm32H7Gpio: phy_rst<br/>PF10 activeLow=true<br/>assertedInitially=false (Stage 30)"]
  MAC["Stm32H7Eth: eth0<br/>OS_FAMILY_ETH (Stage 30)<br/>开钟/配RMII与MDIO分频<br/>不跑SWR、不提前注册netdev"]
  PHY["Network.Yt8512h: phy0<br/>modules/Network/devices/yt8512h/<br/>OS_FAMILY_NONE (Stage 40)<br/>复位+验PHYID → attach_phy"]
  NET["NuttX netdev (eth0)<br/>attach_phy 时注册<br/>ifup 时跑 SWR + 启环"]
  RST -->|"CRefNode (IGpioNode)"| PHY
  MAC -->|"CRefNode (父 MDIO 总线)"| PHY
  PHY -->|"os_eth_attach_phy()"| MAC
  MAC -->|"os_netdev_bridge"| NET
```

**关键启动与电源门控规则（杜绝 `boot.c` 停钟与 RMII `SWR` 超时）**：
1. **`boot.c` 常驻时钟规则**：**`OS_FAMILY_ETH` 严禁加入 `is_session_parked_family()`**（与 `OS_FAMILY_USB_NET` / `OS_FAMILY_USB_DEV` 同属常驻型外设族：`boot.c` 不在 Stage 30 `probe()` 结束时停掉 ETH 时钟，从而保障 Stage 40 PHY 探针可直接使用 MDIO，且 `eth0` 网络协议栈独立于应用控制句柄持续收发）。
2. **Stage 30（`stm32h7_eth_probe`）**：开启 `SYSCFG` + `SYSCFG_PMCR.EPIS = RMII (0b100)` + 共享 `stm32h7_enable_io_compensation()` + `RCC_AHB1ENR`（`ETH1MAC|ETH1TX|ETH1RX`），配置 `MACMDIOAR.CR` 分频适配 `HCLK = 275 MHz` 并派生/校验 MAC 地址，注册 `os_eth_dev`（向子 PHY 暴露 MDIO）；**严禁在 Stage 30 执行 `DMABMR.SWR`，也不提前注册 `netdev`（防止无 PHY 状态下提前触发 `ifup`）**。
3. **Stage 40（`yt8512h_probe`）**：芯片无关器件包（`modules/Network/devices/yt8512h/`）通过 `os_gpio_open_path` 打开 `phy_rst`（`PF10`）执行干净硬件复位（拉低 `15 ms` → 释放拉高 → 延时 `50 ms` 待 25 MHz 晶振与 PLL 稳定输出 50 MHz `REF_CLK`），随后经父 `eth0` MDIO 校验 **`PHYID1 = 0x0000` / `PHYID2 = 0x0128`**（`PHYADDR = 1`），初始化自动协商并调用 **`os_eth_attach_phy()`**；`os_eth_attach_phy()` 挂载 `os_phy_backend` 后**立即向 NuttX 注册 `eth0` `netdev`**。
4. **`ifup()` / `ifdown()` 与单 `link_work` 链路轮询**：
   - `ifup()`：此时 50 MHz `REF_CLK` 已 100% 稳定，调用 `os_dma_alloc(STM32H7_ETH_DMA_MASTER_ID, ...)` 从 `D2_SRAM` 独立堆分配 32B 描述符与 1536B 帧缓冲 → 执行控制面 `HAL_ETH_Init()`（`SWR` 瞬时完成）→ 立刻覆写 `DMACCR.DSL = ETH_DMACCR_DSL_128BIT` 并编程自研 32B 描述符环 → 开中断并调度**单一自重排 `struct work_s link_work`（`LPWORK`, 500 ms 周期，零 `wdog_s`、零独立线程）** 轮询 PHY BMSR；链路 UP 后同步 MAC 速率/双工并上报 `carrier_on` 与 `os_eth_listener`。
   - `ifdown()`：同步取消 `link_work`（`work_cancel_sync(LPWORK, &port->link_work)`）→ 停 MAC/DMA 并静默中断 → 回收在途 `netpkt_t` → **`os_dma_free()` 完整归还 18.4 KB `D2_SRAM` 独立堆内存**！

---

## 2. 公开 C API 规范（`<nuttx/typed/eth.h>`）

- **严格对齐全平台宏观宪法与 `close()` 统一截止期铁律**：
  - 4B 代际值句柄 `os_eth` + `_Static_assert(sizeof(os_eth) == 4u)` + `OS_ETH_INVALID` + `os_eth_alias`；
  - 标配 `os_eth_open_path`；业务 TCP/UDP/ICMP/DHCP 全部直走标准 POSIX Socket / `eth0`；
  - **严格遵守 `close()` 统一截止期铁律**：`os_eth_close(os_eth eth, os_deadline deadline)` 统一携带 `os_deadline` 参数以保持全族签名对称并安全排空在途控制操作；`os_eth_phy_read` / `os_eth_phy_write` 不带 `os_deadline`（内部采用有界 5 ms 硬件轮询超时与 MDIO 互斥锁保护）；
  - **`os_eth_info`（静态硬件/配置快照）与 `os_eth_state`（动态链路/计数统计）严格分家**；`os_eth_set_listener` 掩码参数统一为 `uint32_t`。

```c
#ifndef __INCLUDE_NUTTX_TYPED_ETH_H
#define __INCLUDE_NUTTX_TYPED_ETH_H

#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct os_eth
{
  uint32_t v;
} os_eth;

_Static_assert(sizeof(os_eth) == 4u, "os_eth handle must be 4 bytes");
#define OS_ETH_INVALID ((os_eth){ 0u })

typedef struct os_eth_alias
{
  const char *name;
  bool        optional;
} os_eth_alias;

typedef enum os_eth_event_mask
{
  OS_ETH_EV_LINK_UP   = 1u << 0,
  OS_ETH_EV_LINK_DOWN = 1u << 1
} os_eth_event_mask;

#define OS_ETH_EV_ALL (OS_ETH_EV_LINK_UP | OS_ETH_EV_LINK_DOWN)

typedef struct os_eth_listener
{
  void (*on_event)(struct os_eth_listener *self, uint32_t events);
} os_eth_listener;

/* 静态接口与硬件配置快照 */
typedef struct os_eth_info
{
  char     ifname[16];
  uint8_t  mac[6];
  uint8_t  phy_addr;
  bool     rmii;
  uint32_t phy_id;         /* (PHYID1 << 16) | PHYID2 */
  uint16_t mtu;
  uint8_t  tx_desc_count;
  uint8_t  rx_desc_count;
} os_eth_info;

/* 动态链路状态与收发计数 */
typedef struct os_eth_state
{
  bool     ifup;
  bool     link_up;
  bool     full_duplex;
  uint16_t speed_mbps;     /* 0 / 10 / 100 / 1000 */
  uint64_t rx_frames;
  uint64_t rx_bytes;
  uint64_t tx_frames;
  uint64_t tx_bytes;
  uint32_t rx_drops;
  uint32_t tx_errors;
  uint32_t link_changes;
} os_eth_state;

/* 生命周期（仅管理控制句柄，不影响 netdev 协议栈持续收发；close 统一携带 os_deadline） */
os_result os_eth_open(const os_eth_alias *alias, os_eth *out);
os_result os_eth_open_path(const char *path, os_eth *out);
os_result os_eth_close(os_eth eth, os_deadline deadline);

/* 查询、事件监听与受控 MDIO 诊断（有界内部超时，无 os_deadline） */
os_result os_eth_get_info(os_eth eth, os_eth_info *out);
os_result os_eth_get_state(os_eth eth, os_eth_state *out);
os_result os_eth_set_listener(os_eth eth,
                              os_eth_listener *listener,
                              uint32_t event_mask);
os_result os_eth_phy_read(os_eth eth, uint8_t reg, uint16_t *out_val);
os_result os_eth_phy_write(os_eth eth, uint8_t reg, uint16_t val);

#ifdef __cplusplus
}
#endif

#endif /* __INCLUDE_NUTTX_TYPED_ETH_H */
```

---

## 3. STM32H723 MAC 全可缓存 32B 描述符方案与 HAL 边界铁律

### 3.1 严格控制面 HAL vs 自研 32B 数据面边界（必守红线）
- **控制面限定 HAL**：`ifup()` 调用 `HAL_ETH_Init()` 完成 `DMABMR.SWR`、MAC/MTL 基础参数与 RMII 配置；链路变更调用 `HAL_ETH_SetMACConfig()` 更新速率/双工；MDIO 调用 `HAL_ETH_ReadPHYRegister()` / `HAL_ETH_WritePHYRegister()`。
- **数据面立即接管并禁止 HAL 收发 API**：ST HAL 内部默认描述符按 16 字节紧排（`ETH_DMADescTypeDef`），若在 32B 步进环上调用 HAL 数据面接口会立即越界破坏描述符！因此 **`HAL_ETH_Init()` 返回后必须立刻覆写 `ETH->DMACCR` 的 `DSL = ETH_DMACCR_DSL_128BIT`（16B 有效描述符 + 16B 硬件跳过 = 精确 32B 独占 1 根 Cortex-M7 Cache Line）**，并由驱动直接写入 `DMACTXDLAR`/`DMACRXDLAR`/`DMACTXRLR`/`DMACRXRLR`/`DMACTXDTPR`/`DMACRXDTPR` 编程 `D2_SRAM` 描述符环；**运行期严禁调用 `HAL_ETH_Transmit*`、`HAL_ETH_ReadData`、`HAL_ETH_ReleaseRxPacket`、`HAL_ETH_Start_IT` 与 `HAL_ETH_IRQHandler`**！

### 3.2 全可缓存 D-Cache 同步、独立堆分配与四大硅坑
1. **全可缓存 32B 对齐缓冲（零 Non-Cacheable MPU 特例）**：
   - 描述符（`32 B`）与帧缓冲（`1536 B = 48 × 32 B`）在 `ifup()` 时经 **`os_dma_alloc(STM32H7_ETH_DMA_MASTER_ID, ...)`** 从 `D2_SRAM` 独立堆分配（8 RX + 4 TX + 12 Desc = **`18,816 B`**），`ifdown()` 时经 **`os_dma_free()`** 全量释放；零自定义链接器段、零 AXI SRAM 占用、零 Non-Cacheable MPU 洞！
   - **TX 同步**：`netpkt_copyout` → `clean(tx_buf[i], ALIGN_UP(len, 32))` → 写 `tx_desc[i]`（`OWN=1, FD=1, LD=1`）→ `clean(tx_desc[i], 32)` → `__DSB()` → 写 `DMACTXDTPR`；回收时 `invalidate(tx_desc[i], 32)` 判 `OWN == 0`。
   - **RX 同步**：重装前先 `invalidate(rx_buf[i], 1536)` + 填 `rx_desc[i]`（`OWN=1, IOC=1, BUF1V=1`）+ `clean(rx_desc[i], 32)`；工作线程收帧时 `invalidate(rx_desc[i], 32)`，若 `OWN == 0` 则 `invalidate(rx_buf[i], ALIGN_UP(rx_len, 32))` → `netpkt_copyin` → 立刻重装并更新 `DMACRXDTPR`。
2. **STM32H723 ETH 四大必避硅坑**：
   - **三时钟齐开**：`RCC_AHB1ENR` 必须同时使能 `ETH1MAC | ETH1TX | ETH1RX`（`0x00038000`）；
   - **RMII 选路先于时钟与复位**：`SYSCFG_PMCR.EPIS = RMII` 必须在 ETH 复位前完成并开启 `stm32h7_enable_io_compensation()`；
   - **RBU（RX Buffer Unavailable）自愈**：突发流量耗尽 RX 描述符触发 `DMACSR.RBU` 后，重装空闲描述符后必须显式写 1 清 `RBU` 并重写 `DMACRXDTPR` 唤醒 DMA；
   - **异常帧过滤**：在 `rx_peek` 中丢弃置 `ES`（Error Summary）或分片/超长帧并累加 `rx_drops`；单播 MAC 未显式配置时由 STM32 96-bit `UID`（`0x1FF1E800`）派生确定性 LAA MAC（`mac[0] = (mac[0] & 0xFE) | 0x02`）。

---

## 4. `board.cs` 示例、V1.3 硬件参数与实板验收

```csharp
var phyRst = Stm32H7Gpio.ResetPin("phy_rst", H723, H723.PF10, activeLow: true, assertedInitially: false);

var eth0 = Stm32H7Eth.CreateRmii(
    "eth0", H723, ClockPlan, H723.ETH,
    mdc: H723.PC1, mdio: H723.PA2,
    refClk: H723.PA1, crsDv: H723.PA7,
    rxd0: H723.PC4, rxd1: H723.PC5,
    txEn: H723.PB11, txd0: H723.PG13, txd1: H723.PG14,
    rxDescriptors: 8, txDescriptors: 4,
    macAddress: null,                // null = 由 STM32 UID 派生确定性 LAA MAC
    netifPrefix: "eth",
    nvicPriority: 9);

var phy0 = Yt8512h.Create(
    "phy0", parent: eth0,
    phyAddress: 1,
    resetPin: phyRst,                // CRefNode 引用 IGpioNode，芯片无关！
    autoNegotiate: true,
    pollIntervalMs: 500);
```

| 信号 / 项目 | V1.3 原理图与系统配置事实 |
| --- | --- |
| 板载 PHY 与地址 | **`U7` `YT8512H`**（25 MHz 晶振，50 MHz RMII 输出）：`PHYADDR = 1`，`PHYID1 = 0x0000`，`PHYID2 = 0x0128` |
| 9 根 RMII 引脚（全 **AF11**） | `PC1`(MDC), `PA2`(MDIO), `PA1`(REF_CLK), `PA7`(CRS_DV), `PC4`(RXD0), `PC5`(RXD1), `PB11`(TX_EN), `PG13`(TXD0), `PG14`(TXD1)（零冲突） |
| 复位脚 / 中断 / 时钟 | `PF10`（`phy_rst`, `IGpioNode`）；`ETH_IRQn = 61`；`RCC_AHB1ENR = 0x00038000` |
| NuttX `defconfig` 调整 | **`CONFIG_IOB_NBUFFERS=96`**, **`CONFIG_IOB_NCHAINS=96`**（从 48 上调）；按需开 `CONFIG_NET_STATISTICS` / `CONFIG_NETUTILS_DHCPC` |

- **验收清单**：Host ASan 单测（`OS_NETDEV_BRIDGE_HOST_TEST` 覆 `usb_net` + `eth` 共享薄桥、多槽锁外回收、`-EBUSY` 零泄漏）；V1.3 `typed_eth_test` 校验 `PHYID = 0x00000128`、热插拔网线 100M 全双工 `link_up` 与 `os_eth_listener`、`ifdown/ifup` 循环验证 `D2_SRAM` 独立堆零泄漏、`eth0` + `usb0` 双网口并发 1472B 连续 1000 包 `ping` 零丢包与 TCP/UDP 压测。

---

## 5. 已拍板架构决策（Locked Decisions）

1. **Delete-First 统一 `os_netdev_bridge`**：新建 `netdev_bridge.{h,c}`（多槽锁外回收、显式 `lower.priority`、`#ifdef CONFIG_NET_MCASTGROUP` 门控），整文件删除 `usb_net_netdev.c`。
2. **Stage 30 MAC + Stage 40 芯片无关 PHY + `ifup` 启动**：`OS_FAMILY_ETH` 不进 `is_session_parked_family`；Stage 30 仅开钟与配 MDIO、不跑 `SWR` 也不提前注册网口；Stage 40 `yt8512h` 复位等 50 MHz 稳 + 验 `PHYID` 后经 `os_eth_attach_phy()` 注册 `eth0`；`ifup` 再分配 `D2_SRAM` 独立堆、跑 `SWR` 与单 `link_work`（500 ms）。
3. **严格控制面 HAL + 自研 32B 步进数据面**：`HAL_ETH_Init()` 返回后立刻覆写 `DSL_128BIT` 与自研 `D2_SRAM` 环，运行期禁用 HAL 数据面 API，`ifdown` 完整 `os_dma_free()` 归还 `D2_SRAM`。
4. **统一 `close()` 截止期与受控 MDIO 超时**：`os_eth_close(os_eth eth, os_deadline deadline)` 遵守全族统一截止期铁律；`os_eth_phy_read/write` 内部采用有界硬件轮询超时而不暴露 `os_deadline`；业务网络直走 POSIX Socket。
