# DAC：静态输出、有限波形与连续输出周期

Contract version：1.0。状态：产品设计候选，尚未批准实施。

公共ABI/Request引用 [公共契约](../core/01-c-api-contract.md)。domain=DAC。DAC不能复用ADC只读period接口；输出必须有填充、提交、被硬件消费和归还的独立状态。

## Host具名endpoint到本专业的映射

公共Host签名及resource选择唯一归[Host §2/§4/§9.2](../tooling/01-host-platform-config-compiler.md)，本页只拥有专业输入/运行算法/能力与生命周期，不复制公共C#类型或root登记表。以下是全资源覆盖边界，不表示全部芯片/器件已支持；实际instance没有的资源不虚构：

Named channel Enable with owner DacConfig, explicit finite/stream mode.

C/R/P/V/S/I/D/M+B trigger.

Waveform bytes/period lease stay runtime; legal rate/trigger/analog connection and cache/mapping.

Board只编写实际PCB/部件/source/线路与允许profile，产品Enable只记录该专业的合法业务选项，enabled集合才展开并合并完整共享闭包。配置字段分immutable fact、Board/package选择、product/runtime专业选项；变更phase由原owner规定。已批准ROOT/NESTED/NONE/runtime-only分类仍以[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)及本页默认recipe为准，不因Host endpoint存在创造新root或假adapter。Load纯验证；activation按实际reset/power/clock/pins/IRQ/DMA顺序prepare/apply/Observe，IRQ仅backend准备好后unmask。运行/重配/stop仍遵本页及core的实际quiesce、失败保留与反序释放，不允许HAL_OK代替Ready。

## 默认profile与GenericOpen初始化

分类与canonical投影见[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)，本页拥有专业验证及初始化recipe。本接口 profile按该唯一分类投影，不从当前schema遗漏推断支持范围。

安装1118，Open不播放waveform；静态Set/显式waveform调用由调用者提供实际样本。

安装配置与执行运行操作分开；Query不重复初始化。全部必需默认/连接/transport/资源和配额须发布前验证完毕，不能以全零options试开，或在缺容量时静默补值。

本owner的私有纯validator精确为 `os_result os_dac_validate_default_config(const os_dac_config *source, uint32_t source_bytes)`，版本1.0，验证ABI、字段、递归引用及专业静态限制，禁止调用Configure或启动硬件；native离散可实现性仍由既有prepare/describe核实际能力。source/view同名专业类型，私有default_index selector。

## 1. 责任与资源

session为一个输出group，group channel顺序由DT确定。analog pad、reference、DAC controller、trigger timer、DMA route和power domain进入同一依赖图。波形同步起点/通道对齐是否支持由能力声明，不以两个顺序Start假装原子同步。

## 2. 类型

    typedef struct os_dac_session os_dac_session;
    typedef struct os_dac_stream os_dac_stream;
    typedef struct os_dac_period_lease os_dac_period_lease;
    typedef struct {
      os_abi_header abi;
      uint32_t resolution_bits; /* 1..31 */
      uint32_t maximum_channels;
      uint32_t stream_supported;
      uint32_t atomic_group_supported;
      uint64_t maximum_frame_rate_hz;
    } os_dac_capabilities;
    typedef struct {
      os_abi_header abi;
      os_device_id trigger; /* 0=software static writes */
      uint64_t frame_rate_hz; /* >0 for waveform */
      uint32_t buffer_enabled; /* 0/1 */
      uint32_t reserved;
    } os_dac_config;
    typedef struct {
      os_abi_header abi;
      const uint32_t *codes; /* frame-major, channel order */
      uint32_t frame_count;
      uint32_t channel_count;
    } os_waveform_options;
    typedef struct {
      os_completion_header completion;
      uint32_t consumed_frames;
      uint32_t valid_count; /* 0/1: reliable consumption count */
      uint64_t last_trigger_ns;
      uint32_t output_defined; /* 0/1 */
      uint32_t reserved;
    } os_dac_result;
    typedef struct {
      os_abi_header abi;
      uint32_t frames_per_period;
      uint32_t period_count; /* >=2 */
      uint32_t underrun_policy; /* STOP=0, HOLD_LAST=1 */
      uint32_t reserved;
    } os_dac_stream_options;
    typedef struct {
      os_abi_header abi;
      uint32_t *codes;
      uint32_t capacity_frames;
      uint32_t channel_count;
    } os_dac_period_view;
    typedef struct {
      os_abi_header abi;
      uint32_t kind; /* PERIOD_CONSUMED=1, UNDERRUN=2, STOPPED=3, FAULT=4 */
      uint32_t output_defined;
      uint64_t sequence;
      uint64_t consumed_frames;
      os_result status;
      uint32_t reserved;
    } os_dac_event;
    typedef void (*os_dac_callback)(void *, const os_dac_event *);
    typedef void (*os_dac_completion)(void *, os_request_id, const os_dac_result *);

code范围0..2^resolution_bits−1，禁止mask非法高位当成功。set(value)只适用单channel；group用set_group。不承诺电压等于理想reference×code，物理输出取决reference/buffer/load；DT reference-supply是真实依赖，不提供虚假校准电压API。

## 3. 完整API

    os_result os_dac_open_group(const char *, const os_device_open_options *, os_dac_session **out);
    os_result os_dac_get_capabilities(os_dac_session *, os_dac_capabilities *out);
    os_result os_dac_configure(os_dac_session *, const os_dac_config *);
    os_result os_dac_set(os_dac_session *, uint32_t value);
    os_result os_dac_set_group(os_dac_session *, const uint32_t *, uint32_t channel_count);
    os_result os_dac_submit_waveform(os_dac_session *, const os_waveform_options *,
                                     const os_submit_options *, os_dac_completion, void *, os_request **out);
    os_result os_dac_get_result(os_request *, os_dac_result *out);
    os_result os_dac_start_waveform(os_dac_session *, const os_dac_stream_options *, os_dac_stream **out);
    os_result os_dac_acquire_period(os_dac_stream *, os_deadline, os_dac_period_lease **out);
    os_result os_dac_get_period(os_dac_period_lease *, os_dac_period_view *out);
    os_result os_dac_submit_period(os_dac_period_lease *, uint32_t valid_frames);
    os_result os_dac_release_period(os_dac_period_lease *);
    os_result os_dac_stop_waveform(os_dac_stream *, os_deadline);
    os_result os_dac_release_stream(os_dac_stream *);
    os_result os_dac_subscribe(os_dac_session *, os_dac_callback, void *, os_subscription **out);
    os_result os_dac_close(os_dac_session *, os_deadline);
    os_result os_dac_release(os_dac_session *);

Set/SetGroup同步完成DAC寄存器更新，非物理settling完成；SetGroup只在atomic_group_supported时接纳多channel。Configure仅Idle。SubmitWaveform是一组有限帧，count>0/大小完整且全部codes合法；借用code buffer到terminal，支持公共COPY_TX时复制完成才早归还源，不能因框架内部bounce隐式提前归还。DMA TC不等于最后DAC trigger已消费；terminal依据已消费的转换帧和quiesce产生，无法确定时valid_count=0，不能编造consumed_frames。

StartWaveform建立连续输出producer，初态等待第一period，未queued时不使能trigger。Acquire得到APP_FILL lease；GetPeriod指针仅APP_FILL期间可写；SubmitPeriod要求0<valid_frames≤capacity、每code合法，成功将APP_FILL→QUEUED，立即撤销调用者lease引用及指针访问权，失败仍APP_FILL可修正或Release。backend消费QUEUED→HW→FREE，PERIOD_CONSUMED事件仅报告完成计数，不提供已失效lease。

ReleasePeriod仅未提交APP_FILL使用；提交后重复Release是无效handle，不尝试读取已释放对象。Stop停止trigger/DAC DMA并返回HW buffer到池，未消费QUEUED废弃并报告STOPPED，不宣称已输出；仍APP_FILL lease保留到Release。ReleaseStream需Stopped且无APP_FILL lease。Close可停止stream并等待APP_FILL归还，Closing仍允许ReleasePeriod，不能再SubmitPeriod。

Open复用core02公共options与Session factory，CONFIG_OWNER在Open申请唯一配置lease，第二owner Busy；flags=0/SHARED仅按生成政策查询/订阅，不授予输出控制权，未支持共享时Unsupported。Configure、Set/SetGroup、SubmitWaveform/StartWaveform需owner，否则PermissionDenied；不会在Configure或首次输出时升级权限。默认profile在发布前安装，后续Open不重置现役输出；owner stream的Stop/period清理沿其既有归属和关闭屏障执行。

## 4. 错误和输出状态

Idle→Finite/Continuous→Stopping→Idle。Underrun STOP立即停止，HOLD_LAST仅硬件支持时保持最后code，不能自动读旧period循环；不支持策略在启动拒绝。停止后输出默认undefined：close/PM可能关闭buffer/reference，output_defined=0；要求保持电压必须独立系统资源retention策略支持，不通过Stop默认保证。

domain=DAC，detail 1=UNDERRUN、2=REFERENCE_UNAVAILABLE、3=TRIGGER_UNSUPPORTED、4=CONSUMPTION_COUNT_UNKNOWN、5=GROUP_UPDATE_UNSUPPORTED。Cancel/close/失败terminal可靠一次。dispatcher可非阻塞Submit/GetPeriod，不可阻塞Acquire/Stop/Close；ISR不调用应用。frame_rate超过真实settling/clock能力拒绝Unsupported。

## 5. Binding、后端和验收

DT：controller-ref、channel-ids、reference-supply-ref、pinctrl-ref、clock-ref、status；可选trigger-ref、frame-rate-hz、buffer-enabled、dma-route-ref、pool-ref、frames-per-period、period-count、underrun-policy。channel顺序是输出布局唯一权威；controller共享配置冲突必须验证。

backend提供真实resolution、trigger/holding能力、启动/停止、已消费进度；framework检查codes、队列和DMA/cache所有权。持续period不向用户要求DMA对齐，pool取自真实报告；有限buffer无法direct时bounce，CPU不可读原buffer明确拒绝。

使用顺序：Open(CONFIG_OWNER)→Configure→StartWaveform→AcquirePeriod→GetPeriod→填充→SubmitPeriod；退出StopWaveform，Release所有尚在APP_FILL的period，ReleaseStream，Close/Release。有限波形退出调用公共Cancel→Wait→WaitCallbacks→Release。

验收：非法code零硬件写入；U16/U32/packed双channel输出与公开码顺序相同，无交替零值或通道交换；非法native format硬件启动前拒绝；有限波形与continuous period使用相同转换；BORROW/COPY_TX和native staging寿命分别符合契约；有限最后trigger与DMA TC区分；queued immutable；pool shortage不复用APP_FILL；underrun实际策略；Cancel/Close保留借用到quiesce；Stop后output_defined真实；多channel原子性。预算包括frames×channels×4×period_count、native staging、frame rate与最大IRQ服务延迟，首板冻结前不宣称测得。

## 7. 实施落点与typed backend接口

公开include/nuttx/typed/dac.h；后端include/nuttx/typed/backend/dac.h；公共策略drivers/typed/dac/；arch与board目录只放SoC/HAL薄适配和资源报告。以下所有context仅厂商实例私有状态；具体操作参数仍typed，不存在通用void* Execute包。

    typedef struct {
      os_abi_header abi;
      uint32_t layout; /* INTERLEAVED_U16=1, INTERLEAVED_U32=2, PACKED_2_U32=3 */
      uint32_t storage_bytes; /* transfer unit: 2 or4 */
      uint32_t channel_count;
      uint32_t code_bits; /* identical group resolution,1..31 */
      uint32_t frame_stride_bytes;
      uint32_t channel_stride_bytes; /* interleaved=storage_bytes; packed=0 */
      uint32_t byte_order; /* LITTLE_ENDIAN=1, BIG_ENDIAN=2 */
      uint32_t code0_lsb;
      uint32_t code1_lsb; /* only PACKED_2_U32; else0 */
      uint32_t required_alignment_bytes; /* nonzero power of two */
    } os_dac_native_format;
    typedef struct {
      os_abi_header abi;
      os_request_id request_id;
      const uint8_t *cpu_native_bytes;
      uint64_t device_address;
      uint64_t report_epoch;
      os_dac_native_format native_format;
      uint32_t frame_count;
      uint32_t byte_count;
      uint32_t execution; /* PIO=0, IRQ=1, DMA=2 */
      uint32_t reserved;
    } os_dac_backend_plan;
    typedef struct {
      os_abi_header abi;
      os_result (*get_capabilities)(void *, os_dac_capabilities *);
      os_result (*get_native_format)(void *, os_dac_native_format *out);
      os_result (*configure)(void *, const os_dac_config *);
      os_result (*set_group)(void *, const uint32_t *, uint32_t count);
      os_result (*start)(void *, const os_dac_backend_plan *);
      os_result (*quiesce)(void *, os_deadline, uint32_t *consumed_frames,
                          uint32_t *count_valid, uint32_t *output_defined);
    } os_dac_backend_ops;
    os_result os_dac_backend_register(os_descriptor_id, const os_dac_backend_ops *, void *);
    os_result os_dac_backend_consumed(os_descriptor_id, os_request_id, os_result,
                                     uint32_t consumed_frames, uint64_t last_trigger_ns);

Register在启动依赖满足前一次注册，descriptor ID来自唯一PlatformDescription schema；ops保存在ROM、context为静态或受控heap，保持到设备注销屏障。必需方法必须非null，未支持可选能力仍提供返回Unsupported的函数，不空指针成功。输入plan/config指针只在调用或已接纳硬件借用期限内有效，由framework持有；厂商不保存应用裸指针。

### 原生格式能力与统一转换规则（CT-02）

GetNativeFormat由backend报告该group当前配置下真实寄存器feed布局，framework验证后缓存到该配置epoch，原生格式不泄漏到应用codes API。只有上述三种格式，首版不增加任意format插件或隐藏vendor repack。

INTERLEAVED_U16要求storage_bytes=2、code_bits≤16、frame_stride=2×channel_count、channel_stride=2、code0_lsb≤16−code_bits、code1_lsb=0。INTERLEAVED_U32要求storage_bytes=4、code_bits≤31、frame_stride=4×channel_count、channel_stride=4、code0_lsb≤32−code_bits、code1_lsb=0。两者均按应用group channel顺序排列，一个frame内channel逐个存储；未占用bits清零。

PACKED_2_U32仅channel_count=2、storage_bytes=4、frame_stride=4、channel_stride=0、code_bits≤16时合法；code0_lsb与code1_lsb均≤32−code_bits，两个code bit范围不得相交。channel0对应公开group第0码，channel1对应第1码；不支持或不符合此布局的后端报告Unsupported，而非由BSP自行交换通道。byte_order是每个storage word的真实内存序，required_alignment同时受DMA/path约束约束；所有乘积/range在分配或写入前验证。

有限SubmitWaveform和连续period使用同一转换器：完整验证公开uint32 codes→按native_format打包到framework私有staging→对实际native byte range进行memory report查询/prepare、cache维护及channel lease→backend Start。PIO/IRQ路线同样消费准备的native布局，不另定义算法。device_address对应已准备native storage的实际DMA地址，byte_count=frame_count×frame_stride；它不能指向未转换的uint32源。只有INTERLEAVED_U32、storage/stride/channel顺序/byte_order与CPU uint32布局逐项完全一致且code0_lsb=0时，才可直接准备公开buffer；还必须满足完整memory/cache ownership条件。

APP_FILL仍是公开uint32容器；SubmitPeriod成功后立即转移所有权，framework在不可写的QUEUED阶段进行打包。内部staging和映射保持到最后hardware consumption与该范围quiesce、cache/资源归还，不因DMA TC提前复用。有限BORROW源一直借用到terminal，内部转换不改变该期限；COPY_TX只有显式复制成功并满足公共契约时早归还源，此后native staging生命周期仍覆盖全部硬件消费。取消、停止与失败沿同样屏障释放，backend不复制/重排/cache维护。

backend完成/事件上报可以从ISR调用，但仅入有界内部队列/更新完成状态，不直接运行应用callback；quiesce/stop类成功必须表示硬件和相关IRQ已不再访问借用。硬件迟到报告按request/slot关联及设备generation仲裁，不改变已固定终态。与DMA有关的plan地址/epoch由framework准备并持有资源lease，backend不复制、不clean/invalidate、不自行选择pool；没有DMA的数据操作不虚构DMA plan。


### 能力冻结和公共状态对齐

专业domain唯一使用OS_DOMAIN_DAC；本页detail名称属于该domain内稳定常量，公共code/flags不重新定义。family_operation=1表示finite waveform；continuous period有framework内部marker，用户不能把marker当Request release。 公共Release/Close失败保留对象，失败Open/Submit不交付handle；GetResult在Pending时out不变，成功只表示得到终态，专业失败见completion.result。

必需Open/Capabilities/Configure/Set/Close/Release；Group原子写、有限波形、连续stream和Subscribe由相应capability决定。 基础方法也必须校验当前器件类型，例如单channel DAC只支持Set，multi-channel支持SetGroup；无对应硬件能力时返回Unsupported，不能以C函数存在冒称能力支持。DTO的reserved均为0，output只有成功或本页明确partial字段才可读取；ops表abi采用公共版本规范。


## 8. DAC 输出调度与资源归还的实施规格

现存`drivers/analog/dac.c`和`include/nuttx/analog/dac.h`的发送完成不能直接当作最后模拟trigger消费证明。拟议`drivers/typed/dac/dac.c`、`dac_stream.c`、`dac_internal.h`与第7节两个头；DMA native packing仅由framework统一转换器拥有。

记录保存config/native_format快照、Idle/Finite/Continuous/Stopping、controller/trigger lease；stream含FREE FIFO、QUEUED FIFO、一个HW marker、APP_FILL计数、累计可靠消费帧；slot含uint32应用backing、native staging、valid_frames、状态与generation。period_count/frames按options和生成pool预算一次完整预留；channel数来自DT，native长度checked frames×frame_stride。COPY_TX存储和native staging分别计预算，不能只计算其中之一。

| 全部入口 / backend op | 确定算法 |
|---|---|
| os_dac_open_group / os_dac_backend_register | factory/default Idle；注册后核对真实format与第7节布局 |
| os_dac_get_capabilities / get_capabilities | 冻结副本 |
| os_dac_configure / configure / get_native_format | owner+Idle且无stream→验证trigger/rate→配置→读并验证format→完整发布同一epoch |
| os_dac_set / os_dac_set_group / set_group | owner+Idle→检查全部codes及通道数→一次原子backend写；Set为单channel专用 |
| os_dac_submit_waveform / start | 接纳前仅metadata/code验证、允许的COPY_TX复制及Request/转换容量reservation→原子Submitted→engine pack/memory prepare→start |
| os_dac_get_result | 读取可靠终态，失败value不冒充全波形输出 |
| os_dac_start_waveform | owner→预留完整pool→发布Continuous但无HW，不启trigger |
| os_dac_acquire_period / os_dac_get_period | FREE→APP_FILL；view仅该lease有效期可写 |
| os_dac_submit_period | 全码验证→预约QUEUED容量→撤销APP_FILL lease→入FIFO→worker pack/start下一项 |
| os_dac_release_period | 仅APP_FILL→FREE；Closing也允许；归还对应APP计数 |
| os_dac_backend_consumed | marker匹配→记录真实consumed→确认no-access→HW→FREE→事件→下一QUEUED |
| os_dac_stop_waveform / quiesce | 停trigger并确认消耗边界→归还HW→丢弃未消费QUEUED→Stopped；保留APP_FILL |
| os_dac_release_stream | Stopped且APP_FILL=0→归还backing、staging和stream槽 |
| os_dac_subscribe | core事件订阅；事件不携带可释放的旧lease |
| os_dac_close / os_dac_release | Cancel finite或Stop continuous→等待APP_FILL与回调→core关闭/释放 |

伪码：`SubmitPeriod: validate under lease reference; reserve queue; APP_FILL→QUEUED commit; invalidate view; worker pack using cached format; prepare fixed execution route; slot→HW; start(marker)`。提交后的pack/prepare失败属于已接纳stream故障，发FAULT并停止producer、归还未消费QUEUED；不把已撤销lease返给caller，也不重播失败period。stream背压只靠FREE/APP_FILL/QUEUED/HW固定集合，不再分配额外无界queue节点。队列空且之前已经运行时应用underrun policy；首次等待数据不算underrun。HOLD_LAST不得重读上次buffer，只保留DAC输出寄存器，后续新QUEUED可恢复触发；STOP则进入Stopped，必须新建stream重新开始。

finite consumed report若count大于plan.frames为backend IO_ERROR；正常完成只有最后trigger已消费且对应IRQ/DMA不再访问才可terminal。quiesce的count_valid=0时result.valid_count=0，consumed_frames不作可靠计数；output_defined按真实硬件报告，不由最后发送值推测。Stop不等待APP_FILL，但Close等待；Close Timeout保留其backing/电源依赖。

验收预期：SubmitPeriod非法最后code时lease仍APP_FILL且零start；submit成功后pack错误发一次FAULT并归还内部槽；首个period前无trigger；DMA TC提前但未消费末帧时Request仍Pending；Stop保留APP_FILL可归还；旧marker迟到不能释放新HW；COPY_TX与native staging两池任一不足均在finite接纳前失败。

### 实施共用入口的引用与本页记录约束

Open/Release、注册及generation校验调用[namespace factory](../core/02-device-namespace.md)；控制调用调用[control guard与终态仲裁](../core/05-request-event-lifecycle.md)，资源预留与归还调用[provider](../core/07-platform-resource-providers.md)。本页算法中的“接纳”指这些入口全部成功后的一次提交点，不另造owner、active-control计数或Request池。capabilities从注册时验证的冻结副本复制；读取实时硬件必须持control guard。Configure和所有修改入口仅检查现有owner，不隐式获取配置权。

family内部只有设备操作mutex与短IRQ状态锁；按core gate取得对象/配置引用后释放registry锁，再在设备mutex内预约操作并释放mutex，才调用provider/backend。IRQ只持IRQ锁更新预留记录；worker按设备mutex→IRQ锁取快照，释放两锁后做backend、资源归还和用户通知。不得持IRQ锁睡眠，不得持任何family锁执行callback，不得持设备mutex反向进入registry或跨设备provider。预约状态阻止竞争者穿过解锁的硬件调用窗口。

Session/Request/Subscription/control guard容量来自core05产品profile；本页附加pool容量也从同一生成profile/本页binding读取，启动时完整验证并预分配，运行时不扩池。容量耗尽在接纳前返回NoMemory；独占硬件或状态冲突Busy；不把pool不足改成另一执行方式。执行PIO/IRQ/DMA由已发布配置固定，DMA不可用返回原准备错误或Unsupported；bounce仅服从既有memory policy。有效buffer是调用者契约，校验长度、乘法溢出与memory report适配，不新增通用指针可读性探测。

GetResult、Close、Release、Cancel的公共屏障不在此重定义：拒绝不发布handle/不触发callback；已接纳对象通过可靠终态槽归还借用；失败quiesce保留记录、buffer与依赖引用，Close超时可重试。同步包装等待安全归还后才返回，即使因此超过deadline。以下验收是实施后必须执行的预期，当前仅完成文档静态核对。



### CC-02：有限波形及period 接纳点

有限Submit的Submitted点严格沿core05：此前仅验证/metadata复制/显式COPY_TX复制和所有必要容量reservation；native pack、memory report prepare和start均由已接纳engine执行。pack/prepare/start失败交付同一Request的可靠失败终态，不退回out=NULL。BORROW在Submitted后持续至终态，即使尚未start；Close抢先则engine跳过start并归还借用。start内同步consumed必须关联已经Submitted的ID。

连续period成功SubmitPeriod的APP_FILL→QUEUED提交同时建立已接纳内部marker及可靠故障记录；worker才pack/prepare/start。StartWaveform仅预留池并发布未触发stream，不提前prepare任何caller正在填充的APP_FILL。第一IRQ不可能关联未预留的marker。验收增加start内部同步consumed、pack/prepare失败、Close在QUEUED与HW之间夹入，分别证明唯一终态/FAULT、零拒绝后callback和buffer安全归还。

