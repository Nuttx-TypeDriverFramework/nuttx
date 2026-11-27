# 强类型驱动框架、C# 设备树 / CSConfig 与 STM32H7 适配：设计与实现问题审阅报告

> [!IMPORTANT]
> **文档定位**：本文是 **v1 现状源码问题与实现缺陷诊断台账**（D1–D22 与 I1–I40 均附精确源码文件与行号，供重构与演进现有代码时逐项避坑核销）。
> **唯一实施依据**：所有目标架构、接口契约与工作包划分一律以 **[v2-requirements.md](v2-requirements.md)** 为准；本文早期的过渡方案推导草稿已直接删除，避免两套设计并存干扰实施。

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

**定稿方案（见 v2 DEC-3、DEC-4）**：删掉 `os_unknown`、IID、QI、`CONFIG_OWNER` 和 handle 引用计数池，所有对外句柄改为带代际号的值类型。会话并发度按外设族语义区分：点对点外设（UART）单会话独占；共享主控总线（SPI/I2C）支持多从机并发会话与事务级互斥仲裁。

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
- **定稿方案（见 v2 DEC-2、DEC-16、6.5）**：删除 `typed_engine`、`typed_dispatch` 两个后台线程，删除重型 `os_request` 和 16KB `os_subscription` 事件环；常规读写采用同步阻塞 + `deadline` + 跨任务 `abort`（串口接收通过 `os_uart_read` 直接拷入用户的 `uint8_t *buf`）；同时提供零后台线程、零 `void*` 的侵入式轻量底层事件回调 `os_*_listener`（供任务发信号量或 `/dev/console` 唤醒使用）。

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
- **定稿方案（见 v2 DEC-7、DEC-8、DEC-15）**：删除 `ConfigName` 分支以及会话/请求配额字段；一份固件由单一主板文件 `board.cs` 定义（设备级参数随 DTB 下发，显式设备自动推导驱动 + `Firmware.AlsoSupport` 预留驱动），内核软件配置归 CSConfig。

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

### D16. BranchBinder 的语法树改写机制评估（已决定保留）

- [BranchBinder.cs](../../../tools/CSConfig/AuthorCompiler/BranchBinder.cs) 会把作者写的 `if (cond) { this.Config(...) }` 改写成动态子作用域 `AuthorBranches.If(scope, () => cond, …)`。
- **定稿结论（见 v2 DEC-6、9.1）**：`if (Symbols.X.Value)` 的直观写法对维护全仓 Kconfig 同步转换及未来 CSConfig 独立开源体验友好，且不阻碍本次重构主线，**决定完整保留 `BranchBinder` 与现有 `CSConfig.cs` 写法**，不作推倒重写。

### D17. 双轨工作区与无法使用的路径

- 工作区格式 FormatVersion 1（`configure-workspace`，不注册项目）和 FormatVersion 2（`configure-selected`，注册项目，有 DefinitionId）并存；`sync-build` 里还有“包位置被移动后的重定位校验”分支。这和“禁止双轨”的铁律冲突。
- **ExternalDtb 模式实际做不出固件**：
  - 这个模式不生成 `product_profile.h` 和 `platform_description.c`，但内核构建要求这两个文件存在；
  - `sync-build` 对 armv7-m 直接拒绝这个模式；
  - `EXTERNAL_DTB_LOCATION` 只做了校验，生成代码里写的是 `_ = externalLocation`，值根本没被使用；
  - `DtbWriter`、`FdtDecoder`、`BootRecordEmitter`、`decode-dtb` 都在为一个不可用的模式维护代码。
- **这是本次审阅中最重要的发现之一**：产品的第一功能是**同一份固件适配多种硬件**，而支撑这个功能的 DTB 模式恰恰是目前完成度最低的部分。C 侧没有 DTB 解析器，固件无法从 Flash 加载设备树，现在交付的 H7 固件实际上只有 BuiltIn 一种形态。
- **定稿方案（见 v2 DEC-1、DEC-13）**：只保留一种工作区格式；取消 BuiltIn，固件统一走“两段式 DTB（Stage 0 定长前置头 + 线程态 FDT 树解码）”唯一路径。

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
- **定稿方案（见 v2 DEC-11、DEC-16、6.5）**：RX 改用**循环 DMA + 半传输/传输完成/IDLE 三个中断**，由硬件剩余计数（`NDTR`）换算写位置，硬件启动后不再停止，也不依赖任何线程调度；应用层通过 `os_uart_read` 直接从环形缓冲拷入用户的 `uint8_t *buf`，废除 `chunk_slot` 与 `lease` 机制。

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
