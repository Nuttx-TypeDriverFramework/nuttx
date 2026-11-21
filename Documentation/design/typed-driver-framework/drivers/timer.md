# Timer：单调期限、周期触发与捕获

Contract version：1.0。状态：产品设计候选，尚未批准实施。

公共类型和Request/Subscription屏障引用 [公共契约](../core/01-c-api-contract.md)。系统单调时间provider与可配置外设timer分开，应用不能重配系统deadline时间源。

## Host具名endpoint到本专业的映射

公共Host签名及resource选择唯一归[Host §2/§4/§9.2](../tooling/01-host-platform-config-compiler.md)，本页只拥有专业输入/运行算法/能力与生命周期，不复制公共C#类型或root登记表。以下是全资源覆盖边界，不表示全部芯片/器件已支持；实际instance没有的资源不虚构：

Named timer Enable selects hardware/resources and only an owner-defined default root if one exists. Arm/capture option records remain explicit runtime arguments; no synthetic Host capture default.

C/R/P/S/I/D if supported + B capture/trigger route.

Clock quantization/width/source/capture and priority under actual owner API; Enable does not automatically Arm a timer.

Board只编写实际PCB/部件/source/线路与允许profile，产品Enable只记录该专业的合法业务选项，enabled集合才展开并合并完整共享闭包。配置字段分immutable fact、Board/package选择、product/runtime专业选项；变更phase由原owner规定。已批准ROOT/NESTED/NONE/runtime-only分类仍以[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)及本页默认recipe为准，不因Host endpoint存在创造新root或假adapter。Load纯验证；activation按实际reset/power/clock/pins/IRQ/DMA顺序prepare/apply/Observe，IRQ仅backend准备好后unmask。运行/重配/stop仍遵本页及core的实际quiesce、失败保留与反序释放，不允许HAL_OK代替Ready。

## 默认profile与GenericOpen初始化

分类与canonical投影见[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)，本页拥有专业验证及初始化recipe。本接口 profile为NONE；不安装算法/操作默认。

NONE，Open只建立未Arm通道，时间源/counter资源来自已选平台；Arm/Capture必须由调用者给实际options。

安装配置与执行运行操作分开；Query不重复初始化。全部必需默认/连接/transport/资源和配额须发布前验证完毕，不能以全零options试开，或在缺容量时静默补值。

## 1. 对象和依赖

Timer节点代表计时通道，parent为共享base。base时钟、prescaler、counter宽度和触发路由由resource provider拥有；PWM、ADC/DAC触发、capture共用该base时联合校验。硬件不能同时满足时返回ConfigConflict，不能偷偷重配另一个session。

## 2. 固定类型和单位

    typedef struct os_timer_session os_timer_session;
    typedef struct {
      os_abi_header abi;
      uint64_t resolution_ns;
      uint64_t minimum_period_ns;
      uint64_t maximum_period_ns;
      uint32_t capture_supported; /* 0/1 */
      uint32_t counter_bits; /* 1..64 */
      uint32_t timestamp_kind; /* SW_CAPTURE=1, HW_CAPTURE=2 */
      uint32_t reserved;
    } os_timer_capabilities;
    typedef struct {
      os_abi_header abi;
      os_deadline first;
      uint64_t period_ns; /* 0=one-shot, >0=periodic */
      uint64_t maximum_lateness_ns;
    } os_timer_options;
    typedef struct {
      os_abi_header abi;
      uint64_t sequence;
      uint64_t scheduled_ns;
      uint64_t observed_ns;
      uint64_t missed_periods;
      uint32_t kind; /* FIRED=1, OVERRUN=2, CAPTURE=3 */
      uint32_t edge; /* capture rising=1/falling=2, non-capture=0 */
    } os_timer_event;
    typedef struct {
      os_completion_header completion;
      uint64_t fired_count;
      uint64_t missed_count;
    } os_timer_result;
    typedef struct {
      os_abi_header abi;
      uint32_t edge; /* rising=1, falling=2, both=3 */
      uint32_t reserved;
      os_device_id input_line;
    } os_timer_capture_options;
    typedef void (*os_timer_callback)(void *, const os_timer_event *);
    typedef void (*os_timer_completion)(void *, os_request_id, const os_timer_result *);

时刻均为系统单调ns；observed_ns是硬件compare/capture转换结果，若只有软件捕获须能力明确。maximum_lateness_ns表示可接受启动/服务预算，非承诺线程硬实时。未能满足时拒绝arm或终态失败；不会把callback派发延迟当作外设compare失败。

## 3. 完整API

    os_result os_timer_open(const char *, os_timer_session **out);
    os_result os_timer_get_capabilities(os_timer_session *, os_timer_capabilities *out);
    os_result os_timer_arm(os_timer_session *, const os_timer_options *,
                           os_timer_completion, void *context, os_request **out);
    os_result os_timer_subscribe(os_timer_session *, os_timer_callback, void *,
                                 os_subscription **out);
    os_result os_timer_capture_start(os_timer_session *, const os_timer_capture_options *);
    os_result os_timer_capture_stop(os_timer_session *, os_deadline);
    os_result os_timer_get_result(os_request *, os_timer_result *out);
    os_result os_timer_close(os_timer_session *, os_deadline);
    os_result os_timer_release(os_timer_session *);

Arm非阻塞；first不能为无限且必须晚于当前时刻；period必须落在capability范围，超出或量化误差超过maximum_lateness返回Unsupported。单session一个armed request，周期与capture互斥。one-shot触发后terminal OK；periodic持续到cancel/close/硬件失败，terminal带已触发/错过计数。completion只交付最终一次，周期每次通知走Subscription。

周期按first+n×period计划，乘加溢出前以IO_ERROR终结；调度迟到时跳到下一将来周期并计missed，不在dispatcher补发无限历史callback。事件队列有限，可合并周期事件并记录missed；可靠terminal不使用这个可丢队列。Capture为可选能力；启动前获取input-line/pin资源，不能绕过GPIO配置owner。

## 4. 生命周期和错误

Idle→Armed/Capturing→Stopping→Idle；Close进入Closing并停止源、terminal、drain。Cancel用os_request_cancel，OK仅接纳，随后Wait、WaitCallbacks、Release。周期request的borrow仅context，无用户数据buffer。Arm输入options复制到request，Submit返回后可销毁options。callback中可查询/非阻塞arm，但当前timer未terminal时Busy，不允许阻塞stop/close。

domain=OS_DOMAIN_TIMER；detail 1=TIMER_BASE_CONFLICT、2=COMPARE_RANGE、3=CAPTURE_OVERRUN、4=MONOTONIC_CONVERSION_FAILURE。RTC修改不改变timer；base frequency或CPU clock变更必须保持deadline continuity，不能安全切换则Busy/Unsupported。PM对active timer保留时钟或拒绝深睡；wake仅实际支持时可配置。

## 5. 设备树和后端

binding字段：base-ref、channel-index(uint32)、clock-ref、irq-ref、status；可选capture-input-ref、trigger-output-refs、wake-source、queue-depth(uint32>0)、minimum-period-ns、maximum-period-ns。这些期望约束不能增大counter能力。

backend报告实际tick frequency/counter bits、capture/compare范围，并负责设置compare、取capture、停止及ack；framework换算ns、消费backend唯一扩展的ticks、事件计数、Request终态和shared base lease。硬件wrap扩展需在最大可服务间隔内可靠采样，否则拒绝相应长时刻转换。

## 6. 使用与验收

    os_request *r = NULL;
    os_result accepted = os_timer_arm(timer, &options, completion, context, &r);
    if (accepted.code == OS_OK) {
      os_request_cancel(r);
      os_request_wait(r, deadline, &terminal);
      if (os_request_wait_callbacks(r, deadline).code == OS_OK)
        os_request_release(r);
    }

timer/options/completion/context/deadline由调用方按本页声明提供，terminal为os_request_result。Wait失败不得Release或销毁context；Close按公共屏障执行。

验收：one-shot terminal一次；period错过计数和deadline不漂移；cancel/IRQ竞态；计数器wrap；PWM共享base冲突；RTC校时不改变timer；capture溢出有报告；无ISR callback。预算包括base/channel lease数、period事件队列、最坏IRQ服务间隔与capture频率上限，待板测冻结。

## 7. 实施落点与typed backend接口

公开include/nuttx/typed/timer.h；后端include/nuttx/typed/backend/timer.h；公共策略drivers/typed/timer/；arch与board目录只放SoC/HAL薄适配和资源报告。以下所有context仅厂商实例私有状态；具体操作参数仍typed，不存在通用void* Execute包。

    typedef struct {
      os_abi_header abi;
      uint64_t extended_ticks;
      uint64_t tick_hz;
      uint64_t monotonic_ns;
      uint64_t clock_epoch;
      uint64_t uncertainty_ns;
    } os_timer_counter_sample;
    typedef struct {
      os_abi_header abi;
      os_result (*get_capabilities)(void *, os_timer_capabilities *);
      os_result (*arm_compare)(void *, os_request_id, uint64_t absolute_tick);
      os_result (*start_capture)(void *, const os_timer_capture_options *);
      os_result (*read_counter)(void *, os_timer_counter_sample *sample);
      os_result (*quiesce)(void *, os_deadline);
    } os_timer_backend_ops;
    os_result os_timer_backend_register(os_descriptor_id, const os_timer_backend_ops *, void *);
    os_result os_timer_backend_report_compare(os_descriptor_id, os_request_id, uint64_t extended_ticks,
                                               uint64_t clock_epoch);
    os_result os_timer_backend_report_capture(os_descriptor_id, uint64_t extended_ticks,
                                             uint64_t clock_epoch, uint32_t edge, uint32_t overrun);
    os_result os_timer_backend_report_fault(os_descriptor_id, uint64_t clock_epoch, os_result);

Register在启动依赖满足前一次注册，descriptor ID来自唯一PlatformDescription schema；ops保存在ROM、context为静态或受控heap，保持到设备注销屏障。必需方法必须非null，未支持可选能力仍提供返回Unsupported的函数，不空指针成功。输入plan/config指针只在调用或已接纳硬件借用期限内有效，由framework持有；厂商不保存应用裸指针。

backend完成/事件上报可以从ISR调用，但仅入有界内部队列/更新完成状态，不直接运行应用callback；quiesce/stop类成功必须表示硬件和相关IRQ已不再访问借用。硬件迟到报告按request/slot关联及设备generation仲裁，不改变已固定终态。与DMA有关的plan地址/epoch由framework准备并持有资源lease，backend不复制、不clean/invalidate、不自行选择pool；没有DMA的数据操作不虚构DMA plan。


### 能力冻结和公共状态对齐

专业domain唯一使用OS_DOMAIN_TIMER；本页detail名称属于该domain内稳定常量，公共code/flags不重新定义。family_operation=1表示timer arm；one-shot/periodic由request复制的options区分。 公共Release/Close失败保留对象，失败Open/Submit不交付handle；GetResult在Pending时out不变，成功只表示得到终态，专业失败见completion.result。

必需Open/Capabilities/Arm/GetResult/Close/Release；Subscribe提供有界周期通知。CaptureStart/Stop是可选能力。 基础方法也必须校验当前器件类型，例如单channel DAC只支持Set，multi-channel支持SetGroup；无对应硬件能力时返回Unsupported，不能以C函数存在冒称能力支持。DTO的reserved均为0，output只有成功或本页明确partial字段才可读取；ops表abi采用公共版本规范。


## 8. 可直接实施的 Timer 算法

现存`drivers/timers/timer.c`、`capture.c`、`oneshot.c`以及`include/nuttx/timers/timer.h`是原upper/lower half；不复用其字符回调作为typed应用dispatcher。拟议`drivers/typed/timer/timer.c`、`timer_internal.h`与第7节两个typed头。系统`arch_timer.c`继续拥有monotonic时源，不能注册为可重配应用timer。

记录：channel保存Idle/Armed/Capturing/Stopping、active Request或capture reservation、base lease、backend原子counter sample及转换锚点{mono_ns, extended_tick, hz, clock_epoch, uncertainty_ns}；Request保存复制options、下一个n、fired/missed。事件队列由queue-depth指定；单channel一个armed记录，不额外无界队列。capture input资源由provider以capture用途取得兼容lease，已有不兼容GPIO配置返回ConfigConflict。

| 全部入口 / backend op | 确定执行路径 |
|---|---|
| os_timer_open / os_timer_backend_register | factory及通道资源注册；Open不arm、不申请系统时间源控制 |
| os_timer_get_capabilities / get_capabilities | 冻结能力 |
| os_timer_arm / read_counter / arm_compare | 验证first与period→预留Request/可靠接收者/base预约→原子Submitted→engine读取sample锚点→checked换算目标tick→arm |
| os_timer_subscribe | core订阅池登记，无订阅也照常计fired/missed |
| os_timer_capture_start / start_capture | Idle预约→input/base lease→read_counter建立同样锚点→预留capture事件记录并置Armed→启capture；失败quiesce后逆序归还 |
| os_timer_capture_stop / quiesce | 置Stopping→quiesce→清capture记录/归还input→Idle；失败保留 |
| os_timer_backend_report_compare | 匹配request ID→一次计数→一次或周期算法→可靠终态 |
| os_timer_backend_report_capture | 验证扩展tick/epoch→转换→有界CAPTURE事件；overrun生成明确丢失诊断 |
| os_timer_get_result | core终态副本与family_operation检查 |
| os_timer_close / quiesce | 拒新arm/capture，取消当前Request或停止capture，再drain订阅 |
| os_timer_release | Closed引用释放 |

转换使用商余分解或checked宽乘除，目标tick采用最近整数且相等取较晚tick；实际ns与目标差不超过maximum_lateness。framework不二次扩展counter；backend报告扩展连续性丢失时以MONOTONIC_CONVERSION_FAILURE终结，不猜圈数。periodic伪码：`on_compare(k): fired++; now=monotonic(); next=n+1; while mathematically next_target<=now compute next=floor((now-first)/period)+1; missed += next-(n+1); checked target=first+next*period; arm_compare(target); n=next`。用一次除法跳过，不执行历史次数循环；溢出或rearm失败先quiesce再终态。one-shot report也需确认compare源不再访问该Request才终态。取消与IRQ争同一终态状态，输方仅停止/清理，不能重复计数或callback。

验收预期：延后3周期只发有限事件并报告missed；n乘加溢出停止；cancel抢先则compare不再成功完成；capture stop超时保留input lease；同base PWM冲突在第一次寄存器写前拒绝；Close成功后订阅和completion均无后续调用。

### 实施共用入口的引用与本页记录约束

Open/Release、注册及generation校验调用[namespace factory](../core/02-device-namespace.md)；控制调用调用[control guard与终态仲裁](../core/05-request-event-lifecycle.md)，资源预留与归还调用[provider](../core/07-platform-resource-providers.md)。本页算法中的“接纳”指这些入口全部成功后的一次提交点，不另造owner、active-control计数或Request池。capabilities从注册时验证的冻结副本复制；读取实时硬件必须持control guard。Configure和所有修改入口仅检查现有owner，不隐式获取配置权。

family内部只有设备操作mutex与短IRQ状态锁；按core gate取得对象/配置引用后释放registry锁，再在设备mutex内预约操作并释放mutex，才调用provider/backend。IRQ只持IRQ锁更新预留记录；worker按设备mutex→IRQ锁取快照，释放两锁后做backend、资源归还和用户通知。不得持IRQ锁睡眠，不得持任何family锁执行callback，不得持设备mutex反向进入registry或跨设备provider。预约状态阻止竞争者穿过解锁的硬件调用窗口。

Session/Request/Subscription/control guard容量来自core05产品profile；本页附加pool容量也从同一生成profile/本页binding读取，启动时完整验证并预分配，运行时不扩池。容量耗尽在接纳前返回NoMemory；独占硬件或状态冲突Busy；不把pool不足改成另一执行方式。执行PIO/IRQ/DMA由已发布配置固定，DMA不可用返回原准备错误或Unsupported；bounce仅服从既有memory policy。有效buffer是调用者契约，校验长度、乘法溢出与memory report适配，不新增通用指针可读性探测。

GetResult、Close、Release、Cancel的公共屏障不在此重定义：拒绝不发布handle/不触发callback；已接纳对象通过可靠终态槽归还借用；失败quiesce保留记录、buffer与依赖引用，Close超时可重试。同步包装等待安全归还后才返回，即使因此超过deadline。以下验收是实施后必须执行的预期，当前仅完成文档静态核对。



### CC-02/03：Submitted 与唯一counter扩展责任

Arm在硬件调用前完成公共Submitted提交并交付一个Request引用；engine才读counter/prepare/arm。arm内同步report已能找到Submitted记录；arm写部分寄存器后失败也属于已接纳操作，必须quiesce后可靠终态，不得改成拒绝/out=NULL。Close在Submitted与arm之间获胜时engine不启动硬件，按首因取消终态。capture无公开Request但在start_capture前已预留内部记录、源generation、可靠故障状态和订阅队列；首IRQ只能绑定该已Armed记录。失败启动仍先quiesce/drain再撤销，不能以未返回成功为由释放正在用的记录。

os_timer_counter_sample为backend本地C DTO，align8/size48：abi@0，extended_ticks@8、tick_hz@16、monotonic_ns@24、clock_epoch@32、uncertainty_ns@40。tick_hz非零；同epoch恒定。read_counter返回一个一致sample：backend读mono_before、原子扩展counter、mono_after，确认clock_epoch三者相同；monotonic_ns取区间中点，uncertainty_ns向上取半区间加counter读取/量化误差。失败out不变。单次取样不在framework猜重试：Arm若不确定度已超maximum_lateness则该已接纳Request终态Unsupported；capture若超capability.resolution_ns则在启源前失败。resolution_ns须保守涵盖counter量化及该捕获实现允许的最大锚点误差，不只抄寄存器tick周期。

backend在该base启动时原子读取raw初始化extended=raw、保存独立monotonic服务时刻并启动维护源；计数器reset或频率切换必须新clock_epoch，不能沿用旧高位。backend唯一维护raw counter wrap与capture归圈；framework收到的全部report都是uint64扩展ticks，绝不再次按counter_bits拼高位。read_counter与capture/compare report必须来自相同clock_epoch和扩展状态。backend内部算法：
- counter_bits=b<64时M=2^b，单个定时overflow采样源独立于应用arm/capture生命周期运行；其最坏服务间隔严格小于M/2 ticks，由平台IRQ/时钟预算验证。每次服务先用独立系统monotonic检查实际服务间隔严格小于M/(2×tick_hz)，超界即判扩展连续性失效；再用上一raw与新raw模M差d累加extended，d<M/2才可接受。硬件overflow pending与raw由backend短IRQ锁保护并重复读状态得到同一快照，不把“先读高位再读raw”当原子。
- 捕获锁存raw C后，在该中断内取得一致raw R与extended E；age=(R-C) mod M，且采集到服务间隔已证明<M/2时captured=E-age。capture必须在服务期间不被覆盖；发生overcapture、age不满足界限或独立overflow源错失服务证明时停止源并report_fault，不能把未知圈capture交付为正常事件。
- b=64时直接原子读64位counter；32位CPU用硬件latch或high-low-high一致重读。extended加法溢出前停止并report_fault；禁止uint64绕回伪单调。具有硬件链式扩展counter的backend可直接读全宽值，但仍满足原子性及timestamp契约，不并行维护第二套软件圈数。
- 平台不能达到上述软件服务预算时使用真实硬件链式/捕获高位方案；未具备任何可证明方案的binding不宣称HW_CAPTURE。该选择由backend实现和平台预算决定，不把每次正常wrap交给framework以Unsupported回避。

framework Arm与CaptureStart均先read_counter建立锚点。转换为checked `sample.monotonic_ns + (event_ticks-sample.extended_ticks)*10^9/tick_hz`，负差也用有界有符号距离处理，不作uint64下溢；误差包括sample.uncertainty与tick量化。运行clock变更先停止同base所有活动使用者，再递增epoch并新建锚点；报告epoch不匹配只能丢弃旧源报告，不归入新捕获。report_fault(desc, epoch, error)只接受失败结果，IRQ可靠故障槽更新；worker停止源，当前arm可靠失败终态，capture停止并保留诊断，关闭lease走同一quiesce屏障。fault槽不使用可丢capture队列。

新增入口覆盖：read_counter→锚点算法；os_timer_backend_report_fault→可靠源故障；两个report的clock_epoch→同源仲裁。验收新增：首次仅CaptureStart；wrap前锁存/wrap后处理得到相邻时间；独立采样超M/2不发布假capture；64位溢出失败；取样被抢占超误差预算；arm内同步report/部分失败/Close夹入均一个已接纳token、一个终态。



