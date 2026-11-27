# ADR-005：内核全托管 DMA 与芯片层极简对接设计（伪代码讨论稿）

- **状态**：待审阅讨论（v2.1 内部重构草案，对外应用 API 与 `board.cs` 零破坏）
- **一句话目标**：内核外设族包办一切 DTCM / 跨内存域 Bounce / Cache Line 对齐分片；芯片厂维护者无脑对接自家 `HAL_XXX_IT` / `HAL_XXX_DMA`。

---

## 1. 设备树导出给内核的静态底牌（构建期生成）

```csharp
// board.cs：外设用哪个 DMA、哪个通道、中断优先级多少，全部静态写死
Stm32H7Uart.Create("uart0", H723, ClockPlan, H723.USART1, tx: H723.PA9, rx: H723.PA10,
    useDma: true, rxDma: H723.DMA1.Stream0, txDma: H723.DMA1.Stream1,
    nvic: new UartNvic(Uart: 8, RxDma: 8, TxDma: 8));

Stm32H7Uart.Create("lpuart1", H723, ClockPlan, H723.LPUART1, tx: H723.PA9, rx: H723.PA10,
    useDma: true, rxDma: H723.BDMA.Channel0, txDma: H723.BDMA.Channel1); // 自动推导 D3 域
```

```c
// 生成进 typed_firmware.c，直接喂给内核外设族（uart.c / spi.c / sdmmc.c）
struct family_dma_caps {
    bool     use_tx_dma;
    uint8_t  tx_master_id;      // 如 DMA1=1, BDMA=3, SDMMC1_IDMA=5
    uint16_t tx_align_bytes;    // 如 UART=1, SDMMC_IDMA=4
    uint32_t tx_max_step_bytes; // 如 DMA1=65535, SPIv2=32768

    bool     use_rx_dma;
    uint8_t  rx_master_id;
    uint16_t rx_align_bytes;
    uint32_t rx_max_step_bytes;
    uint8_t *rx_ring;           // 流式外设专用：已按 rx_master_id 静态落在 D2 或 D3 Non-Cacheable 段
    uint32_t rx_ring_bytes;
};
```

---

## 2. 芯片适配层接口：拆成 `cpu` 与 `dma` 两套纯槽位

> 规则：芯片驱动可只实现其中一套、另一套填 `NULL`（如 H7 SDMMC 只填 `dma`），C# `DriverRef` 在编译前拦截不匹配的 `board.cs` 配置。

```c
// (A) 异步流式外设后端（UART 等）
struct uart_hw_ops {
    os_result (*configure)(uart_hw *hw, const os_uart_line *line, os_uart_line *actual);

    // 发送二选一：传给 tx_dma 的 safe_dma_buf 保证物理可达、已对齐、已刷 Cache、len <= max_step
    os_result (*tx_cpu)(uart_hw *hw, const uint8_t *cpu_buf, uint32_t len);
    os_result (*tx_dma)(uart_hw *hw, uintptr_t safe_dma_addr, uint32_t len, bool is_last_chunk);
    uint32_t  (*tx_abort)(uart_hw *hw);

    // 接收二选一：传给 rx_start_dma 的 safe_ring 保证已在对应 Non-Cacheable 域
    os_result (*rx_start_cpu)(uart_hw *hw);
    os_result (*rx_start_dma)(uart_hw *hw, uintptr_t safe_ring_addr, uint32_t ring_bytes);
    uint32_t  (*rx_write_index)(uart_hw *hw); // DMA 模式返回 ring_bytes - NDTR
    os_result (*rx_stop)(uart_hw *hw);
};

// (B) 主控定长事务外设后端（SPI / I2C / SDMMC / QSPI 等）
struct block_or_bus_hw_ops {
    // CPU 中断路径：吃原始用户指针
    os_result (*xfer_cpu)(bus_hw *hw, const uint8_t *tx_buf, uint8_t *rx_buf, uint32_t len);

    // DMA 路径：tx_dma_addr / rx_dma_addr 均已由内核洗干净（含半双工 Dummy 缓冲）
    os_result (*xfer_dma)(bus_hw *hw,
                          uintptr_t tx_dma_addr, bool tx_inc,
                          uintptr_t rx_dma_addr, bool rx_inc,
                          uint32_t len, bool is_last_chunk);
    void      (*abort)(bus_hw *hw);
};
```

---

## 3. 内核外设族层干什么（核心兜底伪代码）

### 3.1 发送（TX：UART / SPI / SDMMC 通用逻辑）

```c
os_result kernel_uart_send(os_uart h, const uint8_t *user_buf, uint32_t len, os_ticks_t deadline)
{
    port = lock_session(h);

    // 路径 1：设备树配的是 CPU 中断发送 -> 跳过一切 Cache / Bounce，直调芯片层
    if (!port->caps.use_tx_dma) {
        port->hw->ops->tx_cpu(port->hw, user_buf, len);
        return wait_sem(&port->tx_done_sem, deadline);
    }

    // 路径 2：设备树配的是 DMA 发送 -> 内核自己用 master_id 检查 user_buf
    //   - user_buf 在 WB SRAM？内核自动 Clean Cache，零拷贝直传
    //   - user_buf 在 DTCM 或 LPUART1 收到 D2 地址？内核自动去对应 D2/D3 Non-Cacheable 池分片拷贝
    os_dma_stream_init_tx(&port->tx_stream,
                          port->caps.tx_master_id, user_buf, len,
                          port->caps.tx_align_bytes, port->caps.tx_max_step_bytes,
                          /*allow_bounce=*/true);

    kick_next_tx_dma_chunk(port); // 内部调 os_dma_stream_next -> hw->ops->tx_dma(...)
    return wait_sem(&port->tx_done_sem, deadline);
}

// 芯片层每发完一片，在 ISR 里无脑回调这一句：
void kernel_on_tx_chunk_done(uart_port *port)
{
    os_dma_stream_complete_step(&port->tx_stream, port->cur_seg.length, /*quiesced=*/true);

    if (port->tx_stream.offset < port->tx_stream.total_len) {
        kick_next_tx_dma_chunk(port); // 还有剩余分片（比如 4KB DTCM 切成 8×512B），内核自动续喂下一片
    } else {
        os_dma_stream_close(&port->tx_stream);
        post_sem(&port->tx_done_sem); // 全部发完，唤醒 APP 线程
    }
}
```

### 3.2 接收模型 A：主控发起、定长接收（SPI / I2C / SDMMC / QSPI）

```c
os_result kernel_sdmmc_or_spi_read(session h, uint8_t *user_buf, uint32_t len, os_ticks_t deadline)
{
    bus = lock_bus_transaction(h, deadline);

    // 路径 1：CPU 中断接收 -> 哪怕 user_buf 在 DTCM 或奇数地址，CPU 也能直接写
    if (!bus->caps.use_rx_dma) {
        bus->hw->ops->xfer_cpu(bus->hw, NULL, user_buf, len);
        return wait_sem(&bus->xfer_done_sem, deadline);
    }

    // 路径 2：DMA 接收（如 H7 SDMMC1_IDMA 仅可达 AXI SRAM 且要求 4B 对齐）
    //   - 对齐的 WB SRAM     -> 启动前 Invalidate + 完成后二次 Invalidate（零拷贝）
    //   - 首尾未满 32B 对齐  -> 首尾零头走 Non-Cacheable Bounce，中间完整对齐段走零拷贝（绝不踩邻居变量）
    //   - DTCM 或奇数地址    -> 自动借对应域 Bounce 块中转，每片收完由内核 CPU memcpy 回 user_buf
    //   - SPI 只读无 tx_buf  -> 内核自动填入所属域常驻 0xFF Dummy 物理地址（tx_inc = false）
    os_dma_stream_init_rx(&bus->rx_stream,
                          bus->caps.rx_master_id, user_buf, len,
                          bus->caps.rx_align_bytes, bus->caps.rx_max_step_bytes,
                          /*allow_bounce=*/true);

    kick_next_rx_dma_chunk(bus); // 调 hw->ops->xfer_dma(hw, dummy_ff, false, seg.bus_addr, true, seg.len, ...)
    return wait_sem(&bus->xfer_done_sem, deadline);
}

// 芯片层每收完一片回调内核：
void kernel_on_rx_chunk_done(bus_port *bus)
{
    // 若走了 Bounce，此函数内部自动 memcpy(user_buf + offset, bounce_buf, seg.len) 并归还槽位；
    // 若走了零拷贝，此函数内部自动执行二次 Cache Invalidate！
    os_dma_stream_complete_step(&bus->rx_stream, bus->cur_seg.length, /*quiesced=*/true);

    if (bus->rx_stream.offset < bus->rx_stream.total_len) {
        kick_next_rx_dma_chunk(bus);
    } else {
        os_dma_stream_close(&bus->rx_stream);
        post_sem(&bus->xfer_done_sem);
    }
}
```

### 3.3 接收模型 B：对端突发、未知时刻流式接收（UART / CAN / 以太网）

```c
// 1. 打开设备时启动后台接水（此时还没有用户的 user_buf）
os_result kernel_uart_open(os_uart *out, const os_device_desc *dev)
{
    if (port->caps.use_rx_dma) {
        // rx_ring 编译期已放在正确 Non-Cacheable 域（DMA1->D2, BDMA->D3），天然安全
        port->hw->ops->rx_start_dma(port->hw, (uintptr_t)port->caps.rx_ring, port->caps.rx_ring_bytes);
    } else {
        port->hw->ops->rx_start_cpu(port->hw); // RXNE 中断里芯片调 kernel_uart_push_byte(port, ch)
    }
}

// 2. APP 随时来舀水：纯 CPU memcpy 从安全环拷入 user_buf（DTCM / 奇数地址 / 任意长度天然免疫踩踏）
os_result kernel_uart_read(os_uart h, uint8_t *user_buf, size_t cap, size_t *out_n, os_ticks_t deadline)
{
    wait_until_ring_has_data(port, deadline);
    *out_n = ring_cpu_memcpy_out(port->caps.rx_ring, user_buf, cap);
    return OS_RESULT_OK;
}
```

---

## 4. 芯片原厂维护者实际写什么（极薄 HAL 对接示例）

```c
// ================= stm32h7_uart.c（芯片维护者视角：零 Bounce / 零 Cache / 零分段逻辑） =================

static os_result stm32_uart_tx_cpu(uart_hw *hw, const uint8_t *buf, uint32_t len) {
    stm32_uart *p = container_of(hw, stm32_uart, hw);
    return HAL_UART_Transmit_IT(&p->huart, buf, len) == HAL_OK ? OS_RESULT_OK : ERR_IO;
}

static os_result stm32_uart_tx_dma(uart_hw *hw, uintptr_t safe_dma_addr, uint32_t len, bool is_last) {
    stm32_uart *p = container_of(hw, stm32_uart, hw);
    (void)is_last; // 直接复用 HAL：每片完成触发 HAL_UART_TxCpltCallback -> kernel_on_tx_chunk_done(p->port)
    return HAL_UART_Transmit_DMA(&p->huart, (const uint8_t *)safe_dma_addr, (uint16_t)len) == HAL_OK
           ? OS_RESULT_OK : ERR_IO;
}

static os_result stm32_uart_rx_start_dma(uart_hw *hw, uintptr_t safe_ring, uint32_t ring_bytes) {
    stm32_uart *p = container_of(hw, stm32_uart, hw);
    return HAL_UARTEx_ReceiveToIdle_DMA(&p->huart, (uint8_t *)safe_ring, (uint16_t)ring_bytes) == HAL_OK
           ? OS_RESULT_OK : ERR_IO;
}

// ================= stm32h7_sdmmc.c（仅实现自带 IDMA，cpu 槽位留 NULL） =================

static os_result stm32_sdmmc_xfer_dma(bus_hw *hw, uintptr_t tx_dma, bool tx_inc,
                                      uintptr_t rx_dma, bool rx_inc, uint32_t len, bool is_last) {
    stm32_sd *s = container_of(hw, stm32_sd, hw);
    // 内核已保证地址位于 AXI SRAM、满足 4B 对齐且处理好 Cache / Bounce！
    if (rx_dma != 0)
        return HAL_SD_ReadBlocks_DMA(&s->hsd, (uint8_t *)rx_dma, s->cur_lba, len / 512) == HAL_OK ? OS_RESULT_OK : ERR_IO;
    else
        return HAL_SD_WriteBlocks_DMA(&s->hsd, (const uint8_t *)tx_dma, s->cur_lba, len / 512) == HAL_OK ? OS_RESULT_OK : ERR_IO;
}
```

---

## 5. 供审阅拍板的 2 个小确认点

1. **H5 规则调整确认**：当前 `v2-requirements.md` H5 写了“禁止调 `HAL_UART_Transmit_DMA` 等 HAL 传输状态机（只用 LL/HAL 宏）”；若全面切到上述方案，是否允许芯片维护者自由选择**直接包 `HAL_XXX_IT / HAL_XXX_DMA`**（或对片间零间隙有要求时用 LL）？
2. **总线半双工归一化**：SPI 这类全双工外设，芯片层只留一个全双工 `xfer_dma` 原语（上层只读/只写时由内核自动垫常驻 `0xFF` Dummy 地址），您看是否足够清爽？
