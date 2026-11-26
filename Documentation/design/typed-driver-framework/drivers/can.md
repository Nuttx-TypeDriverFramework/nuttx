# CAN / CAN FD 详细设计

Contract version：1.0。状态：产品设计候选，尚未批准实施。

头文件目标为 `<nuttx/typed/can.h>`。硬件对象不使用 FD；CAN 硬件 SocketCAN 入口不保留，网络 socket 接口另属网络服务。首板为 STM32H7，具体 FDCAN 实例能力以报告为准。

## Host具名endpoint到本专业的映射

公共Host签名及resource选择唯一归[Host §2/§4/§9.2](../tooling/01-host-platform-config-compiler.md)，本页只拥有专业输入/运行算法/能力与生命周期，不复制公共C#类型或root登记表。以下是全资源覆盖边界，不表示全部芯片/器件已支持；实际instance没有的资源不虚构：

Named CAN endpoint Enable with owner-defined CanConfig/Open default root, nominal/data bitrate/sample point/mode and explicit TX/RX transport intent. Filter add/remove rules remain explicit runtime operations, not invented Host defaults.

C/R/P/S/I/D/M as actually present; SoC owns timing constraints/controller clocks/IRQ/DMA route, Board TX/RX/transceiver standby/power wiring.

Family validates actual rates/FD support; filter limits apply at runtime owner operation. Same schema→canonical; native solves timing/observes, no raw prescaler in common core.

Board只编写实际PCB/部件/source/线路与允许profile，产品Enable只记录该专业的合法业务选项，enabled集合才展开并合并完整共享闭包。配置字段分immutable fact、Board/package选择、product/runtime专业选项；变更phase由原owner规定。已批准ROOT/NESTED/NONE/runtime-only分类仍以[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)及本页默认recipe为准，不因Host endpoint存在创造新root或假adapter。Load纯验证；activation按实际reset/power/clock/pins/IRQ/DMA顺序prepare/apply/Observe，IRQ仅backend准备好后unmask。运行/重配/stop仍遵本页及core的实际quiesce、失败保留与反序释放，不允许HAL_OK代替Ready。

## 默认profile与GenericOpen初始化

分类与canonical投影见[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)，本页拥有专业验证及初始化recipe。本接口 profile按该唯一分类投影，不从当前schema遗漏推断支持范围。

先2005.initial_config按首次设备初始化安装，再按2005.open预留该Session RX队列，后启动接收/发布。common flags=0或SHARED映射专业SHARED；common CONFIG_OWNER映射CONFIG_OWNER|SHARED并按唯一配置lease申请。typed Open使用调用者合法flags/rx_queue_frames覆盖该Session open部分，initial_config仍来自2005；配置后续由owner Configure，不改已有Session队列。无默认filter则按CAN原规则不接收匹配帧，不自动加全接收filter。

安装配置与执行运行操作分开；Query不重复初始化。全部必需默认/连接/transport/资源和配额须发布前验证完毕，不能以全零options试开，或在缺容量时静默补值。

本owner的私有纯validator精确为 `os_result os_can_validate_default_options(const os_can_default_options *source, uint32_t source_bytes)`，版本1.0，验证ABI、字段、递归引用及专业静态限制，禁止调用Configure或启动硬件；native离散可实现性仍由既有prepare/describe核实际能力。source/view同名专业类型，私有default_index selector。

## 1. 职责与依赖

本模块拥有 CAN 帧、控制器配置、接收过滤、总线事件与发送语义。[公共 ABI](../core/01-c-api-contract.md)拥有结果、身份和公共 Request/Subscription 方法；[请求](../core/05-request-event-lifecycle.md)、[事件](../core/05-request-event-lifecycle.md)拥有唯一生命周期。平台内存报告与 buffer 服务拥有 DMA/cache/bounce；设备树描述实例、时钟、引脚、中断、消息 RAM、路由及预算。FDCAN message RAM 的分区由控制器 provider 单一管理，不因 Session 重复初始化。

## 2. 固定类型与字段

下列定义是实施目标，不是示意命名。所有可扩展结构含 `os_abi_header abi`，输入 reserved 清零，版本/size 校验按公共 ABI。标志字段为 uint32_t，未知位返回 InvalidArgument。公共 `os_result` 和 domain 编码仅引用公共契约。

```c
typedef struct os_can_session os_can_session;
typedef struct os_can_filter_lease os_can_filter_lease;
typedef struct {
  os_abi_header abi;
  uint32_t id, flags;
  uint8_t length, dlc;
  uint16_t reserved;
  uint8_t data[64];
} os_can_frame;
typedef struct {
  os_abi_header abi;
  uint32_t flags, rx_queue_frames;
} os_can_open_options;
typedef struct {
  os_abi_header abi;
  uint32_t nominal_bitrate, data_bitrate;
  uint16_t nominal_sample_permille, data_sample_permille;
  uint32_t mode, restart_policy;
} os_can_config;
typedef struct {
  os_abi_header abi;
  uint32_t flags, max_sessions, max_requests, max_filters;
  uint32_t rx_queue_max, nominal_bitrate_max, data_bitrate_max;
  uint32_t tx_mailboxes, timestamp_resolution_ns;
} os_can_capabilities;
typedef struct {
  os_completion_header completion;
  uint32_t transmitted_frames, timestamp_valid;
  uint64_t bus_complete_ns;
} os_can_send_result;
typedef struct {
  os_abi_header abi;
  uint32_t format, match, id, mask_or_end, accept_rtr;
  uint32_t reserved;
} os_can_filter;
typedef struct {
  os_abi_header abi;
  uint32_t state, tx_error_count, rx_error_count, reserved;
  uint64_t config_epoch;
  uint64_t rx_dropped, tx_completed;
} os_can_state;
typedef struct {
  os_can_frame frame;
  uint64_t timestamp_ns;
  uint32_t timestamp_valid, reserved;
} os_can_rx_event;
typedef struct { uint32_t cause, counter_valid, tx_error_count, rx_error_count; } os_can_error_event;
typedef struct { uint64_t dropped_frames; uint32_t reason, count_valid; } os_can_overflow_event;
typedef struct {
  os_abi_header abi;
  uint32_t kind, reserved;
  union {
    os_can_rx_event rx;
    os_can_send_result tx;
    os_can_state state;
    os_can_error_event error;
    os_can_overflow_event overflow;
  } data;
} os_can_event;
typedef void (*os_can_callback)(void *context, const os_can_event *event);
typedef void (*os_can_completion)(void *context, os_request_id request_id,
                                 const os_can_send_result *result);
```

帧 flags：EXTENDED=0x01、FD=0x02、RTR=0x04、BRS=0x08、ESI=0x10，前缀统一 `OS_CAN_FRAME_`。标准 ID≤0x7ff，扩展 ID≤0x1fffffff；Classic length 为0..8且 dlc=length。FD legal length 为0..8/12/16/20/24/32/48/64，dlc 分别0..8/9/10/11/12/13/14/15，不隐式补齐。RTR 仅 Classic；RTR length 表示请求长度，data 不发送。BRS 仅 FD；ESI 在 RX 是真实状态，TX 输入 ESI 必须0，硬件决定。未用 data 字节无语义，框架不得发送。

open.flags使用公共OS_OPEN_CONFIG_OWNER/OS_OPEN_SHARED，非owner打开须SHARED，owner可同时申请SHARED；rx_queue_frames 为1..能力上限，失败不截短。config nominal/data_bitrate 单位 bit/s；sample_permille 为1..999，由 backend 时序可实现性检查，不承诺所有整数可实现。Classic data_bitrate/data_sample_permille 为0。mode：NORMAL=0、LISTEN_ONLY=1、LOOPBACK=2、LOOPBACK_SILENT=3；restart_policy MANUAL=0、AUTOMATIC=1。配置必须由 owner 在无在途发送时进行；监听模式发送返回 PermissionDenied；模式/速率改变不暗中复位其它 Session。多个owner Open返回Busy，与core实例配置lease一致。

capabilities.flags：FD=0x01、BRS=0x02、HW_TIMESTAMP=0x04、AUTO_RESTART=0x08、ERROR_CAPTURE=0x10；时间戳分辨率仅 HW_TIMESTAMP 时有效，否则0。过滤 format STANDARD=0/EXTENDED=1；match MASK=0/RANGE=1；mask/end 均受对应 ID 范围限制，RANGE要求id≤end；accept_rtr DATA_ONLY=0/RTR_ONLY=1/BOTH=2，FD不产生RTR。一个 Session 多条 filter 为 OR，无 filter 默认不接收，避免隐式全总线广播。硬件过滤不足时使用有限软件槽，仍不足返回 NoMemory，不能扩大接收范围。各 Session 过滤后独立广播复制，无抢占式消费。

submit使用公共os_submit_options：BORROW普通帧借用至terminal；COPY_TX支持并在接纳前复制整帧，成功Submit原frame可立即归还；flags/reserved为0，priority/deadline按公共定义；BORROW帧借用至 terminal，框架可复制64B但不能隐式缩短调用者寿命。result.transmitted_frames 仅0或1：1表示 ACK 成功、硬件发送完成且框架完成结算；HAL start成功不是1。取消竞争若帧已成功上总线，终态为OK/1，不能回写Cancelled。timestamp_valid 0/1，0时bus_complete_ns=0；单调ns时间戳仅真实能力生成。

state.state STOPPED=0/ACTIVE=1/WARNING=2/PASSIVE=3/BUS_OFF=4/REMOVED=5；计数范围0..255，错误硬件不提供计数时 error.counter_valid=0/计数0。config_epoch 每次成功配置递增。事件 kind：RX=1/TX_SUCCESS=2/TX_FAILURE=3/TX_CANCELLED=4/TX_REMOVED=5/CONTROLLER_STATE=6/ERROR=7/OVERFLOW=8，前缀 `OS_CAN_EVENT_`；mask bit=`1u<<(kind-1)`，ALL=0xff。只可读 tag 对应 union。TX 分支 completion.request_id 关联请求，四种 TX tag 和 result code 严格一致。

CAN domain detail：NONE=0/ACK_ERROR=1/BIT_ERROR=2/STUFF_ERROR=3/FORM_ERROR=4/CRC_ERROR=5/BUS_OFF=6/TX_ABORT_UNCERTAIN=7/CONFIG_TIMING=8，前缀 `OS_CAN_DETAIL_`。缺少硬件精度时用 NONE，不推测错误种类。OVERFLOW reason RX_QUEUE=1/HW_FIFO=2；dropped_frames 为自上次交付累计，不能宣称硬件未知丢帧数精确。

### 2.1 唯一默认聚合

全局 `SourceKey(0,2005)`；原config S:1100与open S:1105仅作此root的NESTED，保留原nested字段ID。

```c
typedef struct {
  os_abi_header abi;
  os_can_open_options open;
  os_can_config initial_config;
} os_can_default_options;
os_result os_can_validate_default_options(
    const os_can_default_options *source, uint32_t source_bytes);
```

source/canonical均pointer-free，schema1.0，root fields依次为abi=1/open=2/initial_config=3，nested字段ID原样；root ABI52B/align4（abi8+open16+config28），offset为0/8/24。C source/view相同，无shadow类型；binding65537/DEVICE_DEFAULT2/PRIMARY1，private default selector按default_index由既有通用getter接收。root.open.flags必须SHARED且不能含CONFIG_OWNER，rx_queue_frames为Host显式1..cap上限及生成池预算，禁止以0补值；initial_config保留完整位率/sample/mode/restart。CAN原config不再独立ROOT。Host generated authoring必须要求用户填写或显式引用应用模板，不静默发明队列大小。

## 3. 完整公开方法

```c
os_result os_can_open(const char *path, const os_can_open_options *options, os_can_session **out);
os_result os_can_get_capabilities(os_can_session *can, os_can_capabilities *out);
os_result os_can_configure(os_can_session *owner, const os_can_config *config);
os_result os_can_get_state(os_can_session *can, os_can_state *out);
os_result os_can_send(os_can_session *can, const os_can_frame *frame, os_deadline deadline, os_can_send_result *out);
os_result os_can_submit(os_can_session *can, const os_can_frame *frame, const os_submit_options *options, os_can_completion completion, void *context, os_request **out);
os_result os_can_request_get_result(os_request *request, os_can_send_result *out);
os_result os_can_add_filter(os_can_session *can, const os_can_filter *filter, os_can_filter_lease **out);
os_result os_can_remove_filter(os_can_filter_lease *lease, os_deadline deadline);
os_result os_can_filter_release(os_can_filter_lease *lease);
os_result os_can_subscribe(os_can_session *can, uint32_t mask, os_can_callback callback, void *context, os_subscription **out);
os_result os_can_restart(os_can_session *owner);
os_result os_can_close(os_can_session *can, os_deadline deadline);
os_result os_can_release(os_can_session *can);
```

path/options/所有out非null；callback在Subscribe非null，completion在Submit允许null，其context仅completion非null时保留。输出可扩展结构由调用者初始化abi；失败open/submit输出handle置null。Send验证失败仍结束借用，out零进度且携带结果；Submit拒绝零callback，无有效Request。Submit options.deadline是操作截止；公共Wait期限是等待期限。同步Send返回值为操作结果；typed GetResult返回查询状态，out.completion.result为terminal操作结果，Pending时不填终态；family错误返回TypeMismatch。GetState/Capabilities不等待硬件，缓存快照允许dispatcher调用。

RemoveFilter首先停止新 RX 入队并删除该filter的匹配权；已队列帧仍由Session订阅交付（不声称删除过滤器就撤回已接收帧）。成功返回后无硬件/software filter使用该lease；timeout保持Removing，重复同lease继续屏障；FilterRelease未成功remove返回Busy，成功后失效。Close内部移除所有filter，已由调用者持有的filter token仍可Release，不悬空。退订只用公共 `os_subscription_close/release`，取消只用公共 `os_request_cancel`，不建立另一套状态权威。

## 4. 可靠事件与生命周期

TX订阅在请求接纳时快照，预留每个可靠接收者的receipt/引用和派发存储；零资源时拒绝接纳。可靠终态不进入可丢RX队列，每请求每接收者恰好一次，包括同步Send内部Request。Unsubscribe先撤出新快照，已接纳终态继续派发，直到公共Close屏障成功；Request WaitCallbacks覆盖completion及TX快照接收者。RX drop-new并累计OVERFLOW，状态允许合并到最新快照，但TX不得合并/丢弃。

所有callback默认dispatcher执行，payload仅回调期借用，context保持到成功WaitCallbacks/退订/Session Close。dispatcher内只可Query/非阻塞Submit；Send、Wait、WaitCallbacks、阻塞Close/RemoveFilter返回InvalidContext，Release自己的未drain Request返回Busy。Close拒绝新请求、结算在途、排空事件与completion，成功后Closed；timeout保留Closing/context。bus-off请求若尚未发送终结IO_ERROR/BUS_OFF；不会无限保存旧帧等待恢复重发。restart仅owner、BUS_OFF且无在途，可查询已声明自动恢复策略。设备移除发布REMOVED并终结在途，不自动重绑定。

```mermaid
stateDiagram-v2
  Open --> Closing: Close或设备移除
  Closing --> Closing: 屏障超时
  Closing --> Closed: 请求静止与callback drain
  Closed --> Released: 最后管理引用Release
```

## 5. 内存、后端、配置与资源预算

CAN帧队列与message RAM都是有限容量；ISR只复制固定帧/索引及硬件marker，不调用应用。框架按平台配置固定的传输方式操作message RAM/PIO/IRQ/DMA，并用实际report验证，后台完成硬件marker→Request绑定，任何IRQ不能以last-request关联。DT包含nominal/data时序期望、message RAM分区、filter/mailbox预算、RX深度及资源引用；实际能力来自BSP，配置结果存实际时序。RAM上界约为 `sessions*(rx_depth*sizeof(rx_record)+session_state)+filters*sizeof(filter_slot)+requests*(result+receipt_count*receipt_size)+message_ram_bytes`，禁止在任务栈分配64帧临时数组。RX复制带宽约 `received_fps*matching_sessions*sizeof(frame)`，可靠派发容量在接纳时结算。

必选：Classic、同步/Submit、可靠终态、软件过滤、状态/overflow、完整关闭。可选：FD/BRS、时间戳、loopback、自动bus-off恢复；缺能力Unsupported。厂商不管理应用队列和context，只报告真实状态、完成、停止；必要寄存器/勘误适配不省略。

## 6. 实施验收用例

需实施后执行：ID边界/非法FD长度/RTR+BRS拒绝；两Session不同filter广播；filter槽耗尽无放宽；多mailbox乱序完成正确关联；ACK失败与成功/取消竞争；bus-off恢复owner；RX队列溢出但TX全部一次；快照后退订仍交付旧请求；terminal早于回调时Release Busy；Close timeout继续关闭；移除终态一次；H7 message RAM共享分区无覆盖。host覆盖ABI/状态机/队列，H7实测总线ACK、FDCAN错误及timestamp。当前仅文档定义，未执行任何测试或板测。

CAN family_operation高16bit为公共CAN domain，低16bit SEND=1；typed查询不强转公共result。查询失败/Pending/等待Timeout不改out；Open.flags非法组合返回InvalidArgument。


其余常量前缀：mode OS_CAN_MODE_；restart_policy OS_CAN_RESTART_；filter format OS_CAN_FORMAT_、match OS_CAN_FILTER_、accept_rtr OS_CAN_ACCEPT_；controller state OS_CAN_STATE_；overflow reason OS_CAN_OVERFLOW_。具体后缀与固定值为第2节字段表给出的名称，不另起别名。

## 7. typed backend 与实施落点

拟定公开header `include/nuttx/typed/can.h`，lower header `include/nuttx/typed/backend/can.h`，framework实现 `drivers/typed/can/`，arch/board只提供lower adapter和DT binding。注册身份使用[core03](../core/03-bsp-porting.md)及公共os_descriptor_id；内存映射只用[platform01](../platform/01-memory-master-dma.md)。以下是唯一lower接口，不创建真实源码。

```c
typedef struct {
  os_abi_header abi;
  os_request_id marker;
  os_epoch report_epoch;
  os_can_frame frame;
  uint32_t execution, slot;
  os_resource_id dma_channel;
  uint32_t reserved;
  os_dma_mapping_info dma;
} os_can_backend_plan;
typedef struct {
  os_abi_header abi;
  os_request_id marker;
  os_result status;
  uint32_t hardware_quiesced, transmitted_frames;
  uint32_t timestamp_valid, reserved;
  uint64_t bus_complete_ns;
} os_can_backend_progress;
typedef struct {
  os_abi_header abi;
  os_result (*describe)(void *context, os_can_capabilities *out);
  os_result (*configure)(void *context, const os_can_config *desired, os_can_config *actual);
  os_result (*start)(void *context, const os_can_backend_plan *plan);
  os_result (*request_stop)(void *context, os_request_id marker);
  os_result (*query_progress)(void *context, os_request_id marker, os_can_backend_progress *out);
  os_result (*restart)(void *context);
  os_result (*shutdown)(void *context);
} os_can_backend_ops;
os_result os_can_backend_register(os_descriptor_id descriptor, const os_can_backend_ops *ops, void *context);
os_result os_can_backend_report_tx(os_descriptor_id descriptor, const os_can_backend_progress *progress);
os_result os_can_backend_report_rx(os_descriptor_id descriptor, const os_can_rx_event *rx);
os_result os_can_backend_report_state(os_descriptor_id descriptor, const os_can_state *state);
os_result os_can_backend_report_error(os_descriptor_id descriptor, const os_can_error_event *error);
os_result os_can_backend_report_overflow(os_descriptor_id descriptor, const os_can_overflow_event *overflow);
```

execution为PIO=0/IRQ=1/DMA=2（OS_CAN_EXEC_），DMA字段只有execution2有效，否则全0；frame包含已验证固定帧。slot由框架根据describe.tx_mailboxes分配0..max-1，同slot唯一在途；marker为唯一Request ID，后端保存硬件slot→marker直到hardware_quiesced=1，此前不复用。DMA bus_address/length/master/path/report_epoch来自已prepare映射及channel资源，BSP不可重新映射或维护cache；message RAM controller内部写入由lower按真实布局处理。plan在硬件静止前地址稳定，所有内存由framework池提供。

progress.status为真实硬件操作结果，hardware_quiesced0/1；1证明该marker所有DMA/IRQ/descriptor不会再访问，发送成功还必须真实ACK完成。report_tx允许中间进度多次，核心只仲裁一次terminal；marker不存在/已经终结时拒绝或去重，不分配新的Request。RX/state/error/overflow ingress在IRQ只复制固定记录进有界框架入口，无应用回调、无堆分配；RX溢出返回NoMemory并由framework精确累计RX_QUEUE，不影响可靠TX终态。report_tx不通过可丢RX队列，核心已有请求槽存状态；查询用于恢复进度通知而非轮询制造完成。

start OK只表示lower接纳，之后必须最终上报quiesced；立即失败只能在完全未启动且不借用任何资源时返回非OK，framework以quiesced/0进度回滚。若Public Submit已接纳，即便lower start立即失败也产生唯一失败terminal和已承诺completion/TX订阅；只有Public Submit拒绝才零callback。request_stop OK仅意图；后续query/report提供静止事实。未提供restart能力时restart指针可NULL且调用Unsupported，其余ops必需。describe/configure/query线程上下文；report ingress可IRQ，shutdown只在全部请求/IRQ静止后调用且不能复位共享别实例。ops/context永久有效，重复descriptor注册ConfigConflict、运行替换Busy；backend不发布应用terminal、不执行cache/copyback。


Overflow count_valid=1表示dropped_frames是确知准确值，0表示发生溢出但数量未知，此时dropped_frames=0。RX_QUEUE总是count_valid=1并按实际drop-new数量累计；HW_FIFO只有硬件能证明确数时为1。不同reason独立聚合，任一同reason未知观察使当前聚合count_valid=0，不能将未知混成已知0；交付后重新累计。error.cause唯一采用本模块OS_CAN_DETAIL_编码（0..8）；不是原始厂商寄存器。



Backend注册descriptor须存在并匹配family/binding，0无效；registry绑定compiled ops/context，不能由DT指定函数地址。框架在configure/start前取得该descriptor声明的clock/reset/pin/IRQ/DMA等lease并准备buffer，backend.context只保留厂商控制器私有状态及既有硬件基址，不成为新的资源owner。第一个configure负责已供资源控制器的必要硬件初始化，最后shutdown仅停自己控制器，公共provider协调clock/reset。DMA plan每个mapping.report_epoch必须等于plan.report_epoch，dma_channel为已租provider资源ID；PIO/IRQ对应channel为0。struct abi/reserved规则和结果输出仅OS_OK写out，错误详因只使用本family detail。

CAN configure还建立真实RX ingress监听，框架先安装有界RX入口才启用IRQ；lower首版硬件接收所有合法帧再由framework软件filter匹配，避免另起隐含硬件过滤器配置权威。message-RAM布局来自compiled binding和DT已验证分区，lower不能自行扩大。Shutdown先关闭RX ingress与硬件IRQ，确认不再访问后返回；RX状态/数据订阅drain归core。

Session引用说明：os_can_release只归还Owned管理引用，管理引用计数/最终Close责任唯一按[core02](../core/02-device-namespace.md)执行；非最后管理引用可在Open/Closing归还，图中的Released表示最后管理引用已成功Close后归还。Unknown/typed/interface管理引用共同计数，Request/Subscription/filter等内部保活不算管理者。Request、Subscription和filter lease各自Release屏障不因此改变。



## 实施算法与逐入口覆盖（详细设计交付）

本节为前述契约的实施分解；只规定拟议源码、内部对象与验收，不表示代码或验证已交付。

### D.0 源码落点与接入边界

本轮直接阅读确认现有接入位置为`drivers/can/can.c` 的字符CAN路径、`arch/arm/src/stm32h7/stm32_fdcan_sock.c` 的FDCAN控制器/IRQ与`hardware/stm32_fdcan.h`。拟议实现文件位于本页既定`drivers/typed/can/`：`can_session.c`（公开方法/过滤器）、`can_tx.c`（mailbox队列/marker）、`can_rx.c`（RX匹配/overflow）。公开/后端header沿用本页原路径；SoC-private落点为`modules/ST/soc/stm32/h7/h723/native/typed/`下stm32_can_typed.c。board仅编译注册胶水与资源描述。未来将family加入`drivers/typed/{Kconfig,Make.defs,CMakeLists.txt}`并并入`drivers/libdrivers`；不在本轮创建这些文件。旧字符/网络/块驱动不得与typed adapter同时拥有同一控制器IRQ、DMA和reset；编译选择/实例绑定在资源注册前拒绝重复owner。可复用寄存器辅助逻辑，不能将旧阻塞方法的返回值直接当异步quiesce。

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
| `os_can_open` | D-OPEN | A/D |
| `os_can_get_capabilities` | D-QUERY | A/D |
| `os_can_configure` | D-CONFIG → D.4专业空闲/配置屏障 | A/D |
| `os_can_get_state` | D-QUERY | A/D |
| `os_can_send` | D-SYNC → D.4专业操作 | A/B/C/E |
| `os_can_submit` | D-SUBMIT → D.4专业操作 | A/B/C/E |
| `os_can_request_get_result` | D-QUERY | A/D |
| `os_can_add_filter` | D.4 ADD_FILTER | A/B/C/E |
| `os_can_remove_filter` | D.4 REMOVE_FILTER | A/B/C/E |
| `os_can_filter_release` | D.4 FILTER_RELEASE | A/B/C/E |
| `os_can_subscribe` | D-SUBSCRIBE → 专业事件路径 | A/B/C/E |
| `os_can_restart` | D.4 RESTART | A/B/C/E |
| `os_can_close` | D-CLOSE → D.4专业producer/父链屏障 | A/B/C/E |
| `os_can_release` | D-RELEASE | A/B/C/E |
| `os_can_backend_register` | D-REGISTER | A/D |
| `os_can_backend_report_tx` | D-FINISH ingress → D.4专业事实处理 | A/B/C/E |
| `os_can_backend_report_rx` | D.4 RX | A/B/C/E |
| `os_can_backend_report_state` | D.4 BUS_OFF/RESTART状态归一化 | A/B/C/E |
| `os_can_backend_report_error` | D.4 故障事实记录 | A/B/C/E |
| `os_can_backend_report_overflow` | D.4 reason独立累计 | A/B/C/E |
| backend `ops.describe` | D-OPEN/D-REGISTER 能力快照校验 | B/D/E |
| backend `ops.configure` | D-CONFIG专业配置应用/观察 | B/D/E |
| backend `ops.start` | D-SUBMIT → D.4执行计划 | B/D/E |
| backend `ops.request_stop` | D-FINISH停止意图，不代表静止 | B/D/E |
| backend `ops.query_progress` | D-FINISH读取marker真实进度 | B/D/E |
| backend `ops.restart` | D.4 RESTART | B/D/E |
| backend `ops.shutdown` | D-CLOSE全部专业屏障后停止自身硬件 | B/D/E |

### D.4 CAN帧、过滤器和故障执行细节

私有 `controller` 有tx_mailboxes大小的slot表（marker、generation、plan、quiesced），`session` 有rx_queue_frames容量的drop-new帧FIFO，filter pool有owner引用/Removing位及匹配引用计数；TX receipt pool与RX FIFO物理分离。软件filter采用有界表扫描，匹配同Session多个filter仍只向该Session入队一份帧。

```text
SEND: 校验ID/格式/DLC/RTR/BRS → D-SUBMIT复制固定frame
      → 空mailbox分配marker → start → ACK/错误实际报告
      → ACK且quiesced才transmitted_frames=1；否则不得将写message RAM算发送成功。
RX: report_rx复制帧 → worker取filter快照引用 → 对各Session最多匹配一次
    → 有空间入队；无空间drop-new并精确累计RX_QUEUE → dispatcher交付回调期帧。
ADD_FILTER: 验证mask/format → 预留filter槽 → gate内插入匹配表（生效点）。
REMOVE_FILTER: gate内Active→Removing并撤匹配表（不再新匹配）
               → 等已有匹配引用/硬件使用结束 → Removed；队列旧帧继续交付。
FILTER_RELEASE: Removed且无匹配引用才归还pool；Close只移除，caller token仍可Release。
BUS_OFF: 更新硬件状态 → 未发送队列及未ACK active走BUS_OFF失败和stop
         → slot真实静止后释放；不保存旧帧等restart重发。
RESTART: owner+BUS_OFF+无在途 → control guard → lower restart
         → 观察真实状态才发布；自动恢复也经state报告，不补发旧Request。
```

state/error/overflow ingress分别保留有界最新state、错误事实及按reason计数；HW_FIFO不知丢数时count_valid=0，不能合并成已知0。RX配额满不影响TX receipt；shutdown先屏蔽RX再等ISR引用归零。Cancel与ACK同到时以真实ACK证据交core仲裁，发送量只能0/1；API没有字节级未知范围，0不承诺对端未见帧，错误保持总线事实，不新增虚假partial字段。

附加验收：两filter同Session匹配一帧只入队一次；RemoveFilter与RX快照交错后旧帧可交付、新帧不匹配；两mailbox反序ACK仍匹配原marker；RX灌满时同步Send和Submit的TX订阅各一次；bus-off后restart不重新发送旧帧；filter耗尽不放宽接收条件。

### D.5 确定验收（交付后执行；本轮未执行）

- **A 接纳/输出**：逐一调用D.3每入口的合法输入与不合法ABI/范围/权限；正常返回对应快照/操作结果，不合法输入不改查询out、不启动硬件；Submit拒绝out为空、零callback。填满各pool后再调用，核对NoMemory/Busy及全部原记录不变。
- **B 正常/失败进度**：D.4正常序列逐步注入报告；在每个硬件/父步骤之前拒绝、步骤中失败、步骤后失败，分别核对已确认前缀、未知范围和未触及尾部；TX成功必须满足本family线路/持久边界。RX用尾部哨兵检查仅有效区可见。
- **C 竞争/关闭**：在接纳前、排队、start、最终IRQ、copyback、callback运行中分别注入Cancel、deadline、Close、移除；接纳后仅一个terminal/每receipt一次，拒绝零callback。故意保持callback/lease/父请求不drain使Close超时，确认backing/context未释放；解除阻塞后重复Close成功。
- **D 配置/查询/注册**：两owner竞争、配置与Submit/Close并发、实际配置观察失配、恢复失败；失败不发布假Ready/新epoch，读接口仍返回最后合法或明确Unavailable快照。重复注册/错family/缺op拒绝；控制guard留到真实静止。
- **E 下层契约与资源**：为D.3每个backend op/report分别验证正常、立即拒绝、重复报告/旧marker、无静止证据四路径；固定DMA下用不可达buffer、bounce耗尽、channel忙验证明确失败/等待且零PIO fallback。ISR入口不分配、不回调，可靠完成槽满时不丢已接纳终态。


## 通用上层与OS消费者交付边界

本family在被应用选中时，其改造同时遵守[迁移契约](../implementation/03-driver-consumer-migration.md)及[参考索引](../implementation/04-migration-inventory.md)，闭合所选器件、协议中间层和OS/app消费者；不能只改控制器签名。模块owner复用原算法并迁typed接口/生命周期，Host/native同步交付；未选历史包不要求批量迁移。公共API仍唯一由本页定义。
