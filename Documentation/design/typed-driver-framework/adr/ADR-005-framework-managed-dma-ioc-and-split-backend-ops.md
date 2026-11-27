# ADR-005：内核全托管 DMA 控制反转（IoC）与显式 CPU/DMA 后端双接口演进蓝图

- **状态**：已达成架构共识（v2.1 芯片适配层极简瘦身演进规范；对外应用 API 与设备树语法零破坏）
- **关联决策**：DEC-12、[ADR-004](ADR-004-multi-domain-dma-and-cacheline-safety.md)、[PRODUCT-ARCHITECTURE.md](../PRODUCT-ARCHITECTURE.md) §2–§4

## 背景与问题

在完成 v2 平台层 `<nuttx/typed/dma.h>`（`os_memory_window`、`os_dma_prepare_tx`、`os_dma_prepare_rx`、`os_dma_stream`）落地后，多主控内存可达性、32B Cache Line 对齐与跨内存域 Bounce 算法已集中至内核平台层；但在外设族与芯片驱动的分工界面上，仍由各芯片驱动（如 `stm32h7_uart.c`、`stm32h7_spi.c`）自行持有 `os_dma_stream`、自行判断 `DMA` 或 `CPU` 分支、自行编写多片 DMA 续传循环及 SPI 半双工 Dummy 缓冲区。

这导致两个痛点：
1. **芯片维护者仍需理解分段续传状态机**：第三方芯片原厂工程师无法直接一行代码绑定原厂标准库（如 `HAL_UART_Transmit_DMA`、`HAL_SD_ReadBlocks_DMA`），因为原始调用者缓冲区可能位于不可达 `DTCM`、超出 `uint16_t` 单次计数上限或违反外设字对齐要求。
2. **多芯片重复样板代码**：每新增一个芯片系列或新总线外设（如 I2C、SDMMC、QSPI），驱动作者都要重复编写一遍流式分片与半双工中转胶水。

## 决策（控制反转：内核外设族全权托管，芯片层纯对接原厂库）

### 1. 设备树静态绑定事实直达内核外设族层

外设实例使用哪个 DMA 主控（如 `STM32H7_DMA1_MASTER_ID`、`STM32H7_BDMA_MASTER_ID`、`STM32H7_SDMMC1_IDMA_MASTER_ID`）、哪条通道/请求线、硬件字节对齐要求（如串口 `1` 字节、H7 SDMMC IDMA `4` 字节）、单次最大传输字节数、中断优先级、以及收/发方向分别采用 `DMA` 还是 `CPU` 中断，全部在 `BoardDefinition` 设备树中声明并导出至内核外设族层可见的静态配置中。

### 2. 芯片后端虚表显式拆分为 `cpu` 与 `dma` 两套槽位（允许按需二选一）

芯片后端 `ops` 不再通过单一入口混合分支，而是显式拆分为职责纯粹的两组原语：

- **CPU 中断路径槽位（`tx_cpu` / `rx_cpu` / `xfer_cpu`）**：
  - 当设备树声明该方向使用 CPU 中断传输时，内核外设族层完全跳过 DMA 可达性检查、Cache 维护与 Bounce 池分配，直接将调用者缓冲区传给 `cpu` 槽位；
  - 芯片层直接对接原厂中断库函数（如 `HAL_UART_Transmit_IT`、`HAL_SPI_TransmitReceive_IT`）。
- **DMA 路径槽位（`tx_dma` / `rx_dma` / `xfer_dma`）**：
  - **内核强前置保证**：凡传入芯片层 `dma` 槽位的缓冲区地址与长度，必已由内核外设族层调用 `<nuttx/typed/dma.h>` 完成主控域可达性校验（例如挂载在 `BDMA` 上的 `LPUART1` 若收到 `DTCM` 或 D2 地址，内核自动路由至 D3 Non-Cacheable Bounce 池）、硬件字节对齐、Write-Back D-Cache `Clean` / 对齐双 `Invalidate` 以及硬件单次长度切分；
  - 芯片层无需任何防御性地址判断或分段循环，可直接调用原厂 DMA 函数（如 `HAL_UART_Transmit_DMA`、`HAL_SD_WriteBlocks_DMA`）；每完成单片的传输，芯片在完成回调中通知内核外设族层，由内核自动推进下一分片并在最后一片完成后唤醒等待任务（同时可传入可选的 `is_last_chunk` 标志，供追求片间零空闲间隙的驱动区分中间片 DMA 完成与末片移位寄存器 `TC`）。
- **按需实现与构建期门禁**：
  - 允许芯片驱动只实现其中一套槽位而将另一套置为 `NULL`（例如 STM32H7 `SDMMC` 自带专用 IDMA，可仅实现 `xfer_dma`；无 DMA 的低速外设可仅实现 `cpu` 槽位）；
  - 由 Host 侧 `DriverRef` 声明驱动支持的传输模式掩码，若单板在设备树中配置了该驱动未实现的模式，构建期直接报错拦截。

### 3. 发送（TX）与两类接收（RX）物理模型的统一设计

全平台所有外设的接收路径按“传输主动权与长度确定性”统一收敛为以下两种标准模型：

1. **模型 A：主控发起、定长事务型接收（SPI、I2C、SDMMC、QSPI、ADC 块采样）**
   - **物理特征**：由主控发命令/打时钟触发，调用 API 时目标缓冲区指针与字节数已 100% 确定。
   - **内核托管流程（与 TX 完全对称）**：
     - 若配置为 CPU 模式：直调 `rx_cpu`；
     - 若配置为 DMA 模式（典型如 H7 `SDMMC1`，其专属 IDMA 仅可达 D1 AXI SRAM 且强制要求 4 字节字对齐）：内核检查调用者缓冲区——若可达、满足硬件字对齐且首尾均按 `cache_line_bytes` 对齐，则执行前/后双 `Invalidate` 零拷贝直调 `rx_dma`；若位于不可达 `DTCM`/D2、地址未按 4 字节对齐、或首尾未按 Cache Line 对齐，内核自动从所属主控域的 Non-Cacheable Bounce 池分片借块交由 `rx_dma` 接收，每片完成后由内核通过 CPU `memcpy` 安全拷回调用者缓冲区，绝不污染相邻栈变量。
     - 对于 SPI 等全双工同步硬件的半双工调用（仅收或仅发），由内核 `spi.c` 统一提供所属域常驻 Non-Cacheable 的 `0xFF` Dummy 发送源与丢弃接收槽，使芯片层统一收敛至单一的 `xfer_dma` 全双工原语。

2. **模型 B：对端异步突发、未知时刻流式接收（UART、CAN、以太网 MAC）**
   - **物理特征**：外部对端随时可能突发到达数据，无法等待应用调用 `os_uart_read` 后再挂载硬件 DMA。
   - **内核托管流程（后台常驻安全环 + 前台 CPU 拷出）**：
     - 构建期由设备树根据绑定的 `master_id` 在对应 Non-Cacheable 内存域（如 `DMA1` 归入 D2、未来的 `BDMA` 归入 D3）静态生成对齐可达的 `rx_ring`；
     - 会话 `os_uart_open` 时，内核按配置调用芯片层的 `rx_start_dma`（传入必安全的 `rx_ring` 启动硬件循环 DMA，并配合 `rx_write_index` 读取硬件写偏移）或 `rx_start_irq`（由中断将字节推入同一环）；
     - 应用调用 `os_uart_read` 时，由内核通过纯 CPU `memcpy` 将环内数据拷入应用缓冲区，使应用传入的任意 `DTCM` 或未对齐指针天然与硬件 DMA 及 Cache `Invalidate` 彻底隔离。

## 后果与收益

- **对应用开发者**：调用 `os_uart_send`、`os_uart_read`、`os_spi_transfer` 及未来的 SDMMC/I2C 接口时，任意内存域与任意对齐状态的缓冲区均开箱即用、零踩踏隐患。
- **对芯片原厂维护者**：彻底消除外设驱动内的分段状态机、Bounce 管理与半双工 Dummy 样板代码，芯片适配层退化为百行级的纯粹原厂 HAL/LL 绑定胶水。
- **平滑演进**：本决策仅调整内核外设族层（`nuttx/drivers/typed/<family>/`）与后端接口（`<nuttx/typed/backend/uart.h>`、`<nuttx/typed/backend/spi.h>`、`<nuttx/typed/backend/mtd.h>`）之间的内部控制流，不改变任何公开应用 C API 与单板 `board.cs` 声明语法。
