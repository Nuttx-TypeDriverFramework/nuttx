# Entropy：真实随机源、健康状态与有效字节数

Contract version：1.0。状态：产品设计候选，尚未批准实施。

公共ABI/Request见 [公共契约](../core/01-c-api-contract.md)。domain=ENTROPY。API输出真实硬件熵源数据，不以伪随机发生器填满后返回成功。

## Host具名endpoint到本专业的映射

公共Host签名及resource选择唯一归[Host §2/§4/§9.2](../tooling/01-host-platform-config-compiler.md)，本页只拥有专业输入/运行算法/能力与生命周期，不复制公共C#类型或root登记表。以下是全资源覆盖边界，不表示全部芯片/器件已支持；实际instance没有的资源不虚构：

Named entropy source Enable with owner health/pool policy.

C/R/P/I/D/M only if actual hardware supports them.

Actual health/rate/startup constraints and handler class; random output buffer runtime.

Board只编写实际PCB/部件/source/线路与允许profile，产品Enable只记录该专业的合法业务选项，enabled集合才展开并合并完整共享闭包。配置字段分immutable fact、Board/package选择、product/runtime专业选项；变更phase由原owner规定。已批准ROOT/NESTED/NONE/runtime-only分类仍以[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)及本页默认recipe为准，不因Host endpoint存在创造新root或假adapter。Load纯验证；activation按实际reset/power/clock/pins/IRQ/DMA顺序prepare/apply/Observe，IRQ仅backend准备好后unmask。运行/重配/stop仍遵本页及core的实际quiesce、失败保留与反序释放，不允许HAL_OK代替Ready。

## 默认profile与GenericOpen初始化

分类与canonical投影见[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)，本页拥有专业验证及初始化recipe。本接口 profile为NONE；不安装算法/操作默认。

NONE，health/controller/池容量来自已选平台/编译profile；不构造目的buffer，GetEntropy显式调用。

安装配置与执行运行操作分开；Query不重复初始化。全部必需默认/连接/transport/资源和配额须发布前验证完毕，不能以全零options试开，或在缺容量时静默补值。

## 1. 责任与资源

Device代表真实RNG/entropy source，clock、power、IRQ和可选DMA为资源依赖。多session可共享源，由框架串行消耗输出；health失败影响实例全部请求。它不承担应用密码学协议或软件DRBG状态管理。

## 2. 类型

    typedef struct os_entropy_session os_entropy_session;
    typedef struct {
      os_abi_header abi;
      uint32_t source_kind; /* HARDWARE_CONDITIONED=1, HARDWARE_RAW=2 */
      uint32_t health_report_supported;
      uint32_t startup_test_supported;
      uint32_t maximum_request_bytes;
      uint64_t estimated_bytes_per_second; /* 0=not characterized */
    } os_entropy_capabilities;
    typedef struct {
      os_abi_header abi;
      uint32_t state; /* STARTING=0, READY=1, HEALTH_FAILED=2, OFF=3 */
      uint32_t reason; /* NONE=0, CLOCK_ERROR=1, SEED_ERROR=2, CONTINUOUS_TEST=3 */
      uint64_t health_generation;
    } os_entropy_state;
    typedef struct {
      os_completion_header completion;
      uint32_t actual_bytes;
      uint32_t reserved;
      uint64_t health_generation;
    } os_entropy_result;
    typedef struct {
      os_abi_header abi;
      uint32_t state;
      uint32_t reason;
      uint64_t health_generation;
    } os_entropy_event;
    typedef void (*os_entropy_completion)(void *, os_request_id, const os_entropy_result *);
    typedef void (*os_entropy_callback)(void *, const os_entropy_event *);

source_kind/health反映硬件真实实现；HARDWARE_RAW不冒充已调理高质量源。读取期间每个输出字检查对应health状态，actual_bytes仅覆盖已确认健康数据；检测到health failure的当前不可信word不进入有效范围。health_generation在源重新初始化/健康变化时递增，调用方可识别跨generation请求。

## 3. 全部API

    os_result os_entropy_open(const char *, os_entropy_session **out);
    os_result os_entropy_get_capabilities(os_entropy_session *, os_entropy_capabilities *out);
    os_result os_entropy_get_state(os_entropy_session *, os_entropy_state *out);
    os_result os_entropy_read(os_entropy_session *, uint8_t *buffer, uint32_t length,
                              os_deadline, uint32_t *out_count);
    os_result os_entropy_submit(os_entropy_session *, uint8_t *buffer, uint32_t length,
                                const os_submit_options *, os_entropy_completion, void *, os_request **out);
    os_result os_entropy_get_result(os_request *, os_entropy_result *out);
    os_result os_entropy_subscribe(os_entropy_session *, os_entropy_callback, void *, os_subscription **out);
    os_result os_entropy_close(os_entropy_session *, os_deadline);
    os_result os_entropy_release(os_entropy_session *);

length为1..maximum_request_bytes，buffer完整可写、out_count必需。STARTING允许在deadline内等待ready；OFF/HEALTH_FAILED立即Unavailable/IO_ERROR。同步Read成功actual=length，失败out_count为实际健康前缀，可为0，超时/Cancel只把已有效部分写回，尾部不初始化也不宣称有效。

Submit仅BORROW RX，输入metadata复制，buffer到terminal归还；拒绝时零callback且无buffer借用。Request terminal保存actual_bytes/health_generation，GetResult做family_operation检查。同步Read任何返回借用结束；Submit Wait Timeout保留借用，必须Cancel/terminal后才能复用buffer。

## 4. 失败、订阅与上下文

STARTING→READY→HEALTH_FAILED；health failure后不自动重试到成功，也不以软件PRNG、tick或芯片ID替代entropy。源重启属于系统owner/设备重配流程，停止并结算全部旧generation请求后重启startup test，再发布Ready。

domain=ENTROPY，detail 1=HEALTH_FAILED、2=CLOCK_FAILURE、3=STARTUP_NOT_READY、4=SOURCE_OFF、5=SOURCE_UNQUALIFIED。raw源允许read但能力必须显式，consumer决定是否满足其需求，不伪装密码用途质量。health事件可合并状态，generation单调；可靠request completion不丢失。callback dispatcher可查询state或非阻塞Submit，禁止同步Read/Close。

Close只终结本session请求/订阅，最后session退出是否关源由power policy决定；不清掉整个设备health历史。共享health失败广播状态并终结受影响请求。PM停源需要无在途请求，Resume重新执行真实startup程序，不沿用旧Ready。

## 5. Binding与后端

DT：clock-ref、power-ref、status；可选irq-ref、dma-route-ref、request-pool-count、maximum-request-bytes、startup-timeout-ns。source_kind和实际health支持由backend，不从DT伪造。最大请求配置不得超过资源预算，构建校验pool count与bounce容量。

backend负责硬件ready、word输出、对应health、startup/stop；framework负责字节拼装、长度尾部、Request/queue和memory preparation。word序列按least-significant byte first分解成bytes，本接口只约定稳定字节提取方式，不承诺字节具有数值语义。DMA optional，health无法与DMA数据对应时禁用该路线。

## 6. 使用与验收

调用方Open→GetCapabilities确认source→Read并仅使用out_count有效前缀；异步Submit退出Cancel→Wait→WaitCallbacks→Release，再Close/Release。buffer只在terminal之后归还，不靠“预计硬件很快”判断。

验收：STARTING期限；health失败无PRNG fallback；尾部字节与partial范围；失败word不输出；多session源调度不重复分发；Cancel buffer归还；PM恢复startup；DMA health无法对应时不使用。预算包括request数、最大bytes、源速率、startup时长与公平等待上限，未经板测不宣称随机统计质量通过。

## 7. 实施落点与typed backend接口

公开include/nuttx/typed/entropy.h；后端include/nuttx/typed/backend/entropy.h；公共策略drivers/typed/entropy/；arch与board目录只放SoC/HAL薄适配和资源报告。以下所有context仅厂商实例私有状态；具体操作参数仍typed，不存在通用void* Execute包。

    typedef struct {
      os_abi_header abi;
      os_result (*get_capabilities)(void *, os_entropy_capabilities *);
      os_result (*get_state)(void *, os_entropy_state *);
      os_result (*start)(void *);
      os_result (*read_word)(void *, uint32_t *word, uint64_t *health_generation);
      os_result (*quiesce)(void *, os_deadline);
    } os_entropy_backend_ops;
    os_result os_entropy_backend_register(os_descriptor_id, const os_entropy_backend_ops *, void *);
    os_result os_entropy_backend_report_state(os_descriptor_id, const os_entropy_state *);

Register在启动依赖满足前一次注册，descriptor ID来自唯一PlatformDescription schema；ops保存在ROM、context为静态或受控heap，保持到设备注销屏障。必需方法必须非null，未支持可选能力仍提供返回Unsupported的函数，不空指针成功。输入plan/config指针只在调用或已接纳硬件借用期限内有效，由framework持有；厂商不保存应用裸指针。

backend完成/事件上报可以从ISR调用，但仅入有界内部队列/更新完成状态，不直接运行应用callback；quiesce/stop类成功必须表示硬件和相关IRQ已不再访问借用。硬件迟到报告按request/slot关联及设备generation仲裁，不改变已固定终态。与DMA有关的plan地址/epoch由framework准备并持有资源lease，backend不复制、不clean/invalidate、不自行选择pool；没有DMA的数据操作不虚构DMA plan。


### 能力冻结和公共状态对齐

专业domain唯一使用OS_DOMAIN_ENTROPY；本页detail名称属于该domain内稳定常量，公共code/flags不重新定义。family_operation=1表示read；actual_bytes才是有效完成单位。 公共Release/Close失败保留对象，失败Open/Submit不交付handle；GetResult在Pending时out不变，成功只表示得到终态，专业失败见completion.result。

必需全部公开方法；硬件无health test时capability明示、state不得伪装已通过测试。当前backend采用ReadWord路径；DMA为后续versioned可选能力，首版不宣称实现DMA。 基础方法也必须校验当前器件类型，例如单channel DAC只支持Set，multi-channel支持SetGroup；无对应硬件能力时返回Unsupported，不能以C函数存在冒称能力支持。DTO的reserved均为0，output只有成功或本页明确partial字段才可读取；ops表abi采用公共版本规范。


## 8. Entropy word 路线实施规格

现存`drivers/crypto/dev_urandom.c`与`include/nuttx/random.h`服务随机设备；typed硬件熵不能把urandom软件输出当硬件源。拟议`drivers/typed/entropy/entropy.c`、`entropy_internal.h`及第7节头。首版backend仅read_word，没有DMA plan入口；生成配置选择DMA必须在启动校验Unsupported，不能运行时转read_word假装DMA成功。

设备记录含state/health_generation、FIFO Request索引、active Request、一个uint32 word暂存与本word健康generation；Request含RX借用、length、actual_bytes、deadline、起始generation。请求池和最大bytes来自binding；无跨Request残余word缓存，末word不用的高位直接丢弃，杜绝共享重复分配。只保存一个word暂存不等于可以绕过总Request预算。

| 全部入口 / backend op | 确定算法 |
|---|---|
| os_entropy_open / os_entropy_backend_register | factory；register读取state，源初始化由系统startup coordinator负责 |
| os_entropy_get_capabilities / get_capabilities | 冻结真实source_kind/测试能力 |
| os_entropy_get_state / get_state | 状态同步后复制，不能伪造READY |
| os_entropy_read / os_entropy_submit | 长度/模式→Request预留→FIFO接纳；同步包装等待安全归还 |
| start | 仅系统startup/resume协调器，旧generation全部结算后执行真实startup |
| read_word | worker每次取得一个硬件word与其健康generation；失败不写该word |
| os_entropy_backend_report_state | IRQ更新状态/generation并唤醒worker，health失败影响该实例所有在途请求 |
| os_entropy_get_result | 可靠终态含actual_bytes与同批健康generation |
| os_entropy_subscribe | core状态事件，可合并但保留最新generation |
| os_entropy_close / quiesce | 取消本Session请求；当前word调用安全退出后终态；最后使用者才可按电源政策停源 |
| os_entropy_release | Closed引用释放 |

worker伪码：`head FIFO; if STARTING wait until ready/deadline; if READY read_word; under health arbitration verify generation unchanged and no failed health; copy min(4,remaining) LSB-first bytes; actual+=n; repeat until length/deadline/cancel; terminal`。read_word不得阻塞等待无限数据：暂无word返回Busy，由worker按源ready通知或生成poll间隔等待；poll间隔属于startup/profile预算，非忙等。新health报告与word验证共享IRQ短锁，未通过验证word绝不copy；已交付健康prefix不因后续word坏而改写。一个Request不能跨health generation成功拼接，变化时结算旧prefix并失败；新启动必须重新接纳请求。

FIFO公平为一个请求完成/失败后下一项，最大单项length受maximum_request_bytes限制，不在请求中途隐式重复分发。Close共享session时从FIFO去除其未执行项即可，不quiesce整个源伤害他人；正在执行word的Session取消等该短调用结束。backend输出指针只指向framework私有word暂存，不借用用户buffer。

验收预期：length=5只复制首word4字节和次word低字节；次wordhealth失败actual=4且尾部原样；generation切换不能产生跨代成功数据；关闭队列中第二Session不停止第一项；池满零借用零callback；配置DMA明确拒绝，不进入PIO；无数据时deadline结算不无限阻塞。

### 实施共用入口的引用与本页记录约束

Open/Release、注册及generation校验调用[namespace factory](../core/02-device-namespace.md)；控制调用调用[control guard与终态仲裁](../core/05-request-event-lifecycle.md)，资源预留与归还调用[provider](../core/07-platform-resource-providers.md)。本页算法中的“接纳”指这些入口全部成功后的一次提交点，不另造owner、active-control计数或Request池。capabilities从注册时验证的冻结副本复制；读取实时硬件必须持control guard。Configure和所有修改入口仅检查现有owner，不隐式获取配置权。

family内部只有设备操作mutex与短IRQ状态锁；按core gate取得对象/配置引用后释放registry锁，再在设备mutex内预约操作并释放mutex，才调用provider/backend。IRQ只持IRQ锁更新预留记录；worker按设备mutex→IRQ锁取快照，释放两锁后做backend、资源归还和用户通知。不得持IRQ锁睡眠，不得持任何family锁执行callback，不得持设备mutex反向进入registry或跨设备provider。预约状态阻止竞争者穿过解锁的硬件调用窗口。

Session/Request/Subscription/control guard容量来自core05产品profile；本页附加pool容量也从同一生成profile/本页binding读取，启动时完整验证并预分配，运行时不扩池。容量耗尽在接纳前返回NoMemory；独占硬件或状态冲突Busy；不把pool不足改成另一执行方式。执行PIO/IRQ/DMA由已发布配置固定，DMA不可用返回原准备错误或Unsupported；bounce仅服从既有memory policy。有效buffer是调用者契约，校验长度、乘法溢出与memory report适配，不新增通用指针可读性探测。

GetResult、Close、Release、Cancel的公共屏障不在此重定义：拒绝不发布handle/不触发callback；已接纳对象通过可靠终态槽归还借用；失败quiesce保留记录、buffer与依赖引用，Close超时可重试。同步包装等待安全归还后才返回，即使因此超过deadline。以下验收是实施后必须执行的预期，当前仅完成文档静态核对。

