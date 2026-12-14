# 强类型驱动框架演进与实施清单（Roadmap）

> **文档定位**：记录强类型驱动框架、底层平台控制器与关键系统能力的**已完成基线**、**全平台宏观宪法**与**未来实施清单**。  
> **架构约束**：所有实施条目均须遵守 [产品与系统架构总纲（PRODUCT-ARCHITECTURE.md）](PRODUCT-ARCHITECTURE.md) 与 [v2 重构需求规格（v2-requirements.md）](v2-requirements.md)（零 `void*`、纯标准 FDT、Host 构建期物理校验、全可缓存内存 + 内核全托管 DMA、最小化侵入上游 NuttX）。

---

## 1. 已完成并实板验证基线

| 领域 | 状态 | 核心能力与验收记录 |
| --- | --- | --- |
| **核心底座与工具链** | 已完成 | 纯标准 FDT（`0xd00dfeed`）引导、编译期时钟/早期串口 C 结构体、CSConfig 6 开源核心解耦（0 边界违规）、全可缓存 DMA + 32B Cache Line 托管 |
| **STM32H723 基础设施 Provider** | 已完成 | RCC（含多路外设核时钟）、GPIO（含 `*_C` 模拟开关焊盘闭合与 EXTI0..15 去抖分发）、NVIC IRQ、DMA1/DMA2、Memory 域拓扑 |
| **UART 外设族** | 已完成 | `open -> send / read -> close` 极简循环 DMA 接收、`/dev/console` 平滑交接、USART1/USART2 实板验证 |
| **SPI + MTD 外设族** | 已完成 | 共享主控多从机并发 + 事务互斥仲裁、片外 `W25Qxx` 器件包（`AlsoSupport` 预留验证） |
| **BLOCK + SDMMC 外设族** | 已完成 | SDMMC2 4-bit IDMA 50 MHz、热插拔 EXTI 防抖、FAT32 自动挂载与卸载、多任务并发压测通过 |
| **USB 2.0 Device 4 合 1 复合设备** | 已完成 | 全 USB AHB DMA（`TransportMode.Dma`）、WinUSB Vendor Bulk、CDC-ACM VCOM、MSC 读卡器（32 KB Ping-Pong 双缓冲，FS 实测峰值 1.01 MB/s）、CDC-NCM 虚拟网卡（双向 `ping <1ms`） |
| **FMC SDRAM 外部内存控制器** | 已完成 | `OS_FAMILY_NONE` Stage 10 纯硬件控制器（无 `kmm_addregion`，采用路径 B 运行期切分：[designs/sdram-runtime-partitioning.md](designs/sdram-runtime-partitioning.md)）+ 开发者直填强类型参数（无颗粒器件包）+ `IMemoryWindowContributor` 单一事实源（初始 `NONE` → Stage 10 原地热升 `RW`）+ SYSCFG I/O 补偿 + MPU R10 WBWA；V1.3 实板 32 MB @ 91.67 MHz（`D1Hclk / 3`, CL=3）24 MB memtest & DMA 全过，实测写 168.5 MB/s / 读 112.5 MB/s / `memcpy` 60.4 MB/s |
| **Step 0 平台底座减负与治理** | 已实现（待实板复核） | 引脚硬件描述条目瘦身 `36B -> 8B`（后续在 Wave C 压缩为 22-bit `stm32h7_pin_spec`）+ `GPIO_MODE_ANALOG` / `closeAnalogSwitch` + 零 `void*` 侵入式 `stm32h7_exti_listener`；精确 `config_arena`（30 设备仅 `25,120 B`）与 `resource_pool`（69 项）；`DriverCapacity` 管控 `OS_FAMILY_NONE`；`IStm32H7ClockConsumer` + `PLL2P/Q`（独立专家评审 `APPROVE`） |
| **GPIO 外设族 (`OS_FAMILY_GPIO = 11u`)** | 已实现（待实板验收） | 逻辑态/逻辑边沿、内嵌 `struct wdog_s` 零线程去抖、侵入式 `os_gpio_listener` + `wait_edge`、`IGpioNode` 芯片无关接口；V1.3 7 路 GPIO + `typed_gpio_test`（独立专家评审 `APPROVE`） |
| **I2C 外设族 (`OS_FAMILY_I2C = 3u`)** | 已实现（待实板验收） | 共享主控多从机 FIFO 仲裁、`II2cBus`、HSI 64 MHz `TIMINGR` 求解器、255B `TCR` 重载、`OS_I2C_DMA_MIN_BYTES = 16`、9-clock 总线恢复；V1.3 `i2c3` (`PA8/PC9` 400 kHz) + `typed_i2c_test`（独立专家评审 `APPROVE`） |
| **TIM 宿主 + PWM 外设族 (`OS_FAMILY_PWM = 12u`)** | 已实现（待实板验收） | 共享 `Stm32H7Tim`（`OS_FAMILY_NONE`, Stage 20，含零虚假脉冲 `TRGO` 触发器）+ 单通道 `OS_FAMILY_PWM`（`ARR_MAX=65534`、零毛刺冷启、`UDIS` 原子调频、上电防浮空强钳位、`TIM23/24` `APB1_GRP2`）；V1.3 `tim3`/`tim4` + `pwm0..2` + `typed_pwm_test`（独立专家评审 `APPROVE`） |
| **ADC 双正交族 (`OS_FAMILY_ADC = 13u` & `OS_FAMILY_ADC_STREAM = 14u`)** | 已实现（待实板验收） | `Adc`（Stage 30）+ 平面逻辑通道 `AdcChannel`（Stage 40）+ 独立循环 DMA 流 `AdcStream`（`CRefNode` 共享 `Stm32H7Tim`、16-bit HalfWord DMA、2-Half 32B Cache Line 静默隔离、`open`/`start` 拆分、16-bit→12-bit 出厂校准定点换算）；V1.3 `adc3` 三片内通道 + `tim6` 20 kHz + `adc1_wave` (`PA6/PB1`) + `typed_adc_test`（独立专家评审 `APPROVE`） |
| **FDCAN 外设族 (`OS_FAMILY_CAN = 15u`)** | 已实现（待实板验收） | 88B Classic + CAN-FD 64B 帧、独占全双工、`IChip.CompileBoardDevices` 10 KB Message RAM 自动紧致排布（`<= 2559W`）、`PLL2Q = 80 MHz`（0.00% 误差 + ≥2 Mbps 自动 TDC）、全部 8 大 ST HAL/硅坑规避；V1.3 双路 `can0` (`PB9/PB8`) + `can1` (`PB13/PB12`) 500k/5M + `typed_can_test`（独立专家评审 `APPROVE`） |
| **OS 多内存域管理器** | 已实现（待实板验收） | 双表正交动态结构 `g_windows`（纯 `/memory-windows` 资源树按需分配 + 精确长度紧致字符串块 + `os_dma_update_window_policy` 原地热更新，删除 `OS_MEMORY_ACCESS_DMA_ALLOC` 与 `/memory-heaps`）× `g_dma_heaps_head`（动态侵入式链表挂载多独立 `struct mm_heap_s`，`dma_heap_slot` 采用 C99 柔性数组 `char name[];` 零定长名字截断：`pref=0` `axi_heap`/`KRN_HEAP`、`pref=1` 路径 B 运行期 `os_dma_register_heap` / `os_dma_unregister_heap` / `os_dma_alloc_from_heap` 挂载的 `sdram_heap`、`pref=2` Post-Link ELF `SHF_ALLOC` 自动推导工具 `patch_onchip_heaps.py` 原位回填 **v3** 无名芯片自适应 `os_onchip_heap_table_header`（24 B 表头 + `capacity * 40 B` 无名条目 + IEEE CRC-32；STM32H723ZG 上 `g_os_onchip_heaps` 仅 344 B，彻底消除名字长度封顶、容量硬上限与 DMA 名称上限宏），启动时由 `os_dma_apply_onchip_heaps()` 从 `/memory-windows` 资源树直接派生 `<window>` / `<window>_<frag_idx>` 堆名并以三阶段 `g_topology_updating` 原子发布）；调用者持有 `os_dma_mapping` 值结构体 + O(1) `g_active_mappings` 活跃计数（彻底消除静态映射/窗口/堆数组上限）；Delete-First 删除 DMA 层全局静态 Bounce 池（区别于 `BlockFamily.cs` 在块设备层生成的 512B 扇区对齐 Bounce 池 `g_os_block_bounce_pool`）、零自定义链接器段、全外设族 DMA 审计（[designs/memory-manager.md](designs/memory-manager.md) & [designs/sdram-runtime-partitioning.md](designs/sdram-runtime-partitioning.md)，独立专家评审 `APPROVE`） |
| **统一 24 槽 `DMA1/DMA2/BDMA` Provider** | 已实现（待实板验收） | `stm32h7_dma_provider` 扩展至 24 槽（DMA1 `0..7` / DMA2 `8..15` / BDMA `16..23` + `DMAMUX2`）、抽取共享幂等 `stm32h7_enable_io_compensation()`、解锁 `ADC3`/`I2C4`/`SPI6` BDMA 模式；V1.3 `adc3` 升级 BDMA（`BDMA.Channel0`）（[designs/bdma-memory.md](designs/bdma-memory.md)，独立专家评审 `APPROVE`） |
| **物理以太网 (`OS_FAMILY_ETH = 16u`) + 统一 `netdev_bridge` + `Motorcomm YT8512H` PHY** | 已实现（待实板验收） | Delete-First 整文件删除 `usb_net_netdev.c`、抽离统一 `os_netdev_bridge`（`usb0`/`eth0` 共用、多槽 TX 锁外回收）、STM32H723 RMII MAC（Stage 30、`D2_SRAM` 32B 缓存安全描述符环、零 Non-Cacheable MPU 特例）+ 芯片无关 `Motorcomm YT8512H` PHY（Stage 40、`IGpioNode` `phy_rst`）；V1.3 `eth0`/`phy0`/`phy_rst` + `typed_eth_test`（[designs/eth.md](designs/eth.md)，独立专家评审 `APPROVE`） |
| **STM32H7 双路 `OCTOSPI1/2` NOR Flash + `OS_FAMILY_MTD` XIP (`0x90000000` / `0x70000000`)** | 已实现（待实板验收） | 复用 `OS_FAMILY_MTD = 4u`、全面泛化双路 `OCTOSPI1/2`（MPU R12/R13、IOManager Port 1/2、配对 Gate-6 校验、修复 ST HAL 双路 Quad-SPI `IOHighPort == NONE` 断言坑）、新增 `os_mtd_xip_enter/exit` 严格仲裁 XIP 互斥并配对 `os_dma_update_window_policy` 原地刷新、`IMemoryWindowContributor` 自动贡献外部窗口；V1.3 `ospi0` (`U13 W25Q512JVEIQ` @ 100 MHz) + `typed_ospi_test`（[designs/octospi.md](designs/octospi.md)，独立专家评审 `APPROVE`） |
| **Wave 1–3 + Zero-Name-Cap v3 可扩展性与资源树/CSConfig 优先重构** | 已实现（全套 Host/C#/Python/ARM 验证通过） | **零孤儿 `OS_CFG_*` 宏 + 零硬编码 `MAX_N` 静态数组 + 零人为名字长度封顶**：(1) `OS_DRIVER_WITH_PRIV` / `dev->drv_priv` + CSConfig 精确驱动私有池 `g_os_drv_priv_*[EXACT_N]`（Gate-1 固件指纹纳入 `driverCapacities`，全仓 14 个驱动 / 16 处注册完成迁移）；(2) `dtb_decode.c` 瞬态化（`decode_ctx` 启动期堆分配、启动后即刻释放，0 B 常驻 `.bss`）与 `boot.c` `g_dma_bindings` 动态化；(3) `dma.c` 全动态双表（`g_windows` 精确长度紧致字符串块 + 侵入式 `g_dma_heaps_head` 与 `dma_heap_slot` C99 柔性数组 `char name[];` + 调用者持有 `os_dma_mapping` 值结构体 + **v3** 无名 `os_onchip_heap_table_header` 24 B + `capacity * 40 B`、`g_os_onchip_heaps` = 344 B + `os_dma_apply_onchip_heaps()` 从 `/memory-windows` 直接派生堆名并三阶段 `g_topology_updating` 原子发布；彻底消除固定名字/容量封顶）；(4) 多 TF 卡 `block_automount.c`（无限侵入式链表共享 1 条事件 kthread，`block_automount_slot` 采用单一 C99 柔性字节块 `str_blob[]` 精确存放 `dev_path` / `mount_point` / `fstype`，彻底消除路径与文件系统类型定长上限）；(5) SPI & I2C 无限从机会话（动态侵入式链表 + 4B `os_handle_pack(session_id, gen)`，彻底移除旧的固定会话数上限宏）；(6) 双路 `OCTOSPI1/2` 与多实例 USB OTG 泛化；(7) 事件监听器统一迁至无界侵入式链表 `os_typed_watcher_list`（彻底消除块/USB 监听器数量硬顶），全部运行期可调参数按外设族就近声明在 `nuttx/drivers/typed/*/CSConfig.cs` 并导出为 `CONFIG_OS_*`（如 `CONFIG_OS_BLOCK_OPEN_TIMEOUT_MS`、`CONFIG_OS_BLOCK_VFS_IO_TIMEOUT_MS`、`CONFIG_OS_BLOCK_AUTOMOUNT_STACKSIZE`、`CONFIG_OS_BLOCK_AUTOMOUNT_PRIORITY`、`CONFIG_OS_CONSOLE_MAX_POLLWAITERS`、`CONFIG_OS_NETDEV_BRIDGE_MAX_TX_SLOTS`、`CONFIG_OS_USB_DEV_MAX_FUNCTIONS`、`CONFIG_OS_USB_DEV_MAX_SERIAL_LEN`、`CONFIG_OS_USB_NET_MAX_RX_DATAGRAMS` 等） |
| **宏观架构审计治理（Wave A + Wave B + Wave C）** | 已实现（全套 Host/C#/Python/ARM 验证通过） | **Wave A（跨架构健壮性与 Delete-First 清理）**：(1) 全仓 C 外设族与 CSConfig 统一接入 `os_dma_cache_line_bytes()` + `CONFIG_OS_DCACHE_LINE_BYTES`（零硬编码 32B 缓存行常量），`dma.c` 补齐 `clean_invalidate` TX 回退；(2) `console.c` 改用可移植临界区守卫并消除 512 B 栈位图开销；(3) `dma.c` 查询 API 无 UAF 改造（4 参 `os_dma_get_heap_info(..., name_buf, name_buf_size)` + `out->name_len`，`os_dma_get_memory_topology()` 收敛为不可变纯窗口只读视图 `heaps = NULL, heap_count = 0`）；(4) `eth.c` / `netdev_bridge.c` 拆卸对称性与 O(1) 栈 TX 排空；(5) 按 §6.4 支持无头衍生板 `Chosen.Console = null`；(6) 精确按驱动 `drv_priv` 配额核算；(7) 整目录删除死代码 `core_uart/`；(8) 消除冷启动期重复同步。<br/>**Wave B（精确 ARM32/64 `g_os_config_arena` 收缩）**：Host 按目标架构（ARM32 / Host 64-bit）真实 `sizeof`/对齐精确推导 `g_os_config_arena` 并内置衍生板溢界守门，立省 **14.6 KB** SRAM。<br/>**Wave C（纯标准 Linux FDT DTB 深度瘦身 `-33.3%`）**：`board.dtb` 由 **`45,420 B -> 30,284 B`**（减重 33.3%）：引入标量 cell 数组（`OS_DTB_FIELD_ARRAY_*`）、22-bit `stm32h7_pin_spec` 单 cell 引脚复用编码、统一 39-pin SDRAM GPIO 资源节点，并消除 7 个 STM32H7 驱动中 `/hw-config` 与 `/resources` 的双份冗余。 |

---

## 2. 已拍板的架构约定与宏观宪法

- **底层基础设施宿主归属 `OS_FAMILY_NONE`**：FMC SDRAM（Stage 10）、共享定时器 `Stm32H7Tim`（Stage 20）、同步按需 ADC 控制器 `Adc`（Stage 30）均不建立虚假应用外设族，容量由 `Firmware.Capacity` 按 `DriverRef` 管控；FMC SDRAM 由板卡开发者在 `board.cs` 强类型直填几何与时序参数并自动贡献 `/memory-windows`。
- **资源树与 CSConfig 优先铁律（Wave 1–3 + Zero-Name-Cap v3 已全量落地）**：
  - 严禁在 C 代码中私自写死 `MAX_N` 静态数组或孤儿 `OS_CFG_*` 宏；驱动实例私有态统一通过 `OS_DRIVER_WITH_PRIV` / `dev->drv_priv` 绑定 CSConfig 精确生成的 `g_os_drv_priv_*[EXACT_N]`（Gate-1 固件指纹已纳入 `driverCapacities`）；
  - 启动期临时解析态（`dtb_decode.c` `decode_ctx`）按需堆分配并在启动后立即释放（0 B 常驻 `.bss`），动态增长集合（DMA 窗口/堆、SPI/I2C 从机会话、多 TF 卡 automount、USB OTG 实例）采用侵入式链表或动态数组；窗口名与堆名/路径/文件系统类型全面采用精确长度紧致字符串块或 C99 柔性数组（`dma_heap_slot.name[]`、`block_automount_slot.str_blob[]`），彻底消除固定字符串长度与片上堆容量硬上限；
  - 事件监听器统一采用无界侵入式链表 `os_typed_watcher_list`；真正属于运行期可调/平台策略的参数按外设族就近声明在 `nuttx/drivers/typed/*/CSConfig.cs` 并导出为 `CONFIG_OS_*`（如 `CONFIG_OS_BLOCK_OPEN_TIMEOUT_MS`、`CONFIG_OS_BLOCK_VFS_IO_TIMEOUT_MS`、`CONFIG_OS_BLOCK_AUTOMOUNT_STACKSIZE`、`CONFIG_OS_BLOCK_AUTOMOUNT_PRIORITY`、`CONFIG_OS_CONSOLE_MAX_POLLWAITERS`、`CONFIG_OS_NETDEV_BRIDGE_MAX_TX_SLOTS`、`CONFIG_OS_USB_DEV_MAX_FUNCTIONS`、`CONFIG_OS_USB_DEV_MAX_SERIAL_LEN`、`CONFIG_OS_USB_NET_MAX_RX_DATAGRAMS`、`CONFIG_OS_DISPLAY_MAX_DIRTY_RECTS`、`CONFIG_OS_GFX2D_BATCH_CHUNK`、`CONFIG_OS_CRC_SLICE_BYTES`、`CONFIG_OS_RNG_SLICE_BYTES` 等）。
- **统一 `os_family_kind` 零碰撞编号（完整 26 外设族 + `OS_FAMILY_NONE = 0u`）**：`OS_FAMILY_UART = 1u`、`OS_FAMILY_SPI = 2u`、`OS_FAMILY_I2C = 3u`、`OS_FAMILY_MTD = 4u`、`OS_FAMILY_BLOCK = 5u`、`OS_FAMILY_USB_DEV = 6u`、`OS_FAMILY_USB_SERIAL = 7u`、`OS_FAMILY_USB_BULK = 8u`、`OS_FAMILY_USB_MSC = 9u`、`OS_FAMILY_USB_NET = 10u`、`OS_FAMILY_GPIO = 11u`、`OS_FAMILY_PWM = 12u`、`OS_FAMILY_ADC = 13u`（同步按需逻辑通道族）、`OS_FAMILY_ADC_STREAM = 14u`（定时触发循环 DMA 流独立族）、`OS_FAMILY_CAN = 15u`、`OS_FAMILY_ETH = 16u`、`OS_FAMILY_DISPLAY = 17u`、`OS_FAMILY_GFX2D = 18u`、`OS_FAMILY_JPEG = 19u`、`OS_FAMILY_INPUT = 20u`、`OS_FAMILY_RTC = 21u`、`OS_FAMILY_WDT = 22u`、`OS_FAMILY_CRC = 23u`、`OS_FAMILY_RNG = 24u`、`OS_FAMILY_DAC = 25u`、`OS_FAMILY_TIMER = 26u`。
- **全平台 C API 宏观一致性铁律**：
  1. 每个族句柄必带 `_Static_assert(sizeof(os_<fam>) == 4u, ...)` 与 `#define OS_<FAM>_INVALID ((os_<fam>){ 0u })`；
  2. 每个族强制标配 `os_<fam>_open_path(const char *path, ...)`，支撑未来 C# NativeAOT 通过 CSConfig 生成 `Devices.g.cs` UTF-8 路径零胶水直调；
  3. **`get_info`（静态能力/几何/配置快照）与 `get_state`（动态运行态/故障锁存/统计计数）严格分家**，严禁混装，禁止无用 `bool open` 字段；
  4. 所有 `set_listener` / 边沿等待的掩码参数统一用 **`uint32_t`**（保证 C++ 兼容）；
  5. **`close()` 统一截止期铁律**：所有外设族的 `close()` 均统一携带 `os_deadline` 参数（包括 `os_pwm_close(os_pwm pwm, os_deadline deadline)`），以统一安全排空在途操作并保持全族签名对称；
  6. 统一参数顺序：`handle`, 输入参数..., 输出缓冲/指针..., `os_deadline`, 可选 `out_info`；
  7. **C# NativeAOT 边界**：侵入式 ISR 监听器 `os_*_listener` 仅限 C 侧零阻塞唤醒信号量；C# 托管侧统一走同步阻塞 `read`/`wait_edge` + `CancellationToken -> abort()`。

---

## 3. 未来实施清单（按建议优先级排序）

### Step 0：平台底座减负与治理（已完成，见第 1 节）

在启动阶段一多节点外设族（GPIO / I2C / PWM / ADC）编码之前，必须先完成以下 4 项底座治理，杜绝静态内存与 DTB 体积随节点数失控膨胀：

1. **精确 `config_arena` 与 `resource_pool` 估算**：终结当前按约 `3 KB/设备` 粗放静态膨胀的做法，改为 Host 构建期基于设备实际配置结构体尺寸与资源条目精确求和 + 安全裕量，大幅压降多引脚 GPIO / 多通道 PWM / ADC 拓扑的 RAM 静态开销。
2. **引脚硬件描述条目瘦身与 GPIO Provider 协同增强**：精简引脚硬件描述条目（后续在 Wave C 压缩为 22-bit `stm32h7_pin_spec`，大幅压降 DTB 体积）；补齐 `initial_high`（消除低有效复位脚上电毛刺）、`Analog` 模拟模式、`closeAnalogSwitch` 显式开关控制（供 ADC 模拟脚保持 OPEN）；将 `stm32h7_gpio_exti_attach` 迁为侵入式 `stm32h7_exti_listener`（全芯片彻底零 `void*`）。
3. **`H723ClockPlan` 骨架可扩展性与 `IStm32H7ClockConsumer` 反转校验**：解耦持续增加的外设核时钟字段（TIM 倍频、`I2C1235SEL`、`PLL2P/ADCSEL`、`PLL2Q/FDCANSEL` 等），通过 `IStm32H7ClockConsumer` 接口反转由外设节点主动上报时钟需求并由时钟方案统一校验跨板复用冲突。
4. **`OS_FAMILY_NONE` 按 `DriverRef` 容量治理**：扩展 `Firmware.Capacity` 支持按 `DriverRef` 独立管控 `OS_FAMILY_NONE` 基础设施宿主（如 `Stm32H7Tim`、`Adc`、`Stm32H7FmcSdram`）的静态池容量上限，支撑共享定时器与控制器多实例预留。

---

### 阶段一：高频通用外设族与多板 DTB 试金石

1. **GPIO 外设族（`OS_FAMILY_GPIO = 11u`）** — 定稿设计规范：[designs/gpio.md](designs/gpio.md)（✅ 已实现并通过专家评审，待实板验收）
   - 单引脚单会话独占、逻辑有效态（`ACTIVE/INACTIVE`）与逻辑边沿（`ACTIVATE/DEACTIVATE/BOTH`）；
   - **Delete-First**：一期砍掉运行期切方向配置接口与重配能力标志（含 `allowReconfig`），双向读写统一走开漏输出，消除切方向烧 IO 风险；
   - 内嵌 NuttX `struct wdog_s` 零后台线程去抖 + 侵入式 `os_gpio_listener`（`uint32_t` 掩码）+ 同步阻塞 `os_gpio_wait_edge`；
   - 在 CSConfig 侧暴露芯片无关接口 **`IGpioNode : IDeviceNode`**，供片外器件通过 `CRefNode` 引用复位/中断/使能脚。

2. **I2C 外设族（`OS_FAMILY_I2C = 3u`）** — 定稿设计规范：[designs/i2c.md](designs/i2c.md)（✅ 已实现并通过专家评审，待实板验收；芯片无关片外 `AT24Cxx` 器件包已实现于 `modules/Memory/devices/at24cxx/`，设计规范见 [designs/eeprom-24cxx.md](designs/eeprom-24cxx.md)）
   - 与 `OS_FAMILY_SPI` 对称的共享主控多从机模型（事务 FIFO 互斥仲裁、片外器件挂接 `II2cBus` 绑定业务族别名）；
   - **Delete-First**：一期仅支持 7-bit 寻址（`uint16_t addr` 留 16-bit 宽无损兼容未来，砍掉 10-bit 死代码）；砍掉运行期动态降速切 `TIMINGR` 与 `slave_cfg.max_hz`，每条总线按 `board.cs` 单一标称速率运行，Host 仅求解 1 份精确 `TIMINGR`；
   - `OS_I2C_DMA_MIN_BYTES = 16` 短包自动借道 `step_irq`、默认核时钟 `HSI (64 MHz)`、`I2C4` 一期走 `Poll/Irq`、标配 9-clock 总线恢复；
   - 已配套落地芯片无关片外 I2C 器件包 `AT24Cxx` EEPROM（`modules/Memory/devices/at24cxx/`）验证跨芯片解耦。

3. **PWM 外设族（`OS_FAMILY_PWM = 12u`）** — 定稿设计规范：[designs/pwm.md](designs/pwm.md)（✅ 已实现并通过专家评审，待实板验收）
   - **一期极致瘦身**：聚焦共享宿主 `Stm32H7Tim`（`OS_FAMILY_NONE`, Stage 20，容量按 `DriverRef` 管控）+ 单通道通用 PWM（`OS_FAMILY_PWM`, Stage 30：`duty_ppm` + `pulse_ns`、`polarity`、`idle_level`、`ARR_MAX = 65534` 零毛刺 100%、`UDIS` 原子调频、停波安全强钳位）；
   - 一期零中断、零 `listener`、零 `abort`，关闭接口统一采用 `os_pwm_close(os_pwm pwm, os_deadline deadline)`（与全族排空契约保持一致）；
   - 互补 `CHxN`、死区 `DTG`、中心对齐、`BKIN/BKIN2` 刹车、PWM 故障监听器与清故障接口整体划入阶段二电力电子与电机联动扩展。

4. **ADC 双正交外设族（`OS_FAMILY_ADC = 13u` & `OS_FAMILY_ADC_STREAM = 14u`）** — 定稿设计规范：[designs/adc.md](designs/adc.md)（✅ 阶段 A 已实现并通过专家评审，待实板验收）
   - **彻底拆为两个 1:1 独立外设族**：
     - `OS_FAMILY_ADC = 13u`：控制器 `Adc`（`OS_FAMILY_NONE`, Stage 30）+ 平面独立逻辑通道子节点 `AdcChannel`（Stage 40，如 `"ain_vrefint"`，绝无斜杠路径别名），API 精简保留 `read_raw` / `read_uv` / `sample_group_raw` / `read_vref_uv` / `read_temp_mc`；
     - `OS_FAMILY_ADC_STREAM = 14u`：独立流节点 `AdcStream`（独占物理 ADC 控制器、内联扫描序列、1:1 对齐 `os_adc_stream_alias` 与 `OptionalAliases`），触发源通过 **`CRefNode` 引用共享 `Stm32H7Tim`**（`AdcTrigger.TimTrgo(tim6)`）；
   - 阶段 A 闭环 `ADC1/2` 全三态（含 16-bit DMA 流）+ `ADC3` 按需；`ADC3` BDMA 已随第 7 项统一解锁（V1.3 `adc3` 已升级 `BDMA.Channel0`）。

5. **外部 Flash DTB 多板切换实板验收（R1 核心试金石，趁 `board_b` 提前插入）**
   - 趁阶段一 GPIO / PWM / I2C 与衍生板 `derived/board_b.cs`（如主板 `PE2/PE4/PE5` 作按键/LED/PWM，衍生板切换为 SPI4 + W25Qxx 或跨 TIM 切换）就绪，**立即提前完成外部 Flash DTB 分区（`0x080E0000`）实板闭环**；
   - 验收：**不重新编译固件**，仅替换外部 DTB 即可切换外设拓扑与别名；同时验证 CRC/指纹损坏时自动回退至固件内嵌默认 DTB。

---

### 阶段二：工业通信、网络、电力电子扩展与统一 BDMA

6. **FDCAN 外设族（`OS_FAMILY_CAN = 15u`）** — 定稿设计规范：[designs/fdcan.md](designs/fdcan.md)（✅ 已实现并通过专家评审，待实板验收）
   - 单会话独占全双工、统一 Classic CAN 2.0 + CAN-FD 强类型帧（`os_can_frame` 88B）、`os_can_send` 入 TxFIFO + `os_can_drain` 排空；
   - `PLL2Q = 80 MHz` 静态求解 0.00% 误差波特率与 TDC、Host 自动紧致排布共享 10 KB Message RAM（`<= 2559 words`）、统一 `IT0` 单中断线、显式 `os_can_recover_bus_off` 恢复；
   - 依托 V1.3 板载双 `TJA1051T/3` 完成 5 Mbps BRS 64B 零仪器对测。

7. **OS 多内存管理器 + 统一 BDMA（零自定义链接器段，已升级为全动态双表 + Zero-Name-Cap v3 自适应回填表）** — 定稿设计规范：[designs/memory-manager.md](designs/memory-manager.md)、[designs/sdram-runtime-partitioning.md](designs/sdram-runtime-partitioning.md) & [designs/bdma-memory.md](designs/bdma-memory.md)（✅ 已实现并通过专家评审，待实板验收）
   - **三层正交 + Post-Link 自动推导**：DTB 回归纯 `/memory-windows` 硬件物理地址地图（动态 `g_windows` + 精确长度紧致字符串块 + `os_dma_update_window_policy` 原地热更新）；片上空闲 RAM 由 Post-Link `patch_onchip_heaps.py` 扫描全部 ELF `SHF_ALLOC` 段与 `krn_heap_range` 自动扣减、原位回填 **v3** 芯片自适应无名 `os_onchip_heap_table_header`（`24 + capacity * 40 B`，STM32H723ZG 上 `g_os_onchip_heaps` 仅 344 B，容量由 CSConfig 按内存窗口精确推导，零名字封顶与零容量硬顶）+ IEEE CRC-32（覆盖 `[12 .. 24 + capacity * 40 - 1]`），内核经 `os_dma_apply_onchip_heaps()` 验签后直接从 `/memory-windows` 资源树派生 `<window>` / `<window>_<frag_idx>` 堆名并以三阶段 `g_topology_updating` 原子发布到侵入式链表 `g_dma_heaps_head`（`dma_heap_slot` 使用 C99 柔性数组 `char name[];`）作为 `pref=2` 独立堆（`D2_SRAM` / `D3_SRAM4`）；片外 FMC SDRAM 采用纯硬件驱动 + 路径 B 运行期通过 `os_dma_register_heap` / `os_dma_unregister_heap` / `os_dma_alloc_from_heap` 动态移交剩余子区间为 `pref=1` `sdram_heap`（`pref=0` 为 `axi_heap`/`KRN_HEAP`；控制头放 `KRN_HEAP`，`mm_memalign` 32B 严密隔离 `mm_allocnode_s`）；DMA 映射由调用者持有 `os_dma_mapping` 值结构体并经 `g_active_mappings` O(1) 计数（彻底消除静态映射/窗口/堆数组与 `OS_CFG_MAX_DMA_*` 宏）；
   - **Delete-First**：整套删除旧 DMA 堆标志与 `OS_MEMORY_ACCESS_DMA_ALLOC`、DTB `/memory-heaps`、DMA 层全局静态 Bounce 池（区别于 `BlockFamily.cs` 在块设备层生成的 512B 扇区对齐 Bounce 池 `g_os_block_bounce_pool`）及芯片私有静态 Bounce 数组，零自定义链接器段（`flash.ld` 零改动），`patch_onchip_heaps.py` Post-Link 直接基于净剩余片上容量对主板与全部衍生板强校验 `OSCFG_MEMORY_BUDGET`（并支持 `ManualHeapWindows` 编译期与 `unregister/register` 运行期双逃生口）；
   - 统一 24 槽 `stm32h7_dma_provider`（DMA1/DMA2/BDMA）与共享 `stm32h7_enable_io_compensation()`，解锁 `ADC3` / `I2C4` / `SPI6` 的 BDMA 模式（V1.3 `adc3` 已升级 BDMA），并完成全外设族 DMA 审计。

8. **物理以太网（`OS_FAMILY_ETH = 16u` + 统一 `netdev` 薄桥 + 片外 `YT8512H` PHY）** — 定稿设计规范：[designs/eth.md](designs/eth.md)（✅ 已实现并通过专家评审，待实板验收；测试命令 `typed_eth_test`）
   - Delete-First 抽离统一 `os_netdev_bridge`（整文件删除 `usb_net_netdev.c`），业务网络直走标准 POSIX Socket；
   - MAC Stage 30 + 芯片无关 `YT8512H` PHY Stage 40（复用 `IGpioNode` `phy_rst`）+ `ifup` 启动，根除 RMII 50 MHz `SWR` 死锁；
   - 全可缓存 32B 步进描述符（`ETH_DMACCR_DSL_128BIT`）经 `os_dma_alloc(ETH_DMA)` 从 `D2_SRAM` 独立堆分配（零 Non-Cacheable MPU 特例）。

9. **二期电力电子与电机联动扩展（PWM 高级扩展 + `TRGO` 电流环）**
   - 在共享 `Stm32H7Tim` 宿主与 `OS_FAMILY_PWM` 上叠加互补 `CHxN`、死区 `DTG`、中心对齐、`BKIN/BKIN2` 硬件刹车（`AOE = 0` 锁存 + PWM 故障监听器 + 清故障接口）；
   - 落地同 TIM 多通道批量原子更新组（Phase 2 规划），并与 `OS_FAMILY_ADC_STREAM`（`TIM1_TRGO -> ADC1`）打通三相电机电流环同步闭环。

---

### 阶段三：片外大存储与生态闭环

10. **双路 `OCTOSPI1/2` NOR Flash / XIP 控制器（复用 `OS_FAMILY_MTD = 4u`）** — 定稿设计规范：[designs/octospi.md](designs/octospi.md)（✅ 已实现并通过专家评审，待实板验收；测试命令 `typed_ospi_test`）
    - 支持 `OCTOSPI1`（`0x90000000`, MPU R12, Port 1）与 `OCTOSPI2`（`0x70000000`, MPU R13, Port 2）双实例泛化，含配对 Gate-6 校验与 ST HAL 双路 Quad-SPI `IOHighPort == NONE` 修复；对应 V1.3 板载 64 MB `U13 W25Q512JVEIQ`（`0x90000000`），通过 `IMemoryWindowContributor` 自动贡献外部内存窗口取代 `board.cs` 手工条目（已删除 `board.cs` 手工窗口配置）；
    - 在 `<nuttx/typed/mtd.h>` 最小演进 `os_mtd_xip_enter/exit`，严格仲裁 XIP 互斥并配对维护 MPU Region 12/13（RO + WT + Exec）与 `os_dma_update_window_policy` 原地刷新。

11. **其他按需扩展与 C# NativeAOT 端到端闭环**
    - 生态与新硬件按需扩展：新芯片系列/封装适配、更多片外传感器/执行器器件包及并口等扩展显示后端（完整 26 外设族含 `RTC`、`WDT`（`IWDG`/`WWDG`）、`DAC`、`DISPLAY`（`LTDC`）、`GFX2D`、`JPEG`、`INPUT`、`CRC`、`RNG`、`TIMER` 均已完成基线落地）；
    - **C# NativeAOT 端到端集成**：通过 CSConfig 生成 `Devices.g.cs` UTF-8 路径零胶水对接各族 `os_<fam>_open_path` + 同步阻塞 I/O + `CancellationToken -> abort()`（基于路径 B [designs/sdram-runtime-partitioning.md](designs/sdram-runtime-partitioning.md) 将 32 MB FMC SDRAM 剩余子区间运行期移交 OS）。
