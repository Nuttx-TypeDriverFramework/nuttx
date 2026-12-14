# ADR-005：全可缓存内存、内核全托管 DMA 与 `Poll / Irq / Dma` 三态传输对接设计

- **状态**：已采纳（全可缓存内存、单内核循环环与 `Poll / Irq / Dma` 三态传输规范均已落地）
- **核心原则**：
  1. **链接脚本零 Non-Cacheable 专区**：全片保持普通可缓存内存，靠 **32B Cache Line 对齐 + 显式 `Clean` / `Invalidate`** 保证一致性；在开启 Cortex-M7 `I-Cache` / `D-Cache` 前按 ST AN4838 建立 MPU 4GB 背景保护区与片上存储窗口映射。
  2. **三态传输模式（`Poll / Irq / Dma`）100% 由设备树静态决定，应用层零感知**：应用 API（`open / send / read / transfer / close`）绝不暴露轮询或中断切换开关（不在 `open` 或 `set_option` 中指定），由单板作者在 `board.cs` 中按硬件家底（有无 DMA、有无硬件 FIFO、波特率/时钟与实时预算）静态声明 `Poll`、`Irq` 或 `Dma`；流式外设（如 UART）允许收发独立配置（如低端无 FIFO 芯片配 `txTransport: Poll` + `rxTransport: Irq`）。
  3. **`Dma` 模式下的微包轮询快径与控制面轮询自由**：初始化/握手阶段，或主控外设（SPI / I2C / SDMMC）在 `Dma` 模式下遇到极短事务（如 1~8 字节读状态/握手指令）且后端同时实现了 `Poll` 槽位时，内核族层可直接借道 `Poll` 瞬时完成，大块数据严格走 `Dma`。
  4. **内核全托管兜底，芯片层按能力填槽位**：`DTCM` / 片外扩展窗口（`BoardDefinition.ExternalMemoryWindows`）/ 未对齐 / 分片全由内核外设族包办；芯片层在控制面使用原厂 HAL（如 `HAL_UART_Init`、`HAL_SPI_Init`），数据面按芯片能力选填 `poll` / `irq` / `dma` 槽位（未实现槽位填 `NULL`，由 C# 构建期按驱动声明的支持掩码拦截不匹配配置）。
  5. **极简 `open -> send / read -> close` 会话生命周期与透明物理边界**：彻底废除独立的接收缓冲启动/停止接口；`Irq` / `Dma` 接收由内核静态池（`g_os_uart_rx_pool`）切分单一路 Cache-Line 对齐循环接收环（`open` 自动启后台接收）；若设备树显式选用 `Poll` 接收，则无需接收环，由文档与构建期提示明确告知客户开发者“鱼和熊掌不可兼得”的物理约束。

---

## 1. 设备树导出给内核的静态底牌（`Poll / Irq / Dma`）

```csharp
// 传输模式枚举：100% 在 board.cs 设备树中静态声明，应用代码一行不改！
public enum TransportMode { Poll = 0, Irq = 1, Dma = 2 }

// 场景 A（中高端芯片 STM32H7）：收发全走 Dma，分配 512B 内核循环接收环
new Uart("uart0", H723.USART1)
{
    Tx = H723.PA9, Rx = H723.PA10,
    Line = UartFamily.Line(115200), RxMode = UartRx.Raw(ringBytes: 512),
    RxIo = Io.Dma(H723.DMA1.Stream0), TxIo = Io.Dma(H723.DMA1.Stream1),
};

// 场景 B（无硬件 FIFO、无空闲 DMA 的低端芯片跑高波特率）：
// TX 走 Poll（0 中断开销直推寄存器），RX 走 Irq（后台极简入环防丢包）
LowEndUart.Create("uart1", F103, ClockPlan, F103.USART2, tx: F103.PA2, rx: F103.PA3,
    line: UartFamily.Line(1_000_000), rxMode: UartRx.Raw(ringBytes: 512),
    txTransport: TransportMode.Poll, rxTransport: TransportMode.Irq);

// 场景 C（受控半双工主从一问一答 / 极简低端芯片移植）：收发全走 Poll（无需占用 DMA、NVIC 中断号与接收环）
LowEndUart.Create("uart2", F103, ClockPlan, F103.USART3, tx: F103.PB10, rx: F103.PB11,
    line: UartFamily.Line(115200), rxMode: UartRx.Raw(ringBytes: 0),
    txTransport: TransportMode.Poll, rxTransport: TransportMode.Poll);

// 场景 D（SPI 总线）：小芯片无 DMA 直接选 Poll（比字节中断快且极简）；大芯片选 Dma（微包自动借道 Poll）
new Spi("spi4", H723.SPI4) { Sck = H723.PE2, Miso = H723.PE5, Mosi = H723.PE6, Transfer = Io.Dma(rx: H723.DMA1.Stream4, tx: H723.DMA1.Stream5) };
```

```c
// 定义于 <nuttx/typed/dma.h>，生成进 typed_firmware.c 直接交给内核外设族层（uart.c / spi.c）
typedef enum os_transport_mode {
    OS_TRANSPORT_POLL = 0u,
    OS_TRANSPORT_IRQ  = 1u,
    OS_TRANSPORT_DMA  = 2u,
} os_transport_mode;

typedef struct os_family_dma_caps {
    uint8_t  tx_mode;           // OS_TRANSPORT_POLL / OS_TRANSPORT_IRQ / OS_TRANSPORT_DMA
    uint8_t  tx_master_id;      // DMA1=2, DMA2=3, BDMA=4, MDMA=5 ...
    uint16_t tx_align_bytes;    // UART=1, SPI=1, SDMMC_IDMA=4 ...
    uint32_t tx_max_step_bytes; // DMA1=65535, SPIv2=32768 ...

    uint8_t  rx_mode;           // OS_TRANSPORT_POLL / OS_TRANSPORT_IRQ / OS_TRANSPORT_DMA
    uint8_t  rx_master_id;
    uint16_t rx_align_bytes;
    uint32_t rx_max_step_bytes;
} os_family_dma_caps;
```

---

## 2. 芯片适配层接口：控制面配置 + 数据面 `poll / irq / dma` 三槽位

> 允许芯片驱动只实现其中子集、其余留 `NULL`（例如低端芯片驱动第一版只填 `poll` 槽位即可跑通全套上层生态；由 C# `DriverRef` 支持能力掩码在构建期静态拦截未实现的模式组合）。

```c
// (A) 异步流式外设后端（<nuttx/typed/backend/uart.h> 三态演进形态）
typedef struct os_uart_backend_ops {
    os_result (*configure)(os_uart_backend *hw, const os_uart_line *line, os_uart_line *actual);

    // 发送三槽位：
    // - tx_poll：线程态开中断轮询状态寄存器直推字节（支持 deadline 超时与 abort_flag 检查，返回实际已发字节数）
    // - tx_irq ：启动硬件发送中断（有硬件 FIFO 的芯片使用 TXFT 水位线中断摊薄中断率）
    // - tx_dma ：内核保证 safe_dma_addr 可达、已对齐、已 Clean D-Cache、len <= max_step
    os_result (*tx_poll)(os_uart_backend *hw, const uint8_t *buf, uint32_t len,
                         os_deadline deadline, const volatile bool *abort_flag, uint32_t *out_sent);
    os_result (*tx_irq)(os_uart_backend *hw, const uint8_t *buf, uint32_t len);
    os_result (*tx_dma)(os_uart_backend *hw, uintptr_t safe_dma_addr, uint32_t len, bool is_last_chunk);
    uint32_t  (*tx_abort)(os_uart_backend *hw);

    // 接收三槽位：
    // - rx_poll     ：仅在 os_uart_read 调用期间于当前线程开中断轮询状态寄存器（无需后台环）
    // - rx_start_irq：启动后台接收中断（RXFT 水位线 + IDLE，或 RXNE），经 rx_push 写入内核单环
    // - rx_start_dma：启动硬件 Circular DMA 写入内核 32B 对齐单环 + IDLE/HT/TC 唤醒
    os_result (*rx_poll)(os_uart_backend *hw, uint8_t *buf, uint32_t cap,
                         os_deadline deadline, const volatile bool *abort_flag, os_uart_rx_info *out);
    os_result (*rx_start_irq)(os_uart_backend *hw);
    os_result (*rx_start_dma)(os_uart_backend *hw, uintptr_t ring_dma_addr, uint32_t ring_bytes);
    uint32_t  (*rx_write_index)(os_uart_backend *hw); // DMA 模式返回 ring_bytes - NDTR
    os_result (*rx_stop)(os_uart_backend *hw);
    os_result (*shutdown)(os_uart_backend *hw);
} os_uart_backend_ops;

// (B) 主控定长事务外设后端（<nuttx/typed/backend/spi.h> 三态演进形态）
typedef struct os_spi_backend_ops {
    os_result (*configure)(os_spi_backend *hw, const os_spi_slave_config *slave, uint32_t *out_actual_hz);
    os_result (*set_cs)(os_spi_backend *hw, uint32_t cs_id, bool active);

    // 主控外设天然契合 Poll：短包或无 DMA 芯片直接走 xfer_poll（省去高速 SPI 每字节中断风暴）
    os_result (*xfer_poll)(os_spi_backend *hw, const uint8_t *tx_buf, uint8_t *rx_buf,
                           uint32_t len, os_deadline deadline, const volatile bool *abort_flag);
    os_result (*xfer_irq)(os_spi_backend *hw, const uint8_t *tx_buf, uint8_t *rx_buf, uint32_t len);
    os_result (*xfer_dma)(os_spi_backend *hw,
                          uintptr_t tx_dma_addr, bool tx_inc,
                          uintptr_t rx_dma_addr, bool rx_inc,
                          uint32_t len, bool is_last_chunk);
    void      (*abort)(os_spi_backend *hw);
    os_result (*shutdown)(os_spi_backend *hw);
} os_spi_backend_ops;
```

---

## 3. 内核外设族层干什么（三态分流 + 全可缓存 RAM 兜底）

```c
// 1. 内核 DMA 层按 os_dma_cache_line_bytes() 对齐约束，通过 os_dma_alloc 从可达可缓存域堆动态分配 Bounce 缓冲（无需链接脚本划 Non-Cacheable 区，也无静态芯片 Bounce 池）
uint8_t  *bounce_buf = NULL;
uintptr_t bounce_dma = 0u;
OS_TRY(os_dma_alloc(master_id, OS_DMA_ALLOC_FAST, chunk_bytes,
                    os_dma_cache_line_bytes(), &bounce_buf, &bounce_dma));

// 2. Codegen 在 typed_firmware.c 普通可缓存 .bss 段按 CONFIG_OS_DCACHE_LINE_BYTES 对齐生成全固件共享 UART 接收环池（仅 Irq / Dma 接收端口消耗）
OS_CACHE_ALIGNED(CONFIG_OS_DCACHE_LINE_BYTES) static uint8_t g_os_uart_rx_pool[TOTAL_UART_RX_BYTES];
```

### 3.1 发送路径（TX：全外设通用）

- **`Poll` 模式**：直接在当前调用线程（**保持全局中断开启**，绝不阻塞其他高优先级硬件中断与高优任务抢占）调用 `tx_poll` 轮询寄存器发完，每次循环检查 `deadline` 与跨任务 `abort` 标志。任意内存（`DTCM` / 栈 / Flash）零 Cache 维护、零中断上下文切换。
- **`Irq` 模式**：直接把调用者缓冲区交给 `tx_irq`（`DTCM` / 栈 / 任意地址均由 CPU 在 ISR 读取，无需刷 Cache），当前线程挂起在信号量上让出 CPU。
- **`Dma` 模式**（`os_dma_stream_init_tx`）：
  - 调用者缓冲区在该 DMA 主控可达窗口内且满足硬件对齐：对覆盖的 Cache Line（按 `os_dma_cache_line_bytes()` 对齐）执行 `Clean` 后零拷贝直传。
  - 调用者缓冲区位于 `DTCM`、片外扩展窗口（如 `OCTOSPI1` `0x90000000` / `FMC_SDRAM1` `0xC0000000` / `FMC_SDRAM2` `0xD0000000`）或未满足对齐：拷入按 `os_dma_cache_line_bytes()` / `OS_CACHE_ALIGNED(CONFIG_OS_DCACHE_LINE_BYTES)` 对齐的 Bounce 块，`Clean` 后分片流式发送。

### 3.2 接收模型 A：主控发起、定长瞬态缓冲（SPI / I2C / SDMMC）

```c
// 内核 spi.c 分流伪代码：支持微包自动借道 Poll 快径（OS_SPI_POLL_FASTPATH_BYTES == 8u）
if (cfg->dma.tx_mode == OS_TRANSPORT_POLL ||
    (cfg->dma.tx_mode == OS_TRANSPORT_DMA && len <= OS_SPI_POLL_FASTPATH_BYTES && hw->ops->xfer_poll != NULL)) {
    // 1~8 字节握手/读状态寄存器（如 W25Qxx 读 SR1）：直接调 xfer_poll 亚微秒完成，省去 DMA 配置与中断唤醒开销！
    return hw->ops->xfer_poll(hw, tx_buf, rx_buf, len, deadline, &dev->poll_abort);
}
if (cfg->dma.tx_mode == OS_TRANSPORT_IRQ) {
    return run_irq_transfer(dev, tx_buf, rx_buf, len, deadline);
}
// 其余大块传输严格走 os_dma_stream_init_rx / init_tx（对齐段双 Invalidate 零拷贝，非对齐首尾/不可达走 Bounce）
return run_dma_transfer(dev, tx_buf, rx_buf, len, deadline);
```

### 3.3 接收模型 B：流式外设（UART `open -> read -> close`）

```c
// 1. os_uart_open / os_uart_configure：
if (cfg->rx_mode == OS_UART_RX_DISABLED) {
    // UartRx.Disabled 纯发送端口：不分配 rx_ring，os_uart_read 返回 OS_UNSUPPORTED
} else if (cfg->dma.rx_mode == OS_TRANSPORT_DMA) {
    // 校验 rx_ring 可达且首尾 32B Cache Line 独占对齐，执行一次 CleanInvalidate 后启动硬件 Circular DMA
    os_dma_prepare_circular_rx(cfg->dma.rx_master_id, cfg->rx_ring, cfg->rx_ring_bytes,
                               cfg->dma.rx_align_bytes, cfg->dma.rx_max_step_bytes,
                               &ring_dma_addr);
    hw->ops->rx_start_dma(hw, ring_dma_addr, cfg->rx_ring_bytes);
} else if (cfg->dma.rx_mode == OS_TRANSPORT_IRQ) {
    hw->ops->rx_start_irq(hw); // 后台中断经 os_uart_backend_rx_push 写入同一 rx_ring
} else {
    // OS_TRANSPORT_POLL：open 时不启动任何后台中断/DMA，也不消耗 g_os_uart_rx_pool 内存！
}

// 2. os_uart_read：
if (cfg->rx_mode == OS_UART_RX_DISABLED) {
    return OS_ERR(OS_ERR_DOMAIN_UART, OS_UNSUPPORTED);
}
if (cfg->dma.rx_mode == OS_TRANSPORT_POLL) {
    // Poll 接收经族层驱动 hw->ops->rx_poll：现场开中断轮询状态寄存器，完整保持 RAW / IDLE_END / DELIMITED / 7-bit 掩码语义
    return poll_uart_read_session(dev, user_buf, cap, deadline, out);
}
// Irq / Dma 模式：自旋锁临界区保持亚微秒级（仅快照/提交整数下标），锁外按行 Invalidate + 扫描 + 单次 memcpy
```

> [!WARNING]
> **鱼和熊掌不可兼得：`Poll` 模式（尤其是异步 `UART RX Poll`）的物理边界与客户开发者须知**
>
> 框架提供 `Poll` 模式是为了让**无 DMA、无硬件 FIFO 的低端芯片**或**极简驱动移植**也能跑通高波特率收发，但单板与业务开发者在 `board.cs` 选用 `Poll` 时必须清楚以下客观硬件代价：
> 1. **发送与主控轮询（`UART TX Poll` / `SPI Poll` / `I2C Poll`）**：零中断切换开销，但传输持续期间当前线程不会主动休眠让出 CPU（全程保持全局中断开启，高优先级任务与硬件中断仍可正常抢占）。适合高波特率/高速总线或短包传输；低波特率长包（如 9600 bps 发几百字节耗时数百毫秒）若需让低优先级后台任务并行运行，应选用 `Irq` 或 `Dma`。
> 2. **异步串口轮询接收（`UART RX Poll`）的两大硬约束**：
>    - **仅在 `os_uart_read` 调用期间接字节**：因无后台中断或 DMA 蓄水池，应用线程离开 `os_uart_read` 处理业务期间，或被更高/同优先级任务抢占超过 1 个硬件字符时间（无 FIFO 芯片）时，对端发来的字节必因硬件寄存器无人读取而发生 `ORE` 溢出丢失。
>    - **等待期占用当前线程所在优先级 CPU**：在 `os_uart_read` 等待对端发包直至 `deadline` 期间，当前线程持续轮询寄存器，低于该线程优先级的任务在此期间无法获得调度。
>    - **适用场景**：仅用于严格受控的**半双工一问一答协议**（主站 `os_uart_send` 完毕后立即紧接短超时 `os_uart_read`，对端从不主动突发上报）或单任务引导/诊断场景；凡对端可能随时异步上报的多任务场景，必须选用 `Irq` 或 `Dma`。

---

## 4. 芯片原厂维护者实际写什么（控制面 HAL + 数据面 LL/Provider）

在 `stm32h7_uart.c` 与 `stm32h7_spi.c` 中，控制面复用原厂 `HAL_*_Init` 完成复杂波特率/帧格式/时钟分频计算，数据面则按 `poll / irq / dma` 槽位使用轻量 `LL_*` 原语与全芯片共享的 `stm32h7_dma` Provider 直驱硬件（有 16B 硬件 FIFO 的芯片在 `irq` 槽位优先使用 `TXFT` / `RXFT` + `IDLE` 水位线中断大幅降低中断频率；SPI `dma` 启动时同步使能 `OVR`/`UDR`/`FRE`/`MODF` 硬件错误中断实现故障立即中止）：

```c
// ================= stm32h7_uart.c（控制面 HAL_UART_Init + 数据面 Poll / Irq / Dma） =================

static os_result uart_configure(os_uart_backend *hw, const os_uart_line *line, os_uart_line *actual) {
    stm32h7_uart_port *port = OS_CONTAINER_OF(hw, stm32h7_uart_port, backend);
    fill_hal_init(&port->hal, line);
    if (HAL_UART_Init(&port->hal) != HAL_OK) return UART_RES(OS_IO_ERROR);
    compute_actual_line(&port->hal, actual);
    return OS_RESULT_OK;
}

static os_result uart_tx_poll(os_uart_backend *hw, const uint8_t *buf, uint32_t len,
                              os_deadline deadline, const volatile bool *abort_flag, uint32_t *out_sent) {
    stm32h7_uart_port *port = OS_CONTAINER_OF(hw, stm32h7_uart_port, backend);
    // 开中断线程态直推寄存器：0 次串口中断，随时响应 abort 与 deadline 超时
    for (uint32_t i = 0; i < len; i++) {
        while (!LL_USART_IsActiveFlag_TXE_TXFNF(port->hal.Instance)) {
            if (*abort_flag) { *out_sent = i; return UART_RES(OS_CANCELLED); }
            if (deadline_expired(deadline)) { *out_sent = i; return UART_RES(OS_TIMEOUT); }
        }
        LL_USART_TransmitData8(port->hal.Instance, buf[i]);
    }
    while (!LL_USART_IsActiveFlag_TC(port->hal.Instance)) {
        if (*abort_flag) { *out_sent = len; return UART_RES(OS_CANCELLED); }
        if (deadline_expired(deadline)) { *out_sent = len; return UART_RES(OS_TIMEOUT); }
    }
    *out_sent = len;
    return OS_RESULT_OK;
}

static os_result uart_tx_dma(os_uart_backend *hw, uintptr_t safe_dma_addr, uint32_t len, bool is_last_chunk) {
    stm32h7_uart_port *port = OS_CONTAINER_OF(hw, stm32h7_uart_port, backend);
    uintptr_t tdr = LL_USART_DMA_GetRegAddr(port->hal.Instance, LL_USART_DMA_REG_DATA_TRANSMIT);
    OS_TRY(stm32h7_dma_start_oneshot(&port->tx_dma_tok, true, true, tdr, safe_dma_addr, len, &port->tx_dma_listener));
    LL_USART_EnableDMAReq_TX(port->hal.Instance);
    return OS_RESULT_OK;
}

static os_result uart_rx_start_dma(os_uart_backend *hw, uintptr_t ring_dma_addr, uint32_t ring_bytes) {
    stm32h7_uart_port *port = OS_CONTAINER_OF(hw, stm32h7_uart_port, backend);
    uintptr_t rdr = LL_USART_DMA_GetRegAddr(port->hal.Instance, LL_USART_DMA_REG_DATA_RECEIVE);
    OS_TRY(stm32h7_dma_start_circular_rx(&port->rx_dma_tok, rdr, ring_dma_addr, ring_bytes, &port->rx_dma_listener));
    LL_USART_EnableDMAReq_RX(port->hal.Instance);
    __HAL_UART_ENABLE_IT(&port->hal, UART_IT_IDLE);
    __HAL_UART_ENABLE_IT(&port->hal, UART_IT_ERR);
    return OS_RESULT_OK;
}
```
