# 公共C API与ABI契约

Contract version：1.0。状态：产品设计候选，尚未批准实施。

这是所有模块的唯一公共类型、状态编码和ABI定义点，尚未实施。其它模块只能引用，不复制另一份定义。语言包装不在范围内。

## 1. 职责、依赖与边界

本模块定义公开C类型、具名结果、时间/身份、版本、公共Request与Subscription方法及其最小寿命规则。Device namespace负责实例身份，生命周期模块负责完整状态机，专业家族定义自己的参数和完成payload。普通文件、socket与软件console服务继续保留FD，不投影到此硬件API。

所有调用直接使用固定C函数；typed family Session、Request、Subscription、lease均为opaque指针，不公开内核结构或厂商HAL对象。跨保护边界用受控handle实现相同公开语义；不把函数指针表交给用户态。

## 2. 具名结果：固定12字节

```c
#include <stdint.h>
#include <stddef.h>

typedef struct {
  uint32_t code;
  uint16_t domain;
  uint16_t flags;
  uint32_t detail;
} os_result;
```

| 字段 | offset/宽度 | 语义 |
|---|---|---|
| code | 0/32bit | OS全局公共状态编码，唯一见下表 |
| domain | 4/16bit | CORE或专业领域，决定detail的解释 |
| flags | 6/16bit | 本次返回真实ownership/partial状态，可组合 |
| detail | 8/32bit | 领域内具名原因；0表示无附加原因，不直接转发HAL数值 |

`sizeof(os_result)=12`，对齐4。SDK/OS/backend编译期用sizeof、_Alignof和offsetof对拍该布局；不会将C enum对象或bitfield作为ABI字段。C结构的本地字节布局不是DTB或通信wire格式。

| code常量 | 固定编码 | 含义 |
|---|---:|---|
| OS_OK | 0 | 方法本身完成；Submit中的OK仅接纳，不能冒充传输完成 |
| OS_PENDING | 1 | Request尚无terminal |
| OS_BUSY | 2 | 当前资源/状态无法接纳或释放，调用者可按契约重试 |
| OS_NO_MEMORY | 3 | 有界资源/池不足 |
| OS_INVALID_ARGUMENT | 4 | 参数或组合不合法 |
| OS_NOT_FOUND | 5 | 路径/实例不存在 |
| OS_TYPE_MISMATCH | 6 | 节点或Request不支持该family接口 |
| OS_VERSION_MISMATCH | 7 | 不兼容接口/schema版本 |
| OS_PERMISSION_DENIED | 8 | 非配置owner或无权限 |
| OS_UNSUPPORTED | 9 | backend/硬件不支持请求能力 |
| OS_TIMEOUT | 10 | 本次等待或同步操作期限触发，ownership由flags说明 |
| OS_CANCELLED | 11 | 已确认取消并形成terminal，非仅发出意图 |
| OS_REMOVED | 12 | 设备/介质已移除 |
| OS_IO_ERROR | 13 | 专业硬件或协议失败，原因见domain/detail |
| OS_UNAVAILABLE | 14 | 当前实例/服务未Ready或重配中 |
| OS_CONFIG_CONFLICT | 15 | 共享配置/资源冲突 |
| OS_INVALID_CONTEXT | 16 | 当前dispatcher/ISR上下文不允许此方法 |
| OS_PARTIAL_FAILURE | 17 | 多步骤切换/恢复未完整成功，实际状态另由专业结果报告 |

domain固定编码（常量名统一OS_DOMAIN_前缀）：CORE=1，CAN=2，SPI=3，I2C=4，UART=5，GPIO=6，TIMER=7，PWM=8，ADC=9，DAC=10，STORAGE=11，NET=12，USB=13，DISPLAY=14，CAMERA=15，AUDIO=16，SENSOR=17，RTC=18，WDT=19，ENTROPY=20，CRC=21，MEMORY=22，PLATFORM=23。0为未指定输入，不能作为合法输出domain。family文档只定义该domain的detail代码和payload，不改公共code；同一domain中的SDMMC/block/MTD、USB host/device须按模块分配不冲突的detail子范围。

flags固定bits：`OS_RESULT_PARTIAL=0x0001`，`OS_RESULT_BUFFER_RETAINED=0x0002`，`OS_RESULT_CONTEXT_RETAINED=0x0004`。PARTIAL表示专业结果中有明确有效进度，不等于操作成功；两个retained位各自说明本次调用相关buffer/context仍需保活，不能互相推断。其余bits首版为0。

成功不检查“非零detail是否error”；唯一成功判断是code==OS_OK。外部用户应处理未认识的具名detail为该code/domain的一般失败，不靠字符串解析原因。

## 3. 身份、deadline与版本

```c
typedef uint64_t os_device_id;
typedef uint64_t os_request_id;
typedef uint64_t os_session_id;
typedef uint32_t os_resource_id;
typedef uint32_t os_descriptor_id;
typedef uint32_t os_family_id;
typedef uint32_t os_module_id;
typedef uint32_t os_profile_id;
typedef uint64_t os_epoch;
typedef struct {
  uint32_t kind;
  os_resource_id id;
} os_resource_key;
typedef struct { _Alignas(8) uint64_t monotonic_ns; } os_deadline;
typedef struct { uint8_t bytes[16]; } os_interface_id;
typedef struct {
  uint32_t abi_size;
  uint16_t abi_major;
  uint16_t abi_minor;
} os_abi_header;

typedef struct os_request os_request;
typedef struct os_subscription os_subscription;
typedef struct os_unknown os_unknown;
typedef struct os_interface_ref os_interface_ref;

typedef struct {
  os_abi_header abi;
  os_deadline deadline;
  uint32_t flags;
  uint32_t reserved;
} os_device_open_options;

typedef struct {
  os_abi_header abi;
  os_deadline deadline;
  uint32_t buffer_policy;
  uint32_t priority;
  uint32_t flags;
  uint32_t reserved;
} os_submit_options;
```

deadline为绝对单调ns，`UINT64_MAX`编码无限期限；时间源不随RTC/墙钟修改跳变。已经到期的deadline不是零复制/强制成功。CPU时钟变更必须由architecture hook保持该时间源连续性。

Device ID是稳定身份，generation由实例状态记录，禁止用数组位置伪装长期identity；Request ID在相关存活范围内唯一，硬件slot复用不能复用未释放请求的ID。Interface ID为16字节稳定契约标识，major决定兼容性，minor增加可选能力。

所有ID的0为无效。descriptor/resource/profile为32bit生成身份，Device/Session/Request为64bit身份，epoch为64bit配置代次；家族专用memory/master/bank ID可定义为32bit但不得改变这些公共ID。公共类型成员按自然对齐存储，u64在此契约中要求8字节对齐。

family_id为32bit专业接口族catalog键，数值表唯一在core02；NO_FAMILY=0仅表示内部provider无应用family，不是有效typed设备接口。module_id为32bit编译模块catalog键，固定表唯一在core04，0非法；不能拿实例descriptor_id、domain、Interface ID顺序当module/family身份。

每个静态canonical device同时给出完整64bit device_id与明确32bit descriptor_id。静态device_id为非0且最高bit0；静态descriptor_id为1..0x7FFFFFFF，同一description中一对一且唯一。Host生成器依据具名稳定节点与持久映射自动给出descriptor_id（用户不手填数字ID），生成的SoC配置数据必须显式承载此值，禁止从64bit截断、数组位置、接口domain或生成排序猜测；source-map/manifest记录最终对应关系。希望跨revision稳定的device/descriptor对保持显式值，不因内部表排序改变。

动态Device ID最高bit1，首值0x8000000000000001、递增至0xFFFFFFFFFFFFFFFE；全1保留。dynamic descriptor从0x80000000..0xFFFFFFFE单调有界allocator取得，全1保留；本启动内不复用已退役动态身份，即使payload资源已经归还。分配在core02同一注册事务记录device_id/descriptor_id/generation；仍有旧对象、snapshot、View、Request或lease时元数据必须保活。耗尽NoMemory，不截断device或重新指向活旧generation。private binding ID虽可同样高bit1，但为不同type/catalog空间，不能混作descriptor。重启清除所有运行引用后重建动态空间，不承诺跨重启稳定；静态映射由Host与registry共同校验，无关复用静态值前须所有旧引用清零。

resource_id在资源kind内唯一，跨kind可重号；通用引用使用8字节os_resource_key(kind,id)，不能丢kind。专业clock/IRQ等明确类别的API可使用该类别内resource_id。kind编码唯一引用platform02的资源catalog，Host ResourceKey是该C键的生成镜像，不建立另一空间。

os_device_open_options固定24字节、align8，abi offset0、deadline8、flags16、reserved20。它只携带公共打开权限与等待期限，专业配置由Host默认描述或typed factory初始选项提供；不塞void*config。Unknown、InterfaceRef和typed family视图共享本次Open的os_session_id与关闭状态，通用Open/QueryInterface及目录API唯一定义在core02。

os_submit_options固定32字节：abi offset0、deadline8、buffer_policy16、priority20、flags24、reserved28。buffer_policy固定 `OS_BUFFER_BORROW=0`、`OS_BUFFER_COPY_TX=1`；COPY_TX只用于家族明确支持的纯TX对象，RX/in-place或不支持的家族返回InvalidArgument/Unsupported，不改成Borrow。deadline是操作停止期限，不意味着Submit可以阻塞等待资源；Submit只尝试立即接纳，已过期则拒绝且零callback。priority固定DEFAULT=0、LOW=1、NORMAL=2、HIGH=3，由profile授权范围验证，不静默钳制。flags/reserved首版为0。家族可直接消费该类型，或在family-specific submit options中包含一个common成员；公共字段权威仍只有这里。

Open参数flags固定 `OS_OPEN_CONFIG_OWNER=0x0001` 与 `OS_OPEN_SHARED=0x0002`；前者申请该实例配置权，后者申请家族支持的共享会话，非法/不支持组合明确拒绝。普通打开不因此自动取得platform全局配置权。其它Open flags由家族在自己的高16bit范围定义，不能重定义公共位。

公共rate goal常量固定 `OS_RATE_GOAL_EXACT=1`、`OS_RATE_GOAL_CEILING=2`，0非法。各专业schema规定其rate单位和支持规则，Host FrequencyGoal用同一编码生成字段；Exact不能默默降速为Ceiling，Ceiling只约束最大实际值并服从该硬件能力。

公开可扩展结构头统一os_abi_header，size不足/major不兼容返回版本错误；已知前缀后的可选字段按minor/size识别。只读输入不得被backend偷偷改写。具体字段/offset由一个schema/generator拥有，并进行实际C调用验收；不建立第二份手工布局权威。

## 3.1 固定128bit接口ID catalog

SDK必须按本表生成只读os_interface_id常量，不在运行时从domain、类型名、路径、地址或hash推导。下面每组hex按从bytes[0]到bytes[15]列出，与CPU端序无关；major/minor仍由接口信息独立校验。前12字节是固定namespace，不是厂商/PLL或接口版本字段。

| 常量 | bytes[0..15]的固定hex |
|---|---|
| OS_INTERFACE_CAN | 6e 75 74 74 78 2e 74 79 70 65 64 00 00 00 00 01 |
| OS_INTERFACE_SPI | 6e 75 74 74 78 2e 74 79 70 65 64 00 00 00 00 02 |
| OS_INTERFACE_I2C | 6e 75 74 74 78 2e 74 79 70 65 64 00 00 00 00 03 |
| OS_INTERFACE_UART | 6e 75 74 74 78 2e 74 79 70 65 64 00 00 00 00 04 |
| OS_INTERFACE_GPIO | 6e 75 74 74 78 2e 74 79 70 65 64 00 00 00 00 05 |
| OS_INTERFACE_TIMER | 6e 75 74 74 78 2e 74 79 70 65 64 00 00 00 00 06 |
| OS_INTERFACE_PWM | 6e 75 74 74 78 2e 74 79 70 65 64 00 00 00 00 07 |
| OS_INTERFACE_ADC | 6e 75 74 74 78 2e 74 79 70 65 64 00 00 00 00 08 |
| OS_INTERFACE_DAC | 6e 75 74 74 78 2e 74 79 70 65 64 00 00 00 00 09 |
| OS_INTERFACE_SD_HOST | 6e 75 74 74 78 2e 74 79 70 65 64 00 00 00 00 0a |
| OS_INTERFACE_BLOCK | 6e 75 74 74 78 2e 74 79 70 65 64 00 00 00 00 0b |
| OS_INTERFACE_MTD | 6e 75 74 74 78 2e 74 79 70 65 64 00 00 00 00 0c |
| OS_INTERFACE_QSPI | 6e 75 74 74 78 2e 74 79 70 65 64 00 00 00 00 0d |
| OS_INTERFACE_FMC | 6e 75 74 74 78 2e 74 79 70 65 64 00 00 00 00 0e |
| OS_INTERFACE_NET | 6e 75 74 74 78 2e 74 79 70 65 64 00 00 00 00 0f |
| OS_INTERFACE_USB_HOST | 6e 75 74 74 78 2e 74 79 70 65 64 00 00 00 00 10 |
| OS_INTERFACE_USB_INTERFACE | 6e 75 74 74 78 2e 74 79 70 65 64 00 00 00 00 11 |
| OS_INTERFACE_USB_ENDPOINT | 6e 75 74 74 78 2e 74 79 70 65 64 00 00 00 00 12 |
| OS_INTERFACE_USB_DEVICE | 6e 75 74 74 78 2e 74 79 70 65 64 00 00 00 00 13 |
| OS_INTERFACE_DISPLAY | 6e 75 74 74 78 2e 74 79 70 65 64 00 00 00 00 14 |
| OS_INTERFACE_CAMERA | 6e 75 74 74 78 2e 74 79 70 65 64 00 00 00 00 15 |
| OS_INTERFACE_AUDIO | 6e 75 74 74 78 2e 74 79 70 65 64 00 00 00 00 16 |
| OS_INTERFACE_SENSOR | 6e 75 74 74 78 2e 74 79 70 65 64 00 00 00 00 17 |
| OS_INTERFACE_RTC | 6e 75 74 74 78 2e 74 79 70 65 64 00 00 00 00 18 |
| OS_INTERFACE_WATCHDOG | 6e 75 74 74 78 2e 74 79 70 65 64 00 00 00 00 19 |
| OS_INTERFACE_ENTROPY | 6e 75 74 74 78 2e 74 79 70 65 64 00 00 00 00 1a |
| OS_INTERFACE_CRC | 6e 75 74 74 78 2e 74 79 70 65 64 00 00 00 00 1b |

这27个ID是typed Query helper的当前完整catalog；新增接口分配新的明确记录并生成受控镜像，不能改现有字节。当前各接口major1/minor0，接口字段及typed helper权威在core02/对应family。IUnknown控制对象通过其直接C方法管理，不另猜未登记的接口ID。

## 4. 公共完成结果与C方法

```c
typedef struct {
  os_abi_header abi;
  _Alignas(8) os_request_id request_id;
  os_result result;
  uint32_t reserved;
} os_completion_header;

typedef struct {
  os_completion_header completion;
  uint32_t family_operation;
  uint32_t reserved;
} os_request_result;

os_result os_request_wait(os_request *request, os_deadline deadline,
                          os_request_result *out);
os_result os_request_get_result(os_request *request, os_request_result *out);
os_result os_request_cancel(os_request *request);
os_result os_request_wait_callbacks(os_request *request, os_deadline deadline);
os_result os_request_release(os_request *request);
os_result os_subscription_close(os_subscription *subscription, os_deadline deadline);
os_result os_subscription_release(os_subscription *subscription);
```

completion header大小32、字段offset为abi0/request_id8/result16/reserved28；request result大小40，family_operation offset32。u64字段按8字节边界排列，具体ABI静态检查这些大小/偏移，不把未对齐packed结构传给MCU。reserved输入/输出首版为0。family completion payload以此header开头，后续是CAN帧发送、SPI segment、block count等专业字段，不把一切完成量统一叫bytes。

Wait返回值说明“等待方法”结果，out.completion.result说明“专业操作terminal”结果：Wait成功可读到IO_ERROR terminal，不能混成传输成功。GetResult未完成返回Pending，不交付伪造terminal。out仅方法返回OK时交付有效terminal，其余保持不变；调用者先设置out.completion.abi为该输出容量与兼容版本。typed family查询方法验证family_operation并输出该family payload，不能从os_request_result强转得到任意专业结构。

family_operation编码为高16bit domain、低16bit该family的操作号；操作号在该domain内唯一，由对应模块分配，0无效。os_completion_header.result是冻结的专业terminal，retained flags在该不可变记录中为0；实时borrow/context状态由Wait/GetResult/WaitCallbacks方法返回的os_result.flags表达，避免callback派发使已发布terminal变化。

同步family方法与查询方法的返回层次固定不同：同步方法直接返回专业terminal `os_result`，专业out.completion.result与其code/domain/detail/PARTIAL一致；已经接纳的同步请求ID有效，进入请求前参数/能力错误则request_id=0、有效完成量为0。调用者提供可写且兼容的out时，方法初始化其专业结果和有效量；out本身无效时只返回参数/版本错误，不能写非法目标。Submit的返回只说明接纳。typed family GetResult与公共Wait同样返回查询状态，OS_OK表示取得terminal而非硬件成功；失败/Timeout查询不改out。Close/退订/WaitCallbacks返回屏障状态。任何家族不得自行交换这两级含义。

Cancel OK表示取消意图已接纳，必须Wait得到实际terminal；terminal后Cancel不改结果。Wait重复返回相同终态；Wait Timeout只限制等待，flags根据真实buffer/context状态返回。WaitCallbacks等待已预留的所有可靠终态接收者退出，即使terminal早已可读，context也可能尚未归还；无completion接收者时terminal后立即完成该屏障。

Release只有terminal且callback drain后成功，其余Busy，保留token/结果slot/必要引用，不覆盖结果。callback内Release同请求Busy，禁止等待自身drain；Release成功后handle失效。Subscription Close成功意味着没有后续callback/context访问；Timeout保留closing与context；Subscription Release未成功Close时Busy。

## 5. Session、引用与调用者责任

Generic DeviceOpen创建Unknown与一次Session，family Open是同一factory的typed便利入口，不另建硬件或第二Session。QueryInterface产生具名接口引用，typed Query helper校验身份/版本后提供family视图，同一Open的所有视图共享os_session_id、权限、I/O状态和关闭屏障；查询不reset设备，不增加一次独立Open。精确函数和ref规则以core02为权威。

Close成功停止/结算该Session I/O、排空相关callback并等待已发应用lease归还；不等待纯接口引用数量归零，避免自己持有Unknown/view却等待自身释放。等待Timeout保持Closing。Closing/Removed仍允许归还lease，禁止新Acquire。成功Close后接口引用仍可保留元数据但不能I/O，依core02允许的query继续使用；最终所有Unknown/interface/typed引用结束后才回收Session控制块。

非最后一个Unknown/interface/typed逻辑引用可在Session仍Open/Closing时Release，只撤销自己的引用，不强制整个Session关闭。最后一个可供调用者管理Session的逻辑引用只有Closed后才能Release成功，否则Busy且保留该引用；Request等内部引用不能被当作“有人会负责Close”的替代。typed Open在发布typed view后可释放factory临时Unknown引用，不触发Close或启动另一Session。

framework按Unknown、interface、typed view、Request、Subscription与lease真实存活关系持有引用，不要求每次发送重复AddRef。引用计数归core02/core05核心单一实现，backend不能自造第二套生命周期；当前模型提供本机接口发现/引用与Close语义，不引入远程COM/RPC。关闭与引用释放分别判断，不以只计引用数代替真实quiesce。

同步方法任何返回均结束其buffer借用，可在截止时间触发停止但为安全归还超过期限；严格等待预算用Submit/Wait。同步内部Request没有请求级completion，但可靠TX订阅仍需drain后回收token。Submit OK只接纳；普通Borrow到terminal，显式Copy-TX可按其成功复制契约早归还源；不因内部bounce隐式改变寿命。

## 6. 参数、线程与失败边界

所有count/length含单位，完整buffer范围、合法组合、真实能力与状态在进入硬件前检查；null只在方法明确许可时合法。typed handle编译期减少混用，打开时仍验证真实interface，C强转不成为权限证明。真实用户地址边界与数据完整性校验保留，不增加假想攻击者驱动的泛化防御。

应用callback默认dispatcher线程，query与非阻塞Submit允许，同步操作/Wait/WaitCallbacks/阻塞Close禁止并返回InvalidContext；ISR只做最小记录。callback函数/context到成功drain前有效，payload指针仅callback期间借用。接纳请求预留可靠completion状态，拒绝Submit零callback，成功/error/cancel/remove terminal每注册接收者一次。

失败Open/Submit不产生有效out handle；失败可能带有效partial进度时，专业文档明确out字段有效范围。copy/cache/quiesce阶段失败不能伪装borrow归还；必须由唯一生命周期owner维持可等待的实际状态。

## 7. 实施落点、能力、预算与验收

公共类型header拟定 `include/nuttx/typed/types.h`，Request/Subscription函数声明header为 `include/nuttx/typed/request.h`；这里拥有精确类型/数值/布局/公共签名，core05拥有行为状态机与实现 `drivers/typed/core/request.c`、`subscription.c`。API展示镜像只能逐字引用此签名，不能改参数或返回层次。编译SDK与OS后端均用C11 _Alignas/_Static_assert验证固定布局，不实际创建源码于本次设计交付。

公共类型和状态不按板宏改变layout；可选能力查询决定调用支持，禁用实例/家族不分配相关运行态。每产品预算显式限定Session、Request、Subscription、结果slot与派发容量，满时返回具名资源失败，不覆盖未Release终态。

验收：12字节结果和32/40字节完成头实际布局；size/version错配；typed打开错误家族；Wait成功与terminal失败分开；重复Wait结果稳定；terminal未drain Release Busy；WaitCallbacks Timeout两个retained flags准确；成功Close/退订后零回调；拒绝Submit零callback；结果slot只在Release后复用；普通file/socket/console FD未受硬件ABI改变影响。

## 8. ABI入口的实施算法与逐入口覆盖

本章只细化公共ABI处理；状态转换仍唯一在core05、对象身份仍唯一在core02。以下内部函数名是拟实施落点，不是新增公开API：`drivers/typed/core/abi.c`的`typed_abi_check_input`、`typed_abi_check_output`、`typed_result_make`；声明放`drivers/typed/core/internal/abi.h`。既有NuttX源码没有这些文件。`types.h`只存本模块类型和常量，`request.h`只存本模块七个公开函数声明，不能因core05引用而重复生成。

### 8.1 入口次序与输出提交

1. 先验证调用上下文。阻塞API在dispatcher/ISR返回InvalidContext，不登记取消/Close意图、不改变out；非阻塞API按其owner声明的上下文执行。
2. 验证必要参数、句柄类型和ABI。Flat模式要求调用者提供有效C对象，只验证非空、尺寸/对齐和具名字段，不扫描RAM判断任意地址是否“像句柄”；Protected模式在syscall bridge完成真实用户buffer范围和拷贝，之后内核使用受控handle表。不得在family内再做一套通用指针探测。
3. ABI major必须1；size至少覆盖该API声明的当前必需前缀。对当前1.0，固定公开结构必需前缀就是本文/owner声明的完整当前结构，不能仅8字节header就成功。输入高minor允许已知前缀，已知flags/reserved仍按当前规则检查；后续未知尾部不读取。输出只写当前已知字段，将abi写成当前结构size/1/0，调用者更大容器的尾部保持原值。
4. 检查count×element_size与offset+length的无溢出，再核对每一范围/能力/状态；所有单位取专业owner，零长度是否允许不由通用helper猜测。验证失败不得进入backend。
5. 查询采用“内部一致快照→一次提交已知输出字段”，在成功前不得逐字段改调用者out。Open/Submit在out指针本身有效且上下文允许后置*out=NULL，再尝试接纳；失败保持NULL。同步专业操作在合法out中先初始化request_id=0及专业有效量0，只有接纳成功才写有效ID；这是同步API的特殊规则，不套用到GetResult。
6. os_result始终完整初始化code/domain/flags/detail。无附加原因detail=0，核心产生的参数/状态错误domain=CORE，专业失败保持专业domain；flags只能从当前持有的对象事实计算。不可将errno绝对值或HAL枚举强塞code/detail。

查询输出在锁内复制到预留的小型快照或调用者内核输出区，再在受控边界交付；大型家族payload来自结果pool，不能在任务栈构造最大family union。Protected copy-out失败不撤销已经发生的硬件终态；Open/Submit bridge须在接纳前保证输出handle槽及投递资源可提交，避免接纳后把唯一token遗失。

### 8.2 公共入口覆盖与实例验收

| 精确公开入口 | 实施路由与必须校验 | 提交结果/失败后状态 |
|---|---|---|
| os_request_wait | request.c wait；ABI输出→core05终态predicate与绝对deadline | OK提交冻结结果；Timeout不改out且不取消Request |
| os_request_get_result | request.c result；handle、ABI、acquire读取Terminal | Pending不改out；Terminal专业失败仍返回查询OK |
| os_request_cancel | request.c cancel；handle、非ISR；core05仲裁 | 返回接纳意图OK；终态后幂等，不改冻结结果 |
| os_request_wait_callbacks | request.c drain；普通线程，终态且receiver引用0 | Timeout保留对象与真实flags；OK归还context |
| os_request_release | request.c release；独占caller handle，终态且drained | Busy保留全部；OK撤token、归还slot |
| os_subscription_close | subscription.c close；先上下文→core05退订屏障 | Timeout留Draining；InvalidContext不改Active |
| os_subscription_release | subscription.c release；Inactive及零派发引用 | Busy不消耗引用；OK失效且pool归还 |

ABI专用验收输入与确定结果：将40B RequestResult容量改为32B，GetResult返回VersionMismatch，原40B所有字节不变；同一已终态IO_ERROR请求连续两次Wait均查询OK且专业结果逐字段相同；Terminal后阻住callback，GetResult返回CONTEXT_RETAINED但冻结completion的retained位仍0；额外8B输出尾部填标记，成功查询只更新已知40B；major2失败零backend调用；输入未知reserved位失败零接纳。以上是实施后必须执行的验收规范，本设计阶段不声称已测试。
