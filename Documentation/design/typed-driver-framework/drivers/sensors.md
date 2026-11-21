# Sensor：具名物理量、批次与触发

Contract version：1.0。状态：产品设计候选，尚未批准实施。

公共ABI/Request见 [公共契约](../core/01-c-api-contract.md)。domain=SENSOR。应用访问物理量，不向应用泄漏I²C/SPI寄存器事务。

## Host具名endpoint到本专业的映射

公共Host签名及resource选择唯一归[Host §2/§4/§9.2](../tooling/01-host-platform-config-compiler.md)，本页只拥有专业输入/运行算法/能力与生命周期，不复制公共C#类型或root登记表。以下是全资源覆盖边界，不表示全部芯片/器件已支持；实际instance没有的资源不虚构：

Named mounted sensor/package Enable with owner SensorConfig.

B actual bus/address/CS/trigger; R/P/V/S/I as real; inherits parent D/M.

Interval/trigger/channel/part constraints, no generic sensor-owned DMA if parent performs transport.

Board只编写实际PCB/部件/source/线路与允许profile，产品Enable只记录该专业的合法业务选项，enabled集合才展开并合并完整共享闭包。配置字段分immutable fact、Board/package选择、product/runtime专业选项；变更phase由原owner规定。已批准ROOT/NESTED/NONE/runtime-only分类仍以[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)及本页默认recipe为准，不因Host endpoint存在创造新root或假adapter。Load纯验证；activation按实际reset/power/clock/pins/IRQ/DMA顺序prepare/apply/Observe，IRQ仅backend准备好后unmask。运行/重配/stop仍遵本页及core的实际quiesce、失败保留与反序释放，不允许HAL_OK代替Ready。

## 默认profile与GenericOpen初始化

分类与canonical投影见[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)，本页拥有专业验证及初始化recipe。本接口 profile按该唯一分类投影，不从当前schema遗漏推断支持范围。

安装1284；Generic flags0映射专业SHARED（专业Open flags0原本非法），显式owner/sharing沿原lease；采样/订阅必须显式调用，输出batch容量来自调用者及既有profile。

安装配置与执行运行操作分开；Query不重复初始化。全部必需默认/连接/transport/资源和配额须发布前验证完毕，不能以全零options试开，或在缺容量时静默补值。

本owner的私有纯validator精确为 `os_result os_sensor_validate_default_config(const os_sensor_config *source, uint32_t source_bytes)`，版本1.0，验证ABI、字段、递归引用及专业静态限制，禁止调用Configure或启动硬件；native离散可实现性仍由既有prepare/describe核实际能力。source/view同名专业类型，私有default_index selector。

## 1. 责任和依赖

Sensor Device代表具体芯片或传感器group，可提供温度、压力、加速度等多个channel。bus target、interrupt GPIO、reference、power、trigger为依赖；bus address/CS由target节点拥有，sensor不得重复配置。SoC内部传感器可依赖ADC channel，但ADC raw code与Sensor physical quantity是不同接口。

## 2. 类型和物理量权威

本模块拥有Sensor channel的unit/quantity编码；其它模块需要sensor值时引用本头，不重复定义。ADC/DAC有独立raw-code/纳伏scale契约，不能将任意bytes称为传感器值。

    typedef struct os_sensor_session os_sensor_session;
    typedef struct {
      os_abi_header abi;
      uint32_t channel_id;
      uint32_t quantity; /* TEMPERATURE=1, PRESSURE=2, ACCELERATION=3,
                           ANGULAR_VELOCITY=4, MAGNETIC_FIELD=5,
                           HUMIDITY=6, ILLUMINANCE=7, DISTANCE=8 */
      uint32_t unit; /* KELVIN=1, PASCAL=2, METRE_PER_SECOND_SQUARED=3,
                      RADIAN_PER_SECOND=4, TESLA=5, RATIO=6, LUX=7, METRE=8 */
      uint32_t axis; /* scalar=0, x=1, y=2, z=3 */
      int64_t minimum_nano_units;
      int64_t maximum_nano_units;
      uint64_t resolution_nano_units;
    } os_sensor_channel_info;
    typedef struct {
      os_abi_header abi;
      uint32_t channel_count;
      uint32_t batch_supported; /* 0/1 */
      uint32_t trigger_supported; /* 0/1 */
      uint32_t timestamp_kind; /* NONE=0, SW_READ=1, HW_SAMPLE=2 */
      uint64_t minimum_interval_ns;
    } os_sensor_capabilities;
    typedef struct {
      os_abi_header abi;
      uint32_t channel_id;
      uint32_t unit;
      int64_t nano_units;
      uint64_t sample_monotonic_ns;
      uint64_t calibration_generation;
      uint32_t timestamp_kind;
      uint32_t quality; /* VALID=1, SATURATED=2, STALE=4 */
    } os_sensor_value;
    typedef struct {
      os_abi_header abi;
      os_sensor_value *values;
      uint32_t capacity_values;
      uint32_t valid_values;
      uint32_t coherent_sample; /* 0/1: same physical sampling epoch */
      uint32_t reserved;
    } os_sensor_batch;
    typedef struct {
      os_abi_header abi;
      uint64_t interval_ns;
      os_device_id trigger; /* 0=periodic software poll */
      uint32_t channel_mask; /* low32 published channel index bits */
      uint32_t reserved;
    } os_sensor_config;
    typedef struct {
      os_abi_header abi;
      uint32_t kind; /* DATA_READY=1, THRESHOLD=2, OVERRUN=3, FAULT=4 */
      uint32_t channel_id;
      uint64_t sample_monotonic_ns;
      uint32_t lost_samples;
      uint32_t reserved;
      os_result status;
      uint32_t reserved2;
    } os_sensor_event;
    typedef struct {
      os_completion_header completion;
      uint32_t valid_values;
      uint32_t coherent_sample;
    } os_sensor_result;
    typedef void (*os_sensor_callback)(void *, const os_sensor_event *);
    typedef void (*os_sensor_completion)(void *, os_request_id, const os_sensor_result *);

value使用SI unit的10^-9倍，湿度ratio=1为100%；温度为Kelvin而非隐含摄氏。unit与quantity必须匹配以上一对一映射；axis可供惯性三轴，其他quantity axis=0。转换溢出或非法设备数据返回IO_ERROR，不截断假值；精度由resolution声明。quality至少包含VALID才算有效value；饱和可VALID|SATURATED，STALE标记上次值，不能当新采样成功。

## 3. 完整API

    os_result os_sensor_open(const char *, uint32_t open_flags, os_sensor_session **out);
    os_result os_sensor_get_capabilities(os_sensor_session *, os_sensor_capabilities *out);
    os_result os_sensor_get_channel_info(os_sensor_session *, uint32_t index, os_sensor_channel_info *out);
    os_result os_sensor_configure(os_sensor_session *, const os_sensor_config *);
    os_result os_sensor_sample(os_sensor_session *, uint32_t channel_id, os_deadline, os_sensor_value *out);
    os_result os_sensor_read_batch(os_sensor_session *, os_deadline, os_sensor_batch *inout);
    os_result os_sensor_submit_batch(os_sensor_session *, os_sensor_batch *inout,
                                     const os_submit_options *, os_sensor_completion, void *, os_request **out);
    os_result os_sensor_get_result(os_request *, os_sensor_result *out);
    os_result os_sensor_subscribe(os_sensor_session *, uint32_t event_mask,
                                  os_sensor_callback, void *, os_subscription **out);
    os_result os_sensor_close(os_sensor_session *, os_deadline);
    os_result os_sensor_release(os_sensor_session *);

Open的open_flags只接受OS_OPEN_CONFIG_OWNER、OS_OPEN_SHARED或两者组合；0/其它位InvalidArgument。CONFIG_OWNER取得该sensor实例独占配置lease，第二owner Busy，不改变现役配置；SHARED只查询、采样、batch与订阅当前配置。无owner时shared消费DT初始配置；owner不带SHARED时独占session，两者组合允许其它shared session消费；已有shared时新的独占owner Open Busy，允许共享的唯一owner可以加入。不支持共享的sensor返回Unsupported。共享FIFO按框架接纳次序分配样本，不把同一硬件FIFO样本无说明地广播给每个读取者。配置权与全平台重配owner不同，仍遵循core02 gate/lease顺序。

Capabilities/channel-info查询非阻塞；Configure仅owner和无在途batch时可用，非owner返回OS_PERMISSION_DENIED且不改变运行状态。channel_mask非零，不超过channel_count，首版最多32channel；新数量能力须minor/独立扩展，不自动把mask缩短。Sample等下一有效物理采样，不仅返回缓存；ReadBatch允许硬件FIFO多样本，valid_values为实际取得数量，不保证capacity全满。coherent_sample只有硬件同一采样证明时为1。

SubmitBatch复制请求metadata，借用inout和values到terminal，仅BORROW有效；各value包含采样时间/quality。事件不传应用保活的value指针，DATA_READY通知调用Sample/ReadBatch；callback可非阻塞SubmitBatch，不能同步Sample/ReadBatch/Close。event_mask对应kind−1位且非零，未知位非法。

## 4. 状态与失败

Ready→Configured→Sampling→Configured；power依赖关闭前停止转换/IRQ及bus请求。Close使用公共Request/callback屏障。domain=SENSOR，detail 1=DEVICE_DATA_INVALID、2=CALIBRATION_MISSING、3=SAMPLE_OVERRUN、4=VALUE_RANGE_OVERFLOW、5=TRIGGER_UNSUPPORTED。硬件transport错误映射IO_ERROR并诊断记录原bus原因，不把SPI domain当作Sensor API正常类型。

FIFO/事件满drop-new并计lost_samples；overflow不伪造历史sample。PM明确保留periodic/wakeup所需供电或停采样，恢复需稳定时间后采样；已返回value是caller副本，不阻PM。用户自定义校准写入不属于首版，factory校准元信息由backend提供真实generation，不做假精度声明。

## 5. DT、后端和验收

binding字段compatible、bus-target-ref或adc-channel-ref（二选一）、channel mapping、status、power-ref；可选interrupt-line-ref、trigger-ref、interval-ns、mount-axis-map、queue-depth、startup-delay-ns。axis-map只改变坐标约定，不能同时在backend再次转换；schema核对物理量和unit，真实器件能力仍由backend验证。

backend做协议decode、实际转换/校准、hardware FIFO timestamp报告；框架调度typed bus target、管理Request/event/power及有界队列。DMA/cache仅下层bus框架处理，sensor不重复clean/copy。

验收：owner Open→Configure合法、shared Configure PermissionDenied且状态不变、第二owner Busy、shared采样不重配；SI单位与轴一致；无新采样时timeout；batch partial真实；coherent_sample真实性；factory校准generation；FIFO overflow可观测；Close后零callback；DT重配bus target依赖闭包。预算为最多32channel、batch capacity、event队列及bus服务时间，参数由产品设定、未板测。

使用：Open(CONFIG_OWNER|SHARED)→GetChannelInfo确认quantity/unit→Configure→Sample或SubmitBatch；shared消费者Open(SHARED)后直接使用当前配置，Configure返回PermissionDenied。异步退出Cancel、Wait、WaitCallbacks、Release Request，再关闭订阅与Session。caller持有value副本无需lease。

## 7. 实施落点与typed backend接口

公开include/nuttx/typed/sensor.h；后端include/nuttx/typed/backend/sensor.h；公共策略drivers/typed/sensor/；arch与board目录只放SoC/HAL薄适配和资源报告。以下所有context仅厂商实例私有状态；具体操作参数仍typed，不存在通用void* Execute包。

    typedef struct {
      os_abi_header abi;
      os_result (*get_capabilities)(void *, os_sensor_capabilities *);
      os_result (*get_channel_info)(void *, uint32_t, os_sensor_channel_info *);
      os_result (*configure)(void *, const os_sensor_config *);
      os_result (*start_sample)(void *, os_request_id, uint32_t channel_mask);
      os_result (*read_batch)(void *, os_sensor_batch *);
      os_result (*quiesce)(void *, os_deadline);
    } os_sensor_backend_ops;
    os_result os_sensor_backend_register(os_descriptor_id, const os_sensor_backend_ops *, void *);
    os_result os_sensor_backend_report_ready(os_descriptor_id, os_request_id,
                                            os_result, uint64_t sample_ns, uint32_t lost_samples);

Register在启动依赖满足前一次注册，descriptor ID来自唯一PlatformDescription schema；ops保存在ROM、context为静态或受控heap，保持到设备注销屏障。必需方法必须非null，未支持可选能力仍提供返回Unsupported的函数，不空指针成功。输入plan/config指针只在调用或已接纳硬件借用期限内有效，由framework持有；厂商不保存应用裸指针。

backend完成/事件上报可以从ISR调用，但仅入有界内部队列/更新完成状态，不直接运行应用callback；quiesce/stop类成功必须表示硬件和相关IRQ已不再访问借用。硬件迟到报告按request/slot关联及设备generation仲裁，不改变已固定终态。与DMA有关的plan地址/epoch由framework准备并持有资源lease，backend不复制、不clean/invalidate、不自行选择pool；没有DMA的数据操作不虚构DMA plan。


### 能力冻结和公共状态对齐

专业domain唯一使用OS_DOMAIN_SENSOR；本页detail名称属于该domain内稳定常量，公共code/flags不重新定义。family_operation=1表示batch；支持batch时Submit与同步结果布局必须一致。 公共Release/Close失败保留对象，失败Open/Submit不交付handle；GetResult在Pending时out不变，成功只表示得到终态，专业失败见completion.result。

必需Open/Capabilities/ChannelInfo/Configure/Sample/Close/Release；ReadBatch/SubmitBatch/GetResult、Subscribe和外部trigger是可选能力。 基础方法也必须校验当前器件类型，例如单channel DAC只支持Set，multi-channel支持SetGroup；无对应硬件能力时返回Unsupported，不能以C函数存在冒称能力支持。DTO的reserved均为0，output只有成功或本页明确partial字段才可读取；ops表abi采用公共版本规范。


## 8. Sensor 采样、FIFO 和单位转换实施规格

现存`drivers/sensors/sensor.c`、`include/nuttx/sensors/sensor.h`提供sensor lower-half/fetch机制；typed不直接广播其原始payload。拟议目录为`drivers/typed/sensor/`（单数），`sensor.c`与`sensor_internal.h`；公开及backend文件名也为`sensor.h`。器件适配负责协议decode和SI转换，共享框架管理bus请求及寿命。

记录保存至多32个channel info、config、calibration_generation、一个active sample reservation、有界FIFO样本与event队列；Request记录保存channel_mask、用户batch引用、capacity、valid数、采样起始generation。FIFO深度来自queue-depth产品配置，Request容量来自core；Sample使用一个内部单值记录，不要求公开batch_supported=1。controller串行预约，未接纳并发sample直接Busy；已接纳batch按FIFO先来先消费，不复制广播给另一个reader。

| 全部入口 / backend op | 确定算法 |
|---|---|
| os_sensor_open / os_sensor_backend_register | factory/默认profile/依赖bus target；不重复创建地址或CS owner |
| os_sensor_get_capabilities / get_capabilities | 冻结能力 |
| os_sensor_get_channel_info / get_channel_info | 注册时验证quantity/unit/axis及范围后缓存；按index读取 |
| os_sensor_configure / configure | owner+无active采样→验证mask/interval/trigger→其它共享Session存在且profile改变则ConfigConflict→预约→应用成功提交；shared沿用同一profile |
| os_sensor_sample | 按channel_id查index，建立单值内部batch→共同采样算法→只在有效新value完成时写out |
| os_sensor_read_batch / os_sensor_submit_batch / start_sample | metadata检查/容量预留→请求mask→start_sample；同步包装等待安全归还 |
| os_sensor_backend_report_ready / read_batch | IRQ只记录ready；worker读backend FIFO到framework staging，校验后copy有效values |
| os_sensor_get_result | core终态副本；有效范围以valid_values为准 |
| os_sensor_subscribe | 验证event_mask→core队列；DATA_READY不给裸数据指针 |
| os_sensor_close / quiesce | 禁新采样→取消/停止bus和sensor IRQ→结算有效范围→drain |
| os_sensor_release | Closed引用归还 |

采样伪码：`start_sample(id,mask); ready(id): verify active id; read_batch(private scratch with capacity); validate each value channel/unit/quality/time; copy maximal validated prefix; coherent=backend proof && all same sample epoch; quiesce active sample; terminal`。read_batch backend为必需内部取数op，即使公开批量能力关闭也支持容量1单样本；无硬件FIFO只取此次转换的值，不能把缓存标新。scratch长度来自本设备最大公开batch budget，过大caller capacity不导致临时堆扩容；可返回小于capacity的实际完整有效prefix。非法设备值在第k项出现，前k个已确认值可按partial报告，坏值与后缀不写入。同步Sample失败out不变。

数值转换先以有界checked整数运算应用factory offset/scale，再做一次axis-map；无法表示nano_units为IO_ERROR。摄氏输入转换Kelvin加273150000000纳单位；湿度百分数转换ratio时除100，禁止把100%编码为100e9。backend报告HW_SAMPLE时间必须来自物理采样锁存；读时刻仅SW_READ。backend ready的request_id=0仅作无绑定DATA_READY/overrun事件，不能完成任意active Request；有效非零ID必须精确匹配。

验收预期：无新sample超时不交付缓存；channel mask越界零bus事务；第二shared配置被拒但可消费现役FIFO；取消后ready迟到不读已释放batch；两个reader不拿同一FIFO项；Close等待下层bus安全结束；单位溢出保留有效prefix而不输出截断值。

### 实施共用入口的引用与本页记录约束

Open/Release、注册及generation校验调用[namespace factory](../core/02-device-namespace.md)；控制调用调用[control guard与终态仲裁](../core/05-request-event-lifecycle.md)，资源预留与归还调用[provider](../core/07-platform-resource-providers.md)。本页算法中的“接纳”指这些入口全部成功后的一次提交点，不另造owner、active-control计数或Request池。capabilities从注册时验证的冻结副本复制；读取实时硬件必须持control guard。Configure和所有修改入口仅检查现有owner，不隐式获取配置权。

family内部只有设备操作mutex与短IRQ状态锁；按core gate取得对象/配置引用后释放registry锁，再在设备mutex内预约操作并释放mutex，才调用provider/backend。IRQ只持IRQ锁更新预留记录；worker按设备mutex→IRQ锁取快照，释放两锁后做backend、资源归还和用户通知。不得持IRQ锁睡眠，不得持任何family锁执行callback，不得持设备mutex反向进入registry或跨设备provider。预约状态阻止竞争者穿过解锁的硬件调用窗口。

Session/Request/Subscription/control guard容量来自core05产品profile；本页附加pool容量也从同一生成profile/本页binding读取，启动时完整验证并预分配，运行时不扩池。容量耗尽在接纳前返回NoMemory；独占硬件或状态冲突Busy；不把pool不足改成另一执行方式。执行PIO/IRQ/DMA由已发布配置固定，DMA不可用返回原准备错误或Unsupported；bounce仅服从既有memory policy。有效buffer是调用者契约，校验长度、乘法溢出与memory report适配，不新增通用指针可读性探测。

GetResult、Close、Release、Cancel的公共屏障不在此重定义：拒绝不发布handle/不触发callback；已接纳对象通过可靠终态槽归还借用；失败quiesce保留记录、buffer与依赖引用，Close超时可重试。同步包装等待安全归还后才返回，即使因此超过deadline。以下验收是实施后必须执行的预期，当前仅完成文档静态核对。


