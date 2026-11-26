# QSPI/OSPI 串行内存控制器详细设计

Contract version：1.0。状态：产品设计候选，尚未批准实施。

公共 [C ABI](../core/01-c-api-contract.md)、Request 与 memory-report 契约为依赖；[设备树](../platform/02-device-tree-dynamic-config.md) 负责实例与动态切换。QSPI/OSPI 是独立强类型家族，不复用 UART 或普通 SPI session。

## Host具名endpoint到本专业的映射

公共Host签名及resource选择唯一归[Host §2/§4/§9.2](../tooling/01-host-platform-config-compiler.md)，本页只拥有专业输入/运行算法/能力与生命周期，不复制公共C#类型或root登记表。以下是全资源覆盖边界，不表示全部芯片/器件已支持；实际instance没有的资源不虚构：

Named controller/part/window Enable with owner QspiOptions/templates.

C/R/P/V/S/I/D/M+B CS/part/dummy/clock/window/XIP constraints.

Source/rate/DDR timing/transfer/window legality, XIP live code/stack barrier and actual cache; mapped pointers/runtime leases never serialized.

Board只编写实际PCB/部件/source/线路与允许profile，产品Enable只记录该专业的合法业务选项，enabled集合才展开并合并完整共享闭包。配置字段分immutable fact、Board/package选择、product/runtime专业选项；变更phase由原owner规定。已批准ROOT/NESTED/NONE/runtime-only分类仍以[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)及本页默认recipe为准，不因Host endpoint存在创造新root或假adapter。Load纯验证；activation按实际reset/power/clock/pins/IRQ/DMA顺序prepare/apply/Observe，IRQ仅backend准备好后unmask。运行/重配/stop仍遵本页及core的实际quiesce、失败保留与反序释放，不允许HAL_OK代替Ready。

## 默认profile与GenericOpen初始化

分类与canonical投影见[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)，本页拥有专业验证及初始化recipe。本接口 profile按该唯一分类投影，不从当前schema遗漏推断支持范围。

校验1258及template/window，初始化归原平台事务；Open不发送command、不自动建立mapped lease。

安装配置与执行运行操作分开；Query不重复初始化。全部必需默认/连接/transport/资源和配额须发布前验证完毕，不能以全零options试开，或在缺容量时静默补值。

## 1. 模型与责任

一个 controller owner 协调 indirect command、Flash/PSRAM target、memory-mapped 与 XIP。同一个硬件不能建立彼此不知道的 SPI 与 mapped 控制器。应用存储访问用 MTD，RAM用 memory domain；低层专业 command 只交给受控 flash/PSRAM协议 owner，用于读状态/ID、program/erase 命令序列，不允许第三方绕过 MTD 锁和 mapped lease。

QSPI 表示 1/2/4 线协议能力，OSPI 可有 8 线及 DTR/DQS；每 phase 显式声明，不能一个全局 mode 推断所有 phase。框架处理 memory/请求/计划，backend 执行真实控制器、busy/idle、FIFO、DMA 和 abort。

## 2. C 专业事务类型与 API

声明权威为拟实施 `include/nuttx/typed/qspi.h`，调用方使用 `<nuttx/typed/qspi.h>`；memory view公共类型的声明权威为 `include/nuttx/typed/memory.h`。本轮只冻结文案路径，不创建header代码。

```c
typedef struct os_qspi_session os_qspi_session;
typedef struct os_memory_view os_memory_view;
#define OS_QSPI_PHASE_NONE UINT32_C(0)
#define OS_QSPI_SDR UINT32_C(1)
#define OS_QSPI_DTR UINT32_C(2)
#define OS_QSPI_DATA_NONE UINT32_C(0)
#define OS_QSPI_DATA_TX UINT32_C(1)
#define OS_QSPI_DATA_RX UINT32_C(2)
typedef struct {
  uint32_t width; /* 0 absent, 1/2/4/8 wires */
  uint32_t rate;  /* SDR/DTR */
  uint32_t bit_count;
  uint64_t value;
} os_qspi_value_phase;
typedef struct {
  os_abi_header abi;
  os_qspi_value_phase instruction, address, alternate;
  uint32_t dummy_cycles, data_width, data_rate, direction;
  uint32_t dqs_enabled, chip_select, cs_high_ns;
  const uint8_t *tx_data;
  uint8_t *rx_data;
  uint32_t length;
} os_qspi_command;
typedef struct {
  os_completion_header completion;
  uint32_t transferred_bytes, protocol_phase;
} os_qspi_result;
typedef struct {
  os_abi_header abi;
  uint32_t width_mask, rate_mask;
  uint32_t instruction_bits_mask, address_bits_mask, alternate_bits_mask;
  uint32_t maximum_dummy_cycles, maximum_transfer_bytes;
  uint32_t supports_dqs, supports_mapping, supports_dma;
  uint32_t execution_mask; /* bit0 PIO, bit1 IRQ, bit2 DMA */
  uint32_t dma_command_only_irq; /* 0/1: DMA mode command-only completion */
  uint64_t maximum_clock_hz;
} os_qspi_caps;
typedef void (*os_qspi_completion)(void *context, os_request_id request_id,
                                  const os_qspi_result *result);
os_result os_qspi_open(const char *path, os_qspi_session **out);
os_result os_qspi_get_caps(os_qspi_session *qspi, os_qspi_caps *out);
os_result os_qspi_execute(os_qspi_session *qspi,
                          const os_qspi_command *command, os_deadline deadline,
                          os_qspi_result *out);
os_result os_qspi_submit(os_qspi_session *qspi, const os_qspi_command *command,
                         const os_submit_options *options,
                         os_qspi_completion completion, void *context,
                         os_request **out);
os_result os_qspi_request_get_result(os_request *request, os_qspi_result *out);
os_result os_qspi_close(os_qspi_session *qspi, os_deadline deadline);
os_result os_qspi_release(os_qspi_session *qspi);
```

path 指向 controller target alias，便利open固定以公共CONFIG_OWNER申请协议owner独占Session，复用core02 factory而不另行授权；GenericOpen(flags=0)→Query只有查询权，Execute/Submit检查协议owner且无权PermissionDenied，AcquireMapped仍按§3取得既有窗口观察lease，不授予映射修改权；与现役 MTD owner 冲突 Busy。协议 service 通过同一 session 执行内部命令。command 元数据在 Submit 接纳时复制，TX/RX buffer 为借用直到 terminal；callback context 到 WaitCallbacks/Close 成功才归还。成功接纳唯一 terminal/callback，拒绝零 callback。Execute 所有返回均已归还 buffer，Timeout 可以超过 deadline 等 quiesce；Wait timeout 不代表硬件已停。callback 内只允许非阻塞 Submit/Get，禁止同步 Execute/Close。

phase width=0 必须 bit_count/value=0；非零 phase bit_count 不超过64且 value 可表示。TX 仅 tx_data 有效，RX 仅 rx_data，NONE length=0 两指针 NULL。数据宽/rate/DQS/phase bits 必须符合 caps及 target binding；不隐式 pad opcode 或偷偷更改 dummy。长度超限仅 flash协议允许时由专业上层拆命令，框架不能任意分段改变 CS、address increment 和 program page 边界。完成 bytes 是实际数据 phase 有效前缀，phase 1 instruction、2 address、3 alternate、4 dummy、5 data；不宣称 Flash 已持久化。program/erase 后介质 busy 轮询与 sync 持久化由 MTD 层定义。

## 3. Mapped view 与 backing 所有权

```c
typedef struct {
  os_abi_header abi;
  os_qspi_command read_template; /* no data pointers, length=0 */
  os_qspi_command write_template; /* NONE when unsupported */
  uint64_t target_offset, length;
  uint32_t access; /* memory READ/WRITE/EXECUTE */
  uint32_t timeout_counter_cycles;
} os_mapped_memory_options;
typedef struct {
  os_abi_header abi;
  os_backing_id backing_id;
  os_memory_view_id cpu_view_id;
  uint64_t cpu_address, length, report_epoch;
  uint32_t access;
} os_memory_view_info;
os_result os_qspi_acquire_mapped(os_qspi_session *qspi,
                               uint32_t window_id,
                               os_memory_view **out);
os_result os_memory_view_get_info(os_memory_view *view,
                                  os_memory_view_info *out);
os_result os_memory_view_release(os_memory_view *view);
```

acquire_mapped 只获取当前DT已配置、已封存report的window_id对应owned lease，不改变硬件、不发布epoch。不存在窗口 OS_NOT_FOUND，窗口未就绪 OS_UNAVAILABLE，重配门禁/冲突 OS_BUSY；同一窗口可追加lease。首次建立、修改及注销窗口只能由启动/唯一platform switch调用backend map/unmap、核对实际映射/MPU/cache，并随registry/graph/report一起原子发布。应用需要新窗口先提交DT候选并等待切换成功，再Acquire。映射 READ/WRITE/EXECUTE能力来自真实 target/controller/CPU，WRITE不是普通 Flash可写承诺；mapped Flash 默认只读，program/erase走 MTD owner。DMA 可达必须由报告 master edge 证明，不能因为 CPU可读就推断 DMA 可读。

GetInfo 地址仅在 lease 保留期间使用；Release 归还这个 lease，不自动注销系统 code/XIP/heap 使用。Release 在硬件仍借用此 view 时 Busy；应用归还后不得继续访问。Close 停止新请求并等待所有应用 view leases归还；Timeout 保留 session。系统持久 mapped placement 是 provider所有权，不由最后一个观察 session决定关闭。mapped模板包含 pointer字段的本地 command只用于内存 API，设备树/wire模板生成对应 scalar记录，不 memcpy该结构。

## 4. 设备树与实际报告

controller字段：status、clock source/desired hz、pins、reset/power、IRQ、TX/RX DMA routing、controller kind；target字段：chip-select、capacity/address-width、SDR/DTR/DQS、opcode/phase widths/dummy cycles、CS setup/hold/high、page/erase geometry、startup reset/ready sequence、mapped window、CPU MPU/cache期望、XIP/allocator placement及reservations。wire/canonical scalar command模板使用相同 phase字段但无data指针，引用通过root offset/count；parser 与生成 C聚合对拍。

BSP报告实际controller clock、calibration/delay-block就绪、窗口/targetready、CPU cache属性、各 master可达 views和backing。DTS desired与actual独立；unsupported协议拒绝，不能猜某料号开机命令。外部PSRAM状态与FMC RAM一致：未 Ready/ReportPublished 不可进 allocator/pool。串行Flash mapped区域不是 RAM。

## 5. 后端契约

```c
typedef struct {
  os_abi_header abi;
  os_result (*describe)(void *context, os_device_id device, os_qspi_caps *out);
  os_result (*configure)(void *context, os_device_id device, uint64_t actual_clock_hz);
  os_result (*start)(void *context, os_device_id device, os_request_id marker,
                     os_epoch report_epoch, uint32_t execution,
                     const os_qspi_command *command,
                     const os_dma_mapping_info *mapping,
                     const os_dma_channel_info *channel);
  os_result (*request_stop)(void *context, os_device_id device, os_request_id marker);
  os_result (*map)(void *context, os_device_id device,
                   const os_mapped_memory_options *options);
  os_result (*unmap)(void *context, os_device_id device);
  os_result (*get_actual_mapping)(void *context, os_device_id device,
                                 os_memory_view_info *out);
} os_qspi_backend_ops;
os_result os_qspi_backend_register(os_descriptor_id controller,
                                   const os_qspi_backend_ops *ops, void *context);
typedef struct {
  os_abi_header abi;
  os_request_id marker;
  os_epoch report_epoch;
  os_result status;
  uint32_t protocol_phase;
  uint32_t valid_tx_bytes, valid_rx_bytes;
  uint32_t tx_prefix_valid, rx_prefix_valid;
  uint32_t hardware_quiesced, wire_complete;
  uint64_t wire_complete_ns;
} os_qspi_backend_progress;
os_result os_qspi_backend_report_progress(os_descriptor_id controller,
                                          const os_qspi_backend_progress *progress);
```

execution只接收OS_QSPI_EXEC_PIO=0、OS_QSPI_EXEC_IRQ=1、OS_QSPI_EXEC_DMA=2。framework从已验证platform02策略显式转换：OS_TRANSPORT_MODE_PIO(1)→0、IRQ(2)→1、DMA(3)→2；epoch不是mode，不能用mapping是否NULL猜PIO/IRQ。execution与command/epoch在Start前冻结，后端不得自主换方式；应用os_qspi_command/API不增加mode参数。

execution=PIO/IRQ时mapping/channel必须均NULL，payload使用command的CPU buffer；PIO由普通worker轮询推进，IRQ由中断完成推进，start均非阻塞，不在ISR/dispatcher等待。execution=DMA且command.length>0时mapping/channel必须均非NULL且方向与有效payload匹配，channel从os_dma_resource_group_get_channel查询既有资源lease，channel.master_id/path_id/epoch必须与mapping一致；BSP不得重新选择channel/route。execution=DMA且为合法无payload命令（direction=NONE、length=0、TX/RX指针NULL）仍传DMA，不构造零长度mapping、不租无用途channel，两参数均NULL；lower只启动命令/地址/dummy等控制阶段，按该DMA binding已声明支持的controller命令完成IRQ报告wire_complete/quiesced，不等待不存在的DMA TC。这是DMA模式内的无数据控制阶段，不是将payload改为PIO/IRQ。backend若没有此command-only完成能力，则启动前Unsupported且零硬件副作用，不自行换worker轮询模式。PIO/IRQ的无payload命令也保留各自execution，按相同轮询/中断完成规则处理。mode未知、mapping/channel配对或长度/方向组合矛盾为InvalidArgument，实际能力不支持为Unsupported；所有检查在启动前完成。目标compiled能力与os_qspi_caps.execution_mask使用相同bits0..2，其余bit为0；supports_dma须与bit2一致。dma_command_only_irq为0/1，只有DMA bit存在时可为1。Host/Load验证，runtime describe再次核对；不能仅凭supports_dma推断command-only完成能力。

Request持有owned command/mapping_info/channel_info记录及对应group lease直到真实quiesce，不能借用启动调用栈的临时info。start只消费框架保留的规范计划，不能拿用户裸buffer自行malloc/bounce。HAL start OK不是完成；IRQ上报 marker、phase、实际bytes及idle，经核心 backend报告通道，OS quiesce/cache/copy后发布terminal。request_stop只发意图，abort返回不证明 mapped prefetch、FIFO、DMA/IRQ均停止。取消过程同核心请求契约，不用本模块另造结果token。

## 6. XIP、重配和失败边界

indirect和mapped切换必须经同一owner。活动 mapped reader/DMA lease拒绝冲突命令；活动XIP/heap/code/stack不能仅停驱动解决。没有能在内部RAM/内部Flash执行并协调栈、vector、IRQ、其它CPU/cache/prefetch的architecture safe hook时，运行期关闭、换clock/dummy、unmap/program被执行Flash均 Unsupported/Busy。第一版不自动搬迁代码或对象。

有安全hook时，平台事务先关闭依赖闭包的新访问、停master/回收leases、执行内部critical路径、停mapping、变更/重校准、恢复实际窗口、cache/I-cache维护及ordering、采集actual report、发布epoch。Flash写入后mapped数据/I-cache失效必须按实际读/执行范围维护。失败则受控恢复；无法确认原映射或内容有效时domain Unavailable，不能恢复旧地址可信标记。MTD活动文件系统还需flush/unmount或冻结，普通文件FD接口保持但I/O可报告真实Unavailable。

## 7. 容量、错误与验收

profile声明target/session/request/mapped lease上限、command最大数据长度、DMA pool与报告窗口表容量；command元数据固定大小、payload走内存池，不在任务栈放大数组。未启用mapped/DTR/OSPI模块链接裁剪。InvalidArgument为非法phase组合，Unsupported为真实能力缺失，Busy为owner/lease冲突，NoMemory为有限资源不足，Timeout/OS_IO_ERROR保留专业进度；接口结构及code精确定义依common。

验收：同command在PIO/IRQ两次配置下Start收到不同execution，模式改动随platform switch新epoch生效；DMA有效payload必须合法map/channel，无payload保留DMA且不造零长度DMA、命令完成IRQ不支持则无副作用拒绝；不同phase线宽/SDR/DTR/dummy编码；command无数据不DMA；合法direct/bounce与有效前缀；CS/page边界不被拆坏；stop不idle时buffer保留；MTD与raw owner互斥；mappedview同backing/alias/cache/epoch；DMA可达不推测；PSRAM未ready不入池；XIP无hook运行重配拒绝；有hook数据/执行安全与I-cache维护；Close持有view Timeout且可继续归还；失败恢复状态真实。Host契约测试与H7时序/校准/XIP板测分别验收。


## 8. 公共 ABI 对齐与领域编码

所有含 abi 的输入/输出由调用者初始化 os_abi_header 容量/版本，版本验证依 common；输出不足 OS_VERSION_MISMATCH，不写部分结构。os_qspi_result 以 os_completion_header 开头，固定40字节；request_get_result 只接收本家族请求，未完成 OS_PENDING、错误家族 OS_TYPE_MISMATCH，成功交付冻结终态及 bytes/phase；方法 OK 不代表 completion.result 成功。Execute 返回操作结果并填专业有效进度，任何返回都安全归还 buffer。专业 operation 固定 (OS_DOMAIN_MEMORY<<16)|0x0201，名称 OS_MEMORY_OP_QSPI_COMMAND。DMA mapping 内部 token 不注册这个 operation。

MEMORY detail 范围：本模块 0x0201 PHASE_UNSUPPORTED、0x0202 COMMAND_CONFLICT、0x0203 MAPPING_ACTIVE、0x0204 XIP_ACTIVE、0x0205 CALIBRATION_FAILED、0x0206 TARGET_BUSY、0x0207 PARTIAL_DATA；FMC 使用 0x0100 段，内存/DMA 服务使用 0x0001 段。描述的是稳定领域原因，硬件原始寄存器只进诊断。Submit COPY_TX只支持纯TX，成功前复制完整源至框架池，成功时源归还；NONE/RX COPY_TX返回 OS_INVALID_ARGUMENT。Borrow即使内部bounce仍保留到terminal。

首版profile字段 max_qspi_controllers/max_targets/max_sessions/max_requests/max_mapped_leases/max_command_bytes，硬上限16/64/128/1024/256/UINT32_MAX；产品必须给出实际有界容量和payload pool预算，不能默认按硬上限分配。phase width_mask位0/1/2/3代表1/2/4/8线；rate_mask位0/1代表SDR/DTR；*_bits_mask位0/1/2/3代表8/16/24/32 bit（其他长度首版不支持）。opcode phase可缺省；address/alternate只允许declared bits；value_phase的64位value是统一载体并不授权64位传输。

backend start 的command由框架重写为prepared硬件计划：DMA时data指针为NULL、bus地址只在mapping；PIO/IRQ时指针为已验证且持有的CPU范围（bounce则指向框架pool），不把未经prepare的应用command直接交后端。这些计划直到quiesce保持有效；后端不得自行改变route或保留到terminal后。mapped实际report不由get_actual_mapping直接发布，OS须归一化整个snapshot再发布。


## 9. 唯一平台事务与安全执行 SDK

硬件mapping建立/变更/退出仅由启动或platform switch coordinator调用backend map/unmap；用户os_qspi_acquire_mapped不进入这些方法。安全执行依[厂商接入SDK](../core/03-bsp-porting.md)的os_arch_critical_register/os_arch_critical_preflight/os_arch_critical_execute与os_arch_critical_plan；QSPI old/new窗口参数为本页os_mapped_memory_options，由coordinator保持immutable到critical返回，安全hook不能自行发布report。该SDK负责内部code/stack/vector、核间rendezvous、IRQ和计时屏障；XIP访问不能被普通Close推断停止。唯一coordinator核对实际状态、归一化report，随registry/graph同一次epoch提交，失败走同一rollback。无hook运行mapped变更Unsupported，Acquire不改硬件故不需要hook。

## 10. QSPI binding scalar option schema

以下是设备树default option_bytes承载的唯一具名记录，不含函数或data指针；DTS与DTB loader按同一字段生成。os_qspi_value_phase复用本页唯一scalar phase记录。

```c
typedef struct {
  os_qspi_value_phase instruction, address, alternate;
  uint32_t dummy_cycles, data_width, data_rate, direction;
  uint32_t dqs_enabled, chip_select, cs_high_ns;
} os_qspi_command_template;
typedef struct {
  uint32_t window_id, read_template_index, write_template_index;
  uint32_t write_template_present;
  os_backing_id backing_id;
  uint32_t access, timeout_counter_cycles;
  uint64_t target_offset, length, cpu_window_base;
} os_qspi_window_desc;
typedef struct {
  os_abi_header abi;
  uint32_t total_bytes, binding_version;
  uint64_t desired_clock_hz, target_capacity_bytes;
  uint32_t chip_select, address_bits, page_bytes, erase_bytes;
  uint32_t templates_offset, templates_count;
  uint32_t windows_offset, windows_count;
  uint32_t init_templates_offset, init_templates_count;
} os_qspi_options;
```

templates/windows offset相对本option aggregate首字节，count为对应具名记录数；空表=0/0，非空完整对齐且不重叠。init_templates是templates的uint32零基index列表，按序启动无数据命令；必须匹配受支持target binding的初始化语义，不提供任意寄存器脚本。read_template_index/write_template_index只能落本templates，write_template_present=0时writeindex=0而非悬空引用。window_id非零且在controller唯一；write/read方向与access检查，length/offset不超capacity，cpu_window_base必须匹配真实窗口。os_mapped_memory_options由这些已校验模板物化，data pointers=NULL/length=0；mapped窗口backing与actual report一一核对，不把option声明当实际ready。

profile需max_templates/max_windows/max_init_commands硬上限256/64/256，并分配实际有界option工作区。default_index引用本option，由binding/version accessor返回const os_qspi_options；实际clock/capacity/校准状态来自BSP报告，不覆盖desired字段。QSPI模板物化及selectedchannelinfo均是Request/provider内部owned固定记录，直到quiesce有效。

## 11. 后端注册、IRQ报告入口与静止证据

os_qspi_backend_register的controller为core02显式descriptor→Device映射所定义的os_descriptor_id，必须匹配QSPI/OSPI controller家族，不能DeviceID截断转换。describe/configure/start/request_stop必需；map/unmap/get_actual_mapping仅supports_mapping=1时成组必需，否则NULL且映射Unsupported。ops ABI和compiled binding必须兼容，context为单控制器厂商私有状态，由框架调用时传入，不成为默认配置/所有权图。ops/context/代码永久有效，注册只启动或完全quiesced且无相关引用的受控事务阶段，重复OS_CONFIG_CONFLICT、活动替换OS_BUSY；无unregister，避免尚被mapped/XIP引用的表被释放。注册查找失败/错家族/ABI错/缺方法分别OS_NOT_FOUND/OS_TYPE_MISMATCH/OS_VERSION_MISMATCH/OS_INVALID_ARGUMENT；不改变硬件或发布epoch。

report_progress是唯一typed硬件事实入口，IRQ安全且不等待、不malloc、无应用callback。接受Request时预留每marker报告slot，采用该slot累积实际phase/进度及终结标志，不进入可丢RX/event队列；一次请求占用slot直到terminal与后端引用停止。marker为start同一Request ID，report_epoch等于start epoch；报告controller/marker/epoch必须全匹配，不存在或已复用marker返回OS_NOT_FOUND/OS_UNAVAILABLE并记录诊断，不能指派给当前last-request。status为硬件事实OS_OK/OS_PENDING/OS_IO_ERROR，停止原因由核心取消/timeout状态决定，不让BSP直接派发terminal。

protocol_phase编码同专业结果；TX/RX仅各自方向有进度，未用方向count/valid=0。prefix_valid=1表示对应count为已传输连续前缀，count不能超过command.length；失败进度未知valid=0，框架不copy未知RX。wire_complete=1证明command数据/CS结束满足协议，不等于Flash program/erase介质已ready；wire_complete_ns仅真实可测时非零。hardware_quiesced=1证明controller/FIFO、DMA、IRQ、descriptor均不再访问prepared buffers/info，停止/abort返回不替代它。框架得到完整停止证据后做cache/copy并结算唯一terminal；只wire_complete无quiesced仍保留全部borrow和channel lease。request_stop后持续用同marker报告直至quiesce，后台引用停止后才能归还owned info；成功/error重复报告只合并事实，不重复callback。非OK start只在完全无硬件副作用且无后台引用时可立即拒绝，已接纳公共请求仍唯一失败terminal。

报告方法失败时保留实际Request/映射引用，不因诊断错误自动释放；无法合法关联的硬件访问走受控controller隔离/停止，不把错误计数写进另一个请求。必须验收不同marker并发/复用、错误epoch、start拒绝、abort后未idle、RX未知prefix、wirecomplete早于quiesce，以及每请求terminal恰好一次。

descriptor验证调用[namespace唯一映射](../core/02-device-namespace.md)的os_registry_descriptor_acquire / os_registry_descriptor_get_info / os_registry_descriptor_release；registration gate给出当前expected epoch/family/binding/role，所有期望值都核对，不能只比descriptor整数。binding引用由compiled adapter保留其所需寿命，资源lease仍独立。当前FMC/QSPI是固件编译静态controller port注册，不支持运行装卸backend机器代码；DT启停/重配不撤销compiled注册或释放永久context。失败候选保留受控注册/故障记录直至正常资源恢复或产品冷启动，不能用dynamic Discard强撤后台引用。

可执行mapped/XIP发布需由映射服务按platform01 §3先完成D-cache数据同步，再对全部取指核完成架构I-cache/指令屏障，才允许执行；普通QSPI数据DMA只走D-cache规则。关闭/改映射还须既有执行引用静止，不能以cache维护替代取指停止。


## 实施算法与逐入口覆盖（详细设计交付）

本节为前述契约的实施分解；只规定拟议源码、内部对象与验收，不表示代码或验证已交付。

### D.0 源码落点与接入边界

本轮直接阅读确认现有接入位置为`include/nuttx/spi/qspi.h`、`drivers/spi/qspi_flash.c` 及 `arch/arm/src/stm32h7/stm32_qspi.c` 的qspi0_interrupt/stm32_qspi_initialize。拟议实现文件位于本页既定`drivers/typed/qspi/`：`qspi_session.c`（owner/phase校验）、`qspi_transfer.c`（indirect计划）、`qspi_mapping.c`（平台coordinator桥接/观察lease）。公开/后端header沿用本页原路径；SoC-private落点为`modules/ST/soc/stm32/h7/h723/native/typed/`下stm32_qspi_typed.c。board仅编译注册胶水与资源描述。未来将family加入`drivers/typed/{Kconfig,Make.defs,CMakeLists.txt}`并并入`drivers/libdrivers`；不在本轮创建这些文件。旧字符/网络/块驱动不得与typed adapter同时拥有同一控制器IRQ、DMA和reset；编译选择/实例绑定在资源注册前拒绝重复owner。可复用寄存器辅助逻辑，不能将旧阻塞方法的返回值直接当异步quiesce。

### D.1 内部存储、执行线程与锁

下列为实现私有字段和过程标签，不增加公开 ABI、另一套 Request 状态机或配置接口。每实例拥有 `gate`（core 的 Session/config/control gate）、配置/generation快照、待执行索引队列与active索引；每请求扩展保存owned描述、当前步骤、已确认进度、停止意图、首个业务失败、cleanup失败及映射/父请求引用。可靠完成使用core接纳时预留的result/receipt，不经过可丢事件队列。所有计数由产品profile给出正的上限；请求/描述/receipt先预留，硬件buffer/channel在Prepared之前备齐。无空request/receipt/描述槽为NoMemory，独占配置或正在恢复冲突为Busy；已接纳后的prepare资源失败走唯一失败terminal。无无界heap扩容、每设备新线程或栈上持久plan。

锁顺序：先以core入口取得短引用及gate许可，随后释放registry锁；需要同时持锁时只能 `family gate → request短锁 → ingress短锁`。ISR仅持ingress短锁写预留事实，释放后唤醒共享worker；worker先取走事实再取gate，绝不反向嵌套。调用backend、父typed API、buffer服务、Wait/WaitCallbacks、callback以及任何可睡眠动作前释放上述短锁；用generation、控制guard和忙标志保留操作权，返回后重新校验。配置、恢复、break等控制均进入core control guard；Close看到同一个活跃控制计数，不另计一份。应用callback由dispatcher无family锁调用。

### D.2 可复用执行过程与线性化点

这些过程均落入本页指定的family文件；`R`为core Request，`G`为core control guard。

```text
D-OPEN: 验证路径/ABI/options → core factory解析descriptor并取得引用
        → 核对family/binding/权限、预留session及专业pool
        → 读取已验证cap/config快照 → gate内发布Open；失败逆序归还、out=NULL。
D-QUERY: 取得合法短引用 → 核对out ABI/专业operation → acquire读已发布快照
         → 仅OK复制out；Pending/错误保持out，不查询阻塞硬件。
D-CONFIG: 验证owner及参数 → core control_enter取得G并关配置启动gate
          → 专业空闲/producer屏障 → 无锁调用预检/应用/实际观察
          → gate内发布新配置/epoch（线性化点）→ control quiesced/leave。
          应用失败尝试恢复先前真实配置；不能证实恢复则Unavailable并保留依赖。
D-SUBMIT: 验证描述及checked范围 → 预留R/描述/receipt、必要COPY_TX源副本
          → gate内复查Open/generation并发布Submitted（唯一接纳点）
          → worker准备固定route资源与全部buffer → Prepared
          → gate内占执行槽并复查停止/epoch → 无锁backend start → InFlight。
          start非OK仅接受零硬件访问的拒绝；接纳后的所有失败走D-FINISH。
D-FINISH: ingress按marker保存硬件事实 → worker核对generation和专业进度
          → 业务完成/失败与停止意图交core仲裁 → 请求停止（必要时）
          → 等真实quiesce → 仅有效RX前缀cache/copyback → 归还传输资源
          → core release发布Terminal（buffer归还点）→ 可靠callback派发/drain。
D-SYNC: 使用D-SUBMIT同一执行器的内部R → 等待terminal及callbacks → 复制专业结果
        → 释放内部R → 返回操作结果；操作deadline触发停止，仍等安全归还后返回。
D-SUBSCRIBE: 预留subscription/预算 → gate内加入Active快照（线性化点）；失败不留context。
D-CLOSE: core gate Open→Closing（关新接纳）→ 撤producer/专业入口
         → 队列请求停止、active请求D-FINISH、control退出、callback及专业lease屏障
         → 无锁shutdown（存在该op时）→ 归还资源 → core发布Closed。
         deadline只结束等待，留Closing及全部未安全归还引用；重复Close继续同屏障。
D-RELEASE: 交core管理引用规则；非最后Owned引用可归还，最后引用要求Closed。
D-REGISTER: 解析完整descriptor → 比对family/binding/ABI/必需ops → registry受控注册。
            未发布前任何失败无硬件副作用；重复/活动替换按现有契约拒绝。
```

专业同步控制若借用caller数据，也必须在返回前安全归还；不能把后台guard当成提前归还许可。资源策略为已配置PIO/IRQ/DMA：prepare失败不选择另一模式。逻辑FORWARDED仅在本页明确的组合adapter使用，物理transfer的map/cache/bounce由实际物理层唯一执行。

| 当前阶段 | Cancel/操作deadline | Close/移除与ownership | 完成条件 |
|---|---|---|---|
| 未接纳 | 不形成Request | 拒绝，新借用未建立 | out Request为空、零callback |
| Submitted/Prepared未start | 停止排队/撤准备，不启动新硬件 | 保留R直到资源撤销；移除使generation失效 | 零硬件进度，唯一terminal |
| InFlight | 记录意图并发stop；不改写已发生的传输 | 保留payload/plan/父依赖，拒绝新操作 | 本family真实业务与quiesce证据 |
| Stopping | 重复意图幂等，不重复abort/terminal | Close超时仍Closing，无法确认停止则恢复worker继续持有 | 不凭HAL返回释放buffer |
| Quiesced | 不重新启动 | 完成有效区copyback后才归还借用 | Terminal发布前完成内存可见性 |
| Terminal | 不改既有结果 | callback未drain只保留context；结果token可越过Close | request Release仍要求callback drain |

错误选择复用core仲裁：不可变terminal不被后来Cancel/移除改写；已确认业务完成与取消的先后按core完成事实判断。参数/ABI/能力失败在任何接纳或硬件动作前返回。未完成请求的真实专业错误、deadline/取消/移除按[core05 §9.3](../core/05-request-event-lifecycle.md)在同一Request短锁的决定性原因首登记顺序仲裁；硬件证明stop生效前已经完整成功时可按该条款修正尚未发布的取消结果，进入FIFO不构成成功。专业层不再引入另一套全局优先序；首个业务失败及其有效/未知范围保存在专业结果记录，后续stop、恢复、unmap、父drain错误单独保留诊断，不能以cleanup成功洗掉原失败或以cleanup失败捏造进度。无真实静止时不发布释放借用的terminal。

### D.3 逐入口到执行过程的覆盖

每行的验收标记指本页D.5；同一行列出的过程按顺序执行，不把同步入口另实现成一条不受队列约束的路径。

| 入口（完整符号） | 实施过程 | 必须覆盖的验收 |
|---|---|---|
| `os_qspi_open` | D-OPEN | A/D |
| `os_qspi_get_caps` | D-QUERY | A/D |
| `os_qspi_execute` | D-SYNC → D.4专业操作 | A/B/C/E |
| `os_qspi_submit` | D-SUBMIT → D.4专业操作 | A/B/C/E |
| `os_qspi_request_get_result` | D-QUERY | A/D |
| `os_qspi_close` | D-CLOSE → D.4专业producer/父链屏障 | A/B/C/E |
| `os_qspi_release` | D-RELEASE | A/B/C/E |
| `os_qspi_acquire_mapped` | D.4 ACQUIRE_MAPPED | A/B/C/E |
| `os_memory_view_get_info` | D-QUERY（公共memory view） | A/D |
| `os_memory_view_release` | D.4 观察lease归还，硬件仍借用则Busy | A/B/C/E |
| `os_qspi_backend_register` | D-REGISTER | A/D |
| `os_qspi_backend_report_progress` | D-FINISH ingress → D.4专业事实处理 | A/B/C/E |
| backend `ops.describe` | D-OPEN/D-REGISTER 能力快照校验 | B/D/E |
| backend `ops.configure` | D-CONFIG专业配置应用/观察 | B/D/E |
| backend `ops.start` | D-SUBMIT → D.4执行计划 | B/D/E |
| backend `ops.request_stop` | D-FINISH停止意图，不代表静止 | B/D/E |
| backend `ops.map` | D.4 MAP_CHANGE，仅coordinator | B/D/E |
| backend `ops.unmap` | D.4 MAP_CHANGE，仅coordinator | B/D/E |
| backend `ops.get_actual_mapping` | D.4 MAP_CHANGE实际snapshot核验 | B/D/E |

### D.4 QSPI固定execution与mapped互斥

R保存command的owned标量副本及mapping/channel info稳定记录；controller保存indirect active marker、mapped系统引用和window观察lease表。memory view对象来自公共memory pool，不另建地址/epoch权威。mapped变更仅接唯一platform coordinator。

```text
EXECUTE: owner及phase width/rate/bit_count/value/方向检查
 → 从target策略冻结execution（不是由payload或mapping指针推导）
 → 若length>0：准备该方向payload及固定mode资源
 → 若length==0：要求NONE且两指针NULL；DMA要求dma_command_only_irq能力
 → gate内检查mapped/XIP冲突 → start(command owned副本,execution,epoch,info)
 → phase/wire_complete + hardware_quiesced → 有效RX copyback → D-FINISH。
DMA_COMMAND_ONLY: 保留execution=DMA；mapping=channel=NULL
 → 启动命令/地址/dummy控制阶段 → controller命令IRQ终结
 → 不申请零长mapping，不等不存在的DMA TC，不换PIO轮询。
ACQUIRE_MAPPED: registry报告中查window_id → 检查Ready/访问/重配gate
 → 增加既有window lease（线性化点）→ 返回公共memory view。
MAP_CHANGE: 仅coordinator冻结依赖 → arch critical preflight/execute
 → backend map/unmap → get_actual_mapping → 规范report验证
 → 同一次registry/graph/report epoch提交；失败按平台rollback保留旧/故障状态。
```

GetInfo只读lease绑定epoch，Release只减此观察引用，系统code/heap/XIP引用仍在。Close等待本Session view，不以观察lease归零自行unmap。indirect start失败且控制器/mapped prefetch不确定时关新入口并保留依赖，不能用request_stop成功等价静止；物理Flash busy/持久性仍由上层MTD协议处理，wire_complete不代表页编程完成。实际有效RX前缀不确定时不copyback；公开transferred_bytes只能给可信已传量，不能为该API虚构持久化/未知页字段。

附加验收：DMA无payload时start仍收到execution2且两个info均NULL，有能力后只等命令IRQ；缺能力零硬件动作；DMA有payload缺mapping或channel拒绝；三种固定方式不随长度改变；mapped冲突拒indirect；Acquire零map调用；Release观察lease零unmap调用；critical失败不提交epoch；Close与Acquire同gate保证无漏lease。

### D.5 确定验收（交付后执行；本轮未执行）

- **A 接纳/输出**：逐一调用D.3每入口的合法输入与不合法ABI/范围/权限；正常返回对应快照/操作结果，不合法输入不改查询out、不启动硬件；Submit拒绝out为空、零callback。填满各pool后再调用，核对NoMemory/Busy及全部原记录不变。
- **B 正常/失败进度**：D.4正常序列逐步注入报告；在每个硬件/父步骤之前拒绝、步骤中失败、步骤后失败，分别核对已确认前缀、未知范围和未触及尾部；TX成功必须满足本family线路/持久边界。RX用尾部哨兵检查仅有效区可见。
- **C 竞争/关闭**：在接纳前、排队、start、最终IRQ、copyback、callback运行中分别注入Cancel、deadline、Close、移除；接纳后仅一个terminal/每receipt一次，拒绝零callback。故意保持callback/lease/父请求不drain使Close超时，确认backing/context未释放；解除阻塞后重复Close成功。
- **D 配置/查询/注册**：两owner竞争、配置与Submit/Close并发、实际配置观察失配、恢复失败；失败不发布假Ready/新epoch，读接口仍返回最后合法或明确Unavailable快照。重复注册/错family/缺op拒绝；控制guard留到真实静止。
- **E 下层契约与资源**：为D.3每个backend op/report分别验证正常、立即拒绝、重复报告/旧marker、无静止证据四路径；固定DMA下用不可达buffer、bounce耗尽、channel忙验证明确失败/等待且零PIO fallback。ISR入口不分配、不回调，可靠完成槽满时不丢已接纳终态。
