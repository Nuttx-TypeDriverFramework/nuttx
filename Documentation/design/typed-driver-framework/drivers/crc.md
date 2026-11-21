# CRC：唯一算法参数、字节序与增量上下文

Contract version：1.0。状态：产品设计候选，尚未批准实施。

公共ABI/Request见 [公共契约](../core/01-c-api-contract.md)。domain=CRC。算法profile是CRC值的唯一权威，硬件feed字宽不定义另一种算法。

## Host具名endpoint到本专业的映射

公共Host签名及resource选择唯一归[Host §2/§4/§9.2](../tooling/01-host-platform-config-compiler.md)，本页只拥有专业输入/运行算法/能力与生命周期，不复制公共C#类型或root登记表。以下是全资源覆盖边界，不表示全部芯片/器件已支持；实际instance没有的资源不虚构：

Named CRC endpoint Enable selects actual hardware/resources and the exact owner Open contract. CrcProfile is supplied to its explicit runtime operation, with no invented Host default consumer.

C/R/P/I/D/M only if real; software implementation has no fabricated pin/IRQ.

Runtime polynomial/width/reflection/seed capability and execution validation; incremental context stays runtime.

Board只编写实际PCB/部件/source/线路与允许profile，产品Enable只记录该专业的合法业务选项，enabled集合才展开并合并完整共享闭包。配置字段分immutable fact、Board/package选择、product/runtime专业选项；变更phase由原owner规定。已批准ROOT/NESTED/NONE/runtime-only分类仍以[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)及本页默认recipe为准，不因Host endpoint存在创造新root或假adapter。Load纯验证；activation按实际reset/power/clock/pins/IRQ/DMA顺序prepare/apply/Observe，IRQ仅backend准备好后unmask。运行/重配/stop仍遵本页及core的实际quiesce、失败保留与反序释放，不允许HAL_OK代替Ready。

## 默认profile与GenericOpen初始化

分类与canonical投影见[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)，本页拥有专业验证及初始化recipe。本接口 profile为NONE；不安装算法/操作默认。

NONE，Open只创建CRC服务Session，不安装隐式算法或创建incremental context；Compute/Submit消费显式operation.profile，只有Begin(profile)预留并交付context，Update/Finish/ReleaseContext沿原API。

安装配置与执行运行操作分开；Query不重复初始化。全部必需默认/连接/transport/资源和配额须发布前验证完毕，不能以全零options试开，或在缺容量时静默补值。

## 1. 对象、资源和职责

session代表计算服务，incremental context保存独立逻辑CRC state。多个context可共享同一硬件accelerator，框架在每次update/finish时取得有界lease并恢复/保存真实state；硬件无法导入导出state时该增量profile Unsupported，不长时间独占硬件等待应用。

clock、IRQ、可选DMA及实际master路径由资源图提供。无DMA能力仍可PIO计算；若启用软件实现，必须是同profile的经验证算法，不偷偷换polynomial/反射/byte order。硬件加速路线属于执行policy，API始终同一CRC。

## 2. 固定类型及参数

    typedef struct os_crc_session os_crc_session;
    typedef struct os_crc_context os_crc_context;
    typedef struct {
      os_abi_header abi;
      uint32_t width; /* 1..64 */
      uint32_t reflect_input; /* 0/1 */
      uint64_t polynomial; /* highest x^width term omitted */
      uint64_t initial;
      uint64_t xor_output;
      uint32_t reflect_output; /* 0/1 */
      uint32_t reserved;
    } os_crc_profile;
    typedef struct {
      os_abi_header abi;
      os_crc_profile profile;
      const uint8_t *bytes;
      uint32_t length; /* may be0 with bytes=NULL */
      uint32_t reserved;
    } os_crc_operation;
    typedef struct {
      os_abi_header abi;
      uint32_t width_mask_low; /* bits0..31 represent widths1..32 */
      uint32_t width_mask_high; /* widths33..64 */
      uint32_t arbitrary_polynomial;
      uint32_t incremental_supported;
      uint32_t software_route_enabled;
      uint32_t reserved;
    } os_crc_capabilities;
    typedef struct {
      os_completion_header completion;
      uint64_t value;
      uint32_t width;
      uint32_t processed_bytes;
      uint64_t total_bytes;
    } os_crc_result;
    typedef void (*os_crc_completion)(void *, os_request_id, const os_crc_result *);

profile采用normal polynomial表示，非反射寄存器常量；polynomial非零且仅低width bits有效，initial/xor_output同样限制。width=64不使用1<<64，mask=UINT64_MAX。bytes按地址递增序送入，reflect_input先逐byte反转bit；算法每byte逐bit处理，非反射左移/MSB先入；reflect_output仅对最终width位state反转后xor_output并mask。initial保持给定normal state，不自动反转。此定义可表达标准refin/refout模型，但测试必须对应明确规范。

result.value为数值而非网络字节数组，低width位有效，高位0。若需要wire byte order，调用者明确编码，不引入“hardware endian CRC”第二profile。bytes0/empty CRC按initial经过reflect_output/xor_output得到合法结果。

## 3. 完整API

    os_result os_crc_open(const char *, os_crc_session **out);
    os_result os_crc_get_capabilities(os_crc_session *, os_crc_capabilities *out);
    os_result os_crc_supports_profile(os_crc_session *, const os_crc_profile *, uint32_t *out_supported);
    os_result os_crc_compute(os_crc_session *, const os_crc_operation *, os_deadline, os_crc_result *out);
    os_result os_crc_submit(os_crc_session *, const os_crc_operation *, const os_submit_options *,
                            os_crc_completion, void *, os_request **out);
    os_result os_crc_get_result(os_request *, os_crc_result *out);
    os_result os_crc_begin(os_crc_session *, const os_crc_profile *, os_crc_context **out);
    os_result os_crc_update(os_crc_context *, const uint8_t *bytes, uint32_t length, os_deadline);
    os_result os_crc_finish(os_crc_context *, os_deadline, os_crc_result *out);
    os_result os_crc_reset(os_crc_context *);
    os_result os_crc_release_context(os_crc_context *);
    os_result os_crc_close(os_crc_session *, os_deadline);
    os_result os_crc_release(os_crc_session *);

Compute同步借用bytes至返回；返回terminal状态与out.completion.result一致。Submit复制profile/operation metadata，借用bytes到terminal；COPY_TX仅在框架支持时复制成功早归还，out Request保持终态资源。processed_bytes只报告已真正进入state的输入，失败value不代表完整message CRC，不得继续当成功输出。

Begin复制profile，申请有界context slot，不持硬件lease。Update同context串行，length=0允许，累计processed总数内部uint64并检测溢出；失败Update进入Failed，不提供未知state继续计算，必须Reset或Release。每次成功Update只改变context一次，不能在timeout后重试同bytes导致重复输入。

Finish计算最终reflect/xor，Context进入Finished；重复Finish返回同一结果但不重复xor。Reset仅Ready/Finished/Failed且无update在途，将state恢复既有profile的initial，保留profile、累计total_bytes清零并清除Finished结果缓存，然后进入Ready。Updating或所属session Closing时Reset返回Busy，state、profile、累计长度与缓存均不改变。ReleaseContext无在途时释放，即使未Finished也可弃用；Close等待在途请求与context release，Closing允许ReleaseContext，不允许Update/Begin。

## 4. 停止与完整性

context状态Ready→Updating→Ready→Finished或Failed。accelerator lease在硬件quiesce且state已保存后归还；必须包含cache/传输归还屏障。同步Update Timeout可为安全停止延迟返回；无法保存可靠partial state则Failed，绝不以软件state假装hardware输入尚未消费。

domain=CRC，detail 1=PROFILE_UNSUPPORTED、2=STATE_IMPORT_UNSUPPORTED、3=STATE_SAVE_FAILED、4=INPUT_PROGRESS_UNKNOWN、5=ACCUMULATED_LENGTH_OVERFLOW。callback默认dispatcher，可非阻塞Submit/GetResult；Compute/Update/Finish/Close不允许阻塞dispatcher。不同context彼此隔离，没有全局lastCRC。

## 5. DT和后端

DT：clock-ref、status；可选irq-ref、dma-route-ref、software-route-enabled、context-pool-count、request-pool-count。profile不硬编码在DT每设备重复多份；应用传唯一算法定义，预置具名profile表由本模块头/源拥有，可在构建生成但不能把驱动私有参数当第二权威。

backend报告supported widths/polynomials/reflection、seed与state读写能力，并处理byte packing、tail和start/stop；framework验证算法、队列、context state及buffer preparation。即使DMA只能32bit，尾部必须按profile byte序处理，不添零改变message，合法分段之间state连续。

## 6. 使用与验收

使用：Open→SupportsProfile→Compute；增量Begin→Update(A)→Update(B)→Finish→ReleaseContext；异步Cancel→Wait→WaitCallbacks→Release；最后Close/Release。A/B为真实byte段，任何Update失败立即Reset或弃用，不能继续输出“全包CRC”。

验收：明确profile的empty/123456789向量；width边界1/32/64；各种refin/refout；分段与一次计算相等；byte/word/DMA路径及非4倍数尾部相等；多个context交错无污染；Finish重复稳定；Ready（Begin后/Update后）、Finished及Failed Reset均保留profile并得到同一empty结果；Updating/Closing Reset Busy且状态不变；Update timeout state不复用；Close等待context。预算为context slots、state保存成本、request/bounce池和吞吐，具体值板测冻结。

## 7. 实施落点与typed backend接口

公开include/nuttx/typed/crc.h；后端include/nuttx/typed/backend/crc.h；公共策略drivers/typed/crc/；arch与board目录只放SoC/HAL薄适配和资源报告。以下所有context仅厂商实例私有状态；具体操作参数仍typed，不存在通用void* Execute包。

    typedef struct {
      os_abi_header abi;
      const uint8_t *cpu_bytes;
      uint64_t device_address;
      uint64_t report_epoch;
      uint32_t length;
      uint32_t execution; /* PIO=0, IRQ=1, DMA=2 */
    } os_crc_backend_input;
    typedef struct {
      os_abi_header abi;
      os_result (*get_capabilities)(void *, os_crc_capabilities *);
      os_result (*supports_profile)(void *, const os_crc_profile *, uint32_t *);
      os_result (*load_state)(void *, const os_crc_profile *, uint64_t normal_state);
      os_result (*update)(void *, const os_crc_backend_input *, os_deadline,
                          uint32_t *processed_bytes);
      os_result (*save_state)(void *, uint64_t *normal_state);
      os_result (*quiesce)(void *, os_deadline);
    } os_crc_backend_ops;
    os_result os_crc_backend_register(os_descriptor_id, const os_crc_backend_ops *, void *);

Register在启动依赖满足前一次注册，descriptor ID来自唯一PlatformDescription schema；ops保存在ROM、context为静态或受控heap，保持到设备注销屏障。必需方法必须非null，未支持可选能力仍提供返回Unsupported的函数，不空指针成功。输入plan/config指针只在调用或已接纳硬件借用期限内有效，由framework持有；厂商不保存应用裸指针。

backend完成/事件上报可以从ISR调用，但仅入有界内部队列/更新完成状态，不直接运行应用callback；quiesce/stop类成功必须表示硬件和相关IRQ已不再访问借用。硬件迟到报告按request/slot关联及设备generation仲裁，不改变已固定终态。与DMA有关的plan地址/epoch由framework准备并持有资源lease，backend不复制、不clean/invalidate、不自行选择pool；没有DMA的数据操作不虚构DMA plan。


### 能力冻结和公共状态对齐

专业domain唯一使用OS_DOMAIN_CRC；本页detail名称属于该domain内稳定常量，公共code/flags不重新定义。family_operation=1表示compute；Finish采用framework内部同步Request头，total_bytes为context累计长度。 公共Release/Close失败保留对象，失败Open/Submit不交付handle；GetResult在Pending时out不变，成功只表示得到终态，专业失败见completion.result。

必需Open/Capabilities/SupportsProfile/Compute/Submit/GetResult/Close/Release；Begin/Update/Finish/Reset/ReleaseContext由incremental_supported控制。 基础方法也必须校验当前器件类型，例如单channel DAC只支持Set，multi-channel支持SetGroup；无对应硬件能力时返回Unsupported，不能以C函数存在冒称能力支持。DTO的reserved均为0，output只有成功或本页明确partial字段才可读取；ops表abi采用公共版本规范。

processed_bytes是本次有限Compute/Submit的有效字节数；Finish报告processed_bytes=0、total_bytes为所有成功Update累计长度，value为完整context CRC。Compute/Submit的total_bytes等于length（成功）或可靠partial前缀（失败）；失败value不用于完整message比较。


## 8. CRC state 事务与精确算法落点

现存`libs/libc/misc/lib_crc32.c`、`lib_crc16.c`等以及`include/nuttx/crc32.h`是固定profile软件函数，并非任意profile硬件设备框架。拟议`drivers/typed/crc/crc.c`、`crc_algorithm.c`、`crc_internal.h`及第7节typed头；仅profile逐字段完全等价时可复用现存函数，不能按名字相似替代。

context记录含复制profile、normal_state、total_bytes、Ready/Updating/Finished/Failed、cached final result、Session引用；一次Update预约包括独立state scratch和硬件lease。context-pool-count决定槽数，Begin只分配slot不占accelerator。Request/bounce/COPY_TX池按生成profile独立预算；software_route_enabled为能力说明，实际route由已发布执行policy选定，不因硬件繁忙或profile不支持自动fallback。

| 全部入口 / backend op | 确定算法 |
|---|---|
| os_crc_open / os_crc_backend_register | factory与ops注册，不加载全局seed |
| os_crc_get_capabilities / get_capabilities | 冻结能力 |
| os_crc_supports_profile / supports_profile | 先完整合法性验证，再查询既定route；合法但不支持out=0/OK，非法profile失败out不变 |
| os_crc_compute / os_crc_submit | 复制profile→预留Request/输入准备→公共one-shot算法；同步等安全归还 |
| os_crc_get_result | 读取family_operation=compute终态 |
| os_crc_begin | 检查incremental/导入导出能力→取context槽→state=initial,total=0 |
| os_crc_update / load_state / update / save_state | 预约context→取得accelerator→load原normal state→update→quiesce→save→成功一次提交state/total |
| os_crc_finish | 预约Ready→对normal_state执行一次reflect_output/xor/mask→缓存→Finished；重复返回缓存 |
| os_crc_reset | Ready/Finished/Failed且Session非Closing→重置initial/total/cache；Updating或Closing Busy |
| os_crc_release_context | 无在途即可归还context；Closing允许；不取得硬件lease |
| os_crc_close / quiesce | 拒Begin/Update，取消请求并等待安全归还；等待context显式Release |
| os_crc_release | 仅Closed Session引用归还 |

数学参考伪码（也作为软件route唯一算法）：`s=initial; for byte in address order: b=refin?reverse8(byte):byte; for i=7..0: mix=((s>>(width-1))&1)^((b>>i)&1); s=(s<<1)&mask; if mix s^=polynomial; final=(refout?reverse_width(s):s)^xor_output; final&=mask`。width=1也按输入每个bit处理，不用要求width≥8的byte左移表达式；width=64的mask单独取UINT64_MAX。

Update算法先检查total+length溢出，length=0直接成功且不访问bytes/硬件；非零硬件路线每个op失败均quiesce，归还硬件lease后标Failed，不能提交未知partial state。update返回processed_bytes>length是backend IO_ERROR；save_state失败即使输入全部消耗也Failed。失败one-shot只报告可靠processed prefix，value不得作完整结果；增量失败保留上次成功total仅作诊断，后续Finish拒绝，Reset才恢复。hardware timeout不能把重复同bytes安全性留给调用者猜测。

Finish不再取得accelerator：成功Update已保存normal state，最终reflection/xor由framework计算；这避免硬件再xor一次。软件route复用同一Context状态机和checked计数，无独立“软件lastCRC”。输入有效时不探测指针；DMA使用prepare后的精确length，尾部PIO属于该DMA plan预先声明的tail处理，不能运行中改整条route或补零。

验收预期：明确CRC-32/ISO-HDLC profile的123456789为0xCBF43926，empty为0；width1/64参考算法边界；A+B与一次输入相等；两context交错无污染；save失败后Finish拒绝、Reset恢复同profile；Finish两次一致；超时后硬件lease保留至quiesce；fixed DMA准备失败不自动软件计算。

### 实施共用入口的引用与本页记录约束

Open/Release、注册及generation校验调用[namespace factory](../core/02-device-namespace.md)；控制调用调用[control guard与终态仲裁](../core/05-request-event-lifecycle.md)，资源预留与归还调用[provider](../core/07-platform-resource-providers.md)。本页算法中的“接纳”指这些入口全部成功后的一次提交点，不另造owner、active-control计数或Request池。capabilities从注册时验证的冻结副本复制；读取实时硬件必须持control guard。Configure和所有修改入口仅检查现有owner，不隐式获取配置权。

family内部只有设备操作mutex与短IRQ状态锁；按core gate取得对象/配置引用后释放registry锁，再在设备mutex内预约操作并释放mutex，才调用provider/backend。IRQ只持IRQ锁更新预留记录；worker按设备mutex→IRQ锁取快照，释放两锁后做backend、资源归还和用户通知。不得持IRQ锁睡眠，不得持任何family锁执行callback，不得持设备mutex反向进入registry或跨设备provider。预约状态阻止竞争者穿过解锁的硬件调用窗口。

Session/Request/Subscription/control guard容量来自core05产品profile；本页附加pool容量也从同一生成profile/本页binding读取，启动时完整验证并预分配，运行时不扩池。容量耗尽在接纳前返回NoMemory；独占硬件或状态冲突Busy；不把pool不足改成另一执行方式。执行PIO/IRQ/DMA由已发布配置固定，DMA不可用返回原准备错误或Unsupported；bounce仅服从既有memory policy。有效buffer是调用者契约，校验长度、乘法溢出与memory report适配，不新增通用指针可读性探测。

GetResult、Close、Release、Cancel的公共屏障不在此重定义：拒绝不发布handle/不触发callback；已接纳对象通过可靠终态槽归还借用；失败quiesce保留记录、buffer与依赖引用，Close超时可重试。同步包装等待安全归还后才返回，即使因此超过deadline。以下验收是实施后必须执行的预期，当前仅完成文档静态核对。

