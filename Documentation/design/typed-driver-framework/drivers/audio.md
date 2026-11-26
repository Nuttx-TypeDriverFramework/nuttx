# Audio：方向、格式、Codec与Period lease

Contract version：1.0。状态：产品设计候选，尚未批准实施。

Audio controller、codec、clock provider共同组成stream，基线同步PCM、单方向会话。

## Host具名endpoint到本专业的映射

公共Host签名及resource选择唯一归[Host §2/§4/§9.2](../tooling/01-host-platform-config-compiler.md)，本页只拥有专业输入/运行算法/能力与生命周期，不复制公共C#类型或root登记表。以下是全资源覆盖边界，不表示全部芯片/器件已支持；实际instance没有的资源不虚构：

Named stream/codec endpoint Enable with owner AudioConfig.

C/R/P/V/S/I/D/M+B codec/control bus/master-slave/sample-clock connections.

Exact source/ratio/sample rate/channel/format coupling and IRQ deadline policy; period samples remain runtime.

Board只编写实际PCB/部件/source/线路与允许profile，产品Enable只记录该专业的合法业务选项，enabled集合才展开并合并完整共享闭包。配置字段分immutable fact、Board/package选择、product/runtime专业选项；变更phase由原owner规定。已批准ROOT/NESTED/NONE/runtime-only分类仍以[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)及本页默认recipe为准，不因Host endpoint存在创造新root或假adapter。Load纯验证；activation按实际reset/power/clock/pins/IRQ/DMA顺序prepare/apply/Observe，IRQ仅backend准备好后unmask。运行/重配/stop仍遵本页及core的实际quiesce、失败保留与反序释放，不允许HAL_OK代替Ready。

## 默认profile与GenericOpen初始化

分类与canonical投影见[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)，本页拥有专业验证及初始化recipe。本接口 profile按该唯一分类投影，不从当前schema遗漏推断支持范围。

安装1010，period配额按生成Audio profile；Open不Start，不捏造samples。

安装配置与执行运行操作分开；Query不重复初始化。全部必需默认/连接/transport/资源和配额须发布前验证完毕，不能以全零options试开，或在缺容量时静默补值。

本owner的私有纯validator精确为 `os_result os_audio_validate_default_config(const os_audio_config *source, uint32_t source_bytes)`，版本1.0，验证ABI、字段、递归引用及专业静态限制，禁止调用Configure或启动硬件；native离散可实现性仍由既有prepare/describe核实际能力。source/view同名专业类型，私有default_index selector。

## 类型与API

公共ABI及生命周期引用 core/01-c-api-contract.md。sample frame表示同一采样时刻所有channel的样本集合；period计数不能与byte混淆。

```c
typedef struct os_audio_session os_audio_session;
typedef struct os_audio_period_lease os_audio_period_lease;
typedef struct {
  os_abi_header abi;
  uint32_t direction_mask;
  uint32_t format_mask;
  uint32_t max_channels;
  uint32_t min_sample_rate_hz;
  uint32_t max_sample_rate_hz;
  uint32_t period_pool_count;
  uint32_t capability_mask;
} os_audio_caps;
typedef struct {
  os_abi_header abi;
  uint32_t direction;
  uint32_t sample_format;
  uint32_t channels;
  uint32_t sample_rate_hz;
  uint32_t frames_per_period;
  uint32_t xrun_policy;
} os_audio_config;
typedef struct {
  uint8_t *samples;
  uint32_t length_bytes;
  uint32_t valid_frames;
  uint32_t frames_capacity;
  uint64_t period_sequence;
  uint64_t monotonic_ns;
} os_audio_period_view;
typedef struct {
  os_completion_header completion;
  uint32_t completed_frames;
  uint32_t uncertain_frames;
  uint64_t period_sequence;
} os_audio_period_result;
typedef struct {
  uint32_t kind;
  uint32_t lost_frames;
  uint64_t period_sequence;
  os_result reason;
} os_audio_event;
typedef void (*os_audio_completion)(void *context, os_request_id id,
  const os_audio_period_result *result);
typedef void (*os_audio_callback)(void *context, const os_audio_event *event);
os_result os_audio_open(const char *path, uint32_t open_flags,
  os_audio_session **out);
os_result os_audio_get_caps(os_audio_session *audio, os_audio_caps *out);
os_result os_audio_configure(os_audio_session *audio, const os_audio_config *config);
os_result os_audio_acquire_tx_period(os_audio_session *audio,
  os_audio_period_lease **out);
os_result os_audio_get_tx_period_view(os_audio_period_lease *period,
  os_audio_period_view *out);
os_result os_audio_submit_period(os_audio_session *audio,
  os_audio_period_lease *period, uint32_t valid_frames,
  const os_submit_options *options, os_audio_completion completion,
  void *context, os_request **out);
os_result os_audio_start(os_audio_session *audio);
os_result os_audio_acquire_rx_period(os_audio_session *audio, os_deadline deadline,
  os_audio_period_lease **out);
os_result os_audio_get_rx_period_view(os_audio_period_lease *period,
  os_audio_period_view *out);
os_result os_audio_release_period(os_audio_period_lease *period);
os_result os_audio_request_get_result(os_request *request,
  os_audio_period_result *out);
os_result os_audio_subscribe(os_audio_session *audio, os_audio_callback callback,
  void *context, os_subscription **out);
os_result os_audio_drain(os_audio_session *audio, os_deadline deadline);
os_result os_audio_stop(os_audio_session *audio, os_deadline deadline);
os_result os_audio_close(os_audio_session *audio, os_deadline deadline);
os_result os_audio_release(os_audio_session *audio);
```

direction=1 playback、2 capture；mask bit0..1。sample_format1 signed16LE（2byte）、2 signed24-in-32LE（4byte低24位符号值，高8位符号扩展）、3 signed32LE；mask bit0..2。interleaved channel顺序来自codec channel-map profile，不能任意猜。channels1..caps，sample rate整数Hz且支持的具体clock比率；范围内不代表全部可用频率。period frames非0，byte容量为frames×channels×containerbytes checked。xrun_policy=0 stop-with-error基线；无隐式重采样、自动无声插入或覆盖未归还RX。

AUDIO detail1 underrun、2 overrun、3 clock failure、4 codec failure；operation1 playback period。event kind1 RX ready、2 xrun、3 stopped、4 fault；lost_frames只有真实可证明计数，不能估算为精确值；不具备精度时0且reason.detail说明xrun。period时间表示capture第一个sample frame时刻，观测精度来自capability扩展。

## Direction ownership与时钟

Configure要求Stopped及无应用period lease/在途TX；controller、codec与clock作为同一依赖事务，只有双方支持格式/slots/clock ratio才成功。共享时钟的其它audio会话配置冲突返回ConfigConflict。一个Session不跨方向，duplex由两个方向会话协调共享clock，不形成重复provider。

播放：AcquireTx取得可写period；Submit valid_frames1..capacity，草稿指针在成功接纳后立即失效，框架消费lease并自动归还pool。失败接纳保留草稿。buffer_policy仅Borrow，因为本接口已使用框架pool。terminal表示该period的有效样本已离开外设FIFO/线路，不是DMA TC；硬件无法判断时只能按真实能力定义并在caps明确，不能宣称线路完成。completed_frames为连续已发完整sample frames，uncertain为后续可能已发数量，和≤valid。TX可在Stopped预排队，Start要求至少profile最小period数，停止前不会假装完成；request操作deadline仍有效，排队到期终结Timeout。

采集：Start从Free池开始，完整period经cache维护进入Ready。AcquireRx返回只读lease（view.samples虽然公共view类型为指针，契约禁止RX写）；有效frames明确，默认完整period，Stop时尾部部分period丢弃并报告计数，不发布未初始化sample。未归还period绝不重交DMA；无Free池停止并报Overrun。ReleasePeriod是唯一归还点，RX指针之后失效。

Drain只用于playback：设接纳屏障，等待此前TX已发完，返回后允许后续Submit；它不Stop clock，不等待应用尚未提交草稿。Stop拒绝新Submit，quiesce controller并终结未发TX，drain callbacks，RX应用lease仍有效；成功后Stopped，Close还等待全部草稿/RX lease归还。Stop/Close Timeout保留真实借用与context，不能强行复用pool。dispatcher只Submit/query/Release，阻塞Drain/Stop/Wait返回InvalidContext。

```mermaid
flowchart LR
  T[TX草稿lease] --> S[Submit转移所有权]
  S --> D[DMA/FIFO/线路完成]
  D --> F[terminal/回收pool]
  C[RX Free pool] --> R[完整period/cache]
  R --> A[应用RX lease]
  A --> C
```

## DT、厂商与验收

binding `os,audio-v1`：controller、codec引用、clock/reset/pin/IRQ/power、protocol（I2S/PCM/TDM）、CPU/codec时钟主从、slot-count/slot-width-bits、channel-map、tx/rx DMA routes、period pool/count、min-prefill-periods。codec节点包含I2C/SPI引用、MCLK provider、reset/enable GPIO及delay-ns。DMA循环half/full只代表完成一个可回收period，descriptor循环不得覆盖应用lease。

BSP做serializer/codec硬件时序和真实FIFO/stop报告，框架做clock协商、period/queue/cache与xrun policy。预算固定period bytes×pool_count，不开启每codec线程。DT重配必须停止相关clock共享闭包并归还lease，实际采样频率可由clock provider观测。

- TX DMA TC与线路完成区分；Submit转移/拒绝保留所有权正确。
- RX慢消费者停机报xrun，哨兵证明未覆写lease；Stop保留可读RX。
- byte/sample-frame转换及24-in-32布局正确，时钟冲突拒绝。
- Drain屏障顺序、排队未Start期限、取消及Close一次完成/drain可证明。

## 实施落点与专业 Backend 契约

拟定头为 `include/nuttx/typed/audio.h` 与 `include/nuttx/typed/backend/audio.h`；框架实现 `drivers/typed/audio/`；芯片实际操作放 `arch/<arch>/<chip>/typed/`，板级资源实例和连接放board目录。这里只规定契约，尚未创建这些源码。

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
  os_audio_config config;
  uint64_t period_marker;
  uint32_t valid_frames;
  uint32_t buffer_index;
} os_audio_backend_plan;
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
} os_audio_backend_notice;
 typedef struct {
  os_abi_header abi;
  os_result (*describe)(void *context, os_audio_caps *out);
  os_result (*initialize)(void *context, os_descriptor_id descriptor);
  os_result (*start)(void *context, const os_audio_backend_plan *plan);
  os_result (*request_stop)(void *context, os_request_id marker);
  os_result (*configure)(void *context, const os_audio_config *config);
  os_result (*set_stream_running)(void *context, uint32_t enabled);
  os_result (*shutdown)(void *context);
} os_audio_backend_ops;
 os_result os_audio_backend_register(os_descriptor_id descriptor,
  const os_audio_backend_ops *ops, void *context);
 os_result os_audio_backend_report(os_descriptor_id descriptor,
  const os_audio_backend_notice *notice);
```

ops/context注册后保持有效至实例关闭、所有IRQ与报告drain及解绑。initialize消费已规范化descriptor ID，资源lease已由框架取得，不在backend重新解析DT。Start立即接纳或拒绝，不等待操作完成；失败须确认硬件从未访问payload，若已开始则必须走接纳/报告/停止契约。plan和有界packet表由框架保存到quiesce，后端不能保存caller临时描述指针。route=1 PIO、2 IRQ、3 DMA；direction=0无数据、1 TX、2 RX。PIO/IRQ使用cpu_bytes，DMA仅使用平台owner的os_dma_mapping_info中bus_address/length/master/path，dma字段非DMA时为零，不能把bus address强转CPU指针。report_epoch必须等于准备时现役报告，旧epoch禁止启动。

notice_kind=1 progress、2 operation-complete、3 hardware-quiesced；每个marker的累计进度单调且不超计划范围。Complete只提供业务完成证据，归还buffer仍需该buffer相关bus master/IRQ已经quiesced；可在一次实际硬件停止后依次上报两种notice，不能把HAL OK等同quiesce。request_stop OK仅接纳停止意图，必须报告quiesce；不支持立即abort也要在自然完成后报告。ISR report只写有界预留记录，不分配堆、不cache操作、不调用应用。框架拥有cache/copy-back、结果仲裁和唯一terminal，backend不销毁Request或lease。

Backend notice的unit_kind与本家族公共完成单位对应：SDMMC/block为完整block（1）；MTD为byte（1）或erase-block（2）；Ethernet为完整packet（1）；USB为byte（1）且iso各包另按plan packet表保留；Display为latch（1）或surface-idle（2）；Camera为完整frame（1）；Audio为完整sample-frame（1）。不可证实的进度不捏造。Display latch notice不能生成surface-idle；Camera/Audio一循环只能把已实际停止访问的buffer移交lease，producer用新的Free buffer重新start，避免持续DMA覆盖交付数据。

输出规则：能力输出由调用者提供abi容量/major；版本不符不改输出。专业typed Request GetResult校验公共family_operation，方法OK时交付terminal，其状态位于completion.result；Pending/Timeout保持out不变。同步数据操作交付完整terminal时返回该terminal结果，out.completion.result与其一致；同步参数/能力/接纳前失败遵循公共唯一权威：有效且版本兼容的专业out初始化为completion.request_id=0、completion.result=本次错误、所有有效量/lease为0或NULL，不保留上次进度；out自身指针/容量/版本不合法时不得写入。typed查询Pending/Timeout及其他方法失败仍保持out不变。Close与Release沿公共语义，查询不等待IRQ；阻塞方法仅线程上下文，callback只用非阻塞Submit/query/归还lease。

配置/enable/reset/halt等backend control hook由框架线程在资源与状态验证后调用，bool参数0/1；Busy保留现役状态，失败不得假装已配置。control hook OK只表示控制动作已完成；reset/stop若需要等待硬件静止，以专业report证明才通过生命周期屏障。禁用不主动回收AppLease。shutdown仅在所有plan、IRQ、callback和lease不再访问该实例后调用。describe/get_geometry只返回真实能力，不修改硬件；报告与DT冲突时不进入Ready。

持续producer使用框架内部有界operation marker，不要求为每帧分配应用Request。buffer_marker为frame/period/surface的独立非零64位标识，未归还backing期间不复用；sequence单调计数，monotonic_ns单位ns。Display latch报告携带surface_marker和vsync sequence；旧surface-idle报告按buffer_marker关联而不依赖已经Release的Present Request。Camera frame和Audio period报告携带buffer_marker/sequence及捕获起点时间。报告只借用调用期间的结构，框架复制到预留槽位；相同buffer generation的后续ready/idle不得重复交付lease。

## 详细实施规格：period 调度、drain 与 xrun

真实集成点为 `audio/audio.c`、`include/nuttx/audio/audio.h`、`drivers/audio/audio_i2s.c`、`drivers/audio/audio_dma.c` 与所选 codec（例如 `drivers/audio/wm8994.c`）；它们提供现有 period/codec 接线参考，typed 不在其上再包装 ioctl。拟议 `drivers/typed/audio/audio.c` 管 Session/配置，`period.c` 管 TX/RX 队列，`audio_internal.h` 管内部记录；同一 serializer/codec 通路只绑定一个 typed owner。原音频生产/消费模块迁移到 period lease API，普通文件读取等服务保持原接口。

Session 保存方向、Stopped/Starting/Running/Draining/Stopping/Fault、config generation、TX FIFO、RX ready FIFO、next period sequence 和 drain 截止接纳序号。period slot 保存 index/generation、Free/Draft/Queued/Hardware/Ready/AppLease、valid_frames、period_marker、core request 引用（TX）、mapping 引用和真实线路进度。producer marker 与 AppLease 分离；RX 完整 period 可交付后才取另一个 Free 槽，固定循环 DMA 不得继续写 AppLease。

profile 明定 period_count N、frames_per_period F、channels C、sample container bytes B、min_prefill M、硬件在途 period 数 D、core request Q。容量为 N*align_up(F*C*B,平台对齐)，全乘法 checked，N>=D、1<=M<=N；TX queued+Hardware<=min(N,Q)，RX ready FIFO=N。AcquireTx 无 Free 返回 NoMemory；Submit 无 request/队列返回 Busy 且保留 Draft。Start playback 要有至少 M 个未过期 queued period，否则 Busy，不能自动填静音。capture Start 至少 D 个 Free；启动后不足 Free 则 stop-with-error/overrun，绝不回收 AppLease。配置给定的 DMA/IRQ/PIO 路径不能在池满或外设不支持时自动 fallback。

锁为 registry 短期引用→audio gate；所有队列/period 状态共用 gate。clock/codec/controller 变更由 core control guard 和共享配置 owner 保护，跨资源顺序沿 core/provider 规范；离开 audio gate 才调用 codec 总线、平台 prepare/finish、backend 或 wait/callback。drain 只在 gate 内设置一次屏障和截止序号，不新增独立的 Request 终态。并发 Drain 由现有 control 互斥返回 Busy。

| Public 方法（os_audio_） | 实施行为 | backend |
|---|---|---|
| open/get_caps | 方向/能力、依赖引用 | describe/initialize |
| configure | Stopped 无 period 借用；clock/codec/controller 共同预检与配置 | configure |
| acquire_tx_period/get_tx_period_view | Free→Draft，可写 view | 无 |
| submit_period/request_get_result | Draft→Queued，core 接纳时移交；线路完成且静止后 terminal/Free | start/report |
| start | playback 预填检查或 capture 预留 D 槽→prepare→启流 | start/set_stream_running(1) |
| acquire_rx_period/get_rx_period_view | Ready→AppLease，只读有效 frames | report/cache 后 Ready |
| release_period | Draft/AppLease→Free；Running 时通知 producer | 不直接在 callback 重编 DMA |
| subscribe | core 事件 | report 生成 RX-ready/xrun/stopped/fault |
| drain | 关闭接纳，等截止序号之前 TX terminal/线路完成；成功重开接纳 | 无隐式 stop |
| stop | admission barrier、终结 queued、stop 在途、关流、drain | request_stop/set_stream_running(0) |
| close/release | Stop→等 Draft/AppLease 归还→资源释放 | shutdown |
| backend_register/report | 注册并复制完整 frame 累计数/period 标识 | worker 仲裁，不直接 callback |

播放执行：Stopped 可排队但 request deadline 持续计时；Start 按 FIFO 固定序号，prepare 后把 period 交硬件。DMA TC 仅是源 buffer 不再被 DMA 读的证据，terminal 仍需本章定义的 FIFO/线路完成；backend 若无法提供所需完成语义须在能力校验时拒绝该 profile，不改为假成功。硬件可证明前缀时 completed_frames 为完整 sample frame，后续可能已发部分计 uncertain；不在出错后自动重放。所有缓存维护/mapping 由平台唯一执行。

Drain 期间 Submit Busy，AcquireTx 草稿不参与截止序号。正常到截止 period 线路完成后返回 OK 并重开 Submit；为了符合“不 Stop clock”，serializer 若必须持续供样本则 profile/backend 必须支持空队列保持时钟且不消费伪 period 的能力，否则 Drain 在改变状态前返回 Unsupported。能力检查使用 os_audio_caps.capability_mask bit0 DRAIN_KEEP_CLOCK：describe 在当前配置 epoch 内返回稳定的真实能力，框架缓存于 Session；Drain 在取得任何接纳屏障或改变硬件前检查此位，未置位返回 Unsupported。bit0 置位即承诺空队列保持时钟且不注入静音/伪 period；其它位当前未定义，版本、输出容量和未知位处理沿 core ABI 规则。要求 Drain 的配置在 Host 与 runtime 使用同一规范能力要求核对；runtime 实际 describe 缺位不得 Ready。重配 epoch 后重新 describe，不能沿用旧缓存。Drain 等待超时解除本次临时接纳屏障（若未被 Stop/Close 接管），已排 period 继续运行，不取消或归还其借用。Stop/Close 优先把状态置 Stopping/Closing，Drain 退出时不能重新开放接纳。

Underrun/overrun 一次转换为 Fault/停止流程：屏障新提交→请求停止所有在途 period→硬件静止后完成 TX 的真实进度、丢弃 RX 尾部→发布 xrun/stopped。queued 未开始 TX completed=0/uncertain=0；不能把未来队列当已播放。RX ready 在 Stop 清理，已经 AppLease 保留。Stop 成功到 Stopped 后允许明确 Start；不能 xrun 后自动重启。Close Timeout 留 mapping/codec/clock/context，用户 ReleasePeriod 后仍需硬件静止和 callback drain 才成功。

| 验收序列（未运行） | 必须观察 |
|---|---|
| 停机预排 M period 后 Start | Start 前零发送；期限到期槽从队列剔除，不计入预填 |
| DMA TC 早于线路尾样本 | TC 时不报完整 period terminal，最后样本证据后才完成 |
| Drain 与 Submit/Stop 竞争 | 屏障内 Submit Busy，截止序号固定，Stop 后 Drain 不重开接纳 |
| RX N 槽全 AppLease | overrun 停机，全部已交付数据不变，无暗中填充/覆盖 |
| underrun 已发部分+未开始 queued | 当前真实 completed/uncertain，queued 零进度，所有请求一次终态 |
| Close Timeout 后最后 period Release | backing 在 Release 前有效，真实静止及 drain 后 Close OK |

### 公共实现约束与交接

本章内部记录不是新增 ABI。所有配置/enable/disable/stop 控制统一进入 `core/05-request-event-lifecycle.md` 的 control guard；公开 Request、Subscription、结果及可靠派发槽复用 core，不实现第二套终态/关闭计数。每个在途 plan 使用 core 已预留 report/completion 槽；progress 可合并，operation-complete/quiesced 不能被提示事件挤掉。产品预算在 Host profile 归一化后确定，以上字母是预算量说明而非新增配置字段；生成工具将其映射到平台描述已有 pool/capacity 配置。缺少必需容量或硬件能力时拒绝实例 Ready，不在运行时猜默认值。

拟议家族目录由 `drivers/typed/Kconfig`、`drivers/typed/Make.defs`、`drivers/typed/CMakeLists.txt` 接入既有 drivers/libdrivers；SoC 首板后端在 `modules/ST/soc/stm32/h7/h723/native/typed/`，公共 header 保持 chip-neutral。实施验收用例落于 `nuttx/tests/typed/` 的 Host C 契约检查及 `apps/testing/typed/` 的 MCU 场景；上表只定义输入序列和预期，不代表已实现或已运行。Close/停止超时、报告与取消竞争、lease 最后归还均须用确定性后端控制时间点，再由板级证据证明真实 DMA/线路/扫描静止。
