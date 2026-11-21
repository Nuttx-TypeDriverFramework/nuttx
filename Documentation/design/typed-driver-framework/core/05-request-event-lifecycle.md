# 请求、事件与生命周期详细设计

Contract version：1.0。状态：产品设计候选，尚未批准实施。

## 1. 职责与边界

本模块是所有设备家族的请求状态、可靠完成、会话关闭和回调屏障的唯一权威。家族保留专业操作、结果和事件数据类型；本模块不把 CAN、块设备或 SPI 操作变成通用命令包，不提供 `read/write/ioctl` 或任意结果 `void *`。

公共固定类型、错误码、结果 flags、ID、deadline 取自 [C API 契约](01-c-api-contract.md)，本文件不重定义它们。资源和 PM 依赖 [资源与启动](06-resource-startup-pm.md)；DMA 映射由内存模块负责。普通文件和网络 socket FD 不参与这里的 typed Session 管理。

生命周期层管理有界 request slot、订阅引用和派发记录。所有 Submit 都先完成容量预留，再承诺接纳；没有预留容量就返回 Busy/NoMemory，不先接受再丢完成。应用 payload、厂商硬件状态、家族结果分别属于应用、backend、家族模块，生命周期层只协调其寿命。

## 2. 对象与固定布局

以下定义是拟实施 header 的完整契约；状态字段使用 `uint32_t`，不能以编译器大小不确定的 enum 存储。

```c
/* 以下常量的字段存储类型均为 uint32_t。 */
enum {
  OS_REQUEST_SUBMITTED = 1,
  OS_REQUEST_PREPARED = 2,
  OS_REQUEST_IN_FLIGHT = 3,
  OS_REQUEST_STOPPING = 4,
  OS_REQUEST_QUIESCED = 5,
  OS_REQUEST_TERMINAL = 6
};

/* os_request_result 和 Request/Subscription signatures 唯一定义见公共 ABI。 */
```

| 公共结果字段 | 精确语义 |
|---|---|
| completion.abi | 调用者初始化的结果容器 ABI；写入前验证 |
| completion.request_id | 接纳时分配，同一 slot 重用也生成新 ID |
| completion.result | 不可变操作终态；retained flags 为零 |
| family_operation | 高16bit domain、低16bit专业操作号 |
| reserved | 调用者写零；OS 输出零 |

这个 envelope 不携带家族进度。每个家族定义自己的 `os_<family>_..._result`、typed completion 及 `os_<family>_request_get_result()`，其中包含公共 completion header和家族实际完成量；底层同一 token 保存唯一家族结果。传错家族或操作类型返回 OS_TYPE_MISMATCH；禁止把 blob cast 成另一家族结果。通用 Wait 返回 OS_OK 表示已取得终态，操作成功与否读 `out.completion.result`。已完成的硬件失败也使 Wait 本身返回 OS_OK。专业 typed get_result同样以OS_OK表示获取终态，不将专业错误当查询错误。

Pending GetResult 返回 OS_PENDING；Wait 超时返回 OS_TIMEOUT；两者只在方法返回flags表达实际借用/context保留，out保持不变。所有查询out仅方法返回OS_OK时有效，其它结果不写out。状态机是内部执行权威，公开结果不混入可变state快照；部分长度只能来自专业终态结果。无效handle以公共OS_INVALID_ARGUMENT表示，ABI不兼容用OS_VERSION_MISMATCH。

## 3. 状态机与接纳线性化点

```mermaid
stateDiagram-v2
  [*] --> Submitted: slot + terminal receivers 预留，Submit 接纳
  Submitted --> Prepared: 资源及 buffer prepare 完成
  Prepared --> InFlight: 硬件启动
  Submitted --> Stopping: cancel/close/remove 或准备失败
  Prepared --> Stopping: cancel 或启动失败
  InFlight --> Stopping: 完成/失败/cancel/deadline/remove
  Stopping --> Quiesced: 无硬件及 IRQ 再访问
  Quiesced --> Terminal: cache/copyback/借用归还 + 发布结果
  Terminal --> [*]: callbacks/receivers 与内部pin归零后显式 Release
```

Submit 的唯一接纳点为：Session 仍 Open、硬件实例 generation 有效、Request 及所有可靠终态接收者容量预留完毕后，原子发布 Submitted。该点之前失败不产生 callback，不取得应用 buffer 借用；该点之后即使 prepare 或 Start 失败，也必须产生唯一终态以及已承诺的 callback。

执行策略允许Submitted排队；配置明确为PIO时可直接执行PIO，配置DMA时不得因压力改走PIO/IRQ。Prepared 表示每个 buffer、channel 和必需资源均由相同计划持有；它不是用户可见的另一次 Submit。任务可在任意非终态观察 Cancel；状态仲裁只允许一个终态写者。completion IRQ、软件 timeout、Close 和热移除共用该仲裁器。

Quiesced 必须具备 backend 确认的真实静止证据：DMA 停止、外设不再访问、对应中断处理无访问引用。HAL Stop 返回 OK 本身不构成证据。RX copyback 和 cache invalidate 只能在静止后执行；失败时仅复制专业结果报告的有效范围。最终释放传输资源后以 release ordering 发布 Terminal，Wait 与 callback 以 acquire ordering读取。

## 4. API 的等待、所有权与销毁

| API | 成功含义 | 未完成/错误含义 | 调用线程及重入 |
|---|---|---|---|
| os_request_get_result | Terminal 时返回 OS_OK，同一终态重复读取 | OS_PENDING加实际flags；坏 handle/ABI 不写 out | 非阻塞；callback 允许 |
| os_request_wait | 等到 Terminal，out.completion.result 为操作终态 | OS_TIMEOUT仅结束本次等待；请求继续 | 普通线程；dispatcher/ISR 返回 OS_INVALID_CONTEXT |
| os_request_cancel | 取消意图被记录；Terminal 时幂等 OS_OK | handle 无效失败；不承诺立即静止 | 非阻塞；callback 允许，ISR 不公开 |
| os_request_wait_callbacks | 已 Terminal、该请求全部可靠 callback/receiver 已退出且内部短期pin归零 | OS_TIMEOUT仅结束本次等待并返回当前真实 retained flags | 普通线程可等待；engine只可按下文即时查询；dispatcher/ISR一律 OS_INVALID_CONTEXT |
| os_request_release | Terminal、callback/receiver已退且内部pin归零，释放 caller token 引用 | Busy 不销毁；非终态、未退callback、内部pin或并发waiter仍在均Busy | 非阻塞；调用者独占handle，自身callback必为Busy |

所有公开操作不隐式 Release。终态 token 仍占有 request slot，直到成功 Release；terminal 后无需占有 DMA channel、bounce payload 或硬件 PM lease。Closed Session 下 token 仍可 Wait/GetResult/Release；token 保存完整结果，不依赖已销毁 Session 私有结构。

不同线程可同时 Wait/GetResult/Cancel，但调用者不得让 Release 与任何仍使用同一 handle 的调用竞争。Release 需要应用侧独占该 handle；在该前提下，WaitCallbacks 成功后可立即调用 Release，无需轮询。Release 自身仍是非阻塞操作，尚有合法内部pin或并发WaitCallbacks waiter时返回Busy且不消耗caller token；成功后再传入属于 SDK 使用错误。内核内部获取短期引用避免已取得合法句柄的系统调用与关闭竞争；不以“测试 pointer 是否非零”代替引用规则。

WaitCallbacks的deadline仅限制本次等待，不更改Request操作deadline、不登记取消或停止意图。即使Terminal和callback已退，内部pin尚未归零时也不能返回OK；deadline为0或到期则返回OS_TIMEOUT，flags仍只反映真实buffer/context保留事实，可能均为0。engine先查同一成功条件：已满足立即OS_OK；未满足且deadline为0或已到期，立即OS_TIMEOUT并返回真实retained flags，不等待；未满足且deadline在未来或无限，返回OS_INVALID_CONTEXT。ISR和dispatcher在入口一律OS_INVALID_CONTEXT，不先查询成功条件。

仅编入的backend可用schema生成的`<nuttx/typed/backend/request.h>`移交自己独占的父Request；此入口不对应用公开，不改变上文公共WaitCallbacks/Release保证：

```c
typedef void (*os_backend_drain_resume)(void *context);
os_result os_backend_request_release_on_drain(
    os_request **owned_parent, os_backend_drain_resume resume,
    void *context);
```

backend须在父Request Terminal 后调用；可从父completion的dispatcher、Submit返回的普通线程或typed engine非阻塞登记，ISR返回OS_INVALID_CONTEXT。`owned_parent`、`*owned_parent`及`resume`须非NULL，请求须为该backend独占的Owned token且未登记其它receipt；backend须排他协调其它读写/Cancel/Release同一handle的路径，不持自己的自旋锁跨此Core调用。失败保持`*owned_parent`原值、零receipt。成功时Core在父Request同一锁内登记resume/context并把`*owned_parent=NULL`，恰消费一次token；调用者从此不得Cancel、Wait或Release旧父handle。登记不等待、不执行Release、不内联调用resume，也不新增父pin或第二completion。Core保有传入的context至resume返回；backend必须在登记前取得对应寿命引用，失败自行归还。登记时即已drain也只唤醒现有engine下一轮；engine可在登记函数返回前执行resume，backend须处理此顺序。receipt本身不计父callback/pin，不能使其自己的drain条件永不满足。

BUFFER_RETAINED 仅表示仍有应用借用区间未归还；CONTEXT_RETAINED 仅表示 callback/context 仍可能被访问。bounce 不使普通 Borrow 提前归还；显式 TX-copy API 在接纳时已复制数据且归还源，可以在 Pending 时无 BUFFER_RETAINED。Terminal 的不可变 status 不随派发变化；Wait/WaitCallbacks 的返回 flags 用当前快照报告 context 持有，不能改写既有终态结果。

Borrow不仅约束存活：从Submit接纳（同步API从调用进入）到安全归还，TX区间禁止应用CPU/其它master写入或重用，RX区间禁止应用CPU/其它master读写；双向/重叠范围按RX排他规则并须专业API允许。框架有权在这段借用内进行TX staging读取、RX有效区copyback及必要cache同步；应用不得与其并发访问。TX-copy在接纳复制结束归还源后解除源限制；普通borrow即使用bounce仍到terminal才归还。cacheline邻居排他性由platform01验证/池保证，普通调用者无需扩大借用到自己不拥有的邻居，不能证明direct RX安全即按allow_bounce使用bounce或明确失败，不改变配置传输方式。

同步 Send/Transfer 是家族的显式同步 API，任何返回值都归还本次借用。deadline 启动停止意图后仍等静止、copyback、可靠终态派发 drain，可能超过 deadline。结果含 Timeout，诊断记录 stop 延迟。严格限时等待必须使用 Submit + Wait；不能让同步 Timeout 留下无人管理的借用。

## 5. Completion 与订阅

每个家族 Submit 声明一个 typed completion 函数和 `void *context`；`void *` 仅为用户上下文，不是操作、结果或 ops 查找容器。其函数名和 payload 定义归该家族文档。本层只使用家族内部 typed adapter，不给应用公开通用 resultblob callback。

完成可靠性规定：

1. 接纳且注册 completion 的请求，在成功/失败/取消/移除任一终态调用一次 completion。
2. Submit 拒绝时零 callback，out request 为 NULL。
3. 不注册 completion 的请求仍有唯一终态，可以 Wait/GetResult。
4. completion/context 从 Submit 接纳保留到 WaitCallbacks 成功或成功 Close。
5. Terminal 可以先于 callback；buffer 可安全归还，但 context 尚需保留。

家族多事件订阅使用 `os_<family>_subscribe()`；释放/屏障统一使用公共 `os_subscription_close()` 和 `os_subscription_release()`，不另外重复家族unsubscribe/release函数。生命周期层维护同一 subscription 核心状态：Active → Draining → Inactive → Released；本文“退订”就是Subscription Close。

CAN TX 等可靠终态订阅在 Submit 接纳时取接收者快照，给每个接收者保留一次派发 slot/引用。退订原子进入 Draining，停止加入未来请求快照；已接纳请求仍交付其终态。os_subscription_close 成功只有在这些在途请求终态派发和已排队/执行 callback 全部退出后发生。Timeout 留在 Draining，可继续同订阅 Close；不能释放 context。

订阅 Release 仅 Inactive 且所有派发引用归还成功，其余 Busy。`os_subscription_close` 在dispatcher/ISR一律返回OS_INVALID_CONTEXT，且不改变订阅Active/Draining状态，不因传入已到期deadline先登记关闭意图。同一或其它订阅均遵守此规则；callback只能通知普通管理线程，由该线程Close/Release。外部线程退订与Submit的线性化顺序决定快照是否包含该订阅，不能漏交处于接纳点之前的请求。

RX、周期采样与状态事件另有有界队列。profile 必须选择 drop-new 或 drop-old，并设置溢出计数；Overflow 通知可合并计数，但不能丢失累计数量。状态快照可按家族规则合并；可靠 TX completion 从不进入可丢 RX 队列。缓冲区 lease 类 payload 即使事件队列丢弃也必须归还 producer lease。

## 6. 派发上下文与进程隔离

Flat 首目标以一条固件级专用 `typed-engine` 和一条专用 `typed-dispatch` 共享所有启用设备，不按设备建线程，也不借系统 HPWORK/LPWORK 执行可能等待的后台动作或应用 callback。engine 独占 Request prepare/stop/quiesce/finish、可靠 pending 发布及恢复；dispatcher 只领取 delivery 并调用应用 callback。ISR 仅记录固定容量状态、进度和通知，不分配堆、不调用应用；设备下半部只记事实并唤醒 engine。Protected/Kernel 的用户函数须经进程侧 dispatcher 桥，按 LC-09 另核栈/隔离，Flat 证据不替代其验收。

`Core.DispatchEventsPerRound`/`DispatchTimeNs` 与 `EngineStepsPerRound`/`EngineTimeNs` 分别限制每轮领取量；到事件/步骤数或时间限额就在**动作边界**让出并重排未完成项，不能中断 backend 或用户 callback，也不是 Request deadline。两线程的 `DispatcherStackBytes`/`DispatcherPriority`、`EngineStackBytes`/`EnginePriority` 仅来自同代产品 profile；优先级按目标 scheduler 范围与产品持续负载验证不饥饿，不能与 Request 的 `AllowedPriorityMax` 混同。已终态 request 的可靠派发由固定 pending 位扫描恢复；唤醒丢失不能令完成永久消失。合法 callback 可以耗时或等待普通 I/O；它占用 dispatcher 时 engine 与系统工作队列仍须进展，可靠 delivery 和 context 保留至 callback 返回。有限 dispatcher 不承诺永久阻塞 callback 后其它 callback 的延迟，Close/WaitCallbacks 仍按真实 drain 返回 Timeout。

dispatcher 内允许非阻塞查询、非阻塞 Submit、Cancel；Submit 无资源立即失败。同步 Send/Transfer、Wait、WaitCallbacks、Close 在dispatcher入口返回 OS_INVALID_CONTEXT；engine的WaitCallbacks仅按§4作不睡眠的即时查询。不能等到死锁后才诊断。用户 callback 长时间不退出可推迟 Close，不丢回调；调度预算不等于抢占/终止用户函数。

Flat 模式使用合法 opaque typed handle，内部引用保护；Protected/Kernel 模式以每进程 typed handle 表和 syscall bridge 查找 Session/Request，不信任用户地址转成 kernel pointer。用户函数地址/context 保存在进程侧 dispatcher 注册记录，内核只投递定型事件；内核不执行用户函数、不向用户暴露 ops。跨进程移交需显式权限接口，第一版不支持任意句柄复制。进程退出由内核终止其 producer/request、排空桥接引用并回收上下文，不能让 DMA 持有已撤销的用户映射。

## 7. Session 关闭的唯一实现层

公开Close入口仍为`os_can_close/os_spi_close/...`及通用DeviceClose；它们均调用本模块内核关闭状态机，不能各自重写Close。公共Unknown/Interface/typed逻辑Release先由core02单一引用管理器减自己的引用，非最后管理引用可在Open/Closing释放；只有最后可管理Session的引用在Closed后释放，才触发这里的最终回收入口，不把每个family Release直连“必须Closed”。以下为OS内部接口，不是应用API，也不是FD：

```c
typedef struct os_session_core os_session_core;

os_result os_session_core_request_close(os_session_core *session);
os_result os_session_core_close(os_session_core *session,
                                os_deadline deadline);
os_result os_session_core_release(os_session_core *session);
```

`request_close`非阻塞，将Open原子改为Closing，禁止新Submit、订阅、producer lease及control enter，触发工作线程停止；callback中允许。`close`在普通线程发相同意图并等待全屏障，Closed后重复Close返回OS_OK。core release是内部最终回收入口，只有Closed且core02所有管理引用结束、可回收内部引用已归还时销毁Session控制块；不替代公共逻辑Release规则。family wrapper负责typed handle校验，registry负责实例/generation和唯一引用计数。

### 7.1 同步控制调用与配置屏障

Configure、校准和prepared-control虽不总是返回Request，也会访问backend/context/clock，必须经过同一内核control gate，不能仅以“API期间有Session短引用”当硬件Close屏障。

```c
typedef struct os_control_call_guard os_control_call_guard;
os_result os_session_control_enter(os_session_core *session,
                                   os_control_call_guard **out);
os_result os_session_control_mark_quiesced(os_control_call_guard *guard);
os_result os_session_control_leave(os_control_call_guard *guard);
```

| guard内核记录字段 | 类型与唯一职责 |
|---|---|
| held_session | os_session_core*受控引用，保持Session及backend context |
| configuration_ref | os_platform_snapshot*受控引用；现役family typed配置由held_session对应Device及control计数固定到该次配置，registry owner不得在guard退出前撤销它，不生成第二配置树 |
| configuration_epoch/generation | os_epoch/uint64_t，固定这次操作所用配置与实例 |
| active_control_count | Session/Device共享的uint32计数槽引用；成功enter加一次，安全leave减一次 |
| quiesced/worker_owned | uint32 0/1，真实静止证据及恢复worker接管状态 |

enter在与Close/registry重配相同gate内检查Open及配置权限/共享互斥；Closing/Removed拒绝OS_UNAVAILABLE且*out=NULL，已有不兼容控制OS_BUSY，无pool容量OS_NO_MEMORY，dispatcher/ISR OS_INVALID_CONTEXT且无状态变化。成功取得guard、配置/Session引用并增加活跃控制计数后，才允许family调用SoC backend。设备配置互斥由registry既有configuration owner负责，guard仅参与其生命周期，不另定义配置owner。所有家族共用该入口，不维护私有activeConfigure第二计数。

mark_quiesced由内核completion adapter在control Apply/calibrate安全结束、无后台硬件/IRQ再使用guard相关context后调用；仅应用方法返回或HAL abort OK不构成该证据。leave只有quiesced才成功，归还配置和Session引用、减一次计数并撤销guard；未静止OS_BUSY且保留全部引用，把guard交恢复worker管理。guard来自有界内核pool，不是同步caller栈上的持久对象。控制API因deadline返回OS_TIMEOUT时若后台仍访问，guard由worker接管，context/config/clock/power保持；Close同deadline可Timeout，不能释放这些对象。caller在后台结束前不得释放其仍借用的参数/回调context，专业方法依core01 flags明确报告；声明同步借用的控制方法仍需等待安全归还后才能返回，不因新增guard削弱同步buffer规则。

恢复worker在真实停止后mark_quiesced再leave；stop失败按core06保留失败节点、父依赖闭包与配置引用，持续阻止成功Close，不能为了计数清零伪造静止。只读不可变GetInfo/已复制统计不进control mutation gate，但公共入口先取得core02短期对象引用并复制数据，引用退出前不得free该对象；读取实时硬件寄存器或可变backend配置仍需control guard，Closing下拒绝新调用。纯metadata查询不延长硬件运行，但不会在Close后读取已回收context。

关闭屏障必须同时满足：所有请求Terminal；所有active control guard安全退出且恢复访问真实quiesced；所有可靠/非可靠已承诺callback退出；producer停止；应用RxLease/frame/packet/surface等backing归还；资源lease已按依赖释放。terminal结果token可留到关闭之后，不阻关闭，但仍持有结果slot独立引用。Close等待Timeout留在Closing，返回真实BUFFER_RETAINED/CONTEXT_RETAINED；Close不强制回收用户lease或活跃control context。Closing/Removed仍允许归还lease、Wait/GetResult/Release。

成功 Close 是零未来 callback 与零硬件借用屏障。调用者在同一线程持有 lease 时须先归还再无限等待 Close。Close 不等于释放对象；typed Session 在成功 family release 前可再次 Close、读取允许的 final statistics，不可新请求。

```mermaid
sequenceDiagram
  participant A as 应用线程
  participant S as Session core
  participant B as Backend
  participant D as Dispatcher
  A->>S: close(deadline)
  S->>S: Closing，拒绝新请求与 lease
  S->>B: stop 每笔在途请求/producer
  B-->>S: Quiesced
  S->>S: cache/copyback，Terminal，归还借用
  S->>D: 保留的所有完成事件
  D-->>S: callback 已退出
  A->>S: 归还已有 lease（可由其它线程）
  S->>S: 释放资源，Closed
  S-->>A: OS_OK
```

## 8. 容量、验收与实施交接

拟定公共header为`include/nuttx/typed/request.h`（Request与Subscription共用唯一声明头），内核Session核心头为`drivers/typed/core/session_internal.h`；实现为`drivers/typed/core/request.c`、`dispatcher.c`、`session.c`。家族typed completion adapter消费此核心，不自行维护终态；Protected桥归架构syscall实现，不把用户函数指针暴露给kernel。这里只定义实施落点，未创建源文件。

必配容量：每设备与每进程 Session 上限、Request slot 上限、每请求可靠接收者上限、订阅数量、RX 队列深度、dispatcher/engine 轮次及两线程的栈/优先级。tooling §15 的同代 profile 为唯一数值输入，不用隐藏 min 钳制；两栈、线程内核对象与同步原语同时计入内部 RAM 峰值。无界订阅快照与任务栈大 payload 不允许；frame/payload/pending 派发记录来自固定 pool。具体 H7 数量与时延指标在首板参数表冻结，不影响状态语义。

实施必须通过以下 conformance gate，设计 review 不冒称已执行：

| Gate | 必须证明 |
|---|---|
| LC-01 接纳与可靠性 | success/error/cancel/remove 各一次 callback；拒绝零 callback；RX 满不影响 TX |
| LC-02 竞争 | completion/timeout/cancel/close 同时发生只有一个终态；A/B marker 不交叉 |
| LC-03 保留结果 | 重复 Wait/GetResult 一致；未 Release 不复用 slot；错家族拒绝 |
| LC-04 flags | copy-TX Pending 可无 buffer retained；Terminal callback 未退出仍有 context retained |
| LC-05 退订 | 旧请求照常完成，新请求无接收者；Timeout 保留 Draining/context |
| LC-06 关闭 | request、callback、lease 分别阻关闭；关闭 Timeout 保持 backing；归还后可收口 |
| LC-07 上下文 | callback 查询/Submit/Cancel 可用；阻塞调用 OS_INVALID_CONTEXT；自身 Release Busy |
| LC-08 同步借用 | Stop 超时延迟返回仍不早还 buffer；部分 RX 仅复制有效区间 |
| LC-09 模式 | 所启用 Flat/Protected/Kernel 模式语义一致，进程退出不留 DMA 用户映射 |
| LC-10 控制 | Configure/calibrate已enter时Close等待；新control被拒绝；后台Timeout/停止失败保留context、配置、父资源；恢复quiesce后计数仅减一次 |

可选能力：更高优先级dispatcher、统计trace、跨进程显式句柄移交。首版无这些能力也必须满足所有已启用操作的LC-01至LC-08以及LC-10；LC-09对产品实际启用运行模式强制。没有语言包装、硬件POSIX兼容入口或额外通用操作API。


## 9. operation engine实施步骤

### 9.1 私有记录与执行同步

`request.c`唯一拥有`RequestRecord`：id、family_operation、Session/配置snapshot引用、state、stop_reason、worker_claimed、borrow_active、terminal_ready、caller_token、receiver_count、dispatch_remaining、专业结果pool索引、运行plan引用与wait序号。结果空间按已启用family的专业payload容量分配，不能把全部25家族最大union放到每个栈帧。`subscription.c`拥有`SubscriptionRecord`：Active/Draining/Inactive、Session或registry来源、mask、callback adapter/context、snapshot_refs、queued_count、running_count。`dispatcher.c`的`DeliveryRecord`含request/subscription引用、typed adapter索引、pending/running/done与对应冻结payload引用；不存“任意blob执行函数”。Session记录和管理引用计数仍由core02拥有，`session.c`只实现关闭算法。

每Session短锁保护接纳、subscription快照、close gate和上述计数；Request短锁保护state、stop_reason及worker_claimed。获取次序为Session短锁→Request短锁，反序操作须先放Request再进Session。ISR只拿Request短锁记录硬件进度/完成pending，不拿Session锁。dispatcher取delivery后放所有锁再调应用，退出时先更新Request计数，再单独更新Subscription/Session计数并唤醒，不能反向嵌套。短锁使用NuttX自旋锁/irqsave的相应SMP安全形式；普通等待使用带predicate的信号量通知循环，不在自旋锁内睡眠。

内部函数落点拟为`request.c`的`typed_request_admit/drive/finish/try_release`，`subscription.c`的`typed_subscription_snapshot/begin_drain`，`dispatcher.c`的`typed_dispatch_claim/complete`，`session.c`的`typed_session_close_drive`。这些是实现分工，不新增公共协议或第二state enum。既有NuttX的`include/nuttx/semaphore.h`、scheduler semaphore实现为等待原语；typed源均为proposed。MCU验收消费者拟放apps相对`testing/typed/`，Host核心状态机测试拟放nuttx相对`tests/typed/`，本设计不创建实现或执行测试。

### 9.2 Submit的原子接纳与失败路径

先在临时reservation中预留Request槽、专业结果槽、显式Copy-TX所需复制槽和可靠delivery容量。取Session锁检查Open/generation/epoch及registry gate，再枚举Active且mask匹配的可靠订阅。对每一接收者预留delivery与引用；数量超过profile上限或任一池不足，则释放本次全部reservation、out=NULL、零callback，code=NoMemory；硬件/调度额度当前不可用而pool充足用Busy。不得把订阅列表在锁外读完再在无复核下接纳。

纯TX Copy在接纳前复制，源仍由调用者保活到Submit返回；复制/验证失败归还reservation。锁内完成最后gate复核，将已确定receiver列表、不可变输入description和id连入Session请求链，state=Submitted，borrow_active按实际Borrow设定。这一步为唯一接纳点。退出锁后唤醒engine并返回OK；即使worker先完成callback再由提交线程返回，也属于已接纳，调用者必须在调用前准备context，callback不能假定Submit已经返回。普通Borrow仅此点起归框架，拒绝请求不触发后台读写。

engine从Submitted取单一worker_claimed，按已配置PIO/IRQ/DMA计划prepare；prepare失败也走Stopping→Quiesced→Terminal，不回退成“拒绝”。Prepared在start前重查stop意图；若已有则不start，撤prepare资源并完成取消。启动提交与stop检查由同一Request仲裁序列串行；中断可以先记录完成，但只有engine能执行copyback/终态发布。DMA资源不足不得切PIO；应按专业已接纳策略排队到deadline或以资源失败终态结束。

### 9.3 完成、取消、deadline与停止的仲裁

每个Request只有一个engine终态写者。Cancel在短锁内设一次stop意图并唤醒，不直接写结果。硬件完成ISR在同锁登记专业进度与完成证据；deadline worker登记到期意图。first-stop原因按同锁取得的顺序固定：自然完成已记录后Cancel不覆盖；Cancel先登记且后台确已中止则Cancelled；deadline先登记且确已停止则Timeout；Remove若先于其它决定性停止原因登记，则以Removed结算；若已有原因则只更新设备失效事实和停止证据，不覆盖首因。若取消意图到达时硬件实际已完整成功，backend的quiesce/progress证据可以给出成功，不能仅因Cancel返回OK伪造Cancelled。硬件/协议错误与Cancel/deadline/Remove在同一Request短锁登记决定性原因，第一项获序者固定主因：硬件错误先则保留专业IO_ERROR，deadline先则Timeout，Cancel先且确认中止则Cancelled，Remove先则Removed。后续abort引出的次生错误不覆盖首因；清理/stop失败只保留停止未完成诊断及资源，不得伪造terminal。唯一成功修正是backend能证明停止请求生效前操作已经完整成功；此时Cancel只是未能改变既成完成，返回专业成功。不能用“已经入FIFO”当完整成功。最终有效量始终取专业证据，与主因分开；本段固定竞争机制，不把专业有效量改成通用bytes。

Stopping期间engine调用backend停止/等待IRQ引用归零，真实证明取得后进入Quiesced；未取得则保留plan、borrow和父资源，等待后续恢复worker，Close/Wait可Timeout但不能发布Terminal。Quiesced执行platform01收尾；copyback只处理专业有效区，cache/copyback失败走其报告的真实错误，借用尚未能安全归还则仍停在Quiesced并由恢复worker负责，不能先终态后继续写caller buffer。完成后清borrow_active、归还mapping/channel/PM资源，写一次冻结结果，再release发布terminal_ready及state=Terminal，标所有delivery pending、唤醒所有终态等待者。终态字段此后不可修改。

dispatcher在pending记录上原子claim一个接收者，先增加running，再调用typed callback，返回后done并减dispatch_remaining及引用。通知只是提示；每轮检查持久pending位，唤醒丢失不丢可靠完成。RX队列独立按drop-new/drop-old释放被丢项的producer引用，可靠delivery不走该队列。每Request每receiver恰一次；callback抛弃/长期占用执行线程不视为drained。

### 9.4 等待、退订、关闭与释放步骤

Wait/GetResult先检查terminal_ready（acquire），成功复制冻结结果并在当前计数快照上计算retained flags；否则Wait登记等待序号，再放锁睡眠。重新获锁总先检查predicate后检查deadline，因此同一唤醒时已终态返回OK；尚未终态且到期返回Timeout。唤醒前后都重查predicate，防止发布发生在检查与睡眠之间。WaitCallbacks的成功predicate为`Terminal && 可靠callback/receiver全部退出 && 内部pins==0`；普通线程按此条件等待，每次唤醒先查predicate后查本次deadline。无receiver的请求也须Terminal且pins归零才成功。engine只在谓词已满足时立即OK；未满足且deadline=0/已到期立即Timeout并带真实retained flags，不登记等待；未满足且未来或无限deadline为InvalidContext。ISR/dispatcher入口无条件InvalidContext。GetResult不睡眠。

SubscriptionClose首先检查普通线程；取Session锁把Active改Draining并从未来快照集合删除，释放锁后等待snapshot_refs/queued/running全0；若均0置Inactive。之前成功接纳的可靠delivery不能因Draining丢掉；未接纳的请求不再加入它。Timeout不重新激活。Release只对Inactive且零引用撤调用者token，池才复用。

SessionClose首先将Open→Closing并关闭operation/control/producer gate；随后逐个request记录停止意图、对全部订阅begin_drain、触发producer stop。普通worker循环检查：Request全部Terminal、control_count=0、全部delivery退出、producer真实静止、应用lease_count=0；全部满足才按core06逆依赖顺序归还Session资源并置Closed。不能在Session锁内调用lower stop、callback或等待其它线程。Timeout只结束调用者等待，worker继续，同一Session多Close等待同一predicate。结果token不在屏障条件内；留存token只保活冻结结果与必要元数据。

RequestRelease在调用者保证独占handle后，短锁检查Terminal、可靠callback/receiver全退、内部pins归零且无并发WaitCallbacks waiter；任一不满足返回Busy且不减caller_token，不睡眠。WaitCallbacks成功且调用者仍独占handle时，可立即Release。成功撤caller_token，再放锁归还专业结果槽/Request槽和内部metadata引用。Close不会替应用Release token。control guard的enter/mark_quiesced/leave继续使用§7.1；enter预留pool并在Session锁内加count，mark只由真实停止证据置位，leave用一次性owned标记确保减一次，未quiesced返回Busy不消费guard。

backend drain receipt只在父Request的Terminal、可靠receiver/callback全部退出、内部pins及普通/释放等待者均为零时可领取。Core在同一Request锁下核谓词并与公共Release共用私有`request_release_claim_locked`，原子进入RELEASING且清receipt；锁外共用私有`request_release_finalize`，释放槽与父资源后才由engine在Core锁外调用一次`resume(context)`。此drain判据满足公共WaitCallbacks成功及父Session关闭所需的父Request释放屏障，backend token已移交后不再调用公开WaitCallbacks。Core不能在finalize后再读可已复用的父槽；resume只能使用先复制的context，不得回访旧父handle。若尚未drain，receipt安静等待Terminal、callback/pin或waiter变化触发已有engine，不能Busy自重排；每父Request至多一条，受现有engine轮次预算约束，不新增线程或无界队列。此backend路径不使应用独占handle时`WaitCallbacks OK → Release`失效。

逻辑MTD的WIP timer续步沿既有backend kick→MTD worker，不在IRQ执行SPI。若worker在旧arm IRQ尚未完成或`wd_start`尚未返回时早醒，W25在自身短锁只记deferred；IRQ置DONE并结清旧timer引用后，或早回调的`wd_start`返回端，负责在锁外补一次kick。worker只在同serial DONE且start已返回后消费延期，旧重复kick由原pending位合并；延期未消费、timer引用或callback尚未drain时不得给外层Request notice3、释放context。精确arm/token与Cancel排序归[MTD FORWARDED合同](../drivers/mtd.md)；Core仍只提供原Request pin、合并排程与唯一terminal，不增加公共timer API。

同一MTD outer Request跨多个backend chunk仍只有一个Core deadline、stop意图和terminal；每chunk的`chunk_serial`只是backend notice归属，不生成第二Request/deadline。Core engine到期登记Timeout stop并调用MTD `request_stop`，专业worker阻下一chunk及新的父业务Submit，仅完成已发Flash操作的有限安全收尾；W25不逐arm读取另一份outer绝对deadline。每chunk同serial业务notice2与真实静止notice3都到齐才可推进下一chunk，最后由原Core仲裁唯一外层terminal，借用不提前归还。

终态与可靠receiver/callback drain后，本Request已不再执行的plan/execution/source-frame/report引用按实际完成位归还；应用尚未Release的结果token只保冻结查询标量及必要元数据，不额外保旧execution report。独立Session/Query/view/binding/reader/graph/service引用仍各按原合同保留，不能借Request cleanup减掉或rebase。SD失败ADD的硬件恢复与本地cleanup必须在Probe终态前真实安全完成；随后proof/latch由host内嵌独立metadata record接管，不依赖Request Release。原Probe正常FAIL terminal并可靠receiver drain后才进行host-affecting元数据publication，避免事务等待自己的非terminal Probe；不存在忽略该Request的drain例外。handoff后的record不发硬件命令、不用旧marker/control guard，仅被动pin context寿命，确切算法归[SDMMC D.4.1](../drivers/sdmmc.md)。

### 9.5 资源计算、初始化和确定验收

产品profile唯一提供R（Request数）、S（Subscription数）、K（每Request可靠接收者数，含直接completion）、Q（可丢事件深度）、G（control guard数）与dispatcher预算。每个接纳Request预留其实际k≤K个delivery；全局可靠delivery池至少满足产品声明的同时接纳组合，若要求任意R请求×K接收者并存则容量为R×K。较小显式容量可用，但超出时Submit必须NoMemory，不能虚报保证。乘加计算先在Host验证溢出/内存预算，MCU Load复核，零不代表无限。终态未Release仍计入R，RX pool与结果pool分别核算。

初始化按pool→wait primitive→专用 dispatcher/engine worker→允许Session接纳顺序，具体内部 heap 与外 RAM 顺序由 core06 §11.1 规定。caller 栈不由 `kthread_create_with_stack` 代管；第二线程或后续启动失败时关 gate、唤醒已建线程进入不持锁/引用的静止点，管理线程调用 `nxtask_delete(pid)` 同步确认 `nxsched_release_tcb` 完成，才销毁同步对象或复用 caller 栈，不发布Ready。正常退出先关全部 gate、完成 SessionClose/SubscriptionClose、等全部 caller token 与 callback/lease drain，再按同一静止/删除屏障回收；仍有借用/stop失败时返回Busy并保留worker及依赖，不能强制关dispatcher导致永远无法drain。

| 场景与安排 | 必须可判定的结果 |
|---|---|
| R槽全部为Terminal未Release，再Submit | NoMemory、out=NULL、零callback；释放一个后可接纳一个新ID |
| 接纳后prepare失败且有2个订阅和直接completion | 一个专业失败terminal、3次各一次通知；后续Wait重复相同 |
| Submit与退订同Session锁两种顺序 | Submit先则旧delivery必到且Close等待；退订先则无该receiver |
| IRQ完成记录先于Cancel | Cancel OK但不覆盖成功；只有一次copyback和Terminal |
| Cancel先、backend证明确认中断传输 | Cancelled加专业有效前缀；其余RX bytes不copyback |
| Close时应用持一个RX lease | Close Timeout且Closing；归还lease后同Close成功 |
| callback内查询后尝试Wait/Close/SubscriptionClose | 查询可用；阻塞API InvalidContext且退订仍原状态 |
| callback被测试屏障暂停 | Wait可OK/CONTEXT_RETAINED；Release Busy；解除屏障后WaitCallbacks OK |
| backend移交已Terminal父Request | callback或末pin未退时receipt安静等待；drain后同一claim/finalize只Release一次，engine锁外resume一次，旧父槽可立即复用；其它已drain实例仍可进展 |
| Terminal与callback已退但内部pin仍在 | WaitCallbacks即时Timeout，可无retained flags；pin归零后普通线程WaitCallbacks OK，独占handle立即Release成功 |
| engine调用WaitCallbacks | 已满足predicate立即OK；未满足且deadline=0/已到期立即Timeout并带真实flags、不等待；未满足且未来/无限deadline InvalidContext |
| stop失败后再恢复 | 失败时无Terminal、buffer仍保留；真实quiesce后一次终态，资源只释放一次 |
| 控制guard活跃时并发Close | 新enter Unavailable，旧guard未quiesced不可leave；安全leave后Close收口 |

本表与LC gates互为具体输入和判据，均为后续实施验收义务；本次仅文档静态检查。
