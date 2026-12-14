# ADR-003：零 `void*` 强类型句柄、侵入式后端与会话并发模型

- **状态**：已采纳并落地（WP3、WP4、WP7、WP9；后续按全可缓存 DMA 映射与控制面动态元数据方案演进修订）
- **关联决策**：DEC-2～4、DEC-11、DEC-16～17

## 背景

重构前框架模仿 COM 引入了基类接口查询、异步请求对象池、独立事件订阅对象以及串口零拷贝接收租约，导致状态机沉重且在公开与后端契约中留下了大量无类型 `void*`。

## 决策

1. **彻底删除重型抽象**：移除旧基类接口查询、异步请求队列、事件订阅对象、接收租约状态机及后台工作队列推进逻辑。
2. **带代际号的值类型句柄与调用方值对象映射**：外设会话句柄（`os_uart`、`os_spi`、`os_mtd` 等）统一为 32 位带代际号的值类型，回收槽位时递增代际号使悬空旧句柄必定返回 `OS_NOT_FOUND`；`os_dma_mapping`（`<nuttx/typed/dma.h>`）随后演进为调用方栈/结构体自持的值类型描述符（含 `caller_buf`、`dma_buf`、`bus_addr`、`length`、`state_magic` 等字段），由框架通过 `g_os_dma_active_mappings` 跟踪活跃映射计数，保持零裸 `void*` 且不再受定长映射槽池上限约束。
3. **零 `void*` 指针纪律**：所有数据缓冲统一为 `uint8_t *` / `const uint8_t *`；驱动后端（`os_uart_backend`、`os_spi_backend`、`os_mtd_backend`）与非阻塞事件回调（`os_uart_listener`、`os_irq_listener`、`stm32h7_dma_listener`）统一采用侵入式基类结构体指针加类型检查版 `OS_CONTAINER_OF`。
4. **按外设物理属性区分会话模型**：
   - 点对点外设（`os_uart`）：单会话独占，采用极简 `open → send / read → close` 模型（见 [ADR-005](ADR-005-framework-managed-dma-ioc-and-split-backend-ops.md)），底层由内核静态池提供 Cache-Line 对齐的单一路循环接收环（`open` 自动启动硬件循环 DMA 或中断接收），`os_uart_read` 在亚微秒自旋锁外按行 `Invalidate` 后单次拷入调用者任意 `buf`，并通过 `os_uart_rx_info` 精确报告溢出丢弃字节。
   - 共享总线外设（`os_spi`、`os_i2c`）：支持同一总线打开多个从机会话（拦截相同 `cs_id` / 从机地址冲突），会话间通过总线级信号量按完整事务（含 `os_spi_transfer_seq` 多段 `keep_cs_active` 序列）互斥仲裁并自动切换速率与极性相位。
   - 片外器件驱动（如 `w25qxx_driver`）在 `w25qxx.c` 中仅通过 `<nuttx/typed/spi.h>` 与 `IPin`/`ISpiBus` 抽象访问父总线，实现 100% 芯片无关。

## 后果

- `nuttx/include/nuttx/typed/**` 全目录零 `void*`；外设族 I/O 数据热路径与 ISR 上下文严格零堆分配，控制面元数据（共享总线 `os_spi`/`os_i2c` 无界多会话节点、`block_automount.c` 挂载槽、`dma_heap.c` 堆注册节点及启动期瞬态 `dtb_decode.c` 解码上下文）经有界 `os_typed_zalloc` 动态管理，彻底消除 C 代码中硬编码的静态槽位上限。
- 回调上下文严格限定为非阻塞轻量通知（发信号量、置原子标志、`poll_notify`），彻底杜绝回调重入死锁。
