# ADC：类型化扫描采样和不可覆盖的周期租借

Contract version：1.0。状态：产品设计候选，尚未批准实施。

引用 [公共ABI](../core/01-c-api-contract.md)、公共Request生命周期、platform memory report和buffer preparation。专业domain=ADC；不公开厂商ADC/DMA结构。

## Host具名endpoint到本专业的映射

公共Host签名及resource选择唯一归[Host §2/§4/§9.2](../tooling/01-host-platform-config-compiler.md)，本页只拥有专业输入/运行算法/能力与生命周期，不复制公共C#类型或root登记表。以下是全资源覆盖边界，不表示全部芯片/器件已支持；实际instance没有的资源不虚构：

Named ADC/channel set Enable with owner AdcConfig/channels, resolution/sample cycles/frame rate/trigger/oversample and Finite/Stream modes.

C/R/P/V/S/I/D/M+B actual channel/pin/trigger; SoC analog legality and calibration, Board sensor/channel connection.

No ADC1/channel/DMA batch duplicate Kconfig authority; sample/trigger/rate/buffer capabilities and IRQ class checked.

Board只编写实际PCB/部件/source/线路与允许profile，产品Enable只记录该专业的合法业务选项，enabled集合才展开并合并完整共享闭包。配置字段分immutable fact、Board/package选择、product/runtime专业选项；变更phase由原owner规定。已批准ROOT/NESTED/NONE/runtime-only分类仍以[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)及本页默认recipe为准，不因Host endpoint存在创造新root或假adapter。Load纯验证；activation按实际reset/power/clock/pins/IRQ/DMA顺序prepare/apply/Observe，IRQ仅backend准备好后unmask。运行/重配/stop仍遵本页及core的实际quiesce、失败保留与反序释放，不允许HAL_OK代替Ready。

## 默认profile与GenericOpen初始化

分类与canonical投影见[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)，本页拥有专业验证及初始化recipe。本接口 profile按该唯一分类投影，不从当前schema遗漏推断支持范围。

安装1003/channel配置并建立未运行采样状态；Generic flags0映射专业SHARED（专业Open flags0原本非法），显式owner/sharing仍按原lease；Single/Stream必须显式运行调用及buffer。

安装配置与执行运行操作分开；Query不重复初始化。全部必需默认/连接/transport/资源和配额须发布前验证完毕，不能以全零options试开，或在缺容量时静默补值。

## 1. 责任和对象

session是一个转换group，controller管理共享resolution、reference、clock、calibration和sequencer。group含有顺序固定的channel表。single batch和continuous stream共用同一配置，不能同时在同group运行；共享controller能否并行由能力声明，不能只凭独立path假定并行。

sample_stream和sample_lease是本模块opaque类型，只服务ADC输入；DAC输出使用独立stream契约，避免输入与输出所有权混淆。trigger provider、analog pad、reference supply、电源、DMA route由依赖图提供。

## 2. 固定类型

    typedef struct os_adc_session os_adc_session;
    typedef struct os_sample_stream os_sample_stream;
    typedef struct os_sample_lease os_sample_lease;
    typedef struct {
      os_abi_header abi;
      uint32_t channel_id;
      uint32_t sample_cycles_x2; /* 半个ADC时钟周期为单位，>0 */
      uint32_t differential; /* 0/1 */
      uint32_t reserved;
    } os_adc_channel_config;
    typedef struct {
      os_abi_header abi;
      const os_adc_channel_config *channels;
      uint32_t channel_count;
      uint32_t resolution_bits;
      os_device_id trigger; /* 0=software */
      uint64_t frame_rate_hz; /* 0=single software-triggered */
      uint32_t oversample_ratio; /* >=1, supported power of two */
      uint32_t reserved;
    } os_adc_config;
    typedef struct {
      os_abi_header abi;
      uint32_t maximum_channels;
      uint32_t resolution_mask; /* bit n means n-bit supported, n=1..31 */
      uint32_t differential_supported;
      uint32_t stream_supported;
      uint64_t maximum_frame_rate_hz;
      uint32_t timestamp_kind; /* NONE=0, SW_TRIGGER=1, HW_TRIGGER=2 */
      uint32_t reserved;
      uint32_t native_storage_bytes; /* 1,2,4; uniform prepared raw stride */
      uint32_t native_signed_encoding; /* UNSIGNED=0, TWOS_COMPLEMENT=1, OFFSET_BINARY=2 */
    } os_adc_capabilities;
    typedef struct {
      os_abi_header abi;
      uint32_t channel_id;
      uint32_t resolution_bits;
      int64_t nanovolt_numerator; /* one code unit physical scale */
      uint64_t scale_denominator; /* >0 */
      int64_t offset_nanovolt;
      uint64_t calibration_generation;
      uint32_t scale_valid; /* 0/1 */
      uint32_t signed_code; /* differential signed=1 */
      int32_t minimum_code;
      int32_t maximum_code;
    } os_adc_channel_info;
    typedef struct {
      os_abi_header abi;
      int32_t *codes; /* frame-major, then configured channel order */
      uint32_t capacity_codes;
      uint32_t valid_frames;
      uint64_t first_trigger_ns;
      uint64_t frame_interval_ns; /* 0=irregular/unknown */
      uint32_t timestamp_kind;
      uint32_t reserved;
      uint64_t calibration_generation;
    } os_sample_batch;
    typedef struct {
      os_completion_header completion;
      uint32_t valid_frames;
      uint32_t valid_codes;
      uint64_t first_trigger_ns;
      uint64_t calibration_generation;
    } os_adc_result;
    typedef struct {
      os_abi_header abi;
      uint32_t frames_per_period;
      uint32_t period_count; /* >=2 */
    } os_sample_stream_options;
    typedef struct {
      os_abi_header abi;
      const int32_t *codes;
      uint32_t valid_frames;
      uint32_t channel_count;
      uint64_t sequence;
      uint64_t first_trigger_ns;
      uint64_t frame_interval_ns;
      uint64_t calibration_generation;
      uint32_t timestamp_kind;
      uint32_t overrun_count;
    } os_sample_period_view;
    typedef struct {
      os_abi_header abi;
      uint32_t kind; /* PERIOD_READY=1, OVERRUN=2, STOPPED=3, FAULT=4 */
      uint32_t dropped_periods;
      uint64_t sequence;
      os_result status;
      uint32_t reserved;
    } os_adc_event;
    typedef void (*os_adc_callback)(void *, const os_adc_event *);
    typedef void (*os_adc_completion)(void *, os_request_id, const os_adc_result *);

codes统一int32_t容器，single-ended有效值0..2^bits−1，differential按hardware声明的有符号有效范围，不自行假设所有器件编码相同。GetChannelInfo给出实际bits与signed_code；physical_nanovolt=code×numerator/denominator+offset，仅scale_valid=1可用。reference或校准改变时generation增加，batch/period携带生成时generation；旧lease仍按旧info解释，直到归还前保留该generation的info。

## 3. 全部API

    os_result os_adc_open_group(const char *, uint32_t open_flags, os_adc_session **out);
    os_result os_adc_get_capabilities(os_adc_session *, os_adc_capabilities *out);
    os_result os_adc_configure(os_adc_session *, const os_adc_config *);
    os_result os_adc_get_channel_info(os_adc_session *, uint32_t channel_id,
                                      uint64_t calibration_generation, os_adc_channel_info *out);
    os_result os_adc_calibrate(os_adc_session *, os_deadline);
    os_result os_adc_sample(os_adc_session *, uint32_t frames, os_deadline, os_sample_batch *inout);
    os_result os_adc_submit_sample(os_adc_session *, uint32_t frames, os_sample_batch *inout,
                                   const os_submit_options *, os_adc_completion, void *, os_request **out);
    os_result os_adc_get_result(os_request *, os_adc_result *out);
    os_result os_adc_start_stream(os_adc_session *, const os_sample_stream_options *, os_sample_stream **out);
    os_result os_sample_acquire_period(os_sample_stream *, os_deadline, os_sample_lease **out);
    os_result os_sample_get_period(os_sample_lease *, os_sample_period_view *out);
    os_result os_sample_release_period(os_sample_lease *);
    os_result os_sample_stop_stream(os_sample_stream *, os_deadline);
    os_result os_sample_release_stream(os_sample_stream *);
    os_result os_adc_subscribe(os_adc_session *, os_adc_callback, void *, os_subscription **out);
    os_result os_adc_close(os_adc_session *, os_deadline);
    os_result os_adc_release(os_adc_session *);

Open的open_flags只接受OS_OPEN_CONFIG_OWNER、OS_OPEN_SHARED或两者组合；0及其它位InvalidArgument。CONFIG_OWNER申请该实例独占配置lease，不授予平台重配权；第二owner返回Busy且不改变状态。SHARED允许按已经生效的group配置采样、查询和订阅；无owner时可共享DT初始配置，owner不带SHARED时独占session并拒绝shared加入，owner带SHARED才允许后续shared加入。两者组合表示唯一owner允许共享配置消费；已有shared时新的独占owner Open Busy，允许共享的唯一owner可以加入。硬件不能共享时Unsupported。shared之间一次group采样串行，stream独占producer；正在stream时其他采样Busy，不自动重配。

Configure复制channel表并检查ID唯一/范围、sample时长、trigger路由、总conversion时长≤frame周期。只有Idle可配置或校准；非owner返回OS_PERMISSION_DENIED，参数校验前不改变配置或校准状态。Sample要求frames>0、乘积无溢出且capacity足够，输出完整frame才计valid_frames；尾部未完成channel不进入有效数据。Submit借用inout及codes到terminal，Copy-TX模式非法。Sample同步返回任何结果时借用已归还，超时可能为安全停止延迟返回；GetResult只读terminal副本。

Stream启动分配period pool，并按平台配置的stream方式执行；配置DMA时由framework根据内存报告与allow_bounce适配direct/bounce，不由应用请求临时选择方式。Acquire返回一个独占只读lease；GetPeriod指针到ReleasePeriod前有效。每个period在FREE→HW→READY→APP→FREE间转换，HW绝不可覆盖APP/READY。池满且硬件不能暂停时停止转换、报告overrun，丢失的是尚未形成有效period的输入，不覆盖未归还数据。ADC event仅通知，period必须显式Acquire；不会在回调暗中转移lease。

Stop确认producer停止并归还所有hardware借用，不等待APP lease；停止后允许取得已READY period并归还已APP lease。ReleaseStream需要Stopped、无APP/READY lease，未取得READY数据须由调用方Acquire/Release完成，避免静默丢弃。Close拒绝新Acquire并等待已有APP归还；关闭时未交应用的READY数据可以销毁，已交应用backing必须保留到归还。

## 4. 状态、错误和上下文

Idle→Sampling/Streaming→Stopping→Idle；硬件校准失败保持Uncalibrated，不能返回伪physical scale。ISR仅记完成；callback dispatcher可GetPeriod/非阻塞Submit，不能同步Sample/Acquire等待/Stop/Close。默认线程安全串行同group操作，不能并发改配置。

domain=ADC，detail 1=CONVERSION_OVERRUN、2=REFERENCE_UNAVAILABLE、3=CALIBRATION_FAILED、4=TRIGGER_ROUTE_UNSUPPORTED、5=SCAN_TIMING_CONFLICT。若有效完整frame存在，partial flag与valid数量匹配；cache/copyback只复制真实有效codes。PM停止trigger再停ADC/DMA，active APP lease阻止关闭其backing内存域。

## 5. Binding及预算

DT：controller-ref、channel-ids、sample-cycles-x2、resolution-bits、reference-supply-ref、pinctrl-ref、clock-ref、status；可选trigger-ref、frame-rate-hz、oversample-ratio、dma-route-ref、pool-ref、frames-per-period、period-count。channel-ids和sample-cycles数组等长；差分pin对由SoC binding核对，不能仅声明一个positive pin。

backend报告实际resolution、conversion timing、calibration与trigger能力，处理硬件start/stop/raw进度；framework负责scan布局、物理量元信息、周期所有权与buffer/cache。首板H7型号确定后冻结ADC时钟/最大rate，本文不猜测具体MHz。

验收：owner Open→Configure/Calibrate合法、shared修改PermissionDenied且无状态改变、第二owner Busy、shared采样沿用现役配置；scan顺序和差分码；精度/scale/calibration generation；trigger timestamp真实性；分别配置PIO/IRQ/DMA的batch结果等价，大小改变不切换方式；池满不覆盖lease；部分frame无虚假有效数据；Cancel/Stop/Close正确归还；重配拒绝旧epoch。预算：channels×frames×4×periods加DMA staging、lease/事件slot、最高frame rate和服务延迟，均为产品配置并待板测。

使用顺序：Open(CONFIG_OWNER|SHARED)→Configure→有运行校准能力时Calibrate→StartStream→AcquirePeriod→GetPeriod→处理→ReleasePeriod；无运行校准能力时跳过Calibrate，ChannelInfo的实际factory/default scale仍按真实能力报告。shared消费者Open(SHARED)后只能消费现有配置，不调用Configure/Calibrate。退出先StopStream，再归还全部lease、Acquire/Release剩余READY数据、ReleaseStream、Close和Release。每一步失败按当前状态重试屏障，不以释放对象代替硬件停止。

## 7. 实施落点与typed backend接口

公开include/nuttx/typed/adc.h；后端include/nuttx/typed/backend/adc.h；公共策略drivers/typed/adc/；arch与board目录只放SoC/HAL薄适配和资源报告。以下所有context仅厂商实例私有状态；具体操作参数仍typed，不存在通用void* Execute包。

    typedef struct {
      os_abi_header abi;
      uint32_t frame_stride_bytes;
      uint32_t required_alignment_bytes;
      uint32_t normalize_required; /* 0=canonical raw alias; 1=CPU normalize */
      uint32_t reserved;
    } os_adc_raw_layout;
    typedef struct {
      os_abi_header abi;
      os_request_id request_id;
      uint8_t *cpu_raw;
      uint64_t device_address;
      uint64_t report_epoch;
      uint32_t frame_count;
      uint32_t channel_count;
      uint32_t execution; /* PIO=0, IRQ=1, DMA=2 */
      uint32_t cyclic; /* 0/1; only hardware-owned periods */
      uint32_t storage_bytes; /* native sample stride=1,2,4 */
      uint32_t signed_encoding; /* canonical output: UNSIGNED=0, TWOS_COMPLEMENT=1, OFFSET_BINARY=2 */
      os_adc_raw_layout raw_layout;
      uint32_t raw_byte_count;
      uint32_t reserved;
    } os_adc_backend_plan;
    typedef struct {
      os_abi_header abi;
      os_result (*get_capabilities)(void *, os_adc_capabilities *);
      os_result (*configure)(void *, const os_adc_config *);
      os_result (*get_raw_layout)(void *, os_adc_raw_layout *);
      os_result (*normalize_raw)(void *, const uint8_t *raw, uint32_t raw_bytes,
                                 uint8_t *canonical, uint32_t canonical_bytes,
                                 uint32_t valid_frames, uint32_t *normalized_frames);
      os_result (*calibrate)(void *, os_deadline);
      os_result (*get_channel_info)(void *, uint32_t, os_adc_channel_info *);
      os_result (*start)(void *, const os_adc_backend_plan *);
      os_result (*quiesce)(void *, os_deadline, uint32_t *valid_frames);
    } os_adc_backend_ops;
    os_result os_adc_backend_register(os_descriptor_id, const os_adc_backend_ops *, void *);
    os_result os_adc_backend_complete(os_descriptor_id, os_request_id, os_result,
                                     uint32_t valid_frames, uint64_t first_trigger_ns);

Register在启动依赖满足前一次注册，descriptor ID来自唯一PlatformDescription schema；ops保存在ROM、context为静态或受控heap，保持到设备注销屏障。必需方法必须非null，未支持可选能力仍提供返回Unsupported的函数，不空指针成功。输入plan/config指针只在调用或已接纳硬件借用期限内有效，由framework持有；厂商不保存应用裸指针。

backend完成/事件上报可以从ISR调用，但仅入有界内部队列/更新完成状态，不直接运行应用callback；quiesce/stop类成功必须表示硬件和相关IRQ已不再访问借用。硬件迟到报告按request/slot关联及设备generation仲裁，不改变已固定终态。与DMA有关的plan地址/epoch由framework准备并持有资源lease，backend除同步normalize_raw按已准备区逐frame转换外不复制、不clean/invalidate、不自行选择pool；没有DMA的数据操作不虚构DMA plan。


### 能力冻结和公共状态对齐

专业domain唯一使用OS_DOMAIN_ADC；本页detail名称属于该domain内稳定常量，公共code/flags不重新定义。family_operation=1表示batch；stream period marker由framework分配内部request ID，与用户batch Request不混用。 公共Release/Close失败保留对象，失败Open/Submit不交付handle；GetResult在Pending时out不变，成功只表示得到终态，专业失败见completion.result。

必需Open/Capabilities/Configure/ChannelInfo/Sample/SubmitSample/GetResult/Close/Release；Calibrate仅硬件具有可运行校准时支持，否则Unsupported；Stream/Subscribe是可选能力。 基础方法也必须校验当前器件类型，例如单channel DAC只支持Set，multi-channel支持SetGroup；无对应硬件能力时返回Unsupported，不能以C函数存在冒称能力支持。DTO的reserved均为0，output只有成功或本页明确partial字段才可读取；ops表abi采用公共版本规范。

DMA原生样本格式由同配置epoch的get_capabilities.native_storage_bytes/native_signed_encoding确定，framework将其复制为plan.storage_bytes/signed_encoding；cpu_raw/device_address只指向framework已准备的实际采集raw区而非应用int32数组；raw_layout决定采集stride，storage_bytes/signed_encoding描述后续canonical raw格式。framework在硬件停止访问已完成范围后扩展原生码到typed int32输出、维护cache并发布period；ChannelInfo.signed_code=0的channel按无符号码取值；signed_code=1时TWOS_COMPLEMENT按该channel resolution_bits符号扩展，OFFSET_BINARY减去2^(resolution_bits-1)，UNSIGNED与有符号channel组合非法。格式转换不更改真实resolution或补造采样。stream completion只释放已完成period范围，仍被下一周期使用的范围继续为HW所有。


## 8. ADC 内部记录、转换和周期算法

现存`drivers/analog/adc.c`与`include/nuttx/analog/adc.h`采用逐sample upper-half接收，不能据此保证typed完整frame或APP lease不覆盖。拟议`drivers/typed/adc/adc.c`负责API、`adc_stream.c`负责period、`adc_internal.h`保存记录，两个typed头见第7节；SoC适配独立在`modules/ST/soc/stm32/h7/h723/native/typed/`，复用寄存器代码不复用字符FIFO所有权。

controller记录持当前config深复制channel表、校准generation/info数组、active group reservation；stream记录含state、frames/period、producer slot、READY FIFO头尾、APP计数；period记录含FREE/HW/READY/APP、内部marker、raw staging、int32 backing、valid_frames、sequence与该generation引用。channel表上限为capabilities.maximum_channels，period数/frames来自StartStream经产品pool上限核准的options；一次预留全部period backing、raw storage、marker和lease槽后才启trigger。NoMemory零启动且无handle。信息generation记录与period共寿命，最后引用归还后才回收；不以单个current-info覆盖旧lease解释。

| 全部入口 / backend op | 确定算法 |
|---|---|
| os_adc_open_group / os_adc_backend_register | factory/default profile；注册真实native stride/能力及controller依赖 |
| os_adc_get_capabilities / get_capabilities | 冻结副本 |
| os_adc_configure / configure | owner+Idle、无旧stream资源→复制channels→校验完整scan与共享controller→有其它共享Session时改变scan/reference/trigger返回ConfigConflict→backend配置→发布 |
| os_adc_get_channel_info / get_channel_info | 注册/配置/校准成功时从backend生成完整info快照；按请求generation查询留存副本，未知generation Unavailable |
| os_adc_calibrate / calibrate | owner+Idle→controller预约→校准→重新读完整info→成功发布新generation；失败禁用physical scale |
| os_adc_sample / os_adc_submit_sample / start | 同一batch准备器；同步包装等待安全结束；异步借用metadata及codes，start前一次预留完整frame空间 |
| os_adc_get_result | 可靠终态副本，valid_codes=valid_frames×channel_count |
| os_adc_start_stream / start | 预分配全pool→选FREE置HW→为此slot发唯一marker→原子发布Submitted内部marker→engine仅启动该slot范围 |
| os_sample_acquire_period / os_sample_get_period | 在锁内READY FIFO→APP并发独占lease；GetPeriod复制view且不转移所有权 |
| os_sample_release_period | APP→FREE，撤销lease；Closing下仍合法；只在producer仍运行且允许安全重启时交给下一周期 |
| os_sample_stop_stream / quiesce | 停trigger→停止ADC/DMA→完成可靠partial范围→保留READY/APP→Stopped |
| os_sample_release_stream | Stopped且READY/APP均空才归还所有backing和generation引用 |
| os_adc_subscribe | core事件订阅，仅通知，不隐式Acquire |
| os_adc_backend_complete | 匹配batch ID或period marker→worker处理完整frame→终态/READY |
| os_adc_close / os_adc_release | 停producer、取消batch、禁止新Acquire；销毁未交付READY，等待APP归还后core Close；Release只释放Closed |

完成伪码：`complete(id, valid_frames): locate reserved record; reject count>plan.frames as backend IO_ERROR; wait hardware no-access proof for range; finish raw memory/cache; normalize_raw if required and use normalized complete prefix; for f<valid_frames and c<channels: load native 1/2/4 bytes, mask resolution, decode per ChannelInfo.signed_code and native_signed_encoding; store int32; settle this period hardware/mapping access; publish valid metadata; HW→READY; choose FREE for next start`。未满frame尾部既不copyback也不计数。cyclic只能覆盖当前硬件拥有范围；首版统一按period重新提交，不允许后端自由环绕READY/APP。没有FREE时停trigger、quiesce并报OVERRUN；不回收最老READY。同步/异步batch与stream共用同一转换函数。

Stop失败保留HW及其marker直到实际停止，不能把其判为FREE。Cancel在硬件完成与终态提交间获胜时仍先做真实有效范围copyback，再返回取消终态及partial；不把刚写一半的int32标有效。配置/校准禁止有任何stream对象残留，简化generation稳定性；历史generation只为已交付对象引用留存。

验收预期：三channel只完成五个原生sample时valid_frames=1、有效codes=3；两个APP占满pool时零覆盖并停止；Stop后READY可取，Close后不可新取但APP可归还；native有符号码正确扩展；校准失败scale_valid=0；shared batch竞争按一次reservation接纳，其余Busy；所有pool拒绝发生在trigger使能前。

### 实施共用入口的引用与本页记录约束

Open/Release、注册及generation校验调用[namespace factory](../core/02-device-namespace.md)；控制调用调用[control guard与终态仲裁](../core/05-request-event-lifecycle.md)，资源预留与归还调用[provider](../core/07-platform-resource-providers.md)。本页算法中的“接纳”指这些入口全部成功后的一次提交点，不另造owner、active-control计数或Request池。capabilities从注册时验证的冻结副本复制；读取实时硬件必须持control guard。Configure和所有修改入口仅检查现有owner，不隐式获取配置权。

family内部只有设备操作mutex与短IRQ状态锁；按core gate取得对象/配置引用后释放registry锁，再在设备mutex内预约操作并释放mutex，才调用provider/backend。IRQ只持IRQ锁更新预留记录；worker按设备mutex→IRQ锁取快照，释放两锁后做backend、资源归还和用户通知。不得持IRQ锁睡眠，不得持任何family锁执行callback，不得持设备mutex反向进入registry或跨设备provider。预约状态阻止竞争者穿过解锁的硬件调用窗口。

Session/Request/Subscription/control guard容量来自core05产品profile；本页附加pool容量也从同一生成profile/本页binding读取，启动时完整验证并预分配，运行时不扩池。容量耗尽在接纳前返回NoMemory；独占硬件或状态冲突Busy；不把pool不足改成另一执行方式。执行PIO/IRQ/DMA由已发布配置固定，DMA不可用返回原准备错误或Unsupported；bounce仅服从既有memory policy。有效buffer是调用者契约，校验长度、乘法溢出与memory report适配，不新增通用指针可读性探测。

GetResult、Close、Release、Cancel的公共屏障不在此重定义：拒绝不发布handle/不触发callback；已接纳对象通过可靠终态槽归还借用；失败quiesce保留记录、buffer与依赖引用，Close超时可重试。同步包装等待安全归还后才返回，即使因此超过deadline。以下验收是实施后必须执行的预期，当前仅完成文档静态核对。





### CC-01：raw DMA、CPU normalize 与发布的唯一顺序

get_capabilities的native_storage_bytes/native_signed_encoding仍是canonical raw输出能力，合法值为1/2/4与UNSIGNED=0、TWOS_COMPLEMENT=1、OFFSET_BINARY=2。unsigned channel只零扩展；signed channel按二补码符号扩展或offset-binary减2^(bits−1)，与UNSIGNED组合非法。不同channel的硬件编码差异由下述CPU normalize转换为统一canonical编码，framework不猜格式。

新增os_adc_raw_layout为backend私有C契约，align=4、sizeof=24：abi@0，frame_stride_bytes@8，required_alignment_bytes@12，normalize_required@16，reserved@20。frame_stride_bytes>0；alignment为非零2幂；normalize_required仅0/1；reserved=0。get_raw_layout与capabilities/channel-info在Configure成功后、发布新配置前一次取得和验证，并绑定同一epoch；任何查询失败均不发布新配置。backend不返回函数指针或分配buffer。新plan尾部raw_layout/raw_byte_count描述真正采集区；os_adc_backend_plan按公共u64对齐契约为size96/align8，raw_layout@64、raw_byte_count@88、reserved@92（32/64位本机pointer布局均在下一u64前对齐）；其cpu_raw/device_address是该区的CPU/DMA地址，frame_count×frame_stride_bytes必须checked且等于raw_byte_count，超UINT32_MAX接纳前拒绝。

每batch/period由framework分别预留：
1. capture raw：frames×raw_layout.frame_stride_bytes，满足raw alignment和固定执行路线；
2. canonical raw：frames×channels×native_storage_bytes，供CPU写入；
3. public codes：frames×channels×sizeof(int32_t)，沿原有用户借用/period backing规则。

当normalize_required=0时backend保证硬件产物本身就是本机字节序、低有效位、公开channel顺序、统一canonical stride，且raw frame_stride必须等于channels×storage_bytes；raw与canonical允许alias同一块，不能靠两次prepare/finish重复cache维护。normalize_required=1时两区必须不重叠；canonical仅CPU拥有，绝不作为本次DMA RX prepare对象。第三个int32区沿原规则，不因alias优化提前归还。layout与两区上限来自生成profile，启动冻结；NoMemory/大小非法在接纳前拒绝，backend不分配池或执行cache操作。

执行伪码唯一为：
`validate/copy/reserve → Submitted → engine prepare capture raw → backend.start → backend_complete(id, valid_frames, time) records raw hardware-no-access evidence → worker finish capture raw DMA/cache → normalize_raw if required → framework decode canonical to int32`，随后必须按以下batch/stream分支结算，不能先发布Terminal再归还资源。

batch：`return mapping/channel and this Request temporary resources → end caller buffer/metadata borrow → freeze result → release-publish Terminal`。任一本Request映射、DMA channel、临时staging或PM引用归还失败，保留Quiesced及恢复账，由既有恢复worker继续结算；Wait/GetResult仍Pending，不先Terminal。可靠终态存储及完成callback所需的公共对象引用按core05保留，不将其误作传输临时资源提前释放。

stream：先完成本period硬件no-access、mapping/cache及临时访问账结算，再冻结period元数据并HW→READY。整个producer持续所需的DMA channel、trigger与PM依赖仍由stream持有至Stop确认停止并结算，不能冒称已作为period临时资源归还。READY/APP public backing及保证其可读的内存域引用继续由stream/lease持有至相应ReleasePeriod、ReleaseStream或原有Close屏障；不得为了先结算临时资源提前free用户lease，也不得覆盖READY/APP。per-period资源结算失败则该slot保持不可Acquire的Quiesced恢复状态，不发布READY。
complete中的valid_frames只数已完整采集且该范围不再被硬件写入的frame；quiesce同样返回这一单位。最后半frame不传normalize、不decode、不copyback。新normalize_raw仅在framework工作线程调用，持既有配置引用和operation reservation；不是ISR、不是应用callback。参数有效期只到此同步调用返回；raw只读，canonical可写；op不得启动DMA、保留指针、访问用户codes、改变epoch、调用cache维护或申请内存。

normalize_raw的raw_bytes=valid_frames×raw stride，canonical_bytes=valid_frames×canonical stride；两值由framework checked计算且不超已分配容量。normalized_frames输入置0。backend逐完整frame转换；只有整frame全部channel正确写入才增加normalized_frames，返回OK必须等于valid_frames。失败返回IO_ERROR及已完成连续prefix，normalized_frames≤valid_frames；framework仅解码该prefix并按partial完成，其余区不发布。输出越界/计数超范围视backend错误，公共有效计数置0、停止producer，不能信任不一致prefix。normalize返回后无硬件/CPU后台借用；若start/quiesce尚未静止，则不得调用normalize也不得归还任何区。normalize失败沿上述batch/stream同一资源结算顺序：batch先结算临时资源并结束borrow，再冻结失败结果并发布Terminal；stream先安全结算失败period及停止所需资源，再报告FAULT，原READY/APP backing仍保留。任何归还失败不得提前Terminal/READY或复用槽，不能把错误装成成功或重用APP/READY。standard alias路径不调用normalize_raw，仍完整执行raw finish/cache后才解码。

覆盖补充：get_raw_layout属于配置能力快照算法；normalize_raw属于完成worker算法；start只消费实际采集plan；complete报告raw已完成证据，不能在complete前私自CPU归一化。capabilities、layout、channel info与所有plan在配置epoch冻结；clock/scan变化先停旧producer，旧lease保持旧info引用。所有路线保持已选PIO/IRQ/DMA，不因归一化成本改变采集方式。

验收预期增加：非本机字节序、左对齐、异构stride各一fixture，调用顺序严格finish→normalize→decode→terminal；标准布局只一块raw/canonical且只一次finish；半frame不写；normalize第k帧失败只公开k个完整前缀；两块池任一不足均零start；DMA路径不改PIO。




CC-08验收预期：在本Request临时资源release处设置屏障，batch Wait/GetResult保持Pending且Request不可Release；解除屏障后仅一次Terminal。normalize失败经过同一结算次序。stream在period mapping结算前不可Acquire，READY/APP backing在producer资源停止后仍有效且不可覆盖，Stop/Close继续遵守原应用lease归还屏障。

