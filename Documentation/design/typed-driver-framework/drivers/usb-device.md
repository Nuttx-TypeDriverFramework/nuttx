# USB Device：类绑定、控制请求与端点

Contract version：1.0。状态：产品设计候选，尚未批准实施。

与Host同一公共USB domain，operation/detail使用0x0200子范围。

## Host具名endpoint到本专业的映射

公共Host签名及resource选择唯一归[Host §2/§4/§9.2](../tooling/01-host-platform-config-compiler.md)，本页只拥有专业输入/运行算法/能力与生命周期，不复制公共C#类型或root登记表。以下是全资源覆盖边界，不表示全部芯片/器件已支持；实际instance没有的资源不虚构：

Named controller Enable with immutable class recipe and owner options.

C/R/P/V/S/I/D/M+B PHY/VBUS/sense/role wiring.

Recipe/endpoint/speed-capacity plus IRQ/class and clocks; packet/control tokens remain runtime.

Board只编写实际PCB/部件/source/线路与允许profile，产品Enable只记录该专业的合法业务选项，enabled集合才展开并合并完整共享闭包。配置字段分immutable fact、Board/package选择、product/runtime专业选项；变更phase由原owner规定。已批准ROOT/NESTED/NONE/runtime-only分类仍以[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)及本页默认recipe为准，不因Host endpoint存在创造新root或假adapter。Load纯验证；activation按实际reset/power/clock/pins/IRQ/DMA顺序prepare/apply/Observe，IRQ仅backend准备好后unmask。运行/重配/stop仍遵本页及core的实际quiesce、失败保留与反序释放，不允许HAL_OK代替Ready。

## 默认profile与GenericOpen初始化

分类与canonical投影见[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)，本页拥有专业验证及初始化recipe。本接口 profile为NONE；不安装算法/操作默认。

NONE，所选recipe由包注册/初始化验证；active endpoint按真实speed/config/alternate产生；Open不将运行endpoint配置固定为板级默认。

安装配置与执行运行操作分开；Query不重复初始化。全部必需默认/连接/transport/资源和配额须发布前验证完毕，不能以全零options试开，或在缺容量时静默补值。

## 类型与API

引用 core/01-c-api-contract.md、公共生命周期。设备controller管理bus/reset/address，class模块提供标准USB wire descriptor及专业功能。descriptor字节必须明确小端编码，不memcpy C结构。Host文档中的os_usb_setup作为USB setup唯一类型定义；device只引用它。

```c
typedef struct os_usb_device_session os_usb_device_session;
typedef struct os_usb_device_endpoint os_usb_device_endpoint;
typedef struct os_usb_control_token os_usb_control_token;
typedef struct {
  os_abi_header abi;
  uint32_t speed_mask;
  uint32_t capability_mask;
  uint32_t endpoint_type_mask;
  uint32_t max_transfer_bytes;
  uint32_t max_endpoints;
} os_usb_device_caps;
typedef struct {
  os_abi_header abi;
  const uint8_t *descriptor_bytes;
  uint32_t descriptor_length_bytes;
  uint32_t configuration_value;
  uint32_t first_interface;
  uint32_t interface_count;
} os_usb_class_desc;
typedef struct {
  os_abi_header abi;
  uint8_t address;
  uint8_t transfer_type;
  uint16_t max_packet_bytes;
  uint32_t interval_microframes;
  uint32_t configuration_value;
  uint32_t interface_number;
  uint32_t alternate_number;
  uint32_t transactions_per_microframe;
} os_usb_device_endpoint_desc;
typedef struct {
  os_abi_header abi;
  uint8_t *buffer;
  uint32_t length_bytes;
  uint32_t flags;
} os_usb_device_transfer;
typedef struct {
  os_completion_header completion;
  uint32_t actual_bytes;
  uint32_t bus_generation;
} os_usb_device_transfer_result;
typedef struct {
  uint32_t kind;
  uint32_t bus_generation;
  os_usb_setup setup;
  os_usb_control_token *control;
} os_usb_device_event;
typedef void (*os_usb_device_callback)(void *context,
  const os_usb_device_event *event);
typedef void (*os_usb_device_completion)(void *context, os_request_id id,
  const os_usb_device_transfer_result *result);
os_result os_usb_device_open(const char *path, uint32_t open_flags,
  os_usb_device_session **out);
os_result os_usb_device_get_caps(os_usb_device_session *device,
  os_usb_device_caps *out);
os_result os_usb_device_bind_class(os_usb_device_session *device,
  const os_usb_class_desc *desc);
os_result os_usb_device_subscribe(os_usb_device_session *device,
  os_usb_device_callback callback, void *context, os_subscription **out);
os_result os_usb_device_open_endpoint(os_usb_device_session *device,
  const os_usb_device_endpoint_desc *desc, os_usb_device_endpoint **out);
os_result os_usb_device_enable(os_usb_device_session *device);
os_result os_usb_device_disable(os_usb_device_session *device, os_deadline deadline);
os_result os_usb_device_endpoint_submit(os_usb_device_endpoint *endpoint,
  const os_usb_device_transfer *transfer, const os_submit_options *options,
  os_usb_device_completion completion, void *context, os_request **out);
os_result os_usb_device_request_get_result(os_request *request,
  os_usb_device_transfer_result *out);
os_result os_usb_control_submit_reply(os_usb_control_token *control,
  const os_usb_device_transfer *transfer, const os_submit_options *options,
  os_usb_device_completion completion, void *context, os_request **out);
os_result os_usb_control_stall(os_usb_control_token *control);
os_result os_usb_control_release(os_usb_control_token *control);
os_result os_usb_device_endpoint_close(os_usb_device_endpoint *endpoint,
  os_deadline deadline);
os_result os_usb_device_endpoint_release(os_usb_device_endpoint *endpoint);
os_result os_usb_device_close(os_usb_device_session *device, os_deadline deadline);
os_result os_usb_device_release(os_usb_device_session *device);
```

speed/type/地址编码沿用USB host定义。device detail0x0201 reset、0x0202 disconnected、0x0203 stall、0x0204 invalid setup、0x0205 endpoint failure；operation0x0201 endpoint、0x0202 control reply。event kind1 reset、2 configured、3 suspended、4 resumed、5 disconnected、6 setup；setup/control仅kind6有效。generation非0，每次reset/disconnect变化，不能用8bitUSB地址代替generation。

ClassDesc Bind时复制完整descriptor，不借用调用者字节；length≥有效header且≤profile descriptor容量，所有bLength/wTotalLength/接口/端点引用和重复编号检查。configuration1..255、first/interface_count范围0..255且不溢出。多个class接口区间不重叠，descriptor拼接由框架统一权威。Bind只在Disabled时；OpenEndpoint允许Disabled及首次/后续reset后的Default/Addressed，由普通管理线程依据不可变class recipe准备当前generation的inactive端点；Configured时仅可打开当前configuration/alternate中尚未打开的端点。端点必须匹配已绑定descriptor，禁止应用打开EP0（由USB manager自动管理）。Enable成功需要有效device/configuration/string描述集合；标准device级descriptor由DT及设备profile提供，不让class各自伪造device identity。

Transfer flags bit0 ALLOW_SHORT、bit1 SEND_ZLP；OUT=接收、IN=发送，长度≤caps；0允许ZLP且null buffer；其他flags拒绝。IN SEND_ZLP用于完整maxpacket倍数结尾，OUT只允许short策略。普通payload借用到terminal，纯IN允许公共CopyTX，其它拒绝。actual长度≤requested，完成不是接纳；host不再轮询IN时不会假装成功。基线不启用iso（即使endpoint_type_mask未来可增加）；iso packet schedule与per-packet结果需独立扩展后才宣称支持。

## 控制和关闭

```c
typedef struct {
  os_abi_header abi;
  uint64_t endpoint_marker;
  uint32_t bus_generation;
  uint32_t speed;
  uint32_t configuration_value;
  uint32_t interface_number;
  uint32_t alternate_number;
  uint32_t endpoint_address;
  uint32_t transfer_type;
  uint32_t max_packet_bytes;
  uint32_t transactions_per_microframe;
  uint32_t interval_microframes;
} os_usb_device_endpoint_config;
```

Device endpoint desc补configuration/interface/alternate三归属及transactions_per_microframe字段，OpenEndpoint必须匹配已复制descriptor当前归属。speed/type/maxpacket/interval/high-bandwidth规则与Host一致；基线不支持iso及high-bandwidth，transactions必须1，需要额外能力时明确Unsupported。绑定Disabled时可配置endpoint但不activate；只有完成SET_CONFIGURATION后对当前配置及默认alternate=0端点activate。SET_INTERFACE先拒绝受影响旧端点新提交、停止/quiesce并完成所有旧请求及callback，再配置并激活新alternate；准备失败stall控制请求并保持/恢复旧配置，恢复失败真实Unavailable。

ops中的configure_endpoint/activate_endpoint/deactivate_endpoint携带typed config/marker；plan携带完整config及flags，所以硬件知道MPS、interval、方向与short/ZLP，不靠私有注册表猜。bus reset先停旧generation端点并终结已接纳请求，清data-toggle/configuration/alternate、重新以新generation配置EP0（FS MPS由descriptor声明合法8/16/32/64，HS64）；EP0在Default即activate，其它端点到Configured才activate。SET_CONFIGURATION(0)、Disconnect、Disable清所有非EP0激活状态，必要时全部关闭；任何清理不得静默抹掉已预留terminal/callback。旧generation Start禁止，应用endpoint句柄不能越reset自动继续发送，需先Close/Release旧句柄，再在Default/Addressed重新OpenEndpoint准备当前generation；USB manager到Configured及当前active alternate后才activate，端点未激活Submit返回Unavailable。新句柄不复活旧Request，旧generation完成继续drain。

Default/Addressed/Configured/Suspended由框架维护。标准SET_ADDRESS在status阶段成功后应用；SET_CONFIGURATION/INTERFACE校验绑定并协调端点，不由class任意改变controller。未归属的class/vendor请求stall。SETUP事件产生一个有界control token，token在callback返回后仍有效，调用者必须Reply或Stall后Release。新SETUP/reset使旧token失效，未提交reply可Release，已提交reply需其Request terminal和drain后Release，Busy保留。无响应超过control期限框架stall并使token失效，不无限阻塞EP0。

Reply数据方向与setup/wLength匹配，长度≤wLength，框架自动控制合法short/ZLP及status；Submit拒绝不消费token，OK消耗该次reply权，不能重复reply。OUT class请求由框架先收data再通知需回复状态，事件额外数据必须通过受控请求/lease扩展交付，首版无OUT data class请求时明确stall，不能把setup.callback里的裸指针当长期data。Reset终结旧请求Cancelled/领域reset，Disconnect终结Removed；bus generation隔离旧completion。

Disable先断开对host的可见连接、停止新请求，quiesce endpoints并drain回调；Timeout保持Disabling和借用，不允许改descriptor或re-enable。成功后回Disabled，既有endpoint句柄可close/release后重新配置。Close还等待control token全部Release，避免class context悬空。dispatcher callback只query/Submit/Stall，不同步等待自身退出。

```mermaid
flowchart LR
  B[Disabled绑定描述/class/端点] --> E[Enable]
  E --> C[标准控制框架/类setup token]
  C --> P[端点请求/prepare]
  P --> T[实际包完成/terminal]
  E --> D[Disable停止/回调drain]
```

## DT/BSP与验收

```c
os_result os_usb_device_backend_report_setup(os_descriptor_id device,
  const os_usb_setup *setup, uint32_t bus_generation);
os_result os_usb_device_backend_report_bus(os_descriptor_id device,
  uint32_t event_kind, uint32_t bus_generation);
```

setup报告由框架复制并建立control token；backend不直接持有应用token。bus event kind为reset/suspend/resume/disconnect对应公开事件kind，框架处理状态与generation；Configured来自协议控制状态，不由BSP凭空报告。EP0 status及address/configuration实际操作需以下typed hook，作为ops同一owner的方法：

```c
os_result os_usb_device_backend_apply_address(os_descriptor_id device,
  uint32_t address);
os_result os_usb_device_backend_set_halt(os_descriptor_id device,
  uint32_t endpoint_address, uint32_t halted);
```

address0..127仅框架在线路status完成后调用，halted0/1，不向应用公开硬件控制旁路。

binding `os,usb-device-v1`：controller/PHY、clock/reset/pin/IRQ/power、VBUS detect、speed、VID/PID/bcdDevice、字符串descriptor profile、endpoint/request/control-token容量、DMA routes/pools。role固定device；双角色切换属于platform transaction，先关闭当前角色及全部子对象，不能两个框架同时操作PHY。

BSP只管理EP0/endpoint硬件、packet进度、reset/suspend和quiesce。框架管理wire校验、class路由、复制和生命周期。验收涵盖descriptor复制/布局、set-address时机、short/ZLP、reset与reply竞争、失效token可Release、Disable Timeout不能重绑定、完成一次、host断连后buffer归还及所有context屏障。

## 实施落点与专业 Backend 契约

拟定头为 `include/nuttx/typed/usb-device.h` 与 `include/nuttx/typed/backend/usb-device.h`；框架实现 `drivers/typed/usb-device/`；芯片实际操作放 `arch/<arch>/<chip>/typed/`，板级资源实例和连接放board目录。这里只规定契约，尚未创建这些源码。

```c
 typedef struct {
  os_abi_header abi;
  os_request_id marker;
  os_epoch report_epoch;
  uint32_t route;
  uint32_t direction;
  uint8_t *cpu_bytes;
  uint32_t length_bytes;
  os_dma_mapping_info dma;
  os_usb_device_endpoint_config endpoint;
  uint32_t endpoint_address;
  uint32_t transfer_type;
  uint32_t bus_generation;
  uint32_t flags;
} os_usb_device_backend_plan;
 typedef struct {
  os_request_id marker;
  os_result status;
  uint64_t completed_units;
  uint64_t uncertain_units;
  uint32_t notice_kind;
  uint32_t unit_kind;
} os_usb_device_backend_notice;
 typedef struct {
  os_abi_header abi;
  os_result (*describe)(void *context, os_usb_device_caps *out);
  os_result (*initialize)(void *context, os_descriptor_id descriptor);
  os_result (*start)(void *context, const os_usb_device_backend_plan *plan);
  os_result (*request_stop)(void *context, os_request_id marker);
  os_result (*configure_endpoint)(void *context, const os_usb_device_endpoint_config *config);
  os_result (*activate_endpoint)(void *context, uint64_t endpoint_marker);
  os_result (*deactivate_endpoint)(void *context, uint64_t endpoint_marker, os_deadline deadline);
  os_result (*set_connected)(void *context, uint32_t connected);
  os_result (*apply_address)(void *context, uint32_t address);
  os_result (*set_halt)(void *context, uint32_t endpoint_address, uint32_t halted);
  os_result (*shutdown)(void *context);
} os_usb_device_backend_ops;
 os_result os_usb_device_backend_register(os_descriptor_id descriptor,
  const os_usb_device_backend_ops *ops, void *context);
 os_result os_usb_device_backend_report(os_descriptor_id descriptor,
  const os_usb_device_backend_notice *notice);
```

ops/context注册后保持有效至实例关闭、所有IRQ与报告drain及解绑。initialize消费已规范化descriptor ID，资源lease已由框架取得，不在backend重新解析DT。Start立即接纳或拒绝，不等待操作完成；失败须确认硬件从未访问payload，若已开始则必须走接纳/报告/停止契约。plan和有界packet表由框架保存到quiesce，后端不能保存caller临时描述指针。route=1 PIO、2 IRQ、3 DMA；direction=0无数据、1 TX、2 RX。PIO/IRQ使用cpu_bytes，DMA仅使用平台owner的os_dma_mapping_info中bus_address/length/master/path，dma字段非DMA时为零，不能把bus address强转CPU指针。report_epoch必须等于准备时现役报告，旧epoch禁止启动。

notice_kind=1 progress、2 operation-complete、3 hardware-quiesced；每个marker的累计进度单调且不超计划范围。Complete只提供业务完成证据，归还buffer仍需该buffer相关bus master/IRQ已经quiesced；可在一次实际硬件停止后依次上报两种notice，不能把HAL OK等同quiesce。request_stop OK仅接纳停止意图，必须报告quiesce；不支持立即abort也要在自然完成后报告。ISR report只写有界预留记录，不分配堆、不cache操作、不调用应用。框架拥有cache/copy-back、结果仲裁和唯一terminal，backend不销毁Request或lease。

Backend notice的unit_kind与本家族公共完成单位对应：SDMMC/block为完整block（1）；MTD为byte（1）或erase-block（2）；Ethernet为完整packet（1）；USB为byte（1）且iso各包另按plan packet表保留；Display为latch（1）或surface-idle（2）；Camera为完整frame（1）；Audio为完整sample-frame（1）。不可证实的进度不捏造。Display latch notice不能生成surface-idle；Camera/Audio一循环只能把已实际停止访问的buffer移交lease，producer用新的Free buffer重新start，避免持续DMA覆盖交付数据。

输出规则：能力输出由调用者提供abi容量/major；版本不符不改输出。专业typed Request GetResult校验公共family_operation，方法OK时交付terminal，其状态位于completion.result；Pending/Timeout保持out不变。同步数据操作交付完整terminal时返回该terminal结果，out.completion.result与其一致；同步参数/能力/接纳前失败遵循公共唯一权威：有效且版本兼容的专业out初始化为completion.request_id=0、completion.result=本次错误、所有有效量/lease为0或NULL，不保留上次进度；out自身指针/容量/版本不合法时不得写入。typed查询Pending/Timeout及其他方法失败仍保持out不变。Close与Release沿公共语义，查询不等待IRQ；阻塞方法仅线程上下文，callback只用非阻塞Submit/query/归还lease。


配置/enable/reset/halt等backend control hook由框架线程在资源与状态验证后调用，bool参数0/1；Busy保留现役状态，失败不得假装已配置。control hook OK只表示控制动作已完成；controller reset/stop若需要等待硬件静止，以专业report证明才通过生命周期屏障；endpoint deactivate例外采用上述同步OK静止证据，错误/Timeout不通过屏障。禁用不主动回收AppLease。shutdown仅在所有plan、IRQ、callback和lease不再访问该实例后调用。describe/get_geometry只返回真实能力，不修改硬件；报告与DT冲突时不进入Ready。

DP-04能力编码补充：USB caps.capability_mask bit0为high-bandwidth periodic transactions；其余首版0。Device基线该bit必须0；Host未声明则拒绝transactions>1。configure_endpoint失败保持未激活；activate失败不允许Start；deactivate_endpoint(context, endpoint_marker, deadline)成功返回OK即该marker及其generation的全部硬件访问/IRQ已静止，包括无在途Request的端点；不需额外endpoint notice。Timeout/失败保留端点及父实例引用，处于Stopping且禁止新Start，可用同marker再次deactivate；不得宣称已经inactive或复用其资源。已接纳Request仍各自通过公共terminal/callback仲裁完成一次，不因该屏障丢弃记录。

Reset后reopen具体规则：不可变绑定class recipes保留；当前实际speed已知时，OpenEndpoint核对该speed下descriptor/MPS/transactions/interval和configuration/interface/alternate归属，Unsupported组合拒绝不创建句柄。Disabled阶段实际speed未定只建立recipe并校验全部允许speed描述，reset观测speed后由manager选对应配置；Default/Addressed创建仅inactive硬件配置，不启动数据端点。EP0由manager在reset自动配置/激活，不等待应用reopen。SET_CONFIGURATION选定配置时仅激活该configuration、alternate0的已准备端点；尚未准备的端点保持不可用，class可在Configured按当前active recipe打开，manager验证后立即激活。旧句柄关闭与新句柄打开按实际generation隔离，同一recipe同generation不能重复Open。

## 详细实施规格：EP0 管理与 device 生命周期

现有 `include/nuttx/usb/usbdev.h` 的 usbdev/endpoint/request/class 接线以及 `drivers/usbdev/` 的类实现是迁移点；拟议 `drivers/typed/usb-device/device.c` 管 Session/role，`ep0.c` 管标准请求/token，`endpoint.c` 管数据请求，`device_internal.h` 存内部表，Kconfig 由 drivers/Kconfig 纳入，Make.defs 由 drivers/Makefile include，CMake 沿现有子目录自动发现。旧 usbdev class callback 必须经 typed class 适配后走统一 dispatcher，不能同时向同一控制器注册旧 class 和 typed owner。

Device 记录 Disabled/Default/Addressed/Configured/Suspended/Disabling、bus generation、配置/alternate、descriptor 固定副本和 token 表。Endpoint 记录归属 tuple(configuration,interface,alternate,address)、endpoint_marker、active、FIFO；token 记录 generation、setup 副本、绝对期限、Pending/Replied/Stalled/Invalid、reply request 引用及 callback 引用。控制 reply 的终态只在 core Request，token 不另产生一次完成。

容量由 profile 的 descriptor bytes B、endpoint E（含 EP0）、request Q、control token C、setup report 槽 S 给出；EP0 留一个专用内部控制 request，不能被数据 endpoint 占满。descriptor 在 BindClass 一次复制，超过 B 返回 NoMemory 且保留旧绑定；token 池满时当前 class/vendor SETUP stall，不覆盖旧 token，标准请求仍由预留 EP0 管理槽处理。setup 事件已承诺 callback 必须有可靠派发预留；没有预留就不创建 token。数据 FIFO 每端点上限 Qe、总数<=Q；所有 payload/mapping 容量来自同一平台 pool，禁止 malloc 扩容或 DMA 失败转 IRQ。

锁顺序为 registry 引用→device gate；token/endpoint 表只用该 gate。标准请求状态切换和 bind/enable/disable 用 core control guard；backend 调用、provider/cache、等待与 callback 均在 gate 外。EP0 下一条 SETUP 可使旧 token Invalid，但旧已接纳 reply 的 mapping 仍要 request_stop/quiesce 后回收。ISR 不能 stall 同时释放正在使用的 request 描述。

| Public 方法（os_usb_ 前缀） | 实施路径 | backend |
|---|---|---|
| device_open/device_get_caps | role=device、能力/固定依赖 | describe/initialize |
| device_bind_class | Disabled、无旧 endpoint/token；检查并复制 descriptor | 无硬件副作用 |
| device_subscribe | core subscription | report_bus/report_setup 只排事件 |
| device_open_endpoint | 归属检查、预留 E/Qe、静止配置；配置未选中不 activate | configure_endpoint |
| device_enable | 校验绑定/EP0→建立当前 generation→接上 pull-up | activate_endpoint/set_connected(1) |
| device_endpoint_submit/device_request_get_result | Active 且当前代，copy 描述、core 接纳/结果 | start/report |
| control_submit_reply | Pending token 单次消费 reply 权；绑定 core request | start EP0 data/status |
| control_stall/control_release | stall 终结 reply 权；无在途请求/派发引用才释放 token | set_halt(EP0) |
| device_disable | 接纳屏障→断开→停止端点→drain→Disabled | set_connected(0)/request_stop/deactivate_endpoint |
| device_endpoint_close/device_endpoint_release | 停止/drain 后释放槽，保留未释放结果 | request_stop/deactivate_endpoint |
| device_close/device_release | Disable 后等待子对象/token 生命周期屏障 | shutdown |
| device_backend_register/report/report_setup/report_bus | 注册和报告复制；按 generation 路由 | 无直接应用调用 |
| device_backend_apply_address/device_backend_set_halt | 内核唯一控制入口；不另注册 owner | 对应 ops.apply_address/set_halt |

标准 EP0 顺序为 SETUP→验证 recipient/value/index/length→准备 data（如有）→status→提交地址/配置变化；SET_ADDRESS 必须 status 完成后 apply_address。SET_CONFIGURATION/SET_INTERFACE 涉及端点准备时，先预检全部槽/描述，再停旧端点并配置新端点，成功才允许 status 成功及更新可见状态；失败 stall，恢复不了旧配置则 Unavailable 并断开，不能返回成功配置。Reset 先使旧代 endpoint/token 不再接纳，再停数据传输、drain，清地址/configuration/alternate，配置新代 EP0；旧句柄不能自动复活。Suspend 保留当前 configuration 并停止不可继续的活动，resume 恢复时核对 generation；disconnect 按 Removed 路径，不当成普通 suspend。

role 切换交 platform 闭包事务：Disabled 不是可立即换 role 的充分条件，还要 token、endpoint、IRQ、callback 和 mapping 全部 drain。控制器 DMA 唯一 prepare/finish owner 是平台，device 后端不能重复 cache/unmap。Close 超时保留 descriptor/class context/token backing；新 SETUP 不得让 callback 仍持有的 token 槽复用。

| 验收序列（未运行） | 必须观察 |
|---|---|
| 正常 GET_DESCRIPTOR、SET_ADDRESS、SET_CONFIGURATION、数据 IN/OUT | 地址在 status 后生效；未 Configured endpoint Submit Unavailable |
| 新 SETUP 抢占旧 reply、同时 reset | 旧 token Invalid，旧 request 一次终态，旧 payload 在 quiesce 前不回收 |
| C 个 token 均未归还 | 新 class 请求 stall；旧 token 不变；标准 EP0 仍可处理 |
| 配置端点中途失败 | 不报告 Configured；恢复旧配置或真实断开，不留半套 Active |
| Disable Timeout、随后 release token/硬件停止 | 期间不能 re-enable；静止与 drain 后 Disable/Close 可完成 |

### 公共实现约束与交接

本章内部记录不是新增 ABI。所有配置/enable/disable/stop 控制统一进入 `core/05-request-event-lifecycle.md` 的 control guard；公开 Request、Subscription、结果及可靠派发槽复用 core，不实现第二套终态/关闭计数。每个在途 plan 使用 core 已预留 report/completion 槽；progress 可合并，operation-complete/quiesced 不能被提示事件挤掉。产品预算在 Host profile 归一化后确定，以上字母是预算量说明而非新增配置字段；生成工具将其映射到平台描述已有 pool/capacity 配置。缺少必需容量或硬件能力时拒绝实例 Ready，不在运行时猜默认值。

拟议家族目录由 `drivers/typed/Kconfig`、`drivers/typed/Make.defs`、`drivers/typed/CMakeLists.txt` 接入既有 drivers/libdrivers；SoC 首板后端在 `modules/soc/st/stm32/h7/h723/native/typed/`，公共 header 保持 chip-neutral。实施验收用例落于 `nuttx/tests/typed/` 的 Host C 契约检查及 `apps/testing/typed/` 的 MCU 场景；上表只定义输入序列和预期，不代表已实现或已运行。Close/停止超时、报告与取消竞争、lease 最后归还均须用确定性后端控制时间点，再由板级证据证明真实 DMA/线路/扫描静止。
