# 强类型驱动框架演进与实施清单（Roadmap）

> **文档定位**：记录强类型驱动框架、底层平台控制器与关键系统能力的**已完成基线**与**未来实施清单**。  
> **架构约束**：所有实施条目均须遵守 [产品与系统架构总纲（PRODUCT-ARCHITECTURE.md）](PRODUCT-ARCHITECTURE.md) 与 [v2 重构需求规格（v2-requirements.md）](v2-requirements.md)（零 `void*`、纯标准 FDT、Host 构建期物理校验、全可缓存内存 + 内核全托管 DMA、最小化侵入上游 NuttX）。

---

## 1. 已完成并实板验证基线

| 领域 | 状态 | 核心能力与验收记录 |
| --- | --- | --- |
| **核心底座与工具链** | 已完成 | 纯标准 FDT（`0xd00dfeed`）引导、编译期时钟/早期串口 C 结构体、CSConfig 7 开源核心解耦（0 边界违规）、全可缓存 DMA + 32B Cache Line 托管 |
| **STM32H723 基础设施 Provider** | 已完成 | RCC（含多路外设核时钟）、GPIO（含 `*_C` 模拟开关焊盘闭合与 EXTI0..15 去抖分发）、NVIC IRQ、DMA1/DMA2、Memory 域拓扑 |
| **UART 外设族** | 已完成 | `open -> send / read -> close` 极简循环 DMA 接收、`/dev/console` 平滑交接、USART1/USART2 实板验证 |
| **SPI + MTD 外设族** | 已完成 | 共享主控多从机并发 + 事务互斥仲裁、片外 `W25Qxx` 器件包（`AlsoSupport` 预留验证） |
| **BLOCK + SDMMC 外设族** | 已完成 | SDMMC2 4-bit IDMA 50 MHz、热插拔 EXTI 防抖、FAT32 自动挂载与卸载、多任务并发压测通过 |
| **USB 2.0 Device 4 合 1 复合设备** | 已完成 | 全 USB AHB DMA（`TransportMode.Dma`）、WinUSB Vendor Bulk、CDC-ACM VCOM、MSC 读卡器（32 KB Ping-Pong 双缓冲，FS 实测峰值 1.01 MB/s）、CDC-NCM 虚拟网卡（双向 `ping <1ms`） |
| **FMC SDRAM 外部内存控制器** | 已完成 | `OS_FAMILY_NONE` Stage 10 统一 DTB 启动 + 开发者直填强类型参数（无颗粒器件包）+ `IMemoryWindowContributor` 单一事实源 + SYSCFG I/O 补偿 + MPU R10 WBWA + `kmm_addregion`；V1.3 实板 32 MB @ 91.67 MHz（`D1Hclk / 3`, CL=3）24 MB memtest & DMA 全过，实测写 168.5 MB/s / 读 112.5 MB/s / `memcpy` 60.4 MB/s |

---

## 2. 已拍板的架构约定（FMC SDRAM 范式）

- **底层内存控制器归属 `OS_FAMILY_NONE`**：FMC SDRAM 初始化后即成为线性内存与系统堆，不建立应用层 `os_fmc_*` 读写外设族，也不为各类 SDRAM 颗粒建独立器件包，由板卡开发者在 `board.cs` 强类型直填几何与时序参数，Host 构建期完成引脚/时钟/RM0468 时序/刷新计数全校验，并自动贡献 `/memory-windows`。

---

## 3. 未来实施清单（按建议优先级排序）

### 阶段一：高频通用外设族

1. **GPIO 外设族（数字 IO + EXTI 事件）**
   - 强类型单引脚输入/输出/翻转/开漏/推挽/上下拉配置；
   - 零后台线程的轻量侵入式 EXTI 边沿事件监听器（复用现有 `stm32h7_gpio_provider` 与 EXTI0..15 分发基础）；
   - 为后续 I2C 器件复位/中断脚、以太网 PHY 复位/中断脚、工业 DI/DO、按键与 LED 提供统一上层 API。

2. **I2C 外设族（共享主控总线）**
   - 沿用与 SPI 对称的“共享主控多从机多会话并发 + 事务级互斥仲裁”模型；
   - 7-bit/10-bit 从机地址在设备树与别名上强类型绑定；
   - 原生支持 `write`、`read` 及组合事务 `write_then_read`（Repeated-START）；
   - 标配总线死锁（SDA 被从机拉死）9-clock 恢复机制；极短寄存器读写走 `Poll` 快径、大块传输走 `Irq/Dma`；
   - 配套落地至少一个片外 I2C 器件包（如 EEPROM / RTC / 传感器）验证跨芯片解耦。

3. **PWM 外设族（定时器输出）**
   - 强类型通道频率/周期、占空比、极性、启停及（高级定时器可选的）互补输出、死区与刹车；
   - **Host 构建期物理校验**：同一定时器（TIMx）下多通道共享预分频/重装载（PSC/ARR）的频率冲突在编译期直接报错；
   - 沉淀 STM32 通用/高级定时器（TIM）共享基础设施抽象。

4. **ADC 外设族（模拟量采集）**
   - 明确拆清两类模型避免大杂烩：
     - **同步采集模式**：单次/多通道规则组同步采样（带采样时间、校准与原始值/毫伏换算）；
     - **连续流式模式**：定时器触发 + 循环 DMA 缓冲采样（复用全可缓存 32B 对齐循环环语义，服务波形/电流环采样）。
   - Host 构建期校验通道引脚模拟模式、参考电压与时钟频率上限。

### 阶段二：工业通信与网络外设族

5. **FDCAN 外设族（工业现场总线）**
   - 统一 Classic CAN 2.0 与 CAN-FD 强类型帧结构（标准/扩展 ID、BRS、ESI、最高 64B DLC）；
   - 强类型硬件过滤器表、接收环形缓冲 + 轻量侵入式事件监听器；
   - **Host 构建期物理校验**：仲裁段与数据段波特率、预分频、Time Quanta 及采样点（如 75%–87.5%）误差校验，STM32H7 FDCAN Message RAM 静态分区防越界校验。

6. **物理以太网（ETH MAC + 片外 PHY 器件包）**
   - 遵循总纲 3.1：业务网络通信走标准 POSIX Socket，驱动层复用 `usb_net_netdev` 验证成熟的 NuttX `netdev` 极简桥接；
   - **驱动解耦**：芯片侧负责 ETH MAC + MDIO 控制器；PHY 芯片（如 LAN8720 / YT8512 / DP83848）作为芯片无关的片外器件包放在树外 `modules/<Vendor>/devices/`；
   - **STM32H7 专项硅前审计**：重点核验 D2 SRAM（`0x30000000`）DMA 描述符环、RX/TX 缓冲 32B 对齐与 Cache/MPU 一致性。

### 阶段三：片外大存储、多板闭环与系统完善

7. **OCTOSPI1 NOR Flash / XIP 控制器**
   - 对应板载 64 MB OCTOSPI1 NOR Flash（`0x90000000`）；
   - 支持作为 `OS_FAMILY_MTD` 裸存储挂载文件系统，或按需支持 Memory-Mapped XIP（与 Stage 0/MPU 策略联动）。

8. **外部 Flash DTB 多板切换实板验收（R1 核心试金石）**
   - 将衍生板（如 `derived/board_b.cs`）生成的独立 `.dtb` 烧录至外部 DTB 分区（`0x080E0000`）；
   - 实板验收：**不重新编译固件**，仅替换 DTB 即可切换外设拓扑与别名；同时验证 CRC/指纹损坏时自动回退至固件内嵌默认 DTB。

9. **其他按需扩展与生态闭环**
   - 基础系统外设：RTC（实时时钟与备份域）、IWDG/WWDG（看门狗）、DAC；
   - 显示与人机：LTDC / 并口显示控制器（如有屏幕需求）；
   - 文档同步与 C# NativeAOT 端到端集成：同步刷新架构概要与公开 API 索引，并对接 C# NativeAOT 应用层绑定（利用已落地的 32 MB FMC SDRAM 堆与强类型外设）。
