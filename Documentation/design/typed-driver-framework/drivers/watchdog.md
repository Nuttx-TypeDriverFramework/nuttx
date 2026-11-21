# Watchdog：系统owner、真实窗口与不可停止硬件

Contract version：1.0。状态：产品设计候选，尚未批准实施。

domain=WATCHDOG。看门狗是系统安全运行资源，不能按普通可随意close的外设设计。

## Host具名endpoint到本专业的映射

公共Host签名及resource选择唯一归[Host §2/§4/§9.2](../tooling/01-host-platform-config-compiler.md)，本页只拥有专业输入/运行算法/能力与生命周期，不复制公共C#类型或root登记表。以下是全资源覆盖边界，不表示全部芯片/器件已支持；实际instance没有的资源不虚构：

Named watchdog Enable with owner timeout/window options.

C/R/P/I if actual + low-power/fixed source constraints.

Clock-derived representable window, irreversible start/no-stop capability; Feed stays runtime.

Board只编写实际PCB/部件/source/线路与允许profile，产品Enable只记录该专业的合法业务选项，enabled集合才展开并合并完整共享闭包。配置字段分immutable fact、Board/package选择、product/runtime专业选项；变更phase由原owner规定。已批准ROOT/NESTED/NONE/runtime-only分类仍以[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)及本页默认recipe为准，不因Host endpoint存在创造新root或假adapter。Load纯验证；activation按实际reset/power/clock/pins/IRQ/DMA顺序prepare/apply/Observe，IRQ仅backend准备好后unmask。运行/重配/stop仍遵本页及core的实际quiesce、失败保留与反序释放，不允许HAL_OK代替Ready。

## 默认profile与GenericOpen初始化

分类与canonical投影见[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)，本页拥有专业验证及初始化recipe。本接口 profile按该唯一分类投影，不从当前schema遗漏推断支持范围。

验证1334；Generic flags0映射只读SHARED，显式CONFIG_OWNER才是system service控制Session。按原WDT owner的显式start规则启动，不因Query Feed或改变已不可停watchdog；不支持安全安装/能力不符发布前拒绝。

安装配置与执行运行操作分开；Query不重复初始化。全部必需默认/连接/transport/资源和配额须发布前验证完毕，不能以全零options试开，或在缺容量时静默补值。

本owner的私有纯validator精确为 `os_result os_watchdog_validate_default_config(const os_watchdog_config *source, uint32_t source_bytes)`，版本1.0，验证ABI、字段、递归引用及专业静态限制，禁止调用Configure或启动硬件；native离散可实现性仍由既有prepare/describe核实际能力。source/view同名专业类型，私有default_index selector。

## 1. 责任

仅系统watchdog service持有CONFIG_OWNER，应用健康报告由该系统服务汇总，不让多个应用直接随机feed。session代表控制关系，不代表硬件电源寿命。BSP报告bootloader已经启动的实际watchdog状态，OS不能假设Open前未Running。

## 2. 固定类型

    typedef struct os_watchdog_session os_watchdog_session;
    typedef struct {
      os_abi_header abi;
      uint64_t minimum_timeout_ns;
      uint64_t maximum_timeout_ns;
      uint64_t resolution_ns;
      uint32_t stoppable; /* actual after-start capability */
      uint32_t window_supported;
      uint32_t reconfigure_while_running;
      uint32_t continues_in_sleep;
    } os_watchdog_capabilities;
    typedef struct {
      os_abi_header abi;
      uint64_t timeout_ns;
      uint64_t earliest_feed_ns; /* 0=no window lower bound */
      uint64_t maximum_error_ns;
    } os_watchdog_config;
    typedef struct {
      os_abi_header abi;
      uint64_t actual_timeout_ns;
      uint64_t actual_earliest_feed_ns;
      uint64_t last_feed_monotonic_ns;
      uint64_t next_feed_earliest_ns;
      uint64_t next_feed_latest_ns;
      uint32_t running;
      uint32_t reset_cause; /* NONE=0, WATCHDOG=1, OTHER=2, UNKNOWN=3 */
      uint32_t time_bounds_valid;
      uint32_t owner_present;
    } os_watchdog_state;

0≤earliest_feed_ns<timeout_ns，timeout在capability范围内；量化误差≤maximum_error_ns，否则Unsupported。next_feed_latest_ns是保守安全期限，考虑实际低速clock误差、框架服务开销及窗口，不将名义timeout宣称精确。bootloader遗留last_feed未知时time_bounds_valid=0，系统启动必须有明确接管feed方案，不能猜剩余时间。

## 3. 完整API

    os_result os_watchdog_open(const char *, uint32_t open_flags, os_watchdog_session **out);
    os_result os_watchdog_get_capabilities(os_watchdog_session *, os_watchdog_capabilities *out);
    os_result os_watchdog_get_state(os_watchdog_session *, os_watchdog_state *out);
    os_result os_watchdog_start(os_watchdog_session *, const os_watchdog_config *);
    os_result os_watchdog_feed(os_watchdog_session *);
    os_result os_watchdog_reconfigure(os_watchdog_session *, const os_watchdog_config *);
    os_result os_watchdog_stop(os_watchdog_session *, os_deadline);
    os_result os_watchdog_close(os_watchdog_session *, os_deadline);
    os_result os_watchdog_release(os_watchdog_session *);

Open only CONFIG_OWNER for system service，SHARED用于只读诊断，不授予feed/start权。Start要求真实未Running，已启动返回Busy且GetState可接管。Feed非阻塞并验证最早窗口，too-early返回InvalidArgument，绝不真的触发会导致reset的feed；在最晚安全期之后IO_ERROR，不能假定仍有补救时间。实际无法确认reset边界时状态声明time_bounds_valid=0并要求系统策略处理。

Reconfigure需要能力，评估旧窗口仍可执行的新配置过程，并返回实际新bounds；不能重配则Unsupported。Stop只有stoppable=1才接纳；否则Unsupported，保持Running。Close owner且Running不可停止时Busy：不归还owner、不宣称禁用；系统owner须保持到shutdown/reset。共享只读session可正常Close。不可停watchdog不提供隐藏自动转交接管，以免喂狗责任无人承担。

## 4. 动态配置和PM

系统资源迁移计算watchdog持续运行时间预算：停止受影响设备、完成request/cache/copyback、应用clock/电源、恢复服务的最坏时长，必须小于下一安全feed窗口，并包含guard margin。未知时间或没有不中断feeding的架构hook时Busy/Unsupported，不为“配置必须完成”关闭watchdog。

stoppable可在明确产品策略许可时停后重启；不可停实例不得被DT status=disabled运行重配停掉。clock切换若改变真实timeout必须在同一受控transition重新报告bounds；watchdog service不能依赖将被停的唯一timer/dispatcher。PM睡眠时若continues_in_sleep且无法合时唤醒feeding，则拒绝该sleep，不默认停狗。

## 5. 状态、错误及后端

Stopped→Running；真实硬件Fault/ResetPending由state/诊断反映，不能用软件变量伪造Stopped。domain=WATCHDOG detail 1=FEED_TOO_EARLY、2=FEED_TOO_LATE、3=CANNOT_STOP、4=TRANSITION_EXCEEDS_WINDOW、5=BOOT_HANDOFF_UNKNOWN。ResetCause来自实际持久reset flags，未知就是UNKNOWN。

backend报告真正window/clock/stop能力、开始/更新/喂硬件和实际启动状态；framework拥有owner、deadline预算、配置验证及PM/DT冲突。Feed允许system realtime线程调用，不在一般应用dispatcher公开ISR特权；不创建event队列或DMA计划。

## 6. DT、使用和验收

DT：clock-ref、power-ref、status、owner-service-ref；可选timeout-ns、earliest-feed-ns、transition-guard-ns、boot-running-policy（REQUIRE_HANDOFF=1）。owner-service-ref为系统配置身份，不保存函数指针；硬件不能停止的事实来自backend，不由DT覆盖。

使用：系统owner Open→GetState→按boot handoff接管或Start→周期读取bounds并Feed；正常不可停实例不Close owner，停机交给系统reset流程。只读诊断GetState后Close/Release。

验收：窗口早feed不写硬件；迟feed具名失败；不可停Stop Unsupported和Close Busy；boot未知状态不能伪Stopped；runtime DT disabled拒绝；PM保活；真实timeout误差。预算冻结feeding服务最坏延迟、clock误差、guard及重配/睡眠最长时间，必须首板测量后验收。

## 7. 实施落点与typed backend接口

公开include/nuttx/typed/watchdog.h；后端include/nuttx/typed/backend/watchdog.h；公共策略drivers/typed/watchdog/；arch与board目录只放SoC/HAL薄适配和资源报告。以下所有context仅厂商实例私有状态；具体操作参数仍typed，不存在通用void* Execute包。

    typedef struct {
      os_abi_header abi;
      os_result (*get_capabilities)(void *, os_watchdog_capabilities *);
      os_result (*get_state)(void *, os_watchdog_state *);
      os_result (*start)(void *, const os_watchdog_config *);
      os_result (*feed)(void *);
      os_result (*reconfigure)(void *, const os_watchdog_config *);
      os_result (*stop)(void *, os_deadline);
    } os_watchdog_backend_ops;
    os_result os_watchdog_backend_register(os_descriptor_id, const os_watchdog_backend_ops *, void *);

Register在启动依赖满足前一次注册，descriptor ID来自唯一PlatformDescription schema；ops保存在ROM、context为静态或受控heap，保持到设备注销屏障。必需方法必须非null，未支持可选能力仍提供返回Unsupported的函数，不空指针成功。输入plan/config指针只在调用或已接纳硬件借用期限内有效，由framework持有；厂商不保存应用裸指针。

backend完成/事件上报可以从ISR调用，但仅入有界内部队列/更新完成状态，不直接运行应用callback；quiesce/stop类成功必须表示硬件和相关IRQ已不再访问借用。硬件迟到报告按request/slot关联及设备generation仲裁，不改变已固定终态。与DMA有关的plan地址/epoch由framework准备并持有资源lease，backend不复制、不clean/invalidate、不自行选择pool；没有DMA的数据操作不虚构DMA plan。


### 能力冻结和公共状态对齐

专业domain唯一使用OS_DOMAIN_WDT；本页detail名称属于该domain内稳定常量，公共code/flags不重新定义。无应用Request型操作；Feed要求系统owner权限。 公共Release/Close失败保留对象，失败Open/Submit不交付handle；GetResult在Pending时out不变，成功只表示得到终态，专业失败见completion.result。

必需Open/Capabilities/GetState/Start/Feed/Close/Release；Stop、Running Reconfigure必须按真实capability返回Unsupported或实现，不能空成功。 基础方法也必须校验当前器件类型，例如单channel DAC只支持Set，multi-channel支持SetGroup；无对应硬件能力时返回Unsupported，不能以C函数存在冒称能力支持。DTO的reserved均为0，output只有成功或本页明确partial字段才可读取；ops表abi采用公共版本规范。


## 8. Watchdog 控制与接管实施规格

现存`drivers/timers/watchdog.c`与`include/nuttx/timers/watchdog.h`；拟议`drivers/typed/watchdog/watchdog.c`、`watchdog_internal.h`及第7节头。原upper-half自动feeding机制与typed系统service不能各自成为同一硬件的喂狗owner。

设备记录保存真实running、已验证bounds、last_feed、boot handoff有效性、owner Session与control reservation；无Request/event/DMA池。唯一owner来自owner-service-ref与core权限，SHARED诊断不改变喂狗路径。能力/真实运行状态在注册读取，Open不重置硬件、不喂一次来“初始化”。boot未知last_feed且time_bounds_valid=0时Feed返回Unavailable/BOOT_HANDOFF_UNKNOWN，不猜窗口；板端启动协调器必须提供有效交接或明确允许的非窗口接管事实，才能发布有效bounds。

| 全部入口 / backend op | 确定算法 |
|---|---|
| os_watchdog_open / os_watchdog_backend_register | factory验证service归属，register保留boot running事实 |
| os_watchdog_get_capabilities / get_capabilities | 冻结真实stop/window能力 |
| os_watchdog_get_state / get_state | control guard读取实时事实，按真实硬件更新bounds后复制 |
| os_watchdog_start / start | owner+Stopped→量化与窗口验证→预约→start成功再记Running/起始feed边界 |
| os_watchdog_feed / feed | owner+Running+有效bounds→读mono→窗口检查→单次硬件feed→成功更新last/bounds |
| os_watchdog_reconfigure / reconfigure | owner+能力→验证操作最坏时间落在旧安全窗口→预约→应用→重新读取真实bounds |
| os_watchdog_stop / stop | owner+stoppable→停止证明→Stopped；失败保持实际running |
| os_watchdog_close | 只读直接core；owner Running不可停立即Busy且保留owner；可停走Stop后core |
| os_watchdog_release | 仅Closed；从不隐式喂狗或转移责任 |

Feed预约必须是非阻塞尝试：其它控制在途返回Busy，绝不等mutex占用到错过窗口。伪码：`try_reserve; if !bounds_valid reject; now=mono; if now<earliest reject without feed; if now>=latest reject; feed(); snapshot=get_state(); publish only trustworthy bounds; release`。进入backend前预算含其最坏耗时guard；backend feed失败不能更新last_feed为当前软件时间，应读回真实状态，无法确认则time_bounds_valid=0。Feed不经一般dispatcher队列，系统实时service直接调用既有非阻塞入口；仍不得在普通callback中作同步硬件控制。

重配失败若硬件已经接受部分新参数，backend get_state返回实际bounds；framework不能继续用旧timeout。硬件无法读出则invalid bounds并向系统服务报错，保留owner直到reset。所有Close错误保持唯一责任引用，绝不因引用计数归零自动停止或自动代喂。

验收预期：too-early/too-late backend feed调用次数为0；Feed与Reconfigure只有一个取得预约，另一个Busy；不可停Close返回Busy后owner_present仍1；启动遗留Running不再次Start；feed写失败不伪更新last；PM/DT预算超过窗口在迁移前拒绝。实际窗口/复位只在后续板测证明，本文不声称已测。

### 实施共用入口的引用与本页记录约束

Open/Release、注册及generation校验调用[namespace factory](../core/02-device-namespace.md)；控制调用调用[control guard与终态仲裁](../core/05-request-event-lifecycle.md)，资源预留与归还调用[provider](../core/07-platform-resource-providers.md)。本页算法中的“接纳”指这些入口全部成功后的一次提交点，不另造owner、active-control计数或Request池。capabilities从注册时验证的冻结副本复制；读取实时硬件必须持control guard。Configure和所有修改入口仅检查现有owner，不隐式获取配置权。

family内部只有设备操作mutex与短IRQ状态锁；按core gate取得对象/配置引用后释放registry锁，再在设备mutex内预约操作并释放mutex，才调用provider/backend。IRQ只持IRQ锁更新预留记录；worker按设备mutex→IRQ锁取快照，释放两锁后做backend、资源归还和用户通知。不得持IRQ锁睡眠，不得持任何family锁执行callback，不得持设备mutex反向进入registry或跨设备provider。预约状态阻止竞争者穿过解锁的硬件调用窗口。

Session/Request/Subscription/control guard容量来自core05产品profile；本页附加pool容量也从同一生成profile/本页binding读取，启动时完整验证并预分配，运行时不扩池。容量耗尽在接纳前返回NoMemory；独占硬件或状态冲突Busy；不把pool不足改成另一执行方式。执行PIO/IRQ/DMA由已发布配置固定，DMA不可用返回原准备错误或Unsupported；bounce仅服从既有memory policy。有效buffer是调用者契约，校验长度、乘法溢出与memory report适配，不新增通用指针可读性探测。

GetResult、Close、Release、Cancel的公共屏障不在此重定义：拒绝不发布handle/不触发callback；已接纳对象通过可靠终态槽归还借用；失败quiesce保留记录、buffer与依赖引用，Close超时可重试。同步包装等待安全归还后才返回，即使因此超过deadline。以下验收是实施后必须执行的预期，当前仅完成文档静态核对。

