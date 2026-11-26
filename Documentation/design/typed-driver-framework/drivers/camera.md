# Camera：Sensor、采集引擎与Frame lease

Contract version：1.0。状态：产品设计候选，尚未批准实施。

sensor配置与capture controller是独立硬件对象，camera会话协调两者，应用只取得完整有效帧。

## Host具名endpoint到本专业的映射

公共Host签名及resource选择唯一归[Host §2/§4/§9.2](../tooling/01-host-platform-config-compiler.md)，本页只拥有专业输入/运行算法/能力与生命周期，不复制公共C#类型或root登记表。以下是全资源覆盖边界，不表示全部芯片/器件已支持；实际instance没有的资源不虚构：

Named camera/sensor Enable with owner CameraConfig.

C/R/P/V/S/I/D/M+B sensor control bus, frame/pixel signals, trigger.

Source/trigger/frame limits, memory/cache/resource simultaneous constraints; frame leases runtime.

Board只编写实际PCB/部件/source/线路与允许profile，产品Enable只记录该专业的合法业务选项，enabled集合才展开并合并完整共享闭包。配置字段分immutable fact、Board/package选择、product/runtime专业选项；变更phase由原owner规定。已批准ROOT/NESTED/NONE/runtime-only分类仍以[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)及本页默认recipe为准，不因Host endpoint存在创造新root或假adapter。Load纯验证；activation按实际reset/power/clock/pins/IRQ/DMA顺序prepare/apply/Observe，IRQ仅backend准备好后unmask。运行/重配/stop仍遵本页及core的实际quiesce、失败保留与反序释放，不允许HAL_OK代替Ready。

## 默认profile与GenericOpen初始化

分类与canonical投影见[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)，本页拥有专业验证及初始化recipe。本接口 profile按该唯一分类投影，不从当前schema遗漏推断支持范围。

安装1096，分配配额按生成Camera profile；Open不Capture，不捏造frame buffer。

安装配置与执行运行操作分开；Query不重复初始化。全部必需默认/连接/transport/资源和配额须发布前验证完毕，不能以全零options试开，或在缺容量时静默补值。

本owner的私有纯validator精确为 `os_result os_camera_validate_default_config(const os_camera_config *source, uint32_t source_bytes)`，版本1.0，验证ABI、字段、递归引用及专业静态限制，禁止调用Configure或启动硬件；native离散可实现性仍由既有prepare/describe核实际能力。source/view同名专业类型，私有default_index selector。

## 数据与入口

公共ABI、请求与dispatcher规则引用 core/01-c-api-contract.md。首版packed单plane格式，multi-plane/压缩video通过显式扩展支持，不能假装packed bytes。

```c
typedef struct os_camera_session os_camera_session;
typedef struct os_camera_frame_lease os_camera_frame_lease;
typedef struct {
  os_abi_header abi;
  uint32_t format_mask;
  uint32_t max_width_pixels;
  uint32_t max_height_pixels;
  uint32_t frame_pool_count;
} os_camera_caps;
typedef struct {
  os_abi_header abi;
  uint32_t width_pixels;
  uint32_t height_pixels;
  uint32_t format;
  uint32_t frame_rate_millihz;
  uint32_t drop_policy;
  uint32_t reserved;
} os_camera_config;
typedef struct {
  const uint8_t *pixels;
  uint32_t length_bytes;
  uint32_t stride_bytes;
  uint32_t width_pixels;
  uint32_t height_pixels;
  uint32_t format;
  uint64_t frame_sequence;
  uint64_t capture_monotonic_ns;
  uint64_t configuration_generation;
} os_camera_frame_view;
typedef struct {
  os_completion_header completion;
  os_camera_frame_lease *frame;
} os_camera_capture_result;
typedef struct {
  uint32_t kind;
  uint32_t dropped_frames;
  uint64_t frame_sequence;
  os_result reason;
} os_camera_event;
typedef void (*os_camera_completion)(void *context, os_request_id id,
  const os_camera_capture_result *result);
typedef void (*os_camera_callback)(void *context, const os_camera_event *event);
os_result os_camera_open(const char *path, uint32_t open_flags,
  os_camera_session **out);
os_result os_camera_get_caps(os_camera_session *camera, os_camera_caps *out);
os_result os_camera_configure(os_camera_session *camera,
  const os_camera_config *config);
os_result os_camera_start(os_camera_session *camera);
os_result os_camera_acquire_frame(os_camera_session *camera, os_deadline deadline,
  os_camera_frame_lease **out);
os_result os_camera_submit_capture(os_camera_session *camera,
  const os_submit_options *options, os_camera_completion completion,
  void *context, os_request **out);
os_result os_camera_request_get_result(os_request *request,
  os_camera_capture_result *out);
os_result os_camera_get_frame_view(os_camera_frame_lease *frame,
  os_camera_frame_view *out);
os_result os_camera_release_frame(os_camera_frame_lease *frame);
os_result os_camera_subscribe(os_camera_session *camera, os_camera_callback callback,
  void *context, os_subscription **out);
os_result os_camera_stop(os_camera_session *camera, os_deadline deadline);
os_result os_camera_close(os_camera_session *camera, os_deadline deadline);
os_result os_camera_release(os_camera_session *camera);
```

format1 RGB565 little-endian、2 YUYV（Y0,U,Y1,V，两pixel四byte）、3 RAW8、4 RAW16 little-endian；mask bit0..3。配置尺寸非0且sensor/controller都支持，YUYV宽为偶数；RAW16表示16bit容器，bitdepth/Bayer order必须由sensor mode能力扩展明确，不能自行假定。frame_rate单位毫Hz，drop_policy=0 drop-new（基线）、其它Unsupported。stride≥有效行长度；length包含真实stride×height，checked范围，不把DMA padding算pixel。

CAMERA detail1 sensor failure、2 capture overrun、3 incomplete frame、4 no free buffer；operation1 capture。事件kind1 frame available、2 overflow、3 stopped、4 fault；frame_sequence仅kind1有效，dropped仅kind2有效。capture时间是frame-start单调ns，能力不足使用框架观测时间并在sensor profile标来源，不伪造硬件精度。

## Pool与完成规则

Stopped配置成功后Start取得sensor/clock/capture资源并开启stream。Configure要求Stopped且无未归还frame（geometry/backing受影响），否则Busy。AcquireFrame从完成队列取一帧，获取后buffer只读，直到ReleaseFrame；DMA只从Free池拿buffer。pool不足时执行下述强制adapter基线：无已供给plan则关闭内存写入，在下一帧边界恢复；确认丢失完整frame时报告overflow；绝不覆盖被应用持有的Frame。Stop停止producer、丢弃尚未交付完整帧并释放其内部池引用，已经交付的frame仍有效到Release；不撤销其指针。

SubmitCapture是非阻塞等待下一完整frame的请求，仅在Started时支持。它与AcquireFrame消费同一队列，按接纳顺序分配，不广播一帧给多个owner。Submit成功预留Request/completion槽位，buffer_policy仅Borrow（此请求不借用应用buffer）。terminal OK的frame成为应用lease，可由callback或typed GetResult取得，二者是**同一个lease的一次所有权交付**，不得各自Release。结果反复读取不重新retain，不得在ReleaseFrame后再次使用保存的frame值。失败frame=null。Cancel/Timeout未交付frame，不分配伪帧。

完整帧要求frame boundary、预期长度、硬件quiesce该buffer并cache维护全部完成；半帧只报告error/overflow，不把未初始化尾部发布。固定format不支持部分成功capture。Close Stop并终结在途Capture、drain callbacks，还需等待交付frame归还；Close Timeout保持pool backing和sensor实例引用。Removed仍能GetView/Release已交付frame，数据不会因拔出sensor失效。

```mermaid
stateDiagram-v2
  Free --> Capturing: DMA取free buffer
  Capturing --> Ready: 完整frame/cache完成
  Capturing --> Free: 错误且停止完成
  Ready --> AppLease: Acquire/完成Capture
  AppLease --> Free: ReleaseFrame
```

## DT、BSP与预算

binding `os,camera-v1`：capture-controller、sensor引用、clock/reset/pin/IRQ/power、capture DMA/master route、frame pool、mode profile。sensor节点包含I2C/SPI从设备引用、xclk-Hz、reset/power GPIO及delay-ns；endpoint linkage声明parallel bus-width、data shift、pixel-clock edge、HSYNC/VSYNC极性。MIPI接口是可选binding，未编译不能动态加载成支持。

BSP做sensor寄存器序列和capture引擎start/stop/report，框架管理依赖、buffer池、cache和队列。mode配置先验证两边兼容，再按上电/时钟顺序应用，失败逆序回滚，未Ready不启动DMA。静态预算为frame_count×stride×height及Request/事件队列；总乘法checked，不在任务栈放frame。

## 验收

- 双/三buffer慢消费者不覆盖AppLease；Stop后lease仍可读。
- 缺帧/溢出不交半帧；padding、cache范围、帧边界正确。
- submit completion与Acquire同队列，重复GetResult不重复交所有权。
- 失配sensor/capture mode在硬件启动前拒绝，配置失败不假装Ready。
- Close等lease，超时保留backing；归还后所有资源可释放。

## 实施落点与专业 Backend 契约

拟定头为 `include/nuttx/typed/camera.h` 与 `include/nuttx/typed/backend/camera.h`；框架实现 `drivers/typed/camera/`；芯片实际操作放 `arch/<arch>/<chip>/typed/`，板级资源实例和连接放board目录。这里只规定契约，尚未创建这些源码。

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
  os_camera_config config;
  uint64_t frame_marker;
  uint32_t stride_bytes;
  uint32_t buffer_index;
} os_camera_backend_plan;
 typedef struct {
  os_request_id marker;
  os_result status;
  uint64_t completed_units;
  uint64_t uncertain_units;
  uint32_t notice_kind;
  uint32_t unit_kind;
  uint64_t buffer_marker;
  uint64_t sequence;
  uint64_t monotonic_ns;
} os_camera_backend_notice;
 typedef struct {
  os_abi_header abi;
  os_result (*describe)(void *context, os_camera_caps *out);
  os_result (*initialize)(void *context, os_descriptor_id descriptor);
  os_result (*start)(void *context, const os_camera_backend_plan *plan);
  os_result (*request_stop)(void *context, os_request_id marker);
  os_result (*configure)(void *context, const os_camera_config *config);
  os_result (*set_sensor_running)(void *context, uint32_t enabled);
  os_result (*shutdown)(void *context);
} os_camera_backend_ops;
 os_result os_camera_backend_register(os_descriptor_id descriptor,
  const os_camera_backend_ops *ops, void *context);
 os_result os_camera_backend_report(os_descriptor_id descriptor,
  const os_camera_backend_notice *notice);
```

ops/context注册后保持有效至实例关闭、所有IRQ与报告drain及解绑。initialize消费已规范化descriptor ID，资源lease已由框架取得，不在backend重新解析DT。Start立即接纳或拒绝，不等待操作完成；失败须确认硬件从未访问payload，若已开始则必须走接纳/报告/停止契约。plan和有界packet表由框架保存到quiesce，后端不能保存caller临时描述指针。route=1 PIO、2 IRQ、3 DMA；direction=0无数据、1 TX、2 RX。PIO/IRQ使用cpu_bytes，DMA仅使用平台owner的os_dma_mapping_info中bus_address/length/master/path，dma字段非DMA时为零，不能把bus address强转CPU指针。report_epoch必须等于准备时现役报告，旧epoch禁止启动。

notice_kind=1 progress、2 operation-complete、3 hardware-quiesced；每个marker的累计进度单调且不超计划范围。Complete只提供业务完成证据，归还buffer仍需该buffer相关bus master/IRQ已经quiesced；可在一次实际硬件停止后依次上报两种notice，不能把HAL OK等同quiesce。request_stop OK仅接纳停止意图，必须报告quiesce；不支持立即abort也要在自然完成后报告。ISR report只写有界预留记录，不分配堆、不cache操作、不调用应用。框架拥有cache/copy-back、结果仲裁和唯一terminal，backend不销毁Request或lease。

Backend notice的unit_kind与本家族公共完成单位对应：SDMMC/block为完整block（1）；MTD为byte（1）或erase-block（2）；Ethernet为完整packet（1）；USB为byte（1）且iso各包另按plan packet表保留；Display为latch（1）或surface-idle（2）；Camera为完整frame（1）；Audio为完整sample-frame（1）。不可证实的进度不捏造。Display latch notice不能生成surface-idle；Camera/Audio一循环只能把已实际停止访问的buffer移交lease，producer用新的Free buffer重新start，避免持续DMA覆盖交付数据。

输出规则：能力输出由调用者提供abi容量/major；版本不符不改输出。专业typed Request GetResult校验公共family_operation，方法OK时交付terminal，其状态位于completion.result；Pending/Timeout保持out不变。同步数据操作交付完整terminal时返回该terminal结果，out.completion.result与其一致；同步参数/能力/接纳前失败遵循公共唯一权威：有效且版本兼容的专业out初始化为completion.request_id=0、completion.result=本次错误、所有有效量/lease为0或NULL，不保留上次进度；out自身指针/容量/版本不合法时不得写入。typed查询Pending/Timeout及其他方法失败仍保持out不变。Close与Release沿公共语义，查询不等待IRQ；阻塞方法仅线程上下文，callback只用非阻塞Submit/query/归还lease。

配置/enable/reset/halt等backend control hook由框架线程在资源与状态验证后调用，bool参数0/1；Busy保留现役状态，失败不得假装已配置。control hook OK只表示控制动作已完成；reset/stop若需要等待硬件静止，以专业report证明才通过生命周期屏障。禁用不主动回收AppLease。shutdown仅在所有plan、IRQ、callback和lease不再访问该实例后调用。describe/get_geometry只返回真实能力，不修改硬件；报告与DT冲突时不进入Ready。

持续producer使用框架内部有界operation marker，不要求为每帧分配应用Request。buffer_marker为frame/period/surface的独立非零64位标识，未归还backing期间不复用；sequence单调计数，monotonic_ns单位ns。Display latch报告携带surface_marker和vsync sequence；旧surface-idle报告按buffer_marker关联而不依赖已经Release的Present Request。Camera frame和Audio period报告携带buffer_marker/sequence及捕获起点时间。报告只借用调用期间的结构，框架复制到预留槽位；相同buffer generation的后续ready/idle不得重复交付lease。

## 详细实施规格：frame producer 与消费者仲裁

真实迁移点为 `drivers/video/v4l2_cap.c`、`drivers/video/video_framebuff.c`、`include/nuttx/video/video.h` 及所选 sensor（例如 `drivers/video/ov2640.c`）。这些是现有采集/队列/传感器参考，不复用 V4L2 ioctl 作 typed 内核 ABI。拟议 `drivers/typed/camera/camera.c`、`frame.c`、`camera_internal.h` 分别实现配置/stream、producer/lease、内部表；sensor 寄存器代码留在厂商后端，同一 capture controller 不同时绑定旧 V4L2 producer。

内部 Device 保存 Stopped/Starting/Started/Stopping、config generation、next frame sequence、ready FIFO、consumer FIFO；consumer 统一表示阻塞 Acquire waiter 或 Capture Request，按接纳序号排队。frame slot 保存 index/generation、Free/Capturing/Ready/AppLease、frame_marker、capture marker、stride/actual length、timestamp、mapping 引用。Capture Request 结果只引用已转 AppLease 的同一 frame，不再 retain；用户 Release 后 GetResult 只能读历史标识，不能重新取得可用 backing。

profile 提供 frame_count F、stride 最大值 S、height 最大值 H、硬件同时捕获数 D、consumer 上限 W、core request Q。F>=D，payload=F*align_up(S*H,平台对齐)，ready FIFO 容量 F、consumer FIFO W 且 request consumer<=Q。Acquire 等待项来自 W 固定槽，耗尽 NoMemory；Submit 无请求/等待槽 Busy。池耗尽使用下述无 plan 禁止内存写入及帧边界恢复基线；不允许隐含 scratch/sink。不能满足基线的 adapter 在 initialize 返回 Unsupported，实例不得 Ready。drop 数只对确认被丢弃的完整帧计数，不能把暂停时长估算成准确帧数。

registry 引用→camera gate，ready/consumer/frame 表共用该 gate。Configure/Start/Stop 使用 core control guard；sensor I2C/SPI 和 clock/provider 操作必须离开 camera gate，以公共依赖次序取得资源。ISR 只报告，frame worker 在 gate 外做平台 finish/cache，再入 gate 发布 Ready 或交付队首 consumer；callback 在 gate 外。等待期间不持锁，等待 deadline 与 frame 到达在 gate 内只有一个胜者。

| Public 方法（os_camera_） | 实施步骤 | backend |
|---|---|---|
| open/get_caps | 固定 descriptor、能力交集 | describe/initialize |
| configure | Stopped 无 lease；sensor/controller/clock 预检→应用→发布 config | configure |
| start | 预留 D 个 Free 帧、prepare→启动 capture→启 sensor | start/set_sensor_running(1) |
| acquire_frame/submit_capture | 有 Ready 立即取，否则入统一 consumer FIFO | producer 独立运行 |
| request_get_result/get_frame_view | core 结果或 AppLease 只读 view | 无 |
| release_frame | AppLease→Free；Started 时唤醒 producer 补槽 | 下一次 start 使用新 marker |
| subscribe | core 事件提示 | report 转换 frame/overflow/fault |
| stop | barrier→sensor off→stop 所有 Capturing→finish→丢 Ready→终结等待者 | set_sensor_running(0)/request_stop |
| close/release | Stop、drain、等 AppLease 归还再 release | shutdown |
| backend_register/report | 复制 marker/frame/sequence/time，完整性判定交 worker | 不直接交应用 lease |

每帧循环固定为 Free→prepare RX→Capturing→真实 frame end 与该槽 quiesce→finish/cache→校验长度及边界→Ready/AppLease。半帧或 stop 尾帧 finish 后回 Free、报告错误，不加入 ready FIFO。frame sequence 在每个可观测 frame-start 递增，丢帧允许不连续；配置 generation 绑定于捕获开始，不能用当前配置解释旧帧。Start 中途失败先 sensor off/停止已启动槽，真实静止后逆序资源回收；未静止保持 Starting/Stopping 受控失败状态，不退成可重用 Stopped。

Stop 会清 Ready 队列和等待 consumers，但已 AppLease 保留且可读；完成 callback 已取得的 frame 不因 Stop 回收。Close 不释放 sensor/context/映射引用直至屏障满足。平台是 DMA mapping/cache 唯一 owner；双缓冲硬件不得以固定循环地址覆盖 AppLease，必须在交付前换成 Free 槽或停止。

| 验收序列（未运行） | 必须观察 |
|---|---|
| Acquire waiter A、Capture B、连续两帧 | 按接纳顺序各得不同 frame，一帧只给一个消费者 |
| F 帧均被借用、继续输入 | 哨兵不变，drop/暂停策略可观测，无隐式覆写 |
| 半帧溢出、下一帧完整 | 不交半帧，下一完整帧可交付，sequence 表达缺口 |
| Capture timeout 与 frame ready 同时 | Timeout/null 或 OK/单一 lease 二选一，不丢失池槽 |
| Stop/Close 与 ReleaseFrame 交错 | Stop 不撤销已交付 view；Close 在最后归还及 drain 后 OK |

### 公共实现约束与交接

本章内部记录不是新增 ABI。所有配置/enable/disable/stop 控制统一进入 `core/05-request-event-lifecycle.md` 的 control guard；公开 Request、Subscription、结果及可靠派发槽复用 core，不实现第二套终态/关闭计数。每个在途 plan 使用 core 已预留 report/completion 槽；progress 可合并，operation-complete/quiesced 不能被提示事件挤掉。产品预算在 Host profile 归一化后确定，以上字母是预算量说明而非新增配置字段；生成工具将其映射到平台描述已有 pool/capacity 配置。缺少必需容量或硬件能力时拒绝实例 Ready，不在运行时猜默认值。

拟议家族目录由 `drivers/typed/Kconfig`、`drivers/typed/Make.defs`、`drivers/typed/CMakeLists.txt` 接入既有 drivers/libdrivers；SoC 首板后端在 `modules/ST/soc/stm32/h7/h723/native/typed/`，公共 header 保持 chip-neutral。实施验收用例落于 `nuttx/tests/typed/` 的 Host C 契约检查及 `apps/testing/typed/` 的 MCU 场景；上表只定义输入序列和预期，不代表已实现或已运行。Close/停止超时、报告与取消竞争、lease 最后归还均须用确定性后端控制时间点，再由板级证据证明真实 DMA/线路/扫描静止。

### 无 Free 槽时的强制 adapter 基线

所有可注册 camera adapter 必须直接满足：只访问当前已成功 start 的 plan；该 plan 帧完成时，在发布 hardware-quiesced 之前撤销对应硬件写地址/descriptor重装资格；没有后继 plan 时关闭 capture 内存写入、屏蔽会重新装入旧地址的 IRQ 路径，并在新 plan 到来后只从一个全新 frame-start 边界重新开始。该基线属于 ops.initialize 成功承诺，不是可选能力位：describe 后 initialize 进行控制器模式/已编译实现能力检查，缺少此模式返回 Unsupported，禁止发布 Ready。不能等池耗尽才发现需要覆盖旧buffer。BSP 可用单帧 capture、硬件帧门控/丢弃或停止capture接收实现相同语义，但选择是该 adapter 编译契约，不能运行时切换传输模式。

本基线 **不支持需要内存 sink/scratch 才能停止写用户槽的 adapter**；initialize 必须拒绝它。没有隐藏BSP申请、私有cache owner或额外F+1帧；未来支持scratch需先显式扩展框架pool预算和平台mapping契约，本版不实施。传感器可以继续输出信号，但 capture 写请求必须被硬件门控/禁用；“CPU忽略中断”不构成安全丢弃。

内部 producer 子状态固定为 IdleNoPlan/Armed/Capturing/Stopping。启动步骤：框架从Free取slot并prepare唯一平台mapping→backend start复制plan到固定adapter槽→adapter在下一frame-start开启该plan并记Capturing。如果start发生在帧中间，等待下一个边界，不能从半帧开始填。每个plan最多写一整帧，硬件双缓冲可同时持有D个不同plan，但只在框架显式供给有效槽时编程，绝不把上一地址自动循环重装。

帧完成步骤：adapter在frame-end先确认实际长度和capture结束→撤销本槽重装→确认该槽DMA/总线master静止→依次report operation-complete、hardware-quiesced（同marker/frame_marker）。framework收到二者后才finish/cache并将该槽发布AppLease/Ready。如果另有已start的plan，adapter仅向其写；否则自动进入IdleNoPlan，关闭内存写入。最后一个plan的hardware-quiesced就是当前无计划写入的静止证据，无需新增pause事件或第二控制句柄。

F帧全被借用时框架没有Free，因而不调用start；adapter保持IdleNoPlan，不能向其记录的旧cpu_bytes/bus_address写入。ReleaseFrame使一槽Free，producer worker取得它并重新prepare/start，新buffer_marker不可复用旧marker；adapter在新frame-start恢复，下一次operation-complete必须是完整新帧。丢失计数仅在adapter可观察完整frame边界时报告；不能观测时记录资源overflow原因但dropped_frames=0，恢复frame_sequence也不伪造精确跳数。

Stop在IdleNoPlan仍调用set_sensor_running(0)，并对尚未quiesced plan调用request_stop。所有已供计划quiesced且sensor控制guard安全结束才到Stopped；取消/停止发生在Armed帧边界等待期间也必须产生同marker的quiesce，不留下永远等不到的帧。Timeout保留adapter plan槽及mapping，不允许借ReleaseFrame清空仍活跃的硬件槽。

验收注入F帧全部AppLease且继续至少三帧sensor输入：最后一帧交付前已撤销其DMA地址重装，全部借用哨兵不变，producer处于IdleNoPlan、无新增隐藏payload；归还一帧时必须看到新marker与一次新的平台prepare，首个交付来自下一frame-start且长度完整。随后在Armed及IdleNoPlan各发Stop，均最终得到对应quiesce/Stopped；不能满足上述模式的模拟adapter initialize返回Unsupported且未启动sensor。
