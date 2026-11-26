# 平台资源 Provider 专业 C 契约

Contract version：1.0。状态：产品设计候选，尚未批准实施。

## 1. 职责、单源与使用权限

本模块唯一拥有 clock、reset、pin、IRQ、power domain、regulator 的规范 typed 配置记录、能力、实际观察、backend ops 与注册函数。设备树绑定将字段生成这些记录或解析为相同记录；[设备树模块](../platform/02-device-tree-dynamic-config.md)只管理 binding ID、来源、span 与引用，不再手写第二份专业布局。公共ABI/资源ID/epoch来自[core01](01-c-api-contract.md)，lease/依赖回滚来自[core06](06-resource-startup-pm.md)。DMA/memory专业接口与内存报告引用[platform01](../platform/01-memory-master-dma.md)，不在此重写。

所有函数属于内核 Port SDK，应用不能直接Apply绕过资源/停机屏障。startup、PM与平台配置事务是唯一调用者；普通家族可Observe或申请lease，不直接改时钟、复位和电源。BSP只报告真实能力、执行准备好的typed参数并返回actual状态。所有配置均先只读preflight/prepare，再按依赖执行，再observe验证；成功HAL返回不能代替实际ready。

`os_provider`与生命周期ops来自core06；下面固定存储字段使用uint32_t/u64，枚举只用于常量编码。所有可扩展记录以公共os_abi_header开头；各reserved输入输出为0。descriptor输入指针借用到函数返回；需要跨调用使用的配置由各执行事务持有其当代snapshot/frame，PIN注册不永久pin初代snapshot或保存pins pointer，详§4；ops表必须存ROM或保持有效到该provider全部引用结束。数值、单位与可选能力均明示，不让实施者另发明config blob。

```c
typedef uint32_t os_clock_output_id;
typedef struct os_provider_transaction os_provider_transaction;
typedef struct os_irq_context os_irq_context;
void *os_provider_backend_context(os_provider *provider);
```

provider transaction是平台协调器内部发出的不可伪造opaque执行资格，绑定epoch、受影响依赖闭包及阶段。没有有效token，所有mutating ops返回OS_PERMISSION_DENIED且不碰硬件。启动token允许初始化尚未发布的图；运行token只在受影响请求/lease/callback达到所需quiesce且预检成功后发出。不是应用接口，不新增平台配置owner第二权威。

各register的backend_context仅为厂商私有硬件实例上下文，合法provider的os_provider_backend_context返回注册时同一地址；它不承载专业配置或任意操作包。BSP将其转换为自己的实例类型取得寄存器基址/HAL instance，不通过全局last_instance。上下文须由BSP静态存储或保持到shutdown成功且所有provider引用结束，框架不free该地址；NULL仅当对应backend无需上下文时许可。非法provider属于SDK使用错误，由框架入口校验，不提供应用调用。typed descriptor与ops仍是公开Port契约，backendcontext不替代它们。

## 2. Clock 的芯片无关目标、输出与准备计划

公共框架只理解clock节点、稳定output ID、parent依赖、目标Hz与容差、启停、父源选择和实际观察。芯片内部乘分频、寄存器编码与物理输出端口不属于公共schema；这些算法和限制由SoC clock driver的私有binding与prepared plan拥有，board BSP只登记实例/报告状态并转发实际操作。

```c
enum { OS_CLOCK_RUNTIME_REQUESTED = 1 };
typedef struct os_clock_prepared_plan os_clock_prepared_plan;

typedef struct {
  os_abi_header abi;
  os_resource_id resource_id;
  os_clock_output_id source_output_id;
  os_resource_id power_id;
  uint32_t enabled;
  uint64_t ready_timeout_ns;
  uint32_t output_first;
  uint32_t output_count;
  uint32_t apply_flags;
  uint32_t reserved;
} os_clock_switch_plan;

typedef struct {
  os_abi_header abi;
  os_clock_output_id output_id;
  os_resource_id clock_id;
  uint64_t desired_hz;
  uint32_t tolerance_ppm;
  uint32_t enabled;
} os_clock_output_desc;
```

os_clock_switch_plan是规范目标记录，名称中的plan不表示寄存器执行计划。资源身份、requested parent及每个output目标是单源；二进制/typed静态输入和framework均消费同一记录。真正硬件计划只存在opaque os_clock_prepared_plan，不能由公共framework cast/序列化/重新计算。

规范record布局：os_clock_switch_plan为48byte、对齐8，offset abi0/resource_id8/source_output_id12/power_id16/enabled20/ready_timeout_ns24/output_first32/output_count36/apply_flags40/reserved44；os_clock_output_desc为32byte、对齐8，offset abi0/output_id8/clock_id12/desired_hz16/tolerance_ppm24/enabled28。SDK与generator对拍这些布局，不保留上一草稿的芯片内部字段。

| 字段 | 单位/引用契约 |
|---|---|
| resource_id/clock_id | clock逻辑provider节点32bit身份；不是寄存器地址或硬件端口 |
| output_id | 非零stable32bit输出身份，不是数组index或厂商输出编码 |
| source_output_id | 选中的真实parent output；无parent源节点为0，候选来源由能力声明 |
| power_id | 必需电源域ID；无依赖可0，非零须存在 |
| enabled/apply_flags | 32bit 0/1、首版仅RUNTIME_REQUESTED位 |
| desired_hz | 64bit期望输出Hz，非零；只是目标，不宣称硬件一定能达到 |
| ready_timeout_ns | 64bit实际ready等待上限ns，非零 |
| tolerance_ppm | 32bit最大允许偏差ppm，0要求达到精确目标 |
| output_first/output_count | snapshot内output数组span，不能用span位置充当ID |

CPU root、bus和外设kernel clock消费output_id，consumer只获取output对应clock lease。节点提供输出，不提供应用可操作的内部硬件接口；节点/output身份不能碰撞。source依赖边参与cycle与quiesce闭包检查。具有多个独立parent选择点的clock controller可提供多个逻辑provider节点并共享同一SoC driver实例，真实控制器级冲突由该driver prepare验证。公共框架不假设具体时钟合成方式。

```c
enum {
  OS_CLOCK_CAP_SET_RATE = 1,
  OS_CLOCK_CAP_SELECT_PARENT = 2,
  OS_CLOCK_CAP_CRITICAL_SWITCH = 8,
  OS_CLOCK_CAP_DISABLE = 16,
  OS_CLOCK_CAP_ENABLE = 32,
  OS_CLOCK_CAP_SELF_STARTED = 64,
  OS_CLOCK_CAP_ALWAYS_ON = 128,
  OS_CLOCK_CAP_FIXED_RATE = 256
};
enum { OS_CLOCK_APPLY_BOOT = 1, OS_CLOCK_APPLY_RUNTIME = 2,
       OS_CLOCK_CONFIG_RESET_FACTORY = 4 };

typedef struct {
  os_abi_header abi;
  os_clock_output_id output_id;
  uint32_t flags;
  uint64_t minimum_rate_hz;
  uint64_t maximum_rate_hz;
  const os_clock_output_id *parents;
  uint32_t parent_count;
  uint32_t apply_phase_mask;
} os_clock_capabilities;

typedef struct {
  os_abi_header abi;
  os_clock_output_id output_id;
  uint32_t ready;
  uint64_t actual_hz;
  os_clock_output_id source_output_id;
  uint32_t enabled;
  os_result status;
  uint32_t reserved;
} os_clock_observed;

typedef struct {
  os_abi_header abi;
  os_result (*initialize)(os_provider *);
  os_result (*shutdown)(os_provider *);
  os_result (*get_capabilities)(os_provider *, os_clock_output_id,
                                os_clock_capabilities *out);
  os_result (*prepare)(os_provider *, os_epoch source_epoch,
                       const os_clock_switch_plan *goal,
                       const os_clock_output_desc *outputs,
                       uint32_t output_count,
                       const os_clock_private_config *candidate_config,
                       os_clock_prepared_plan **out);
  os_result (*apply)(os_provider *, os_provider_transaction *,
                     os_clock_prepared_plan *plan);
  os_result (*observe)(os_provider *, os_clock_output_id,
                       os_clock_observed *out);
  os_result (*release_plan)(os_provider *, os_clock_prepared_plan *plan);
} os_clock_provider_ops;

os_result os_clock_provider_register(const os_clock_switch_plan *descriptor,
                                     const os_clock_output_desc *outputs,
                                     uint32_t output_count,
                                     const os_clock_provider_ops *ops,
                                     void *backend_context, os_provider **out);
```

capability rate范围单位Hz，是BSP/SoC driver报告的输出共通范围；范围内不表示任何任意频率都可实现。支持组合、量化、共享输出关系和实际精度由prepare判断，不由公共框架解内部硬件算法。固定频率输出min=max且不声明SET_RATE；不可关的输出无DISABLE；无可选parent可令parent_count=0/parents=NULL，其source仍由目标图中固定边约束。parent数组稳定存储至provider全部引用结束，规范化时复制小元数据。

不假定芯片有软件可配置的时钟生成电路：出厂或复位硬件已启用且首指令前Ready的源声明SELF_STARTED，固定频率声明FIXED_RATE，不能关断声明ALWAYS_ON。SELF_STARTED不自动表示频率固定；能力独立报告。该类provider可以只实现get_capabilities/observe；initialize/shutdown可NULL表示无软件初始化/销毁动作，prepare/apply/release_plan全部NULL表示不可变，不允许fake-success空函数。框架注册后直接Observe已稳定源，匹配goal即取得lease，不以“初始化时钟”作为所有启动必经步骤；目标变化且无能力返回OS_UNSUPPORTED。

apply_phase_mask是bit集合：BOOT允许运行OS启动阶段配置，RUNTIME允许协调运行重配，RESET_FACTORY仅说明改变目标需外部出厂/复位配置，不是OS可以执行的phase。仅RESET_FACTORY可改的目标与当前actual不匹配时返回OS_UNSUPPORTED/detail=CLOCK_REBOOT_REQUIRED，保持actual，不写芯片option、不给runtime偷偷升级成reset action。支持SET_RATE/SELECT_PARENT/ENABLE/DISABLE任一软件变更能力且BOOT/RUNTIME有适用phase时，prepare/apply/release_plan三个方法必须全部存在；未声明的enable/disable不得调用。初始化可选仅为SoC私有软件context准备，不能作为框架假定硬件可改的证据。

apply_phase_mask是运行是否可改的唯一权威，不再另放RUNTIME_SWITCH能力位。flags仅声明操作/固有属性与critical执行要求；未定义bits（包括bit0x0004）首版为0。goal output_count至少1且不超产品预算、enabled仅0/1；disabled节点不得含enabled输出，enabled消费者不得引用disabled输出；cap min/max非零且min<=max。参数组合预检不能静默钳制目标频率或换parent。

最后逻辑lease释放时ALWAYS_ON保持实际运行，仅归还逻辑引用；无DISABLE也不会假装关gate。共享、多节点、多输出仅按IDgraph与driver能力协调，不限制clock provider数量、生成电路种类或输出个数。总共输出目标不变且已Observe匹配时允许无硬件Apply；已有report不匹配不能伪造空Apply成功。

prepare是side-effect-free只读计算：验证epoch、输出目标、private binding版本/字段及真实芯片限制，生成有界SoC-owned opaque计划。输入借用只到prepare返回；计划持有受控snapshot/provider引用或复制必要小数据，不在任务栈放大buffer。无容量OS_NO_MEMORY，非法目标OS_INVALID_ARGUMENT，不可实现OS_UNSUPPORTED，共享目标冲突OS_CONFIG_CONFLICT；失败out=NULL，无硬件改动。每个产品配置明确prepared plan上限；它不替代生命周期层Request。

candidate_config是[core03](03-bsp-porting.md)唯一定义的SoC typed opaque配置，NULL表示使用默认/无需私有选项。平台Loader通过已编译binding decoder从候选私有scalar选项建立深复制配置；配置不借用snapshot/options/backing字节，snapshot拥有其attachment引用。协调器从同代候选`clocks[boot_action.parameter]`取goal；仅存在同clock node的private attachment时按其独立defaults index调用[platform02](../platform/02-device-tree-dynamic-config.md)的os_platform_snapshot_get_clock_private_config取得borrowed配置，否则candidate_config=NULL。无prepare的immutable/self-started provider只Observe匹配，不调用空ops；有prepare时传可空config。goal index不冒充private default index，不能从goal指针反推snapshot或用旧现役配置代替候选。SoC driver按binding身份读取自己的已验证配置，通用框架不cast解析。

prepare成功计划通过core03 config acquire持有配置引用（或在其受控计划内复制必要小值），直到release_plan结束归还；输入borrowed goal/output/candidate_config只借到prepare返回，snapshot删除不会提前撤销计划已取得的独立config引用。config只拥有深复制SoC私有数据，不反向持snapshot/options，所以snapshot attachment与plan同时持config不形成引用环。精确decoder/config/acquire/release/get_private接口由core03唯一拥有，本模块不复制第二布局。

private字段的格式、版本、范围、算法和硬件限制由SoC binding validator/driver单源负责，static/DTB路径调用同一validator；通用框架检查容量、引用与身份，最终仍核对public目标和actual。不向公共Apply传任意void操作包，不靠字段名字符串推断算法。准备失败立即归还临时引用且out=NULL，无硬件副作用。
平台协调器执行：prepare所有影响节点 →完整闭包quiesce →按依赖apply opaque计划 →observe全部输出 →验证enabled/ready、actualHz在desired容差内 →发布epoch →release_plan。clock启停由goal.enabled/output.enabled表达，set-rate由desired_hz表达，parent选择由source_output_id表达；三者统一一次准备/激活，不能直接绕过事务改频。apply只接受由同provider/epoch生成且未release的计划及有效transaction；旧epoch或跨provider计划拒绝。

运行critical切换由[架构安全hook](03-bsp-porting.md)消费已prepared opaque计划，公共architecture/framework不展开私有硬件步骤；直接apply该critical计划而未处在安全hook上下文返回OS_INVALID_CONTEXT。SoC driver在hook内部执行其专用顺序。apply失败必须Observe真实状态再按同样机制prepare原目标并恢复；不能把保存的旧descriptor直接当硬件已还原。release_plan仅在未apply或执行/观察/恢复已结束、无critical执行引用时成功，余下OS_BUSY；释放不修改硬件，成功后opaque handle失效。
Host source/program/goal的精确编写面唯一见[Host §2.2](../tooling/01-host-platform-config-compiler.md)。真实FrameworkTransaction节点才prepare/apply；NativeStartup-owned CPU/PLL程序在[core03 §1.2](03-bsp-porting.md)reset时执行一次，后续provider仅核compiled expected身份/值并Observe其实际source/dividers/ready。H723 FMC取PLL1Q逻辑lease不授权启动/重配祖先，disabled FMC不移除CPU必需startup程序。真正fixed/self-started无需任何假program/apply；运行改变early owner为Unsupported/reboot-required且零硬件写。

## 3. Reset Provider

```c
typedef struct {
  os_abi_header abi;
  os_resource_id resource_id;
  os_resource_id clock_output_id;
  uint32_t reserved;
  uint32_t flags;
  uint64_t minimum_pulse_ns;
} os_reset_descriptor;
enum { OS_RESET_SHARED = 1, OS_RESET_PULSE_SUPPORTED = 2 };

typedef struct {
  os_abi_header abi;
  uint32_t can_assert;
  uint32_t can_pulse;
  uint64_t minimum_pulse_ns;
  uint64_t maximum_pulse_ns;
} os_reset_capabilities;

typedef struct {
  os_abi_header abi;
  uint32_t asserted;
  uint32_t observable;
  os_result status;
  uint32_t reserved;
} os_reset_observed;

typedef struct {
  os_provider_lifecycle_ops lifecycle;
  os_result (*get_capabilities)(os_provider *, os_reset_capabilities *out);
  os_result (*set_asserted)(os_provider *, os_provider_transaction *,
                            uint32_t asserted);
  os_result (*pulse)(os_provider *, os_provider_transaction *, uint64_t duration_ns);
  os_result (*observe)(os_provider *, os_reset_observed *out);
} os_reset_provider_ops;

os_result os_reset_provider_register(const os_reset_descriptor *,
                                     const os_reset_provider_ops *, void *backend_context, os_provider **out);
```

resource_id是逻辑reset身份；物理reset线/寄存器映射只在SoC binding私有记录中，公共框架不解释；clock_output_id为所需输出ID，允许无依赖0；flags仅上述位。set_asserted输入仅0/1，pulse时长在能力范围并不小于descriptor minimum。shared reset的assert/pulse需要完整consumer闭包独占且已停止；普通设备初始化只能申请deassert lease，不允许无声复位另一个Session。不能读回的硬件observable=0，报告该ops已确认的受控状态，不把无法确认硬件写成observable=1。pulse非必需，能力不支持时返回OS_UNSUPPORTED；set_asserted/observe必需。 FMC首次controller init需要的pulse由[platform02 §3.4.1](../platform/02-device-tree-dynamic-config.md)已选binding65550的FMC_INIT_RESET role2显式授权，不能因OS_RESET_PULSE_SUPPORTED/can_pulse自动触发；父资源Ready、完整shared consumer闭包独占停机、无live外RAM引用后，Core06现有resource_graph事务的私有BOOT_PULSE阶段才可调用本ops。时长取max(descriptor.minimum_pulse_ns,caps.minimum_pulse_ns)且<=caps.maximum_pulse_ns，先核flags/can_pulse/非NULL ops/同frame，再一次pulse并Observe deasserted/ready，失败不准FMC configure。一般RESET enable只deassert，绝不隐式pulse。

## 4. Pin State Provider

```c
enum { OS_PIN_PULL_NONE = 0, OS_PIN_PULL_UP = 1, OS_PIN_PULL_DOWN = 2 };
enum { OS_PIN_DRIVE_PUSH_PULL = 1, OS_PIN_DRIVE_OPEN_DRAIN = 2 };
enum { OS_PIN_STATE_ACTIVE = 1, OS_PIN_STATE_SLEEP = 2 };

typedef struct {
  uint32_t pin_id;
  uint32_t function_id;
  uint32_t pull;
  uint32_t drive;
  uint32_t slew_id;
  uint32_t output_initial;
  uint32_t flags;
  uint32_t reserved;
} os_pin_setting;

/* Canonical option block：无pointer；settings_offset相对该block起点。 */
typedef struct {
  os_abi_header abi;
  os_resource_id resource_id;
  uint32_t state;
  uint32_t shared_identical;
  uint32_t settings_offset;
  uint32_t settings_count;
  uint32_t reserved;
} os_pin_state_options;

/* PIN_STATE binding4唯一pointerfree RESOURCE root；两个span均相对整个pair block。 */
typedef struct {
  os_abi_header abi;
  os_pin_state_options active;
  uint32_t has_sleep;
  os_pin_state_options sleep;
} os_pin_state_pair_options;

/* Runtime materialized view：不存盘，不放入canonical option_bytes。 */
typedef struct {
  os_abi_header abi;
  os_resource_id resource_id;
  uint32_t state;
  const os_pin_setting *pins;
  uint32_t pin_count;
  uint32_t shared_identical;
} os_pin_state_descriptor;

typedef struct {
  os_abi_header abi;
  uint32_t supports_readback;
  uint32_t supports_sleep;
  uint32_t maximum_pin_count;
  uint32_t reserved;
} os_pin_capabilities;

typedef struct {
  os_abi_header abi;
  uint32_t state;
  uint32_t verified;
  os_result status;
  uint32_t reserved;
} os_pin_observed;

typedef struct {
  os_provider_lifecycle_ops lifecycle;
  os_result (*get_capabilities)(os_provider *, os_pin_capabilities *out);
  os_result (*preflight)(os_provider *, const os_pin_state_descriptor *);
  os_result (*apply)(os_provider *, os_provider_transaction *,
                     const os_pin_state_descriptor *);
  os_result (*observe)(os_provider *, os_pin_observed *out);
} os_pin_provider_ops;

os_result os_pin_provider_register(const os_pin_state_descriptor *active,
                                   const os_pin_state_descriptor *sleep,
                                   const os_pin_provider_ops *, void *backend_context, os_provider **out);
```

pin_id是非零稳定pin身份；function_id/slew_id为已注册binding的逻辑能力ID，无固定端口bank、引脚编号或复用功能编码上限。物理bank/pin/寄存器映射和厂商常量属于SoC driver私有字段；公共框架按身份、共享冲突和能力检查，不解析该映射；output_initial是0/1，仅output功能生效，flags首版0。pull/drive字段用上述固定编码；slew_id表示芯片速度等级而非虚构统一Hz。pin_count非零且不超过cap，shared_identical仅0/1；可共享必须所有字段相同并且硬件binding声明允许。active必需，sleep可NULL表示无sleep能力；不支持sleep的系统PM选择保留active或拒绝该深睡状态，不能凭默认值改pin。apply先占有冲突组，再按产品glitch-safe顺序设置输出值/模式；失败observe如实标未验证，资源仍retained到恢复。

`os_pin_state_options`固定32byte、对齐4：abi0/resource_id8/state12/shared_identical16/settings_offset20/settings_count24/reserved28；`os_pin_setting`固定32byte、对齐4，八个uint32字段offset0至28。binding4的**唯一**RESOURCE root是`os_pin_state_pair_options` `SourceKey(0,2004)`，不是两个resource/option block；原`os_pin_state_options` `SourceKey(0,1235)`作为active/sleep共用NESTED定义，pin setting仍`(0,1233)`。pair的FieldId1=abi→(0,5)、2=active→(0,1235)、3=has_sleep(u32)、4=sleep→(0,1235)，不手写core slice局部号。field2和4的`settings_offset`都以**整个pair option block首字节**为spanBase；两个pin数组各自checked范围/4B对齐、不覆盖pair头且互不覆盖。`has_sleep`只能0/1：为0时sleep嵌套struct**全字节零**，不走其ABI/list校验、不建sleep view；为1时完整核sleep ABI/state/count/list，resource_id与active相同、state=SLEEP、count>0并需compiled supports_sleep。active必在、state=ACTIVE、count>0；两态共同由专业validator核shared_identical与pad/group冲突，可复用同一pin_id但不共享未声明硬件。C/DTB从同一pair schema投影，不能把view指针存盘。

Load对每个(binding4,resource_id)只建一个snapshot-owned pair slot，内嵌active与可选sleep两个`os_pin_state_descriptor`并深复制各自immutable`os_pin_setting[]`；两descriptor与两个数组都计入该代`SnapshotBytes`。已有公开`os_platform_snapshot_get_pin_state(snapshot,id,out)`只返回pair的ACTIVE，保持原调用语义；provider/PM用内核私有按state选择器从**同一snapshot/frame slot**取ACTIVE或SLEEP，无SLEEP返回Unsupported且不改out。这个私有名字只是实施示意，不新增公开getter/API。boot/switch/sleep/恢复的preflight/apply/observe持对应frame到动作、旧plan与callback安全drain；不能从注册时的初代pointer重取后代配置。

`os_pin_provider_register(active,sleep,ops,context,out)`公开签名不变。注册调用窗口只借入两view作resource ID/state/cap/ops校验，成功后保存稳定backend context/静态身份，**不永久pin初代snapshot或保留pins pointer**；传入的snapshot在调用返回后仍由原owner管理，运行事务各自持其当代frame。旧frame若有未完成plan/consumer，由它们自己的引用保活。Load失败不留view，两个state都不让运行态pointer混入canonical bytes；静态C与DTB逐字段对拍同一pair。

Pin logical/function/electrical记录由SoC语义route `.def` +同.o HAL/CMSIS numeric probe + Board单一C# wiring同代生成；native provider消费同generation的selected native selection并Observe，不能用旧固定Board39表覆盖neutral目标。Host importer格式归Host §15.1.1；本页继续独占PIN pair/ACTIVE/SLEEP、共享一致、glitch-safe顺序与寿命。

## 5. IRQ Provider

```c
enum { OS_IRQ_EDGE_RISING = 1, OS_IRQ_EDGE_FALLING = 2,
       OS_IRQ_LEVEL_HIGH = 3, OS_IRQ_LEVEL_LOW = 4 };

typedef struct {
  os_abi_header abi;
  os_resource_id resource_id;
  uint32_t interrupt_id;
  uint32_t trigger;
  uint32_t priority;
  uint32_t cpu_index;
  uint32_t shared;
} os_irq_descriptor;

typedef struct {
  os_abi_header abi;
  uint32_t priority_count;
  uint32_t cpu_count;
  uint32_t trigger_mask;
  uint32_t supports_shared;
} os_irq_capabilities;

typedef struct {
  os_abi_header abi;
  uint32_t enabled;
  uint32_t active_handlers;
  uint32_t pending;
  uint32_t priority;
  os_result status;
  uint32_t reserved;
} os_irq_observed;

typedef void (*os_irq_kernel_handler)(os_irq_context *context);
typedef struct {
  os_provider_lifecycle_ops lifecycle;
  os_result (*get_capabilities)(os_provider *, os_irq_capabilities *out);
  os_result (*bind)(os_provider *, os_provider_transaction *,
                    const os_irq_descriptor *, os_irq_kernel_handler,
                    os_irq_context *);
  os_result (*mask)(os_provider *, os_provider_transaction *);
  os_result (*unmask)(os_provider *, os_provider_transaction *);
  os_result (*drain)(os_provider *, os_deadline deadline);
  os_result (*observe)(os_provider *, os_irq_observed *out);
} os_irq_provider_ops;

os_result os_irq_provider_register(const os_irq_descriptor *,
                                   const os_irq_provider_ops *, void *backend_context, os_provider **out);
```

interrupt_id是平台稳定中断身份，由架构IRQ driver映射实际controller/vector，公共层不规定其硬件编码；priority是OS逻辑优先级0最高、范围[0,priority_count)，由IRQ driver映射其硬件优先级，不规定位数或方向，不静默截断；cpu_index从0计数，shared仅0/1，trigger_mask位N对应trigger码N。bind在masked且旧handler已drain时完成，不在ISR改callback；context是内核注册的opaque对象，不是用户回调context。mask只禁止未来进入，不证明已执行handler退出；drain只有active_handlers=0且旧handler不可再触及对象才成功，Timeout保留IRQ及父资源引用。unmask必须backend运行态准备完成。pending清除由具体family IRQ handler按硬件语义执行，provider不任意吞掉有效设备事件。所有方法必需。

Host `InterruptInput.Connect/InterruptSettings/InterruptOverride`只声明本页logical priority0最高、单一cpu_index、trigger/shared；精确签名归[Host §2.3](../tooling/01-host-platform-config-compiler.md)。SoC/native handler metadata同时声明真实fixed/programmable范围与OS ingress/wakeup允许优先级/CPU政策，Host取交集、native bind再次核后才unmask。缺metadata不能宣称该执行path可用，不能因NVIC位数允许就默认所有优先级可调用OS。共享line的CPU/priority/trigger/shared-controller政策必须一致且真实demux编入；DMA handler IRQ另按实际连接单独配置，不随外设IRQ暗改。应用callback仍由core dispatcher/worker，不是ISR，不存入配置。

## 6. Power Domain 与 Regulator

power domain负责芯片供电/时钟域状态及retention；regulator负责真实电压轨、电压范围和稳定时间，二者是不同provider节点，图边表达依赖，不能把二者合成模糊power_id。

```c
enum { OS_POWER_OFF = 1, OS_POWER_RETENTION = 2, OS_POWER_ON = 3 };
typedef struct {
  os_abi_header abi;
  os_resource_id resource_id;
  os_resource_id parent_id;
  os_resource_id regulator_id;
  uint32_t initial_state;
  uint32_t retention_required;
  uint32_t reserved;
  uint64_t ready_timeout_ns;
} os_power_domain_descriptor;

typedef struct {
  os_abi_header abi;
  uint32_t state_mask;
  uint32_t preserves_memory;
  uint64_t minimum_transition_ns;
} os_power_domain_capabilities;

typedef struct {
  os_abi_header abi;
  uint32_t state;
  uint32_t ready;
  uint32_t memory_preserved;
  uint32_t reserved;
  os_result status;
  uint32_t reserved2;
} os_power_domain_observed;

typedef struct {
  os_provider_lifecycle_ops lifecycle;
  os_result (*get_capabilities)(os_provider *, os_power_domain_capabilities *out);
  os_result (*preflight)(os_provider *, uint32_t requested_state);
  os_result (*set_state)(os_provider *, os_provider_transaction *,
                         uint32_t requested_state, os_deadline deadline);
  os_result (*observe)(os_provider *, os_power_domain_observed *out);
} os_power_domain_provider_ops;

os_result os_power_domain_provider_register(const os_power_domain_descriptor *,
    const os_power_domain_provider_ops *, void *backend_context, os_provider **out);

typedef struct {
  os_abi_header abi;
  os_resource_id resource_id;
  os_resource_id parent_id;
  uint32_t minimum_uv;
  uint32_t maximum_uv;
  uint32_t initial_uv;
  uint32_t initially_enabled;
  uint64_t startup_delay_ns;
  uint64_t ready_timeout_ns;
} os_regulator_descriptor;

typedef struct {
  os_abi_header abi;
  uint32_t minimum_uv;
  uint32_t maximum_uv;
  uint32_t step_uv;
  uint32_t can_disable;
  uint32_t can_change_while_enabled;
  uint32_t supports_readback;
  const uint32_t *supported_uv;
  uint32_t supported_uv_count;
  uint32_t reserved;
} os_regulator_capabilities;

typedef struct {
  os_abi_header abi;
  uint32_t enabled;
  uint32_t ready;
  uint32_t actual_uv;
  uint32_t verified;
  os_result status;
  uint32_t reserved;
} os_regulator_observed;

typedef struct {
  os_provider_lifecycle_ops lifecycle;
  os_result (*get_capabilities)(os_provider *, os_regulator_capabilities *out);
  os_result (*preflight)(os_provider *, uint32_t requested_uv,
                         uint32_t enabled);
  os_result (*set_voltage)(os_provider *, os_provider_transaction *,
                           uint32_t requested_uv, os_deadline deadline);
  os_result (*set_enabled)(os_provider *, os_provider_transaction *,
                           uint32_t enabled, os_deadline deadline);
  os_result (*observe)(os_provider *, os_regulator_observed *out);
} os_regulator_provider_ops;

os_result os_regulator_provider_register(const os_regulator_descriptor *,
    const os_regulator_provider_ops *, void *backend_context, os_provider **out);
```

parent/regulator_id可0表示不存在依赖；非零必须有正确binding及live lease。initial_state为上述状态，retention_required及所有bool字段仅0/1；state_mask位N对应state码N。preserves_memory与observed memory_preserved分别表示能力/真实本次保存结果，不能只靠“处于RETENTION”就保证SDRAM数据。memoryprovider还须验证self-refresh等专业条件。

电压单位一律µV、时间ns，min<=initial<=max。支持均匀可调范围时step_uv非零、supported_uv_count=0；支持离散或非均匀电压时step_uv=0、supported_uv指向非空严格递增的µV表，所有值位于min/max内。二者互斥，能力表存活到provider全部引用结束；不以统一步长假设限制所有芯片。固定电压轨min=max、单元素表，不暗示可调。preflight验证所有共享consumer电压区间交集、芯片性能档与clock频率限制。不能关断的rail can_disable=0；set_enabled(0)返回OS_UNSUPPORTED。升频先提高电压并等待稳定，降压先降频；standby/suspend按依赖逆序。ready_timeout约束真实稳定等待，startup_delay为最少延时，delay到了不必然ready。电压读取不支持时verified=0，actual_uv为受控写入名义值；不能宣称真实测量。set方法失败后Observe仍可报告当前enabled/ready/uv，恢复不能只把旧descriptor写回软件。

## 7. 注册、失败、线程与生命周期契约

Clock按第2节能力决定initialize/shutdown/prepare/apply/release_plan是否存在，仅get_capabilities/observe无条件必选；不变时钟不注册空变更方法。其它各ops表实际声明的get_capabilities/preflight/observe项均为必选；reset和IRQ没有preflight方法，其只读预检由框架依据typed descriptor、caps、共享与资源图执行，不新增空method，真实set/bind后仍须Observe确认。除reset pulse及具体cap明确拒绝的动作外，其它已声明方法指针不能NULL。编译裁剪不注册不存在provider，不以巨大空ops凑全支持。六个register验证abi/callback表/ID一致/容量，只有成功输出合法provider；失败out=NULL，无硬件副作用。注册只能startup或DT事务实例建立阶段执行，不能在应用callback/ISR执行，注册不等于enable。

可软件管理provider按core06 lifecycle：注册 →需要时initialize（父lease已取得）→只读preflight/prepare期望配置 →apply/set/bind →observe验证 →发布consumer Ready；clock按第2节能力规则，自启动不可变源直接Observe验证目标，无初始化/Apply必要。关闭先consumer quiesce、IRQ mask/drain，再执行有能力的disable/shutdown，最后父lease；always-on仅归还逻辑引用。复位顺序为source/power Ready →assert（如bootdescriptor要求且合法）→专业clock/pin配置 →deassert →设备initialize →IRQ unmask。不能对shared活跃consumer无声assert。

get/preflight/prepare/observe在内核工作线程或非阻塞查询路径执行，不调用应用、不malloc；只读query不能等锁相。apply/set/pulse/drain/lifecycle在协调worker执行，不在ISR/dispatcher。callback想重配只能通知管理服务，由该服务Acquire平台owner并Load/Activate。返回OS_INVALID_CONTEXT时不先改变资源状态。

结果码来自core01；专业detail使用OS_DOMAIN_PLATFORM范围0x0700..0x07FF：PROVIDER_ID=0x0701、CLOCK_SOURCE=0x0702、CLOCK_RATE=0x0703、RESET_SHARED_ACTIVE=0x0704、PIN_CONFLICT=0x0705、IRQ_NOT_DRAINED=0x0706、POWER_RETENTION=0x0707、VOLTAGE_RANGE=0x0708、ACTUAL_NOT_READY=0x0709、CLOCK_REBOOT_REQUIRED=0x070A。InvalidArgument拒绝非法字段，Unsupported表示真实能力缺失，ConfigConflict表示活跃共享约束，Timeout表示真实等待未ready；不把HAL错误整数当detail。

所有out查询仅OS_OK写有效record，其status字段是该次实际观察状态；查询OS_OK不表示observed ready。硬件完全无法观察返回OS_IO_ERROR且out不变；事务保留此前实际信息并标Unknown/Unavailable，不能假装旧值已恢复。成功Apply须Observe匹配required ready与容差后才能发布epoch；失败Apply仍进入受控Observe/rollback，不立即释放父依赖。

停止/恢复失败遵循core06唯一保留算法：失败节点、完整父依赖、descriptor/snapshot引用retained，仅独立成员释放；retry先确认safe idle再各减一次lease。能力矩阵和记录不能代替真实stop证据。critical clock、SDRAM/XIP代码/stack/heap约束由core03安全hook统一执行，provider不得绕过。

## 8. 通用调用链与实施落点

| 正常产品操作 | 完整调用链 |
|---|---|
| 固定自启动源 | clock register仅get_capabilities/observe →核对actual与目标 →逻辑lease；最后lease归还仍保持always-on，没有initialize/apply空函数 |
| UART共享kernel clock启动 | DT typed plan/output → clock register → source/power lease → prepare/apply/observe/release_plan → pin register/apply(active) → reset deassert →UART初始化 →IRQ bind/unmask |
| 两consumer共享clock | 相同输出lease引用两个consumer；一个关闭只减自己的lease；最后关闭才gate disable |
| 调整共享clock及UART频率 | owner Begin闭包quiesce → SoC prepare opaque计划 →core03 critical hook消费prepared plan →clock Observe所有输出 →发布report epoch →consumer恢复 |
| SPI共享reset重置 | configuration owner计算所有消费者闭包 →停止+IRQ drain →reset pulse(ns) →observe deassert →全部backend重新初始化 |
| sleep pin/域保存 | PM Begin →stream可暂停检查 →pin apply(sleep) →memory self-refresh hook →power set_state(RETENTION)/observe →Resume逆序 |
| 外设电源轨 | regulator register →preflight µV交集 →set_voltage/set_enabled →observe ready →power ON →consumer启动；最后lease逆序关闭 |
| 启动/停机失败 | 任何ops失败 →observe真实状态 →core06 retained闭包回滚；独立资源释放，重试不重复减引用 |

拟定header `include/nuttx/typed/platform_provider.h`；框架实现`drivers/typed/providers/clock.c`、`reset.c`、`pin.c`、`irq.c`、`power.c`、`regulator.c`；SoC clock算法和私有binding在对应`arch/<architecture>/src/<soc>/typed/`，board BSP只装配实例/报告/薄转发；具体芯片样板另见ports文档。生成descriptor由platform binding消费本模块类型，未创建这些source。

强制gate：PP-01 typed static/DTB记录对拍；PP-02每个注册ABI/requiredops及资源ID验证，包括仅capabilities/observe的固定源、无需空方法；PP-03共享clock/reset/pin冲突；PP-04 output parent graph、prepare无副作用、actualHz容差、factory/reset-only变更明确Unsupported且不碰硬件；PP-05 IRQ mask不等于drain、旧handler退出；PP-06电压/频率顺序及retention真实报告；PP-07每个停机失败保留父闭包、snapshot及独立资源释放；PP-08 criticalhook唯一调用路径与旧epoch拒绝。特定芯片能力可返回Unsupported，但所有启用能力均须通过对应gate。各芯片输出频率范围、pin功能与电压能力是实际报告值；内部时钟算法、物理端口和寄存器限制属于SoC driver私有契约，不进入公共schema。

本稿是完整C设计契约，未做实现/build/板测；实际ready、HAL stop、clock切换与RAM retention需首板证据验证。
## 9. Provider内部记录与逐操作执行矩阵

六个provider实现复用core06节点/lease/故障账，私有`drivers/typed/providers/provider_internal.h`只保存typed descriptor引用、永久ops/context、最新实际观察、transition busy及内部执行引用。clock另有有界prepared slot（provider/epoch/config引用、SoC payload、阶段）；IRQ另有handler/context、masked状态与正在执行计数。其它provider不创建专属线程。共享硬件controller的不同逻辑节点由SoC adapter的一把controller mutex串行化，锁不能替代core06共享资源声明。

所有查询先取得provider内部引用，解锁后读取backend，成功才提交snapshot；所有写操作先核对transaction epoch、闭包、阶段，登记执行中再解锁调用。硬件I/O/ready等待不持registry锁或资源自旋锁。prepared slot只在release_plan成功后回收；失败执行的plan仍须等恢复/观察完成才能释放。

| 方法（覆盖所有ops） | 顺序/判断 | 成功与失败边界 |
|---|---|---|
| 六个provider_register | ABI/typed ID/descriptor/ops/capacity→持snapshot→登记 | 成功不enable；任一失败out=NULL且不改硬件 |
| provider_backend_context | 校验活provider后取原context | 不取配置、不增加独立资源owner |
| clock initialize/shutdown | 仅能力需要时在父lease下执行 | 不可变源可NULL；失败retain真实依赖 |
| clock get_capabilities/observe | 按output身份查真实能力/实际输出 | 查询OK不等于ready；失败不覆盖旧诊断 |
| clock prepare | source epoch→全输出/共享限制→私有solver→持config | 无硬件副作用；不可实现Unsupported、共享冲突ConfigConflict |
| clock apply/release_plan | token/plan身份→普通或critical路径→Observe；执行引用归零后release | Apply错误仍Observe；release不修改硬件，运行引用Busy |
| reset get_capabilities/observe | 读取支持pulse/assert能力及actual | 不推断shared可重置 |
| reset set_asserted/pulse | 全consumer停机→assert→最少duration→deassert→Observe | 活跃共享consumer ConfigConflict；超时不能假deassert |
| pin get_capabilities/preflight/observe | 验证每pad合法function/electrical、组冲突、actual | Preflight不写pad；不支持组合Unsupported |
| pin apply | token→整个group预检完成→按adapter安全顺序更新→Observe | 中途失败记录实际已改pad，事务恢复旧组；不先发布新owner |
| IRQ get_capabilities/observe | 查询向量/共享/优先级与实际mask状态 | mask状态不能代表handler已退出 |
| IRQ bind | masked且旧handler drained→建立context→绑定handler | 旧handler仍活动Busy；失败保留旧context |
| IRQ mask/unmask | mask阻新进入；unmask须backend/context完成 | 不在未ready时unmask；失败进入恢复 |
| IRQ drain | mask后等待执行计数清零并清除合法pending来源 | Timeout保留handler/context和父lease；不卸载 |
| power get_capabilities/preflight/observe | 目标状态与所有retention约束交集→实际观察 | 不支持retention Unsupported；正在使用不能OFF |
| power set_state | 子consumer静止→写目标→等待Ready/retained→Observe | 错误保留实际域与祖先；时间到不等于ready |
| regulator get_capabilities/preflight/observe | 电压集合/交集/性能档→actual或名义报告 | verified=0不伪装实测；冲突拒绝 |
| regulator set_voltage/set_enabled | 升压先于升频；降频先于降压；满足最少延时再ready | 失败不继续依赖步骤，Observe后受控恢复 |

IRQ入口先增加执行计数，再读取受保护handler/context；退出递减并唤醒drain。mask与入口的竞争由架构IRQ同步原语加计数握手封闭，不使用单个“masked=true”代替硬件停入。所有late IRQ携带core05规定的旧marker，不能完成新generation请求。shared vector只mask该provider合法控制的来源；无法独立mask时将共享vector所有受影响consumer纳入闭包。

Clock频差验证用无溢出的整数有理比较`abs(actual-desired)/desired <= tolerance_ppm/1000000`，不使用浮点舍入把超差变成功。每个输出独立观察后再确认整provider目标；公共代码不计算芯片倍频/分频。fixed/self-started只Observe并取得逻辑lease。ready等待使用单调deadline且至少符合typed最小稳定时间；不用固定sleep代替ready观察。

### 9.1 接入与验收

现有`arch/arm/src/stm32h7/stm32_rcc.c`/型号RCC、`stm32_irq.c`以及架构IRQ原语由`modules/ST/soc/stm32/h7/h723/native/typed/`薄adapter消费；现有board pin/电源控制入口必须迁移为同一provider执行者。typed启用实例不得保留第二条board启动路径重复改同一clock/pin/reset。provider framework路径仍按§8，DMA和memory不在本页复制接口。

必须用事件记录验证：固定源只调用capabilities/observe；共享reset有active consumer时写次数0；prepare失败时寄存器写次数0；IRQ mask后旧handler未退出时drain Timeout且context仍有效；power OFF失败时父regulator lease仍保留；两个clock节点共享controller并发prepare/apply不能交错破坏另一输出；critical计划在普通worker直接apply返回InvalidContext。以上仅规定验收，不声明测试完成。
