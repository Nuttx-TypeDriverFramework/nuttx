# 资源、启动、热移除与电源管理详细设计

Contract version：1.0。状态：产品设计候选，尚未批准实施。

## 1. 模块职责和唯一权威

本模块消费设备树规范模型、芯片真实能力报告和 backend 能力，管理 provider 依赖、资源 lease、设备启动/回滚、热移除与 PM。设备树表达期望配置；BSP 报告真实资源/实际状态；provider 管理共享资源；家族框架管理专业 operation；四者不复制对方权威。

依赖 [C API 契约](01-c-api-contract.md) 的 os_result、os_deadline 与固定 ID，以及 [请求生命周期](05-request-event-lifecycle.md) 的停止与 callback 屏障。内存报告、设备树、家族模块定义其专业 descriptor；本模块不重复 clock PLL 字段、memory 可达矩阵、DMA map 或家族命令。普通文件/socket FD 保留；文件系统和网络栈的底层设备切换通过本模块协调服务排空。

本页boot/资源事务从已执行完NativeStartup后的实际状态继续；[core03 §1.2](03-bsp-porting.md)reset入口独占early CPU/PLL程序，不属于普通provider transaction，不在Load/prepare时重跑。其内存/栈/代码必须内部安全，且不依赖heap/scheduler/HAL SysTick；后续clock祖先只Observe immutable建立状态。Host Enable只在PC记录期望及enabled闭包，不能混同MCU实际资源acquire/driver start；选中程序/资源的真实Ready与失败保留仍依本页/原publisher。

## 2. 资源图与资源种类

资源图由 canonical description 构建，边为 consumer → provider。静态图必须无循环、引用完整，disabled 实例不获取资源。动态加载在 Load 阶段使用相同校验；Apply 不临时猜测依赖。provider 启动拓扑序，consumer 停止逆拓扑序。

资源类别固定字段 `uint32_t`：CLOCK、RESET、PIN_GROUP、IRQ、POWER_DOMAIN、REGULATOR、DMA_CHANNEL、MEMORY_DOMAIN。对应binding编码唯一见设备树binding目录，不在这里另编号。Clock rate、pin function、DMA route等专业约束由对应provider的typed descriptor定义，不用`void *config`通用包。

| 资源 | 共享和冲突规则 |
|---|---|
| clock | 同频/可兼容约束可共享；最后lease归还仅在报告DISABLE能力时关断，ALWAYS_ON/固定源只减逻辑引用；改频影响全部消费者 |
| reset | 普通 lease 仅保证解除 reset；任何 assert/reset 操作须拥有影响闭包独占权 |
| pin group | 同功能允许声明共享；互斥 mux 请求返回 OS_CONFIG_CONFLICT，不最后写者胜出 |
| IRQ | 控制器注册使用确定 priority/share 约束；释放前等待 handler drain |
| power domain | 活跃运行 lease 保持电源；retention lease 保持指定数据域 |
| regulator | 管理具体电压轨；共享consumer电压约束取交集，最后lease归还且能力许可才关断 |
| DMA channel | 固定绑定或有界调度获取，route/方向/并发能力必须满足具体请求 |
| memory domain | 初始化就绪、CPU/heap/stack/XIP/lease/retention 引用约束关断和重配 |

## 3. 内核资源 API

下列 API 只给 OS、family framework 和 provider 使用，不直接给应用打开任意 clock/reset。公开 ID 类型取公共 ABI；资源参数由生成 descriptor冻结。opaque handle不属于设备 FD。

```c
typedef struct os_resource_lease os_resource_lease;
typedef struct os_resource_group os_resource_group;

enum {
  OS_RESOURCE_USE_RUN = 1,
  OS_RESOURCE_USE_RETENTION = 2
};

typedef struct {
  os_abi_header abi;
  os_device_id consumer;
  os_epoch epoch;
  os_resource_key resource;
  uint32_t use;
  uint32_t constraint_index;
} os_resource_claim;

typedef struct {
  os_abi_header abi;
  const os_resource_claim *claims;
  uint32_t claim_count;
  uint32_t reserved2;
} os_resource_group_description;

os_result os_resource_group_acquire(
    const os_resource_group_description *description,
    os_deadline deadline, os_resource_group **out);
os_result os_resource_group_release(os_resource_group *group);
os_result os_resource_lease_acquire(const os_resource_claim *claim,
                                    os_deadline deadline,
                                    os_resource_lease **out);
os_result os_resource_lease_release(os_resource_lease *lease);
```

claim 的 constraint_index 引用该资源生成的 immutable typed constraint 表，同一 snapshot 解释，不能跨 epoch 混用。 Device的canonical`os_platform_resource_ref`经[platform02 §3.4.1](../platform/02-device-tree-dynamic-config.md)所选binding的`claimRoles[]`变成同snapshot/frame的有界resolved claims view，Core私有helper仅从此view填完整consumer/当代epoch/`(kind,id)`/use/真实typed constraint index；`resource_ref.parameter`不直接等于index。Load只证明compiled provider/typed表与schema匹配，实际Ready在boot/Acquire核。父依赖用父owner同frame typed target/selector产生既有lease参数；跨epoch复用须比完整SourceKey/schema/字段/selector和actual，不因index0相同重用。UART SESSION group在Open发布前取到Close实际TX/RX/IRQ停机并drain后归；RX DMA按producer generation、TX DMA按Request独立取到各自quiesce/cache/terminal安全结算；PIO/IRQ不取DMA。FMC PROVIDER_ACTIVE在target/RAM启用前由本资源owner取得，直到live heap/code/stack、mapped view、DMA和消费者安全退出才放；FMC观察Session的Open/Close不拥有/释放此lease。BootOnly→Ready同一账本交worker，不重复取得。

内部 claim 保存 consumer generation/epoch；获取时失效返回 Unavailable。group acquire 校验和复制短 claim 元数据，不借用调用者数组到返回之后；成功持有全部资源，失败 reverse rollback 后 out NULL，不能返回半组。单 lease acquire 用于已稳定图的临时资源，依赖资源由 provider内部 acquire_group 获取。

| 字段 | 宽度/单位与有效性 |
|---|---|
| claim.abi | 公共8字节头，输入容量/版本必须匹配 |
| consumer | 公共64bit Device ID，必须是当前有效generation的实例 |
| epoch | 公共64bit配置代次；必须匹配当前资源图，否则OS_UNAVAILABLE |
| resource | 公共8byte os_resource_key{kind,id}；kind目录唯一取platform02，该类别内id必须存在并启用 |
| use | 32bit，RUN或RETENTION；其它值拒绝 |
| constraint_index | 32bit，显式resource.kind对应provider内部typed约束表的零基索引；0可合法，不跨kind猜表 |
| group.claims/claim_count | 当前C ABI指针/32bit元素个数，count>0；不能混用不同snapshot |
| reserved2 | 32bit输入零 |

所有获取方法只在非dispatcher普通内核线程调用；非法ABI/ID/constraint组合分别返回OS_VERSION_MISMATCH/OS_INVALID_ARGUMENT，未ready资源OS_UNAVAILABLE，硬件不支持OS_UNSUPPORTED，共享冲突OS_CONFIG_CONFLICT，容量不足OS_NO_MEMORY，等待超时OS_TIMEOUT。out初始化NULL且只成功交付句柄。不存在公开申请reset断言或未知provider配置的通用捷径。

os_resource_claim固定40byte、align8，offset abi0/consumer8/epoch16/resource24（kind24、id28）/use32/constraint_index36。SDK/generator以同一公共key结构sizeof/offsetof对拍，不能沿用裸id旧布局。generic acquire/group/release保存的引用、lookup、source引用验证、共享冲突、故障retained闭包和诊断均以(kind,id)为键；跨kind允许数字重号但绝不合并对象。明确类别的专业字段（如clock output ID）可保持scalar，进入generic图时由该专业模块构造对应kind，不能由数值/名字猜类别。

同一线程递归依赖按拓扑序无循环执行；跨资源竞争按全局(kind,id)字典序锁定，不能用应用claim顺序或裸id排序；每个provider内部subresource锁按其稳定内部编号排序。DMA claim须明确DMA kind，constraint_index只在此DMA provider的channel/route约束表解释；memory、clock等同号ID不参与该查询。涉及等待DMA channel时，不持registry/provider自旋锁睡眠。deadline只限制等待；已开始的provider安全恢复必须结束后返回，可能超出deadline。release普通内核线程执行；最后引用通过worker安全停止，仅能力允许才关闭clock。dispatcher/ISR返回OS_INVALID_CONTEXT；重复释放成功后handle失效，同handle释放和使用由caller串行化。

release之前consumer必须已无该资源硬件访问；OS_BUSY保留lease。Group release先检查全部成员可安全归还，再逆序执行。预检查不证明后续disable必成功：某节点无法确认safe idle时，立刻把该失败节点及维持其真实存活所需的完整父provider依赖闭包标为retained，后续不得减去这些父lease或关闭其clock/power/memory域。只有不在retained闭包中的独立成员可继续逆序释放。规则涵盖group成员及provider内部取得的父依赖，不只处理外层claim数组。

Group保存实际已释放位图，保留失败节点、完整父闭包及其descriptor/snapshot引用，返回OS_IO_ERROR；重试必须先确认真实quiesce，再继续逆序归还，每个lease只减一次。全部释放才撤销group handle；不得关闭其它有效lease使用的共享资源。Acquire失败回滚使用完全同一依赖保留算法；故障记录接管残留完整闭包及snapshot引用，不向失败调用者泄漏半组handle，不谎报硬件已关断。独立资源仍可释放，故障残留持续可诊断。

## 4. Provider 接口和 BSP 责任

provider ops是内核注册ABI，应用看不到。各类别有自己的typed配置/Observe接口；下面为可软件管理provider通用生命周期，clock的能力条件与可选方法唯一见core07，不强制不可变/自启动clock填空Initialize/Enable/Disable。common header提供os_result/ID；后端数据为厂商private opaque object。

```c
typedef struct os_provider os_provider;

typedef struct {
  os_abi_header abi;
  os_result (*initialize)(os_provider *provider);
  os_result (*enable)(os_provider *provider);
  os_result (*disable)(os_provider *provider);
  os_result (*shutdown)(os_provider *provider);
} os_provider_lifecycle_ops;
```

Initialize 根据构建已选 typed descriptor和已取得父 provider资源初始化；enable 只到真实 ready 才返回成功；disable 只到真实 safe idle 才返回成功。它们可阻塞，只在资源 worker调用，不能回调用户或再次直接修改别的 provider。各专业 provider通过框架获取父 lease，禁止 private refcount 第二权威。

BSP 提供 clock/reset/pin/IRQ/cache/power/memory 等真实操作和观察；HAL 的启动/停止能力不够时由adapter完成必要 LL/寄存器序列及勘误。框架负责调度、借用、copy/cache 策略和回滚，不把这些搬到 BSP。BSP 不选择应用 allocator、不 malloc bounce、不直接派发用户 callback。

## 5. 设备启动与失败回滚

Device公开state字段、编码和实例generation唯一引用[命名空间](02-device-namespace.md)；本模块不再定义另一组Device状态。挂起/重配进行期由registry的RECONFIGURING表达，完成进入SUSPENDED或READY，失败进入FAILED。provider内部阶段归[专业provider](07-platform-resource-providers.md)，不借Device Session计数代替资源引用。

启动阶段固定顺序：

1. 验证 canonical description、已编译 binding/backend、资源拓扑和所有容量。
2. Load/seal canonical候选，核对全宽产品ID、所选SoC/Board目标与可实测silicon身份；用内部静态RAM构造未发布boot祖先子图。候选snapshot/report/graph仍为epoch0，不可为了`resource_graph_configure`预填非零现役epoch。
3. 唯一coordinator先以Core BootBegin取得source0、同代pinned candidate snapshot/未发布boot transition；再以BOOT_ONLY/NULL actual预留同一frame的stage graph/map/path/state及**空最终report槽**（attached=false），供祖先resource boot execute。另采SAFE_INTERNAL临时actual report只供早期CLOCK预检/执行，不附到空slot或作为BootOnly发布候选。CLOCK goal从同代snapshot的`clocks[boot_action.parameter]`取并核provider；仅有同clock node的private attachment时按其独立defaults index取config，否则config=NULL。无prepare的fixed/immutable clock只Observe匹配；可管理clock带可空config prepare，用受限私有epoch0 critical路径执行并Observe。然后**重采/normalize最终BootOnly actual report到原预留slot并attach**，仅此最终report经原stage/core02唯一publisher第一次共同提交boot graph/registry/report为首个非零epoch（正常1）；应用Device/Session gate仍关闭。不得先用pre-clock临时report发布或给公共critical API猜非零epoch。
4. 初始化/Observe外RAM实际Ready，验证linker reservations、pool placement和master route；即使Ready仍不加入KMM/UMM。NuttX内部heap与scheduler仅用内部区域，按§11.1先建立D1专用parked engine/dispatcher及其TCB/group/stack/队列并核内部placement/预算。
5. 预建完整Ready graph/map/stage，关闭allocator gate，按§11.1在不可逆addregion前seal全部可失败条件及路径reservation；实际添加外RAM extent后重新收集真实allocator事实，core02第二次共同提交**平台memory/report/graph Ready**的完整frame为新epoch（正常为2）；尚未开始专业初始化的enabled Device仍是REGISTERED/INITIALIZING，不为满足BootReady伪标READY/FAILED。零修改失败可停在BootOnly；部分/已修改而不能完成发布走内部fatal。
6. 按依赖初始化剩余provider、获取device resource group、初始化backend及IRQ；worker接管早期同一账本且service屏障通过后才开放全局平台gate；各Device的Open/Request/lease只在本行实际READY且服务允许时准入，未启动的REGISTERED/INITIALIZING继续拒绝。remaining Device逐一真实init/Observe后，以core02**同一publisher**私有状态更新发布新的immutable frame/report/map/path/graph与epoch，将该行标真实READY或FAILED，不能原地改旧frame或另发独立epoch；Failed保留父依赖。只有READY行才发可用alias/专业事件；早期console仅用明确boot同步入口。

硬件描述可以启动存在但未就绪资源；未 ready 内存不因此可被分配。芯片没有的内存/master/channel不能由 DT“创建”。依赖失败的consumer进入 Failed/Unavailable，未受影响设备按配置继续启动；必需启动服务失败终止产品正常启动，并保留原因。

依赖另一个typed Device通信才能识别的逻辑child（本轮W25→SPI target）在父Core READY及专业READY、全局gate与engine/dispatcher可用后，由普通coordinator线程执行可等待的识别；注册阶段和首次Open均不触发传输。识别成功/失败仍走步骤6的同一Device状态publisher；专业backend正常Request start仍由typed engine非阻塞调度。软件fixture的手动配置owner/coordinator仅验证这一时序，产品启动胶水另按本节实现。

本轮MTD child由普通coordinator调用family私有`os_typed_mtd_start_device(descriptor)`，它在同代committed frame核完整child身份/INITIALIZING并执行有界JEDEC、冻结caps/geometry；成功才经上述原publisher发READY，失败保留真实原因/父依赖并发FAILED，Open不暗中重试。若FAILED启动留有Owned父Request/Session，配置owner须在旧FAILED行仍current且未移除前，于普通线程调用MTD私有`os_typed_mtd_cleanup_failed_device(descriptor,full_child_id,generation,deadline)`；它有限让出重试非阻塞shutdown，Timeout保留旧行和依赖。清理OK后才走既有移除/reap，旧generation真退役后新generation重新INITIALIZING/JEDEC；typed engine retire只即时试探，不能等待未来deadline。两入口均不扩公共Device/MTD API，产品自动启动/恢复胶水仍待独立生产证据。

```mermaid
sequenceDiagram
  participant G as Startup graph
  participant P as Providers
  participant B as Family backend
  participant R as Registry
  G->>P: acquire group，拓扑初始化
  P-->>G: 全部资源真实 Ready
  G->>B: initialize(typed descriptor/resources)
  B-->>G: Ready 或失败
  alt 成功
    G->>R: core02同frame提交实际Ready状态与alias
  else 失败
    G->>B: shutdown 已初始化部分
    G->>P: 逆序释放已取得资源
    G->>R: Failed + 稳定失败原因
  end
```

initialize 在每个有副作用阶段前登记Pending项及父引用，完成后记录完成位；失败按§11先Observe/undo当前Pending项，再回滚已取得项，不能确认safe idle则保留失败节点及全部祖先。共享资源引用只能减去本实例取得的lease。无法安全 shutdown时保持 Failed及必要资源，不为“回滚完成”强制关闭正在访问内存的master；诊断记录残留资源和失败点。后续重试必须由配置 owner显式触发，不在open时无声reset。

## 6. DMA 资源和有序调度

DMA内存报告只说明可达/方向/cache/对齐；真实可用 channel、请求路由、channel reservation 和并发状态由 DMA provider维护。执行计划必须同时满足 report epoch和具体 route，两者任何不满足都不能 direct DMA。

第一版调度选择为有界 priority queue，同优先级 FIFO；已在途硬件传输不抢占。profile给出请求等待数量、优先级和可选独占 reservation；启动时计算保留配额，普通消费者不能侵占。长期stream拥有明确channel lease；短请求遵守既定传输模式，只能按接纳/期限规则排队、Busy或Timeout，不能改PIO/IRQ。DMA内bounce仅适配内存，不能解除同一路径channel占用；仍须取得原配置path所需channel lease，不静默破坏stream。饥饿由配置审阅及最大等待deadline约束，不虚构DMA硬件公平保证。

channel选择/排队由DMA模块typed接口实现，本模块只有其provider引用；channel idle后先释放buffer映射，再归还channel引用。DMA控制器整个域最后lease释放时关闭；MDMA/BDMA/DMA1/DMA2不被当成同一master。任何report epoch变化前必须quiesce相关计划；旧计划不重新解释新矩阵。

## 7. PM API 和状态

```c
typedef struct os_pm_transition os_pm_transition;

enum {
  OS_PM_TARGET_IDLE = 1,
  OS_PM_TARGET_SUSPEND = 2,
  OS_PM_TARGET_RESUME = 3
};

enum {
  OS_PM_PHASE_VALIDATING = 1,
  OS_PM_PHASE_QUIESCING = 2,
  OS_PM_PHASE_APPLYING = 3,
  OS_PM_PHASE_RESTORING = 4,
  OS_PM_PHASE_TERMINAL = 5
};

typedef struct {
  os_abi_header abi;
  os_device_id root;
  uint32_t target;
  uint32_t reserved2;
} os_pm_options;

typedef struct {
  os_abi_header abi;
  os_result status;
  uint32_t target;
  uint32_t phase;
  os_device_id failed_device;
} os_pm_result;

os_result os_pm_begin(const os_pm_options *options,
                      os_pm_transition **out);
os_result os_pm_wait(os_pm_transition *transition,
                     os_deadline deadline, os_pm_result *out);
os_result os_pm_get_result(os_pm_transition *transition,
                           os_pm_result *out);
os_result os_pm_cancel(os_pm_transition *transition);
os_result os_pm_release(os_pm_transition *transition);
```

这些是 OS policy/service API，不是任意用户权限接口；root 是registry中的依赖闭包根，系统级操作用生成的系统root ID，不使用0偷表示全部。PM phase固定 `uint32_t`：VALIDATING=1、QUIESCING=2、APPLYING=3、RESTORING=4、TERMINAL=5。options借用到Begin返回即结束；Begin成功接纳有界token，Wait/GetResult 重复取得同一最终结果。只有OS_OK写out terminal；Pending GetResult与Wait Timeout输出不变，实际ownership通过方法返回flags说明，phase仅在终态记录终结阶段。返回值和out.status关系与request契约相同：OS_OK表示查询获取终态，out.status表示事务本身结果。

| API/字段 | 精确契约 |
|---|---|
| options.abi/root/target/reserved2 | 公共头、64bit有效root ID、32bit目标码、32bit零保留 |
| result.abi/status/target/phase/failed_device | 公共头、12byte终态、32bit目标与终结阶段、64bit失败实例ID；无失败为0 |
| os_pm_begin | 非阻塞接纳；未授权OS_PERMISSION_DENIED，目标/根无效OS_INVALID_ARGUMENT，事务冲突OS_BUSY，容量OS_NO_MEMORY；失败out NULL |
| os_pm_wait | 普通线程等待；OS_OK才写终态，OS_TIMEOUT不取消事务；dispatcher/ISR OS_INVALID_CONTEXT |
| os_pm_get_result | 非阻塞；未终态OS_PENDING，OS_OK才写结果；callback允许 |
| os_pm_cancel | 非阻塞取消意图，Terminal幂等OS_OK；callback允许 |
| os_pm_release | Terminal且无内部执行引用才成功；其它OS_BUSY；与同token查询由调用者串行化 |

PM token不公开callback；与DT switch共用核心事务机制，不能建另一套终态权威。终态status的retainedflags为0；Pending/Timeout的returnflags如实说明仍有借用/context，句柄仍持有受控依赖引用。PM恢复失败以OS_PARTIAL_FAILURE报告已确认的实际状态，不将失败rollback写成Cancelled。

PM和DT Activate共用同一配置事务排他锁，Busy表示已有事务，不允许两个停机闭包同时操作共享provider。Cancel仅登记意图；硬件改变后按安全恢复路径收口，不能立即还原Ready。Release仅Terminal后成功，其余Busy。Suspend不是Close：允许既有Session保留，新的operation返回Unavailable；Resume恢复真实Ready后既有Session继续，不改变实例generation。

Idle 不结束Session、不取消操作：有active lease时只选择保持相应域的安全idle，不能为了省电abort业务。Suspend通过家族可暂停契约请求quiesce；不可暂停/有不可归还借用返回Busy，不能擅自把应用请求变成Cancelled。需要终止业务时由Close/配置切换显式处理，不能混在透明PM里。

## 8. PM 持有类型与内存保存

| 引用 | 阻止什么 | 何时解除 |
|---|---|---|
| 在途request/stream producer | 停 DMA、关外设/相关域 | 真实Quiesced或明确安全暂停 |
| 已归还硬件的应用frame/packet/backing lease | backing复用、其memory断电 | 应用归还lease |
| Terminal result token | 仅request slot回收；不阻硬件idle | Request Release |
| pending callback/context | 成功Close、进程context撤销；不必阻无关硬件idle | callback drain |
| heap/stack/code/XIP placement | 相关内存关断/重初始化 | 冷启动或证明不再使用 |
| retention lease | 对应数据域掉电 | owner显式归还或迁移完成 |

memory provider需要知道CPU对象和allocatorplacement，不只看driver Request。外部SDRAM作为系统RAM时geometry/base/placement运行期固定；不做全heap搬迁。retention不能保证的平台返回Unsupported，不能让CPU对象静默丢数据。

FMC保持地址/geometry的时钟timing切换要求完整安全hook：内部RAM代码/stack与必要IRQ，停止所有master，协调CPU/cache，进入self-refresh，修改PLL/timing/refresh，确认退出数据有效，再发布observed/report epoch。任何参与者不能停或路径仍依赖该SDRAM时Busy/Unsupported。QSPI/OSPI XIP同类约束，不仅停外设driver。

Watchdog不可停止时，PM/DT事务须保留其clock/feed/window路径；无法满足最长事务预算就拒绝。RTC backup持续域不因其它重配reset。stream暂停必须定义ring当前位置、有效period、恢复首个样本及丢失计数；家族未声明该语义时不能透明暂停stream。

## 9. 热移除、服务协调与 generation

Remove原子标记Removing，禁止新open/request/lease，随后关闭Session producer、终结在途、排空callback。硬件真实不可达时backend仍须保证剩余DMA/IRQ不访问旧对象；已完成backing保留到应用归还。旧Session永不绑到重新插入设备；新Device generation、Request marker和resource claims均更新，迟到IRQ属于旧generation不能完成新请求。

文件系统有活动写入时，DT重配/计划关存储先执行服务flush/unmount或安全冻结；不能以底层Cancel替代数据完整性。network协调link和发送队列，并向保留socket接口报告已有语义允许的I/O/Unavailable；不承诺连接全透明。USB枚举子实例走同registry移除流程，静态host/PHY资源留在设备树图中。

Remove后已有Request terminal结果和应用backing可读；ReleaseLease/RequestRelease不依赖设备仍Ready。最后引用结束才回收旧descriptor snapshot和backing。snapshot generation不是物理内存“自动搬迁”凭证。

## 10. 验收与参数边界

拟定内核header为`include/nuttx/typed/resource.h`、`pm.h`；实现为`drivers/typed/core/resource_graph.c`、`startup.c`、`pm.c`。专业provider记录/ops及BSP注册唯一引用[core07](07-platform-resource-providers.md)；DMA/memory和安全临界hook引用platform模块。DT Loader负责候选输入，平台事务owner驱动Apply；不开放应用绕过重配屏障的provider控制入口。这里只定义落点，未创建source。

| Gate | 强制验收契约 |
|---|---|
| RP-01 | 静态/DTB输入产生同一依赖图；循环/缺provider/冲突在Load拒绝 |
| RP-02 | 每个initialize阶段注入失败，先Observe/undo已入账Pending项，再逆序回滚；不能确认安全则保留节点及祖先，共享clock不误关 |
| RP-03 | 两consumer同clock、共享reset、冲突pin及IRQ drain无双权威 |
| RP-03A | clock/reset/DMA三种kind使用相同数字id，group同时获得三份不同lease；约束/排序/rollback均保持完整key，不误关同号资源 |
| RP-04 | channel reservation、FIFO同优先级、queue满拒绝、stream与短传输并存 |
| RP-05 | 内存未Ready不入heap/DMA pool；旧report epoch计划被拒绝 |
| RP-06 | Idle不取消请求；Suspend Busy不改业务结果；Resume真实ready后恢复 |
| RP-07 | terminal token不阻硬件idle，frame lease阻backing复用/域掉电 |
| RP-08 | SDRAM heap/stack/code引用阻非法重初始化；合法retention保持数据 |
| RP-09 | 不可停watchdog/RTC持续域在重配、回滚、PM中保持约束 |
| RP-10 | 热移除旧generation迟到IRQ不能完成新请求，旧backing直到归还 |
| RP-11 | storage安全flush/freeze、networklink可见，普通FD接口保持 |
| RP-12 | PM/DT事务串行；超时token可继续；Cancel恢复失败如实报告PartialFailure |

RP-01 至 RP-07、RP-10、RP-12 对核心实现必测；RP-08/09/11 对启用对应能力的产品必测，不以“可选”跳过其正常流程。具体STM32H7型号、RAM区域、HAL版本、时钟范围和profile数量为首板配置选择；API语义、失败恢复及数据保存不等待板参数才定义。

本模块不引入语言包装、不改变文件/socketAPI、不承诺任意设备可暂停，也不添加正常流程不需要的哈希或敌对输入体系；DTB边界仍保留格式、范围、引用和容量检查。
## 11. 资源图与PM的内部执行规格

私有实现由§10指定source承担；`resource_internal.h`保存节点/边/lease/group/fault记录，不新增公共类型。节点记录完整ResourceKey、snapshot引用、拓扑序号、provider指针、阶段、RUN/RETENTION计数和故障状态；边记录父依赖及约束索引。group记录每个实际lease、获取顺序、已释放位图和retained闭包位图。故障记录池在acquire前与group slot一并预留，确保失败后无需malloc也能接管未释放硬件。

Load使用Kahn排序：先核对全部key存在，去重相同依赖边，计算入度；每轮从入度零集合按(kind,id)选最小项，输出后递减其consumer入度。输出不足节点数则ConfigConflict并指出剩余循环节点，不运行任何provider。不同claim重复指向同资源必须先合并兼容约束，不以重复claim制造两次enable。容量为生成profile中实际节点/边/lease/group/故障记录上限，slot耗尽NoMemory。完整故障记录本身属于资源预算，不能只给成功路径预算。

资源图mutex保护lease计数/节点阶段与队列；短slot锁保护group/fault位图。拓扑顺序规定硬件调用次序，字典序规定多锁取得次序，两者不能混为一件事。硬件调用前将节点标为过渡态并持内部执行引用，释放锁再调用；同节点竞争者排队或Busy，不可看到“计数已加所以Ready”。provider回调不能在持锁期间递归acquire；父依赖由框架预展开，调用硬件时已有父lease。中断只发进度，不直接减lease或运行rollback。

```
acquire_group:
  validate claims and epoch; expand full parent closure; reserve metadata/fault capacity
  in stable topology order: reserve node and its parent references
    append Pending undo entry before any initialize/apply hardware side effect
    record every attempted stage before calling its typed provider operation
    first required reference: initialize/apply/observe using typed provider rules
    on success: change this same entry to Acquired; never append it twice
  publish group only after every member ready
  failure: observe and undo the current Pending node using its attempted stages
    if safe idle cannot be proved: retain that node and its full parent closure
    reverse_release(remaining ledger); transfer retained entries to fault record; out=NULL
reverse_release:
  precheck consumer hardware access; if busy return Busy without partial release
  walk ledger in reverse topology
    skip already released and retained closure
    try safe disable/shutdown for last managed reference
    if cannot prove safe: mark failed node plus every ancestor retained
    else decrement this lease once and mark released
  if remainder exists return IoError; otherwise invalidate group handle
```

Pending与Acquired是同一group账本项的内部阶段，不另建第二回滚权威。Pending项保留本次节点、已尝试动作、父lease与snapshot引用；initialize/apply返回错误仍可能已产生硬件副作用。首先Observe失败节点，再按typed恢复步骤undo；Observe本身失败或undo后不能确认safe idle时保留该节点及全部祖先，之后才处理其余独立成员。未执行任何硬件动作的Pending项可直接撤销逻辑预留；已成功undo的项标Released，禁止reverse_release再次减引用。所有失败均由预留fault记录接管残留，不向失败调用者交付半组句柄。

先进入正在释放阶段阻止新consumer穿过预检查与disable窗口；允许并行获取独立节点。共享节点有其它lease时只减本引用，不disable。故障恢复由同资源worker再次Observe/quiesce，确认后重新走剩余位图；记录不能在diagnostics读取后自动清除。Acquire失败返回原始失败码，回滚的第二错误保存在故障记录；GroupRelease发生硬件恢复失败返回IoError并保留同一handle可重试。

### 11.1 启动引导与NuttX接点

现有`sched/init/nx_start.c`调用体系结构初始化；`arch/arm/src/stm32h7/stm32_allocateheap.c`当前可在heap建立中调用`stm32_fmc_init()`并由`arm_addregion`添加SDRAM。typed模式须把早期初始化导入同一个boot memory协调流程，并延后旧SDRAM addregion：不能先把它加入KMM/UMM，再分配需要常驻internal的worker内核对象。boot graph、报告候选、注册表、publication frame/path池、fault ledger、初始栈和必要timebase全部使用linker已知internal静态工作区；不得等待尚未建立的普通worker或依赖外存的heap。实际完整池上界由core02 §9.3/tooling §15给出，不用未预算的外RAM补内部启动账。

早期CLOCK的私有能力只由这一个BootBegin transition授予：Core在短门禁下验证sole live transition、source epoch0、同一pinned candidate snapshot、设备admission关闭和transition身份不变，然后放锁；不持Core spin执行SoC/provider。Platform私有boot critical preflight/execute只对该token及临时SAFE_INTERNAL actual report接纳plan.source_epoch=0，复用现有有界内部plan/workspace复制、架构preflight/execute、CPU恢复失败fatal规则；公共`os_arch_critical_preflight/execute`继续要求已发布非零epoch/active report。所有选中memory hooks在首次临时normalize前按platform01注册/冻结。SoC hook若原仅接受非零epoch，须显式适配此**已验证私有boot token**，不能改公共guard。

同一coordinator持有至多`OS_CFG_PLATFORM_PREPARED_PLANS`个已prepare plan及其provider/config引用，逐CORE_CLOCKS action从candidate snapshot的`clocks[boot_action.parameter]`取goal；只有同node private attachment存在时另核其defaults index并取config，无则config=NULL。无prepare的fixed/immutable clock仅Observe匹配，可管理clock用同一transition/临时report的private safe executor执行。plan及依赖持有到实际Observe和安全release；`release_plan`不是硬件undo。Clock可能已改硬件，后续BootOnly失败不能仅因尚未发布就称`hardware_unchanged`：只有真实Observe/受批准restore证实安全旧状态才普通abort，否则保留有界plan/fault owner并走本节内部fatal/reset。执行完成再重收受CLOCK影响的memory/cache/master/clock事实为**最终BootOnly报告**；临时SAFE_INTERNAL报告可归还但从未成为独立active权威。这里仅增加Core/Platform/coordinator私有接线，不增加publisher、worker、公共API或产品字段。

BOOT_ONLY在CLOCK前先预留可逆空最终report槽与完整staged祖先graph，同一个`os_typed_resource_boot_execute(stage)`使用该graph和有界boot group/fault账；SAFE_INTERNAL临时actual只供私有critical，不会填入stage。CLOCK Observe后由platform01在**原reserved report slot** normalize最终BootOnly事实并attach，附着前Commit/ReportAcquire/Ready/Open均拒绝。失败若零写或经真实restore+Observe证安全，先逆序归还/retained祖先group账，再abort stage，最后用core02私有source0 BootBegin abort清未发布transition；不调用Finish或gate_open(0)。写后未知/不可逆仍留真实fault/stage走fatal，不能把空slot发布。BOOT_ONLY没有addregion，不用BOOT_READY的irreversible seal；Reports>=PublicationFrames>=2仍包含临时SAFE与预留最终槽，容量不另加池。

引导图是完整规范图的必要祖先子图，身份/约束仍引用同一生成描述；仅含internal memory、启动clock/power/pins、必要FMC及其祖先。先验证无环且执行存储内部可达，以**未发布epoch0 boot token**运行必要内部动作；公共resource acquire不接受该token。采BootOnly候选并经core02第一次共同发布后，Observe外存并验证Ready。没有外存产品也以实际internal Ready报告走同一publisher，不造伪epoch。外RAM Ready不依赖普通worker；NuttX内部heap与scheduler/task可用、KMM/UMM均尚只含内部区域时，按core05/tooling §15容量建立有界池、等待原语及内部对齐caller栈，以`kthread_create_with_stack`建立parked engine/dispatcher。此API只取caller栈；`nxthread_create`仍用`kmm_zalloc`分配TCB，`nxtask_init`还建group/env/文件关联，故必须在扩外RAM heap前创建并核对对象地址、实际kmm峰值与InternalCriticalBytes余量。

`RELEASE_BOOT_RESERVATION`只针对selected BSP在BootOnly实际报告已给出的临时reservation ID：Host依已pin Board事实核候选，MCU在释放前对同一report实有ID、owner/purpose/backing与安全空闲重核；common claim ledger新建的差集ID由其plan owner负责撤销，不借boot action转移所有权。live heap、code、stack、DMA或仍有consumer的区间绝不因此释放，未知/不安全就零释放并拒绝，不因未发布Ready把实际占用当可回滚。

所选FMC controller的首次初始化若有唯一FMC_INIT_RESET role2，唯一boot/FMC coordinator在power/clock/active-pin父闭包Ready后、`backend.configure`前，借现有resource_graph事务与fault/undo/祖先引用账执行**私有BOOT_PULSE**：同pinned candidate/frame、同selected controller plan、受影响shared consumer闭包独占且已停，外RAM heap/code/stack/mapped/DMA尚未live，方可零写预检后按[core07 RESET](07-platform-resource-providers.md)最小时长规则pulse一次并Observe deasserted/ready。role2缺失不pulse，超过一条在Load前拒绝；普通deassert dependency不代替intent，运行期liveRAM拒绝pulse。pulse或Observe失败不得FMC configure/发布Ready；先按真实Observe/批准restore确认safe idle，仅未live且恢复成功才正常abort，否则保留同一fault与父closure并走本节retained/fatal。TARGET_RESET专业命令不在同一选定reset线上再pulse；BootOnly→Ready把已得PROVIDER_ACTIVE group交worker，不重取或重复释放。无新BootAction/worker/public API。

BootOnly的内部code/stack/firmware与已建internal heap先由linker/USR_HEAP实际占用导入[platform01实际reservation](../platform/01-memory-master-dma.md)，同owner同目的exact/contained区间原样保留，不重新addregion。外RAM Observe Ready后，common memory计划在同一boot transition排他下核已选DMA_POOL与HEAP desired placement、真实backing/view/linker保留与不重叠，并把全部新差集先登记到**同一个有界物理claim ledger**；全部reserve成功后才可将旧actual rows+新OS-owned claims交Ready候选，失败只撤本plan未live新claim。DMA_POOL已claim仍不入UMM。随后在不可逆seal前封闭所有可失败预检；Board只薄转发对外HEAP extent执行唯一一次`arm_addregion`，回收实际allocator/report再验Ready与owner后由core02发布。live UMM/KMM extent不能因后验失败撤回或伪回BootOnly；实际不可确认走本节内部fatal/retained边界。此seam不新增公共allocator或第二publisher。

第二次Ready提交前，唯一transition排他、allocator admission gate关闭，先Reserve frame/report/map/graph/pin与next epoch，按core02 §9.3在inode写锁下最终校验规范路径真实不存在、建立staged路径reservation；`-ENOMEM/-ELOOP/-EINVAL`等搜索错误不能当空路径。seal后其它publisher不能推进epoch，普通VFS不能占名。`arm_addregion`明确证实零修改失败可撤stage，旧BootOnly仍真实；部分/全部添加成功或是否零修改不明，而随后实际report/固定提交异常，走内部fatal，不把BootOnly标可继续。添加后只在已预留槽采/normalize真实allocator eligibility的epoch0 report，不再进行可失败inode搜索；core02固定指针提交新frame、retire旧frame。之后worker接管同一节点/lease记录，在service确认后开放全局平台gate；每个Session/Open仍只对已真实READY行准入，不重新register早期实例。全图剩余设备随后初始化并Observe，其READY/FAILED结果按core02同一publisher另发新immutable状态frame/report/epoch，不原地改BootReady frame或伪造未执行结果。boot同步console只使用已Ready实例，不能提前进入dispatcher API。

**published system RAM失效**：外RAM已进入KMM/UMM后，若真实Observe到LOST/不Ready、geometry无效或数据保持不能确认，立即阻止新分配/设备接纳；活heap对象不可迁移或安全撤回，不得仅删除eligibility后宣称恢复。计划切换的检测链必须始终在已验证内部RAM的coordinator栈；突发失效不能从可能已坏的普通C栈调用hook。architecture/SoC私有紧急入口限两种：异常/IRQ的vector、代码、常量与硬件异常入栈所用MSP/PSP均内部可达；或仍可执行时由不push/不碰原栈的汇编trampoline先屏蔽中断、切专用内部emergency栈，再调用私有C `void bsp_typed_fatal_memory_loss(os_backing_id, os_epoch, uint32_t) noreturn`。不得由已使用坏外栈的普通C检测函数先call trampoline。Cortex-M MSP/PSP/CONTROL/异常状态、其它核停机或硬件复位、vector/fault路径、code/rodata/诊断和reset/halt均由目标layout及link map/故障注入证明在安全内部；应急栈按SoC catalog固定并计`InternalCriticalBytes`，不依赖heap/logger/worker或返回链。H723在安全栈上以内部可达的`up_systemreset()`复位，不能证明复位路径则使用已验证内部halt/硬件复位，绝不返回调度器。若任意任务PSP可位于失效外RAM且无独立硬件复位，异常入栈可能先失败，不得宣称软件可恢复任意突发丢失；无硬件监测的目标也无需虚构自动LOST检测。D1内部worker及core03有计划critical hook不替代此突发入口。此路径未获目标证据前，外RAM heap运行重配/PM不能标完成；若内存仍Ready但live heap/stack/XIP引用阻切换，返回Busy/Unsupported并保留旧frame。

两线程及额外内核对象在固件寿命内保持原内部placement，不能随heap扩展迁移。创建第二线程失败或正常停机时先关gate，等待已建worker不再持Request/callback/锁/lease并停在静止点；管理线程调用`nxtask_delete(pid)`，该调用同步走`nxtask_terminate`/`nxsched_release_tcb`。成功返回且TCB/group回收后才复用caller栈及销毁其等待原语；若callback/lease未drain或删除失败，保留栈和依赖并报真实Busy/错误。两栈及TCB/group/env/等待原语的同时峰值与实际kmm高水位单列，不能用未预算malloc遮盖。

### 11.2 所有入口映射与PM事务阶段

| 入口 | 共享执行路径 | 失败或状态副作用 |
|---|---|---|
| group_acquire/lease_acquire | 上述同一closure/acquire；单lease只交付一个根句柄但仍持父闭包 | 接纳前失败out=NULL；硬件残留归fault记录 |
| group_release/lease_release | 同一reverse_release，单lease亦保留父闭包 | Busy无释放；硬件失败仅独立成员可归还 |
| lifecycle initialize/enable | 父资源Ready→typed动作→Observe→记录阶段 | 按§11先Observe/undo当前Pending项，再回滚已取得项；不能确认safe idle则保留失败节点及全部祖先，不可伪造Ready |
| lifecycle disable/shutdown | consumer quiesce→IRQ drain→typed停止→Observe | 失败节点及祖先retained |
| pm_begin | 配置事务排他→冻结闭包→预留token/账本→接纳worker | 冲突Busy/预算NoMemory；失败不改变设备 |
| pm_wait/get_result | core05同类终态存储/等待机制，无第二硬件流程 | Pending/Timeout不改out也不取消 |
| pm_cancel | 在token内登记意图，由事务安全点消费 | 已改变硬件须进入恢复；terminal幂等 |
| pm_release | terminal且worker引用清零后归还token | 其它Busy；不触发额外PM |

PM沿用platform02的Prepare/Quiesce/Switch/Rollback阶段账本。VALIDATING解析root完整共享依赖闭包，保存真实旧状态，检查heap/code/stack/lease/watchdog约束；QUIESCING阻止新operation并按consumer逆拓扑请求透明暂停。APPLYING先停consumer，再sleep pin/retention/域；Resume按父先子的拓扑恢复并逐节点Observe。全部成功才原子发布相应Device状态并打开门禁，generation不变。Cancel在任何硬件写前可直接恢复门禁并终结；写后进入RESTORING，用旧目标重新apply并Observe，不能只改状态字段。恢复不完整终态PartialFailure，failed_device指首个失败实例，留下真实Unavailable与父资源。

Idle对active lease只保留必要运行域，不触发Cancel。Suspend遇不可暂停请求在硬件改变前Busy；已暂停其它独立consumer时先恢复其真实状态再报告失败。PM等待超时只结束Wait，token和门禁由worker继续拥有。旧NuttX PM policy入口（`drivers/power/pm/`）若接入typed设备，只作为请求本协调器的policy适配者，不能继续另发驱动suspend回调形成双owner。

### 11.3 可执行验收场景

| 输入/并发时点 | 精确预期 |
|---|---|
| A依赖B、B依赖A | Load ConfigConflict，所有硬件ops调用数0 |
| C1/C2共享P，C1关闭 | P计数2→1，disable调用数0，C2可继续 |
| 子S首次apply开电后ready失败且Observe也失败、P为其父、U独立 | Pending S及P完整祖先进入fault记录，P disable次数0；U只释放一次、out=NULL；retry先Observe/undo S，安全后仅减剩余引用 |
| 最后release与新acquire并发 | 节点过渡态串行；不能在disable进行时交付Ready lease |
| Suspend有不可暂停stream | Busy且stream结果不被改Cancelled；已暂停节点恢复 |
| PM与Activate并发 | 仅一方获得事务资格，另一方Busy且无硬件动作 |
| 外存init第N条命令失败 | allocator新增区间0，依赖按真实safe状态回滚/保留 |
| Resume恢复部分失败 | PartialFailure；恢复成功节点可记录actual，整体不虚假Ready |

这些是设计验收输入与判据；当前未实施或执行测试。
