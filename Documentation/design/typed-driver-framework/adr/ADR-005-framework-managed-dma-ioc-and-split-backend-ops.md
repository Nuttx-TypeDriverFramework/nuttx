# ADR-005：全可缓存内存、内核全托管 DMA 与极简芯片对接设计（伪代码定稿）

- **状态**：架构共识定稿（下一步代码演进基准；取代旧版“链接脚本划 Non-Cacheable 专区”与“H5 禁调 HAL 传输接口”约束）
- **核心原则**：
  1. **链接脚本零 Non-Cacheable 专区**：全片保持普通可缓存内存，靠 **32B Cache Line 对齐 + 显式 `Clean` / `Invalidate`** 保证一致性。
  2. **握手面轮询自由，数据面按设备树分流**：初始化/握手（如 SDMMC 读卡信息）直接用简短轮询；大块收发严格按设备树走 `DMA` 或 `CPU`。
  3. **内核全托管兜底，芯片层无脑调库**：DTCM / 未对齐 / 分片全由内核外设族包办，芯片层只暴露 `cpu` 与 `dma` 纯槽位对接 `HAL / LL`。
  4. **`open` 与 `start_receive` 解耦**：只发不收零浪费；接收由 APP 显式传 `buf` 给 `start_receive`。

---

## 1. 设备树导出给内核的静态底牌

```csharp
// board.cs：外设绑哪个 DMA、通道、中断优先级、是否启用数据面 DMA，全部静态声明
Stm32H7Uart.Create("uart0", H723, ClockPlan, H723.USART1, tx: H723.PA9, rx: H723.PA10,
    useDma: true, rxDma: H723.DMA1.Stream0, txDma: H723.DMA1.Stream1,
    nvic: new UartNvic(Uart: 8, RxDma: 8, TxDma: 8));
```

```c
// 生成进 typed_firmware.c，直接交给内核外设族层（uart.c / spi.c / sdmmc.c）
struct family_dma_caps {
    bool     use_tx_dma;
    uint8_t  tx_master_id;      // DMA1=1, BDMA=3, SDMMC1_IDMA=5 ...
    uint16_t tx_align_bytes;    // UART=1, SDMMC_IDMA=4 ...
    uint32_t tx_max_step_bytes; // DMA1=65535, SPIv2=32768 ...

    bool     use_rx_dma;
    uint8_t  rx_master_id;
    uint16_t rx_align_bytes;
    uint32_t rx_max_step_bytes;
};
```

---

## 2. 芯片适配层接口：握手自由 + 数据面 `cpu` / `dma` 双槽位

> 允许芯片驱动只填一套、另一套留 `NULL`（如 H7 SDMMC 数据面只实现 `xfer_dma`），由 C# `DriverRef` 在构建期拦截不匹配配置。

```c
// (A) 异步流式外设后端（UART 等）
struct uart_hw_ops {
    os_result (*configure)(uart_hw *hw, const os_uart_line *line, os_uart_line *actual);

    // 数据面发送：传给 tx_dma 的 safe_dma_addr 保证物理可达、已对齐、已 Clean D-Cache、len <= max_step
    os_result (*tx_cpu)(uart_hw *hw, const uint8_t *cpu_buf, uint32_t len);
    os_result (*tx_dma)(uart_hw *hw, uintptr_t safe_dma_addr, uint32_t len, bool is_last_chunk);
    uint32_t  (*tx_abort)(uart_hw *hw);

    // 数据面接收：传给 rx_start_dma 的 aligned_ring 保证物理可达且首尾 32B Cache Line 独占对齐
    os_result (*rx_start_cpu)(uart_hw *hw);
    os_result (*rx_start_dma)(uart_hw *hw, uintptr_t aligned_ring_addr, uint32_t ring_bytes);
    uint32_t  (*rx_write_index)(uart_hw *hw); // DMA 模式返回 ring_bytes - NDTR
    os_result (*rx_stop)(uart_hw *hw);
};

// (B) 主控定长事务外设后端（SPI / I2C / SDMMC / QSPI 等）
struct bus_or_block_hw_ops {
    // 握手/控制面（probe / open / 读卡 CSD/CID）：哪怕设备树配了 DMA，芯片内部也直接用短轮询（如 HAL_SD_Init）
    os_result (*init_and_handshake)(bus_hw *hw, card_or_dev_info *out_info);

    // 数据面二选一：批量读写扇区或长帧时，按设备树走 xfer_cpu 或 xfer_dma
    os_result (*xfer_cpu)(bus_hw *hw, const uint8_t *tx_buf, uint8_t *rx_buf, uint32_t len);
    os_result (*xfer_dma)(bus_hw *hw,
                          uintptr_t tx_dma_addr, bool tx_inc,
                          uintptr_t rx_dma_addr, bool rx_inc,
                          uint32_t len, bool is_last_chunk);
    void      (*abort)(bus_hw *hw);
};
```

---

## 3. 内核外设族层干什么（全片可缓存 RAM 下的兜底伪代码）

```c
// 内核在普通可缓存 .bss 段自备少量 32B 独占对齐的小块（无需链接脚本划 Non-Cacheable 区！）
static _Alignas(32) uint8_t g_tx_rx_bounce_pool[N][512];
static _Alignas(32) uint8_t g_uart_micro_rings[M][256];
```

### 3.1 发送路径（TX：全外设通用）

```c
os_result kernel_uart_send(os_uart h, const uint8_t *user_buf, uint32_t len, os_ticks_t deadline)
{
    port = lock_session(h);

    // 1. CPU 模式：直接发（DTCM / 任意地址均无需刷 Cache）
    if (!port->caps.use_tx_dma) {
        port->hw->ops->tx_cpu(port->hw, user_buf, len);
        return wait_sem(&port->tx_done_sem, deadline);
    }

    // 2. DMA 模式：
    //    - user_buf 可达且满足硬件字对齐 -> 对覆盖的 32B Cache Line 执行 Clean 后零拷贝直传
    //    - user_buf 在 DTCM 或未满足字对齐 -> 拷入 _Alignas(32) bounce_pool，Clean 后分片流式发送
    os_dma_stream_init_tx(&port->tx_stream,
                          port->caps.tx_master_id, user_buf, len,
                          port->caps.tx_align_bytes, port->caps.tx_max_step_bytes,
                          /*allow_bounce=*/true);

    kick_next_tx_dma_chunk(port); // 芯片每发完一片回调 kernel_on_tx_chunk_done 自动续下一片
    return wait_sem(&port->tx_done_sem, deadline);
}
```

### 3.2 接收模型 A：主控发起、定长接收（SPI / I2C / SDMMC / QSPI）

```c
os_result kernel_sdmmc_read_blocks(os_sdmmc h, uint8_t *user_buf, uint32_t lba, uint32_t blocks, os_ticks_t deadline)
{
    uint32_t len = blocks * 512;

    if (!sd->caps.use_rx_dma) {
        sd->hw->ops->xfer_cpu(sd->hw, NULL, user_buf, len);
        return wait_sem(&sd->xfer_done_sem, deadline);
    }

    // DMA 模式（如 H7 SDMMC1_IDMA 仅可达 AXI SRAM 且要求 4B 字对齐）：
    //   - 可达 + 4B 对齐 + 首尾 32B Cache Line 对齐 -> 启动前 Invalidate + 收完二次 Invalidate（零拷贝）
    //   - 首尾未满 32B 对齐                        -> 首尾零头走 _Alignas(32) bounce，中间段走双 Invalidate 零拷贝
    //   - DTCM 或奇数地址                          -> 按 512B 走 _Alignas(32) bounce，每片收完 Invalidate 后 memcpy 回 user_buf
    os_dma_stream_init_rx(&sd->rx_stream,
                          sd->caps.rx_master_id, user_buf, len,
                          sd->caps.rx_align_bytes, sd->caps.rx_max_step_bytes,
                          /*allow_bounce=*/true);

    kick_next_rx_dma_chunk(sd);
    return wait_sem(&sd->xfer_done_sem, deadline);
}
```

### 3.3 接收模型 B：流式外设显式 `start_receive`（全可缓存 RAM 安全循环 DMA）

```c
// 1. open 只打开会话，不传接收 buffer（只发不收的场景到此即可直接 send）
os_uart_open(OS_ALIAS_MODBUS, &u);

// 2. 需要接收时调用 start_receive 传入 user_buf（配对 stop_receive 归还所有权）
os_result os_uart_start_receive(os_uart u, uint8_t *user_buf, uint32_t buf_size)
{
    if (!port->caps.use_rx_dma) {
        port->user_ring      = user_buf;
        port->user_ring_size = buf_size;
        return port->hw->ops->rx_start_cpu(port->hw);
    }

    // 情况 A（零拷贝直通）：user_buf 该 DMA 可达，且首尾均按 32B Cache Line 独占对齐
    if (dma_reachable(port->caps.rx_master_id, user_buf, buf_size) &&
        is_cacheline_aligned(user_buf, buf_size, 32)) {
        dcache_clean_invalidate(user_buf, buf_size); // 清掉历史脏位；此后运行期 CPU 对它只读不写，绝不产生脏行
        port->direct_dma_ring = true;
        port->dma_ring        = user_buf;
        port->dma_ring_size   = buf_size;
        return port->hw->ops->rx_start_dma(port->hw, (uintptr_t)user_buf, buf_size);
    }

    // 情况 B（自动微环兜底）：user_buf 在 DTCM，或 C# byte[] 首尾未 32B 对齐
    //        -> 用内核 _Alignas(32) 256B 微环跑硬件循环 DMA；HT/TC/IDLE 中断里 Invalidate 微环并搬进 user_buf
    dcache_clean_invalidate(port->micro_ring_256, 256);
    port->direct_dma_ring = false;
    port->user_ring       = user_buf;   // 用户传入的 4KB / 8KB 容量 100% 完整生效
    port->user_ring_size  = buf_size;
    return port->hw->ops->rx_start_dma(port->hw, (uintptr_t)port->micro_ring_256, 256);
}

// 3. APP 读取数据
os_result os_uart_read(os_uart u, uint8_t *out_buf, uint32_t cap, os_deadline deadline, os_uart_rx_info *out)
{
    wait_for_rx_data(port, deadline);
    if (port->direct_dma_ring) {
        // 直通模式：先对本次读取跨过的 32B Cache Line 执行 Invalidate，强制从物理 RAM 拉取最新字节
        dcache_invalidate_lines(port->dma_ring, port->rd_idx, copy_len, 32);
        ring_memcpy_out(port->dma_ring, port->dma_ring_size, &port->rd_idx, out_buf, copy_len);
    } else {
        // 微环兜底或 CPU 模式：数据已在 user_ring 中，直接 CPU 拷出
        ring_memcpy_out(port->user_ring, port->user_ring_size, &port->rd_idx, out_buf, copy_len);
    }
    return OS_RESULT_OK;
}
```

---

## 4. 芯片原厂维护者实际写什么（极薄 HAL 对接示例）

```c
// ================= stm32h7_sdmmc.c（握手用轮询，扇区读写用 IDMA） =================

static os_result stm32_sdmmc_init_and_handshake(bus_hw *hw, card_info *out) {
    stm32_sd *s = container_of(hw, stm32_sd, hw);
    // 哪怕设备树配了 DMA，握手阶段只有寥寥几字节命令响应，直接调 HAL 轮询握手！
    if (HAL_SD_Init(&s->hsd) != HAL_OK) return ERR_IO;
    HAL_SD_GetCardInfo(&s->hsd, &s->hal_info);
    fill_card_info(out, &s->hal_info);
    return OS_RESULT_OK;
}

static os_result stm32_sdmmc_xfer_dma(bus_hw *hw, uintptr_t tx_dma, bool tx_inc,
                                      uintptr_t rx_dma, bool rx_inc, uint32_t len, bool is_last) {
    stm32_sd *s = container_of(hw, stm32_sd, hw);
    // 走到数据面时，内核已保证地址在 AXI SRAM、满足 4B/32B 对齐且刷好 Cache！
    if (rx_dma != 0)
        return HAL_SD_ReadBlocks_DMA(&s->hsd, (uint8_t *)rx_dma, s->cur_lba, len / 512) == HAL_OK ? OS_RESULT_OK : ERR_IO;
    else
        return HAL_SD_WriteBlocks_DMA(&s->hsd, (const uint8_t *)tx_dma, s->cur_lba, len / 512) == HAL_OK ? OS_RESULT_OK : ERR_IO;
}

// ================= stm32h7_uart.c（纯对接 HAL_UART_IT / HAL_UART_DMA） =================

static os_result stm32_uart_tx_cpu(uart_hw *hw, const uint8_t *buf, uint32_t len) {
    stm32_uart *p = container_of(hw, stm32_uart, hw);
    return HAL_UART_Transmit_IT(&p->huart, buf, (uint16_t)len) == HAL_OK ? OS_RESULT_OK : ERR_IO;
}

static os_result stm32_uart_tx_dma(uart_hw *hw, uintptr_t safe_dma_addr, uint32_t len, bool is_last) {
    stm32_uart *p = container_of(hw, stm32_uart, hw);
    (void)is_last;
    return HAL_UART_Transmit_DMA(&p->huart, (const uint8_t *)safe_dma_addr, (uint16_t)len) == HAL_OK ? OS_RESULT_OK : ERR_IO;
}

static os_result stm32_uart_rx_start_dma(uart_hw *hw, uintptr_t aligned_ring, uint32_t ring_bytes) {
    stm32_uart *p = container_of(hw, stm32_uart, hw);
    return HAL_UARTEx_ReceiveToIdle_DMA(&p->huart, (uint8_t *)aligned_ring, (uint16_t)ring_bytes) == HAL_OK ? OS_RESULT_OK : ERR_IO;
}
```
