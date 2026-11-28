# ADR-005：全可缓存内存、内核全托管 DMA 与控制面 HAL + 数据面 LL 对接设计

- **状态**：已采纳并落地（取代“链接脚本划 Non-Cacheable 专区”、“双环微环接力”与显式接收缓冲启动接口）
- **核心原则**：
  1. **链接脚本零 Non-Cacheable 专区**：全片保持普通可缓存内存，靠 **32B Cache Line 对齐 + 显式 `Clean` / `Invalidate`** 保证一致性；在开启 Cortex-M7 `I-Cache` / `D-Cache` 前按 ST AN4838 建立 MPU 4GB 背景保护区与片上存储窗口映射。
  2. **握手面轮询自由，数据面按设备树分流**：初始化/握手（如块存储读卡信息）允许使用简短轮询；大块收发严格按设备树走 `DMA` 或 `CPU`。
  3. **内核全托管兜底，芯片层控制面 HAL + 数据面 LL**：`DTCM` / 片外扩展窗口（`BoardDefinition.ExternalMemoryWindows`）/ 未对齐 / 分片全由内核外设族包办；芯片层在控制面使用原厂 HAL（如 `HAL_UART_Init`、`HAL_SPI_Init`），在数据面通过共享 `stm32h7_dma` Provider 与 `LL_*` 执行零开销传输。
  4. **极简 `open -> send / read -> close` 会话生命周期**：彻底废除独立的接收缓冲启动/停止接口；UART 端口由内核静态池（`g_os_uart_rx_pool`）按设备树配置切分单一路 Cache-Line 对齐循环接收环（支持 `ringBytes: 0` 纯发送零开销），`os_uart_open` 自动启动后台接收，`os_uart_read` 在锁外按行 `Invalidate` 并单次拷入调用者任意缓冲区。

---

## 1. 设备树导出给内核的静态底牌

```csharp
// board.cs：外设绑哪个 DMA、通道、中断优先级、接收环字节数、是否启用数据面 DMA，全部静态声明
Stm32H7Uart.Create("uart0", H723, ClockPlan, H723.USART1, tx: H723.PA9, rx: H723.PA10,
    line: UartFamily.Line(115200), rxMode: UartRx.Raw(ringBytes: 512),
    useDma: true, rxDma: H723.DMA1.Stream0, txDma: H723.DMA1.Stream1,
    nvic: new UartNvic(Uart: 8, RxDma: 8, TxDma: 8));
```

```c
// 生成进 typed_firmware.c，直接交给内核外设族层（uart.c / spi.c）
typedef struct os_family_dma_caps {
    bool     use_tx_dma;
    uint8_t  tx_master_id;      // DMA1=2, DMA2=3, BDMA=4, MDMA=5 ...
    uint16_t tx_align_bytes;    // UART=1, SPI=1, SDMMC_IDMA=4 ...
    uint32_t tx_max_step_bytes; // DMA1=65535, SPIv2=32768 ...

    bool     use_rx_dma;
    uint8_t  rx_master_id;
    uint16_t rx_align_bytes;
    uint32_t rx_max_step_bytes;
} os_family_dma_caps;
```

---

## 2. 芯片适配层接口：控制面配置 + 数据面 `cpu` / `dma` 双槽位

> 允许芯片驱动只填一套、另一套留 `NULL`（由 C# `DriverRef` 的 `SupportsCpu` / `SupportsDma` 在构建期拦截不匹配配置）。

```c
// (A) 异步流式外设后端（<nuttx/typed/backend/uart.h>）
typedef struct os_uart_backend_ops {
    os_result (*configure)(os_uart_backend *hw, const os_uart_line *line, os_uart_line *actual);

    // 数据面发送：传给 tx_dma 的 safe_dma_addr 保证物理可达、已对齐、已 Clean D-Cache、len <= max_step
    os_result (*tx_cpu)(os_uart_backend *hw, const uint8_t *buf, uint32_t len);
    os_result (*tx_dma)(os_uart_backend *hw, uintptr_t safe_dma_addr, uint32_t len, bool is_last_chunk);
    uint32_t  (*tx_abort)(os_uart_backend *hw);

    // 数据面接收：传给 rx_start_dma 的 ring_dma_addr 为内核静态池切分的 32B 对齐单环
    os_result (*rx_start_cpu)(os_uart_backend *hw);
    os_result (*rx_start_dma)(os_uart_backend *hw, uintptr_t ring_dma_addr, uint32_t ring_bytes);
    uint32_t  (*rx_write_index)(os_uart_backend *hw); // DMA 模式返回 ring_bytes - NDTR
    os_result (*rx_stop)(os_uart_backend *hw);
    os_result (*shutdown)(os_uart_backend *hw);
} os_uart_backend_ops;

// (B) 主控定长事务外设后端（<nuttx/typed/backend/spi.h> 等）
typedef struct os_spi_backend_ops {
    os_result (*configure)(os_spi_backend *hw, const os_spi_slave_config *slave, uint32_t *out_actual_hz);
    os_result (*set_cs)(os_spi_backend *hw, uint32_t cs_id, bool active);
    os_result (*xfer_cpu)(os_spi_backend *hw, const uint8_t *tx_buf, uint8_t *rx_buf, uint32_t len);
    os_result (*xfer_dma)(os_spi_backend *hw,
                          uintptr_t tx_dma_addr, bool tx_inc,
                          uintptr_t rx_dma_addr, bool rx_inc,
                          uint32_t len, bool is_last_chunk);
    void      (*abort)(os_spi_backend *hw);
    os_result (*shutdown)(os_spi_backend *hw);
} os_spi_backend_ops;
```

---

## 3. 内核外设族层干什么（全片可缓存 RAM 下的兜底模型）

```c
// 1. 芯片内存层在普通可缓存 .bss 段自备 32B 独占对齐 Bounce 池（无需链接脚本划 Non-Cacheable 区）
_Alignas(32) static uint8_t g_stm32h7_axi_bounce[4096];

// 2. Codegen 在 typed_firmware.c 普通可缓存 .bss 段生成全固件共享 UART 接收环池
_Alignas(64) static uint8_t g_os_uart_rx_pool[TOTAL_UART_RX_BYTES];
```

### 3.1 发送路径（TX：全外设通用）

- **CPU 模式**：直接把调用者缓冲区交给 `tx_cpu`（`DTCM` / 栈 / 任意地址均无需刷 Cache）。
- **DMA 模式**（`os_dma_stream_init_tx`）：
  - 调用者缓冲区在该 DMA 主控可达窗口内且满足硬件对齐：对覆盖的 32B Cache Line 执行 `Clean` 后零拷贝直传。
  - 调用者缓冲区位于 `DTCM`、片外扩展窗口（如 `OCTOSPI1` `0x90000000` / `FMC_SDRAM1` `0xC0000000` / `FMC_SDRAM2` `0xD0000000`）或未满足对齐：拷入 `_Alignas(32)` Bounce 块，`Clean` 后分片流式发送。

### 3.2 接收模型 A：主控发起、定长瞬态缓冲（SPI / I2C / SDMMC）

- 每次 `os_spi_transfer` / `os_spi_transfer_seq` 仅针对当前事务的瞬态缓冲区通过 `os_dma_stream_init_rx` 映射：
  - 可达且首尾均按 32B Cache Line 对齐：启动前 `Invalidate` + 收完二次 `Invalidate`（零拷贝）。
  - 首尾零头未对齐、位于 `DTCM` 或位于片外扩展窗口：自动走 `_Alignas(32)` Bounce 块分片中转，每片收完 `Invalidate` 后 `memcpy` 回调用者缓冲，严禁对共享 Cache Line 的非对齐用户内存直接 `Invalidate`。

### 3.3 接收模型 B：流式外设单内核循环环（UART `open -> read -> close`）

```c
// 1. os_uart_open / os_uart_configure：若 rx_ring_bytes > 0，立即启动单环后台接收
if (cfg->dma.use_rx_dma) {
    // 校验 rx_ring 对该 DMA 主控可达且首尾 32B Cache Line 独占对齐，并执行一次 CleanInvalidate；
    // 此后运行期 CPU 对 rx_ring 只读不写（绝不产生脏行，包括 7-bit 奇偶校验掩码也在拷入用户 buf 后执行）
    os_dma_prepare_circular_rx(cfg->dma.rx_master_id, cfg->rx_ring, cfg->rx_ring_bytes,
                               cfg->dma.rx_align_bytes, cfg->dma.rx_max_step_bytes,
                               &ring_dma_addr);
    hw->ops->rx_start_dma(hw, ring_dma_addr, cfg->rx_ring_bytes);
} else {
    hw->ops->rx_start_cpu(hw); // RXNE/FIFO 中断经 os_uart_backend_rx_push 写入同一 rx_ring
}

// 2. os_uart_read：自旋锁临界区保持亚微秒级（仅快照/提交整数下标），Cache 同步与 memcpy 在锁外完成
spin_lock_irqsave(&dev->lock);
snapshot(dev, &head, &tail, &overrun_seq);
spin_unlock_irqrestore(&dev->lock);

if (use_rx_dma) {
    // 仅对本次消费跨过的 32B Cache Line 执行 Invalidate
    os_dma_invalidate_circular_range(cfg->rx_ring, ring_cap, tail, avail);
}
// 锁外扫描分隔符、单次 memcpy 到任意用户 buf（DTCM/栈/奇地址），并在必要时做 7-bit 掩码 (& 0x7Fu)；
// 提交前复核 rx_overrun_seq，若拷出期间发生环满覆盖则自动重试，保证零撕裂与零丢唤醒。
```

---

## 4. 芯片原厂维护者实际写什么（控制面 HAL + 数据面 LL 模式）

在 `stm32h7_uart.c` 与 `stm32h7_spi.c` 中，控制面复用原厂 `HAL_*_Init` 完成复杂波特率/帧格式/时钟分频计算，数据面则通过全芯片共享的 `stm32h7_dma` Provider 与轻量 `LL_*` 原语直驱硬件通道（避免 `HAL_UART_Transmit_DMA` 内部锁状态机与双通道耦合开销，并在 SPI DMA 启动时同步使能 `OVR`/`UDR`/`FRE`/`MODF` 硬件错误中断实现故障立即中止）：

```c
// ================= stm32h7_uart.c（控制面 HAL_UART_Init + 数据面 stm32h7_dma / LL_USART_*） =================

static os_result uart_configure(os_uart_backend *hw, const os_uart_line *line, os_uart_line *actual) {
    stm32h7_uart_port *port = OS_CONTAINER_OF(hw, stm32h7_uart_port, backend);
    // 控制面：直接调原厂 HAL_UART_Init 配置寄存器与 FIFO
    fill_hal_init(&port->hal, line);
    if (HAL_UART_Init(&port->hal) != HAL_OK) return UART_RES(OS_IO_ERROR);
    compute_actual_line(&port->hal, actual);
    return OS_RESULT_OK;
}

static os_result uart_tx_dma(os_uart_backend *hw, uintptr_t safe_dma_addr, uint32_t len, bool is_last_chunk) {
    stm32h7_uart_port *port = OS_CONTAINER_OF(hw, stm32h7_uart_port, backend);
    // 数据面：内核已保证 safe_dma_addr 可达、对齐且已 Clean D-Cache；通过共享 DMA Provider 启动单次流
    uintptr_t tdr = LL_USART_DMA_GetRegAddr(port->hal.Instance, LL_USART_DMA_REG_DATA_TRANSMIT);
    OS_TRY(stm32h7_dma_start_oneshot(&port->tx_dma_tok, true, true, tdr, safe_dma_addr, len, &port->tx_dma_listener));
    LL_USART_EnableDMAReq_TX(port->hal.Instance);
    return OS_RESULT_OK;
}

static os_result uart_rx_start_dma(os_uart_backend *hw, uintptr_t ring_dma_addr, uint32_t ring_bytes) {
    stm32h7_uart_port *port = OS_CONTAINER_OF(hw, stm32h7_uart_port, backend);
    // 数据面：内核单一路 _Alignas(64) 循环环直挂硬件 Circular DMA + IDLE/ERR 中断唤醒
    uintptr_t rdr = LL_USART_DMA_GetRegAddr(port->hal.Instance, LL_USART_DMA_REG_DATA_RECEIVE);
    OS_TRY(stm32h7_dma_start_circular_rx(&port->rx_dma_tok, rdr, ring_dma_addr, ring_bytes, &port->rx_dma_listener));
    LL_USART_EnableDMAReq_RX(port->hal.Instance);
    __HAL_UART_ENABLE_IT(&port->hal, UART_IT_IDLE);
    __HAL_UART_ENABLE_IT(&port->hal, UART_IT_ERR);
    return OS_RESULT_OK;
}
```
