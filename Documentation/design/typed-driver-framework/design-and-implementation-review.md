# 强类型驱动框架、C# 设备树 / CSConfig 与 STM32H7 适配：设计与实现问题审阅报告

> [!IMPORTANT]
> 本文是**背景材料**（问题诊断与设计推导）。**实施请以 [v2-requirements.md](v2-requirements.md) 为准**，两者冲突时一律以需求规格为准。相对本文第四部分推导稿的最终定稿差异：
> - 取消 BuiltIn 模式，固件只保留解码 DTB 一条启动路径（DEC-1）；
> - 取消独立的 `product.cs`，一份固件只由一个主板文件 `board.cs` 定义（主板硬件自动推导所需驱动 + `Firmware.AlsoSupport` 仅声明预留驱动），其它板子通过衍生板文件描述硬件差异（DEC-7、DEC-8）；
> - 4.15 中的“角色（Role）”更名为对齐 Linux 设备树的“别名（Alias，`aliases` / `chosen`）”（DEC-14）；
> - 4.8 中“每个设备的策略写进 CSConfig”取消，设备级参数直接写在 `board.cs` 随 DTB 下发，内核软件配置归 CSConfig（完整保留 `if (Symbols.X.Value)` 与 `BranchBinder`）（DEC-6、DEC-15）；
> - 串口接收废除 `lease / view / release` 零拷贝租约，统一由 `os_uart_read` 拷入用户 `uint8_t *buf`；保留零后台线程、零 `void*` 的侵入式轻量底层事件回调 `os_*_listener`；共享总线（SPI/I2C）支持多从机多会话（DEC-2、DEC-3、DEC-16）；
> - DTB 采用“定长前置引导头 + 标准 FDT 树”，Stage 0 只读定长头点亮时钟与早期串口（DEC-13）。

> **审阅日期**：2026-11-26
> **审阅范围**：`nuttx/include/nuttx/typed/`、`nuttx/drivers/typed/`、`nuttx/tools/DeviceTree/`、`nuttx/tools/CSConfig/`、`nuttx/tools/ModuleSdk/`、`modules/ST/soc/stm32/h7/`、`modules/ICS/boards/ics-stm32h723zg/`
> **方法**：逐文件阅读源码（运行时核心、平台 boot/DMA、UART 族与 H7 backend、Host 工具链与 console），所有结论都附有文件和行号。
> **前提**：遵循 [PRODUCT-ARCHITECTURE.md](PRODUCT-ARCHITECTURE.md) 的“零兼容、先删除”原则，下文的建议都不考虑向后兼容。

---

## 0. 总体结论

| 维度 | 评价 |
|---|---|
| 方向 | **正确**。去掉 `ioctl`、用 C# 强类型声明板级硬件、芯片按 Series → Line → Package 分层、RCC/GPIO/NVIC/DMA 做成全芯片共享 Provider、DMA/Cache/内存域写成显式契约、同步排空式 `close`、所有对象静态分配、上游核心基本没动。这些决定都值得保留。 |
| 核心矛盾 | **“编译期就能确定”这个目标没有贯彻到底**。Host 已经校验并确定的事实，到了固件里又用字符串、整数 ID 和 `void*` 重新查找、重新解释一遍，类型安全在这条边界上断掉了。 |
| 扩展性 | **只在节点这一层成立**。到了板级写法、SoC 导出、配置推导这几层，仍然写死成了 UART。整个框架只被 UART 这一个外设族验证过。 |
| 复杂度 | **抽象和实际约束不匹配**。COM 风格的 `os_unknown`/QI、多句柄、配置所有权，都建立在“一个设备可以有多个会话”的假设上，但实现强制每个设备只有一个会话，于是这几层机制形同虚设。 |
| 实现质量 | 防御性很强、状态机很细，但存在**句柄无代际校验、若干竞态、生成物与头文件不同步、失败路径回滚不完整**等具体问题（见第二部分）。 |

---

# 第一部分：设计问题

## A. 驱动框架（`nuttx/include/nuttx/typed/`、`nuttx/drivers/typed/`）

### D1. 类型擦除：去掉了 `ioctl`，又引入了 `void*`

框架的口号是“强类型”，但在 Host 生成物和驱动之间、在 COM 查询接口上，到处都是类型擦除：

| 位置 | 形态 |
|---|---|
| [platform.h](../../../include/nuttx/typed/platform.h) `os_device_boot_desc` | `const void *hw_config`、`const void *family_config` |
| [provider.h](../../../include/nuttx/typed/provider.h) `os_device_resource` | `const void *config`；所有 provider ops 的参数都是 `(void *context, const void *config)` |
| [dma.h](../../../include/nuttx/typed/dma.h) `os_dma_link_desc` | `const void *hw_config`；DMA token 是 `void **out_token` |
| [device.h](../../../include/nuttx/typed/device.h) `os_unknown_query_interface` | `const os_interface_id *iid`（16 字节 GUID）加 `void **out` |
| [uart.h](../../../include/nuttx/typed/uart.h) 中的各种枚举 | `parity`、`flow_control`、`mode`、`delimiter`、`state` 全是 `uint32_t` 加 `#define`，C 层面没有类型区分 |

**后果**：生成器产出的 `stm32h7_uart_hw_config` 和驱动里强转的类型对不对得上，编译器无法检查。第 I3 条的“生成物与头文件不同步”就是这种结构的直接产物，好在这次碰巧在字段名上编译失败了，换成字段顺序或类型漂移就会静默出错。

**建议**：
- 生成器产出**带类型的描述符符号**，例如 `const stm32h7_uart_desc g_stm32h7_uart0;`。驱动的 probe 签名直接接收带类型的指针，通用描述符里只保留一个指向“驱动对象”的指针（见 D2）。
- 公开 API 中的模式和选项一律改成 C `enum` 或单成员结构体包装，让参数类型不同就无法互相传递。
- 删除 `os_interface_id` 和 `query_interface`（见 D3）。

### D2. 编译期事实被放到运行期再解析一次

| 运行期解析 | 位置 | 实际上 Host 早已知道 |
|---|---|---|
| 用 `strcmp(compatible)` 在 `.os_driver_reg` 里匹配驱动 | [boot.c:109](../../../drivers/typed/platform/boot.c) | 每个节点用哪个驱动 |
| 用魔数 100–103 查找 Provider | [stm32h7_variant.h:39-42](../../../../modules/ST/soc/stm32/h7/native/include/stm32h7_variant.h)，同一组数字在 C# 里也写了一份 | 每个资源由哪个 Provider 管理 |
| backend 每次上报都按 `os_device_id` 查端口：`os_uart_backend_report_rx(device_id, …)` → `uart_find_port(device_id)`，而且发生在中断热路径上 | [uart_rx.c:566](../../../drivers/typed/uart/uart_rx.c) | backend 和端口的一一对应关系 |
| 应用用路径字符串 `os_uart_open("/dev/uart0")` 打开设备 | [session.c:328](../../../drivers/typed/core/session.c) | 板子上存在哪些设备 |
| `.os_driver_reg` 和 `.os_init.*` 都用 `KEEP` 保留，还需要 CMake 扫描源码生成 `-Wl,-u` | `flash.ld`、[nuttx_module_native.cmake:240-263](../../../cmake/nuttx_module_native.cmake) | 哪些驱动会被用到 |

**后果**：
- 本该在链接期暴露的错误（路径拼错、驱动缺失、compatible 写错）要到运行期才变成 `OS_NOT_FOUND`。
- `--gc-sections` 删不掉没用到的驱动。
- 中断路径上多了一次线性查找。

**建议**：
- 生成器在描述符里**直接存驱动对象指针**（如 `.driver = &stm32h7_uart_driver`）。这仍然是纯 `const` 数据，不违反“生成文件零过程代码”的约定。
- 资源描述符直接引用 Provider 对象指针。
- `os_uart_backend_register` 返回一个 `os_uart_port *` 句柄，之后的 `report_*` 和 `take_rx_slot` 都用这个句柄。
- 生成 `extern os_uart_dev *const OS_UART0;` 这样的强类型设备符号，路径查找只留给诊断和枚举用。

### D3. COM 式的 `os_unknown` 与“每个设备只有一个会话”的约束互相矛盾

- [session.c:399](../../../drivers/typed/core/session.c)：同一个设备已经有会话时，再 open 会返回 `OS_BUSY`。也就是说，**每个设备只能有一个会话**。
- 在这个约束下，下面这些机制都失去了存在意义：
  - `os_unknown` 加 16 字节 IID 的 QI：每个会话只有一个 `primary_iid`，每次 QI 都会额外占用一个 handle 槽（总共 24 个），而且无法从强类型句柄再查回 `os_unknown`。
  - `OS_OPEN_CONFIG_OWNER`：只有一个会话时，“配置所有者”永远是它自己。另外 `os_uart_open` 不校验 flags，而 `os_device_open` 会校验（[session.c:797](../../../drivers/typed/core/session.c)），两者不一致。
  - `handle_refs` 和多 handle 引用计数。
  - 两条打开路径并存：`os_uart_open` 和 `os_device_open → os_unknown_query_uart`。
- 在单个静态 ELF 内，GUID 式的接口 ID 本来就是没有收益的仪式。

**建议**：明确一个简单模型：**设备是静态对象，会话是打开后的实例，每个设备最多一个会话**。删掉 `os_unknown`、IID、QI、`CONFIG_OWNER` 和 handle 池，只保留 `os_uart_open → os_uart_session *`，会话对象本身就是句柄。按路径做多态探查（`os_device_lookup`、命名空间枚举）可以保留，但只返回 `os_device_info`，不返回可操作的句柄。

### D4. 两个全局线程加回调的执行模型

- [workers.c](../../../drivers/typed/core/workers.c) 只有两个全局内核线程：`typed_engine`（优先级 100）和 `typed_dispatch`（优先级 98）。
  - engine 负责所有会话的 RX 组包和租约准备、所有 TX 推进、所有请求的超时取消；
  - dispatch 负责所有请求的完成回调和所有订阅回调。
- **后果**：
  - 所有设备、所有异步工作都串行经过同一个线程。一个慢回调或一个长时间组包会拖慢所有设备，形成队头阻塞。
  - 优先级是全局写死的，应用无法让某个串口的处理比另一个更优先。
  - 回调运行在框架线程里，应用的业务代码跑在自己无法控制的上下文中。很多 API 禁止在 engine 或 dispatch 线程里调用（返回 `INVALID_CONTEXT`），回调里能做的事因此受到限制。
  - RX 补充下一个 slot 依赖 engine 线程及时调度（见 D17），实时性和一个全局线程的负载耦合在一起。
  - 两个线程在第一次 open 时才懒启动；如果两个线程并发 open，后来的一个会直接收到 `OS_BUSY`（[workers.c:147](../../../drivers/typed/core/workers.c)）。
- **建议**：改为 RTOS 惯用的**每个外设一个任务、同步阻塞调用**模型。
  - 删除 `os_subscription`、订阅回调和 `typed_dispatch` 线程；事件改为阻塞式拉取，例如 `os_uart_wait_event(uart, deadline, &ev)`，由应用任务在自己的优先级上处理。
  - 评估是否真的需要异步 `os_uart_submit` 和完成回调；没有“一个任务里发起多个并行传输”的真实需求的话，一起删掉。
  - 原本放在 engine 里的工作（组包、准备 slot），改在调用者线程的 `receive`/`release` 中完成，或者由 ISR 直接完成。
  - 必须保留并明确为契约的只有一点：**另一个任务调用 close 或 cancel 时，阻塞中的调用要能立刻返回 `OS_CANCELLED`**。

### D5. 句柄没有代际校验，类型安全在运行期失效

- handle、request、subscription、DMA mapping、UART lease 的校验都只检查三件事：“指针落在池数组内、按元素大小对齐、`in_use` 为真”（[session.c:485](../../../drivers/typed/core/session.c)、[request.c:149](../../../drivers/typed/core/request.c)、`dma.c` 的 `validate_mapping_locked`）。
- 槽位被复用后，旧指针**仍然能通过校验**，并操作到别人的对象上，这就是 ABA 和 use-after-free。lease 内嵌在 slot 里，release 之后同一个指针可能被下一个 lease 复用，拿旧指针调用 `get_view` 会读到新数据。
- **建议**：所有对外句柄改成 `{槽位下标, generation}` 编码，或者在对象里放 `generation` 字段，并让公开句柄同时携带它；槽位每次回收时 `generation++`。

### D6. 抽象只被一个外设族验证过

- `drivers/typed/` 下只有 UART 一个族。父子拓扑只有一个 `parent_device_id` 字段，总线仲裁、片选、每个子设备独立配置、共享总线加锁这些模型都还不存在。
- UART 的族层约 90 KB（`uart_core/rx/tx`），再加 43 KB 的 H7 驱动。其中环形缓冲、slot 状态机、租约、事件发布、配额这些部分，下一个族（SPI、CAN）会不会重写一遍，目前没有被验证过。
- **建议**：在铺开更多外设之前，先拿 **SPI 主机加 W25Qxx 子设备**从 Host 到板测纵向做一遍，以此检验：父子拓扑、片外器件包能否做到与芯片无关（见 D12）、总线锁、租约/slot 机制能否下沉为通用组件。

### D7. DMA 不是一等资源

- 时钟、引脚、IRQ 是 `os_device_resource` 的三种 kind，boot 时就会统一处理和回滚；**DMA 却藏在族私有的 `family_config`（`os_uart_port_config.rx_dma/tx_dma`）里**，只有 UART 族层知道它的存在。
- 所以 stream 冲突要到会话 open、执行 `os_dma_channel_reserve` 时才会被发现，boot 期看不到。
- DMA provider 直接调用 `irq_attach` 和 `HAL_NVIC_*`，**绕过了 IRQ provider**（[stm32h7_dma_provider.c](../../../../modules/ST/soc/stm32/h7/native/chip/typed/stm32h7_dma_provider.c)），也绕过了它对优先级的校验和统一管理。
- DMA 的 AHB1 时钟只开不关。
- **建议**：把 DMA 通道定义为第四种资源 kind，由 boot 统一做预留和冲突检查；DMA 中断也走 IRQ provider。

### D8. 失败语义不完整

| 问题 | 位置 |
|---|---|
| `os_platform_boot(desc, deadline)` 的 deadline 被 `(void)` 掉 | [boot.c:612](../../../drivers/typed/platform/boot.c) |
| `family_open_handle` 的 deadline 被 `(void)` 掉，`os_uart_open` 也固定传 INFINITE | [session.c:345](../../../drivers/typed/core/session.c) |
| 设备 probe 失败只记录在注册表里，不会让 boot 失败，固件照常启动、设备静默缺失 | boot.c:536-609 |
| close 超时后会话一直停留在 CLOSING，没有强制回收或重新打开的路径 | [session.c:215](../../../drivers/typed/core/session.c) |
| 设备状态在 boot 之后永远不会再变化，运行期出现的硬件故障无法体现在设备状态上 | 整个 registry |

**建议**：
- 删除没有实现的 deadline 参数，或者真正实现它。
- 对板级声明为必需的设备，probe 失败时让 boot 失败；可选设备在描述符里显式标注。
- close 超时后给出确定的处理方式：要么强制 finalize，要么返回一个可以重试的状态。

### D9. 容量模型分在三处，彼此不一致

1. 编译期宏，例如 `OS_CFG_UART_RX_POOL_BYTES=2048`：决定每个端口物理分配多少内存，**所有端口都按最大值分配**（[uart_internal.h:9-35](../../../drivers/typed/uart/uart_internal.h)）；
2. 每个端口 `family_config` 里的 `capacity`：只能把用量收紧到宏以下；
3. backend 的 `describe` 能力值：H7 报 ring 65536、requests 16，在 core 里会被静默 clamp，但 `os_uart_get_capabilities` 返回的是 clamp 之前的原值（[uart_core.c:933](../../../drivers/typed/uart/uart_core.c)），会误导调用方。

另外，`OS_CFG_UARTS_COUNT` 在 core（[uart_internal.h:9](../../../drivers/typed/uart/uart_internal.h)）和 H7（stm32h7_uart.c:23）各有一个默认值，H7 和 core 各自维护一张端口表。

**建议**：让生成器为**每个端口**分别生成大小精确的存储（例如 `static uint8_t g_uart0_rx[...]`），通过描述符传给族层。删掉宏层的“最大值”分配；`get_capabilities` 返回实际生效的值。

### D10. 平行命名空间与上游侵入

- 强类型设备有自己的一套路径空间，和 VFS 平行。为了防止两边重名，需要两个方向的守卫：
  - 新增 `fs/inode/fs_typed_namespace.c/.h`；
  - 修改 [fs_inodereserve.c:195-200](../../../fs/inode/fs_inodereserve.c)、`fs/inode/inode.h:193` 和两个构建文件；
  - `boot.c` 直接 include 了 fs 的私有头 `fs/inode/fs_typed_namespace.h`。
- `nuttx/drivers/drivers_initialize.c:196` 被修改，用来注册 typed console。
- 路径重叠规则过严：typed 设备之间也禁止父子路径（`/dev/a` 和 `/dev/a/b` 不能共存）；VFS 守卫对 `/` 和所有祖先路径都判定为重叠。
- **建议（已决定）**：所有强类型设备统一放在 **`/dev/typed/`** 这一个子树下（例如 `/dev/typed/uart0`、`/dev/typed/modbus0`）。
  - fs 侧的守卫可以简化为**一次性保留 `/dev/typed` 这个前缀**：VFS 中不允许在 `/dev/typed` 下注册任何节点；强类型设备的路径则必须以 `/dev/typed/` 开头。这样可以删除逐路径的双向重叠检查（`paths_overlap`、`os_typed_namespace_vfs_conflicts`）以及 `boot.c` 对 fs 私有头的引用。
  - 强类型设备之间允许父子路径（例如 `/dev/typed/spi1/flash0`），不再禁止。
  - 名字清楚地表明“这不是 VFS 设备文件”，不会和 `/dev/console`、`/dev/null` 等上游节点冲突，也不会让人以为可以对它 `open()`。
  - 可选：在 `/dev/typed` 注册一个只读的伪目录，让 nsh 的 `ls /dev/typed` 能列出强类型设备及其状态，方便诊断。

---

## B. C# 设备树（`nuttx/tools/DeviceTree/`、`modules/ST/soc/stm32/h7/host/`）

### D11. 硬件描述与软件策略混在一起，而且出现了反向依赖

- [board.cs:13](../../../../modules/ICS/boards/ics-stm32h723zg/devicetree/board.cs)：`bool useDma = context.ConfigName == "typed-dma";`。**硬件描述反过来依赖软件配置的名字**，是一个反向依赖。
- [BoardUart](../../../../modules/ST/soc/stm32/h7/host/BoardDeviceTree.cs) 里装着大量软件策略：`RxRingBytes`、`RxChunkBytes`、`PacketSlots`、`SessionSlots`、`RequestSlots`、`Subscribers`、`CopyTxBytes`、`RxEvents`、`Rx/TxTransport`、`AllowBounce`、NVIC 优先级、波特率。
- 这与总纲 4.4 节“设备树只描述客观物理事实与能力存在性”直接矛盾。
- **建议**：拆成两层。
  - `board.cs` 只写接线：外设实例、引脚、可用的 DMA stream、晶振、片外器件。
  - 传输方式、容量、波特率、优先级放到 CSConfig 中按设备配置，或者放到独立的 `product.cs` 策略层；不同配置（irq 版、dma 版）通过不同的策略文件区分，而不是在 `board.cs` 里写分支。

### D12. 扩展性只在节点层成立，在作者层和 SoC 导出层又写死了

- `IDeviceNode` 本身是可扩展的，但：
  - [BoardDeviceTree](../../../../modules/ST/soc/stm32/h7/host/BoardDeviceTree.cs#L74) 有固定的 `IReadOnlyList<BoardUart> Uarts` 属性；
  - [FrozenHardware.cs](../../../../modules/ST/soc/stm32/h7/host/FrozenHardware.cs) 里只有 `FreezeUart`，`FreezeConfigRequirements(UartDeviceNode[] …)` 的签名也是 UART 专用的；
  - [Stm32H7ConfigEmitter.cs:16](../../../../modules/ST/soc/stm32/h7/host/export/Stm32H7ConfigEmitter.cs) 直接写 `EnabledNodesOfType<UartDeviceNode>()`。
  - 结果是新增 SPI 时，这几处 SoC 包代码都得改。
- 更根本的问题是：**通用的 `IDeviceNode` 没有生成 C 代码的契约**。C 生成要求节点实现 `IStm32H7DeviceNode`（[Stm32H7PlatformDescriptionEmitter.cs:47,83](../../../../modules/ST/soc/stm32/h7/host/export/Stm32H7PlatformDescriptionEmitter.cs)）。
  - 这意味着 W25Qxx 这类片外器件节点必须实现某个 SoC 专属接口，**做不成与芯片无关、可以跨芯片复用的器件包**；每多支持一颗芯片，每个器件节点都要再实现一遍。
  - 总纲 4.2 节描述的 `ContributeConfig(IMenu)`、`EmitC(...)` 在代码中并不存在。
- **建议**：
  - 在内核工具层定义一个与芯片无关的 C 描述符生成契约：节点输出自己的描述符，其中的资源以“引用 Provider 节点”的方式表达；SoC 只负责输出自己那部分资源配置（时钟、引脚、IRQ、DMA）。
  - 板级写法改成通用的嵌套节点树，例如 `Devices = [ uart0, spi1 { w25q32 } ]`；`BoardDeviceTree` 不再出现任何外设族名称。

### D13. 通用契约中混进了 STM32/ARM 概念，还有双向依赖

- [DeviceTreeContracts.cs](../../../tools/DeviceTree/DeviceTreeContracts.cs) 本应是芯片无关的通用契约，里面却有：
  - `DmaSelection(Controller, Stream, Request, RequestNumber, …)`：这是 STM32 DMA/DMAMUX 特有的模型；
  - `IPlatformHardware.CmsisPartDefine`、`Isa`、`CpuFlags`：这是 ARM/CMSIS 特有的；
  - 传输方式用字符串 `"dma"/"irq"/"pio"`（`IsTransportMode`），资源种类用字符串 `(Kind, Id)`；
  - `IEarlyConsoleNode` 和 `EarlyConsoleSelection`：这是 UART 特有的；
  - `IPlatformHardware` 有 30 多个成员，是一个胖接口。
- 依赖方向是双向的：`PlatformHardware.EmitGeneratedFiles` 调用了 `CSConfig.Runtime.ProductProfileEmitter`（DeviceTreeContracts.cs:212），而 DeviceTree 本身又作为 CSConfig 的 Stage 1 被加载，契约层依赖了运行时层。
- **建议**：
  - 通用契约只保留：节点、资源引用、能力和需求推导、C 描述符生成，以及芯片身份信息（用不透明的键值对表示）。DMA、CMSIS、early console 一律下放到 SoC 包或族包。
  - 把 `ProductProfileEmitter` 移到 DeviceTree 层或单独的生成层，消除双向依赖。

### D14. 同一个事实在多处各写一份

| 事实 | 出现位置 |
|---|---|
| Provider 设备 ID 100–103 | `stm32h7_variant.h` 和 C#（`FrozenHardware` 里的 `Domain`，以及生成物中的资源引用） |
| 片上内存图（基址、大小、DMA 可达性、是否可缓存） | C：`stm32h723_soc.c` 的 `variant_memory_map`；C#：`Chip.AxiSramBytes`、BouncePool 校验 |
| BASEPRI 允许的优先级范围 8..15 | C#：`UartNvic.Validate`；C：`stm32h7_irq_provider.c`、`stm32h7_dma_provider.c` |
| `OS_CFG_UARTS_COUNT` 默认值 | core 和 H7 各一份 |
| OS_UART / OS_DMA 配置需求 | `FrozenHardware.FreezeConfigRequirements` 和 `UartDeviceNode.GetConfigRequirements`，合并时节点级覆盖硬件级，但硬件级的那份仍然参与 Fingerprint |

**建议**：凡是芯片事实，都由 C# 模型作为唯一来源生成；C 侧只消费生成结果（内存窗口表、Provider 对象、优先级范围宏）。

### D15. 三套校验规则不一致，而且被重复执行

- `BoardDeviceTree.Validate`、`NodeValidationContext`（通用契约）、`Stm32H7GraphValidationContext`（导出器）三套规则各自独立：
  - `NodeValidationContext.ClaimDma` 只在 transport 为 dma 时才独占 stream；
  - `Stm32H7GraphValidationContext` 不看 transport，一律独占 stream、IRQ、channel；
  - 再加上 `BoardUart.Dma` 是 `required`，于是**纯 IRQ 模式的板子也必须声明一组互不冲突的 DMA stream**。
- `Validate()` 在 Build、From、Fingerprint、Emit、Write 中被调用了 5 次以上；Errata 在 Freeze 和 `HardwareProfile.From` 里各检查一次。
- 固件侧还会对同一批事实再做一轮运行期校验（例如 IRQ 优先级范围、DMA 参数），总纲自己定的“禁止四重校验”目标并没有完全达成。
- **建议**：一份校验规则、只在 Host 侧执行一次；固件侧只保留 Host 无法知道的运行期检查（例如 MPU 实况）。

---

## C. CSConfig（`nuttx/tools/CSConfig/`）

### D16. BranchBinder 的语法树重写仍然存在

- [BranchBinder.cs](../../../tools/CSConfig/AuthorCompiler/BranchBinder.cs) 会把作者写的 `if (cond) { this.Config(...) }` 改写成 `AuthorBranches.If(scope, () => cond, …)`，并在出现 `#if` 时报错。
- 结果是 `CSConfig.cs` 看起来是普通 C#，实际语义却不同：条件声明会变成动态、可重新求值的子作用域，而不是普通的 if 语句只执行一次。读代码的人和 IDE 都会被误导；调试时看到的代码也不是实际执行的代码。
- [architecture-review.md](architecture-review.md) 当初就把这一点列为问题，至今仍未处理。
- **建议**：改成显式的声明式 API，例如 `When(X, m => { ... })` 或 `Config(...).VisibleIf(() => X.Value)`。这样源码就是实际语义，可以删除 AuthorCompiler 这一整套改写流程。

### D17. 双轨工作区与无法使用的路径

- 工作区格式 FormatVersion 1（`configure-workspace`，不注册项目）和 FormatVersion 2（`configure-selected`，注册项目，有 DefinitionId）并存；`sync-build` 里还有“包位置被移动后的重定位校验”分支。这和“禁止双轨”的铁律冲突。
- **ExternalDtb 模式实际做不出固件**：
  - 这个模式不生成 `product_profile.h` 和 `platform_description.c`，但内核构建要求这两个文件存在；
  - `sync-build` 对 armv7-m 直接拒绝这个模式；
  - `EXTERNAL_DTB_LOCATION` 只做了校验，生成代码里写的是 `_ = externalLocation`，值根本没被使用；
  - `DtbWriter`、`FdtDecoder`、`BootRecordEmitter`、`decode-dtb` 都在为一个不可用的模式维护代码。
- **这是本次审阅中最重要的发现之一**：产品的第一功能是**同一份固件适配多种硬件变体**，而支撑这个功能的 DTB 模式恰恰是目前完成度最低的部分。C 侧没有 DTB 解析器，固件无法从 Flash 或 SD 卡加载设备树，现在交付的 H7 固件实际上只有 BuiltIn 一种形态。总纲中“拒绝假想的运行时设备树”“BuiltIn 精准导出”等表述也与这一产品目标存在张力，需要修订。
- **建议**：只保留一种工作区格式；DTB 作为**主模式**重新设计并做通，设计见第四部分 4.15。

### D18. 关键配置符号只存在于合成的板级菜单中

- `OS_UART`、`OS_CONSOLE`、`OS_DMA` 这几个符号没有在任何 `CSConfig.cs` 里声明，只存在于 `BoardProfiles.cs` 根据硬件需求合成出来的板级菜单中。[drivers/typed/CSConfig.cs](../../../drivers/typed/CSConfig.cs) 里只有 `TYPED_DRIVER_FRAMEWORK` 一个符号。
- 结果是在没有 `board.cs` 的场景（例如 sim、Host 单元测试）下，这些符号不存在；驱动框架自己的配置项，其定义权也不在驱动框架目录下。
- **建议**：框架和外设族的符号就近在 `drivers/typed/**/CSConfig.cs` 中声明，设备树只对已有符号施加 `Require` 约束。

---

## D. STM32H7 适配（`modules/ST/soc/stm32/h7/`）

### D19. `stm32h7_variant.h` 成了杂物箱

- 这个头文件名义上是“系列公共层与硅片变体之间的唯一契约”，实际内容包括：HAL 头的 include 和对 `UNUSED`/`FAR` 宏的处理、Provider 魔数 ID、DMA master ID、所有外设的 `hw_config` 结构体（clock、pin、irq、dma route、uart）、LL 总线辅助函数，以及真正属于变体的钩子（supply_init、clock_init、memory_map、silicon_identify）。
- 每新增一个外设，都要修改这个“变体契约”。
- **建议**：按外设拆成 `stm32h7_<periph>_desc.h`（系列层的描述符类型，由生成器使用），`stm32h7_variant.h` 只保留变体钩子。

### D20. “HAL First”规则和实际代码不一致，而实际代码才是对的

- [stm32h7_uart.c](../../../../modules/ST/soc/stm32/h7/native/chip/typed/stm32h7_uart.c) 只在 configure 和 shutdown 时调用 `HAL_UART_Init/DeInit`，数据路径全部使用 `__HAL_UART_GET_FLAG/ENABLE_IT/CLEAR_FLAG` 宏和 `LL_USART_*`，本质上是寄存器级访问。
- 这样做是正确的：HAL 的 IT/DMA 接口（如 `HAL_UART_Receive_DMA`）自带句柄状态机、锁和回调，会和框架自己的状态机冲突。
- 总纲里“HAL First → LL 兜底，每处 LL 都要注释原因”的写法，会诱导后来的人去使用 HAL 的 IT/DMA 状态机。
- **建议**：把规则改写为：“初始化和去初始化用 HAL；寄存器访问用 HAL 宏或 LL；**禁止使用 HAL 的 IT/DMA 传输状态机和 HAL 回调**；禁止直接写裸寄存器位域。”

### D21. RX DMA 采用逐 chunk 单次发起的设计

- RX DMA 不是循环模式：每个 chunk 单独发起一次 DMA；遇到 IDLE、chunk 写满或出错时，执行 `abort_async`，再经由 HPWORK 等待 DMA 稳定后收尾，然后在下一个 slot 上重新发起（[stm32h7_uart.c:160, 841](../../../../modules/ST/soc/stm32/h7/native/chip/typed/stm32h7_uart.c)）。
- 补充 slot 只有一个滚动槽，而且只能使用 engine 线程预先准备好的 PREPARED slot（[uart_rx.c:1087](../../../drivers/typed/uart/uart_rx.c)）。如果拿不到，整个 RX 计划就会停止，等 engine 用新的 marker 重新启动；两次之间到达的字节只能靠硬件 FIFO 兜住，否则就会 ORE 丢失。
- **后果**：在高波特率或连续数据流下，RX 的可靠性取决于 engine 线程和 HPWORK 的调度延迟，这是一个结构性的实时风险。
- **建议**：RX 改用 **循环 DMA 加半传输/传输完成/IDLE 三个事件**，用硬件剩余计数（NDTR）算出写指针；族层的 chunk 模型改为在一个环形缓冲上切出租约视图。这样 RX 从启动开始就不会再停，也不再依赖任何线程的调度。

### D22. 内存与 MPU 配置

- MPU 被打开了，但不配置任何 region，完全依赖 PRIVDEFENA 默认映射（[stm32h7_start.c](../../../../modules/ST/soc/stm32/h7/native/chip/stm32h7_start.c)）。因此 AXI SRAM、D2/D3 SRAM 全部是 WB 缓存，DMA 安全完全依赖软件做 cache 维护；bounce pool 本身也位于可缓存区域。
- 内存拓扑只建模了 DMA1/DMA2 两个 master，`STM32H7_CPU_MASTER_ID` 从未使用，MDMA/BDMA 没有建模。
- 堆只使用 AXI SRAM，`arm_addregion` 是空函数，DTCM（128K）和 D2/D3 SRAM 都没有利用。
- early console 直接 `HAL_GPIO_Init(PA9)`，绕过了 GPIO provider，引脚仲裁看不到这个早期占用。
- **建议**：
  - 由设备树声明一个**非缓存 DMA 区域**（MPU region），bounce pool 和 DMA 专用缓冲放在这里，从根本上消除 cache 维护的需要；
  - 把 DTCM 和 D2/D3 SRAM 作为堆区域或专用池纳入管理；
  - early console 的引脚改为向 GPIO provider 预先登记。

---

## E. 文档治理

### D23. 文档过重，并且与代码脱节

- `PRODUCT-ARCHITECTURE.md` 62 KB、`API-INDEX.md` 156 KB，行文更像验收条款（大量“铁律”“严禁”“零 xxx”），难以作为工程参考。
- 已经发现的脱节：`IDeviceNode.ContributeConfig/EmitC` 不存在；“单驱动框架、零双轨”与 D17 矛盾；“禁止四重校验”与 D15 矛盾；“HAL First”与 D20 矛盾；“`drivers/typed/` 精简为 11 个 .c 文件”与实际的 13 个不符。
- **建议**：压缩成一份 1–2 页的架构概要，加上一组简短的架构决策记录（ADR）；API 文档由头文件注释生成；以代码为准，在 CI 中检查文档里引用的符号是否存在。

---

# 第二部分：实现问题

> 按严重程度分级：🔴 正确性或安全问题　🟠 健壮性问题　🟡 一致性或可维护性问题

### 运行时核心

| # | 级别 | 问题 | 位置 |
|---|---|---|---|
| I1 | 🔴 | handle、request、subscription、mapping、lease **没有 generation**，槽位复用后旧指针仍能通过校验（ABA / UAF）。见 D5 | session.c:485，request.c:149，dma.c，uart_rx.c |
| I2 | 🔴 | `os_typed_handle_close` 在锁内取出 session 指针，解锁后才调用 `session_close_sync(s)`；这期间如果另一个线程 release 了最后一个 handle 并清零了 session，后续会访问 `backend_ops==NULL` | session.c:560 |
| I3 | 🔴 | **生成物与头文件不同步**：`platform_description.c` 使用了 `stm32h7_clock_hw_config.has_periph_mux` 和 `.mux_init`，当前 `stm32h7_variant.h:75` 的结构体里没有这两个字段，不重新生成就会编译失败（这是 D1 类型擦除结构的直接后果） | stm32h7_variant.h:75 |
| I4 | 🔴 | 订阅的 `event_size` 是整个订阅共用一个字段，记录的是最后一次 publish 的大小，大小不同的事件会按错误的长度投递 | request.c:726 |
| I5 | 🟠 | `os_typed_workers_ensure_started` 被并发调用时，后来者直接返回 `OS_BUSY`，导致 open 莫名失败；两个线程一旦创建就不会停止，也没有 reset | workers.c:147 |
| I6 | 🟠 | close 超时后会话永久停留在 CLOSING；`close_sem` 被多个来源复用，post 次数可能多于等待次数，靠循环重检兜底，计数会一直累积到回收 | session.c:215 |
| I7 | 🟠 | `sessions_reset`、`requests_reset` 在锁外读取 `in_use` 并 destroy 信号量；`os_typed_request_cancel_requested` 和 `os_typed_request_id` 读字段时既不加锁也不校验 | request.c、session.c |
| I8 | 🟡 | `OS_RESULT_OK` 的 domain 为 0，而 `os_core_res(OS_OK)` 的 domain 为 1，两者不一致 | types.h:79，internal.h:22 |
| I9 | 🟡 | 每次 QI 都占用一个新的 handle 槽（总共 24 个），反复 QI 会耗尽句柄池 | session.c:826 |
| I10 | 🟡 | 订阅环形缓冲 16 个订阅 × 16 条 × 64 B = 16 KB 静态 BSS，与实际用量不成比例 | request.c:34 |
| I11 | 🟡 | 命名空间枚举的目录去重是 O(n²)，`next_index` 为 u16，并且依赖注册表只追加、顺序稳定这一隐含前提 | namespace_enum.c:147 |

### 平台 boot / Provider / DMA

| # | 级别 | 问题 | 位置 |
|---|---|---|---|
| I12 | 🔴 | probe 失败时的回滚不会撤销 probe 内部的副作用：H7 `stm32h7_uart_probe` 先 `os_irq_attach`、`g_port_used++`，然后才 `os_uart_backend_register`；register 失败时 IRQ 不会 detach，端口槽也不会归还。Phase C 中 `irq_enable` 失败也不会撤销 probe | boot.c:432，stm32h7_uart.c:1483 |
| I13 | 🟠 | 同一个段名（如 `.os_init.10.00` 里有 `os_dma_core_reset`、`os_uart_core_reset`、`stm32h7_uart_reset` 三个条目）内部的顺序取决于链接顺序，prio 并不保证全序；`stm32h7_memory_init(10.10)` 能正常工作，依赖于它恰好排在 `os_dma_core_reset(10.00)` 之后 | init.h，boot.c:127 |
| I14 | 🟠 | `run_init_stage` 每个阶段都要线性扫描整张 init 表；`validate_elf_sections` 检查驱动 compatible 是否重复是 O(n²)，而且每次启动都要执行（这本是 Host 就能完成的检查） | boot.c:68,127 |
| I15 | 🟠 | DMA provider 的 AHB1 时钟只开不关；`release` 不关时钟；DMA 中断绕过 IRQ provider | stm32h7_dma_provider.c:130,256 |
| I16 | 🟡 | Flash 窗口被标为不可缓存（policy NONE），而在默认映射下 Flash 实际是 WT。目前没有影响（TX 本来不需要 clean），但模型和硬件不符 | stm32h723_soc.c:39 |
| I17 | 🟡 | `__start` 的注释说“不能碰 SRAM 栈”，但 `start` 已经设置了 MSP；`supply_init` 是 O2 编译的普通 C 函数，它不压栈只是因为编译器恰好把它生成成了叶函数 | stm32h7_start.c:95 |

### UART 族层与 H7 backend

| # | 级别 | 问题 | 位置 |
|---|---|---|---|
| I18 | 🔴 | lease 内嵌在 slot 里，release 之后同一个指针可能被下一个 lease 复用，拿旧指针调用 `get_view` 会读到新数据；`try_acquire_lease` 遍历候选时，会改写尚未被选中的 slot 的 `lease.slot_index/is_packet` | uart_rx.c:1309 |
| I19 | 🔴 | H7 backend **忽略 `os_uart_backend_report_rx` 的返回值**。core 的上报校验非常严格，一旦校验失败，数据会被静默丢弃，RX 也不会恢复 | stm32h7_uart.c:160，uart_rx.c:566 |
| I20 | 🟠 | 7 位数据模式：H7 的 PIO/IRQ 路径会 `&0x7f`，DMA 路径不会；core 遇到 MSB 为 1 的字节就截断并报 FRAMING。7 位加校验的配置下，DMA 路径可能因为 RDR 里的校验位而误报错误并截断数据（推测，需上板验证） | stm32h7_uart.c:342，uart_rx.c:845 |
| I21 | 🟠 | 关闭时组包到一半的数据和 READY 状态的包被静默丢弃；`OS_UART_DROP_CLOSE_PARTIAL` 和 `DROP_READY_ON_CLOSE` 已经定义却从未使用；`uart_rx_cleanup_all` 不清理 packets，要等下次 open 时 memset | uart_rx.c:475，uart.h |
| I22 | 🟠 | H7 的 PIO TX 在 HPWORK 上每次最多忙等 250 µs 后重新排队，会长期占用高优先级工作队列 | stm32h7_uart.c:452 |
| I23 | 🟠 | `get_capabilities` 返回未 clamp 的 backend 原始值（见 D9） | uart_core.c:933 |
| I24 | 🟡 | 状态迁移方式不统一：`request_close` 直接写 CLOSING 而不发事件；`configure` 绕过 `uart_set_state` 自己 publish；`tx_worker` 直接写 TX_BUSY 而不发事件，finish 时又直接写回 READY | uart_core.c:516,723，uart_tx.c:325 |
| I25 | 🟡 | `config_generation` 的取值来源不统一：raw view 用 `rx_plan.config_generation`（计划启动时的值），packet view 用组包完成时的 `state.config_generation` | uart_rx.c:845 |
| I26 | 🟡 | 超时有两条取消路径叠加：engine 按 deadline 自动执行 `cancel_fn(OS_TIMEOUT)`，`os_uart_send` 的 wait 超时后又调用 `cancel_reason(OS_TIMEOUT)`。因为只记录第一次的原因，结果不会出错，但属于冗余设计 | request.c:940，uart_tx.c:678 |
| I27 | 🟡 | H7 的 `finish_tx_locked` 无条件设置 `de_released=1`；H7 并不支持 RS485，而 core 里有完整的 RS485 暂停 RX 流程（`rs485_tx_wait`），这些代码在唯一的 backend 上永远走不到 | stm32h7_uart.c，uart_tx.c |
| I28 | 🟡 | 每个端口不论实际配置，都按宏的最大值分配约 3.5 KB 缓冲区加上 slot 数组（见 D9） | uart_internal.h:119 |

### Console

| # | 级别 | 问题 | 位置 |
|---|---|---|---|
| I29 | 🟠 | typed 发送失败时，剩余字节改走 lowputc，但 `write` 仍然返回 `buflen`，调用方无法知道出过错 | console.c:161-192 |
| I30 | 🟡 | `FIONREAD`/`TIOCINQ` 只统计当前 lease 的剩余字节数，不是驱动里的总积压 | console.c:605 |
| I31 | 🟡 | `rx_sem` 是“值 ≤ 0 时才 post”的近似二值信号量 | console.c:956 |
| I32 | 🟡 | H7 native 里有两个 `up_putc`（`stm32h7_uart_early.c` 和 `stm32_console_stub.c`），由 CMake 二选一；`arm_serialinit` 是空桩 | H7/native/chip |

### Host 工具链与构建

| # | 级别 | 问题 | 位置 |
|---|---|---|---|
| I33 | 🟠 | `<name>-sync` 目标只通过 BYPRODUCTS 加文件依赖接入 ExternalProject，没有显式 `add_dependencies`，在 Ninja 以外的生成器下可能不可靠 | NuttxSDKModules.cmake:231-382 |
| I34 | 🟠 | 非 `CSCONFIG_WORKSPACE` 模式下 `_apps_root` 没有赋值，`NUTTX_APPS_DIR` 会被传空，之后回落到 `CONFIG_APPS_DIR` | 根 CMakeLists.txt |
| I35 | 🟠 | “Gate 4 头文件隔离”的注释说不暴露私有路径，但 drivers 实际拿到了 `NUTTX_DIR/fs`，typed 的 CMakeLists 还额外给了 `PRIVATE ${NUTTX_DIR}` | nuttx_module_native.cmake:210-231，drivers/typed/CMakeLists.txt |
| I36 | 🟡 | `stm32h7_config.h` 在 `EmitGeneratedFiles` 中被写了两次（`WriteNative` 写一次，`BoardHeaderFile` 又写一次） | DeviceTreeContracts.cs:204-219 |
| I37 | 🟡 | `menuconfig` 的 Export 只写 `config.h`/`.config`，不刷新设备树产物和 `hardware.cmake`，要等 build 时 sync-build 才统一刷新，中间存在短暂的不一致窗口 | Wpf/CatalogWindow.xaml.cs:1135 |
| I38 | 🟡 | `BOARD_LOOPSPERMSEC = CpuHz/110000` 是硬编码的经验值，没有校准 | FrozenHardware.cs:61-109 |
| I39 | 🟡 | `ProductId = FNV-1a64(BoardName)`，修改板名会连带改变 Fingerprint 和 DefinitionId | FrozenHardware.cs:21 |
| I40 | 🟡 | 纯 IRQ 模式的板子也被强制要求声明 DMA stream（`BoardUart.Dma` 是 `required`，再加上导出器不看 transport 一律独占 stream），见 D15 | BoardDeviceTree.cs:39 |

---

# 第三部分：建议的处理顺序

| 顺序 | 主题 | 涉及条目 | 验收标准 |
|---|---|---|---|
| 1 | **立即修复正确性问题** | I2、I3、I4、I12、I18、I19 | 现有双 UART 固件在 IRQ 和 DMA 两种配置下都能干净地重新生成、编译，并通过长时间收发和反复开关测试 |
| 2 | **执行模型收敛为“每个外设一个任务、同步阻塞调用”** | D4、I5、I10、I26 | 删除 `os_subscription`、`typed_dispatch`，评估后删除异步 submit；从另一个任务 close/cancel 时，阻塞中的调用能立刻返回 |
| 3 | **删除 COM 仪式，句柄加代际校验** | D3、D5、I1、I9 | 删除 `os_unknown`/IID/QI/`CONFIG_OWNER`/handle 池；所有对外句柄带 generation，旧句柄必定返回错误 |
| 4 | **编译期绑定取代运行期查找和类型擦除**（设计见第四部分） | D1、D2、D7、D14 | 生成物使用带类型的描述符和驱动/Provider 对象指针；backend 使用 port 句柄；DMA 成为资源 kind；生成物和头文件不一致时编译必定失败 |
| 5 | **设备树：硬件与策略分层、生成契约与芯片无关**（设计见第四部分） | D11、D12、D13、D15 | `board.cs` 中不再出现 `ConfigName`、容量和传输方式；**新增 SPI 加 W25Qxx 时不修改任何 SoC 包或内核工具代码**，W25Qxx 节点不引用任何 STM32 类型 |
| 6 | **H7：RX 改为循环 DMA、拆分头文件、规范 MPU** | D19、D20、D21、D22 | RX 启动后不再停止，不依赖线程调度；`variant.h` 只保留变体钩子；DMA 缓冲区位于非缓存 MPU region |
| 7 | **CSConfig：去掉语法树重写、收敛为单一工作区格式** | D16、D17、D18 | 删除 AuthorCompiler；只保留一种工作区格式；ExternalDtb 要么做通、要么删除 |
| 8 | **收敛容量模型与失败语义** | D8、D9、I6、I21、I23 | 每个端口的存储由生成器精确生成；必需设备 probe 失败时 boot 失败；关闭时丢弃的数据有明确记录 |
| 9 | **文档瘦身** | D23 | 架构概要压缩到 1–2 页并配一组 ADR；CI 检查文档里引用的符号是否存在 |

---

# 第四部分：通用代码生成层设计（Platform Codegen）

> 本部分是第三部分第 4 步（编译期绑定）和第 5 步（与芯片无关的生成契约）的落地设计，对应解决 D1、D2、D9、D11、D12、D13、D14、D15。
> 核心思路：**SoC 只提供“数据”（带类型的 C 值），代码生成统一由通用层完成**。SoC 维护者不再编写任何 C 代码模板或字符串拼接。

## 4.1 目标与非目标

**目标**

| # | 目标 | 验收方式 |
|---|---|---|
| G1 | SoC 包内**零 C 代码字符串拼接**：不再有 `StringBuilder` 拼 C 源码，不再有 `.c.in` 模板 | 在 `modules/**/host/` 中 grep 不到生成 C 语法的字符串 |
| G2 | 设备与驱动、Provider、存储之间全部是**编译期和链接期绑定**：生成物里没有 compatible 字符串匹配，没有 Provider 编号，没有运行期按 ID 查找 | 驱动缺失或拼错会报链接错误；应用写错设备名会报编译错误 |
| G3 | 生成物和驱动头文件的结构体**类型由编译器检查** | 驱动删掉一个字段后，不重新生成就编译失败；字段改名会报错 |
| G4 | 片外器件包**与芯片无关** | W25Qxx 节点不引用任何 `ST.*` 类型，同一份代码可以挂在任何 SoC 的 SPI 总线下 |
| G5 | 新增外设族**不修改 SoC 的板级入口和通用工具** | 新增 SPI 时，`BoardDeviceTree`、通用生成层、CSConfig.Runtime 都不需要改 |
| G6 | 资源冲突检查**只有一套、只执行一次** | 删掉 `NodeValidationContext.ClaimDma`、`Stm32H7GraphValidationContext` 和固件侧的重复校验 |
| G7 | 每个设备的存储**按实际需要精确生成** | 删掉 `OS_CFG_UART_*` 这类“按最大值分配”的宏 |

**非目标**

- 不做通用的 C 语法树，不生成任何函数体（见 4.13）。
- 不改变芯片模型的写法（Series → Line → Package、引脚 XML、时钟校验），这部分是芯片领域知识，仍然由 SoC 维护。
- 不保留旧的 `IStm32H7DeviceNode`、`IPlatformExporter`、`os_device_boot_desc` 等接口，也不做兼容层（遵循“先删除”原则）。

## 4.2 分层与依赖方向

```mermaid
flowchart TB
  subgraph Kernel["nuttx/tools（内核仓）"]
    DT["Nuttx.DeviceTree<br/>契约：IDeviceNode / IProviderNode / CValue / ValidationContext"]
    FAM["Nuttx.DeviceTree.Families<br/>族包：Uart / Spi / Mtd ...（族配置、存储、配置需求）"]
    CG["Nuttx.Codegen<br/>生成器：platform_description.c / devices.h / platform_config.h / hardware.cmake"]
    CS["CSConfig.Runtime<br/>符号图求解 → config.h / .config"]
    CLI["CSConfig CLI（编排者）<br/>LoadModel → Solve → Codegen.Emit"]
  end
  subgraph Mod["modules/（树外）"]
    SOC["SoC Host 程序集<br/>芯片模型 + 节点数据（无 C 字符串）"]
    DEV["片外器件包<br/>W25Qxx 等（只引用契约和族包）"]
    BRD["board.cs<br/>只写接线"]
  end
  FAM --> DT
  CG --> DT
  CG --> FAM
  CS --> DT
  CLI --> CS
  CLI --> CG
  SOC --> DT
  SOC --> FAM
  DEV --> DT
  DEV --> FAM
  BRD --> SOC
  BRD --> DEV
```

依赖规则：

1. `Nuttx.Codegen` 和 `CSConfig.Runtime` **互不依赖**，只有 CLI 编排者同时引用它们。这样消除了现在 DeviceTree 调用 `CSConfig.Runtime.ProductProfileEmitter` 的倒置（D13）。
2. SoC 和片外器件包只能引用 `Nuttx.DeviceTree` 和 `Families`，不能引用 `Codegen`，所以无法自己生成代码。
3. 片外器件包不能引用任何 SoC 程序集。

## 4.3 C# 契约（`Nuttx.DeviceTree`）

### 4.3.1 C 值模型：`CValue`

只描述“常量初始化器”能表达的东西，种类有限且封闭：

```csharp
namespace Nuttx.DeviceTree.C;

public sealed record CType(string Name, string Header);       // 例：("stm32h7_uart_hw_config", "stm32h7_uart.h")

public abstract record CValue;
public sealed record CInt(ulong Value, CIntKind Kind = CIntKind.U32) : CValue;   // 输出 115200u
public sealed record CBool(bool Value) : CValue;
public sealed record CStr(string Value) : CValue;                                // 只用于诊断名
public sealed record CIdent(string Name, string? Header = null) : CValue;        // 枚举/宏常量：GPIO_AF7_USART1
public sealed record CStruct(CType Type, IReadOnlyList<CField> Fields) : CValue; // 指定成员初始化器
public sealed record CField(string Name, CValue Value);
public sealed record CArray(CType Element, IReadOnlyList<CValue> Items) : CValue;
public sealed record CNull : CValue;
// 引用类：输出取地址表达式，目标对象由生成器负责定义
public sealed record CRefNode(IDeviceNode Node) : CValue;            // &g_uart0
public sealed record CRefProvider(IProviderNode Provider) : CValue;  // &stm32h7_rcc
public sealed record CRefStorage(StorageRequest Storage) : CValue;   // g_uart0_rx（数组首地址）
```

有意**不提供**：表达式运算、函数调用、强制类型转换、原样输出代码片段。HAL 常量来自已有的 [GeneratedHal.g.cs](../../../../modules/ST/soc/stm32/h7/host/GeneratedHal.g.cs)，本来就是标识符，用 `CIdent` 足够表达。

### 4.3.2 驱动、族和 Provider 的引用

```csharp
public sealed record DriverRef(
    string Symbol,                 // C 驱动对象符号："stm32h7_uart_driver"
    string Header);                // 声明驱动对象和配置类型的头文件
    // 配置类型名由约定固定为 <Symbol>_config_t，见 4.4.1，C# 侧不需要重复声明

public sealed record FamilyRef(
    string Name,                   // "uart"
    CType DeviceType,              // os_uart_dev：生成器为每个设备定义一个该类型的运行期对象
    CType FamilyConfigType,        // os_uart_port_config
    string PublicHeader,           // <nuttx/typed/uart.h>：应用可见
    string StorageHeader);         // <nuttx/typed/backend/uart_storage.h>：给出 os_uart_dev 的完整定义，仅生成物 include

public enum ResourceKind { Clock, Pin, Irq, Dma }

public interface IProviderNode
{
    string Symbol { get; }         // C provider 对象："stm32h7_rcc"
    string Header { get; }
    ResourceKind Kind { get; }
    // 配置类型同样按约定固定为 <Symbol>_config_t
}
```

### 4.3.3 资源、存储与占用登记

```csharp
public sealed record ResourceKey(string Domain, string Key);   // ("pin","PA9")、("dma-stream","DMA1.S0")、("irq","USART1")

public sealed record ResourceUse(
    IProviderNode Provider,
    CValue Config,                          // 必须是 Provider 配置类型的 CStruct
    IReadOnlyList<ResourceKey> Claims);     // 交给通用占用登记表检查冲突

public enum StoragePlacement { Any, DmaSafe }   // DmaSafe：放进 4.5 中的 DMA 安全区

public sealed record StorageRequest(
    string Name,                            // "rx"，生成的符号为 g_<node>_<name>
    uint Bytes,
    uint Align,
    StoragePlacement Placement);

public sealed record SourceRef(string File, string Member);   // 例：board.cs, "Uarts[USART1].Tx"
```

### 4.3.4 设备节点

```csharp
public interface IDeviceNode
{
    string Name { get; }                       // "uart0"：生成符号前缀和诊断名，全局唯一
    IDeviceNode? Parent { get; }               // 总线子设备指向父总线节点
    FamilyRef Family { get; }
    DriverRef Driver { get; }
    SourceRef Source { get; }
    bool Required { get; }                     // probe 失败是否让 boot 失败（D8）
    InitLevel Level { get; }                   // 默认：无父节点为 Bus，有父节点为External

    IEnumerable<ResourceUse> Resources { get; }
    CValue HwConfig { get; }                   // 驱动配置类型的 CStruct
    CValue FamilyConfig { get; }               // 族配置类型的 CStruct（通常由族包生成，见 4.7）
    IEnumerable<StorageRequest> Storage { get; }

    void DeclarePolicy(IPolicyBuilder policy);         // 向 CSConfig 声明可配置项及其硬件约束（见 4.8）
    void Validate(ValidationContext ctx);              // 只做本节点的领域校验；资源冲突由 Claims 统一处理
    IEnumerable<ConfigRequirement> Requirements { get; }
}
```

### 4.3.5 平台

它取代现在有 30 多个成员的 `IPlatformHardware`：

```csharp
public interface IPlatform
{
    string BoardName { get; }
    IReadOnlyDictionary<string, string> Identity { get; }  // 不透明键值：arch、cpu、cmsis_define、linker_script ...
                                                           // 原样写进 hardware.cmake，通用层不解释其含义
    IReadOnlyList<IProviderNode> Providers { get; }
    IReadOnlyList<IDeviceNode> Devices { get; }
    IReadOnlyList<MemoryWindow> MemoryWindows { get; }     // 片上内存窗口：唯一事实源（D14），生成为 C 表
    IReadOnlyList<CDefine> Constants { get; }              // 早期启动用的常量（时钟初始化器等），生成到 platform_config.h
    IReadOnlyList<ConfigSymbol> ConfigSymbols { get; }     // ARCH_*、*_HAVE_* 等客观物理事实
    IDeviceNode? Console { get; }
}

public sealed record CDefine(string Name, CValue Value);   // 输出：#define NAME <初始化器>
public sealed record MemoryWindow(string Name, ulong CpuBase, ulong DmaBase, ulong Size,
    IReadOnlyList<string> Masters, MemoryAccess Access, CachePolicy Cache, uint CacheLine);
```

### 4.3.6 校验上下文

```csharp
public sealed class ValidationContext
{
    public void Claim(ResourceKey key, IDeviceNode owner, SourceRef src);  // 冲突时报错，并给出双方的 board.cs 来源
    public void Fail(SourceRef src, string code, string message);          // 统一错误格式：board.cs:成员 OSCFG_xxx 描述
    public IPlatform Platform { get; }
}
```

## 4.4 C 侧契约变化（`nuttx/include/nuttx/typed/`）

### 4.4.1 驱动对象与带类型的配置

```c
/* <nuttx/typed/driver.h> */
struct os_device_desc;
typedef struct os_driver
{
  const char *name;                                      /* 只用于诊断 */
  os_result (*probe)(const struct os_device_desc *dev);
} os_driver;

/* 驱动用这个宏定义自己：固定配置类型名，并生成一个带类型的 probe 转接函数 */
#define OS_DRIVER(sym, cfg_type, probe_fn)                                     \
  typedef cfg_type sym##_config_t;                                             \
  static os_result sym##_probe_thunk(const struct os_device_desc *d)           \
  { return probe_fn(d, (const cfg_type *)d->hw_config); }                      \
  const os_driver sym = { #sym, sym##_probe_thunk }

/* 驱动头文件中声明 */
extern const os_driver stm32h7_uart_driver;
typedef struct stm32h7_uart_hw_config stm32h7_uart_driver_config_t;
```

生成器**总是**用 `<Symbol>_config_t` 作为 `HwConfig` 的类型来定义常量：

```c
static const stm32h7_uart_driver_config_t k_uart0_hw = { .instance = USART1, ... };
```

- 驱动不存在或名字拼错：`stm32h7_uart_driver_config_t` 未定义，**编译失败**；
- 结构体字段被删除或改名：指定成员初始化器报错，**编译失败**（第二部分 I3 这类问题从此不会再出现）；
- 驱动对象没有链接进来：**链接失败**。

驱动内部 probe 的签名是 `os_result probe(const os_device_desc *dev, const stm32h7_uart_hw_config *cfg)`，驱动代码里不再出现 `void*` 转换。

### 4.4.2 Provider 对象

```c
/* <nuttx/typed/provider.h> */
typedef struct os_clock_provider { os_result (*enable)(const void *cfg); os_result (*disable)(const void *cfg); } os_clock_provider;
typedef struct os_pin_provider   { os_result (*apply)(const void *cfg);  os_result (*release)(const void *cfg); } os_pin_provider;
typedef struct os_irq_provider   { ... } os_irq_provider;
typedef struct os_dma_provider   { ... } os_dma_provider;

#define OS_CLOCK_PROVIDER(sym, cfg_type, enable_fn, disable_fn)  /* 同样生成 sym##_config_t 和转接函数 */

typedef struct os_resource
{
  uint8_t     kind;                 /* CLOCK / PIN / IRQ / DMA */
  const void *provider;             /* 指向 Provider 对象，例如 &stm32h7_rcc */
  const void *config;               /* 类型由 <provider>_config_t 在生成时保证 */
} os_resource;
```

Provider 由链接期符号直接引用，删除 `os_*_provider_register`、`g_providers[]` 表、魔数 100–103，以及 stage 20 的注册条目。DMA 成为第四种资源 kind（D7），boot 时统一预留和检查冲突。

### 4.4.3 设备描述符与运行期对象

```c
/* <nuttx/typed/platform.h> */
typedef struct os_device_desc
{
  const char                   *name;          /* "uart0"，只用于诊断和枚举 */
  const os_driver              *driver;        /* 直接引用，不再按 compatible 匹配 */
  const struct os_device_desc  *parent;        /* 直接引用，不再用 parent_device_id */
  const os_resource            *resources;
  uint8_t                       resource_count;
  uint8_t                       level;         /* BUS / EXTERNAL ... */
  uint8_t                       flags;         /* OS_DEVICE_REQUIRED */
  const void                   *hw_config;
  const void                   *family_config;
  void                         *runtime;       /* 指向生成器定义的族运行期对象（os_uart_dev 等） */
} os_device_desc;

typedef struct os_platform_desc
{
  const char                    *board_name;
  const os_device_desc *const   *devices;      /* 已按父先子后完成拓扑排序 */
  uint32_t                       device_count;
  const os_device_desc          *console;
  const os_memory_window        *windows;      /* 来自 C# 的 MemoryWindows（D14） */
  uint32_t                       window_count;
} os_platform_desc;
```

族运行期对象（例如 `os_uart_dev`，内含原来的 `os_uart_port`）由生成器**为每个设备定义一个**：

- 删除 `g_uart_ports[]`、H7 自己的 `g_ports[]`、`uart_find_port()`、注册表槽位数组、`OS_CFG_UARTS_COUNT` 和 `OS_CFG_MAX_DEVICES`；
- backend 通过 `dev->runtime` 直接拿到端口，`report_rx/report_tx` 的参数从 `os_device_id` 改为端口指针（D2）。

完整类型定义放在 `<nuttx/typed/backend/uart_storage.h>`，只有生成物会 include 它；应用只能看到不完整类型。

### 4.4.4 应用侧的强类型设备符号

生成的 `<generated/typed/devices.h>`：

```c
#include <nuttx/typed/uart.h>
extern os_uart_dev g_os_dev_uart0;            /* 应用侧是不完整类型，只能取地址 */
extern os_uart_dev g_os_dev_uart1;
#define OS_UART0 (&g_os_dev_uart0)
#define OS_UART1 (&g_os_dev_uart1)
```

```c
/* 应用 */
os_uart_session *uart;
OS_TRY(os_uart_open(OS_UART0, NULL, &uart));  /* 写成 OS_UART00 会编译失败 */
```

按名字查找（`os_device_lookup("uart0")`、设备枚举）保留，但只返回 `os_device_info` 供诊断使用。

## 4.5 生成产物

| 文件 | 内容 | 来源 |
|---|---|---|
| `platform_description.c` | `#include` 汇总、Provider 配置常量、`HwConfig` 和 `FamilyConfig` 常量、每个设备的存储数组、族运行期对象、`os_device_desc`、设备表、内存窗口表、DMA 安全区 | 全部来自 `IPlatform` |
| `devices.h` | 应用可见的强类型设备符号 | `Devices` + `FamilyRef` |
| `platform_config.h` | 早期启动常量（`#define DT_xxx`），文件名由 `Identity["board_header"]` 决定，可以保持 `stm32h7_config.h` | `Constants` |
| `product_profile.h` | 只保留仍然存在的通用池（如果保留异步请求，就有请求池）；按 D4 收敛执行模型后可能完全删除 | 由族包汇总 |
| `hardware.cmake` | `Identity` 键值、链接脚本、Fingerprint | `Identity` |
| `board.dtb` | 按 D17 的决定处理；如果保留，就从同一棵 `CValue` 树序列化 | 可选 |

**DMA 安全区**：所有 `Placement = DmaSafe` 的存储（bounce pool、DMA 接收缓冲区）统一放进 `.bss.dma_safe` 段。SoC 在 `MemoryWindows` 里把对应区域声明为“不可缓存”，并在启动时配置 MPU region（D22）。这样 DMA 零拷贝路径不再需要做 cache 维护。

## 4.6 生成算法

```text
Codegen.Emit(platform, resolvedPolicy, outDir):
  nodes = platform.Devices
  # 1. 校验（只执行一次）
  ctx = new ValidationContext(platform)
  名字唯一；Parent 存在且不成环
  for n in nodes:
      n.Validate(ctx)
      for r in n.Resources: for k in r.Claims: ctx.Claim(k, n, n.Source)
  CValue 类型检查：HwConfig 必须是 CStruct；Provider 配置必须是 CStruct；引用的节点、Provider、存储必须属于本平台
  # 2. 排序：按 (Level, 父先子后) 拓扑排序，同级按 Name 排序，保证输出稳定
  # 3. 收集头文件：所有 DriverRef/IProviderNode/FamilyRef/CIdent/CType 的 Header，去重并排序
  # 4. 输出 platform_description.c
  for p in Providers 被引用的配置: emit "static const <p.Symbol>_config_t k_<node>_<kind><i> = <init>;"
  for n in nodes:
      emit "static const <n.Driver.Symbol>_config_t k_<n>_hw = <HwConfig>;"
      for s in n.Storage: emit "static uint8_t g_<n>_<s.Name>[<Bytes>] aligned(<Align>) [section(.bss.dma_safe)];"
      emit "static const <FamilyConfigType> k_<n>_fam = <FamilyConfig>;"   # 其中 CRefStorage 被替换为对应数组名
      emit "static const os_resource k_<n>_res[] = { {KIND, &<provider>, &k_<n>_<kind><i>}, ... };"
      emit "<DeviceType> g_os_dev_<n>;"                                      # 族运行期对象
      emit "const os_device_desc g_<n> = { \"<n>\", &<driver>, <&g_parent|NULL>, k_<n>_res, ..., &g_os_dev_<n> };"
  emit "static const os_device_desc *const k_devices[] = { 排序后的 &g_<n> };"
  emit 内存窗口表、DMA 安全区声明、g_os_platform
  # 5. 输出 devices.h、platform_config.h、hardware.cmake
  # 6. 所有文件先写到 staging 目录，再逐字节比较，只替换有变化的文件（沿用现有 PlatformArtifacts 机制）
```

`CValue` 写成 C 的规则：

- `CStruct` 一律输出为指定成员初始化器 `{ .field = value }`；
- `CInt` 按 `Kind` 加 `u`/`ull` 后缀；
- `CIdent` 原样输出；
- `CStr` 转义后输出；
- `CArray` 被提升为独立的 `static const` 数组，原位置换成数组名。

## 4.7 族包（Families）的职责

族包放在 `nuttx/tools/DeviceTree/Families/`，每个外设族一个，由框架团队维护，SoC 维护者不需要关心。以 UART 为例：

```csharp
public static class UartFamily
{
    public static readonly FamilyRef Ref = new("uart",
        new("os_uart_dev", "nuttx/typed/backend/uart_storage.h"),
        new("os_uart_port_config", "nuttx/typed/backend/uart.h"),
        "nuttx/typed/uart.h", "nuttx/typed/backend/uart_storage.h");
}

// SoC 的 UART 节点继承这个基类：基类负责族相关的一切，SoC 只补充硬件部分
public abstract class UartNodeBase : IDeviceNode
{
    public FamilyRef Family => UartFamily.Ref;
    public UartPolicy Policy { get; private set; }            // 由 CSConfig 求解后注入（见 4.8）

    public abstract UartHardwareCaps Caps { get; }            // SoC 提供：是否有 DMA、FIFO、IDLE 检测、波特率范围
    public void DeclarePolicy(IPolicyBuilder p) => UartPolicy.Declare(p, Name, Caps);
    public IEnumerable<StorageRequest> Storage => UartPolicy.Storage(Policy);      // 环形缓冲、包池、TX 拷贝区
    public CValue FamilyConfig => UartPolicy.ToFamilyConfig(Policy, Storage, DmaLinks);
    public IEnumerable<ConfigRequirement> Requirements => UartPolicy.Requirements(Policy, Source);  // OS_UART、OS_DMA
    protected abstract IReadOnlyList<CValue> DmaLinks { get; }   // SoC 提供：DMA 链路描述
    // Driver / Resources / HwConfig / Validate 由 SoC 实现
}
```

这样一来，现在分散在 `BoardUart` 里的容量字段、在 `FrozenHardware.FreezeConfigRequirements` 里的配置需求推导、在 `UartDefaults` 里的默认值、在 `ProductProfileEmitter` 里的容量汇总，都集中到族包中。新增一颗芯片时，这部分一行都不需要重写。

## 4.8 硬件与策略分层（D11 的落地方式）

数据流分三段：

```text
board.cs（只写接线）
  → IDeviceNode[]（携带硬件能力 Caps）
  → DeclarePolicy：每个节点向 CSConfig 声明自己的可配置项，以及硬件允许的取值范围
  → CSConfig 求解（menuconfig 中可编辑，product.csconfig 中保存）
  → 把求解结果注入 node.Policy
  → Codegen.Emit
```

以 UART 为例，族包声明的配置项如下（符号名由节点名派生）：

| 符号 | 类型 | 硬件约束 |
|---|---|---|
| `DEV_UART0_TRANSPORT` | choice：PIO / IRQ / DMA | board.cs 没有给这个 UART 接 DMA stream 时，不出现 DMA 选项 |
| `DEV_UART0_BAUD` | int | 范围由 SoC 根据 kernel 时钟算出；超出 2% 误差的值在求解时报错 |
| `DEV_UART0_RX_RING_BYTES`、`DEV_UART0_RX_CHUNK_BYTES`、`DEV_UART0_TX_COPY_BYTES` | int | ring 必须是 chunk 的整数倍；DMA 模式下要对齐 cache line |
| `DEV_UART0_RX_MODE` | choice：RAW / DELIMITED | 无 |
| `DEV_UART0_IRQ_PRIO` | int | 8..15（BASEPRI 范围，由 SoC 通过 Caps 提供） |

结果：

- `board.cs` 中不再出现 `ConfigName` 分支、容量和传输方式。原来的 `typed-dma` 和 `typed-irq` 两个配置，各自用一份 defconfig 设置 `DEV_UART*_TRANSPORT` 即可。
- 硬件依然约束策略：没接 DMA 的串口不可能被配置成 DMA 模式，在 menuconfig 里根本看不到这个选项。
- 第二部分 I40（纯 IRQ 模式也被强制声明 DMA）自然消失：`Dma` 在 board.cs 里变成可选项。

## 4.9 SoC 维护者需要写什么

| 内容 | 说明 |
|---|---|
| 芯片模型 | 与现在相同：Series → Line → Package、引脚 XML、AF 表、时钟树及其校验 |
| Provider 节点 | 每个共享控制器一个类，实现 `IProviderNode`，返回 C 符号名和头文件 |
| 外设节点 | 继承族包基类（如 `UartNodeBase`），实现 `Driver`、`Resources`、`HwConfig`、`Caps`、`DmaLinks`、`Validate` |
| 平台 | 实现 `IPlatform`：`Identity`、`MemoryWindows`、`Constants`、`ConfigSymbols` |
| C 驱动 | 用 `OS_DRIVER(...)` 和 `OS_*_PROVIDER(...)` 宏定义驱动和 Provider |

**不需要写**：任何 C 代码字符串、设备表、拓扑排序、ID 分配、存储分配、容量汇总、配置需求推导、资源冲突检查、`#include` 管理、文件输出。

### 示例：H7 的 UART 节点（完整）

```csharp
public sealed class Stm32H7UartNode(string name, UartPeripheral inst, ChipPin tx, ChipPin rx,
                                    UartDmaRoutes? dma, Stm32H7Chip chip, SourceRef src) : UartNodeBase
{
    public override string Name => name;
    public override SourceRef Source => src;
    public override DriverRef Driver => new("stm32h7_uart_driver", "stm32h7_uart.h");

    public override UartHardwareCaps Caps => new(
        HasDma: dma is not null, HasFifo: true, IdleDetect: true,
        BaudMin: chip.KernelHz(inst) / 65535, BaudMax: chip.KernelHz(inst) / 16, IrqPrio: 8..15);

    public override IEnumerable<ResourceUse> Resources =>
    [
        chip.Rcc.Gate(inst),                       // 返回 ResourceUse，Claims = ("clock", "USART1")
        chip.Gpio.Mux(tx, $"{inst.Name}_TX"),      // AF 从 H723PinAfData 查出，Claims = ("pin", "PA9")
        chip.Gpio.Mux(rx, $"{inst.Name}_RX"),
        chip.Nvic.Line(inst.Irq, Policy.IrqPrio),
        .. dma is null || Policy.Transport != UartTransport.Dma ? [] :
           new[] { chip.Dma.Stream(dma.Rx, inst.RxRequest), chip.Dma.Stream(dma.Tx, inst.TxRequest) }
    ];

    public override CValue HwConfig => new CStruct(new("stm32h7_uart_hw_config", "stm32h7_uart.h"),
    [
        new("instance", new CIdent(inst.Name)),
        new("init", Hal.UartInit(Policy.Baud, Policy.Line)),   // 生成 UART_InitTypeDef 的 CStruct
        new("enable_fifo", new CBool(true)),
    ]);

    public override void Validate(ValidationContext ctx)
    {
        if (!chip.BaudWithin2Percent(inst, Policy.Baud))
            ctx.Fail(Source, "OSCFG_CLOCK", $"{inst.Name} baud error exceeds 2%");
    }
}
```

## 4.10 现有代码迁移映射

| 现在 | 迁移后 | 处理方式 |
|---|---|---|
| `nuttx/tools/DeviceTree/DeviceTreeContracts.cs`（`IPlatformHardware`、`DmaSelection`、`IEarlyConsoleNode`、字符串 transport、`NodeValidationContext`） | `Nuttx.DeviceTree` 中的新契约（4.3） | 重写；删除所有 STM32、ARM、UART 相关概念 |
| `CSConfig/Runtime/ProductProfileEmitter.cs` | 由族包汇总，交给 `Nuttx.Codegen` 输出 | 移动并大幅缩减 |
| `CSConfig/Runtime/PlatformArtifacts.cs`（staging、Write-If-Changed） | `Nuttx.Codegen` | 移动 |
| `CSConfig/Runtime/BootRecordEmitter.cs`、`DtbWriter.cs`、`FdtDecoder.cs` | 按 D17 决定 | 保留则移到 Codegen，否则删除 |
| `H7/host/BoardDeviceTree.cs`（`BoardUart`、`Uarts` 列表、容量字段） | `board.cs` 改用通用节点列表；容量移到族包和 CSConfig | 删除 `BoardUart` 的策略字段，删除 `Uarts` 属性 |
| `H7/host/FrozenHardware.cs`（Freeze、ID 分配、配置需求推导） | ID 分配不再需要；配置需求由族包推导；ConfigSymbols 由 `Stm32H7Platform : IPlatform` 提供 | 删除大部分，剩余部分并入 `IPlatform` 实现 |
| `H7/host/UartDeviceNode.cs` | `Stm32H7UartNode : UartNodeBase`（4.9） | 重写，预计从约 20 KB 缩减到 3 KB 左右 |
| `H7/host/UartDefaults.cs` | 族包中的默认值 | 移动 |
| `H7/host/export/Stm32H7PlatformDescriptionEmitter.cs` | 由通用层完成 | **删除** |
| `H7/host/export/Stm32H7ConfigEmitter.cs` | `Stm32H7Platform.Constants` 返回 `CDefine` 列表 | 删除字符串拼接，只保留数据 |
| `H7/host/export/Stm32H7SerialProjection.cs` | `HwConfig` 的 `CStruct` 构造加上 `Hal.UartInit` 辅助函数 | 重写为返回 `CValue` |
| `H7/host/export/Stm32H7PlatformExporter.cs` | 不再需要 | **删除** |
| `stm32h7_variant.h` 中的 Provider ID、各外设 `hw_config` 结构体 | Provider ID 删除；结构体拆分到 `stm32h7_<periph>.h`（D19） | 拆分 |
| `stm32h723_soc.c` 中的 `variant_memory_map` | C# `MemoryWindows` → 生成的 C 表 | 删除 C 侧的表 |
| `drivers/typed/platform/boot.c`（compatible 匹配、Provider 编号查找、`validate_elf_sections`） | 遍历生成的设备表，直接调用 `dev->driver->probe` | 大幅简化 |
| `drivers/typed/providers/provider.c`（`g_providers[]`） | 不再需要 | **删除** |
| `drivers/typed/core/device_registry.c`（槽位数组、路径重叠检查） | 生成的设备表加上每个设备运行期对象中的状态字段 | 大幅简化；路径重叠检查随 D10 一起删除 |
| `.os_driver_reg` 段、CMake 中扫描 `OS_DRIVER_DEFINE` 生成 `-Wl,-u` | 不再需要（驱动由描述符直接引用） | **删除** |

## 4.11 迁移步骤

| 阶段 | 内容 | 完成标准 |
|---|---|---|
| M1 契约与生成器 | 实现 `CValue`、新契约、`Nuttx.Codegen`；补齐 CValue → C 的单元测试（含转义、排序稳定性、头文件收集） | 用一个 Host 内的模拟平台跑通生成，输出经 `gcc -fsyntax-only` 检查通过 |
| M2 C 侧契约 | 新增 `OS_DRIVER`、`OS_*_PROVIDER`、新 `os_device_desc`/`os_resource`；`boot.c` 改为遍历设备表；删除 `provider.c`、`.os_driver_reg` | 内核框架在模拟平台上编译通过 |
| M3 UART 族包 | 实现 `UartFamily`、`UartNodeBase`、`UartPolicy`；`os_uart_dev` 运行期对象；backend 改用端口指针 | 删除 `g_uart_ports`、`uart_find_port`、`OS_CFG_UART_*` |
| M4 H7 迁移 | 按 4.10 迁移 H7 Host 代码和 C 驱动；删除两个 Emitter 和 Exporter | 现有双 UART 固件在 IRQ 和 DMA 两个配置下都能生成、编译，并通过上板收发与反复开关测试 |
| M5 策略分层 | `DeclarePolicy` 接入 CSConfig；`board.cs` 只保留接线；两份 defconfig 取代 `ConfigName` 分支 | `board.cs` 中 grep 不到 `ConfigName`、容量和传输方式字段 |
| M6 SPI + W25Qxx 验证 | 见 4.12 | 满足 4.12 的全部验收标准 |

## 4.12 SPI + W25Qxx 验证方案

这一步用来证明 G4 和 G5，也就是用真实的第二个外设族来检验抽象是否成立。

**新增的内容**

| 位置 | 内容 |
|---|---|
| `nuttx/tools/DeviceTree/Families/Spi.cs`、`Mtd.cs` | SPI 和 MTD 族包；`ISpiBus` 接口（由 SPI 控制器节点实现） |
| `nuttx/include/nuttx/typed/spi.h`、`mtd.h` 及 `drivers/typed/spi/`、`mtd/` | 族运行时 |
| `modules/ST/soc/stm32/h7/host/Stm32H7SpiNode.cs` + `native/chip/typed/stm32h7_spi.c` | H7 的 SPI 控制器节点和驱动，实现 `ISpiBus` |
| `modules/<Vendor>/devices/winbond/w25qxx/host/W25qxxNode.cs` + `native/w25qxx.c` | **与芯片无关**的片外器件包 |

**W25Qxx 节点只依赖通用契约**

```csharp
public sealed class W25qxxNode(string name, ISpiBus bus, IPin chipSelect, uint maxHz, SourceRef src) : MtdNodeBase
{
    public override IDeviceNode Parent => bus.Node;
    public override DriverRef Driver => new("w25qxx_driver", "w25qxx.h");
    public override IEnumerable<ResourceUse> Resources => [ bus.ChipSelect(chipSelect, this) ];  // 片选引脚的处理交给父总线（SoC 实现）
    public override CValue HwConfig => new CStruct(new("w25qxx_config", "w25qxx.h"),
        [ new("max_hz", new CInt(maxHz)), new("cs", bus.ChipSelectRef(this)) ]);
}
```

`IPin` 是通用契约里的标记接口，SoC 的 `ChipPin` 实现它。W25Qxx 节点只需把引脚交给父总线，不需要知道它是哪颗芯片的引脚。

**board.cs 写法**

```csharp
var spi1  = new Stm32H7SpiNode("spi1", chip.SPI1, sck: chip.PA5, miso: chip.PA6, mosi: chip.PA7, src: ...);
var flash = new W25qxxNode("flash0", spi1, chipSelect: chip.PB6, maxHz: 50_000_000, src: ...);
return new Stm32H7Platform(chip, clock) { Devices = [uart0, uart1, spi1, flash], Console = uart0 };
```

**验收标准**

1. 整个过程中**不修改**以下任何文件：`Nuttx.Codegen`、`Nuttx.DeviceTree` 契约、`CSConfig.Runtime`、`Stm32H7Platform`、`Stm32H7UartNode`、四个 Provider。
2. `W25qxxNode.cs` 和 `w25qxx.c` 中没有任何 `ST.`、`stm32`、`HAL_` 引用。
3. 把 PB6 同时分配给 W25Qxx 片选和另一个外设时，Host 报冲突错误，并指出 board.cs 中双方的来源。
4. 固件中 `flash0` 的 probe 发生在 `spi1` 就绪之后（父先子后），上板能读出 JEDEC ID。
5. 删掉 board.cs 中的 `flash`：`w25qxx_driver` 不再进入固件（由链接器回收），`OS_MTD`/`OS_SPI` 相关的配置约束自动消失。

## 4.13 边界与约束

1. **`CValue` 只能描述常量初始化器**。不允许增加表达式、函数调用、类型转换，或任何原样输出代码的值类型。一旦需要“生成一段逻辑”，就说明这段逻辑应该写在 C 驱动里，由描述符中的数据驱动。
2. **生成物中没有过程代码**。生成文件里只有 `static const` 常量、存储数组、运行期对象定义和设备表；驱动和 Provider 的转接函数由 C 头文件中的宏产生，不由生成器产生。
3. **通用层不解释 SoC 的数据**。`Identity` 的键值、`CIdent` 的名字、Provider 配置结构体的内容，通用层只负责原样写出，不做任何芯片相关的判断。
4. **SoC 不能绕过通用层输出文件**。SoC 程序集不引用 `Nuttx.Codegen`，也没有写文件的接口。
5. **节点名是唯一标识**。生成符号、诊断信息、CSConfig 策略符号都由节点名派生，不再有数字 ID；节点名必须是合法的 C 标识符片段。

## 4.14 待决问题

| # | 问题 | 倾向 |
|---|---|---|
| Q1 | 驱动和 Provider 的转接函数会多一层调用（probe 只在启动时调用一次，可以忽略；Provider 的 enable/disable 在会话 open/close 时调用，频率很低） | 接受这个开销 |
| Q2 | DTB 是否保留 | **已决定：保留，并作为主模式**。“同一份固件适配多种硬件变体”是产品第一功能。设计见 4.15 |
| Q3 | 族运行期对象（`os_uart_dev`）的完整定义需要放进一个“仅生成物可见”的头文件，族内部结构因此半公开 | 接受；用 `backend/*_storage.h` 命名明确约束只能由生成物 include |
| Q4 | 设备名前缀 | **已决定：统一使用 `/dev/typed/`**。fs 守卫简化为保留这一个前缀（见 D10）；应用面向的名字采用与硬件变体无关的“角色名”（见 4.15.5） |
| Q5 | 每个设备的策略符号（`DEV_UART0_*`）数量会随设备数增加，menuconfig 需要按设备分组展示 | CSConfig.Wpf 增加“设备”分组视图 |
| Q6 | 第三方 SoC 包的版本兼容：新契约发布后，旧的 SoC 包将无法编译 | 符合“零兼容”原则，不提供过渡层；契约变更时同步升级所有树内 SoC 包 |

## 4.15 单固件适配多种硬件变体（DTB 主模式）

> “同一份固件适配多种硬件变体”是产品第一功能。本节对第四部分前文做相应调整：**代码在编译期确定，设备实例在运行期由 DTB 提供**。

### 4.15.1 核心思想

| 内容 | 什么时候确定 | 由谁描述 |
|---|---|---|
| 链接哪些驱动和 Provider、各族的容量上限、应用使用哪些“角色”、DTB 存放在哪里 | **编译期** | 固件配置（Firmware Profile，`product.cs`），每个产品线一份 |
| 板上有哪些设备、用哪个外设实例和引脚、参数是什么、哪个设备扮演哪个角色 | **运行期**（上电读 DTB） | 板级变体（`board.cs`），每种硬件一份，编译成一个 `.dtb` |

```mermaid
flowchart LR
  P["product.cs<br/>固件配置"] --> CG["Codegen"]
  CG --> FW["固件（每个产品线一份）<br/>驱动表 + 解码表 + 静态池 + 角色"]
  A["board-a.cs"] --> V["变体校验<br/>变体必须是固件配置的子集"]
  B["board-b.cs"] --> V
  P --> V
  V --> DA["board-a.dtb"]
  V --> DB["board-b.dtb"]
  DA --> RUN["上电：读 DTB → 解码成带类型的配置 → 正常 boot"]
  DB --> RUN
  FW --> RUN
```

**前提**：同一个产品线内的所有变体使用**同一颗芯片型号**（例如都是 STM32H723ZG），区别在于板级接线、外设选择和参数。一个镜像同时跨芯片型号（如 H723 和 H743 共用）牵涉时钟、内存图和外设集合的取并集，暂不在本设计范围内。

### 4.15.2 固件配置（Firmware Profile）

```csharp
public sealed class IcsGatewayProfile : IFirmwareProfile
{
    public Stm32H7Chip Chip => STM32H723ZGT6.Chip;

    // 链接进固件的驱动（变体只能从这里面选）
    public IEnumerable<DriverRef> Drivers => [ Stm32H7Uart.Driver, Stm32H7Spi.Driver, W25qxx.Driver ];

    // 各族容量上限：决定静态池大小，DTB 申请的量不能超过这里
    public IEnumerable<FamilyBudget> Budgets =>
    [
        UartFamily.Budget(maxDevices: 4, rxBytes: 4096, txCopyBytes: 1024),
        SpiFamily.Budget(maxBuses: 2), MtdFamily.Budget(maxDevices: 2),
    ];

    // 应用面向的角色：名字和族类型在编译期固定，绑定到哪个物理设备由 DTB 决定
    public IEnumerable<Role> Roles =>
    [
        Role.Required("debug",   UartFamily.Ref),
        Role.Required("modbus0", UartFamily.Ref),
        Role.Optional("modbus1", UartFamily.Ref),
        Role.Optional("flash",   MtdFamily.Ref),
    ];

    // DTB 的存放位置和早期启动策略
    public DtbSource Dtb => DtbSource.FlashPartition(address: 0x080E0000, size: 16 * 1024)
                                     .WithEmbeddedFallback("board-default.cs");
}
```

Codegen 根据固件配置生成以下内容（全部编进固件）：

| 产物 | 内容 |
|---|---|
| 驱动表 | `{ "st,stm32h7-uart", &stm32h7_uart_driver }, ...`：只包含固件配置里列出的驱动 |
| 解码表 | 每种配置结构体一张，见 4.15.4 |
| 静态池 | 按 `Budgets` 分配的设备描述符池、配置结构体池、族运行期对象池、缓冲区池 |
| 角色表与 `devices.h` | 见 4.15.5 |
| 早期启动常量 | 所有变体共用的部分（如果不同变体的时钟不同，则改由 DTB 提供，见 4.15.6） |
| `config.h` | 与现在相同 |

### 4.15.3 板级变体与 Host 校验

每个变体的 `board.cs` 写法与第四部分相同（只写接线），只是输出物从 C 文件变成 `.dtb`。Host 在生成 DTB 之前，校验**变体是否是固件配置的子集**：

| 检查项 | 失败时的报错 |
|---|---|
| 每个节点的驱动都在固件配置的 `Drivers` 里 | `board-b.cs: Spi2 需要驱动 st,stm32h7-spi，但固件 IcsGatewayProfile 没有链接它` |
| 每个族的设备数和缓冲区总量都不超过 `Budgets` | `board-b.cs: UART 接收缓冲合计 6144B，超出固件上限 4096B` |
| 每个 Required 角色恰好被绑定一次，且绑定到族类型匹配的设备 | `board-b.cs: 角色 modbus0 没有绑定任何设备` |
| 资源冲突、引脚复用、时钟和波特率误差 | 与第四部分相同（4.6 第 1 步） |

CI 用**一份固件配置**加**所有变体的 `board.cs`** 一起构建，每次提交都会检查全部变体，保证所有变体都能在同一份固件上运行。

### 4.15.4 DTB 格式与固件侧解码

**格式**：沿用标准 FDT（Host 侧已有的 `DtbWriter`/`FdtDecoder` 保留），根节点包含：

| 属性 | 用途 |
|---|---|
| `format-version` | DTB 格式版本 |
| `profile-fingerprint` | 固件配置的哈希。固件发现它和自己编译时的值不一致时，拒绝这份 DTB |
| `crc32`（可选再加签名） | 完整性校验，必须有 |

每个设备节点包含：`compatible`、`name`、`parent`（phandle）、`role`（可选）、资源列表（Provider phandle + 配置）、`hw-config`、`family-config`。

**类型安全怎么保住**：配置结构体按字段逐个编码成属性。固件侧的解码表**由 Codegen 根据同一份 `CStruct` 类型信息生成，并对照真实的 C 头文件编译**：

```c
/* 生成：stm32h7_uart_driver_config_t 的解码表 */
static const os_dtb_field k_stm32h7_uart_fields[] = {
  { "instance",        offsetof(stm32h7_uart_driver_config_t, instance),      sizeof(USART_TypeDef *), OS_DTB_PTR },
  { "init.BaudRate",   offsetof(stm32h7_uart_driver_config_t, init.BaudRate), sizeof(uint32_t),        OS_DTB_U32 },
  { "init.WordLength", offsetof(stm32h7_uart_driver_config_t, init.WordLength), sizeof(uint32_t),      OS_DTB_U32 },
  ...
};
/* 生成：Host 用到的常量数值与真实头文件的一致性检查 */
_Static_assert(GPIO_AF7_USART1 == 7u, "HAL constant drift: GPIO_AF7_USART1");
_Static_assert(UART_WORDLENGTH_8B == 0x0u, "HAL constant drift: UART_WORDLENGTH_8B");
```

- 驱动头文件删掉或改名一个字段：`offsetof` **编译失败**（G3 在 DTB 模式下依然成立）；
- Host 侧常量数值（来自 `GeneratedHal.g.cs`）和厂商头文件不一致：`_Static_assert` **编译失败**；
- 指针类字段（外设基址 `USART1`、`GPIOA`）在 DTB 里以数值地址编码，解码时校验它属于该芯片合法的外设地址范围。

**解码器**：通用、只用静态内存、不 malloc。它把 DTB 解码成和 BuiltIn 完全相同的带类型配置结构体，放进 4.15.2 生成的静态池里，然后构造 `os_device_desc` 数组（这时它位于 RAM 而不是 Flash）。之后的 boot 流程与第四部分完全一致：驱动拿到的仍然是 `const stm32h7_uart_hw_config *`。

**DTB 是不可信输入**：固件侧必须逐项校验：CRC/签名、版本、指纹、所有偏移和长度的边界、phandle 是否有效、字段 kind 是否匹配、数量是否超过静态池、驱动 compatible 是否在驱动表中、资源是否冲突。Host 已经检查过一遍的规则，固件侧也要再检查一遍，因为固件无法确认 DTB 真的来自 Host。这与 D15 “只校验一次”的原则不冲突：D15 针对的是同一个 ELF 内部的重复校验，而 DTB 跨越了二进制边界。

### 4.15.5 应用侧：用“角色名”代替设备名

在多变体场景下，同一个功能在不同板子上可能接在不同的物理外设上：A 板的 Modbus 用 USART1，B 板用 USART3。应用代码不应该关心这一点。

```c
/* 生成的 devices.h：角色在编译期固定，族类型也固定 */
extern const os_uart_role g_os_role_modbus0;
#define OS_ROLE_MODBUS0 (&g_os_role_modbus0)
extern const os_mtd_role  g_os_role_flash;
#define OS_ROLE_FLASH   (&g_os_role_flash)

/* 应用 */
os_uart_session *uart;
OS_TRY(os_uart_open(OS_ROLE_MODBUS0, NULL, &uart));   /* 对 A、B 两种板子都是同一行代码 */
os_uart_open(OS_ROLE_FLASH, ...);                     /* 编译错误：os_mtd_role 不能当作 os_uart_role */
```

- 角色名和族类型由固件配置决定，**在编译期检查**：写错角色名、把 MTD 角色当 UART 用，都是编译错误；
- 角色绑定到哪个物理设备由 DTB 决定，**在 boot 时解析**：Required 角色没有绑定 → boot 失败；Optional 角色没有绑定 → open 返回 `OS_NOT_FOUND`，应用据此判断这块板子没有该功能；
- 路径名（Q4 已决定）：角色出现在 `/dev/typed/modbus0`，物理设备出现在 `/dev/typed/uart3`，两者都可以用于诊断和枚举（`ls /dev/typed`）。

### 4.15.6 DTB 的来源与启动顺序

```text
上电（HSI 时钟，Flash 已可直接读取）
  ├─ Stage 0：从固件配置指定的 Flash 分区读 DTB
  │     校验 CRC/签名、版本、profile-fingerprint
  │     失败 → 使用嵌入固件的默认 DTB（WithEmbeddedFallback），并记录故障；或按配置直接停机
  ├─ 从 DTB 读取时钟方案 → 配置 PLL      ← 不同变体可以使用不同的晶振和频率
  ├─ 早期控制台（参数同样来自 DTB）
  ├─ nx_start
  └─ os_platform_boot：解码所有设备节点 → 绑定角色 → 按层级 probe
```

关键点：

1. **Flash 在复位后就能直接读取**，所以把 DTB 放在固定的 Flash 分区，可以在配置时钟**之前**解析它。这样连时钟方案都可以因变体而异。
2. **SD 卡不能作为启动时的直接来源**：读 SD 卡之前，时钟、SDMMC 驱动、文件系统都必须已经在工作。SD 卡应该作为**更新通道**：应用或 bootloader 校验 SD 卡上的 DTB，写入 Flash 分区，然后复位。
3. **由 bootloader 传入**：不要通过寄存器传递指针（现在 `sync-build` 拒绝 ExternalDtb 的理由就是 ARMv7-M 复位向量会占用 r0）。应改用约定好的固定地址交接：bootloader 把 DTB 放在约定的 RAM 或 Flash 位置，固件从那里读。
4. **默认 DTB**：固件里嵌入一份默认 DTB，用于工厂首次烧录和 Flash 分区损坏时的兜底，保证设备至少能启动到可以维修的状态。

### 4.15.7 BuiltIn 的定位：取消，统一为一条路径

为了遵守“禁止双轨”的原则，建议**固件永远走 DTB 解码这一条路径**：

- 不再有 BuiltIn 那种“把设备表直接生成为 `const` 结构体”的第二种启动方式；
- 只需要单一硬件的项目，也使用“嵌入的默认 DTB”这一种形式，代码路径完全相同。

代价和收益：

| 代价 | 说明 |
|---|---|
| 启动时多一次 DTB 解码 | 几十个节点的 FDT 解码通常在毫秒级以内 |
| 链接器不能按“板上实际用了哪些驱动”回收代码 | 驱动集合由固件配置决定，本来就要覆盖所有变体 |
| “设备不存在”从编译错误变为启动时错误 | 由角色机制弥补：应用面向的角色仍在编译期检查 |

| 收益 | 说明 |
|---|---|
| 只有一条启动路径、一套测试 | 不会出现 BuiltIn 正常、DTB 出错的情况 |
| 产品第一功能天然被所有项目持续验证 | 每个项目都在使用 DTB 路径 |

### 4.15.8 对第四部分前文的调整

| 位置 | 调整 |
|---|---|
| 4.1 G2 | 改为：驱动和 Provider 的**存在性**在链接期确定（只能是固件配置里列出的）；设备与驱动的**绑定**在启动时通过生成的驱动表完成。驱动表由 Host 生成并校验，不是手写的字符串匹配 |
| 4.4.3 `os_device_desc` | 由解码器在 RAM 中构造，不再是 Flash 中的 `const` 表；结构不变 |
| 4.4.4 `devices.h` | 改为导出“角色”（4.15.5），不再导出物理设备符号 |
| 4.5 生成产物 | 固件配置 → 驱动表、解码表、静态池、角色表、早期启动常量；变体 → `.dtb` |
| 4.6 生成算法 | 拆成两部分：`Codegen.EmitFirmware(profile)` 和 `Codegen.EmitDtb(variant, profile)`；校验步骤增加 4.15.3 的子集检查 |
| 4.11 迁移步骤 | 在 M4 之后增加 **M4.5：DTB 主路径**，即实现固件侧解码器、角色绑定和 Stage 0 读取 DTB；完成标准是同一个固件镜像，分别烧入两份不同的 DTB（例如 USART1 和 USART2 交换角色），都能正常工作 |
| 4.12 验证方案 | 增加一条验收标准：同一固件镜像，一份 DTB 带 W25Qxx、一份不带，都能启动；不带时 `OS_ROLE_FLASH` 返回 `OS_NOT_FOUND` |

### 4.15.9 需要同步修订的总纲内容

- 删除或改写“拒绝假想的运行时多代设备树热切换”“BuiltIn 精准导出 3 份文件”等表述，明确 **DTB 是主模式**。
- “禁止 `os_abi_header` 版本握手”的原则只适用于**同一个 ELF 内部**。DTB 跨越了二进制边界，`format-version` 加 `profile-fingerprint` 是必要的跨二进制契约，不属于被禁止的仪式。
- 总纲 2.2 节“板包交付物”从“`board.cs` + `flash.ld`”改为“每个变体一份 `board.cs`；`flash.ld` 和固件配置 `product.cs` 由产品线统一维护”。
