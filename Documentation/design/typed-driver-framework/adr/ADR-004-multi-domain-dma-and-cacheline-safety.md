# ADR-004：多主控、多内存域与 Cache Line 安全契约

- **状态**：已采纳并落地（WP3、WP5、WP6、WP9）
- **关联决策**：DEC-12、[v2-requirements.md](../v2-requirements.md) §6.9、§7 H2–H3

## 背景

在 STM32H7 等多总线矩阵 Cortex-M7 SoC 上，不同 DMA 主控可达的 SRAM 域不同（如 `DMA1`/`DMA2` 不可达 `DTCM`，`BDMA` 仅可达 `D3_SRAM4`），且对未按 32 字节对齐的 Write-Back D-Cache 接收缓冲区直接执行 `Invalidate` 会冲毁共享同一 Cache Line 的相邻栈或全局变量。

## 决策

1. **完整总线矩阵建模与实况核验**：芯片模型生成包含 `cpu_base`、`dma_base`、`size`、`master_mask`、读写权限与 `cache_policy` 的 `os_memory_window` 表；启动期 `stm32h7_query_sram_cache_policy` 实时回读 `SCB` 与 `MPU` 寄存器核验各窗口生效策略，出现半截重叠立即返回 `OS_CONFIG_CONFLICT`。
2. **按域划分常驻 Non-Cacheable DMA 池**：代码生成器与驱动按物理域输出 `.bss.dma_nc_d2*` 与 `.bss.dma_nc_d3*`，由板级 `flash.ld` 分别映射至 `0x30000000`（D2 SRAM）与 `0x38000000`（D3 SRAM4），并在 `stm32h7_start.c` 中通过 MPU 配置为 **Normal Memory, Non-Cacheable（`TEX=001, C=0, B=0`）**，杜绝跨段共享 Cache Line 与非对齐访问异常。
3. **调用者缓冲区统一决策矩阵（`os_dma_prepare_tx` / `os_dma_prepare_rx` / `os_dma_stream`）**：
   - **TX**：可读可达 Non-Cacheable / Write-Through（含 Flash `.rodata`）零拷贝直传；Write-Back 执行 `Clean` 后零拷贝直传；不可达域（如 `DTCM`）经所属主控域 Bounce 槽分片搬运。
   - **RX**：只读窗口立即返回 `OS_PERMISSION_DENIED`；可达且首尾均按 `cache_line_bytes` 对齐时执行前/后双 `Invalidate` 零拷贝直传；首尾未对齐时采用“首尾残片 Bounce + 中间完整对齐段双 Invalidate 零拷贝直传”，**严禁对非对齐首尾执行 `Invalidate`**；禁止 Bounce 且不满足条件时立即返回 `OS_DMA_UNREACHABLE` 或 `OS_ALIGNMENT_ERROR`，严禁静默降级为轮询。

## 后果

- 应用可安全传入 Flash 常量、`DTCM` 数组或栈上任意未对齐局部缓冲区发起 UART/SPI/MTD DMA 收发，栈上同行相邻变量零踩踏（由 Host `typed_dma_canary` 与板上 `typed_uart_test` 双重验证）。
