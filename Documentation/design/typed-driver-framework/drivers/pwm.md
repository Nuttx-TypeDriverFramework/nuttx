# PWM：共享时基、精确占空比与安全输出

Contract version：1.0。状态：产品设计候选，尚未批准实施。

PWM不是byte流，固定C接口直接描述输出周期和通道。

## Host具名endpoint到本专业的映射

公共Host签名及resource选择唯一归[Host §2/§4/§9.2](../tooling/01-host-platform-config-compiler.md)，本页只拥有专业输入/运行算法/能力与生命周期，不复制公共C#类型或root登记表。以下是全资源覆盖边界，不表示全部芯片/器件已支持；实际instance没有的资源不虚构：

Named channel/group Enable with owner PwmConfig.

C/R/P/S/I/D if real + B timer/output coupling.

Frequency/duty/dead-time/shared period and pin/electrical limits; provider private divider plan.

Board只编写实际PCB/部件/source/线路与允许profile，产品Enable只记录该专业的合法业务选项，enabled集合才展开并合并完整共享闭包。配置字段分immutable fact、Board/package选择、product/runtime专业选项；变更phase由原owner规定。已批准ROOT/NESTED/NONE/runtime-only分类仍以[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)及本页默认recipe为准，不因Host endpoint存在创造新root或假adapter。Load纯验证；activation按实际reset/power/clock/pins/IRQ/DMA顺序prepare/apply/Observe，IRQ仅backend准备好后unmask。运行/重配/stop仍遵本页及core的实际quiesce、失败保留与反序释放，不允许HAL_OK代替Ready。

## 默认profile与GenericOpen初始化

分类与canonical投影见[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)，本页拥有专业验证及初始化recipe。本接口 profile按该唯一分类投影，不从当前schema遗漏推断支持范围。

安装1251配置/解析实际timing；Open不Start，不构造duty update；运行Start/Update沿原显式调用。

安装配置与执行运行操作分开；Query不重复初始化。全部必需默认/连接/transport/资源和配额须发布前验证完毕，不能以全零options试开，或在缺容量时静默补值。

本owner的私有纯validator精确为 `os_result os_pwm_validate_default_config(const os_pwm_config *source, uint32_t source_bytes)`，版本1.0，验证ABI、字段、递归引用及专业静态限制，禁止调用Configure或启动硬件；native离散可实现性仍由既有prepare/describe核实际能力。source/view同名专业类型，私有default_index selector。

## 1. 对象与资源

typed session代表一个channel或DT声明的同步channel组。base provider拥有时钟、计数模式和period；GPIO/pinmux、break input、complementary output为独立资源引用。同base所有active通道接受同一period和计数模式；修改只影响一个channel的duty不改变base。

## 2. 公开类型

    typedef struct os_pwm_session os_pwm_session;
    typedef struct {
      os_abi_header abi;
      uint64_t minimum_period_ns;
      uint64_t maximum_period_ns;
      uint64_t tick_ns;
      uint32_t complementary_supported; /* 0/1 */
      uint32_t atomic_group_update; /* 0/1 */
      uint64_t maximum_deadtime_ns;
      uint64_t tick_hz_numerator; /* exact counter ticks/second numerator, >0 */
      uint64_t tick_hz_denominator; /* exact denominator, >0 */
    } os_pwm_capabilities;
    typedef struct {
      os_abi_header abi;
      uint64_t period_ns;
      uint32_t duty_numerator;
      uint32_t duty_denominator;
      uint64_t deadtime_ns;
      uint32_t polarity; /* normal=0, inverted=1 */
      uint32_t center_aligned; /* 0/1 */
      uint32_t complementary; /* 0/1 */
      uint32_t inactive_value; /* logical 0/1 */
      uint64_t maximum_period_error_ns;
    } os_pwm_config;
    typedef struct {
      os_abi_header abi;
      uint64_t actual_period_ns;
      uint64_t actual_deadtime_ns;
      uint64_t actual_high_ticks;
      uint64_t actual_period_ticks;
      uint32_t running; /* 0/1 */
      uint32_t fault_latched; /* 0/1 */
    } os_pwm_state;
    typedef struct {
      os_abi_header abi;
      uint32_t channel_index;
      uint32_t numerator;
      uint32_t denominator;
      uint32_t reserved;
    } os_pwm_duty_update;

denominator为1..UINT32_MAX，numerator≤denominator；0和全占空比必须明确定义静态低/高，不靠compare溢出碰巧实现。period>0；deadtime≥0且只有complementary支持时非零。framework以64位安全算术计算ticks，四舍五入，actual_high_ticks/actual_period_ticks是实际比值的唯一报告。超过maximum_period_error_ns拒绝，不静默改频。

## 3. 完整API

    os_result os_pwm_open_channel(const char *, const os_device_open_options *, os_pwm_session **out);
    os_result os_pwm_get_capabilities(os_pwm_session *, os_pwm_capabilities *out);
    os_result os_pwm_configure(os_pwm_session *, const os_pwm_config *);
    os_result os_pwm_start(os_pwm_session *);
    os_result os_pwm_update_duty(os_pwm_session *, uint32_t numerator, uint32_t denominator);
    os_result os_pwm_update_group(os_pwm_session *, const os_pwm_duty_update *, uint32_t count);
    os_result os_pwm_get_state(os_pwm_session *, os_pwm_state *out);
    os_result os_pwm_stop(os_pwm_session *, os_deadline);
    os_result os_pwm_clear_fault(os_pwm_session *);
    os_result os_pwm_close(os_pwm_session *, os_deadline);
    os_result os_pwm_release(os_pwm_session *);

Open复用core02的公共options与Session factory，在Open申请CONFIG_OWNER；flags=0/SHARED只取得生成政策允许的查询Session，不授予输出修改权，不支持共享时Unsupported。默认profile在发布前安装，Open不自动Start。Configure仅Idle，检查已有配置owner并预检查shared base，不申请或升级权限；非owner的Configure/Start/UpdateDuty/UpdateGroup/Stop/ClearFault均PermissionDenied。第二owner或与现役共享政策冲突时Busy。Start在既定配置上使能输出；重复Start返回Busy。UpdateDuty在下一个安全reload边界生效，返回OK表示硬件接受更新，不承诺调用返回时已经产生新周期；GetState报告当前已生效ticks。Group只允许DT赋予本session控制的channel集合，count>0且channel唯一；原子组更新不支持时Unsupported，不串行假装原子。

Stop同步确认输出停止及inactive状态生效，截止时间不是允许仍运行时假成功。停止Timeout保持Stopping，后续可重复Stop/Close，不释放pin。ClearFault要求已Stop且break原因已经解除；不能用清标志绕过实际故障。同步修改/stop/GetState均不可在dispatcher调用，入口返回InvalidContext；callback仅可查询冻结Capabilities。

## 4. 状态与专业错误

Unconfigured→Idle→Running→Stopping→Idle；break转Fault，hardware立即关输出，诊断留存；恢复由owner显式ClearFault。Close停止输出、释放base与pad lease，成功后Release。PM与运行DT重配必须Stop全部同base受影响通道，不能瞬间改变其它输出。

domain=OS_DOMAIN_PWM；detail 1=PWM_BASE_CONFLICT、2=PWM_QUANTIZATION、3=PWM_BREAK_ACTIVE、4=PWM_DEADTIME_UNSUPPORTED。硬件输出精度、break延迟是capability与板测边界；框架不承担外部功率电路的闭环算法。

## 5. Binding和后端职责

DT字段base-ref、channel-indices(uint32数组)、pinctrl-default-ref、clock-ref、status；可选complementary-pin-ref、break-input-ref、period-ns、duty-numerator、duty-denominator、deadtime-ns、polarity、center-aligned、inactive-value。配置schema验证完整组合。

backend只报告timer ticks范围、deadtime编码及安全reload支持，设置已准备ticks、start/stop、读fault；framework负责有理数换算、共享冲突、原子组能力选择与resource lease。不额外挂DMA；高级DMA波形以后通过独立能力设计，不将普通PWM强制变为流。

## 6. 使用与验收

    os_result r = os_pwm_configure(pwm, &config);
    if (r.code == OS_OK) r = os_pwm_start(pwm);
    if (r.code == OS_OK) r = os_pwm_update_duty(pwm, 1, 3);
    os_result stopped = os_pwm_stop(pwm, deadline);
    if (stopped.code == OS_OK && os_pwm_close(pwm, deadline).code == OS_OK)
      os_pwm_release(pwm);

config按本页字段初始化，pwm是Open结果；每次操作失败应保留诊断，本示例展示结束屏障。

验收：0/100%及1/3精确报告；同base冲突拒绝；group不支持零部分写入；reload边界无半周期异常；break真实关输出；Stop/Close超时保留资源；DT重配闭包。预算为base/channel/session数量、reload操作上限和break服务延迟，未经测量不填固定微秒承诺。

## 7. 实施落点与typed backend接口

公开include/nuttx/typed/pwm.h；后端include/nuttx/typed/backend/pwm.h；公共策略drivers/typed/pwm/；arch与board目录只放SoC/HAL薄适配和资源报告。以下所有context仅厂商实例私有状态；具体操作参数仍typed，不存在通用void* Execute包。

    typedef struct {
      os_abi_header abi;
      uint64_t period_ticks;
      uint64_t high_ticks;
      uint64_t deadtime_ticks;
      uint32_t polarity;
      uint32_t center_aligned;
      uint32_t complementary;
      uint32_t inactive_value;
    } os_pwm_backend_config;
    typedef struct {
      os_abi_header abi;
      uint32_t channel_index;
      uint32_t reserved;
      uint64_t high_ticks;
    } os_pwm_backend_duty;
    typedef struct {
      os_abi_header abi;
      os_result (*get_capabilities)(void *, os_pwm_capabilities *);
      os_result (*configure)(void *, const os_pwm_backend_config *);
      os_result (*start)(void *);
      os_result (*update_group)(void *, const os_pwm_backend_duty *, uint32_t count);
      os_result (*get_state)(void *, os_pwm_state *);
      os_result (*clear_fault)(void *);
      os_result (*quiesce)(void *, os_deadline);
    } os_pwm_backend_ops;
    os_result os_pwm_backend_register(os_descriptor_id, const os_pwm_backend_ops *, void *);
    os_result os_pwm_backend_report_fault(os_descriptor_id, uint32_t active);

Register在启动依赖满足前一次注册，descriptor ID来自唯一PlatformDescription schema；ops保存在ROM、context为静态或受控heap，保持到设备注销屏障。必需方法必须非null，未支持可选能力仍提供返回Unsupported的函数，不空指针成功。输入plan/config指针只在调用或已接纳硬件借用期限内有效，由framework持有；厂商不保存应用裸指针。

backend完成/事件上报可以从ISR调用，但仅入有界内部队列/更新完成状态，不直接运行应用callback；quiesce/stop类成功必须表示硬件和相关IRQ已不再访问借用。硬件迟到报告按request/slot关联及设备generation仲裁，不改变已固定终态。与DMA有关的plan地址/epoch由framework准备并持有资源lease，backend不复制、不clean/invalidate、不自行选择pool；没有DMA的数据操作不虚构DMA plan。


### 能力冻结和公共状态对齐

专业domain唯一使用OS_DOMAIN_PWM；本页detail名称属于该domain内稳定常量，公共code/flags不重新定义。控制操作不创建公开Request；输出变化不借用调用者buffer。 公共Release/Close失败保留对象，失败Open/Submit不交付handle；GetResult在Pending时out不变，成功只表示得到终态，专业失败见completion.result。

必需Open/Configure/Start/UpdateDuty/GetState/Stop/Close/Release；UpdateGroup、complementary、deadtime、ClearFault由相应实际能力决定。 基础方法也必须校验当前器件类型，例如单channel DAC只支持Set，multi-channel支持SetGroup；无对应硬件能力时返回Unsupported，不能以C函数存在冒称能力支持。DTO的reserved均为0，output只有成功或本页明确partial字段才可读取；ops表abi采用公共版本规范。


## 8. 可直接实施的 PWM 控制事务

现存`drivers/timers/pwm.c`和`include/nuttx/timers/pwm.h`；拟议`drivers/typed/pwm/pwm.c`、`pwm_internal.h`及第7节头。旧PWM upper half不能与typed独立拥有同一timer base；板端仅复用底层寄存器实现，资源仍以provider唯一仲裁。

记录保存owner归属、Idle/Running/Stopping/Fault、已生效config、一个pending reload更新、fault latch、base/pad lease。group scratch容量为DT channel-indices长度，启动预分配；不同Session不能共享该scratch。capabilities.tick_hz_numerator/tick_hz_denominator是同一base provider时钟快照的唯一精确tick频率，二者非零且约分。tick_ns仅为ceil(10^9×denominator/numerator)的展示值，不用于量化。base provider给出冻结计数模式与时基epoch，后端不得私改prescaler；两字段追加于现有capabilities尾部，由现有get_capabilities一次返回，不建立第二get_timing能力源。

| 全部入口 / backend op | 确定执行路径 |
|---|---|
| os_pwm_open_channel / os_pwm_backend_register | factory/能力验证；默认配置仅初始化Idle |
| os_pwm_get_capabilities / get_capabilities | 冻结副本 |
| os_pwm_configure / configure | owner+Idle→验证全部有理数/电气→base兼容预约→准备ticks→写入成功后提交config |
| os_pwm_start / start | owner+Idle+无fault→使能→Running；失败保持安全停止 |
| os_pwm_update_duty | 构造本channel的一个内部update，走相同group事务 |
| os_pwm_update_group / update_group | owner+Running/Idle→范围与重复检查→完整计算scratch→一个backend调用；不拆分 |
| os_pwm_get_state / get_state | control guard读取已生效ticks/运行状态，失败out不变；不把pending当已生效 |
| os_pwm_stop / quiesce | owner→Stopping→安全inactive确认→Idle；超时保留资源 |
| os_pwm_clear_fault / clear_fault | owner+Idle/Fault但输出已停止→backend确认break解除→清latch |
| os_pwm_backend_report_fault | IRQ置fault latch，backend已硬件关断；worker保留诊断并撤销pending update |
| os_pwm_close / os_pwm_release | owner先Stop；只读Session只释放自身；core Close后Release |

伪码：`P=round(period_ns×tick_hz_numerator/(10^9×tick_hz_denominator)); H=round(P×duty_numerator/duty_denominator); D=round(deadtime_ns×tick_hz_numerator/(10^9×tick_hz_denominator))`，相等取较大整数；center aligned按backend公布的完整周期tick定义，不能额外暗乘2。使用checked商余分解避免中间乘积溢出；actual_period_ns/actual_deadtime_ns是精确tick时长按最近ns表示，误差门限以精确有理数比较，不先舍入逃过maximum_period_error_ns。先检查P非零、实际period误差、deadtime能力及补偿输出不重叠，再写任何寄存器。时钟epoch变化须同base全部Stop后取得新能力快照并重新Configure；已有GetState的ticks按其已生效配置epoch换算。能力读取或应用失败不提交新快照。Update取得控制预约后若有pending，先在family锁外调用backend get_state刷新该pending是否已应用：未应用返回Busy，确认已应用则在锁内清pending后继续接纳本次更新；不依赖应用GetState推进。backend get_state必须在全部pending group通道的reload已提交后才报告OK，否则返回Busy且out不变，不能仅以一个通道已匹配就确认整个group。0/100%转换为明确静态电平控制；不靠计数溢出。configure失败须保持旧配置或硬件已关闭且Fault，不容许失败后继续未知输出。

验收预期：三个channel中第三项非法时零写；第二个update在pending时Busy；fault与reload同刻以硬件关断优先且GetState fault=1；Stop超时不归还base；120MHz等非整数ns tick按有理数换算且实际值误差满足门限；不支持原子组更新明确Unsupported，不能偷偷串写。

### 实施共用入口的引用与本页记录约束

Open/Release、注册及generation校验调用[namespace factory](../core/02-device-namespace.md)；控制调用调用[control guard与终态仲裁](../core/05-request-event-lifecycle.md)，资源预留与归还调用[provider](../core/07-platform-resource-providers.md)。本页算法中的“接纳”指这些入口全部成功后的一次提交点，不另造owner、active-control计数或Request池。capabilities从注册时验证的冻结副本复制；读取实时硬件必须持control guard。Configure和所有修改入口仅检查现有owner，不隐式获取配置权。

family内部只有设备操作mutex与短IRQ状态锁；按core gate取得对象/配置引用后释放registry锁，再在设备mutex内预约操作并释放mutex，才调用provider/backend。IRQ只持IRQ锁更新预留记录；worker按设备mutex→IRQ锁取快照，释放两锁后做backend、资源归还和用户通知。不得持IRQ锁睡眠，不得持任何family锁执行callback，不得持设备mutex反向进入registry或跨设备provider。预约状态阻止竞争者穿过解锁的硬件调用窗口。

Session/Request/Subscription/control guard容量来自core05产品profile；本页附加pool容量也从同一生成profile/本页binding读取，启动时完整验证并预分配，运行时不扩池。容量耗尽在接纳前返回NoMemory；独占硬件或状态冲突Busy；不把pool不足改成另一执行方式。执行PIO/IRQ/DMA由已发布配置固定，DMA不可用返回原准备错误或Unsupported；bounce仅服从既有memory policy。有效buffer是调用者契约，校验长度、乘法溢出与memory report适配，不新增通用指针可读性探测。

GetResult、Close、Release、Cancel的公共屏障不在此重定义：拒绝不发布handle/不触发callback；已接纳对象通过可靠终态槽归还借用；失败quiesce保留记录、buffer与依赖引用，Close超时可重试。同步包装等待安全归还后才返回，即使因此超过deadline。以下验收是实施后必须执行的预期，当前仅完成文档静态核对。




### CC-04/05：Update 自主进展与查询上下文

UpdateDuty/UpdateGroup取得owner和control预约后，在锁外刷新已有pending；backend get_state的Busy只表示先前reload尚未全部生效，framework保留pending并返回Busy。OK表示完整group提交证据且state为当前状态，清pending后重新检查fault latch再发新update；break在刷新与提交间出现则不发新update。backend get_state是同步有界寄存器读，不等待下一reload，不能持家族mutex调用。调用get_state硬件失败保留pending/故障诊断，禁止覆盖未知状态。

Idle更新在backend成功返回时同步提交“下次Start使用的已配置ticks”，无需等待不会发生的reload，不留下运行pending；输出保持inactive。Running更新才建立pending。GetState报告Idle已配置ticks与running=0，Running仅报告确认生效的ticks；pending尚未完成时backend返回Busy/out不变。新Start使用最后一次Idle已提交配置，不能暗中使用旧duty。

GetState需要实时backend访问，只允许普通线程control guard；没有另设callback软件快照。callback可查冻结Capabilities，不可调用GetState。验收增加“不调用GetState、连续跨reload Update成功”、reload前Busy、Idle多次Update后一次Start采用最后值、break竞争零新更新、dispatcher查询零backend调用。

