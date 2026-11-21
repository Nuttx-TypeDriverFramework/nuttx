# RTC：UTC日历、校时与明确时间基准的闹钟

Contract version：1.0。状态：产品设计候选，尚未批准实施。

domain=RTC。RTC提供墙钟，不拥有系统monotonic deadline。

## Host具名endpoint到本专业的映射

公共Host签名及resource选择唯一归[Host §2/§4/§9.2](../tooling/01-host-platform-config-compiler.md)，本页只拥有专业输入/运行算法/能力与生命周期，不复制公共C#类型或root登记表。以下是全资源覆盖边界，不表示全部芯片/器件已支持；实际instance没有的资源不虚构：

Named RTC Enable with backup/power/source/alarm capacity policy.

C/P/V/I+B actual external oscillator/backup source; S only if actual output/pin.

Fixed/programmed low-speed source and wakeup routing/priority; wall-clock setting/alarm instant runtime.

Board只编写实际PCB/部件/source/线路与允许profile，产品Enable只记录该专业的合法业务选项，enabled集合才展开并合并完整共享闭包。配置字段分immutable fact、Board/package选择、product/runtime专业选项；变更phase由原owner规定。已批准ROOT/NESTED/NONE/runtime-only分类仍以[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)及本页默认recipe为准，不因Host endpoint存在创造新root或假adapter。Load纯验证；activation按实际reset/power/clock/pins/IRQ/DMA顺序prepare/apply/Observe，IRQ仅backend准备好后unmask。运行/重配/stop仍遵本页及core的实际quiesce、失败保留与反序释放，不允许HAL_OK代替Ready。

## 默认profile与GenericOpen初始化

分类与canonical投影见[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)，本页拥有专业验证及初始化recipe。本接口 profile为NONE；不安装算法/操作默认。

NONE，Open只观察backup/time能力，不SetTime、不ArmAlarm。

安装配置与执行运行操作分开；Query不重复初始化。全部必需默认/连接/transport/资源和配额须发布前验证完毕，不能以全零options试开，或在缺容量时静默补值。

## 1. 责任与资源

backup domain、low-speed clock、power retention与alarm IRQ为依赖。RTC节点可供共享读时间，写时间/校准由单owner控制。产品locale/timezone在应用层，RTC一律UTC；不在底层加入夏令时算法。闰秒首版不支持second=60，产品时间同步服务负责其确定策略。

## 2. 固定类型

    typedef struct os_rtc_session os_rtc_session;
    typedef struct {
      os_abi_header abi;
      uint16_t year; /* actual supported range by capabilities */
      uint8_t month; /* 1..12 */
      uint8_t day; /* 1..days in month */
      uint8_t hour; /* 0..23 */
      uint8_t minute; /* 0..59 */
      uint8_t second; /* 0..59 */
      uint8_t reserved;
      uint32_t nanosecond; /* 0..999999999 */
      uint32_t valid; /* 0/1: backup time initialized and trusted */
    } os_calendar_time;
    typedef struct {
      os_abi_header abi;
      uint16_t minimum_year;
      uint16_t maximum_year;
      uint32_t alarm_count;
      uint64_t resolution_ns;
      int32_t minimum_correction_ppb;
      int32_t maximum_correction_ppb;
      uint32_t retained_on_reset;
      uint32_t retained_without_main_power;
    } os_rtc_capabilities;
    typedef struct {
      os_abi_header abi;
      os_calendar_time when;
      uint32_t time_basis; /* UTC_ABSOLUTE=1 */
      uint32_t wake; /* 0/1 */
    } os_rtc_alarm;
    typedef struct {
      os_completion_header completion;
      os_calendar_time scheduled;
      os_calendar_time observed;
      uint64_t observed_monotonic_ns;
      uint32_t reason; /* MATCH=1, CROSSED_BY_SET_TIME=2 */
      uint32_t reserved;
    } os_rtc_alarm_result;
    typedef void (*os_rtc_completion)(void *, os_request_id, const os_rtc_alarm_result *);

Capabilities retained bits是实际board backup供电策略和硬件能力的交集，不仅“芯片有VBAT pin”。Calendar校验Gregorian leap-year、month/day完整组合。读取valid=0为Uninitialized，不输出伪日期；校时new_time.valid必须1。精度由resolution报告，纳秒部分硬件不支持则返回0而不假装ns精度。

## 3. 完整API

    os_result os_rtc_open(const char *, uint32_t open_flags, os_rtc_session **out);
    os_result os_rtc_get_capabilities(os_rtc_session *, os_rtc_capabilities *out);
    os_result os_rtc_get_time(os_rtc_session *, os_calendar_time *out);
    os_result os_rtc_set_time(os_rtc_session *, const os_calendar_time *);
    os_result os_rtc_set_correction(os_rtc_session *, int32_t correction_ppb);
    os_result os_rtc_set_alarm(os_rtc_session *, const os_rtc_alarm *,
                               os_rtc_completion, void *, os_request **out);
    os_result os_rtc_get_alarm_result(os_request *, os_rtc_alarm_result *out);
    os_result os_rtc_close(os_rtc_session *, os_deadline);
    os_result os_rtc_release(os_rtc_session *);

open_flags仅公共CONFIG_OWNER/SHARED合法组合，写方法需要owner。GetTime提供一致快照，不混合跨秒的日期和时间寄存器。SetTime同步应用全日期；不得改monotonic计数或使其它请求deadline跳变。SetCorrection正值表示RTC走得更快，以ppb为单位；可实现粒度和范围由capability，不能表达的精度Unsupported，不无声量化为错误方向。

SetAlarm非阻塞，time_basis只接受UTC_ABSOLUTE；when有效且严格晚于当前有效UTC，无重复闹钟隐藏语义。输入复制，不借用alarm结构。wake需要实际alarm电源/IRQ保持能力，否则Unsupported。可用hardware alarm槽不足Busy，不默认创造无限软件闹钟。

## 4. 校时、取消与保留

UTC前跳越过pending alarm时，alarm以OK终态且reason=CROSSED_BY_SET_TIME触发一次；UTC回跳后absolute target保持不变，等待再次到达该目标，不能重新触发terminal alarm。SetTime和alarm IRQ使用同一仲裁点，防止双completion。周期重复逻辑由上层显式再次Arm，防止隐式日历猜测。

Cancel用公共Request，关闭只取消属于本session的alarm，不停RTC基础计时或清backup domain。Close/drain成功后Release；GetTime读取实时硬件，和SetTime/Correction同属普通线程control guard操作；dispatcher调用均返回InvalidContext，只有冻结Capabilities查询可在callback使用。alarm结果携带观察monotonic时刻以供跨墙钟变化关联，不等同alarm调度basis。

domain=RTC，detail 1=TIME_UNINITIALIZED、2=BACKUP_LOST、3=ALARM_RANGE、4=CORRECTION_UNSUPPORTED、5=UTC_READ_INCONSISTENT。backup失效后GetTime返回Unavailable且out不变，诊断标失效；等待alarm终结IO_ERROR，不让无效时钟继续承诺唤醒。PM保持必要backup与wake，运行重配清backup需明确全部alarm终结、状态invalid，不能默认保时。

## 5. DT和验收

DT字段clock-ref、backup-domain-ref、irq-ref、status；可选wake-source、backup-supply-ref、initial-time-policy（INVALID=0或来自受信启动设置=1）、correction-ppb。初始实际时间是运行态，不把每次构建时间烧成“可信现在”。retention事实由platform report，不由DT虚构。

backend负责寄存器一致读、时钟失效、calendar写入、alarm program/stop和实际correction；framework拥有Gregorian校验、Request终态、校时越过策略与owner控制。

验收：跨秒读一致；闰年/世纪；valid丢失；前跳/回跳alarm一次；RTC修改不影响timer/deadline；wake supply失效；Cancel/SetTime/IRQ竞态；Close不清backup。预算为alarm slot数、calendar转换成本、wake/校准精度和retention验证，首板验证后冻结。

使用：Open shared→GetTime；时间服务Open owner→SetTime→SetAlarm；取消alarm后Wait、WaitCallbacks、Release；最后Close/Release，RTC计时继续。

## 7. 实施落点与typed backend接口

公开include/nuttx/typed/rtc.h；后端include/nuttx/typed/backend/rtc.h；公共策略drivers/typed/rtc/；arch与board目录只放SoC/HAL薄适配和资源报告。以下所有context仅厂商实例私有状态；具体操作参数仍typed，不存在通用void* Execute包。

    typedef struct {
      os_abi_header abi;
      os_result (*get_capabilities)(void *, os_rtc_capabilities *);
      os_result (*get_time)(void *, os_calendar_time *);
      os_result (*set_time)(void *, const os_calendar_time *);
      os_result (*set_correction)(void *, int32_t ppb);
      os_result (*arm_alarm)(void *, uint32_t slot, const os_calendar_time *);
      os_result (*stop_alarm)(void *, uint32_t slot, os_deadline);
    } os_rtc_backend_ops;
    os_result os_rtc_backend_register(os_descriptor_id, const os_rtc_backend_ops *, void *);
    os_result os_rtc_backend_report_alarm(os_descriptor_id, uint32_t slot,
                                         const os_calendar_time *, uint64_t monotonic_ns);

Register在启动依赖满足前一次注册，descriptor ID来自唯一PlatformDescription schema；ops保存在ROM、context为静态或受控heap，保持到设备注销屏障。必需方法必须非null，未支持可选能力仍提供返回Unsupported的函数，不空指针成功。输入plan/config指针只在调用或已接纳硬件借用期限内有效，由framework持有；厂商不保存应用裸指针。

backend完成/事件上报可以从ISR调用，但仅入有界内部队列/更新完成状态，不直接运行应用callback；quiesce/stop类成功必须表示硬件和相关IRQ已不再访问借用。硬件迟到报告按request/slot关联及设备generation仲裁，不改变已固定终态。与DMA有关的plan地址/epoch由framework准备并持有资源lease，backend不复制、不clean/invalidate、不自行选择pool；没有DMA的数据操作不虚构DMA plan。


### 能力冻结和公共状态对齐

专业domain唯一使用OS_DOMAIN_RTC；本页detail名称属于该domain内稳定常量，公共code/flags不重新定义。family_operation=1表示UTC alarm；不使用RTC domain解释monotonic timer。 公共Release/Close失败保留对象，失败Open/Submit不交付handle；GetResult在Pending时out不变，成功只表示得到终态，专业失败见completion.result。

必需Open/Capabilities/GetTime/SetTime/Close/Release；Correction可选。alarm_count>0时SetAlarm/GetAlarmResult必需，0时Unsupported。 基础方法也必须校验当前器件类型，例如单channel DAC只支持Set，multi-channel支持SetGroup；无对应硬件能力时返回Unsupported，不能以C函数存在冒称能力支持。DTO的reserved均为0，output只有成功或本页明确partial字段才可读取；ops表abi采用公共版本规范。


## 8. RTC slot 仲裁与墙钟事务

现存`drivers/timers/rtc.c`、`arch_rtc.c`、`arch_alarm.c`和`include/nuttx/timers/rtc.h`；拟议`drivers/typed/rtc/rtc.c`、`rtc_internal.h`及第7节头。typed共享底层backup资源，不通过字符RTC ioctl绕过owner；系统monotonic保持独立。

记录含UTC有效状态、最后一致快照、owner归属、alarm槽数组。槽数严格为能力alarm_count与实际硬件提供的同一数量，不能软件扩大；每槽保存FREE/ARMING/ARMED/STOPPING/RETIRED、Request、目标calendar、wake lease、候选reason和捕获snapshot。另有SetTime控制预约，所有校时/arm/IRQ终态在同一短锁序列化。无软件timer替代槽，Request池不足NoMemory、实际alarm槽用尽Busy。

| 全部入口 / backend op | 确定算法 |
|---|---|
| os_rtc_open / os_rtc_backend_register | factory/default不写“现在”，register读取真实valid与retention |
| os_rtc_get_capabilities / get_capabilities | 冻结副本 |
| os_rtc_get_time / get_time | control guard获取backend一致快照→校验范围/valid→成功才写out |
| os_rtc_set_time / set_time | owner→预约墙钟事务→停/屏蔽现有alarm的报告源并保留槽→写UTC→按新时间重排→发布快照 |
| os_rtc_set_correction / set_correction | owner→精确可表达检查→同步应用；不能表达返回Unsupported且零写 |
| os_rtc_set_alarm / arm_alarm | owner→校验UTC_ABSOLUTE/未来日期→预留Request/槽/可靠接收者及wake预约→原子Submitted→engine准备wake并arm |
| os_rtc_backend_report_alarm | IRQ只复制slot与calendar/mono→候选终态；worker确认slot安全停止后完成 |
| os_rtc_get_alarm_result | core终态副本 |
| os_rtc_close / stop_alarm | 仅取消本Session槽→停源并清pending→terminal/drain，不停基础RTC |
| os_rtc_release | Closed引用归还 |

SetTime伪码：`snapshot old; reserve mutation; stop each active slot (no slot reuse); set_time(new); for each pending target: if old<target<=new then candidate CROSSED; else rearm original target; resolve queued pre-write MATCH against same request exactly once; release mutation`。完成候选优先使用已经捕获的MATCH；仅无先前MATCH且实际前跳越过才CROSSED。回跳不改变目标。stop任何槽失败时不写时间，保留停止中的记录，已停槽可按旧目标恢复；写时间硬件失败且无法读出可信UTC时置invalid并终结pending alarm IO_ERROR。成功写时间后单槽rearm失败，该Request IO_ERROR，SetTime报告该硬件失败且GetTime仍显示已写新时间，不声称回滚成功。

report没有generation参数，故槽重用的必要屏障是stop_alarm成功必须清除硬件pending IRQ、等待该slot正在执行的ISR report退出，并由worker排空已排内部报告；完成后才RETIRED→FREE。不得仅将旧slot指向新Request。GetTime初始或backup丢失统一返回Unavailable/out不变，以TIME_UNINITIALIZED或BACKUP_LOST detail区分；本页前述“Uninitialized”是状态描述，不增加公共result code。

验收预期：两个硬件槽第三alarm Busy；2000-02-29合法、2100-02-29拒绝；前跳与IRQ并发仅一次完成；stop失败slot不可复用；回跳只等待原目标；close shared不清backup；校时失败后能读出新UTC时不得仍报告旧快照；单调deadline完全不变。

### 实施共用入口的引用与本页记录约束

Open/Release、注册及generation校验调用[namespace factory](../core/02-device-namespace.md)；控制调用调用[control guard与终态仲裁](../core/05-request-event-lifecycle.md)，资源预留与归还调用[provider](../core/07-platform-resource-providers.md)。本页算法中的“接纳”指这些入口全部成功后的一次提交点，不另造owner、active-control计数或Request池。capabilities从注册时验证的冻结副本复制；读取实时硬件必须持control guard。Configure和所有修改入口仅检查现有owner，不隐式获取配置权。

family内部只有设备操作mutex与短IRQ状态锁；按core gate取得对象/配置引用后释放registry锁，再在设备mutex内预约操作并释放mutex，才调用provider/backend。IRQ只持IRQ锁更新预留记录；worker按设备mutex→IRQ锁取快照，释放两锁后做backend、资源归还和用户通知。不得持IRQ锁睡眠，不得持任何family锁执行callback，不得持设备mutex反向进入registry或跨设备provider。预约状态阻止竞争者穿过解锁的硬件调用窗口。

Session/Request/Subscription/control guard容量来自core05产品profile；本页附加pool容量也从同一生成profile/本页binding读取，启动时完整验证并预分配，运行时不扩池。容量耗尽在接纳前返回NoMemory；独占硬件或状态冲突Busy；不把pool不足改成另一执行方式。执行PIO/IRQ/DMA由已发布配置固定，DMA不可用返回原准备错误或Unsupported；bounce仅服从既有memory policy。有效buffer是调用者契约，校验长度、乘法溢出与memory report适配，不新增通用指针可读性探测。

GetResult、Close、Release、Cancel的公共屏障不在此重定义：拒绝不发布handle/不触发callback；已接纳对象通过可靠终态槽归还借用；失败quiesce保留记录、buffer与依赖引用，Close超时可重试。同步包装等待安全归还后才返回，即使因此超过deadline。以下验收是实施后必须执行的预期，当前仅完成文档静态核对。




### CC-02/05：Alarm 接纳与实时读上下文

SetAlarm在公共Submitted点之前只做参数/已缓存有效UTC检查和Request、slot、可靠receiver容量预约；引擎随后取得真实UTC、wake依赖并arm。期间目标已经不再严格未来则该已接纳请求以ALARM_RANGE失败终态，不事后撤销token。arm内部同步IRQ能命中已Submitted slot；arm部分失败先stop_alarm/drain，再唯一可靠终态。Close在接纳和arm之间进入Closing时引擎跳过arm并按公共首因取消。此前“未来日期”验证不能为了验证借用未受保护backend；实际硬件时钟复核属于引擎。

GetTime始终是实时一致快照，必须普通线程control guard，不提供未定义的callback缓存时间语义。dispatcher中GetTime/SetTime/Correction直接InvalidContext，无backend调用；Capabilities只读冻结副本可用。验收覆盖arm内同步report、arm失败留下pending IRQ、Close夹入、dispatcher GetTime与Close竞争；均不得存在拒绝后callback或释放后硬件读。

