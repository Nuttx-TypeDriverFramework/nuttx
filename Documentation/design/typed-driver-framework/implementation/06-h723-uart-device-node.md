# H723 USART1 设备优先最小节点

本节点只交付 typed Core/UART 与 ICS `STM32H723ZGT6` 板上的 USART1：同一 ARM `nuttx` 应用 ELF 中经公共 Device Open、UART Query、发送、接收事件与完整 Close/Release；编入 H723 的 PIO/IRQ/DMA 执行路径，产品静态配置明确选择每个方向的模式。公开 ABI、Session/Request/RX lease与packet语义唯一引用[Core Device/Session](../core/02-device-namespace.md)、[Request生命周期](../core/05-request-event-lifecycle.md)、[UART专业合同](../drivers/uart.md)；此处只固定首板物理接入和实施/配置边界。尚未完成的源/板证据不能据此宣称Ready。

## 选中板事实与单一 C 配置

唯一物理端口是已有 ICS Board `board.h` 的 USART1：TX=`GPIO_USART1_TX_2`=PA9/AF7，RX=`GPIO_USART1_RX_2`=PA10/AF7。旧 `typed-base` 配置记录921600 bit/s、8 data bits、无parity、1 stop bit、无RTS/CTS或RS485，USART1编入而 legacy USART1 serial/console owner关闭。此为 Board/旧配置的**初始产品选择**，不证明板外连接器或本次实际kernel clock；H723私有BSP须从RCC已选源/实际分频核可实现波特率及误差，Observe真实值。板clock gate/Pin provider与USART1 IRQ由同一选中资源闭包获得，HAL不能私自建立第二clock/pin/IRQ owner。按[BSP通用厂商库选择规则](../core/03-bsp-porting.md#1-职责与唯一接口权威)，本节点HAL_UART取本地固定版本的line/init及PIO原语；IRQ标志、使能、清除、数据及USART DMA请求等HAL中断入口不适用的操作优先使用同一厂商LL/CMSIS现成接口。`UART_InitTypeDef`、HAL handle、寄存器及AF编码不进入Core或规范C配置。**唯一SoC私有USART1 IRQ handler**处理RXNE/TXE/TC/error及nativeDMA停止/残量/回调，不调用`HAL_UART_IRQHandler`或HAL UART abort：其DMAR error分支会清请求位但不停止NuttX DMA，TOIDLE+DMAR还无条件解引用HAL `hdmarx`，不能把HAL回调当quiesce。BSP只接HAL_UART实际使用的有限源、私有conf/MSP/tick，不调用第二HAL_Init/SystemInit；目标编译/链接用函数section裁剪并核未用HAL DMA调用不入ELF，若仍缺真实符号须另行核单owner，**不加假stub**。

临时产品输入固定为 ICS Board 包内一份手写 C bundle：唯一 `os_platform_description` 静态图、UART binding/instance/boot glue、typed profile容量及原Core受控source/interface投影，Load/Boot只读这一份C，不同时加载同义DTB。该bundle不模仿Host Stage/P9 receipt。根 `nuttx_add_firmware` 增 `MANUAL_CONFIG <absolute bundle>`，与既有 `PLATFORM+PROFILE` 互斥；选中manifest只记录manual bundle路径/输入身份，Board/SoC/defconfig/toolchain仍走原唯一child。`cmake/nuttx_module_targetabi.cmake` 在manual分支**不运行TargetAbi probe、.NET Host Stage或P9**，但仍从原 `tools/PlatformConfigSchema/schema/abi.schema.json` 使用受控 `generated/typed/typed_source_projection.{h,c}` 与 `core_interface_templates.json`，调用既有 `tools/ModuleSdk/produce_source_projection.py --core-schema ... --core-interfaces ... --out-dir <child>/generated/typed` 的**core-only**路径输出 `product_source_extension.{h,c}`/`product_interface_templates.json`；不手抄 UART interface ID。`cmake/nuttx_module_native.cmake` manual分支只接受确切bundle目录的 `platform-description.c`、`platform-bsp-bindings.c`、`generated/typed/product_profile.{h,c}`，加同代受控Core投影与core-only extension各一次至原 `nuttx` target，检查必需符号/头/路径；不索取Host receipt、DTB、source-map或P6 manifest，也不伪造它们。Host分支保持原逻辑，双模式或缺文件失败。此分流仍构建**唯一** `nuttx` ELF/map，不建第二SDK/子工程。只在此入口集中列所选Core/UART/platform/providers源，SPI/W25与本节点无关的专业族不进入该ELF，不删除仓内源码或未知资产。

manual `platform-description.c` 必须定义唯一 `os_generated_platform_image` 与 `os_generated_platform_description`，其静态表含UART device、default/option bytes、资源引用、transport、路径与Boot依赖；`platform-bsp-bindings.c` 必须提供 `os_platform_binding_get`、`os_generated_platform_instances_register`、`os_generated_platform_registered_states`、`os_generated_platform_boot` 及现有Board heap precheck/apply/postcheck/occupied桥，使用同一UART compiled binding、core-only接口ROM与这份描述，不另造第二设备表或接口literal。Boot只注册所选CPU/UART provider/backend，不调用现有FMC强依赖的 `ics_h723_boot_ops.c`/FMC provider流程；Board CMake在manual UART节点排除这些源，同时保留实际必要的CPU时钟、power、critical/内存报告。`board_late_initialize` 仍经唯一 `os_generated_platform_boot`，不设第二boot coordinator。

manual `product_profile.h/c` 是此bundle唯一容量作者：为**实际链接的Core/UART/platform/provider**所有 `OS_CFG_*` 接收者给出具名上界与对应 `os_cfg_*` 只读表（至少设备、UART、Request/Session/dispatch/RX chunk/ring/packet/receipt/输出池）；未链接的专业族不造可用设备容量。每条表的count/stride与宏由目标 C `sizeof/_Alignof`静态断言和同次链接map核对，所有 option/default offset和总长由原 `os_platform` Load/validator核，因manual模式无Host P5/P7，不能声称P5预算或C/DTB等价PASS。缺宏、数组/容量不一致、ROM profile/typed slot缺失必须在目标编译/Load拒绝，不能空表骗过注册；RAM/.su/map仍须以真实目标布局单列。该bundle之外的旧Kconfig串口参数不再是第二份运行配置。

| 配置字段/单位 | 本节点值或约束 | 唯一owner/来源 |
|---|---|---|
| 芯片、Device/path | STM32H723ZGT6/ICS Board、USART1 UART/PRIMARY，一条`/dev/uart0`；DeviceId/descriptorId固定在本C图且唯一，不能由路径推物理控制器 | 已选Board/SoC身份、手写C图；BSP核实际silicon及USART1 instance。 |
| clock、pin、IRQ资源 | PA9 TX/PA10 RX AF7；实际USART1 kernel source/Hz、IRQ线与优先级须来自Board/SoC provider事实与Observe；不能因base地址存在假设时钟Ready | Board物理接线、H723私有clock/pin/IRQ provider；C图仅引用合法resource IDs/claims。 |
| `os_uart_config` | baudrate=921600 bit/s；data_bits=8；parity=NONE；stop_half_bits=2(1bit)；flow_control=NONE；rs485_mode=OFF；DE前/后ns=0；rx_idle_us=0；ABI/保留字有效，actual波特率另核 | 唯一`os_uart_default_options.initial_line`；Kconfig保留编入/legacy owner约束，旧`CONFIG_USART1_BAUD/BITS/...`不能成为第二运行配置作者。 |
| 默认 `os_uart_open_options` | `RAW_CHUNK`、delimiter NONE、packet最大字节0/池0；产品选ring256B、chunk64B，4个chunk位，满足ring≥2×chunk且整除。显式另选`DELIMITED_PACKET`时只支持CR/LF/CRLF、所选max≤64B、packet池2；冻结manual容量 `OS_CFG_UART_METADATA_RECEIPTS_TOTAL=8` 覆盖2 packet×4 receiver，先关闭旧独占Session再Open | 同一C default与typed profile容量；`uart/packet.c`唯一组包，Shell本ELF不选择/不解析物理UART模式。 |
| TX/RX传输方式 | 首ELF两方向**显式IRQ**；PIO/IRQ/DMA backend路径均编入，但每方向仅按其C transport policy选定的mode/path执行。当前通用RX在PIO/单channelDMA每轮只交一个free chunk，IRQ可多slot；无可用槽按原语义停/丢，不伪报未交槽quiesce。不存在真实能力/内存/通道/缓存方案则Unsupported/资源错误，不改走另一模式 | 同一C policy；UART framework `transport.c`/`tx.c`按mode分支，BSP仅报告并执行所选 H723 路线。 |
| DMA与内存 | 仅USART1 DMA12 RX、TX两真实route；补DMA bus master、AXI/SRAM可达视图、route/channel provider及目标内存/池账。冻结manual `OS_CFG_MEMORY_MAPPINGS=5`、`OS_CFG_MEMORY_HOOKS=1`、产品宏 `OS_CFG_UART_RX_ALIGNMENT=32`（值来自H723 BSP cacheline事实；Core未定义时保守1），ring256B/chunk64B/offset经静态断言不共cacheline。当前policy `allowBounce=0`、bounce pool0只选direct AXI，不宣称bounce已启用；保留原框架bounce能力。DTCM不因CPU可见而推为DMA可达；clean/invalidate及实际RX chunk独占由现有typed mapping与H723 cache hook核 | H723 BSP report/目标编译事实，框架DMA mapping唯一owner；NuttX `stm32_dma.c/h`是DMA1/2/DMAMUX唯一channel owner，**不调用HAL_DMA Init/Start/Abort**。 |
| runtime实际状态 | Session、Request、RX lease、callback/context、configured epoch及实际RX/TX前缀由运行报告决定；不是持久配置 | Core/UART与HAL_UART+NuttX DMA的私有adapter。 |

## 执行与所有权

设备注册通过同一 compiled UART binding/default/profile及 `os_uart_backend_register`；Boot取得资源并由实际 `describe/configure/Observe` 后发布READY。现有 ICS defconfig 已指定 `CONFIG_INIT_ENTRYPOINT="ics_app_main"`；NuttX `nx_bringup` 先执行 `board_late_initialize()`，再spawn该 init 入口。**集成owner提供并编入唯一 `int ics_app_main(int argc,char *argv[])`** 作为本节点应用源，Board late init仍只调用 `os_generated_platform_boot`，不另起重复任务。`ics_app_main` 按真实C签名初始化 `os_device_open_options{abi,flags=0,deadline}` 和 `os_unknown *unknown`，调用 `os_device_open("/dev/uart0",&options,&unknown)`；先以 `os_unknown_query_interface(unknown,&OS_INTERFACE_UART,1,0,&os_interface_ref*)` 核同一interface并立即 `os_interface_ref_release`，再用现有 `os_unknown_query_uart(unknown,&os_uart_session*)` 取得**typed view**，绝不把 `os_interface_ref*` 强转成UART Session。此后 `os_uart_subscribe`（RX/ERROR/STATE事件）→ 发送一次固定banner并核 `os_uart_progress` → 有界 `os_uart_receive` 循环取得RAW lease/`os_uart_rx_get_view`/按已收有效bytes回显/`os_uart_release_rx`。事件callback只复制小metadata/唤醒，绝不在dispatcher同步Wait或持lease等待；timeout、stop或错误走同一关闭路径：停止新操作、Cancel已接纳Request、Drain与WaitCallbacks/Release、关闭/释放Subscription，用 `os_device_close(unknown,deadline)` 关闭同一个Session，成功后依次 `os_uart_release(uart)`、`os_unknown_release(unknown)`；Close超时保留全部引用交worker重试，不释放未静止上下文。这样ELF含一个从真实NuttX init可达的API消费者，不只链接符号；无串口输入时超时也可收口。普通GenericOpen使用已验证默认line，不能夺配置权；显式owner才能Configure。TX成功须最后bit已出、UART TC及需要时DE归还；DMA TC或HAL_OK都不足以Terminal。RX backend只交有序字节、静止槽与错误；RAW_CHUNK交有效lease，DELIMITED_PACKET由现有framework assembler等待完整terminator、Shell仅可在服务层消费完整packet。取消/Close超时保留硬件访问、buffer、callback和parent资源引用，直到真实quiesce/归还；不因HAL abort返回即释放。本节点不启用Shell/TTY/termios，也不改变基础scheduler、file/socket合同。

HAL_UART只负责line/init及PIO原语；唯一typed USART1 adapter拥有USART1 IRQ并直接处理IRQ与DMA相关USART状态，DMA传输用已有NuttX `stm32_dmachannel/dmasetup/dmastart/dmastop/dmaresidual` 与typed prepared mapping，不调用HAL_DMA Init/Start/Abort取得相同stream/IRQ。DMA completion之后仍由USART1 TC、RX槽静止与已知prefix/错误报告结算；Cache hook读取实际MPU/cache mode和32B cacheline。SPI/W25与旧USART1 serial不能并占USART1/DMAMUX/Pin/clock。

### DMA_ROUTE 沿原资源组的唯一接线

现 `resource_graph.c:os_dma_resource_group_get_channel` 恒返回Unsupported，`os_dma_resource_lease_get_channel` 仅有公开声明；仅补BSP路径而不补此处会让UART DMA永远不能接纳。**集成owner在现有resource graph/provider中**登记一种芯片中立DMA_ROUTE provider，ABI从同一core schema生成到 `include/nuttx/typed/backend/dma-route.h`，最小形状为：

```c
typedef struct os_dma_route_backend_ops {
  os_abi_header abi;
  os_result (*reserve)(void *context, const os_dma_route_options *selected,
                       uint32_t constraint_index, os_epoch epoch,
                       os_dma_channel_info *out_info, void **out_token);
  os_result (*observe_idle)(void *context, void *token, bool *out_idle);
  os_result (*release)(void *context, void *token);
} os_dma_route_backend_ops;
os_result os_dma_route_provider_register(os_resource_id channel_group,
    const os_dma_route_backend_ops *ops, void *context);
```

`reserve`仅成功时交付一个属于该group的opaque token与完整channel info；`observe_idle`只读实际静止，`release`仅在idle后归还物理channel。provider按同一snapshot的binding6 `os_dma_route_options`、transport path及claim.constraint_index核group/path/master/route/方向、允许channel ID列表和reservation约束；BSP用唯一NuttX `stm32_dmachannel`取得空闲stream、`stm32_dmafree`归还，TX/RX并存不得抢同一channel。Core仍由原 `os_resource_group_acquire`/`stage_entity_attach`/`os_typed_provider_stage_acquire` 和 ledger保存每个group的唯一token/selected info，不加第二DMA manager或BSP旁路；`os_resource_lease_acquire`是同一group的单claim包装。

本批另须补 `drivers/typed/config/config_snapshot.c:os_typed_transport_get` 的**同一已选策略**接线：DMA时用policy的真实 `path_id` 取当代report path及snapshot binding6 route，核path/group/master/route/方向相同；本H723 USART1 RX、TX各只发布一个有界合法channel的route，故仅这两route返回`constraint_index=0`并交原group claim。其它path、多个channel选择或无同代route明确Unsupported/ConfigConflict，不按0猜channel、不自动改IRQ/PIO。此函数不分配物理channel；真正选择只在上述resource group/provider一次完成。

`os_dma_resource_group_get_channel(group,channel_group,&out)` 与 `os_dma_resource_lease_get_channel(lease,&out)` **只读已获得的lease**，不重新分配：核group/lease仍活、group ID、epoch和caller初始化的out ABI，成功复制完整 `os_dma_channel_info{abi,epoch,channel_group,channel_id,master_id,path_id,route_id,reservation_id}`。UART `transport.c`/`tx.c`随后逐项对拍epoch/path/master/route；不能仅返回channel_id或伪造通道。adapter可私有映射逻辑channel_id到 `DMA_HANDLE`，公共ABI不存指针。Cancel/Close先停USART DMA请求与真实channel；BSP在现有 `stm32_dma.c/h` 为**已取得的同一DMA_HANDLE**提供只读 `stm32_dma_is_idle`，实际读stream EN为0才是硬件静止证据之一，`stm32_dmastop`清EN请求本身不够。provider `observe_idle` 还须同代callback退出、UART RX slot/TX marker不再被访问并核已知残量；然后完成并释放mapping及callback，最后走原 `os_resource_group_release`反序归还channel。任一静止条件失败/timeout保留group/token/frame与buffer，不让另一TX/RX取得同一物理channel。当前首ELF选择IRQ只决定默认使用路径，**不**为DMA_ROUTE空桩豁免此本批实现和目标编译验证。

## 实施文件界面与验收

**物理BSP owner**独占SoC `native/chip/typed/stm32_uart_typed.c`、现有 `native/chip/stm32_dma.{c,h}` 的只读idle接点、SoC native/chip CMake、必要HAL_UART私有接线、ICS `native/board/src/ics_h723_report.c`及`native/include/ics_h723_report_shape.h`、`board.h`物理定义与新provider/adapter私有源/头；只交付注册/能力/报告函数，不修改Core/UART或产品bundle。**集成owner**独占`nuttx/drivers/typed/{core,uart,platform}`及`drivers/typed/config/config_snapshot.c:os_typed_transport_get`的定点接线、typed源列表、Board `ics_h723_typed_startup.c`/`ics_h723_boot_providers.c` bringup、defconfig、根/板 CMake和手写bundle/最小应用；不修改BSP report/SoC adapter。必须由私有头连接两个owner，禁止并写Board bringup/report同一文件。

现有 ICS `typed-base.ld` 把FLASH起点设`0x08001000`并保留前4KiB，`.vectors`位于该应用区，NuttX启动后设置VTOR指向`_vectors`。本节点**保留**此链接与保留区，交付可由调试器或匹配bootloader跳转执行的 ARM 应用ELF；无本仓可验证的ICS bootloader交接证据，不宣称上电独立启动，不改写`0x08000000..0x08000fff`。最终集中门仅一次构建原 child `nuttx` ELF/map：核ELF entry/vector、唯一HAL_UART与stm32_dma owner、Core/UART/public符号、手写图/默认/profile身份、目标ABI与map/RAM/stack资源账；无legacy第二USART1 owner。PIO/IRQ/DMA与RAW/DELIMITED的定点软件验证分开报告；本次ELF静态编译/链接不证明真板波形、DMA可达的实际运行、bootloader跳转或业务通信，板验收需另一次同板同日志证据。
