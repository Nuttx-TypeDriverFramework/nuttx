# USB Host：动态设备、接口与端点

Contract version：1.0。状态：产品设计候选，尚未批准实施。

Host controller是静态资源；USB device/interface/endpoint是同registry中的动态实例。

## Host具名endpoint到本专业的映射

公共Host签名及resource选择唯一归[Host §2/§4/§9.2](../tooling/01-host-platform-config-compiler.md)，本页只拥有专业输入/运行算法/能力与生命周期，不复制公共C#类型或root登记表。以下是全资源覆盖边界，不表示全部芯片/器件已支持；实际instance没有的资源不虚构：

Named controller/port Enable with owner static recipe/profile.

C/R/P/V/S/I/D/M+B PHY/VBUS/overcurrent/role wiring.

Actual role/speed/PHY/48MHz-or-other exact required clock per chip; dynamic endpoints are enumeration, not fake static Board endpoints.

Board只编写实际PCB/部件/source/线路与允许profile，产品Enable只记录该专业的合法业务选项，enabled集合才展开并合并完整共享闭包。配置字段分immutable fact、Board/package选择、product/runtime专业选项；变更phase由原owner规定。已批准ROOT/NESTED/NONE/runtime-only分类仍以[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)及本页默认recipe为准，不因Host endpoint存在创造新root或假adapter。Load纯验证；activation按实际reset/power/clock/pins/IRQ/DMA顺序prepare/apply/Observe，IRQ仅backend准备好后unmask。运行/重配/stop仍遵本页及core的实际quiesce、失败保留与反序释放，不允许HAL_OK代替Ready。

## 默认profile与GenericOpen初始化

分类与canonical投影见[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)，本页拥有专业验证及初始化recipe。本接口 profile为NONE；不安装算法/操作默认。

NONE，校验平台资源与容量，枚举由原host服务状态机启动，Open不编造endpoint；f17/f18使用本次枚举冻结metadata。

安装配置与执行运行操作分开；Query不重复初始化。全部必需默认/连接/transport/资源和配额须发布前验证完毕，不能以全零options试开，或在缺容量时静默补值。

## C 契约

公共ABI/Request/生命周期引用 core/01-c-api-contract.md。USB协议字段与C布局分离：setup按明确定义的8byte wire格式编码，绝不memcpy普通结构。

```c
typedef struct os_usb_host_session os_usb_host_session;
typedef struct os_usb_interface_session os_usb_interface_session;
typedef struct os_usb_endpoint_session os_usb_endpoint_session;
typedef struct os_usb_iso_submit_options os_usb_iso_submit_options;
typedef struct {
  os_abi_header abi;
  uint32_t speed_mask;
  uint32_t capability_mask;
  uint32_t transfer_type_mask;
  uint32_t max_transfer_bytes;
  uint32_t max_iso_packets;
} os_usb_host_caps;
typedef struct {
  os_device_id device_id;
  uint64_t generation;
  uint16_t vendor_id;
  uint16_t product_id;
  uint8_t address;
  uint8_t speed;
  uint8_t configuration;
  uint8_t reserved;
} os_usb_device_info;
typedef struct {
  uint8_t request_type;
  uint8_t request;
  uint16_t value;
  uint16_t index;
  uint16_t length;
} os_usb_setup;
typedef struct {
  os_abi_header abi;
  uint8_t endpoint_address;
  uint8_t transfer_type;
  uint16_t max_packet_bytes;
  uint32_t interval_microframes;
  uint32_t max_transfer_bytes;
} os_usb_endpoint_info;
typedef struct {
  os_abi_header abi;
  uint8_t *buffer;
  uint32_t length_bytes;
  uint32_t flags;
} os_usb_transfer;
typedef struct {
  uint32_t offset_bytes;
  uint32_t requested_bytes;
} os_usb_iso_packet;
typedef struct {
  uint32_t actual_bytes;
  os_result status;
} os_usb_iso_packet_result;
typedef struct {
  os_completion_header completion;
  uint32_t actual_bytes;
  uint32_t packet_count;
} os_usb_transfer_result;
typedef struct {
  uint32_t kind;
  uint32_t reserved;
  os_usb_device_info device;
} os_usb_topology_event;
typedef void (*os_usb_host_completion)(void *context, os_request_id id,
  const os_usb_transfer_result *result);
typedef void (*os_usb_topology_callback)(void *context,
  const os_usb_topology_event *event);
os_result os_usb_host_open(const char *path, uint32_t open_flags,
  os_usb_host_session **out);
os_result os_usb_host_get_caps(os_usb_host_session *host, os_usb_host_caps *out);
os_result os_usb_host_subscribe_topology(os_usb_host_session *host,
  os_usb_topology_callback callback, void *context, os_subscription **out);
os_result os_usb_host_get_device(os_device_id device, os_usb_device_info *out);
os_result os_usb_open_interface(os_device_id device, uint32_t interface_number,
  os_usb_interface_session **out);
os_result os_usb_set_alternate(os_usb_interface_session *interface,
  uint32_t alternate, os_deadline deadline);
os_result os_usb_open_endpoint(os_usb_interface_session *interface,
  uint32_t endpoint_address, os_usb_endpoint_session **out);
os_result os_usb_endpoint_get_info(os_usb_endpoint_session *endpoint,
  os_usb_endpoint_info *out);
os_result os_usb_host_control_submit(os_usb_interface_session *interface,
  const os_usb_setup *setup, const os_usb_transfer *transfer,
  const os_submit_options *options, os_usb_host_completion completion,
  void *context, os_request **out);
os_result os_usb_endpoint_submit(os_usb_endpoint_session *endpoint,
  const os_usb_transfer *transfer, const os_submit_options *options,
  os_usb_host_completion completion, void *context, os_request **out);
os_result os_usb_endpoint_submit_iso(os_usb_endpoint_session *endpoint,
  const os_usb_transfer *transfer, const os_usb_iso_packet *packets,
  uint32_t packet_count, const os_usb_iso_submit_options *options,
  os_usb_host_completion completion, void *context, os_request **out);
os_result os_usb_host_request_get_result(os_request *request,
  os_usb_transfer_result *out);
os_result os_usb_host_request_get_iso_results(os_request *request,
  os_usb_iso_packet_result *results, uint32_t capacity, uint32_t *out_count);
os_result os_usb_endpoint_clear_halt(os_usb_endpoint_session *endpoint,
  os_deadline deadline);
os_result os_usb_endpoint_close(os_usb_endpoint_session *endpoint, os_deadline deadline);
os_result os_usb_endpoint_release(os_usb_endpoint_session *endpoint);
os_result os_usb_interface_close(os_usb_interface_session *interface, os_deadline deadline);
os_result os_usb_interface_release(os_usb_interface_session *interface);
os_result os_usb_host_close(os_usb_host_session *host, os_deadline deadline);
os_result os_usb_host_release(os_usb_host_session *host);
```

speed=1 low、2 full、3 high；speed_mask对应bit0..2。type=0 control、1 iso、2 bulk、3 interrupt，mask对应bit。USB operation0x0101 control、0x0102 endpoint、0x0103 iso；detail0x0101 stall、0x0102 babble、0x0103 transaction、0x0104 missed frame、0x0105 invalid descriptor。topology kind1 attach、2 ready、3 detach。Address 1..127，configuration 1..255；接口/alternate 0..255，endpoint address合法direction bit7与number0..15，其余位0。

transfer flags bit0 ALLOW_SHORT、bit1 SEND_ZLP，其余0。IN短包若ALLOW_SHORT成功且actual为实际长度，否则领域错误；OUT SEND_ZLP只对bulk且length为max-packet整数倍有效。length=0允许ZLP/control无data，buffer此时可null。control方向由setup.request_type bit7确定，setup.length必须等于transfer.length且≤65535。iso packets offset+requested checked包含于buffer、互不重叠，packet_count1..caps上限；每包结果保存Request中到Release，失败包actual仅真实有效部分，overall actual为有效包byte之和。配置descriptor长度/端点地址/类型/带宽在枚举时校验，不能信任不完整外部descriptor。

## 状态、调度与寿命

```c
typedef struct {
  os_abi_header abi;
  uint64_t endpoint_marker;
  uint64_t device_generation;
  uint32_t device_address;
  uint32_t speed;
  uint32_t endpoint_address;
  uint32_t transfer_type;
  uint32_t max_packet_bytes;
  uint32_t transactions_per_microframe;
  uint32_t interval_microframes;
  uint32_t reserved;
} os_usb_host_endpoint_config;
struct os_usb_iso_submit_options {
  os_submit_options common;
  uint64_t first_microframe;
  uint32_t schedule_mode;
  uint32_t reserved;
};
os_result os_usb_host_get_microframe(os_usb_host_session *host,
  uint64_t *out_microframe);
```

endpoint_marker非0且在该endpoint关闭/所有报告drain前唯一；generation隔离枚举地址复用。max_packet_bytes来自descriptor低11位并按speed/type合法范围检查；high-speed interrupt/iso的transactions来自wMaxPacketSize高位（1..3），其它传输必须1，不接受保留编码。interval统一125µs microframe：HS interrupt/iso=2^(bInterval-1)，合法bInterval1..16；FS iso=8×2^(bInterval-1)，FS/LS interrupt=8×bInterval（1..255）；非periodic interval=0。低速不允许bulk/iso。每产品声明支持high-bandwidth transactions的能力，无此能力而descriptor需要>1时Unsupported，不偷偷减少包数。

Host维护从controller frame计数展开的单调64位microframe epoch，处理硬件回绕；HS精度1，FS/LS只在8倍边界调度。失去时基连续性（controller reset/suspend后不可证明）终结旧periodic请求，创建新的时基generation，不以截断11bit/14bit值直接比较期限。iso schedule_mode=0 ASAP（first_microframe要求0，由框架选不早于controller安全提前量的槽位），1 ABSOLUTE（first必须在该时基未来且满足endpoint interval及预留带宽）；reserved0。接纳时固定first_microframe，每包目标=first+i×interval，checked64位计算；missed slot单独失败，不补排为后续bulk。实际选择的first存于Request，以typed结果的补充查询返回。

```c
os_result os_usb_host_request_get_schedule(os_request *request,
  uint64_t *out_first_microframe);
```

ops增加configure_endpoint(context,const os_usb_host_endpoint_config*)、activate_endpoint(context,endpoint_marker)、deactivate_endpoint(context,endpoint_marker,deadline)三hook（实际签名见下述ops）。configure只在endpoint静止时；activate才可Start；deactivate为普通管理线程的同步硬件静止屏障：OK即该endpoint相关DMA/IRQ全部停止，才可修改/移除配置，不依赖不存在的endpoint-idle notice。framework把完整config及transfer flags、iso first_microframe送到每个plan，不让薄BSP自行从应用结构推测。flags遵循ALLOW_SHORT/SEND_ZLP公开位；后端真实短包/ZLP报告，框架据flags裁定终态。

枚举先为address0的EP0创建独占config：low-speed MPS8，full-speed初始MPS8，high-speed MPS64；先获取足够device descriptor识别bMaxPacketSize0，校验合法值，再静止EP0并更新MPS。SET_ADDRESS在旧address0完成status后静止并更新device_address为分配地址，再取完整descriptor/配置。同一port枚举address0串行，不能让两个设备同时占用默认地址。class OpenEndpoint据当前alternate descriptor配置并激活；SetAlternate先关闭旧端点、确认quiesce及旧generation终态/drain，再发协议切换和配置新端点，失败不保留一套假活跃endpoint。Detach清旧generation所有端点；已接纳完成记录及callback不能丢。

Host负责VBUS、port reset、地址/descriptor/配置枚举；class driver消费interface和endpoint。接口独占claim，不让两个class更改同一alternate。SetAlternate必须无活动endpoint，请先close/release，否则Busy。endpoint0 control通过接口访问，框架限制recipient与配置权，不能任意重设device address/configuration破坏其它接口。

接纳时复制setup/transfer/iso描述，payload借用到terminal，COPY_TX只支持纯OUT非iso且按公共规则早归还源；IN拒绝。同步ClearHalt到协议完成、toggle恢复才成功；stall不自动重发可能产生重复OUT。iso按frame schedule，过期frame报告失败而非延期成普通bulk。dispatcher交付一次completion；IRQ只报告controller进度。所有GetResult按操作号验证。

Detach立即失效该generation，拒绝新操作，终结请求Removed并停止host访问旧buffer；重插使用新对象，旧Session不绑定新地址。接口Close先关端点，Host Close关闭所有子对象和callback；被关闭子句柄仍由调用者Release，不因父close悬空。Close Timeout保留所有借用与context。未释放terminal Request可在关闭后查询。

```mermaid
flowchart LR
  DT[静态host/PHY/VBUS] --> H[port枚举]
  H --> D[动态device generation]
  D --> I[claim interface]
  I --> E[endpoint带宽/队列]
  E --> R[prepare/实际packet完成/terminal]
```

## DT、BSP和验收

```c
os_result os_usb_host_backend_report_iso(os_descriptor_id host,
  os_request_id marker, uint32_t packet_index,
  const os_usb_iso_packet_result *result);
os_result os_usb_host_backend_report_port(os_descriptor_id host,
  uint32_t port_number, uint32_t connected, uint32_t speed);
```

packet_index<plan.packet_count，各packet只报告一次，先逐包报告再overall complete；result指针仅调用期间有效。port编号1..绑定port数，connected0/1，断开speed0；port通知不等于ready，框架完成枚举后才发布Ready动态实例。

binding `os,usb-host-v1`：controller、PHY、clock/reset/IRQ/power、VBUS regulator、overcurrent GPIO、supported-speeds、periodic-bandwidth预算、endpoint/request/iso-result容量、DMA routes/pools。动态USB descriptors不写进固定DTS，descriptor解析形成同registry动态节点。厂商执行port/transfer/stop，框架负责枚举、claim、带宽、buffer和生命周期；厂商不能在HAL callback直接调用class应用。

- control三阶段、短包/ZLP、stall恢复和iso逐包结果真实可验证。
- endpoint队列/带宽满立即拒绝，零completion且不借用。
- Detach与complete竞争一次terminal，无地址复用误送旧请求。
- alternate变更有活动endpoint时Busy，host关闭可drain所有孩子。
- 外部descriptor长度/引用错误不改变既有registry，功能不支持明确Unsupported。

## 实施落点与专业 Backend 契约

拟定头为 `include/nuttx/typed/usb-host.h` 与 `include/nuttx/typed/backend/usb-host.h`；框架实现 `drivers/typed/usb-host/`；芯片实际操作放 `arch/<arch>/<chip>/typed/`，板级资源实例和连接放board目录。这里只规定契约，尚未创建这些源码。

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
  os_usb_host_endpoint_config endpoint;
  uint64_t first_microframe;
  uint64_t timebase_generation;
  uint32_t first_raw_counter;
  uint32_t reserved_timebase;
  uint32_t transfer_flags;
  uint32_t schedule_mode;
  os_usb_setup setup;
  uint32_t device_address;
  uint32_t endpoint_address;
  uint32_t transfer_type;
  uint32_t packet_count;
  const os_usb_iso_packet *packets;
} os_usb_host_backend_plan;
 typedef struct {
  os_request_id marker;
  os_result status;
  uint64_t completed_units;
  uint64_t uncertain_units;
  uint32_t notice_kind;
  uint32_t unit_kind;
} os_usb_host_backend_notice;
 typedef struct {
  os_abi_header abi;
  os_result (*describe)(void *context, os_usb_host_caps *out);
  os_result (*initialize)(void *context, os_descriptor_id descriptor);
  os_result (*start)(void *context, const os_usb_host_backend_plan *plan);
  os_result (*request_stop)(void *context, os_request_id marker);
  os_result (*configure_endpoint)(void *context, const os_usb_host_endpoint_config *config);
  os_result (*activate_endpoint)(void *context, uint64_t endpoint_marker);
  os_result (*deactivate_endpoint)(void *context, uint64_t endpoint_marker, os_deadline deadline);
  os_result (*set_port_power)(void *context, uint32_t port, uint32_t enabled);
  os_result (*reset_port)(void *context, uint32_t port);
  os_result (*clear_halt)(void *context, uint32_t device_address, uint32_t endpoint_address);
  os_result (*shutdown)(void *context);
} os_usb_host_backend_ops;
 os_result os_usb_host_backend_register(os_descriptor_id descriptor,
  const os_usb_host_backend_ops *ops, void *context);
 os_result os_usb_host_backend_report(os_descriptor_id descriptor,
  const os_usb_host_backend_notice *notice);
```

ops/context注册后保持有效至实例关闭、所有IRQ与报告drain及解绑。initialize消费已规范化descriptor ID，资源lease已由框架取得，不在backend重新解析DT。Start立即接纳或拒绝，不等待操作完成；失败须确认硬件从未访问payload，若已开始则必须走接纳/报告/停止契约。plan和有界packet表由框架保存到quiesce，后端不能保存caller临时描述指针。route=1 PIO、2 IRQ、3 DMA；direction=0无数据、1 TX、2 RX。PIO/IRQ使用cpu_bytes，DMA仅使用平台owner的os_dma_mapping_info中bus_address/length/master/path，dma字段非DMA时为零，不能把bus address强转CPU指针。report_epoch必须等于准备时现役报告，旧epoch禁止启动。

notice_kind=1 progress、2 operation-complete、3 hardware-quiesced；每个marker的累计进度单调且不超计划范围。Complete只提供业务完成证据，归还buffer仍需该buffer相关bus master/IRQ已经quiesced；可在一次实际硬件停止后依次上报两种notice，不能把HAL OK等同quiesce。request_stop OK仅接纳停止意图，必须报告quiesce；不支持立即abort也要在自然完成后报告。ISR report只写有界预留记录，不分配堆、不cache操作、不调用应用。框架拥有cache/copy-back、结果仲裁和唯一terminal，backend不销毁Request或lease。

Backend notice的unit_kind与本家族公共完成单位对应：SDMMC/block为完整block（1）；MTD为byte（1）或erase-block（2）；Ethernet为完整packet（1）；USB为byte（1）且iso各包另按plan packet表保留；Display为latch（1）或surface-idle（2）；Camera为完整frame（1）；Audio为完整sample-frame（1）。不可证实的进度不捏造。Display latch notice不能生成surface-idle；Camera/Audio一循环只能把已实际停止访问的buffer移交lease，producer用新的Free buffer重新start，避免持续DMA覆盖交付数据。

输出规则：能力输出由调用者提供abi容量/major；版本不符不改输出。专业typed Request GetResult校验公共family_operation，方法OK时交付terminal，其状态位于completion.result；Pending/Timeout保持out不变。同步数据操作交付完整terminal时返回该terminal结果，out.completion.result与其一致；同步参数/能力/接纳前失败遵循公共唯一权威：有效且版本兼容的专业out初始化为completion.request_id=0、completion.result=本次错误、所有有效量/lease为0或NULL，不保留上次进度；out自身指针/容量/版本不合法时不得写入。typed查询Pending/Timeout及其他方法失败仍保持out不变。Close与Release沿公共语义，查询不等待IRQ；阻塞方法仅线程上下文，callback只用非阻塞Submit/query/归还lease。


配置/enable/reset/halt等backend control hook由框架线程在资源与状态验证后调用，bool参数0/1；Busy保留现役状态，失败不得假装已配置。control hook OK只表示控制动作已完成；controller reset/stop若需要等待硬件静止，以专业report证明才通过生命周期屏障；endpoint deactivate例外采用上述同步OK静止证据，错误/Timeout不通过屏障。禁用不主动回收AppLease。shutdown仅在所有plan、IRQ、callback和lease不再访问该实例后调用。describe/get_geometry只返回真实能力，不修改硬件；报告与DT冲突时不进入Ready。

DP-04能力编码补充：USB caps.capability_mask bit0为high-bandwidth periodic transactions；其余首版0。Device基线该bit必须0；Host未声明则拒绝transactions>1。configure_endpoint失败保持未激活；activate失败不允许Start；deactivate_endpoint(context, endpoint_marker, deadline)成功返回OK即该marker及其generation的全部硬件访问/IRQ已静止，包括无在途Request的端点；不需额外endpoint notice。Timeout/失败保留端点及父实例引用，处于Stopping且禁止新Start，可用同marker再次deactivate；不得宣称已经inactive或复用其资源。已接纳Request仍各自通过公共terminal/callback仲裁完成一次，不因该屏障丢弃记录。Host iso GetSchedule在Request接纳后即可查询实际排定first_microframe；失败不改out，非iso Request TypeMismatch。

## 详细实施规格：枚举、端点调度及断连回收

### 真实集成点与文件职责

现有 `include/nuttx/usb/usbhost.h`、`drivers/usbhost/usbhost_enumerate.c`、`drivers/usbhost/usbhost_registerclass.c` 是枚举/类绑定迁移点，`arch/arm/src/stm32h7/stm32_usbhost.c` 是 controller 首板参考。拟议 `drivers/typed/usb-host/host.c`、`enumerate.c`、`endpoint.c`、`host_internal.h` 分别负责 controller Session、标准控制序列、传输与内部表；Kconfig 由 drivers/Kconfig 纳入，Make.defs 由 drivers/Makefile include，CMake 沿现有子目录自动发现。既有 class 必须迁移到本章 interface/endpoint API，不能把旧 usbhost_driver_s 和 typed 后端同时挂到同一 controller。普通存储/网络服务由 class 上层保留，其底层对象使用统一 registry。

### 内部记录与固定预算

Host 保存 port 表、地址 bitmap、默认地址枚举串行队列、microframe 扩展值/时基 generation。Device 保存 port、generation、address、descriptor blob 引用、interface 表及枚举状态。Interface 保存 claim owner/alternate；Endpoint 保存 endpoint_marker/config、Active/Halted/Closing、带宽预留、请求 FIFO。Request 附件保存复制的 setup/transfer、iso packet 表、逐包结果/完成 bitmap、first_microframe，不另设终态机。

绑定提供设备数 N、接口总数 I、端点总数 E（含枚举 EP0）、descriptor 总预算 B、每设备 descriptor 上限 Bd、每端点队列上限 Qe、全局 Request Q、iso 每请求上限 P。要求 E 至少覆盖所配 port 的枚举 EP0；控制枚举保留一套 request/EP0/descriptor 头暂存槽，不被 class 数据占用。iso 结果预算为 Qiso*P*sizeof(result)，Qiso 是 Q 内明确保留的 iso slot 数，不另增 Q；descriptor 使用 B 的固定分块池，单设备不得超过 Bd。设备/接口/descriptor 耗尽时该次枚举失败并回收地址，不发布 Ready；endpoint/Request 满时 Submit Busy 或 Open NoMemory；带宽不足 Unsupported/资源冲突按公共结果归类，绝不降级成 bulk。模式由平台固定，DMA 分配失败不能改 PIO。

registry 短期引用→host family gate，gate 下只改表；endpoint 不另嵌套 mutex，均受 host gate 保护。控制枚举/alternate/clear-halt 用 core control guard 固定 generation，退出 gate 后调用 backend/等待，重新入 gate 检查 detach。report ISR 只写预留槽；dispatcher、class、registry 发布和 provider 调用不持 host gate。默认地址0事务在同一 bus/controller 串行，即使两个 port 同时 attach 也不并行 SET_ADDRESS。

### 完整操作覆盖

符号按本章前缀 os_usb_；backend 前缀 os_usb_host_backend_。

| Public 方法 | 实施行为 | backend 及结果 |
|---|---|---|
| host_open/host_get_caps | 引用固定 role/controller；初始化 port 管理 | describe/initialize/set_port_power |
| host_subscribe_topology/host_get_device | core 订阅及当前 generation 快照 | report_port 驱动 attach/detach |
| open_interface | Ready device 独占 claim；descriptor 引用 | 无 |
| set_alternate | 要求旧 endpoint 已 close/release；带宽预检→控制请求→发布 alternate | start；失败保留可证明的旧配置，否则 Unavailable |
| open_endpoint/endpoint_get_info | 按当前 descriptor 预留槽/带宽，配置后激活 | configure_endpoint/activate_endpoint |
| host_control_submit | 复制 setup，EP0 FIFO 串行 setup/data/status | start/report |
| endpoint_submit/endpoint_submit_iso | 固定 payload/队列/iso 结果槽后接纳 | start/report/report_iso |
| host_get_microframe/host_request_get_schedule | 读取时基/接纳时选定 schedule | 不现场读取寄存器 |
| host_request_get_result/host_request_get_iso_results | core terminal 及只读结果附件 | 无 |
| endpoint_clear_halt | 暂停端点接纳；标准 CLEAR_FEATURE 成功后恢复 toggle | clear_halt，失败不自动重试 OUT |
| endpoint_close/endpoint_release | 拒绝新请求→stop→deactivate→drain；Release 后放带宽/槽 | request_stop/deactivate_endpoint |
| interface_close/interface_release | 按子端点逐一关闭；释放 claim 时无活跃子对象 | 复用端点路径 |
| host_close/host_release | 各代设备撤销 Ready、停止所有 endpoint、关 port、drain | set_port_power(0)/shutdown |
| backend_register/report/report_iso/report_port | 校验当前 descriptor/marker，复制事实到有界槽 | 不直接调用 class |

枚举确定序列：port attach→稳定检测/供电延时（profile）→reset_port→address0 EP0→读 device 前8字节→静止改 MPS→SET_ADDRESS status→静止改 address→完整 device/config descriptor→验证总长/逐项 bLength/引用→选择 profile 允许配置→SET_CONFIGURATION→发布 Ready。所有等待使用本次枚举绝对期限；没有完整 descriptor 或支持配置时不进入 Ready。分配地址后失败，先停 EP0 及 drain，再清地址 bitmap。每个步骤恢复检查 generation；detach 后不得继续下一步。

Detach 的线性化点是 gate 内把 Device 标 Removed/递增 port generation；随后拒绝新提交，所有已接纳 Request 交 core Removed 仲裁并逐 marker stop。即使先得到 Removed 业务结果，buffer 必须等 quiesce 才结束借用。deactivate_endpoint OK 才可归还硬件通道/带宽；Timeout 保留 Closing/地址对应旧代记录，禁止复用其硬件通道。父 Close 可关闭孩子但不替应用 Release 句柄，旧结果可查询。role 切换仅 platform 事务可做，等待整个旧 role 闭包静止及对象归还后才初始化另一 role。

### 验收预期（未执行）

| 序列 | 断言 |
|---|---|
| 两个 port 同时插入 | address0 串行，最终地址不同，Ready 在 SET_CONFIGURATION 后 |
| descriptor 截断/池满/不支持 high-bandwidth | 无 Ready、无泄漏；其它已枚举设备继续工作 |
| iso 一包 missed、其余成功 | 各包结果固定，actual 为有效字节之和，不补发 missed 包 |
| detach 与 complete 同一时刻，随后重插同地址 | 唯一 terminal，旧请求不接收新代报告，旧 buffer 不早还 |
| deactivate Timeout 后 role switch | 保留旧 role 资源，新 role 不初始化；恢复静止后才能切换 |

### 公共实现约束与交接

本章内部记录不是新增 ABI。所有配置/enable/disable/stop 控制统一进入 `core/05-request-event-lifecycle.md` 的 control guard；公开 Request、Subscription、结果及可靠派发槽复用 core，不实现第二套终态/关闭计数。每个在途 plan 使用 core 已预留 report/completion 槽；progress 可合并，operation-complete/quiesced 不能被提示事件挤掉。产品预算在 Host profile 归一化后确定，以上字母是预算量说明而非新增配置字段；生成工具将其映射到平台描述已有 pool/capacity 配置。缺少必需容量或硬件能力时拒绝实例 Ready，不在运行时猜默认值。

拟议家族目录由 `drivers/typed/Kconfig`、`drivers/typed/Make.defs`、`drivers/typed/CMakeLists.txt` 接入既有 drivers/libdrivers；SoC 首板后端在 `modules/soc/st/stm32/h7/h723/native/typed/`，公共 header 保持 chip-neutral。实施验收用例落于 `nuttx/tests/typed/` 的 Host C 契约检查及 `apps/testing/typed/` 的 MCU 场景；上表只定义输入序列和预期，不代表已实现或已运行。Close/停止超时、报告与取消竞争、lease 最后归还均须用确定性后端控制时间点，再由板级证据证明真实 DMA/线路/扫描静止。

### Controller 时基输入与 periodic 排程

以下仅为后端接口，声明于 `include/nuttx/typed/backend/usb-host.h`，公共应用仍使用已有 get_microframe/get_schedule。原始计数器读取由 controller adapter 完成，框架不猜 SOF 相位。

```c
typedef struct {
  os_abi_header abi;
  uint64_t generation;
  uint32_t raw_counter;
  uint32_t counter_bits;
  uint32_t microframes_per_tick;
  uint32_t minimum_lead_microframes;
  uint32_t valid;
  uint32_t reserved;
} os_usb_host_timebase_sample;
os_result os_usb_host_backend_report_timebase(os_descriptor_id host,
  const os_usb_host_timebase_sample *sample);
```

counter_bits 为1..32，raw_counter 仅低 counter_bits 位有效；microframes_per_tick 只能1（HS微帧）或8（FS帧），表示原始计数增加1对应多少125µs单位，不由speed猜寄存器格式。minimum_lead_microframes 是 start 时仍需保留的硬件安全提前量，非0、为tick单位整数倍且小于原始半回绕周期。generation 非0、在 controller reset/失去连续性后增加，整个有效 generation 内宽度、单位和lead稳定。valid为0/1，reserved=0。首次 valid=0 时 raw/宽度/单位/lead可为0；valid=1 时完整合法。需要 periodic 能力的后端必须提供本报告，缺有效样本返回 Unavailable，不能借平台 monotonic 推算微帧。

initialize 尚无 SOF 时报告 invalid；第一个真实 SOF 立刻报告 valid 样本，以后每个 SOF/微帧在读取同一硬件计数器后报告。框架复用每 controller 一个预留时基 mailbox，保存最近样本和接收时的 monotonic 时间，ISR 可合并普通连续样本；invalid/generation 变化置 sticky invalid barrier，worker 先处理失效及旧请求停止，不能被后一 valid 覆盖。report_timebase 不调用应用，不分配内存。电源停止/suspend/reset 之前先报告 invalid；恢复第一 SOF 用新 generation，即使 raw 恰好相同也不能延续旧排程。报告停滞由 worker 按两个 tick 的时间上限主动标失效；该 timer 仅检测陈旧，不生成 SOF。generation重用或不合法输入不作为调度依据。

框架 worker 保存 last_raw、extended_microframe、generation、sample_time。首个新 generation 有效样本建立锚点，extended 的初值为不小于上一代末值加上一代完整回绕周期、且满足新tick对齐的值（首代使用raw*tick）；这样上一代允许的半回绕预约范围全部落在新原点之前，旧合法 ABSOLUTE 值必定过期；后续 delta=(raw-last_raw) mod 2^counter_bits，只有 elapsed 小于半回绕时长且 delta 小于半周期才累加 delta*microframes_per_tick（checked）。超时/不确定多次回绕触发时基失效，不推断漏了多少圈。当前有效sample超过一个tick即不接纳新的 periodic 请求，get_microframe返回Unavailable；等下一真实报告刷新，不现场读寄存器。generation改变终结旧periodic请求并quiesce，然后才允许新代提交。

ASAP 在接纳锁内取得有效样本，选 first >= extended+minimum_lead_microframes+一个tick，并向上对齐 endpoint interval 与tick；ABSOLUTE first 必须在相同有效 generation 的未来且满足同样最小提前量。first 与最后一个packet target都不得距当前样本达到半原始计数回绕周期，超范围为 Unsupported（基线不排长期硬件预约）。接纳时保存 generation、first 及每包 target。plan.timebase_generation 是该代，first_raw_counter=(sample.raw_counter+(first-sample.extended)/tick) mod 2^counter_bits，reserved_timebase=0；非periodic这些新增字段全0。backend start 对照当前真实计数/generation再次验证提前量；已经错过则不启动payload访问并返回 Timeout，由已接纳 Request 走一次 terminal，不偷偷改 first 或转 ASAP。

本章 operation deadline 与 USB slot 是两项不同限制：os_submit_options.deadline 限制整个 Request 完成等待，first_microframe/每包目标决定总线预约时点；missed target 报该iso包 missed-frame，不顺延。请求deadline先到由core取消/停止并在真实quiesce后结束借用；slot先错过仍保留其它未过期包结果。Suspend/失连续性使全部旧periodic请求以领域事务错误终结，恢复新generation不自动续发；未提交的 ABSOLUTE 值也必须依据恢复后查询重新选择。

覆盖表补充：backend_report_timebase→时基mailbox/失效屏障→展开worker；host_get_microframe 只读新鲜展开快照，host_request_get_schedule 只读接纳时first；endpoint_submit_iso使用该快照，backend start消费新增generation/raw目标，request_stop保证旧代quiesce。

验收固定四组：首次SOF前ASAP Unavailable、首样本后产生可追溯raw目标；raw最大值→0仅增加一个tick；suspend invalid→resume新代让旧periodic一次终态且不再start；ABSOLUTE在接纳/实际start任一时点过期都不延期发包。暂停报告合并不得吞掉invalid屏障。
