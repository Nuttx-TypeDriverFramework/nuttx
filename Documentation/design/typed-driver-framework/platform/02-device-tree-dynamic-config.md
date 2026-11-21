# 平台描述与动态配置（Host C# 输入）详细设计

Contract version：1.0。状态：产品设计候选，尚未批准实施。

本文定义平台配置模块，公共 C ABI 引用 [core/01](../core/01-c-api-contract.md)，命名及权限引用 [core/02](../core/02-device-namespace.md)，内存实际能力引用 [platform/01](01-memory-master-dma.md)。普通文件和网络 socket FD 保留；硬件设备通过类型化接口访问。本模块不设计语言包装。

## 1. 产品职责与唯一来源

产品的唯一人工配置入口是运行在PC完整.NET 10环境的`board.cs`，配合已编译SoC class library和同一schema生成的Host SDK。Host脚本可使用正常C#计算、条件和函数构造平台对象；最终输出是不可变平台数据，MCU OS公开接口仍为C，不增加MCU语言包装、程序集加载、VM或脚本执行。

配置覆盖CPU、内存、总线主设备、clock/parent/output、reset、power、pin、IRQ、DMA routing、外部RAM、全部硬件家族及默认专业配置。Host计算不等于芯片实际观察；BSP报告真实资源、Ready和actual频率，runtime再次验证容量、能力与安全切换。

唯一链路为 `identity-only SoC/Board Host shapes → C#一次ChipSelection/PCB/Enable声明 → frozen declaration → resolver-derived arch/module/ARCH/CHIP/native projections + OS software compatibility → HAL/CMSIS native probe → deterministic resolve/Validate/Normalize → canonical PlatformDescription/C/DTB及selected native artifacts`。不在probe后重新执行Board/product callback；source/program/IRQ/DMA等symbolic引用只按完整身份确定性解析。复用的产品配置模块在board.cs中显式组合，引用版本固定的SoC/library模块；人工DTS/DTSI/overlay不再是输入，也不保留另一套可编辑板配置权威。BSP具名实例/能力由core03同源导出生成Host目标库与C注册catalog，不要求Host复制寄存器地址或位定义；Host字段类、默认值、单位、绑定ID/版本、校验和C records均从同一schema生成，禁止手写第二DTO解释。

DTB保留为成熟二进制数据载体。实现可以自动生成DTS作为dtc输入中间产物，但它不是人工输入、配置review入口或修改源；不支持本轮导入外部DTS成为第二来源。runtime DTB decoder和static loader消费同一canonical/binding版本。人工Kconfig只选择OS软件与资源预算；resolver从C#完整订货料号和已pin芯片包事实派生ARCH/CHIP/native符号，resolved Kconfig核最终计划编入的能力与软件依赖，不能成为第二硬件选择源；实例enabled由Host规范描述唯一决定。

| 信息 | 唯一owner | 消费者 |
|---|---|---|
| 期望topology、启停、目标频率和defaults | board.cs构造并经Host规范化的对象 | 生成器、loader、配置coordinator |
| 类型、字段、单位、默认、binding ID/版本、范围约束 | 公共/家族/SoC各自唯一schema | generated C#/C类型、Host validator、runtime decoder |
| 实际master/region/routing、硬件限制 | SoC port及BSP报告 | runtime collector及SoC preflight |
| 板级连线、外存器件与用途 | board.cs使用的typed SoC对象 | 规范描述、专业初始化plan |
| 当前Ready、actual频率、MPU/cache/可达性 | BSP实际报告 | sealed report、planner |
| Session/Request/Lease状态 | 生命周期模块 | quiesce/close/coordinator |
| 普通file/socket状态 | 文件系统及网络服务 | 服务屏障hooks |

Host P0的TargetIdentity与provenance来自一次C#选中的厂商完整订货料号、已pin的SoC/Board包及typed target事实；ARCH/CHIP/native Kconfig值只是同一resolver的派生投影与配置结果校验，不得从`.config`反推或改写目标身份。resolved Kconfig仍核实际计划编入能力及OS软件依赖。BoardRevision的unknown/staticProductionConstraint/readableId证据只在manifest/capability-reference表明来源；不可读板版不伪作运行观察。TargetCapabilities.Budgets只含gross InternalCriticalBytes，来自BootOnly可用内部RAM与linker MEMORY交集；固定BSS/栈/早期KMM等物理site在P5唯一ledger收费，最终map和BSP实际report各走后续gate，不从Host静态数倒推Ready。详[Host §3/§15](../tooling/01-host-platform-config-compiler.md)。

Host只产出desired；BSP只报告observed。期望200MHz而实际100MHz时不得把Host对象/构建数据改写成实际成功；actual符合容差后才可发布成功。Host对象可表达想要的配置，不能创造芯片不存在的能力。

## 2. Host产物与输入生命周期

正式Host API、脚本入口、运行及生成命令唯一引用[tooling/01](../tooling/01-host-platform-config-compiler.md)，本模块仅拥有规范数据及runtime加载接口。当前公开入口为Nuttx.PlatformConfig.PlatformConfig.Run或所选Board生成的Run，精确签名及跨程序集构造唯一见Host §4/§5/§9.2。PC先执行C#硬件声明一次并冻结，派生native模块/配置后probe，再确定性绑定；不执行caps-first Build回调，也不在probe后重跑用户代码。其中PlatformDescription及专业字段类从本模块/家族/SoC schema生成；工具模块只拥有ConfigContext、SourceOrigin和能力manifest等Host glue，不手写第二份平台DTO。Host需在生成前完成schema版本、数值/单位、引用、依赖环、启停、可编译binding、配置预算和SoC模型合法组合校验；诊断必须指到C#来源及canonical字段，不能只报DTB offset。

产物basename、必需/可选集合及失败提交规则唯一引用[tooling/01 §7](../tooling/01-host-platform-config-compiler.md#7-输出版本与失败提交)，本模块不复制第二份清单。生成的C聚合、DTB、source-map、configuration manifest及capability reference均属于同一不可变generation。Host按该模块的OutputRoot/CURRENT规则单点发布；配置消费者先读取CURRENT一次，再读取该代所有相关数据，不把不同代的DTB、来源map与目标能力引用拼起来。

Host SDK通过ConfigContext.AddDevice/AddResource记录节点来源，并以ConfigContext.Set(field,value)的CallerFilePath/CallerLineNumber/CallerArgumentExpression采集字段来源；显式来源对象为工具模块SourceOrigin(File,Line,Column,FieldPath,Expression)，Column未知时0。复用函数和计算值可在该接口指定Origin；generated record构造必须至少保留节点origin。source map包含canonical对象ID、完整field path、上述来源及Host模块ID/版本。runtime错误输出binding/对象ID/field path，再由匹配product_id/revision产物关联来源；MCU不需要携带PC路径或执行C#。generatedDTS行号只是后端诊断辅助，不代替C#来源。

外部输入固定为标准DTB，使用已有dtc/libfdt；不新增私有wire格式。可读静态const C aggregate通过offset/count表达表，不靠宏拼装。byte array只是DTB载体，不能强转为C描述。C本地布局不是wire；禁止将C#对象/程序集、含padding/pointer/function pointer的C对象或opaque私有config的sizeof内存dump存盘。

Host生成前验证是产品配置检查，runtime不能以“Host已检查”跳过实际输入范围、schema/capacity、compiled driver、真实SoC资源及preflight。用户指定的SPI例：readonly TargetCapabilities中的SPI family能力镜像报告frequency_max_hz=500_000，而配置要求精确1_000_000Hz（Host写FrequencyGoal.ExactHz(1_000_000)）时，Host生成前以OSCFG_UNSUPPORTED_RATE拒绝，诊断含node/field path、requested_hz、supported maximum和SourceOrigin；不得产生可激活的该候选。runtime仍重新查询actual capabilities，在硬件修改前拒绝相同不支持目标。若字段表达最大允许上限Ceiling而非精确要求，则1MHz ceiling允许driver选择不超过ceiling和实际cap上限的合法速率，此时选择500kHz并报告actual符合契约；禁止将Exact默默改为Ceiling，也不能把目标大于cap的Ceiling直接按Exact规则拒绝。SPI具体字段语义唯一由其专业模块定义，Host工厂FrequencyGoal.ExactHz/CeilingHz由tooling模块统一；Value.Value经checked范围转换映射SPI frequency_hz，Kind映射其rate_goal_kind（EXACT=1/CEILING=2），策略不得在序列化时丢失。实际内存或控制器能力小于Host预期，也必须在Load/prepare/activate返回具名失败；Host无法把未知资源默认为可用。

Load成功仅产生candidate immutable snapshot；包括actual report、opaque private config、provider prepared plan、app buffer及callback的既有runtime所有权契约全部保留。启动或运行重配都只加载配置数据，依然需要完整影响闭包停机和实际观察确认。

## 3. Canonical 只读描述布局

### 3.1 共同记录规则

以下类型由本模块 schema 生成。配置owner的获取/释放由core/02独占定义，本文只引用。`os_abi_header`、`os_device_id`、`os_result`、`os_deadline` 不在此重定义。平台本地表全部显式 8 字节对齐，记录尺寸为 8 的倍数；字段按声明顺序，用 `_Alignas(8)` 的生成 aggregate 承载，schema 生成 sizeof/offsetof 检查，禁止 packed 与 bitfield。所有 reserved 必须生成 0。

`os_platform_id` 为描述内资源身份，不等同 Device ID，也不等于platform01 report的`platform_id`芯片能力身份。0 表示无引用；非零 ID 在该资源类型内唯一。引用表显式标明资源类别，不能以相同数字跨类别推断对象。Device ID 为公共 64 位身份，稳定身份不使用表下标；跨固件需保持的 ID 在Host typed对象显式identity中固定。description本地字节长度最大UINT32_MAX，实际限制由构建预算更小值控制。root的`product_id`是独立u64产品谱系身份，Load与编入产品身份按完整64位核对，绝不截断或映射成report u32 `platform_id`；revision可回滚，不充当运行epoch。Load只校验静态schema/extent/product/target/binding与预算并产候选；Boot/Begin再比较BSP真实可观察silicon ID/实际capability/Ready与编入目标，板级不可读取装配事实来自固定Board包/生产配置及Host capability-reference。

```c
typedef uint32_t os_platform_id;
typedef struct { uint32_t offset; uint32_t count; } os_platform_span;
typedef struct { uint32_t offset; uint32_t length; } os_platform_string;

typedef struct {
  os_abi_header abi;
  uint32_t schema_id;
  uint32_t total_size;
  uint64_t product_id;
  uint64_t revision;
  os_platform_span strings;
  os_platform_span cpus;
  os_platform_span devices;
  os_platform_span clocks;
  os_platform_span clock_outputs;
  os_platform_span resources;
  os_platform_span resource_refs;
  os_platform_span dependencies;
  os_platform_span aliases;
  os_platform_span defaults;
  os_platform_span option_bytes;
  os_platform_span memory_intents;
  os_platform_span placements;
  os_platform_span external_memories;
  os_platform_span boot_actions;
  uint32_t flags;
  uint32_t reserved;
} os_platform_description;
```

首版 schema_id 为 `OS_PLATFORM_SCHEMA_V1=1`，abi.major=1、minor=0，flags=0。description 大小 160；前缀 abi0/schema8/total_size12/product_id16/revision24，strings 从32开始，每 span8，flags152/reserved156。所有表 offset 相对整个 aggregate 首字节。普通表 count 是记录数，strings/option_bytes count 是字节数；生成 schema 固定每种记录 stride，不在输入中允许任意 stride。字符串 offset 同样相对 aggregate 首字节，length 不含终止 NUL，范围内后一个字节必须为 NUL；名称、路径 UTF-8，禁止嵌入 NUL。空可选字符串以 offset=length=0 表达。

span.count=0 时 offset=0；非空表对齐其记录、包含完整记录、不得与 header 或其它表相交。字符串引用只能落 strings，选项只能落 option_bytes；不能以“仍在大对象里”代替所属表检查。描述不含 backend function pointer、HAL handle 或运行态地址。

### 3.2 CPU、设备、身份与依赖

```c
typedef struct {
  os_platform_id id;
  uint32_t cpu_index;
  os_platform_id master_id;
  os_platform_id root_clock_id;
  os_platform_id power_id;
  uint32_t enabled;
  os_platform_string compatible;
} os_platform_cpu; /* 32 B */

typedef struct {
  os_device_id device_id;
  os_device_id parent_device_id;
  os_platform_string path;
  os_platform_string compatible;
  os_family_id family_id;
  uint32_t binding_id;
  uint16_t binding_major;
  uint16_t binding_minor;
  uint32_t enabled;
  os_descriptor_id descriptor_id;
  uint32_t descriptor_reserved;
  uint64_t register_base;
  uint64_t register_length;
  uint32_t resource_first;
  uint32_t resource_count;
  uint32_t default_first;
  uint32_t default_count;
} os_platform_device; /* 88 B */

typedef struct {
  os_device_id device_id;
  uint32_t kind;
  os_platform_id resource_id;
  uint32_t role;
  uint32_t parameter;
} os_platform_resource_ref; /* 24 B */

typedef struct {
  uint32_t consumer_kind;
  os_platform_id consumer_resource_id;
  os_device_id consumer_device_id;
  uint32_t provider_kind;
  os_platform_id provider_resource_id;
  os_device_id provider_device_id;
  uint32_t boot_stage;
  uint32_t flags;
} os_platform_dependency; /* 40 B */

typedef struct {
  os_device_id device_id;
  os_platform_string path;
} os_platform_alias; /* 16 B */
```

resource_first/default_first 是对应表下标，只为本地切片，不能充当身份。enabled 固定0/1；disabled 节点仍可参与候选诊断，但不初始化、注册 IRQ 或发布可打开实例。family_id/接口发现由 namespace schema 定义，binding_id 是已编译 binding catalog 的稳定数字，compatible 为来源/诊断而非运行字符串猜测类型。

descriptor_id明确占os_platform_device offset48，descriptor_reserved52=0，register_base56/register_length64（厂商内部事实，可为0表示adapter私有；Host板配置不可写），resource_first72/resource_count76/default_first80/default_count84；record sizeof88、alignment8。Host归一化内部属性DescriptorId为schema生成的只读u32身份（不在board编写DTO暴露setter），生成C/DTB携带同值。它不等于64位DeviceId的低32bit，不是数组下标或文件名推导；非0、在候选平台descriptor域唯一，必须映射完整DeviceId及其实例generation。静态/动态身份分配、retired代次不得在旧引用/plan/lease存活时复用以及namespace目录查询规则唯一引用core02 descriptor catalog；本模块不再划第二套编号区间。backend_register取得的descriptor只能来自当前epoch这一映射，不能把family_id/module_id代替实例descriptor。跨产品revision的descriptor由Host Compiler §4.1按具名节点自动继承生成manifest映射；Host用户不填数字或手工维护清单。Device引用输入按同源schema投影为family/role类型化引用，归一后才解析成内部完整ID，不能截断。

资源 kind 固定 `CLOCK=1 RESET=2 POWER=3 PIN_STATE=4 IRQ=5 DMA_ROUTE=6 MEMORY_DOMAIN=7 BUS=8 REGULATOR=9`。依赖 endpoint consumer/provider 各由 kind 决定是 resource ID 还是 Device ID；未使用字段必须0。`DEVICE=0` 只用于 endpoint，不是 resource kind。boot_stage 是启动顺序限制，flags 首版0。环、悬空引用、重复路径及不合法 parent 必须在 Load 拒绝；树 parent 和资源 DAG 分别表达拓扑与依赖。

### 3.3 通用资源及 provider 专业选项

```c
typedef struct {
  os_platform_id id;
  uint32_t kind;
  os_device_id provider_device_id;
  uint32_t provider_index;
  uint32_t flags;
  uint32_t option_binding_id;
  uint16_t option_major;
  uint16_t option_minor;
  uint32_t option_offset;
  uint32_t option_size;
  uint32_t reserved;
} os_platform_resource; /* 48 B */

typedef struct {
  os_device_id device_id;
  uint32_t role;
  uint32_t option_binding_id;
  uint16_t option_major;
  uint16_t option_minor;
  uint32_t option_offset;
  uint32_t option_size;
  uint32_t reserved;
} os_platform_default; /* 32 B */
```

option_bytes 在生成 C 中是各 binding 的具名 C 记录，物理连续承载；生成器用各 typed aggregate 的 offsetof，reader 只能通过匹配 binding/version 的 accessor 获取具名类型，禁止 application/backend 将任意字节强转为已知记录。DTB loader 解析具名属性后生成相同 typed 记录。字段 defaults 由 binding 声明一次，Load 校验与 C generation 共用展开逻辑。

每种 provider 的字段 owner 在 SDK binding catalog，本文固定其公共语义清单：

| kind | binding 必需字段和单位 | 应用者 |
|---|---|---|
| RESET | reset line index、shared/独占、assert/deassert 最小 ns、启动状态 | reset provider |
| REGULATOR | regulator parent、desired/min/max voltage µV、ready timeout ns及供电资源引用 | regulator provider |
| POWER | domain parent、启动/保留模式、voltage µV、ready timeout ns | power provider |
| PIN_STATE | pin controller、pin number、mux function、pull、drive、slew、active/sleep 状态 | pin provider |
| IRQ | controller、line、trigger/polarity、priority、一个选定CPU index/routing | IRQ provider |
| DMA_ROUTE | request source、permitted master/channel 集合、direction、width/burst 限制 | DMA planner |
| MEMORY_DOMAIN | retention、ready prerequisite、runtime change mask | memory provider |
| BUS | parent bus、address cell 语义、clock引用、总线限制 | bus provider |

每个字段必须由对应 provider binding 生成精确 typed record，不能在 BSP 的 CubeMX 初始化另手写同一默认值。DMA capabilities 和 matrix 本身引用 platform/01；这里仅保存板级 route 选择意图，不生成虚假可达性。

BSP输入实例仅是初始种子。Host允许从已编译包的typed工厂创建新SPI target/外接器件/逻辑适配节点；工厂给出StableName、typed parent、能力约束和同源options，全图验证后统一归一化至本节原devices/defaults/resources表及identityMap。最终manifest包括这些新节点，不要求BSP包预置全部产品外设；未注册的binding/类型/版本仍拒绝。包C库在目标静态构建中列入，Host引用不能单方面宣称MCU已有实现，C/DTB不携带函数指针。

Board endpoints按实际专业schema引用完整clock/reset/power/regulator/pins/IRQ/DMA/memory/parent/trigger；只为enabled集合展开active claims、共享物理identity合并一次。immutable事实可自动取，selectable项必须Board显式选择或complete named profile，缺项拒绝。产品只通过Board公开业务字段/允许的InterruptOverride改变选项，无通用resource bag。精确Host签名及资源表归[Host §2](../tooling/01-host-platform-config-compiler.md)，本页只拥有canonical schema/default/claim投影，不再维护平行硬件选择源。

### 3.4 Binding catalog 与 typed 读取

`include/nuttx/typed/platform.h`拥有catalog类型和以下snapshot查询方法，provider参数记录由core07、memory01、相应family header拥有。catalog是schema生成的已编译只读目录，不是候选输入可以自带函数指针或重写的定义。

```c
typedef struct {
  os_abi_header abi;
  uint32_t binding_id;
  uint32_t family_id;
  uint16_t binding_major;
  uint16_t binding_minor;
  uint32_t record_size;
  uint32_t record_alignment;
  uint32_t option_kind;
  uint32_t property_first;
  uint32_t property_count;
  uint32_t projection_record_first;
  uint32_t projection_record_count;
  uint32_t projection_field_first;
  uint32_t projection_field_count;
  uint32_t flags;
  uint32_t reserved;
} os_platform_binding_entry; /* 64 B, alignment 4 */

typedef struct {
  os_abi_header abi;
  os_platform_id id;
  os_platform_id parent_bus_id;
  os_clock_output_id clock_output_id;
  uint32_t address_cells;
  uint32_t size_cells;
  uint32_t maximum_targets;
  uint64_t address_base;
  uint64_t address_length;
} os_platform_bus_descriptor; /* 48 B */

os_result os_platform_binding_get(uint32_t binding_id,
                                  os_platform_binding_entry *out);
os_result os_platform_snapshot_get_clock_plan(const os_platform_snapshot *snapshot,
  os_platform_id clock_node_id, const os_clock_switch_plan **out);
os_result os_platform_snapshot_get_clock_output(const os_platform_snapshot *snapshot,
  os_clock_output_id output_id, const os_clock_output_desc **out);
os_result os_platform_snapshot_get_reset(const os_platform_snapshot *snapshot,
  os_platform_id resource_id, const os_reset_descriptor **out);
os_result os_platform_snapshot_get_power(const os_platform_snapshot *snapshot,
  os_platform_id resource_id, const os_power_domain_descriptor **out);
os_result os_platform_snapshot_get_regulator(const os_platform_snapshot *snapshot,
  os_platform_id resource_id, const os_regulator_descriptor **out);
os_result os_platform_snapshot_get_pin_state(const os_platform_snapshot *snapshot,
  os_platform_id resource_id, const os_pin_state_descriptor **out);
os_result os_platform_snapshot_get_irq(const os_platform_snapshot *snapshot,
  os_platform_id resource_id, const os_irq_descriptor **out);
os_result os_platform_snapshot_get_dma_route(const os_platform_snapshot *snapshot,
  os_platform_id resource_id, const os_dma_route_options **out);
os_result os_platform_snapshot_get_memory_domain(const os_platform_snapshot *snapshot,
  os_platform_id resource_id, const os_memory_domain_options **out);
os_result os_platform_snapshot_get_bus(const os_platform_snapshot *snapshot,
  os_platform_id resource_id, const os_platform_bus_descriptor **out);
```

catalog binding ID唯一固定：CLOCK_PLAN=1，RESET=2，POWER_DOMAIN=3，PIN_STATE=4，IRQ=5，DMA_ROUTE=6，MEMORY_DOMAIN=7，BUS=8，REGULATOR=9，CLOCK_OUTPUT=10；家族binding ID为0x10000+core02 family_id，家族可选专业子binding在其固定256项区间内，即0x10000000+family_id*256+local_id，local_id由family模块固定，0保留、255统一保留为§6.1传输策略附件。SoC特化不能改变基础字段含义，额外可选字段必须明确minor/size或新子binding，禁止私改通用编号。option_kind为RESOURCE=1 DEVICE_DEFAULT=2 CLOCK_PLAN=3 CLOCK_OUTPUT=4 PORT_PRIVATE=5。`os_platform_binding_entry.flags`仅bit0可置，schema生成`OS_PLATFORM_BINDING_FLAG_FORWARDED=1u`：只给已选MTD逻辑parent binding，表示其backend route由MTD owner冻结为FORWARDED；其它binding为0，未知位或reserved非0在Load/注册前拒绝。该bit取同代已pin包`module.json.bindings[].executionRoute="FORWARDED"`，不是candidate输入或Host物理传输选项；物理MTD仍走实际PIO/IRQ/DMA策略，不能从`resume!=NULL`猜逻辑route。

property_first/count为同schema generator输出的该binding字段/DTB属性列表索引，列表用于工具诊断/校验，不是另手写运行字段权威；固定每项`os_platform_property_map{uint32_t property_name_index, field_offset, field_width, count_min, count_max, unit, required, reserved;}`（32B）。名称索引引用已编译catalog UTF8字符串表；field_offset/width由schema的offsetof/sizeof生成。unit编码NONE0/HZ1/NS2/BYTES3/BITS4/UV5/COUNT6/ID7；required为0/1。默认值由该schema生成typed初始化器提供，property表不再复制一份默认值。数组/嵌套表用该binding具名aggregate的offset/count，其引用范围是default.option_size限定的aggregate，不允许越出option。

所有查询非阻塞、普通线程/dispatcher允许、ISR禁止；非OK不修改out。binding_get是值输出，未知ID NotFound；snapshot_get_*验证resource种类、binding major/minor、record size/alignment和snapshot有效性，错误TypeMismatch/VersionMismatch/NotFound。成功返回const borrowed记录，直到该snapshot调用者引用释放；调用者须保活snapshot，不因现役epoch切换失效，不能改写。时钟/CPU输出身份校验在Load，accessor不重新用字符串猜类型。

PIN_STATE binding=4的canonical RESOURCE row只有一个`(PIN_STATE,resource_id)`和**一个**pointerfree pair option block，唯一ROOT为core07的`os_pin_state_pair_options SourceKey(0,2004)`。原`os_pin_state_options SourceKey(0,1235)`改为该root的ACTIVE/可选SLEEP NESTED定义，不改变它的C字段或赋给另一C type；`os_pin_setting SourceKey(0,1233)`仍为嵌套元素。pair FieldId1/2/3/4依次abi/active/has_sleep/sleep，ACTIVE与SLEEP的`settings_offset`都相对**整个pair option block**起点，两个span必须完整、对齐且不交叠。`has_sleep=0`时sleep全字节零、跳过其nested ABI/list并不建view；=1时完整核ABI/state/count/settings、同resource_id、SLEEP和compiled supports_sleep。ACTIVE始终必需。C与DTB按同一schema生成pair的两span；pair C record大小/对齐及target offset由同代TargetAbi probe/静态断言校验，不把runtime指针写入wire，也不手填core slice局部号。

Load在snapshot受控arena中只为该binding/resource建一个pair slot：两个`os_pin_state_descriptor`内嵌，active与可选sleep各深复制immutable`os_pin_setting[]`，所有字节计入该代`SnapshotBytes`。已有公开`os_platform_snapshot_get_pin_state`固定返回ACTIVE；PM/provider经内核私有exact-state选择从同一slot取SLEEP，缺sleep返回Unsupported且不改out，不增公开getter。view及pins借到持有其snapshot/frame的执行计划和callback安全drain；provider注册的初始active/sleep输入只在调用窗口借用，注册成功不永久pin初代snapshot或保留pins pointer，后续epoch从其当代frame再取。没有pair validator/materializer的候选Load拒绝，不用旧single-state ROOT强转。

BUS描述只表示拓扑/address window/能力预算，address_cells和size_cells限1或2，maximum_targets非0，范围运算检查且window不越parent。其硬件Configure/Observe由已绑定SPI/I2C/FMC等family backend的具名config/state API承担；该结构不成为第二套通用bus Configure入口。共享bus clock/reset/pin仍由core07provider操作。memory-domain和DMA-route的typed记录唯一引用memory01的os_memory_domain_options/os_dma_route_options；其channel_ids_offset相对该option首字节并由option_size约束，retention/runtime mask按memory01编码，不把实际capability报告作为desired写入。

#### 3.4.1 resource_ref 到 typed claim 的唯一机器映射

`os_platform_resource_ref{device_id,kind,resource_id,role,parameter}`仍为现有24B canonical record，`os_resource_claim`仍为core06的40B公共结构；两者不能直接复制或把`parameter`当`constraint_index`。每个已编入专业binding/schema在同源compiled catalog声明一张小`claimRoles[]`表，行仅为`{roleToken,wireRole:u32,resourceKind,phase:SESSION|RX_PRODUCER|TX_REQUEST|PROVIDER_ACTIVE,claimUse:RUN|RETENTION,constraintSource:FRAME_TARGET|DMA_SELECTED_POLICY}`。wireRole只在该binding内编号，不是pin/IRQ/DMA物理ID；Host builder与Load读同一表，P6只输出原resource_refs，不增第二wire/依赖图。

| binding/schema | wireRole → roleToken / kind / phase / use / source |
|---|---|
| UART 65540/1.0 | 1 CLOCK/1/SESSION/RUN/FRAME_TARGET；2 RESET/2/SESSION/RUN/FRAME_TARGET；3 ACTIVE_PINS/4/SESSION/RUN/FRAME_TARGET；4 IRQ/5/SESSION/RUN/FRAME_TARGET；5 POWER/3/SESSION/RUN/FRAME_TARGET；6 RX_DMA/6/RX_PRODUCER/RUN/DMA_SELECTED_POLICY；7 TX_DMA/6/TX_REQUEST/RUN/DMA_SELECTED_POLICY；8 REGULATOR/9/SESSION/RUN/FRAME_TARGET |
| FMC 65550/1.0 | 1 CLOCK/1/PROVIDER_ACTIVE/RUN/FRAME_TARGET；2 FMC_INIT_RESET/2/PROVIDER_ACTIVE/RUN/FRAME_TARGET；3 ACTIVE_PINS/4/PROVIDER_ACTIVE/RUN/FRAME_TARGET；4 POWER/3/PROVIDER_ACTIVE/RUN/FRAME_TARGET |

FMC role2是一次**首次controller初始化reset pulse意图**：每个所选controller本次first-init关联的target集合，在同frame的resource_refs中role2总数=0时不pulse、=1时按唯一resolved RESET claim由Core06私有BOOT_PULSE一次、>1即使同线也在Host P2/MCU Load硬件动作前拒绝。只是需要deassert的普通reset dependency仍走既有resource→resource lease，不给role2；capability可pulse并不自动触发。FMC已存在的target clock/pin/power字段与对应role1/3/4完整kind/id必须一致，role2是否存在只由selected instance的ref决定；`TARGET_RESET`专业命令若指同controller已pulse的reset线不得再动作一次。这里不新增BootAction/公共target字段/第二reset registry。

实际每个**selected native instance**另从已pin包catalog声明各role有限`minCount/maxCount`；虚拟UART可为0，真实H723由其选中连线事实确定，不能把上表全变通用必需硬件。重复`(device,role,kind,id)`拒绝，同role多个不同resource可合法；未声明role、kind错、count越实例范围在P2/Load拒绝。选RX/TX DMA的对应role恰一条，PIO/IRQ必须0条，不因route失败自动换模式。FMC target已有clock/pin/power资源字段须与role1/3/4完整kind/id相等；reset只由role2与selected实例声明决定，不造第二依赖。

`FRAME_TARGET`的`parameter=0`只有在本frame的该`(kind,id,use)` typed target/constraint投影**恰一行**时选零基index0；多行须用provider schema稳定非零selector查唯一行。PIN pair的RUN投影只取`SourceKey(0,2004)`同slot ACTIVE，虽含可选SLEEP仍为一行；RETENTION/SLEEP只由PM显式选择，缺sleep Unsupported。`DMA_SELECTED_POLICY`的parameter固定0但并非DMA constraint index；从选中RX/TX transport policy/path及DMA_ROUTE option取得真实`os_dma_channel_constraint`表的零基index，再核group/route/direction/width/burst/reservation。任何缺表、零行、多个却填0、未知selector、错compiled binding/source版本或未选模式均拒绝。Load验证的是同frame**已编入provider/typed target可用**，不冒充硬件实际Ready；Ready仅boot/acquire Observe后成立。

Load在同一`(snapshot/frame,device_id,bindingId)`构造snapshot-owned有界resolved claims view，保存完整consumer DeviceId、resource`(kind,id)`、phase/use、该resource typed constraint index及source ref。Core私有helper从view生成带当代epoch的公共claim；旧frame pin仍保留旧view，不能把候选epoch0当现役执行。父resource→resource现有dependency无index，其父专业owner只在同frame用自己的typed target/selector给该既有lease参数；不能凭“非DMA”、同resource ID或两代index0假设singleton/跨代兼容。兼容复用比较SourceKey+schema版本+完整规范字段/selector与实际Observe；不兼容走core06影响闭包。Cycle、共享冲突及retained账仍只由core06管理。C/DTB同一resource_ref逐字段解码后必须得相同resolved view。

### 3.5 全家族配置字段投影与pointerfree codec

本节是所有family/provider defaults的共同生成规则，不要求另手写几十份配置DTO或decoder。专业字段、单位、合法值仍由其源schema唯一拥有；同一generator生成Host字段类、下面projection metadata、canonical C记录、DTB property codecs及runtime materializer。已由专业owner定义的pointerfree aggregate（PIN/FMC/QSPI等）直接采用其既有layout，禁止再生成第二同义record。

```c
typedef struct {
  uint32_t record_id;
  uint16_t abi_major;
  uint16_t abi_minor;
  uint32_t field_first;
  uint32_t field_count;
  uint32_t canonical_size;
  uint32_t canonical_alignment;
  uint32_t runtime_size;
  uint32_t runtime_alignment;
  uint32_t flags;
  uint32_t reserved;
} os_platform_record_projection; /* 40 B, alignment 4 */

typedef struct {
  uint32_t field_id;
  uint32_t source_record_id;
  uint32_t target_record_id;
  uint32_t runtime_offset;
  uint32_t canonical_offset;
  uint32_t value_kind;
  uint32_t primitive_bits;
  uint32_t count_field_id;
  uint32_t element_record_id;
  uint32_t maximum_count;
  uint32_t flags;
  uint32_t reserved;
} os_platform_field_projection; /* 48 B, alignment 4 */
```

这些是compiled catalog表，不由外部候选改写。record_id与field_id在该binding major内显式稳定，source/target_record_id指同catalog记录；runtime_offset=目标CPU实际offsetof源C结构，canonical_offset依下面规则生成，禁止把64位Host pointer宽度当MCU ABI。value_kind为UNSIGNED=1 SIGNED=2 BOOL=3 ENUM=4 RECORD=5 FIXED_ARRAY=6 LIST=7 UTF8=8 COUNT_ALIAS=9 RUNTIME_ONLY=10；primitive_bits只允许8/16/32/64，非scalar为0，BOOL/COUNT_ALIAS固定32。flags为REQUIRED=1 OPTIONAL=2 INPUT_DEFAULT=4，REQUIRED/OPTIONAL恰一位；reserved=0。record.flags允许PRIMITIVE=1，其它0。primitive element是schema生成的单字段record：canonical/runtime size为bits/8、alignment为其自然对齐（最多8），无ABI header、无record尾padding，field_count=1并明确SIGNED/UNSIGNED/BOOL；composite才向上取整size到8。因此u8/u32数组分别使用1/4字节stride，不强制每个数字占8字节。minor/size兼容按core01规则，未知必需字段或不兼容major拒绝，不默认忽略pointer类别。

binding_entry的projection_record_first/count、projection_field_first/count为compiled projection表零基slice，四字段offset40/44/48/52，flags56/reserved60；sizeof64/align4。Load只使用匹配binding major/minor的compiled表，不接受外部改写或source record IDs自定义。projection表按binding ID→record ID→field ID排序；source schema必须为每个输入字段显式指定类别和是否参与defaults。pointer字段必须是LIST或UTF8并给出count/length字段ID及上限来源，function pointer、opaque handle、ops/context或借用request buffer不能投影为默认配置；它们是RUNTIME_ONLY且不出现在Host配置DTO或canonical字段，外部输入试图提供它们返回InvalidArgument。metadata生成器遇到未分类pointer/不明确paired count直接失败，不能生成“以后再支持”codec。新增family只有完整字段map及两路径对拍才可进入compiled catalog。

`B1-CATALOG`将**source身份**固定为`SourceKey=(NamespaceBindingId:u32,RecordId:u32)`、`SourceFieldKey=(SourceKey,FieldId:u32)`；namespace0只给core/shared元数据，不是可加载option binding。`abi.schema.json.records`的fixed records与`headers[].declarations[recordId]`进入同一个SourceKey registry；core两处均用namespace0，包自有record用其已分配bindingId，RecordId/FieldId非零且RecordId最高bit为0。reader按完整key判重及解析引用，generated type→SourceKey目录、`IConfigRecordIdentity`、`ConfigMember/ConfigField`、`SourceCatalog.Record/Field`、`ConfigContext`的Create/Field/Set与origin、HostProjection、CanonicalLayout/Projection/Projector/ScalarEncoder、C/DTB encoder与runtime decoder均传完整key；不能只把SourceCatalog换复合字典。core旧schema数字ref只在namespace0解释，包内无namespace的ref继承本binding；包引用shared须显式`{namespaceBindingId:0,recordId:N}`；跨包默认record直接嵌入首版拒绝，跨包parent通过typed connection/DeviceIdentity。`elementRecordRef`对RECORD/FIXED_ARRAY/LIST三类显式指定nested/element SourceKey，当前仅LIST可给elementRecordId的reader限制须替换；其它value kind的element ID为0。查不到ref、版本不符、循环、同C type映成不同key均schema失败。

compiled C的40B/48B projection布局**不变**：先以完整bindingId+major/minor选择`binding_entry`的record/field slice，再在该slice解释u32 `record_id/source_record_id/target_record_id/element_record_id`与局部FieldId。schema DFS从root遍历所有可达nested/element/target及shared fixed/header record，把实际引用的record**和全部字段行**按SourceKey/major去重、重写引用后放入本binding slice；field_first/count必须指本slice真实行，不得跨binding借表。core局部号只冻结有实际旧C/DTB证据的ADC binding 65544 CONFIG SourceKey(0,1003)=1和CHANNEL SourceKey(0,1001)=2；其余reachable core record在保留已证号后按稳定SourceKey全键排序确定分配剩余低31位局部号，随同代compiled slice与双向表输出。首次发布结果作为该binding同major后续版本稳定基线，不复用旧号。SourceKey(0,5)只证明共享ABI header的源身份，不自行证明core slice局部号=5；包导入shared5的高位规则仍照下文。包binding的本地record用低31位ID，导入shared record映成`0x80000000|shared RecordId`，两类ID均限1..0x7fffffff；Host在生成后保存双向`(bindingId,sliceRecordId)↔SourceKey`，C/DTB均用该表投影/逆映，unknown/import缺行拒绝，不以相同C typename/sizeof猜来源。source-map每项在既有binding/field/path/origin外固定保存`optionBindingId,sourceNamespaceBindingId,sourceRecordId,sourceFieldId`；same local ID的两包与shared必须可区分。硬件包未由C#声明派生编入时其slice不存在；Kconfig人工输入只核OS软件与芯片派生的架构/能力兼容，不另用driver hardware开关取消该声明，候选不能提供该option。 core生成时逐binding核reachable source/target/element闭包、所有field rows、局部号单射及引用双向映射；未证历史号不得从root顺序、C typename或DFS遍历偶然顺序假称旧ABI。

确定fixture：fixed `os_abi_header=SourceKey(0,5)`，`abi_size/abi_major/abi_minor` FieldId1/2/3、offset0/4/6、width4/2/2、size8/align4。W25 binding `0x10000c01`的本地root `SourceKey(0x10000c01,1)`（`os_w25qxx_options`，16B）在自己slice有record_id1和abi/model/reserved三字段（FieldId1/2/3、offset0/8/12）；abi字段value_kind=RECORD、`element_record_id=0x80000005`、target_record_id仍为本root1。同一slice**必须另有**imported record_id`0x80000005`、field_count3及三条source_record_id`0x80000005`、FieldId1/2/3、target_record_id`0x80000005`、offset0/4/6、width4/2/2的field rows。NorBlock可同时拥有自己的local record1与自己的shared5导入行；不能引用W25 slice。旧ADC/core static/DTB fixture的局部数字保持，W25/Nor同local1、缺shared行、把shared5误写local5、跨major错配各给正反测试。这个projection catalog是compiled事实，候选DTB/C不能写入或改它。

选中树外包的C projection由已pin的同一`module.json`、包schema与目标C布局生成编译期`product_source_extension`常量；core generated projection只承载core schema，不把W25专有行写进全局`abi.schema.json`，也不接受运行时插件表。LoadStatic、LoadDtb及snapshot typed view先按**已编入binding**选择唯一core或selected-package catalog，再在该view中按`(binding_id,option_kind)`找root，取得完整SourceKey；其后record、field、materialize、validate始终用同一view，递归导入的shared record也必须在包自己的slice内。每次字段索引核`field_first+field_count`不越该view边界；未知binding/SourceKey、缺root/codec/validator、错namespace或错profile在发布前拒绝，不回落core、不给NONE假配置。物化结果仍进入原snapshot-owned typed slot；W25的P:1注册胶水只从同代slot复制16B options，再调用包adapter，不保存原始option指针。`product_source_extension.h`仅供Core/config及生成胶水，不是树外驱动可包含的第二SDK头。此段规定配置catalog选择和读取；Core02 compiled interface/snapshot发布切片仍由其独立owner合同确定。

canonical layout算法固定：按源schema声明顺序放字段，固定宽scalar按其自然对齐且最大8；普通record递归投影，fixed array按固定N×element stride；LIST/UTF8统一替换为8字节os_platform_span（offset,count），对齐4。paired count只映射span.count，不在canonical保留第二可写count；COUNT_ALIAS指span.count位置，Host对应Count只读派生。canonical ABI header.abi_size为canonical record_size，runtime view.abi_size由materializer设为sizeof源runtime C类型；major/minor来自同binding对应的源ABI版本，不能把canonical size直接复制为另一种runtime size。reserved/显式padding为0。record总size向上取整到8，表起始对齐8；generator输出每字段offsetof/sizeof/align断言，空list固定offset=count=0。所有嵌套list offset相对**整个该default option block首字节**，不相对父record；元素stride从compiled projection确定，外部不能指定stride。

LIST生成`<pointer_field>_offset/count`所表示span，canonical C类型为源C类型名追加`_canonical`，例如os_adc_config_canonical；没有pointer且固定layout一致的element直接复用专业C类型。Host名称去os_前缀、蛇形转PascalCase，保留唯一schema命名表，例如AdcConfig/AdcChannelConfig；ABI头/reserved不成为用户constructor参数，LIST为IReadOnlyList<generated element>，对应paired Count只读，单位使用tooling的Hertz/Bytes/Nanoseconds容器。生成器命名冲突必须报错并由源schema显式修名，不加手写alias或第二DTO。DTB存标准cells/字符串结构，逐字段encode/decode，不写C record原始字节。

Load先验证option_size、record/version、每span的offset/count×stride完整extent及对齐；非空list必须在该option block内，不得与自身header或其它不允许重叠的payload相交。UTF8 span.count为字节数，不含NUL，必须在范围内另有终止NUL且不含嵌入NUL，最大bytes来自schema；保留空字符串的schema语义。嵌套record/list递归深度由已编译schema确定，输入不能扩大深度；所有元素字段、count范围、referenced identity、已编译能力、profile容量和实际hardware cap随后校验。任何失败不发布snapshot，无硬件动作，factory*out=null，budget不足NoMemory，其余按InvalidArgument/VersionMismatch/Unsupported/ConfigConflict；不能把Host已校验当runtime检查的替代。

Materialize在snapshot有界arena构造源C runtime view和必要的immutable数组/字符串：scalar按字段转换，LIST.pointer指向本snapshot数组，paired count取span.count，UTF8.pointer指向本snapshot NUL字符串。函数/handle/context/ops不materialize为调用者输入。view只读、pointer来自OS owned存储，不借inputDTB/static aggregate/parser临时区；snapshot最后引用加相关context/callback drain才回收。现役对象/plan持snapshot引用，外部snapshot Release不提前释放。一般family runtime view使用这一规则，core03 private clock decoder继续深复制其私有payload并由snapshot持attachment，禁止为它增加config→snapshot反向引用。

每个family的输入default record必须输出一个field-map清单：source field ID/C name、source C type/offset、canonical target record/offset/value kind、paired count/element record/limit、Host名称/单位、专业validator。该清单及Host/C/DTB metadata均是同schema受控镜像，不手填第二表。pointerfree输入也必须列全字段；不允许因为只有ADC例就漏掉I2C消息表、sensor channel表、display timing表或其它defaults中的列表。operation buffer/消息描述若不属于defaults必须明确标RUNTIME_ONLY，而不是生成可保存的DMA用户pointer。

#### 3.5.1 ADC完整canonical实例及读取接口

源字段唯一来自[drivers/adc](../drivers/adc.md)的os_adc_config/os_adc_channel_config；本节定义其生成投影，不重写专业channel/resolution/trigger/采样规则。

```c
typedef struct {
  os_abi_header abi;
  os_platform_span channels;
  uint32_t resolution_bits;
  uint32_t layout_reserved;
  _Alignas(8) os_device_id trigger;
  _Alignas(8) uint64_t frame_rate_hz;
  uint32_t oversample_ratio;
  uint32_t reserved;
} os_adc_config_canonical; /* 48 B, alignment 8 */

os_result os_platform_snapshot_get_adc_config(
  const os_platform_snapshot *snapshot, uint32_t default_index,
  const os_adc_config **out);
```

| 源字段（唯一ADC schema） | canonical offset/宽度 | 投影与Host映射 |
|---|---|---|
| abi | 0/8B | generator注入版本，Host无手写ABI参数 |
| channels | 8/8B span | LIST，offset8/count12；Host AdcConfig.Channels |
| channel_count | count别名12/4B | COUNT_ALIAS，只派生Channels.Count，Host不提供独立可写count |
| resolution_bits | 16/4B | u32，Host ResolutionBits |
| 无源padding | 20/4B | layout_reserved=0 |
| trigger | 24/8B | Device ID，0软件trigger；Host Trigger |
| frame_rate_hz | 32/8B | u64 Hz，0单次软件触发；Host FrameRateHz(Hertz) |
| oversample_ratio | 40/4B | u32，Host OversampleRatio |
| reserved | 44/4B | 0，Host无输入参数 |

channels元素直接使用os_adc_channel_config（24B，字段offset abi0/channel_id8/sample_cycles_x2 12/differential16/reserved20）；array起点8对齐，stride24，内部没有pointer。例如2 channels的完整option block：config header48B、channels.offset=48/count=2、后两个typed entry总48B，option_size=96；不能把channels当地址0x30强转，必须加option基址并验证完整extent。Host构造签名由此schema生成`AdcConfig(IReadOnlyList<AdcChannelConfig> Channels, uint ResolutionBits, IDeviceRef<TriggerSource>? Trigger, Hertz FrameRateHz, uint OversampleRatio)`及`AdcChannelConfig(uint ChannelId, uint SampleCyclesX2, bool Differential)`；BOOL runtime映射0/1，ABI/reserved由generator填入。

ADC binding内部source/target record_id固定CONFIG=1、CHANNEL=2；CONFIG field_id按上述源字段固定abi=1/channels=2/channel_count=3/resolution_bits=4/trigger=5/frame_rate_hz=6/oversample_ratio=7/reserved=8，CHANNEL abi=1/channel_id=2/sample_cycles_x2=3/differential=4/reserved=5。新增字段只追加新ID，废弃ID不复用；不兼容布局升major，不靠type-name hash或Host反射顺序。padding不是源字段，由布局规则生成并清0。每个字段有完整projection entry，channels.element_record_id精确指channel record；channel_count/count上限取ADC maximum_channels和产品profile更严格的已声明预算，Source schema的sample_cycles_x2>0、differential支持、resolution mask、trigger依赖、frame_rate_hz上限和oversample合法值完整调用专业validator，不由框架另造channel算法。

get_adc_config为非阻塞内核query，普通线程/dispatcher允许、ISR禁止，仅OS_OK写out；default_index0有效，越界InvalidArgument、错family TypeMismatch、版本不符VersionMismatch、缺default NotFound。成功返回const os_adc_config view，channels指snapshot-owned immutable数组，寿命到snapshot引用和使用者plan/context drain结束。它不自动Configure硬件；typed backend在正常preflight/生命周期阶段使用。所有其它family的generated typed accessor采用同一状态/所有权规则，声明按其固定family schema输出，不提供void*反射入口。

#### 3.5.2 输入root分类、typed getter与发布前物化（B1-CATALOG）

`tools/PlatformConfigSchema/schema/abi.schema.json` 的 source record 声明，以现有完整 `SourceKey(namespaceBindingId,recordId)` 为唯一登记身份，称为 SourceKeys registry；包 source record 仍由同一 schema/package slice 合入该 registry，不另设 Excel/手写 C/Host 默认值表。正式专业 owner 决定输入语义，registry 是这一语义的唯一机器登记源；现有实现的遗漏/错误分类不得反向缩减正式合同。`recordClass=runtime_config` 只说明该 C record 可用于运行调用，不独自决定它可否投影为 board defaults。

所有 source record 必须明确为 ROOT、NESTED、PLATFORM_WIRE 或 runtime-only。ROOT 才占一个独立的 `(device_id,role,binding_id)` default key；NESTED 必须列父 root/field 链；runtime-only 不生成 default/getter。对无专业 default 的接口明确 NONE，其 profile 四字段全零，不能用缺行表示 NONE。root/附属 root 与接口 default profile 是不同概念：接口 profile 恰好一个 root 或 NONE，其余必需连接/transport root 由同源 compiled binding requirements 校验，不能挤掉接口 profile。

保留已存在 SourceKeys；不能为了统一形式给每个运行操作创造新 aggregate、新 SourceKey 或公开 getter。public getter 保持已有 API；其它 root 由既有私有 `os_typed_session_default_get` 按 generated root key 取值。root validator 的专业 typed signature/版本由该 root 的 owner 在 registry 精确登记；生成器直接引用，不能以类型名推测 validator。现有 registry 的固定“16 ROOT”等计数不是规范，必须按完整已选 registry 枚举校验。

`S:n` 表示现有 `SourceKey(0,n)`；`B(f)=65536+family_id`。普通专业 root 的 option kind=DEVICE_DEFAULT(2)、role=PRIMARY(1)、schema1.0。table 的 ROOT 与 NONE 是规范决定；实际 registry 尚未反映的项是后续实施欠项，不能宣称已经实现。

| 家族 | 专业 ROOT / 接口 profile | NESTED / 平台输入 / runtime-only 边界与 validator owner |
|---|---|---|
| CAN f1 | S:2005 `os_can_default_options`, B1=65537 | S:1100 config与S:1105 open为NESTED到2005；open队列容量为Host必填；S:1103 filter及lease由运行 AddFilter产生，非board自动安装 |
| SPI f2 | **target** S:1292 `os_spi_config`, B2=65538；controller接口 NONE | S:1298 connection 为独立必需 ROOT/binding0x10000201；S:1294 open flags为运行选项；SPI owner 核config+父controller/CS，见[SPI §9](../drivers/spi.md) |
| I2C f3 | S:1160 `os_i2c_config`, B3=65539 | S:1163 open flags为运行选项；message/bytes运行借用；I2C owner 校验频率/stretch限制 |
| UART f4 | S:2003 `os_uart_default_options`, B4=65540 | 已有 S:1308 open→S:1313 rx_profile、S:1306 initial_line 均NESTED到2003；UART owner原 `os_uart_validate_default_options`；不拆第二root |
| GPIO f5 | S:1156 `os_gpio_config`, B5=65541 | S:1157 edge options 为每次订阅运行输入，callback/context不进defaults；GPIO owner校验方向/drive/pull/初始值及provider能力 |
| Timer f6 | NONE | S:1303 options包含实际first deadline，S:1301 capture options伴随Arm/捕获操作，均runtime-only；clock/input资源仍PLATFORM_WIRE；Timer owner不因Open自动Arm |
| PWM f7 | S:1251 `os_pwm_config`, B7=65543 | backend已求解ticks及duty updates/runtime state不进defaults；PWM owner校验比例、误差、deadtime/互补能力；安装配置不Start |
| ADC f8 | S:1003 `os_adc_config`, B8=65544 | S:1001 channel NESTED；原 `os_adc_validate_default`；stream buffer/lease runtime-only |
| DAC f9 | S:1118 `os_dac_config`, B9=65545 | waveform codes/frames及lease为runtime-only；DAC owner核trigger/rate及能力；安装不启动waveform |
| SD/MMC f10 | S:1278 `os_sd_host_config`, B10=65546 | 识别出的card属性、command/sector buffer runtime-only；SD owner核bus/width/timing；card metadata接口（若compiled模板提供）NONE |
| Block f11 | generic BLOCK接口 NONE | partition offset/length/read-only及parent沿既有平台/包root，不造geometry默认；NorBlock包primary0x10000b01以该包P:1作为profile，owner为包；真实geometry为输出 |
| MTD f12 | generic MTD接口 NONE | region资源沿既有平台/包root；W25 primary0x10000c01以该包P:1作为profile，W25 owner；geometry不可由defaults覆盖 |
| Ethernet f15 | S:1141 `os_net_config`, B15=65551 | PHY/clock/routing为平台引用；packet/lease/socket参数运行输入；NET owner核MAC/MTU/协商与实际能力 |
| USB Host f16 | NONE | controller/PHY/VBUS资源及容量按平台wire/profile；动态 USB_INTERFACE f17、USB_ENDPOINT f18接口亦NONE；运行枚举endpoint record不能成为board默认 |
| USB Device f19 | NONE | 静态class recipe属于所选包声明的不可变配方/field map，非active endpoint config；没有选中具名recipe包就无该recipe输入；USB device endpoint config及token/buffer运行态 |
| Display f20 | NONE | S:1131 mode是所选panel包模式列表NESTED元素，父为该已声明包root；没有panel包就不接受孤立mode list；surface地址/present为runtime-only；panel owner校验模式/timing |
| Camera f21 | S:1096 `os_camera_config`, B21=65557 | sensor/bus/clock引用平台；frame lease及DMA地址runtime-only；Camera owner核格式/尺寸/rate及能力；安装不开始捕获 |
| Audio f22 | S:1010 `os_audio_config`, B22=65558 | codec/clock引用平台；period bytes/lease runtime-only；Audio owner校验方向/format/channels/rate/period；安装不Start |
| Sensors f23 | S:1284 `os_sensor_config`, B23=65559 | batch.values/capacity输出buffer及sample/context运行态；Sensor owner核interval/trigger/channel mask；安装不自动订阅 |
| RTC f24 | NONE | clock/backup/power与alarm容量走平台；校时calendar/absolute alarm runtime-only，不固化当前时间 |
| Watchdog f25 | S:1334 `os_watchdog_config`, B25=65561 | Feed运行操作；WDT owner校验timeout/window/error/不可停能力；安装profile不得违反原owner的显式Start语义 |
| Entropy f26 | NONE | controller/resources及健康/池容量归所选平台binding/profile；caps/state/result/buffer为runtime-only，不创造伪专业config |
| CRC f27 | NONE | S:1115 `os_crc_profile`及其字段metadata是runtime-only；Compute/Submit的operation和Begin显式给profile，不能要求无消费者的board算法default；只有Begin创建owned incremental context |
| FMC f14 | S:1152 `os_fmc_options`, B14=65550 | S:1153 target、S:1154 SDRAM timing、S:1147 async timing、S:1150 sequence、S:1045 command、S:1187 geometry皆NESTED；原 `os_fmc_validate_options`；已求解plan/domain handle运行态 |
| QSPI/OSPI f13 | S:1258 `os_qspi_options`, B13=65549 | S:1257 command template、S:1260 value phase、S:1261 window NESTED；原 `os_qspi_validate_options`；单次command payload/mapped地址/lease运行态 |

非family provider、transport及包root按下表投影；家族root不在此重复登记。已有公开getter不变；其它root通过既有私有 `os_typed_session_default_get` 按generated root key读取，字段/validator/factory recipe以专业owner为准。`RESOURCE=1/DEVICE_DEFAULT=2/CLOCK_PLAN=3/CLOCK_OUTPUT=4`保留。

| ROOT source/C type | binding / kind | getter selector、scope → validator owner |
|---|---|---|
| S:1176 `os_dma_route_options` | 6 / RESOURCE | `os_platform_snapshot_get_dma_route(resource_id)` public → memory01 DMA |
| S:1179 `os_memory_domain_options` | 7 / RESOURCE | `os_platform_snapshot_get_memory_domain(resource_id)` public → memory01 |
| S:1203 `os_platform_bus_descriptor` | 8 / RESOURCE | `os_platform_snapshot_get_bus(resource_id)` public → core07 BUS；private validator `os_bus_validate_descriptor` |
| S:2000 `os_transport_policy_options` | 每选中传输family `0x10000000+family_id*256+255` / DEVICE_DEFAULT | `os_typed_snapshot_transport_policy_get(snapshot,descriptor)`与entry getter private → platform02及family |
| S:1223 `os_clock_output_desc` | 10 / CLOCK_OUTPUT | `os_platform_snapshot_get_clock_output(output_id)` public → core07 |
| S:1225 `os_clock_switch_plan` | 1 / CLOCK_PLAN | `os_platform_snapshot_get_clock_plan(clock_node_id)` public → core07 |
| S:1227 `os_irq_descriptor` | 5 / RESOURCE | `os_platform_snapshot_get_irq(resource_id)` public → core07 IRQ |
| S:2004 `os_pin_state_pair_options`→同slot ACTIVE/可选SLEEP view | 4 / RESOURCE | `os_platform_snapshot_get_pin_state(resource_id)` public仅ACTIVE → core07 pin；私有state选择器可读SLEEP，owned pins |
| S:1237 `os_power_domain_descriptor` | 3 / RESOURCE | `os_platform_snapshot_get_power(resource_id)` public → core07 power |
| S:1241 `os_regulator_descriptor` | 9 / RESOURCE | `os_platform_snapshot_get_regulator(resource_id)` public → core07 regulator |
| S:1245 `os_reset_descriptor` | 2 / RESOURCE | `os_platform_snapshot_get_reset(resource_id)` public → core07 reset |
| S:1298 `os_spi_target_connection` | 0x10000201 / DEVICE_DEFAULT | `os_typed_snapshot_spi_target_connection_get(snapshot,descriptor)` private → SPI，核controller/CS |
| P:1 `os_w25qxx_options` | 0x10000c01 / DEVICE_DEFAULT | `os_typed_w25qxx_options_get(default_index)` private → W25 package，父SpiTarget |
| P:1 `os_nor_block_options` | 0x10000b01 / DEVICE_DEFAULT | `os_typed_nor_block_options_get(default_index)` private → Nor package，父MTD |

| NESTED/element（无独立getter） | 所属ROOT |
|---|---|
| S:1001 `os_adc_channel_config` | S:1003 channels |
| S:1100 `os_can_config` | S:2005 initial_config |
| S:1105 `os_can_open_options` | S:2005 open |
| S:1308 `os_uart_open_options` | S:2003 open；原runtime Open类型在默认root中作NESTED投影 |
| S:1306 `os_uart_config` | S:2003 initial_line；原runtime Configure类型在默认root中作NESTED投影 |
| S:1313 `os_uart_rx_profile` | S:1308 rx_profile→S:2003；Session Open后冻结 |
| S:1045 `os_fmc_init_command` | S:1152 commands、S:1150 sequence |
| S:1147 `os_fmc_async_timing` | S:1152 async_timings |
| S:1150 `os_fmc_init_sequence` | S:1152 sequences |
| S:1153 `os_fmc_target_desc` | S:1152 targets |
| S:1154 `os_sdram_timing` | S:1152 sdram_timings |
| S:1187 `os_memory_geometry` | S:1153 geometry→S:1152 |
| S:2001 `os_transport_policy_entry` | S:2000 entries |
| S:1233 `os_pin_setting` | S:1235 settings |
| S:1235 `os_pin_state_options` | S:2004 active/sleep，同一NESTED定义的两次实例 |
| S:1257 `os_qspi_command_template` | S:1258 templates |
| S:1260 `os_qspi_value_phase` | S:1257 instruction/address/alternate→S:1258 |
| S:1261 `os_qspi_window_desc` | S:1258 windows |

| PLATFORM_WIRE（不生成default getter） | description表 |
|---|---|
| S:1199 `os_platform_alias` | aliases |
| S:1202 `os_platform_boot_action` | boot_actions |
| S:1205 `os_platform_cpu` | cpus |
| S:1206 `os_platform_default` | defaults的option header，非专业root |
| S:1207 `os_platform_dependency` | dependencies |
| S:1208 `os_platform_description` | canonical root |
| S:1209 `os_platform_device` | devices，88B primary身份 |
| S:1210 `os_platform_external_memory` | external_memories |
| S:1212 `os_platform_memory_intent` | memory_intents |
| S:1213 `os_platform_placement` | placements |
| S:1215 `os_platform_resource` | resources |
| S:1216 `os_platform_resource_ref` | resource_refs |

UART新root的全局SourceKey已由总工对当前唯一schema registry核空并保留为`SourceKey(0,2003)`，不得占I2C候选2002或手填core slice local ID；root FieldId1/2/3为abi/open/initial_line，element refs分别`SourceKey(0,5)/(0,1308)/(0,1306)`，open.rx_profile ref`SourceKey(0,1313)`。open/config/profile三个既有record供这唯一root嵌套投影，不再创建可写line/profile第二root；嵌套ABI/layout按原UART owner校验。

历史机器基线的39/43/44条或16/18 ROOT计数不构成规范上限。生成必须枚举完整已选SourceKeys registry及上述家族决定；每个selected coverage `(bindingId,SourceKey)`须有唯一kind、codec、validator、materializer及既有public/private读取路径。shared transport S:2000按需要它的compiled binding展开，不能仅按SourceKey去重或给全部family强加transport。NESTED有完整parent root/field链；PLATFORM_WIRE及runtime-only不生成default getter。NONE接口明确四字段全零，不能以遗漏表示NONE。选中USB recipe/panel/partition包须完整登记具名root、版本与validator，未选包不产生孤立输入。分类与当前磁盘实现的差异是后续实施欠项。

三个私有snapshot getter精确声明在`drivers/typed/config/internal.h`，不增加公共C API：

```c
os_result os_typed_snapshot_transport_policy_get(const os_platform_snapshot *snapshot, os_descriptor_id descriptor, const os_transport_policy_options **out);
os_result os_typed_snapshot_transport_entry_get(const os_platform_snapshot *snapshot, os_descriptor_id descriptor, uint32_t operation_class, uint32_t direction, const os_transport_policy_entry **out);
os_result os_typed_snapshot_spi_target_connection_get(const os_platform_snapshot *snapshot, os_descriptor_id descriptor, const os_spi_target_connection **out);
```

Load用**候选自身**`descriptor_id→完整device_id/family_id/binding_id/role/default_first/count`建索引；两个root getter从该snapshot按descriptor找device，再按`(device_id,binding_id,PRIMARY)`找唯一default：transport binding按该device.family_id的local255求，SPI connection固定0x10000201并核family2/parent/controller/CS。root getter返回整份snapshot-owned immutable typed view；entry getter从已物化transport root的owned entries中按operation_class/direction选唯一条目，BOTH覆盖按§6.1，不让调用者解option offset。slot键`(snapshot,default_index,bindingId,SourceKey)`，多operation/direction共享一root，entry无需另缓存。候选validator先核normalized root，物化后跨root prepublish校验可用snapshot getter；旧epoch调用者保活旧snapshot可取旧值。现存`os_typed_transport_get(descriptor,operation_class,direction,epoch,os_transport_policy_entry *out,uint32_t *constraint_index)`及`os_typed_spi_target_get(descriptor,epoch,os_spi_target_connection *out)`只供**active epoch copy**：经guard取现役snapshot引用、调用相应snapshot getter、复制到out再归还引用，不返回borrowed指针，不能替候选或旧snapshot查询。三个新getter均只OS_OK写out，普通线程/dispatcher允许、ISR禁止、失败不分配不改out。

LoadStatic/LoadDtb先归一到同一canonical model，验证PLATFORM_WIRE与所有option extent、binding/role/版本和nested span；对每个**出现的ROOT**（含disabled节点仍提供的root）按owner专业validator检查，checked预留SnapshotBytes，物化typed view/list到未发布snapshot自有arena，全部成功才冻结并发布。RESOURCE/CLOCK从所属资源/clock表取得，不造device default。private materializer仅在Load按`(bindingId,SourceKey)`路由；getter只读已冻结typed slot，不再分配/物化，两个并发getter只见同一完整对象。失败逆序释放未发布snapshot且不改现役epoch/CURRENT：未知compiled binding/缺decoder或validator Unsupported、major不容VersionMismatch、错误类型TypeMismatch、非法extent/值InvalidArgument、容量NoMemory；仅OS_OK写out。borrowed view只到调用者snapshot引用及其plan/context drain结束，绝不指原DTB/static输入或parser临时区；PORT_PRIVATE继续用§3.6独立owned decoder，不强转原option bytes。验收从当前实际ROOT选ADC、PIN、FMC、SPI connection及W25/Nor在C/DTB两路逐字段/ABI/source-map对拍，另测漏getter/错kind/非法nested/NoMemory、并发读/旧snapshot；板上actual report仍单列。

### 3.6 SoC 私有binding的受控引用接口

私有binding ID最高bit为1，必须按完整ID在已编译catalog中精确查找；框架不拆分猜测vendor号或算法。PRIVATE option_kind=PORT_PRIVATE（5），SoC实例及schema ID由port文档固定，例如STM32H7示例0x80010001；它只允许已编译相应decoder读取，不成为通用clock字段。选项内容仍为该port schema生成的pointerfree scalar记录/局部表，不是寄存器执行脚本，不是C内存dump外部格式；Host SDK/DTB decoder与static generator依同一port schema构造相同本地canonical字段。

```c
typedef struct os_platform_binding_options os_platform_binding_options;
typedef struct {
  os_abi_header abi;
  uint32_t binding_id;
  uint16_t schema_major;
  uint16_t schema_minor;
  uint32_t byte_length;
  uint32_t source_default_index;
} os_platform_binding_identity; /* 24 B, alignment 4 */

os_result os_platform_snapshot_get_binding_options(
  const os_platform_snapshot *snapshot, uint32_t default_index,
  os_platform_binding_options **out);
os_result os_platform_binding_options_get_identity(
  const os_platform_binding_options *options,
  os_platform_binding_identity *out);
os_result os_platform_binding_options_get_bytes(
  const os_platform_binding_options *options,
  const uint8_t **out, uint32_t *out_length);
os_result os_platform_binding_options_release(os_platform_binding_options *options);

os_result os_platform_snapshot_get_clock_private_config(
  const os_platform_snapshot *snapshot, uint32_t default_index,
  const os_clock_private_config **out);
```

这四个方法是内核SDK，不是应用访问私有配置入口。get_binding_options是factory，default_index为该snapshot defaults零基索引（0有效），匹配PORT_PRIVATE且compiled binding版本受支持才取得调用者拥有的options引用，并持有snapshot；失败*out=null。越界InvalidArgument，不是private TypeMismatch，未注册decoder Unsupported，major不兼容 VersionMismatch，无容量 NoMemory。调用者可以在获取options后释放自己的snapshot引用，OS引用保证配置数据仍活着。

get_identity中source_default_index为该options源snapshot的defaults零基索引（0有效），供core03 config_info追溯，非长期设备身份；byte_length为实际options extent。get_identity、get_bytes非阻塞query，只有OS_OK写out；get_bytes的const bytes属于options/snapshot，长度精确等于经过界限检查的default.option_size，返回指针绝不来自已释放input DTB/C aggregate。二者只供已编译对应SoC decoder正常解析；byte接口不授权任意执行，也不能绕过类型和版本匹配。所有方法普通线程可调用，query在dispatcher允许，factory/release不在ISR使用；调用者不得并发release同引用又读取它。release归还调用者引用，成功后该handle失效；decoder/config仍持有受控引用时不回收背后bytes。

Load先构造未发布snapshot及受控options引用，调用[core03](../core/03-bsp-porting.md)的`os_clock_private_config_decode(options,&config)`：注册入口为`os_soc_clock_binding_register`，core03按完整binding ID/schema版本选已编译SoC clock decoder；该decoder验证其私有字段、芯片限制与组合，深复制私有参数到自己的有界pool，无硬件动作。成功后立刻`os_platform_binding_options_release(options)`；config不借用options/input bytes，不持snapshot反向引用。解码失败out=null，释放已构造配置/候选临时数据，Load不发布也不改变硬件。

snapshot持有owned config附件，附件映射是OS归一化衍生的运行态记录，不加入PlatformDescription只读输入表或DTB wire：

```c
typedef struct {
  os_resource_id clock_node_id;
  uint32_t default_index;
  os_clock_private_config *config;
} os_platform_clock_attachment;
```

该结构是进程内指针视图，不定wire尺寸、不dump到文件；clock_node_id为neutral goal的provider节点ID，default_index为snapshot defaults零基索引，config为owned core03类型。Normalize依据device/resource引用为每个声明private clock配置的节点生成唯一映射，禁止同节点多份冲突配置、同index指错provider或不匹配binding。共享完全相同config可通过core03 Acquire保留独立引用，不另复制语义或自行修改payload。snapshot内部attachment_count为uint32且受clock/provider预算约束，所有绑定node/index必须在其canonical表中，不能为空config。config附件本身不持snapshot/options；compiled decoder及独立payload引用由core03管理，因此没有snapshot自持环。

`os_platform_snapshot_get_clock_private_config`是内核query，普通线程/dispatcher可用、ISR禁止、非阻塞，只有OS_OK写out。default_index越界InvalidArgument，不是private-clock TypeMismatch，无附件NotFound。成功返回const borrowed config到snapshot引用结束；它不赋予硬件执行资格。需要跨snapshot引用延寿时调用core03 `os_clock_private_config_acquire`得到owned引用，最后`os_clock_private_config_release`；snapshot最后引用回收时逐个归还附件owned引用，destroy失败保留受控存储并报告，不强行回收。原options字节可随snapshot回收，不影响已独立deep-copy config。

协调器从candidate/default_index调用该getter，显式将const config（没有私有选项时NULL）传给core07 clock provider `prepare`，不从goal指针反推来源，不依赖active provider的last config。provider核对binding与source_epoch，在SoC内部计算生成opaque os_clock_prepared_plan；plan通过core03 Acquire持有config或深复制必要小参数，直到安全apply/observe/恢复和release_plan结束。snapshot可在调用者Release之后因coordinator/对象引用继续存活，plan的独立config引用也保证参数不悬空。

通用coordinator只调core07 prepare/apply/observe/release_plan和core03安全hook；私有payload getter为core03 `os_clock_private_config_get_payload(config,expected_binding_id,&payload)`，只供匹配SoC driver内部消费。framework不cast/解析PLL/vendor字段，不复制config内存当wire。config epoch合法性属于外层candidate/source_epoch与prepared plan，不把深复制payload作为actual report。私有C类型、decoder ops、info/acquire/get_payload/release函数唯一owner是core03；本模块只定义snapshot附件映射和getter。

Host projection的device引用字段必须在同一source schema注明允许的family/连接角色与可空性，由此生成IDeviceRef<TRole>属性；内部wire仍为原64位ID。节点声明的StableName同时生成具名目标库成员与manifest事实，descriptor/device数字映射由Host Compiler §4.1自动生成。动态运行ID、ABI/offset字段不成为用户可写的Host输入；不另造手填对照表。

## 4. 时钟、PLL 与启动计划

### 4.1 ClockPlan 记录

```c
typedef struct {
  uint32_t stage;
  uint32_t operation;
  os_resource_key provider;
  os_reservation_id reservation_id;
  uint32_t parameter;
  uint64_t timeout_ns;
} os_platform_boot_action; /* 32 B, alignment 8 */
```

通用框架只处理desired_hz、容差、依赖、启停、期限和实际observed_hz，不计算PLL乘分频或芯片寄存器。各SoC已编译binding/provider校验其参数及revision/供电限制并准备私有硬件计划；实际频率必须满足目标容差，observed不得覆写desired。enabled=0不允许被enabled consumer引用。

boot stage 固定 SAFE_INTERNAL=1 CORE_CLOCKS=2 EXTERNAL_MEMORY=3 SERVICE_PROVIDERS=4 DEVICES=5 APPLICATION=6；operation固定PREPARE_PROVIDER=1 ACTIVATE_PROVIDER=2 VERIFY_READY=3 RELEASE_BOOT_RESERVATION=4。PREPARE/ACTIVATE/VERIFY的provider是完整os_resource_key(kind,id)，两个成员必须合法并按kind域精确查找，reservation_id必须0；CLOCK provider的PREPARE/ACTIVATE/VERIFY把parameter解释为本代规范`clocks[]`零基goal index（0有效），其`os_clock_switch_plan`须匹配该完整CLOCK资源/输出与binding1/schema；非CLOCK仍以本代`defaults[]`零基index取其对应binding，二者不可混用。CLOCK的SoC PORT_PRIVATE配置是与clock node显式关联的可选attachment，有则另按自己的default index读取，无则config=NULL；goal index绝不冒充private default index。`RELEASE_BOOT_RESERVATION`仅指selected BSP BootOnly actual report中已存在、可释放的**临时**非零reservation ID，Host先核已pin Board事实，MCU执行前在同一BootOnly report按ID/purpose/owner/backing及当前占用再核；provider.kind/provider.id/parameter均0。它不引用common plan新增claim ID，不释放live KMM/UMM heap、code、stack、DMA或仍有consumer的占用，未知/不安全零释放拒绝。timeout_ns为阶段期限。boot记录offset为stage0/operation4/provider8/reservation16/parameter20/timeout24；table stride32，对齐8，由Host/C/DTB同schema同步生成。通用阶段由依赖共同约束；芯片内部voltage/flash wait states/安全钟及寄存器步骤由其port私有prepared plan和architecture safe hook执行，不在平台boot_action枚举中暴露芯片步骤。核间协调和monotonic timebase连续性由通用契约验收。

时钟goal/provider记录的唯一C类型与编码在[core/07](../core/07-platform-resource-providers.md)：clocks span stride为芯片无关os_clock_switch_plan，clock_outputs stride为os_clock_output_desc；本模块不复制字段。CPU.root_clock_id、外设CLOCK引用和外存clock_id均是独立os_clock_output_id，parent输出依赖使用同一ID空间。clock provider node和输出ID不冲突；输出ID只表示可消费资源身份，不携带P/Q/R或寄存器selector。CLOCK resource.id=output_id，provider_device_id选具体provider，provider_index是binding分配的逻辑连接索引，不是硬件PQR编码或数组身份；physical输出对应关系只在SoC binding/provider内部解释并核对实际存在。生成器与loader校验ID/parent/enabled，driver验证其私有配置合法性。

一个clock provider提供多个stable output_id，CPU、存储、外存各引用所需输出；关闭一个输出只使其consumer依赖不可用，修改共享源仍牵连全部相关consumer。通用结构没有PLL M/N/P/Q/R、fraction、VCO、电压档和硬件寄存器位。Host SoC class library可以保留对应binding schema定义的这些私有typed属性，规范化后由已编译对应binding持有受控私有配置，不扩散到统一PlatformDescription字段；STM32H7例位于[ports/stm32h7-clock-binding](../ports/stm32h7-clock-binding.md)，不是所有芯片必须实现的framework模型。

NativeStartup是pre-Load reset阶段，程序由同一C#声明post-probe解析/P6生成并由[core03 §1.2](../core/03-bsp-porting.md)唯一native入口执行。selected H723 CPU/PLL1P/Q在本epoch为immutable SELF_STARTED/ALWAYS_ON/FIXED_RATE，仅Observe；相关build-owned program不作为later private executable attachment。Load对向此owner提供的private programming附件返回Unsupported，对expected goal/source失配独立拒绝；equal output Hz不授权替换compiled early-program完整identity/values。运行改变该program/source返回reboot-required/Unsupported且零写、不自动reset；相同program可Observe后复用。FMC只activate自己gate/mux，不重播祖先PLL。

### 4.2 启动无环与内存发布

不可替换的安全启动 profile 存内部 ROM，并只用芯片确定可用的内部时钟、内部 RAM 与配置读取设施。先建立安全 profile，再从内部 flash 或临时安全配置下的 SD/网络等取得 DTB。用于读取配置的设备只能依赖安全 profile 已 ready 的资源；不能出现“读 SD 中的配置才能开 SD 所需 clock”。

完整候选校验后，按 stage/DAG 应用核心 clocks → memory controllers → 确认外存 ready → 加入 allocator/pools → 服务与外设。外部 RAM 初始化失败不加入 heap、不用于 parser arena、stack 或 DMA pool；需要外存的 consumer 保持 Unavailable。加载 arena/switch coordinator/safe hooks 的固定工作区位于不会被本次配置撤销的内部内存。

## 5. 内存意图、用途与外部 SDRAM

### 5.1 MemoryIntent 与 placement

```c
typedef struct {
  os_platform_id region_id;
  os_platform_id domain_id;
  uint64_t desired_base;
  uint64_t desired_length;
  uint32_t cache_policy;
  uint32_t cpu_permissions;
  uint32_t usage_flags;
  uint32_t reserved;
} os_platform_memory_intent; /* 40 B */

typedef struct {
  os_platform_id region_id;
  uint32_t purpose;
  uint64_t offset;
  uint64_t length;
  uint32_t alignment;
  uint32_t owner_id;
} os_platform_placement; /* 32 B */
```

region_id 使用 platform/01 的 os_backing_id 身份，domain_id 使用 os_memory_domain_id 身份；字段以同宽 os_platform_id 表示只为canonical本地统一布局，不新增identity。region_id/domain_id 只能引用真实 port 报告或已编译 memory provider 能建立的 region；不能用 DT 创建不存在的 TCM/master。cache_policy 和 cpu_permissions 引用 platform/01 的编码，usage_flags 为 HEAP=1 DMA_POOL=2 CODE=4 STACK=8 MAPPED=16；同一范围实际 ownership 与 reservation 由 memory manager 校验。purpose 为 HEAP=1 DMA_POOL=2 FIRMWARE_RESERVED=3 EARLY_ARENA=4 SERVICE_BUFFER=5，owner_id=0表示系统；非零值为同一sealed snapshot内已选`os_platform_device.descriptor_id`，不新增build-owner catalog。地址、offset+length、重叠、alignment、linker reservations、MPU 能表达性和实际 master 可达性共同校验。

每个desired`os_platform_placement`与BSP actual`os_memory_reservation`先在同一sealed snapshot按placement.owner_id=0系统、非零descriptor_id唯一反查所选device的完整u64 DeviceId（缺失/未选/重复在claim前拒绝），再按[platform01 §2](../platform/01-memory-master-dma.md)的封闭purpose语义而非数字等值核。common唯一有界物理claim ledger受现有boot/transition排他门保护：对同BackingID、同full owner、兼容purpose的exact/contained actual A复用并保留A超出desired D的余部；D扩A时只对`D-A`经真实空闲/Ready/CPU+DMA view及linker核后逐段登记OS-owned新claim。**全部新差集reserve成功是plan线性化点**；任一失败只撤本plan新claim，不交可报告plan。与其它owner/HEAP-DMA_POOL/code/stack/firmware占用重叠拒绝。实际报告由原actual rows+成功新增claim构成，不从desired复制。零硬件修改abort只撤新增claim；live KMM/UMM heap extent不得撤销/缩小/改purpose，后验失败留真实retained/fatal路径。DMA_POOL独占claim不等于已经进入UMM。这里的prepare/get/verify/commit私有操作名仅为实施示意，不新增公开C API、allocator或配置字段。

placement 不是在运行时搬迁 heap/code/stack 的指令。现有分配或取指依赖的 region base、geometry、用途改变返回 Busy/Unsupported；首版不自动搬迁。候选 desired 属性与实际 normalized report 保持独立。

### 5.2 FMC 外存记录与 SDRAM typed profile

```c
typedef struct {
  os_device_id controller_device_id;
  os_platform_id region_id;
  os_platform_id clock_id;
  uint64_t base;
  uint64_t length;
  uint32_t bank;
  uint32_t kind;
  uint32_t enabled;
  uint32_t default_index;
  uint32_t provider_binding_id;
  uint32_t reserved;
} os_platform_external_memory; /* 56 B */


```

kind 固定 SDRAM=1 SRAM=2 NOR=3 NAND=4 QSPI_RAM=5；default_index引用defaults表，绑定FMC或QSPI的专业typed描述。SDRAM geometry、timing与初始化命令的唯一C类型定义在[drivers/fmc-memory](../drivers/fmc-memory.md)，其os_fmc_target_desc、os_sdram_timing等typed表组成binding options aggregate，offset/count相对该options首字节，由default.option_offset/size限定。平台不另定义第二SDRAM profile。bank 是控制器定义的物理 bank 标号。external_memory.controller_device_id/bank在FMC os_fmc_options.targets中选出唯一target；region_id等于target.backing_id，base/length等于target.geometry.mapped_base/capacity_bytes，default_index指controller的FMC aggregate默认选项，不能指任意设备的options。SDRAM容量按FMC模块含rank的唯一geometry公式核对，检查运算范围、芯片连线、bank共享时序、CAS/clock与后端能力。

CAS、burst、mode和power-up delay的字段与编码由FMC binding唯一规定。所有 timing 保存 datasheet ns 及最低 cycles，计划按照实际 clock 以向上取整得到最低等待；refresh 是每次最大间隔，按[FMC owner §3](../drivers/fmc-memory.md)向下取整，扣device safety与SoC caps固定延迟，再在实际counter区间选不超过上界的值；高于寄存器max时取max会更频繁刷新，低于min或无法编码才拒绝。不能把特定 H7 示例减数写成通用常数，也不能降低普通最小timing以迁就硬件。共享 bank 与寄存器编码由FMC整组预检。

冷启动流程：clock/power/pins ready → controller timing → 等待上电 → clock enable/precharge/auto-refresh/mode load → refresh运行 → 实际状态核验 → report Ready → allocator/pools/consumers可用。HAL init成功不自动等于memory Ready。测试写入只在未发布且明确可测试范围内，不破坏现役数据。

runtime 仅在后端声明支持、geometry/base不变、有安全内部代码/stack/IRQ、协调全部CPU及DMA消费者后，允许进入self-refresh保持数据并更换clock/timing；否则 Unsupported。不得将完整冷初始化序列当成保数据重配。QSPI/OSPI mapped/XIP采用相同存活访问屏障，不能关闭本次执行代码正在使用的映射。

## 6. 全家族配置覆盖与专业字段 owner

本模块承载专业 defaults，精确 C 类型、枚举值、字段合法组合由相应家族 md 的唯一 schema 定义；不在此复制另一份 CAN/SPI 等配置结构。binding catalog 的每一项固定 family_id/binding_id/major/minor/typed options类型、generated Host字段和DTB属性映射，必须由 generator 同时输出 validator 和 C initializer。

| 领域 | Host平台对象必须表达的配置 | 不属于配置的运行请求态 |
|---|---|---|
| CAN/CAN FD | controller、nominal/data timing、mode、transceiver、pins、IRQ、队列预算引用 | 每帧ID/payload、Request和事件 |
| SPI | bus clock/resources；各target的CS、mode、word bits、最大Hz、延迟 | 每次segments和TX/RX buffer |
| I2C/I3C | controller频率、地址模式、target地址/能力、pins、恢复能力 | 本次消息、动态地址分配实际状态 |
| UART | line defaults、flow control、RS485控制、RX pool/profile | 本次bytes、常驻RX lease |
| GPIO/pinctrl | 物理pin、mux、pull、drive、睡眠状态、逻辑别名 | 当前采样值、事件序号 |
| Timer/PWM/capture | clock、channel、trigger route；PWM默认period/duty/polarity | Timer Arm/deadline/capture options、捕获结果、一次波形请求 |
| ADC/DAC/采样 | channels、reference、clock、trigger、sample/format、DMA和pool | period归属和采样数据 |
| SDMMC/block/MTD | bus width、可用频率、card detect、power、storage geometry能力、默认policy | 卡实际枚举结果、读写sector |
| FMC/QSPI/OSPI | 外存geometry、timing、refresh、mode/mapped意图、用途 | 当前Ready及存活内存引用 |
| Network MAC/PHY | PHY address/link接口、clock、reset、IRQ、RX/TX池与MTU限制 | IP/socket、实际link/packet归属 |
| USB | host/device/OTG、PHY/VBUS、clock、role policy、endpoint资源预算 | 枚举产生的子实例与transfer |
| Display/camera | resolution/format、bus width、timing、pixel clock、pins、bufferplacement | frame/surface lease与当前内容 |
| Audio | I2S/SAI slots/format、sample clock、codec关联、period预算 | 音频period数据与xrun |
| Sensor | bus target、channels/units、IRQ、power、采样default、校准来源引用 | 实际sample和测量timestamp |
| RTC/watchdog | backup clock、alarm/唤醒、保留；watchdog timeout/window/default启用 | 当前时间、feed与reset cause |
| Entropy/CRC | clock/resources、entropy源能力及容量；CRC接口profile明确NONE | entropy bytes；CRC每次Compute/Submit/Begin显式algorithm profile与context |

新家族新增一份 binding 和自己的专业模块，不改成万能 SendBuffer。所有已声明字段必须有应用者及验收，未有 compiled backend 的 binding Load返回Unsupported；动态配置不加载新机器代码。

### 6.1 传输方式配置（唯一策略来源）

Host板配置必须给每个启用的传输实例/操作类别/方向声明唯一模式，缺项拒绝，不采用大小阈值、prefer-DMA或自动fallback。模式为PIO轮询=1、IRQ=2、DMA=3（OS_TRANSPORT_MODE_）；这是配置编码，family backend已有execution=0/1/2的字段由生成adapter显式转换，不能直接cast。同步/异步应用调用不决定模式，DMA完成用IRQ也不改变其DMA配置分类。

使用既有device defaults/option aggregate挂接，所有传输family保留local_id=255为TRANSPORT_POLICY子binding，binding_id=0x10000000+family_id*256+255、family/role继承设备、schema1.0、option_kind=DEVICE_DEFAULT。它与基础专业default以(device,binding_id,role)区分，不能因为role同为PRIMARY误拒；同key重复仍拒绝。不是新增root表、VFS或第二配置权威。无传输的GPIO/FMC观察等family不要求此附件。

```c
typedef struct {
  os_abi_header abi;              /* 0 */
  uint32_t entries_offset;        /* 8, relative to this option */
  uint32_t entries_count;         /* 12 */
} os_transport_policy_options;   /* 16 B, align4 */
typedef struct {
  uint32_t operation_class;       /* 0 */
  uint32_t direction;             /* 4: NONE=0 TX=1 RX=2 BOTH=3 */
  uint32_t mode;                  /* 8: PIO=1 IRQ=2 DMA=3 */
  os_transport_path_id path_id;   /* 12: DMA path, non-DMA=0 */
  uint32_t allow_bounce;          /* 16: DMA 0/1, non-DMA=0 */
  uint32_t reserved;              /* 20: zero */
} os_transport_policy_entry;     /* 24 B, align4 */
```

entries从16开始4对齐，count正数且受device配置预算约束，总option_size=16+24*count；offset/count完整验证。DTB属性对应operation-class/direction/mode/path-id/allow-bounce，Host镜像与C同源。DMA path的device/direction必须与实际报告相符；SPI双向若有分立DMA path则同class分别TX/RX两条且mode相同，BOTH仅允许一条实际支持双向的path。禁止重叠direction规则或未覆盖操作，不能以先后顺序覆盖配置。

operation_class仅标识协议类别，不按长度推断：SPI/I2C/UART/CAN/普通block/MTD/QSPI/USB数据/NET均DEFAULT=0；ADC/DAC为FINITE=1、STREAM=2；SDMMC为COMMAND=1、METADATA=2、SECTOR=3。USB动态子实例继承controller/endpoint方向的已验证策略；经父transport实现的MTD/block/sensor等逻辑子设备不另要求重复策略附件，由其实际transport target策略执行，不能再覆盖父总线的方式。MTD/block的此类compiled binding以内部FORWARDED route=4保留CPU buffer并提交父typed API，dma字段为零，不要求逻辑层硬件path；它不是本表第四种Host mode，不能写入TransportPolicy.Mode。其它具备传输的family使用DEFAULT=0；无payload操作不准备DMA mapping；QSPI仍向backend传入已选execution，DMA command-only按其family明确的控制阶段完成能力执行，不能因mapping为空改方式。SDMMC COMMAND direction=NONE且仅PIO或IRQ合法，METADATA/SECTOR按TX/RX或BOTH覆盖；CMD-only不受sector DMA设置影响。UART必须独立TX、RX两项，允许不同模式，双向硬件组合不支持则配置拒绝。I2C一个transaction和SPI一个transaction的两方向须同mode，不允许以segment长度临时换mode。

Load与Host验证模式、类别、覆盖/重复、实际cap/path/资源引用及组合约束；不支持模式Unsupported，缺项/冲突ConfigConflict，非法枚举InvalidArgument。运行按已选方式执行；DMA不可direct时仅在allow_bounce=1且合格池存在才bounce，其他结果依platform01，不自动PIO/IRQ。改方式是平台配置switch，需完整影响闭包停止并发布新epoch，不是普通Configure的隐式副作用。

## 7. 公共平台 API、结果与权限

### 7.1 类型与状态

```c
typedef struct os_platform_snapshot os_platform_snapshot;
typedef struct os_platform_switch os_platform_switch;
typedef struct os_platform_config_owner os_platform_config_owner;

typedef struct {
  os_abi_header abi;
  uint64_t candidate_revision;
  uint64_t previous_epoch;
  uint64_t effective_epoch;
  os_result result;
  uint32_t phase;
  uint32_t affected_devices;
  uint32_t failed_devices;
  uint32_t rollback_confirmed;
  uint32_t reserved;
} os_platform_switch_result; /* 64 B */

typedef struct {
  os_abi_header abi;
  uint64_t effective_epoch;
  uint64_t candidate_revision;
  uint32_t phase;
  uint32_t affected_devices;
  uint32_t retained_snapshot_count;
  uint32_t resource_flags;
} os_platform_switch_progress; /* 40 B */

os_result os_platform_config_owner_acquire(os_deadline deadline, os_platform_config_owner **out);
os_result os_platform_config_owner_release(os_platform_config_owner *owner);
os_result os_platform_description_load_dtb(const uint8_t *bytes, uint32_t length,
                                           os_platform_snapshot **out);
os_result os_platform_description_load_static(const os_platform_description *description,
                                              uint32_t byte_length,
                                              os_platform_snapshot **out);
os_result os_platform_snapshot_release(os_platform_snapshot *snapshot);
os_result os_platform_switch_begin(os_platform_config_owner *owner,
                                    os_platform_snapshot *candidate,
                                    os_platform_switch **out);
os_result os_platform_switch_wait(os_platform_switch *transition,
                                   os_deadline deadline,
                                   os_platform_switch_result *out);
os_result os_platform_switch_get_result(os_platform_switch *transition,
                                         os_platform_switch_result *out);
os_result os_platform_switch_get_progress(os_platform_switch *transition,
                                           os_platform_switch_progress *out);
os_result os_platform_switch_cancel(os_platform_switch *transition);
os_result os_platform_switch_release(os_platform_switch *transition);
```

phase 固定 PRECHECK=1 QUIESCING=2 STOPPED=3 APPLYING=4 VERIFYING=5 PUBLISHING=6 RESTORING=7 TERMINAL=8。switch_result仅承载终态，phase固定TERMINAL；terminal result只允许 OK、CANCELLED、普通具名失败或 PARTIAL_FAILURE。Wait 的返回说明方法结果；out.result 才是切换结果，与公共 Request 的规则一致。current effective_epoch 始终对应当前可供执行的 registry/graph/report 状态；quiesce/apply中它可指旧epoch但受影响对象为 Unavailable，不意味旧硬件可操作。

progress.resource_flags bits为SNAPSHOTS_RETAINED=1 SERVICE_COOKIES_RETAINED=2 APPLICATION_LEASES_PENDING=4 CALLBACKS_PENDING=8 PREPARED_PLANS_PENDING=16，其余0。它们不是os_result.flags，也不代表Load后仍借用原始input。get_progress返回OS_OK只表示这次进度快照查询成功，即便phase TERMINAL也不能取代GetResult判定切换成功；retained_snapshot_count按真实内部引用对象数报告0/1/2，非引用计数总和。

platform domain detail 固定：BAD_FORMAT=1 BAD_REFERENCE=2 BAD_DEPENDENCY=3 BINDING_UNSUPPORTED=4 CLOCK_RANGE=5 MEMORY_IN_USE=6 SERVICE_BUSY=7 BUDGET_EXCEEDED=8 APPLY_FAILED=9 VERIFY_FAILED=10 RESTORE_FAILED=11 STALE_CANDIDATE=12 SAFE_HOOK_MISSING=13。公共code由core01定义，不能把detail当公共返回码。

### 7.2 每个方法的完整契约

所有输入指针/输出结构非null；load_static的byte_length是调用者实际aggregate extent，生成调用方传sizeof完整aggregate；先验证byte_length至少覆盖header且total_size<=byte_length，再验证每个span、完整record、options和字符串NUL。保护模式先验证完整实际输入范围；不能只读header后盲信自报长度；调用者初始化输出可扩展结构abi。失败load/begin/acquire设置out handle为null。query/wait只有OS_OK写out；Pending、Timeout和其它非OK保持out原值。进度由独立get_progress获得。

| 方法 | 输入/状态和输出所有权 | 线程、等待和失败 |
|---|---|---|
| config_owner_acquire | 从namespace已有权限判定取得全平台配置owner引用；不创建第二权限图。成功*out有效 | 普通线程；非配置管理主体PermissionDenied；deadline限制等owner，本次Timeout无引用；无资源NoMemory |
| config_owner_release | 归还owner；关联switch pending时Busy，不销毁权限引用 | 普通线程，非阻塞；已释放句柄不得再次使用 |
| load_dtb | bytes+length为完整DTB；复制必要数据到受控arena，成功*out取得snapshot引用，返回后原始bytes可释放 | 普通线程同步解析；不访问硬件。格式InvalidArgument/BAD_FORMAT，bindingUnsupported，versionMismatch，预算NoMemory/ BUDGET_EXCEEDED |
| load_static | 输入description+byte_length真实extent，校验total_size/schema/spans与所有规范约束，复制到OS不可变snapshot；不长期借用调用者C对象 | 普通线程；不把巨型aggregate放任务栈。与DTB相同错误语义 |
| snapshot_release | 释放调用者引用；OS/现役对象仍持有的snapshot不销毁。成功后调用者句柄失效 | 非阻塞；可在Begin后归还调用者引用，OS引用保证事务寿命 |
| switch_begin | owner有效且有权限；candidate有效且产品/schema匹配；全局只允许一笔。成功*out取得token，OS持有candidate、旧snapshot及owner | 普通线程非阻塞接纳；Busy、PermissionDenied、NoMemory、Unsupported、ConfigConflict；失败无新事务无硬件副作用 |
| switch_wait | token有效；只有OS_OK输出终态，terminal可重复读取相同结果 | 普通线程，可阻塞；deadline只限制这次wait，Timeout不取消且out不变；dispatcher/ISR InvalidContext |
| switch_get_result | token有效；Pending保持out不变，OS_OK输出永久固定终态结果 | 普通线程/dispatcher非阻塞；ISR禁止。Pending不允许release或宣称生效 |
| switch_get_progress | token有效，OS_OK输出进度快照；phase/epoch为该原子读取时状态，非terminal结果。resource_flags为本模块具名内部资源事实，retained_snapshot_count反映OS持有候选/旧快照的计数 | 普通线程/dispatcher非阻塞，ISR禁止；非OK不改out，无等待，无归还任何引用 |
| switch_cancel | token非terminal时记录取消意图；terminal时OK且保持原结果；返回OK不是已恢复 | 普通线程/dispatcher非阻塞；不在ISR执行。不能绕过lease/cache/服务屏障 |
| switch_release | terminal且切换所依赖callback全部drain才能释放token/result slot；其余Busy | 非阻塞；成功句柄失效，重复wait只能在release前 |

Load 输出不可变规范snapshot，本身不预留硬件，不使当前实例Ready。解析临时工作区和snapshot容量由平台预算，负载过大明确拒绝，不静默删节点。candidate记录加载时产品能力版本，不把加载时的epoch当其硬件状态；Begin核对现役基线，precheck再次验证actual报告和已有引用。已被其他switch消耗并成为旧候选的snapshot可再次Load生成新candidate；同一已激活snapshot直接重复Begin返回InvalidArgument/STALE_CANDIDATE，避免无意重放。

### 7.3 非终态输出与结果示例

```c
os_platform_switch_result terminal = sentinel_result();
os_result r = os_platform_switch_get_result(change, &terminal);
if (r.code == OS_PENDING) {
  /* terminal保持原哨兵，查询独立进度。 */
  os_platform_switch_progress progress = platform_progress_output();
  r = os_platform_switch_get_progress(change, &progress);
  if (r.code == OS_OK) show_phase(progress.phase, progress.effective_epoch);
}
r = os_platform_switch_wait(change, finite_deadline, &terminal);
if (r.code == OS_TIMEOUT) { /* terminal不变；可再次wait或提交cancel意图。 */ }
if (r.code == OS_OK) {
  /* terminal.result可为IO_ERROR/PARTIAL_FAILURE/CANCELLED，不能当切换成功。 */
  record_switch_result(terminal.result, terminal.effective_epoch,
                       terminal.rollback_confirmed);
}
```

示例中sentinel_result/platform_progress_output是调用者为core01 abi输出规则初始化结构的本地helper，不是新增OS API。Cancel之后GetResult仍可能Pending且out不变，GetProgress OS_OK可见RESTORING；恢复失败的Wait OS_OK携带terminal.result=PARTIAL_FAILURE、rollback_confirmed=0。任何Wait超时均不产出临时“失败终态”。

## 8. 运行重配事务与原子发布

### 8.1 计算完整影响闭包

闭包包含被改节点、祖先provider以及所有共享consumer，迭代到不再新增。改变PLL影响全部其后clock/bus/UART/SPI/timer/CPU/SDRAM；pin/reset/power共享边、DMA route、memory属性/placement、服务挂载/网络link也属于闭包。描述无变更的实例可以被依赖牵连停止，但不因此更换稳定identity。

precheck在任何硬件修改前验证后端runtime change mask、安全hook、预算、已编译binding、可逆计划和服务协调能力。不能安全在线修改的 CPU root clock、watchdog、external RAM/XIP 返回Unsupported；可释放但仍在用的文件/memory返回Busy。申请配置owner不自动拥有任意强制销毁应用数据的权限。

### 8.2 执行次序

1. 固定现役epoch，持有old/candidate；reserve所需result/workspace，在串行coordinator中计算diff和完整闭包。
2. 在registry barrier阻止闭包新open/Submit/Acquire，未受影响实例继续服务；prepared execution plans也撤销并归还资源，不能只停已启动DMA。
3. 启动filesystems/network等服务屏障；storage需flush并安全冻结或unmount，网络需停止出队、报告link变动和结算packet，不丢失拥有权。
4. quiesce生命周期owner：停止producer，终结in-flight请求，归还借用buffer/cache/copyback，允许应用在Closing归还lease，drain所有已排队/运行callback及reliable completion。
5. provider逆拓扑stop；app heap/code/stack/mapped存活引用单独核查，不被“Request为0”掩盖。
6. 按候选依赖顺序应用clock/pins/power/memory/devices；正常application入口仍被barrier阻挡。CPU clock/外存critical区由驻安全内部区域的architecture hook执行。
7. BSP读取真实硬件状态，platform01 collector归一化epoch0 actual report，校验actual与desired；core02在锁外准备全新独占frame/report/map/path/state/graph/snapshot-view，预留old/new/retired及引用容量。带epoch旧对象不可原地改值。
8. core02在inode写锁下最终核对新增/变更路径，再于短publication gate为stage私有头赋同一新epoch、一次交换active frame。随后服务commit/drain与finish仅开放实际Ready gate；这些均成功才给唯一OK terminal。

第7步可启动硬件以核实ready，但应用在第8步前不可使用新实例。reader含原始ReportAcquire、registry/namespace、graph与DMA planner须在同一frame捕获owned引用；两个独立API调用跨提交时须比较epoch。CPU多核发布使用既有OS同步和memory ordering原语，旧prepared plan提交必须检查epoch并拒绝；旧表保留至所有引用结束。commit短锁内无backend、malloc、大表复制、回调、allocator或阻塞动作。

### 8.3 内核调用的唯一owner和次序

协调器属于本模块。它持有switch token、old/candidate snapshot引用、core02 os_registry_epoch_transition与core04 os_runtime_service_transition；不自定义第三个publisher或service cookie。接口原型唯一见[core02](../core/02-device-namespace.md) §7及[core04](../core/04-runtime-compat-diagnostics.md) §2–3。

具体调用为：`os_registry_epoch_prepare(owner,candidate,source_epoch,&registry_transition)`关闭完整闭包gate并持有graph/report；构造core04 options（source_epoch、affected_devices/count来自此闭包、action=RECONFIGURE、内部执行deadline）调用`os_runtime_services_prepare(&options,&services)`；`os_runtime_services_freeze(services,deadline,&service_result)`真实完成flush/packet/console冻结，然后执行core05/core06停止和provider apply。内部执行deadline是产品switch预算，不是任一调用者Wait的deadline，Wait Timeout不改变它。freeze Timeout保持token/cookie及引用，可以同token继续，或受控restore；硬件仍未修改。

普通发布取得并验证actual epoch0 report后才调用`os_registry_epoch_publish(registry_transition,actual_report,states,count,&publication)`；私有首次BOOT_ONLY例外按[core02 §9.3](../core/02-device-namespace.md)先以NULL actual预留同一frame/空最终report槽供资源祖先图与CLOCK，再在CLOCK Observe后将最终actual normalize到**原预留slot**并attach，附着前不得Commit或让应用读取；SAFE_INTERNAL临时report不附stage。core02内部按[core02 §9.3](../core/02-device-namespace.md)的唯一私有`publication_prepare/commit`完成同frame提交，不允许Loader先单独publish报告、registry或resource graph。states完整覆盖影响实例，真实Ready/Failed原因由coordinator填入；调用`os_runtime_services_commit(services,publication.effective_epoch,&service_result)`；只有全部服务commit和drain确认后`os_runtime_services_release(services)`、`os_registry_epoch_finish(registry_transition)`才解除Ready gate。发布完成不是事务已成功，service commit失败进入恢复或明确PartialFailure，不先产生OK terminal。

恢复已确认旧硬件时调用`os_registry_epoch_restore(registry_transition,actual_report,states,count,&publication)`，旧拓扑以新的单调epoch发布，然后`os_runtime_services_restore(services,publication.effective_epoch,&service_result)`。若无法确认全部恢复，则按实际安全topology走publish并给失败states，服务按实际epoch恢复或保持Unavailable。没有cookie release条件时保留services/parent graph/snapshot，不强行回收；get_progress反映仍持有引用，switch不得伪造drain。core04提供的Failed服务必须保留其实际访问依赖；core02 finish只打开Ready且服务已允许的gate。

prepare失败时尚无硬件修改，core04逆序释放已准备cookie，coordinator仅在原状态安全确认后core02 finish撤候选；失败*out=null规则属于factory，不得因此丢失已接纳switch token。apply后所有失败通过同一switch终态收口，token结果只释放一次。

### 8.4 身份、timeout和恢复

未变且接口语义兼容的实例保持Device/Session身份；接口/关键配置改变或removed实例，旧Session完成关闭，成功切换后的新实例使用新generation。应用需重新open；旧Session不得透明绑定到另一控制器。旧terminal Request token可继续读取/释放。

Wait Timeout只退出wait。quiesce尚有app lease时继续保留backing，candidate不发布，GetResult返回Pending且out不变；GetProgress成功输出QUIESCING与真实epoch；应用归还lease后事务可前进。超时不强制回收buffer、context或应用内存；需要撤回时明确Cancel。

Cancel在apply前也需恢复已停止的原设备和服务，确认后才产出Cancelled。apply开始后Cancel进入同一RESTORING流程；停止候选硬件、按逆序恢复old设置、重新采集actual报告、确认数据有效及服务屏障撤销。只有全部恢复确认才恢复原拓扑Ready并通过registry restore发布新单调epoch，再给Cancelled/原失败terminal。恢复失败给PartialFailure/RESTORE_FAILED，发布真实可用/失败实例及报告；epoch推进以表达这个实际新状态，绝不假装old snapshot仍可执行。未受影响实例继续服务。

每次事务仅一终态；Cancel和硬件完成竞争由唯一coordinator仲裁。OS持有new/old snapshot直到terminal加关联callback drain；token/result记录直到显式release。配置变更不提供默认用户callback，wait/get_result是接口；此处callback drain指家族及服务的已接纳活动。

## 9. 特殊持续资源与服务契约

| 对象 | 切换限制 | 失败时呈现 |
|---|---|---|
| CPU/timebase | 所有核停机协议、内部执行安全、单调时间连续，clock hook缺失禁止在线切换 | Unsupported；不修改硬件 |
| watchdog | 不可停时持续feed/window由安全路径保证，计划最坏时长必须有预算 | Unsupported/ConfigConflict；不能靠关闭看门狗绕过 |
| RTC/backup | 不因重配其它域reset，保持历法及alarm寿命 | 无安全方案拒绝候选 |
| 已挂载storage | flush/freeze/unmount；普通文件引用不允许一键销毁 | Busy；实际I/O错误保留原语义 |
| network | 协议栈link协调及packet ownership，socket FD保持；不保证连接透明连续 | link/Unavailable/I/O可见 |
| 外RAM | 活跃heap/code/stack与应用memorylease纳入memory-domain阻挡；不自动搬迁 | Busy/Unsupported |
| QSPI/XIP | 内部safe code/stack、所有mapped引用与取指核协调 | Unsupported；不关正在执行的映射 |
| 配置来源SD/网络 | Load已完成复制；切换可停来源；coordinator不能继续借来源buffer | 正常停机；加载后不依赖来源存活 |

服务屏障hook由相应服务模块实现，使用同一token/epoch且纳入事务结果；它们不能绕过普通文件/socket的独立FD寿命。没有freeze/flush支持的挂载consumer不得静默当作可停止。

## 10. 预算、失败诊断与可裁剪实现

构建profile固定最大snapshot bytes、同时保留generation数、parser arena、nodes、resource edges、option bytes、switch slots（首版1活动、若干保留终态）、clock步骤、闭包scratch和safe内部workspace。Load检查候选和保留old/new总预算；不在任务栈分配大描述/SDRAM profile数组，不为所有可能外设保留空表。

静态-only镜像可以裁掉DTB parser及外部加载入口，其返回Unsupported；canonical validator、C描述与同一语义仍存在。无runtime reconfigure的产品可裁掉switch实现，相关入口Unsupported；不能改变类型布局或默许成功。resource/providers按实际enabled依赖链接。

加载错误保留稳定detail和节点/字段/ID来源诊断，提供canonical dump；runtime错误带phase、effective_epoch、失败设备计数及rollback确认，实际每个失败实例通过namespace查询。诊断原始HAL原因可另存，不成为应用判断分支。禁止无界日志；不增加假想攻击者驱动的hash体系。

## 11. 实施交付与可执行验收

实施方交付schema/generator、binding catalog、两路径loader/normalizer、预算和validator、safe boot profile、coordinator、provider/service hooks、canonical dump及sizeof/offsetof断言。以下为验收规范，不是已运行测试结果。

| 场景 | 必须证明 |
|---|---|
| Host编写源唯一 | board.cs及显式组合SoC/library版本；generatedDTS不得反向覆盖源，Host SDK字段与C记录来自同schema |
| Host SPI 500kHz vs Exact1MHz | 生成前OSCFG_UNSUPPORTED_RATE含来源/字段/request/support；无候选产物可激活，Ceiling语义独立验证 |
| Host检查不能代替runtime | 合法Host产物在更小actualcap/revision或资源未Ready平台上，Load/preflight明确拒绝且硬件未改动 |
| C#来源追溯与MCU输入 | Set/Origin对应canonicalfield；MCU仅加载数据，外部DTB含截断/错版本仍拒绝，不加载脚本/程序集 |
| 同Host规范对象生成C与DTB | 排序canonical记录、defaults、paths、resources、通用clock目标、实际输出验证与来源语义完全相等 |
| ROM C/嵌入byte array/外部未对齐DTB | 同结果；外部bytes返回后可销毁；无大栈临时 |
| truncated/header/length/offset/string/ref版本错误 | Load失败、无硬件动作、现役epoch不变、out=null |
| 未编译binding/超budget/SoC binding私有配置非法/引用disabledprovider | 明确Unsupported/NoMemory/InvalidArgument/ConfigConflict，无静默删改 |
| early配置在SD上 | safeprofile先启动所需设施，无clock依赖环，load后可停SD来源 |
| SDRAM初始化失败 | 未进入allocator/pool，consumer不可操作，无破坏性存活区测试 |
| 同PLL控制UART/SPI/timer | 所有consumer进入闭包，停请求/lease/callback后才改clock |
| preparedplan在切换前已存在 | 被撤销或epoch检查拒绝，不能向新硬件提交oldplan |
| app lease未归还 | WaitTimeout保留backing/phase，归还后同token继续，epoch未过早发布 |
| storage mounted/busy/flush失败 | 安全拒绝或确认freeze；不丢dirty数据，不假装已unmount |
| network link与packet | protocol栈可见状态，packet借用完成，socket FD保留 |
| 无安全CPUclock/XIP hook | Unsupported且硬件不变；支持路径timebase连续且安全代码不在受停内存 |
| SDRAMheap/code/stack正在使用 | geometry/base/placement改动拒绝，不自动搬迁；受支持selfrefresh验证全数据保留 |
| apply失败恢复成功 | actual report复核old，Ready恢复，失败terminal稳定 |
| apply/Cancel恢复失败 | PartialFailure、failed实例和真实report，epoch表达实际状态，无虚假Cancelled |
| registry/graph/report发布竞争 | 同一epoch，oldplan拒绝，未受影响实例可继续操作 |
| boot资源键与reservation | 不同kind同id仍精确找provider；reservation释放不解释成provider；32B Host/C/DTB对拍 |
| 实例descriptor身份 | 64位DeviceID映射显式descriptor32，唯一/非0，retired引用未归还不复用，backend不截断/猜数组 |
| 全家族defaults projection | pointer/pairedcount全字段map，callback/ops不可入输入；ADC48B＋channels24B，对拍Host/C/DTB，越界或不支持channel无硬件动作 |
| token释放 | pendingBusy；终态/drain后成功；重复wait稳定；slot只在release后复用 |
| static-only和disabledfamily | 实际ROM/RAM链接裁剪，公共ABI不因宏变化 |

host验证模型/状态/预算/格式；STM32H7首板验证clock实际频率、FMC数据保持、核与DMA可达、cache/IRQ和真实停止。型号/板/供电/revision及HAL版本的数值能力需在首板profile中填写，它们不改变本模块API或所有权契约。设计审阅通过、用户批准、实现、构建和板测分别记录。



























## 12. DTB codec与Load的确定实施算法

本节是首版DTB属性命名和编码的唯一owner；不能由C emitter反向dump结构获得DTB。schema generator从§3相同记录投影生成encoder/decoder/property map。下述DTS文本仅用于说明标准DTB节点，不成为第二人工输入。

根节点`/`固定`compatible = "nuttx,typed-platform-v1"`，`schema-id=<1>`、`schema-major=<1>`、`schema-minor=<0>`、`product-id`及`revision`为u64两cell（高32位、低32位）。每个非空根表以C成员的kebab-case名称建立子节点（`clock_outputs`→`clock-outputs`）；空表整个省略。记录子节点名固定`entry-N`，N为无前导零十进制的canonical排序后零基序号，节点不含unit-address，不用phandle替代typed身份。非空表必须恰有entry-0到entry-(count-1)，不能空洞、重复或夹带其它子节点。

每个记录字段以canonical source字段名将下划线改为`-`作为属性；ABI展开为`schema-major/schema-minor`，abi_size由decoder生成，reserved/padding/offset/count/total_size不作为DT属性。unsigned及enum/flags宽度<=32编码一个big-endian cell，范围超过源宽度拒绝；u64编码两个cell高位在先；signed同宽二补码，窄signed仍用32位符号扩展且验证范围；bool精确一个cell 0或1，不采用“属性存在即true”。UTF8字段编码一个NUL终止字符串，禁止嵌入NUL或无效UTF8；空可选字符串省略，必选空串按owner拒绝。FIXED_ARRAY scalar为连续cell（64位每项两个）；LIST/RECORD建同字段名子节点，LIST包含连续entry-N，RECORD直接含字段；空list省略。LIST的paired count由decoder派生，外部不得提供另一count。Source schema声明的有语义索引如FMC first_command/command_count仍是scalar，不因为名字含count就删去。

root的strings及option_bytes物理表不输出为DTB byte blob；字符串直接在其字段属性，default option在对应defaults/entry-N/options子节点按该binding schema编码。root resource_first/count、default_first/count、option_offset/size以及专业aggregate的纯布局offset/count同理由语义子节点构成，decoder归一时重新计算。device的resource refs/defaults仍由root表及device_id关联，first/count不额外嵌套一份；clock outputs由root表及clock_id关联。只有schema明确标为opaque BYTES的专业字段才能用DT字节数组，不允许把整个结构标成BYTES绕过projection。unknown属性/节点在1.0拒绝BAD_FORMAT；新增可选字段必须提升schema minor并由catalog的兼容范围明确接纳，不能悄悄忽略未知输入。

全部DTB字段长度精确检查，u32=4/u64=8，不接受截断或额外cell；DTB offset自身按libfdt验证。libfdt验证成功后仍检查实际传入length涵盖total size、节点层数/数量与所有属性长度预算，不能把header总长当已映射内存。DT memory reservation map首版仅允许结束项，实际RAM/固件reservation从platform01和本描述placement owner统一获得，不接受第二reservation权威。DTB结构版本用标准version17/last-compatible16；generator直接使用libfdt或受控dtc，二者必须生成相同规范语义，字节级padding不同不改变等价判定。

### 12.1 完整最小codec fixture

下面是**无设备parser验收fixture**的完整输入，不可启动真实产品；对应Host是`cfg.CreatePlatform(1,1,"empty-codec-fixture")`且不添加节点。假想TargetCapabilities明确允许所有表为空，预算ConfigBytes至少160，schema1.0；这里不冒充ExampleBoard产品能力。其DTB由以下完整DTS生成，reservation map只有结束项：

```dts
/dts-v1/;
/ {
    compatible = "nuttx,typed-platform-v1";
    schema-id = <1>;
    schema-major = <1>;
    schema-minor = <0>;
    product-id = <0 1>;
    revision = <0 1>;
};
```

归一结果是sizeof160、alignment8的os_platform_description：abi=(abi_size160,major1,minor0)，schema_id1、total_size160、product_id1、revision1；strings/cpus/devices/clocks/clock_outputs/resources/resource_refs/dependencies/aliases/defaults/option_bytes/memory_intents/placements/external_memories/boot_actions全部(offset0,count0)，flags0、reserved0，零padding。完整规范C initializer如下；字段名取core01 os_abi_header唯一定义，构建生成器以该定义输出，不使用主机sizeof替代160：

```c
_Alignas(8) static const os_platform_description empty_fixture = {
  .abi = { .abi_size = 160, .abi_major = 1, .abi_minor = 0 },
  .schema_id = 1, .total_size = 160, .product_id = 1, .revision = 1,
  .strings = {0,0}, .cpus = {0,0}, .devices = {0,0},
  .clocks = {0,0}, .clock_outputs = {0,0}, .resources = {0,0},
  .resource_refs = {0,0}, .dependencies = {0,0}, .aliases = {0,0},
  .defaults = {0,0}, .option_bytes = {0,0}, .memory_intents = {0,0},
  .placements = {0,0}, .external_memories = {0,0}, .boot_actions = {0,0},
  .flags = 0, .reserved = 0
};
```

此fixture的manifest身份投影完整为`productId:"1", revision:"1", identityMap:[], deviceHighWater:"0", descriptorHighWater:0`；manifest其余target/SDK版本依Host owner envelope填写。JSON中u64身份/高水位统一十进制字符串防止通用JSON消费者丢精度，u32为JSON整数；DTB/C仍为规定固定宽数值。两条Load都应得到相同空snapshot且hardware call计数0；Switch到真实现役板时仍须产品/能力/precheck，不以空fixture通过parser推导可运行。专业字段非空完整fixture用§3.5.1 ADC与Host§5/§10，必须对所有nested列表及defaults逐字段对拍，不能仅靠空表验收serializer。

### 12.2 Load内部pass及资源清理

实现落点拟为`drivers/typed/platform/config_load.c`（static/DTB入口）、`config_normalize.c`、`config_validate.c`、`config_snapshot.c`、`config_switch.c`；它们消费同源生成的`generated/typed/` records/projection/codec，公开头路径按总集成文档，不另维护手写ABI。这里均为拟议，不表示文件存在。

1. **Bound input**：置*out=null；先检查调用上下文/输入实际extent/header，再读span或DT属性；失败InvalidArgument/BAD_FORMAT。无snapshot、无硬件资源。
2. **Reserve arena**：按已验证count做checked最坏工作区估算（canonical + typed views + decoder附件 + graph索引），一次预算准入；从内部受控pool取workspace，失败NoMemory/BUDGET_EXCEEDED。不能从候选声明的未ready SDRAM取parser内存。
3. **Decode**：static逐字段读取，DTB按上文codec读取，形成相同scalar staging；不memcpy未验证C aggregate，不把不对齐输入强转结构。未知binding/version先拒绝，不调用猜测decoder。
4. **Normalize**：同Host规则排序/分配布局但**不分配新device/descriptor身份**；输入中的身份必须完整保留且合法。字符串/option完整复制、materialize typed readonly view、构建闭包索引。重复/悬空/disabled依赖/环→ConfigConflict或InvalidArgument及BAD_REFERENCE/BAD_DEPENDENCY。
5. **Validate/decode attachments**：对编译catalog和真实目标静态cap核对；私有decode无硬件动作，成功owned config登记到清理账。多项中第k项失败则逆序release前k-1项，销毁staging/arena；原输入无保留引用。private config的destroy不能安全完成时按core03保留受控资源并报内部故障，不宣称其内存已归还。
6. **Seal**：全部通过后标immutable，snapshot拥有arena及附件；最后一次写*out。临时parser workspace当场归还；成功仅给一条调用者owned引用，不改变epoch。校验资源/期望不等于runtime实际Ready。

同一输入故障的优先序为extent/format→schema→compiled binding→身份/图→能力/预算→private decode；每步只能读取前步证明有效的字段。报告第一个决定性错误，并在有界diagnostic记录中保存object/binding/field身份；不能因未解码的device缺失而盖过原始格式错。预算准入估算先行，精确normalized尺寸超过估算必须失败，不能继续扩容至无界heap。

### 12.3 非空SPI父子节点完整layout fixture

本fixture用于Host→C/DTB→Load对拍，全部能力来自独立假想`SpiCodecFixture`目标包：具名`Controller` stableName=`fixture/spi0`、具名预声明`Target` stableName=`fixture/spi0/target`，后者的typed parent为Controller且使用其编译catalog固定的hardware CS0。控制器boot已ready、没有可配置provider资源，支持PIO、mode0、8bit、MSB、精确1MHz和100ns三类CS时序；该假想target的compiled max_requests能力与产品Requests配额统一为2请求，仍为每请求1segment、每段16word（与Host §15.2同源profile一致）；controller模板count=0，仍允许GenericOpen取得仅公共身份/Close/Release的BasicUnknown；QuerySPI及typed SPI Open为TypeMismatch，只有target提供可传输SPI接口及策略default。CS0事实由BSP catalog拥有，其生成连接default仍按SPI §9写入controller_device_id=1/chip_select_id=1，不省略连接字段。这个包不用于真实板，也不替代Host§5的动态CreateSpiTarget/W25包链验收。

以下仅为**compiler-internal lowering伪代码**，消费已经冻结且完成native事实绑定的声明；不是公开C#入口、file-based app或可编译验收脚本，不调用或重执行Board/product callback。`Controller`与`Target`为此已解析fixture的具名引用，分别具有专业SPI controller与target角色。lowerer从同源fixture声明复制48B SPI配置、24B连接及40B transport附件；精确canonical输出仍由下文完整608B C/DTB fixture规定。

```text
输入: 已冻结并解析的SpiCodecFixture声明，及本代compiler lowerer
p = lowerer取得此声明的product(1, 1, "spi-codec-fixture")
把已解析Controller加入p，发布路径为"/dev/spi0"
把已解析Target加入p，发布路径为"/dev/spi0/t"
为Target附已解析transport策略(operation0, BOTH, PIO, path0, allowBounce=false)
输出: 同一resolved graph对应的canonical p；不执行任何Host用户回调
```

无baseline时生成controller=(device1,descriptor1)、target=(device2,descriptor2)，高水位2，均非retired。以下布局定义完整C aggregate；每行以offset为基址，字段的行内offset唯一引用§3/专业owner，未写保留字段全部明确0，padding全部0。表顺序固定按root span声明顺序（strings到boot_actions），空表不占空间；这一物理表顺序同时约束Host P4。root.abi_size=160/schema1.0，total_size=608、product_id=revision=1、flags=reserved=0。

| 表 | 根span(offset,count) | 完整内容 |
|---|---|---|
| strings | (160,22) | offset160为`/dev/spi0\0`，10字节；offset170为`/dev/spi0/t\0`，12字节；182..183为零padding不计strings.count |
| devices | (184,2) | stride88；详细两行见下 |
| dependencies | (360,1) | consumer_kind0/resource_id0/device_id2，provider_kind0/resource_id0/device_id1，boot_stage5(DEVICES)，flags0 |
| defaults | (400,3) | stride32；default0=(device2,role1,binding65538,major1,minor0,option_offset496,option_size48,reserved0)；default1=(device2,role1,binding268435969,major1,minor0,option_offset544,option_size24,reserved0)；default2=(device2,role1,binding268436223,major1,minor0,option_offset568,option_size40,reserved0) |
| option_bytes | (496,112) | SPI48B后接Connection24B及Transport40B，见下 |
| 其余全部root表 | (0,0) | cpus、clocks、clock_outputs、resources、resource_refs、aliases、memory_intents、placements、external_memories、boot_actions |

- device0（184）：device_id1、parent_device_id0、path(160,9)、compatible(0,0)、family_id2、binding_id65538(0x10002)、binding_major1/minor0、enabled1、descriptor_id1、descriptor_reserved0、register_base/length0、resource_first/count0、default_first/count0。
- device1（272）：device_id2、parent_device_id1、path(170,11)、compatible(0,0)、family_id2、binding_id268435969(0x10000201)、binding_major1/minor0、enabled1、descriptor_id2、descriptor_reserved0、register_base/length0、resource_first/count0、default_first0/default_count3。
- SPI option（496）：abi_size48/abi_major1/abi_minor0；frequency_hz1000000、rate_goal_kind1、mode0、word_bits8、bit_order0、cs_setup_ns100、cs_hold_ns100、cs_inactive_ns100、reserved0=reserved1=0。
- Connection option（544）：abi_size24/abi_major1/abi_minor0、controller_device_id1、chip_select_id1、reserved0；binding268435969=0x10000201，完整类型归SPI §9。
- Transport option（568）：abi_size16/abi_major1/abi_minor0、entries_offset16、entries_count1；entry（584）operation_class0/direction3/mode1/path_id0/allow_bounce0/reserved0。268436223=0x100002FF，来自family2的统一transport子binding公式。

物理C生成器用包含root、char[22]及显式2B padding、devices[2]、dependencies[1]、defaults[3]、SPI option、Connection option、Transport header+entry的8对齐aggregate，offsetof分别必须等于上表；不会把root指针当完整608B extent。静态Load传`&aggregate.root,sizeof aggregate`，sizeof必须608；编译断言失败即生成器缺陷。

对应完整语义DTS如下，省略的仅是codec规定不发送的派生布局/reserved/空表；所有有意义标量均给出，entry序号不充当身份：

```dts
/dts-v1/;
/ {
 compatible = "nuttx,typed-platform-v1";
 schema-id = <1>; schema-major = <1>; schema-minor = <0>;
 product-id = <0 1>; revision = <0 1>;
 devices {
  entry-0 {
   device-id = <0 1>; parent-device-id = <0 0>; path = "/dev/spi0";
   family-id = <2>; binding-id = <65538>; binding-major = <1>; binding-minor = <0>;
   enabled = <1>; descriptor-id = <1>; register-base = <0 0>; register-length = <0 0>;
  };
  entry-1 {
   device-id = <0 2>; parent-device-id = <0 1>; path = "/dev/spi0/t";
   family-id = <2>; binding-id = <268435969>; binding-major = <1>; binding-minor = <0>;
   enabled = <1>; descriptor-id = <2>; register-base = <0 0>; register-length = <0 0>;
  };
 };
 dependencies {
  entry-0 {
   consumer-kind = <0>; consumer-resource-id = <0>; consumer-device-id = <0 2>;
   provider-kind = <0>; provider-resource-id = <0>; provider-device-id = <0 1>;
   boot-stage = <5>; flags = <0>;
  };
 };
 defaults {
  entry-0 {
   device-id = <0 2>; role = <1>; option-binding-id = <65538>;
   option-major = <1>; option-minor = <0>;
   options {
    schema-major = <1>; schema-minor = <0>;
    frequency-hz = <1000000>; rate-goal-kind = <1>; mode = <0>; word-bits = <8>;
    bit-order = <0>; cs-setup-ns = <100>; cs-hold-ns = <100>; cs-inactive-ns = <100>;
   };
  };
  entry-1 {
   device-id = <0 2>; role = <1>; option-binding-id = <268435969>;
   option-major = <1>; option-minor = <0>;
   options {
    schema-major = <1>; schema-minor = <0>;
    controller-device-id = <0 1>; chip-select-id = <1>;
   };
  };
  entry-2 {
   device-id = <0 2>; role = <1>; option-binding-id = <268436223>;
   option-major = <1>; option-minor = <0>;
   options {
    schema-major = <1>; schema-minor = <0>;
    entries { entry-0 {
     operation-class = <0>; direction = <3>; mode = <1>; path-id = <0>; allow-bounce = <0>;
    }; };
   };
  };
 };
};
```

root flags首版固定0并由decoder生成，不单独发DT属性；其它record的语义flags仍发送。Load重建上述608B描述和typed views，返回后原DTB或C源可以销毁；无hardware调用。未来验收同时检验device2的parent1、default切片[0,3)、相对option的entries16、正确role/schema/catalog与PIO策略，故不能仅比较两个ID或打印出来的路径。SPI target启动时仍从真实adapter确认CS与capability，fixture只证明数据贯通。

## 13. 配置事务阶段、资源账与确定退出规则

Validate/Prepare/Quiesce/Switch/Rollback是实施阶段名称，**不是新增公共方法**。唯一对外方法仍§7；唯一publisher及service cookie仍core02/core04。每个token内部持有：old/candidate引用、source epoch、影响集合、registry transition、services transition、按依赖顺序的prepared plans、已停/已apply位集、实际report及首失败result。所有集合受构建预算，放pool/arena不放任务大栈；位集仅用于精确逆序清理，不作为第二运行状态权威。

| 阶段 / 公开phase | 允许动作与推进条件 | 失败、Cancel和资源归还 |
|---|---|---|
| Validate / 尚无token | §12 Load纯数据；snapshot尚不占硬件 | 失败按Load清理账倒序归还，out=null、epoch不变 |
| Prepare / PRECHECK | Begin接纳后保存old/new；复核current actual/源epoch；计算闭包；准备可逆provider plan和workspace，不触发硬件；按§8.3建立registry/service transition | 未关gate前失败释放plan及事务工作引用后terminal；已关gate则先确认原服务/状态恢复再finish。candidate调用者引用不被偷走 |
| Quiesce / QUIESCING | 关闭闭包接纳；服务freeze；撤销旧execution plans；producer停、请求终态、buffer/cache归还、lease与callback drain | Busy/未归还保持Pending及资源账；wait期限不改变此阶段。Cancel只能转恢复，不强制回收；freeze错误保留实际cookie直到可restore/release |
| Quiesce / STOPPED | 所有consumer停止确认，provider逆拓扑停；代码/stack/heap/XIP安全条件成立，旧数据仍有效 | 停第k个失败也须恢复前k-1个；不能因为尚未apply而直接开gate |
| Switch / APPLYING | candidate按provider→consumer拓扑apply；每次硬件动作前记可恢复计划，成功后记applied位；critical hook内部安全执行 | 任一失败冻结首失败result，立即进RESTORING；不能转用另一DMA/IRQ/PIO，也不能继续启动依赖失败provider的consumer |
| Switch / VERIFYING | observe actual，构造immutable report，逐项核验Ready/rate/memory数据有效 | observed不足/频率不符→RESTORING；desired不写入observed；暂不放行应用 |
| Switch / PUBLISHING | core02原子发布graph/registry/report同epoch；core04 commit；drain后release services、finish registry才开gate | commit失败即恢复或PartialFailure；已发生的epoch永不回退；不得先产OK terminal |
| Rollback / RESTORING | 停candidate consumer、逆序撤销candidate apply、按old provider→consumer恢复并Observe；core02 restore新epoch、core04 restore后finish | 全确认则terminal为原失败或Cancelled，rollback_confirmed=1；不能确认则真实Failed/Unavailable实例、PartialFailure/RESTORE_FAILED及rollback_confirmed=0；未受影响对象继续服务 |
| TERMINAL | result固定，只允许query/wait及满足drain后的release | plans按取得逆序release；事务snapshot引用在关联callback/context实际drain后归还，现役registry自有引用继续存在；token/result/owner关联到显式switch_release才归还 |

资源实际释放条件优先于阶段名：状态为TERMINAL不授权释放仍被Failed服务实际借用的backing/parent graph；该引用由既有服务生命周期owner保留，进度如实反映，不强制free。若仍属于本token关联callback，则switch_release返回Busy。snapshot caller Release可以早于终态，因为事务和registry各有独立引用；只有最后引用才销毁config附件与arena。restore/release本身失败保留需要的引用与诊断，不能循环调用未知幂等性的硬件动作；coordinator只在owner明确支持重试的Pending/Busy点再次推进。

before-apply取消也有两种确定结果：完全未停/未关gate则无需发布新epoch，旧epoch保持；已停止任一对象后须Observe确认旧拓扑恢复，并按§8.4 restore发布新的单调epoch。original failure和取消竞争以coordinator先锁存事件为terminal原因；若恢复失败则无论先事件是什么都提升PartialFailure，禁止报Cancelled。Begin已经成功后所有这些错误都通过token结果返回，不能再把out清成null丢失事务。

确定验收采用每个阶段的故障注入矩阵：记录获取/释放计数、hardware调用顺序、gate/epoch、active snapshots与callback归还点。要求每个成功取得的资源恰一次归还或恰一条可解释的现役/Failed服务引用；prepare无硬件动作；第k项apply失败只撤销已执行部分；Wait Timeout不销毁；Cancel与完成竞争恰一终态；service commit失败不OK；rollback成功新epoch且旧Session不复活；rollback失败的report只含已Observe事实。mapping和memory reconfiguration门禁直接引用此事务及core05/core06，不另建发布流程。本节是待实施验收规范，没有执行故障注入或板测。

### 13.1 report epoch、hooks冻结与失败容量对齐

SDMMC card+BLOCK动态插拔只走[core02 §9.3.1](../core/02-device-namespace.md)同一frame publisher：当前candidate的静态行加source现役动态行±本组两子，报告/graph/path/state/interface map一次同epoch可见；card/BLOCK的Device parent不成为resource graph node/edge。card metadata的selected SD factory与静态provider selected export是两种受控的0/0/0来源，均只提供基本GenericOpen Unknown/身份/Close；无专业typed interface，请求不存在接口沿现有Core`OS_TYPE_MISMATCH`路径，不新增metadata专用Unsupported。Load只核selected编入/专业模板与同代身份，实际card Ready来自Probe/Observe，不从零接口推断。受影响旧Session只能Removed/安全drain；未受影响live Session须逐旧pinned epoch与候选active行/profile/path/report核兼容，新操作在当前active execution frame取新epoch而不重标旧Request。SD host的无失败media/context/execution handoff先在Commit前预检并预留，实际active交换后的短关gate内完成，再开gate/发Ready事件。专业adapter retire到动态node最后frame及全部旧pin归还后恰一次，失败由原frame reaper保留重试；不能按frame数重复析构。

Load snapshot仅含desired与静态验证附件，不创建可执行actual report epoch。platform01 collector/normalize得到的候选report固定epoch=0，无法被DMA planner当现役报告使用；只有core02 publisher在共同发布graph/registry/report时赋非0单调epoch。每次stage独占全部带epoch的frame/report/map/graph/snapshot view；旧pin的epoch不变，只共享无epoch canonical payload与稳定资源实体/账。PRECHECK持有source_epoch代表旧现役，不把它拷入新candidate伪装有效；恢复同理以重新Observe的epoch0候选发布新epoch。boot的source=0私有例外第一次发布BootOnly，外RAM实际Ready并经core06内部worker/allocator安全阶段后第二次发布Ready，两次都不能让startup graph自选非零epoch。 这里第二次BOOT_READY是**平台memory/report/graph与早期service Ready**，尚未启动的enabled Device仍REGISTERED/INITIALIZING；Load/Prepare及同frame状态校验仅对已标READY的行要求已注册backend/provider和实际Observe，失败行按真实Failed，未启动行不伪Ready/Failed。service/worker早期账交接后可开全局平台gate，单Device Open/Request/lease仍须该行READY。后续remaining Device实际init/Observe结论通过core02同一个publisher私有state-update阶段发布新immutable frame/report/map/path/graph view与新epoch，不原地修改BootReady行；旧未受影响Session的新操作沿已批准active-compatible execution frame，旧Request/ISR marker保持旧epoch。此private更新不生成第二registry或第二epoch权威。

普通publish的最终path check在inode写锁、publication spin之前进行：仅规范合法绝对路径确实不存在且祖先兼容算成功；`inode_search`的`-ENOMEM/-ELOOP/-EINVAL`等错误原样失败，不能误作不存在。BootOnly→Ready如涉及不可逆`addregion`，先持唯一transition、关allocator gate，预留全部槽与next，在inode写锁完成同样检查并设staged reservation，seal后才安装extent；明确零修改失败可撤，部分/已成功修改却不能提交则调用core06内部fatal，不报旧BootOnly继续。添加后仅确认持续持有的stage reservation，不重新进行可失败搜索。运行switch/PM涉及不可安全撤销heap extent时同样适用或在preflight拒绝。

memory/cache/architecture hooks按platform01在**首次normalize之前**完成注册并冻结，不能等候选Load后按输入增补未知硬件hook；Load需要的compiled binding注册也在启动装配阶段完成。缺hook仍可解析与该功能无关的配置，涉及该能力的prepare必须Unsupported且零硬件动作，不能临时换mode。

Host容量账必须包括core06失败保留路径：按profile同时允许的resource/group/transition最大数量，生成成功记录槽、逆序undo条目、failed/retained引用及fault ledger槽的最坏上界。每次准入同时预留成功和其完整失败账空间；不足在首个动作前NoMemory。该容量由现有内部构建profile派生并写manifest预算明细，不新增公共ResourceBudgets字段；总内部字节计入InternalCriticalBytes或对应profile pool预算，不能只计正常成功对象。snapshot双份、prepared plans、report候选与旧report、service cookies同时存活也按峰值而非分别最大值计算。
SD未发布ADD失败的本地cleanup→正常Probe失败terminal/可靠receiver drain→独立metadata continuation及真实retained-owner容量规则，唯一见[SDMMC D.4.1](../drivers/sdmmc.md)与[core02 §9.3.2](../core/02-device-namespace.md)。同源publisher不增加report池；source不变且无额外retired代时可复用两槽，A→B且旧Session仍保A时必须按 `F>=R+2`、`Reports>=F`核选定包络，F2不足则metadata pending/Busy。不得以Probe Release隐式释放旧Session或改写原epoch；handoff后的metadata不发硬件命令。

### 13.2 服务Prepare失败后的内部清理推进

服务Prepare未交付外部token但已取得cookie的清理归[core04 §7.4](../core/04-runtime-compat-diagnostics.md)唯一ServiceTransition的cleanup_pending账；本coordinator共享worker接管其单次入队记录，不再建第二队列对象/状态机。每轮最多调用一个逆序cookie release，Busy/Timeout依owner固定10→20→40→80→160→320→640→1000ms封顶timer再次唤醒，既不依赖新Prepare触发也不忙等。其它错误进入cleanup_fault保留引用并按owner诊断，不自动重试；没有外部token不等于可以free。

worker到期清理任务优先于接纳新的Prepare；原唯一transition槽直到清理完成才归还，所以新Prepare期间仍Busy。清理回调不持registry/service短锁，成功全部归还后通知coordinator再允许候选接纳；关机仍有cleanup则Busy。失败事务的首个业务错误保持，不能用随后cleanup错误覆盖成假成功。重试时间及每轮一个hook是core04固定内部调度常量，不是额外Host/profile旋钮。
