# SPI 控制器与目标事务详细设计

> 客户工程当前只交付 UART。下文涉及的独立 W25Qxx 包、PC 样板和 hosted MTD 测试均已退出当前源码树，对应路径、命令和验证结果仅供回顾原阶段。

Contract version：1.0。状态：产品设计候选，尚未批准实施。

目标头文件 `<nuttx/typed/spi.h>`。本模块为普通单数据线 SPI；QSPI/OSPI 的协议/XIP由专门模块拥有，不增加第二套实现。SPI Session绑定目标设备路径，控制器共享，目标片选、mode、上限频率来自设备树。

## Host具名endpoint到本专业的映射

公共Host签名及resource选择唯一归[Host §2/§4/§9.2](../tooling/01-host-platform-config-compiler.md)，本页只拥有专业输入/运行算法/能力与生命周期，不复制公共C#类型或root登记表。以下是全资源覆盖边界，不表示全部芯片/器件已支持；实际instance没有的资源不虚构：

Named target or Board connector + package Add, existing SpiConfig/OpenOptions and per-transaction-direction mode.

C/R/P/S/I/D/M+B target CS/polarity/part timing. SoC controller, Board wires/CS, app rate/mode/word bits.

Exact controller/target identities and SPI §9.0 attachments; simultaneous electrical/CS constraints, no child second DMA mapping.

Board只编写实际PCB/部件/source/线路与允许profile，产品Enable只记录该专业的合法业务选项，enabled集合才展开并合并完整共享闭包。配置字段分immutable fact、Board/package选择、product/runtime专业选项；变更phase由原owner规定。已批准ROOT/NESTED/NONE/runtime-only分类仍以[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)及本页默认recipe为准，不因Host endpoint存在创造新root或假adapter。Load纯验证；activation按实际reset/power/clock/pins/IRQ/DMA顺序prepare/apply/Observe，IRQ仅backend准备好后unmask。运行/重配/stop仍遵本页及core的实际quiesce、失败保留与反序释放，不允许HAL_OK代替Ready。

## 默认profile与GenericOpen初始化

分类与canonical投影见[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)，本页拥有专业验证及初始化recipe。本接口 profile按该唯一分类投影，不从当前schema遗漏推断支持范围。

validate config1292+connection1298+transport2000；产品启动配置者按已验证default配置target，专业Ready取决于实际Configure/Observe；Session只绑定target，无RX后台/专用queue参数。Generic flags=0/SHARED映射专业SHARED，CONFIG_OWNER映射CONFIG_OWNER|SHARED；typed Open按自己合法flags，reserved=0。SPI §3明确非owner必须SHARED，故绝不传flags0；48B config root和完整fixture无需增聚合。

安装配置与执行运行操作分开；Query不重复初始化。全部必需默认/连接/transport/资源和配额须发布前验证完毕，不能以全零options试开，或在缺容量时静默补值。

本owner的私有纯validator精确为 `os_result os_spi_validate_default_config(const os_spi_config *source, uint32_t source_bytes)`，版本1.0，验证ABI、字段、递归引用及专业静态限制，禁止调用Configure或启动硬件；native离散可实现性仍由既有prepare/describe核实际能力。source/view同名专业类型，私有default_index selector（SPI连接另按descriptor定位）。

## 1. 依赖与职责

公共结果/版本/Request/Subscription见[公共ABI](../core/01-c-api-contract.md)。生命周期和事件派发由core拥有；DMA/cache/复制由平台buffer服务拥有。本模块拥有word语义、目标配置、事务原子性和片选。设备树负责controller、target、CS、资源与预算；BSP只执行已准备的segment计划与停止。

## 2. 精确公开类型

```c
typedef struct os_spi_session os_spi_session;
typedef struct {
  os_abi_header abi;
  uint32_t flags, reserved;
} os_spi_open_options;
typedef struct {
  os_abi_header abi;
  uint32_t frequency_hz, rate_goal_kind, mode, word_bits;
  uint32_t bit_order, cs_setup_ns, cs_hold_ns, cs_inactive_ns;
  uint32_t reserved0, reserved1;
} os_spi_config;
typedef struct {
  os_abi_header abi;
  uint32_t flags, reserved0;
  uint64_t word_bits_mask;
  uint32_t frequency_min_hz, frequency_max_hz;
  uint32_t max_segments, max_words_per_segment, max_requests, reserved1;
} os_spi_capabilities;
typedef struct {
  os_abi_header abi;
  const uint8_t *tx;
  uint8_t *rx;
  uint32_t word_count, flags, delay_after_ns, reserved;
} os_spi_segment;
typedef struct {
  os_abi_header abi;
  const os_spi_segment *segments;
  uint32_t segment_count, reserved;
} os_spi_transaction;
typedef struct {
  os_completion_header completion;
  uint32_t completed_segments, active_segment;
  uint32_t active_tx_words, active_rx_words;
  uint32_t tx_prefix_valid, rx_prefix_valid;
  uint64_t clock_complete_ns;
} os_spi_progress;
typedef struct {
  os_abi_header abi;
  uint32_t state, configured_frequency_hz;
  uint64_t config_epoch;
  uint32_t frequency_valid, reserved;
} os_spi_state;
typedef struct {
  os_abi_header abi;
  uint32_t kind, reserved;
  os_result result;
  uint32_t result_reserved;
  os_spi_state state;
} os_spi_event;
typedef void (*os_spi_completion)(void *context, os_request_id request_id,
                                 const os_spi_progress *result);
typedef void (*os_spi_callback)(void *context, const os_spi_event *event);
```

open.flags使用公共OS_OPEN_CONFIG_OWNER/SHARED，非owner必须SHARED，owner可同时申请SHARED；同target一个owner，普通Session共享已配置target。frequency_hz为正requested Hz，rate_goal_kind取共享OS_RATE_GOAL_EXACT=1或OS_RATE_GOAL_CEILING=2（0非法），语义与共享schema权威见第8节。EXACT实际值须等于请求，否则启动前Unsupported；CEILING允许实际值≤请求且满足controller/target实际上下限，请求高于native最大值不自动拒绝；GetState返回真实观察值。mode=0..3分别CPOL/CPHA=00/01/10/11；word_bits=1..64为公开bytebuffer表示上限，cap.word_bits_mask对应bit `UINT64_C(1)<<(word_bits-1)`必须存在，先验证范围再移位，不把公共范围误称native硬件支持；bit_order MSB_FIRST=0/LSB_FIRST=1。setup/hold/inactive为最小ns，不能实现则Unsupported，不能静默忽略。目标owner Configure只在该target无queued/inflight请求时成功，否则Busy；框架在事务开始时切换mode/frequency，普通Session不能改总线全局状态。

cap.flags FULL_DUPLEX=0x01/IN_PLACE=0x02/CS_TOGGLE=0x04/LSB_FIRST=0x08/INTERSEGMENT_DELAY=0x10（前缀 `OS_SPI_CAP_`）。max_segments、max_words、max_requests为正整数profile上限，不隐式分段改变CS语义。segment.flags CS_TOGGLE_AFTER=0x01，其余0；最后一段该位必须0。无标志时片选跨segment保持有效，所有段一个总线lease原子执行，不插入其他目标事务；可选toggle要求完整inactive时间且仍保留总线lease。delay_after_ns为0或能力范围内延时；最后段delay为0。

word_count>0，segment至少tx/rx之一非null；纯RX发送全1 dummy word（有效低word_bits为1），纯TX丢弃RX。每word连续占`storage_bytes=(word_bits+7)/8`个byte（1..8），little-endian无符号整数，高于word_bits的输入位必须0，输出高位为0；effective_bytes=`word_count*storage_bytes`，乘法和完整范围先验证。首版不得把word_count称字节数。全双工tx/rx等长；部分重叠拒绝InvalidArgument，完全同地址仅IN_PLACE且后端可保证原TX消费之前不覆盖时支持，否则Unsupported，不由临时随机复制声称支持。

Submit消费公共os_submit_options，flags/reserved为0；BORROW支持所有合法事务，COPY_TX仅所有segment纯TX时支持，接纳前复制，带RX或in-place返回Unsupported；priority/deadline依公共定义。transaction/segment描述符在接纳前复制到有界框架槽，Submit返回后可以释放描述符；BORROW payload tx/rx借用到terminal；同步Transfer任何返回payload均归还。所有segment的buffer预检、bounce预约、路由准备完成后才取得总线并拉CS，任一prepare失败不产生时钟/片选脉冲。不能在持总线锁后等bounce池，不能中途由于准备失败破坏事务。

progress.completed_segments为完整完成的前缀0..segment_count；active_segment为第一个未完整完成段，全部完成时UINT32_MAX。active_tx/rx_words分别为该段已上总线/已拷回用户有效前缀；tx_prefix_valid/rx_prefix_valid为0/1，硬件不能证明时valid=0且对应计数0。SPI DMA FIFO入队数量不算已clock出的TX数量。已完整segment全部RX有效，失败只copy-back确知有效前缀。clock_complete_ns成功时单调ns，失败0。成功需最后word移出、RX收完、外设busy清除、CS按hold释放、cache/copyback完成，DMA TC不是成功。SPI不证明对端业务已接受。

state STOPPED=0/READY=1/BUSY=2/REMOVED=3/UNAVAILABLE=4，前缀OS_SPI_STATE_；event kind STATE=1/ERROR=2/REMOVED=3，mask bit=`1u<<(kind-1)`。ERROR的state仍真实，不用event冒充请求完成。SPI domain detail NONE=0/OVERRUN=1/MODE_FAULT=2/UNDERRUN=3/CS_TIMING=4/PROGRESS_UNKNOWN=5（前缀OS_SPI_DETAIL_）。

## 3. 全部公开方法

```c
os_result os_spi_open(const char *path, const os_spi_open_options *options, os_spi_session **out);
os_result os_spi_get_capabilities(os_spi_session *spi, os_spi_capabilities *out);
os_result os_spi_configure(os_spi_session *owner, const os_spi_config *config);
os_result os_spi_get_state(os_spi_session *spi, os_spi_state *out);
os_result os_spi_transfer(os_spi_session *spi, const os_spi_transaction *transaction, os_deadline deadline, os_spi_progress *out);
os_result os_spi_submit(os_spi_session *spi, const os_spi_transaction *transaction, const os_submit_options *options, os_spi_completion completion, void *context, os_request **out);
os_result os_spi_request_get_result(os_request *request, os_spi_progress *out);
os_result os_spi_subscribe(os_spi_session *spi, uint32_t mask, os_spi_callback callback, void *context, os_subscription **out);
os_result os_spi_close(os_spi_session *spi, os_deadline deadline);
os_result os_spi_release(os_spi_session *spi);
```

所有结构/path/out非null；Subscribe.callback非null，Submit.completion可null。output abi由调用者初始化。Open拒绝错误family、资源冲突、未Ready；Submit拒绝无Request/零callback，参数/范围/能力错误在启动前返回，已接纳则每completion唯一terminal。typed GetResult验证SPI family，Pending不输出terminal；查询成功与out.completion.result分开。Cancel、Wait、WaitCallbacks、Release用公共Request；退订用公共Subscription Close/Release。

## 4. 生命周期、上下文与竞争

```mermaid
stateDiagram-v2
  Prepared --> Queued: 所有buffer准备成功
  Queued --> Active: 总线lease与target配置
  Active --> Quiescing: 完成或cancel或timeout
  Quiescing --> Terminal: SCK停止 CS释放 copyback结束
```

队列取消不产生CS；在途取消需停止DMA/IRQ与SCK、释放CS，报告可证明进度；禁止Abort函数返回就归还借用。操作截止触发停止，同步可能超过截止以确保归还；Wait超时不停止请求。可靠completion接纳时预留，不使用可丢状态事件队列。Close拒绝新操作、取消排队/在途、等待quiesce及所有callback drain；timeout保持Closing。未释放terminal Request可在Closed后读结果/Release。callback默认dispatcher，允许Query/非阻塞Submit，禁止同步Transfer/Wait/阻塞Close；context到成功WaitCallbacks或Close才归还，payload仅callback有效。

## 5. 设备树、预算与性能

DT target字段：reg/CS选择、允许最小频率（可选，未设置为无额外target下界，由native floor约束）、最大频率、mode、word-bits、bit-order、CS电气极性、setup/hold/inactive、可选delay和队列预算；controller含clock/reset/pin/IRQ/DMA路由。CS GPIO/provider与硬件CS保持一套资源authority。后端消费目标配置和准备计划，报告实际clock、shiftedwords、RX有效范围与quiesced。普通SPI不定义XIP映射/quad command，转交[QSPI/OSPI](qspi-ospi.md)。

RAM上界=`Q*(request+Smax*segment_desc+result+receipts)+Σround_up(TX/RX_effective_bytes, DMA/cache约束)`；full duplex常两块bounce，段描述来自pool，禁止任务栈构造大事务副本。总线占用近似 `Σ(words*word_bits/f_actual)+CS setup/hold+延时`，队列调度按核心公平/优先级预算，不能在事务中抢占片选原子域。默认能力不支持in-place；选配功能仅实际编译/声明时进入。

## 6. 实施验收

需执行：1/4/8/9/16/24/32/64bit公开数据布局（每项仅native支持时执行）与高位验证；RX-only dummy；全双工与部分overlap拒绝；全部buffer预检失败零CS/SCK；多target mode切换与整事务不交错；CS toggle/delay；部分段取消与RX哨兵；DMA TC早于busy清除不提前成功；context drain/Close超时；H7 Cache/TCM bounce及双向cacheline邻接保护。host证明队列和语义，逻辑分析仪证明CS/SCK及最后位完成。N-SPI同源hosted软件子集已于R6重编64 TU并独立运行PASS；本段完整bit-width/IRQ/DMA/H7物理矩阵及板测仍按实际证据另验。

SPI family_operation高16bit为公共SPI domain，低16bit TRANSFER=1；查询失败/Pending/等待Timeout不改out。


事件result在ERROR tag包含公共失败code/本domain detail，其它tag为OS_OK；result_reserved为0。所有专业固定编码常量以前文所列OS_SPI_前缀的大写形式生成，同名字段表只有本模块单一权威。



常量全名规则：mode使用OS_SPI_MODE_0/1/2/3；bit_order为OS_SPI_MSB_FIRST=0/OS_SPI_LSB_FIRST=1；segment位为OS_SPI_SEGMENT_CS_TOGGLE_AFTER=0x01；event kind为OS_SPI_EVENT_STATE=1/ERROR=2/REMOVED=3。能力、状态、detail前缀分别OS_SPI_CAP_/OS_SPI_STATE_/OS_SPI_DETAIL_。BORROW payload寿命到terminal；COPY_TX成功接纳后TX源立即归还。

## 7. typed backend 与实施落点

公开header `include/nuttx/typed/spi.h`，lower `include/nuttx/typed/backend/spi.h`，framework `drivers/typed/spi/`，arch/board适配硬件而不重写policy。注册引用[core03](../core/03-bsp-porting.md)，映射引用[platform01](../platform/01-memory-master-dma.md)。

```c
typedef struct {
  const uint8_t *pio_tx;
  uint8_t *pio_rx;
  os_dma_mapping_info tx_dma, rx_dma;
  os_resource_id tx_dma_channel, rx_dma_channel;
  uint32_t word_count, execution, flags, delay_after_ns;
} os_spi_backend_segment;
typedef struct {
  os_abi_header abi;
  os_request_id marker;
  os_epoch report_epoch;
  os_descriptor_id target;
  uint32_t segment_count;
  os_spi_config config;
  uint32_t expected_frequency_hz, chip_select_id;
  const os_spi_backend_segment *segments;
} os_spi_backend_plan;
typedef struct {
  os_abi_header abi;
  os_request_id marker;
  os_result status;
  uint32_t hardware_quiesced, cs_released;
  uint32_t completed_segments, active_segment;
  uint32_t active_tx_words, active_rx_words;
  uint32_t tx_prefix_valid, rx_prefix_valid;
  uint64_t clock_complete_ns;
} os_spi_backend_progress;
typedef struct {
  os_abi_header abi;
  os_result (*describe)(void *context, os_spi_capabilities *out);
  os_result (*prepare_config)(void *context, os_descriptor_id target, const os_spi_config *desired, os_spi_config *resolved);
  os_result (*configure)(void *context, os_descriptor_id target, const os_spi_config *desired, os_spi_config *actual);
  os_result (*start)(void *context, const os_spi_backend_plan *plan);
  os_result (*request_stop)(void *context, os_request_id marker);
  os_result (*query_progress)(void *context, os_request_id marker, os_spi_backend_progress *out);
  os_result (*shutdown)(void *context);
} os_spi_backend_ops;
os_result os_spi_backend_register(os_descriptor_id controller, const os_spi_backend_ops *ops, void *context);
os_result os_spi_backend_report_progress(os_descriptor_id controller, const os_spi_backend_progress *progress);
os_result os_spi_parent_open_for_child(os_descriptor_id child_descriptor,
    os_device_id expected_child_device, uint64_t expected_child_generation,
    os_device_id expected_spi_target, os_spi_session **out_spi,
    os_epoch *out_active_epoch);
os_result os_spi_parent_get_active_config(os_spi_session *parent,
    os_spi_config *out_actual, os_spi_state *out_state,
    os_epoch *out_execution_epoch);
```

`os_spi_parent_open_for_child`是schema生成到`<nuttx/typed/backend/spi.h>`的受控backend SDK入口，仅供编入的逻辑子adapter在普通可等待线程调用，不是应用SPI API；ISR、dispatcher、typed engine及持registry/provider自旋锁时不得调用。所有指针和三个expected身份值须有效且非零；有效out指针在失败时分别为NULL、0，成功才交付一个Owned `OS_OPEN_SHARED` SPI target Session及本次核对的active epoch。SPI owner pin同一现役publication frame，核child descriptor对应的完整DeviceId/generation等于两个输入、child为真实编入的INITIALIZING/READY逻辑节点、其parent full DeviceId等于expected_spi_target；parent同frame须为family2/PRIMARY1/binding`0x10000201`、Core READY并具SPI target接口/adapter，controller binding65538不能代替target。不在此通用入口硬编码W25型号。然后以Core私有`os_typed_parent_open`按同frame epoch与family SPI开父Session，保持frame pin直至打开及现役child身份/epoch复核完成；旧token或并发改代按Removed处理，已打开的Session先Close/Release安全归还；Close未安全完成则由SPI/Core保留该未交付Session及依赖待恢复，不能丢失引用。成功Session的Core pin保有父generation；子状态发布新epoch后，后续父事务按当前兼容execution frame执行，不要求其plan epoch等于本次Open输出epoch。树外子包只include生成的backend SDK，不include Core私有头、不通过普通path Open绕过身份核对。父Session由子实例持有；所有父Request terminal、WaitCallbacks、Release及外层Request quiesce/callback drain后，才执行父`os_spi_close`，成功后`os_spi_release`；无法证明安全则保留父依赖待恢复。

`os_spi_parent_get_active_config`也是仅供编入逻辑子adapter的backend-only入口，由拥有`static g_spi_lock`及`spi_find_target`的`drivers/typed/spi/session.c`实现，不跨TU暴露锁或target。它先核parent Session、三个out指针及配置/state输出ABI，再取得当前兼容target execution frame pin，在`g_spi_lock`同一短锁内复制成功Configure后的`target->observed`与`target->state`；`target->config`只是requested配置。仅当专业state为READY、`frequency_valid=1`、实际配置ABI有效且`observed.frequency_hz`为正并等于`state.configured_frequency_hz`时交付快照；返回前复核该frame仍可执行。三个out只在全部成功时写入，任何错误均保持原值。`out_state.config_epoch`是target配置计数，`out_execution_epoch`是此次publication frame执行代，两者无需相等；无关publication前进不会自行使旧`config_epoch`失效。

此getter只证明读取时的实际配置，不给getter→下一次Submit之间提供配置租约；现有SPI Submit没有expected-config-epoch入参。逻辑child初始化及每个新外层操作应重读并核专业实际配置及已观察`config_epoch`，但不能称此举阻止两次调用之间的重配竞争。W25软件fixture由唯一受信CONFIG_OWNER协调：child活跃期不调用Configure；需要重配时先阻child新业务并停止child，排空全部父Request、callback与lease，关闭父子依赖，再Configure、重新验证并发布child。产品须由既有DeviceTree affected闭包或同等受信顺序另证；持有CONFIG_OWNER本身及普通Configure均不自动停止child。

每segment execution PIO=0/IRQ=1/DMA=2（OS_SPI_EXEC_）；PIO/IRQ指针为准备后的CPU视图，DMA用两个方向的mapping_info，未用方向mapping全0，DMA模式pio指针NULL。dummy/丢RX由lower明确执行，不申请未知buffer。word_count及flag与公开segment单位一致，config保存完整已验证requestedHz+rate_goal_kind目标，expected_frequency_hz为纯prepare选出的实际Hz，target为绑定descriptor，chip_select_id为第9节连接记录解析出的非零compiled CS选择号。全部segments/plan/CPU与DMA区在quiesce前稳定，取得独占bus lease之前全prepare。后端不得逐段释放CS违背flag，不得把整事务拆给其他target。

hardware_quiesced=1证明SCK、DMA/IRQ/descriptors已停止访问；cs_released=1证明CS已按hold释放，二者都满足才框架归还bus与buffer。进度是硬件已clock TX和已写RX前缀，尚未cache/copyback；framework转换单位并完成映射后才给应用有效结果。marker恒为Request ID，controller同一时刻一个事务，不用global last-request。query/report可多次，核心只发布一次terminal；report_progress IRQ安全且写预留请求状态，不进入可丢事件队列。非OK start只可在零硬件副作用、无在途访问时立即拒绝，否则start须接纳并report真实失败/停止。已Public接纳的lower拒绝仍交付唯一失败callback，Public拒绝零callback。

request_stop只发停止意图，query/report给静止证据；HAL Abort返回不替代证据。所有ops必需，注册在启动前、表/context永久、重复ConfigConflict运行替换Busy。describe/configure/query为线程方法，report可IRQ，shutdown需已quiesce所有marker和CS。框架负责cache/复制/terminal/回调，lower只硬件事实。



Backend注册descriptor须存在并匹配family/binding，0无效；registry绑定compiled ops/context，不能由DT指定函数地址。框架在configure/start前取得该descriptor声明的clock/reset/pin/IRQ/DMA等lease并准备buffer，backend.context只保留厂商控制器私有状态及既有硬件基址，不成为新的资源owner。第一个configure负责已供资源控制器的必要硬件初始化，最后shutdown仅停自己控制器，公共provider协调clock/reset。DMA plan每个mapping.report_epoch必须等于plan.report_epoch，dma_channel为已租provider资源ID；PIO/IRQ对应channel为0。struct abi/reserved规则及backend查询结果仅OS_OK写out；parent Open失败输出按本节helper专条清零，错误详因只使用本family detail。

SPI DMA tx_dma_channel/rx_dma_channel对应各自已租资源，方向未用为0；非DMA两个channel为0，所有有效mapping.report_epoch与plan一致。配置不自行获取总线、GPIO CS或reset，framework已经持lease。

## 8. 通用频率目标、native能力与公开表示

频率goal编码唯一引用[core01公共ABI](../core/01-c-api-contract.md)及canonical schema；[core07](../core/07-platform-resource-providers.md)只消费同一编码：`OS_RATE_GOAL_EXACT=1`、`OS_RATE_GOAL_CEILING=2`，0及其它值InvalidArgument。SPI只存requested `uint32_t frequency_hz`和kind，不重新定义HostSDK类型、厂商分频枚举或寄存器字段。schema生成的缺省profile必须显式输出CEILING与正的产品目标Hz；EXACT不由漏字段默认降级，缺required字段拒绝。Host正式DTO为FrequencyGoal(RateGoalKind Kind, Hertz Value)、Hertz(ulong Value)，`goal.Value.Value`（即FrequencyGoal.Value.Value）checked验证1..UINT32_MAX后映射frequency_hz，`FrequencyGoal.Kind`映射rate_goal_kind，同一规范对象产生可读C和DTB，序列化不能丢kind。

`os_spi_config`本轮候选layout为48B/align4：abi0..7、frequency_hz8、rate_goal_kind12、mode16、word_bits20、bit_order24、cs_setup_ns28、cs_hold_ns32、cs_inactive_ns36、reserved0=40、reserved1=44；reserved为0。`os_spi_capabilities`48B/align8：abi0、flags8、reserved0=12、word_bits_mask16（u64）、minHz24、maxHz28、max_segments32、max_words36、max_requests40、reserved1=44。这些是候选设计变更，需要生成header sizeof/offsetof验收，当前没有已编译ABI证据。

backend `prepare_config`是必需线程方法，无硬件/clock/CS副作用，依据SoC-native时钟量化、target min/max、现役资源及report epoch进行可实现性预检，成功resolved.frequency_hz为实际可产生的正Hz，其余字段及goal_kind保留，失败out不改。EXACT只有resolved.frequency_hz==desired.frequency_hz才可成功；CEILING须resolved.frequency_hz≤desired.frequency_hz且落入controller和target约束交集。没有合法解Unsupported，区间支持不证明任意离散点都能实现；native分频选择完全在SoC-private实现。

framework在修改hardware及CS前调用prepare、验证输出goal与cap约束，再在总线lease下configure。configure实际返回observed.frequency_hz，framework再次检查EXACT等值/CEILING上界及已prepare值一致；观察不符不得继续start、不得发布假Ready，恢复原配置并观察确认，恢复失败Unavailable。plan.config保留原request+kind，expected_frequency_hz带已验证resolved值；start仅按已实际配置的同值执行，不擅自再次降速。实际工作频率由GetState configured_frequency_hz报告；目标改变、provider epoch切换或native条件变化需要重新prepare，Host先验通过不能替代MCU检查。

例如native/target最大500kHz：EXACT(1MHz)在Host产生OSCFG_UNSUPPORTED_RATE，在MCU prepare同样Unsupported且零CS/SCK/寄存器修改；CEILING(1MHz)可选择500kHz或其他合法较低native点。EXACT(333333Hz)即使落min/max区间，native只能333000Hz也拒绝；CEILING允许333000Hz（须满足最小值）。所有失败不钳制public requested字段以隐藏目标落差。

word_bits1..64仅表示API可表达的word，不声明任何控制器拥有全部宽度。mask bit0表示1bit、bit63表示64bit，用先校验1..64再`UINT64_C(1)<<(n-1)`；native实际集合可仅8/16、或1/7/24/32/64等，不借鉴某厂商寄存器范围作为公共范围。超64的native能力须版本化扩展，不通过截断强塞基础接口。每word容器为ceil(bits/8)byte而非CPU寄存器宽，24bit正好3B、32bit4B、64bit8B；pointer仍uint8_t*，不要求未对齐uint64_t解引用。容器字节次序little-endian与SPI bit_order独立：bit_order只控制有效word上线bit顺序，unused高位总0，dummy有效位全1。DMA原生width/packing限制由prepared buffer/backend处理，不改变应用表示；不可转换能力Unsupported。禁止用`1u<<32`等未定义移位检查能力。

针对性实施验收增加：EXACT目标超上限及区间内不可量化点两者零硬件动作；CEILING高于max合法降速；实际observe越界阻start与真实恢复；Host Kind及goal.Value.Value经C/DTB完全保留；0kind拒绝；word mask bit0/31/63及n=0/65拒绝；1/7/24/32/64bit高位/字节布局按native支持验证；更宽native不污染基础ABI。仅更新设计，未生成header、构建或板测。




### 8.1 实际频率快照与Unavailable恢复

`OS_SPI_STATE_UNAVAILABLE=4`是正式state编码，controller恢复不确定时将所有依赖target置此状态，绝不保留旧READY假象。`os_spi_state.frequency_valid`为0/1：1时configured_frequency_hz是最近一次真实观察的当前Hz，0表示当前频率未知且configured_frequency_hz=0；reserved为0。config_epoch为最后确认的配置代次，失败不假冒新epoch成功，实际state/frequency独立描述失败状态。state布局为32B/align8：abi0、state8、configured_frequency_hz12、config_epoch16、frequency_valid24、reserved28，生成schema sizeof/offsetof应对拍。

configure实际观察与prepare目标不符时拒绝start，保存真实observed频率/valid，进入受控恢复。恢复成功须重新观察旧line/clock、确认所有controller IRQ/DMA/descriptor静止及实际频率满足旧goal后才恢复Ready；恢复失败或观察不可取得保UNAVAILABLE，已知真实Hz仍保留，未知valid0，不用旧目标值伪造observed。整个controller及共享影响target关闭新Transfer/Submit gate，返回OS_UNAVAILABLE，不把失败局限为一个target而让其它target沿不确定总线继续操作。

UNAVAILABLE允许Query和Close，以及配置owner的明确受控Configure恢复；后者须取得controller独占gate且已真实quiesce所有在途、保留父资源lease及未归还buffer，无法证明静止或仍有请求时Busy，不能用reset丢弃借用。Configure恢复再次prepare/apply/observe确认后才统一重新开放受影响target；不能恢复则继续Unavailable、如实返回失败。没有新增恢复API或自动静默重试，平台重新启用同样遵守资源/静止/观察屏障。Close也必须先确认静止/结算所有ownership，不能因为状态Unavailable就释放backing。

验收增加：observe失配时GetState报告Unavailable及真实Hz；restore失败已知/未知频率分别valid1/0；共享controller所有target拒新操作；owner恢复尚未quiesce返回Busy并保留lease/buffer；确认恢复后才能全部Ready。N-SPI hosted软件链已构建运行；本段完整恢复组合和目标/上板验证尚未由此证明。

Session引用说明：os_spi_release只归还Owned管理引用，唯一规则见[core02](../core/02-device-namespace.md)：非最后管理引用在Open/Closing可归还，最后管理引用只有成功Close后归还，Release不隐式Close。Unknown/typed/interface共同计入管理引用；Request/Subscription/lease内部保活不计管理者，不能借此弃最后Close责任。Unavailable拒绝I/O不禁止非最后管理引用归还，所有Request/Subscription/packet/RX等专业Release屏障保持原契约。


SPI transaction的传输方式按platform02 §6.1目标策略固定，所有segment沿同mode；DMA模式仅做允许的direct/bounce适配，不因长度或buffer条件切PIO/IRQ。

Host可通过ConfigContext.CreateSpiTarget从BSP具名controller与SpiChipSelectRef合法CS选择创建应用命名target；mode/word-bits/bit-order/frequency与CS setup/hold/inactive逐字段由本页schema投影，接口定义见tooling/01 §2/4/5。实例无需板库提前预置，CS/pin资源仍引用BSP已有能力，不从路径或任意数字生成硬件。其引用可传给任意已接入的SPI外设包，外设的family身份独立于SPI target。


## 实施算法与逐入口覆盖（详细设计交付）

本节为前述契约的实施分解；只规定拟议源码、内部对象与验收，不表示代码或验证已交付。

### D.0 源码落点与接入边界

本轮直接阅读确认现有接入位置为`drivers/spi/spi_transfer.c` 的SPI_LOCK/SELECT/EXCHANGE事务边界、`include/nuttx/spi/spi.h` 及 `arch/arm/src/stm32h7/stm32_spi.c`。拟议实现文件位于本页既定`drivers/typed/spi/`：`spi_session.c`（配置/目标）、`spi_transfer.c`（segments计划/队列/进度）。公开/后端header沿用本页原路径；SoC-private落点为`modules/ST/soc/stm32/h7/h723/native/typed/`下stm32_spi_typed.c。board仅编译注册胶水与资源描述。未来将family加入`drivers/typed/{Kconfig,Make.defs,CMakeLists.txt}`并并入`drivers/libdrivers`；不在本轮创建这些文件。旧字符/网络/块驱动不得与typed adapter同时拥有同一控制器IRQ、DMA和reset；编译选择/实例绑定在资源注册前拒绝重复owner。可复用寄存器辅助逻辑，不能将旧阻塞方法的返回值直接当异步quiesce。

### D.1 内部存储、执行线程与锁

下列为实现私有字段和过程标签，不增加公开 ABI、另一套 Request 状态机或配置接口。每实例拥有 `gate`（core 的 Session/config/control gate）、配置/generation快照、待执行索引队列与active索引；每请求扩展保存owned描述、当前步骤、已确认进度、停止意图、首个业务失败、cleanup失败及映射/父请求引用。可靠完成使用core接纳时预留的result/receipt，不经过可丢事件队列。所有计数由产品profile给出正的上限；请求/描述/receipt先预留，硬件buffer/channel在Prepared之前备齐。无空request/receipt/描述槽为NoMemory，独占配置或正在恢复冲突为Busy；已接纳后的prepare资源失败走唯一失败terminal。无无界heap扩容、每设备新线程或栈上持久plan。

锁顺序：先以core入口取得短引用及gate许可，随后释放registry锁；需要同时持锁时只能 `family gate → request短锁 → ingress短锁`。ISR仅持ingress短锁写预留事实，释放后唤醒共享worker；worker先取走事实再取gate，绝不反向嵌套。调用backend、父typed API、buffer服务、Wait/WaitCallbacks、callback以及任何可睡眠动作前释放上述短锁；用generation、控制guard和忙标志保留操作权，返回后重新校验。配置、恢复、break等控制均进入core control guard；Close看到同一个活跃控制计数，不另计一份。应用callback由dispatcher无family锁调用。

### D.2 可复用执行过程与线性化点

这些过程均落入本页指定的family文件；`R`为core Request，`G`为core control guard。

```text
D-OPEN: 验证路径/ABI/options → core factory解析descriptor并取得引用
        → 核对family/binding/权限、预留session及专业pool
        → 读取已验证cap/config快照 → gate内发布Open；失败逆序归还、out=NULL。
D-QUERY: 取得合法短引用 → 核对out ABI/专业operation → acquire读已发布快照
         → 仅OK复制out；Pending/错误保持out，不查询阻塞硬件。
D-CONFIG: 验证owner及参数 → core control_enter取得G并关配置启动gate
          → 专业空闲/producer屏障 → 无锁调用预检/应用/实际观察
          → gate内发布新配置/epoch（线性化点）→ control quiesced/leave。
          应用失败尝试恢复先前真实配置；不能证实恢复则Unavailable并保留依赖。
D-SUBMIT: 验证描述及checked范围 → 从Session取得并pin当前兼容execution frame/selected_epoch
          → 同代预检target config/connection/transport、controller身份、固定route资源与映射
          → 预留R/描述/receipt、必要COPY_TX源副本；私有admit传selected_epoch
          → Core在接纳前核expected_epoch与其execution_epoch相同，gate内复查并发布Submitted（唯一接纳点）
          → 成功后Request独立pin该代，释放预检frame；现有typed engine调度Prepared/Started/backend start。
          start非OK仅接受零硬件访问的拒绝；接纳后的所有失败走D-FINISH。
D-FINISH: ingress按marker保存硬件事实 → worker核对generation和专业进度
          → 业务完成/失败与停止意图交core仲裁 → 请求停止（必要时）
          → 等真实quiesce → 仅有效RX前缀cache/copyback → 归还传输资源
          → core release发布Terminal（buffer归还点）→ 可靠callback派发/drain。
D-SYNC: 使用D-SUBMIT同一执行器的内部R → 等待terminal及callbacks → 复制专业结果
        → 释放内部R → 返回操作结果；操作deadline触发停止，仍等安全归还后返回。
D-SUBSCRIBE: 预留subscription/预算 → gate内加入Active快照（线性化点）；失败不留context。
D-CLOSE: core gate Open→Closing（关新接纳）→ 撤producer/专业入口
         → 队列请求停止、active请求D-FINISH、control退出、callback及专业lease屏障
         → 无锁shutdown（存在该op时）→ 归还资源 → core发布Closed。
         deadline只结束等待，留Closing及全部未安全归还引用；重复Close继续同屏障。
D-RELEASE: 交core管理引用规则；非最后Owned引用可归还，最后引用要求Closed。
D-REGISTER: 解析完整descriptor → 比对family/binding/ABI/必需ops → registry受控注册。
            未发布前任何失败无硬件副作用；重复/活动替换按现有契约拒绝。
```

专业同步控制若借用caller数据，也必须在返回前安全归还；不能把后台guard当成提前归还许可。资源策略为已配置PIO/IRQ/DMA：prepare失败不选择另一模式。逻辑FORWARDED仅在本页明确的组合adapter使用，物理transfer的map/cache/bounce由实际物理层唯一执行。

| 当前阶段 | Cancel/操作deadline | Close/移除与ownership | 完成条件 |
|---|---|---|---|
| 未接纳 | 不形成Request | 拒绝，新借用未建立 | out Request为空、零callback |
| Submitted/Prepared未start | 停止排队/撤准备，不启动新硬件 | 保留R直到资源撤销；移除使generation失效 | 零硬件进度，唯一terminal |
| InFlight | 记录意图并发stop；不改写已发生的传输 | 保留payload/plan/父依赖，拒绝新操作 | 本family真实业务与quiesce证据 |
| Stopping | 重复意图幂等，不重复abort/terminal | Close超时仍Closing，无法确认停止则恢复worker继续持有 | 不凭HAL返回释放buffer |
| Quiesced | 不重新启动 | 完成有效区copyback后才归还借用 | Terminal发布前完成内存可见性 |
| Terminal | 不改既有结果 | callback未drain只保留context；结果token可越过Close | request Release仍要求callback drain |

错误选择复用core仲裁：不可变terminal不被后来Cancel/移除改写；已确认业务完成与取消的先后按core完成事实判断。参数/ABI/能力失败在任何接纳或硬件动作前返回。未完成请求的真实专业错误、deadline/取消/移除按[core05 §9.3](../core/05-request-event-lifecycle.md)在同一Request短锁的决定性原因首登记顺序仲裁；硬件证明stop生效前已经完整成功时可按该条款修正尚未发布的取消结果，进入FIFO不构成成功。专业层不再引入另一套全局优先序；首个业务失败及其有效/未知范围保存在专业结果记录，后续stop、恢复、unmap、父drain错误单独保留诊断，不能以cleanup成功洗掉原失败或以cleanup失败捏造进度。无真实静止时不发布释放借用的terminal。

### D.3 逐入口到执行过程的覆盖

每行的验收标记指本页D.5；同一行列出的过程按顺序执行，不把同步入口另实现成一条不受队列约束的路径。

| 入口（完整符号） | 实施过程 | 必须覆盖的验收 |
|---|---|---|
| `os_spi_open` | D-OPEN | A/D |
| `os_spi_get_capabilities` | D-QUERY | A/D |
| `os_spi_configure` | D-CONFIG → D.4专业空闲/配置屏障 | A/D |
| `os_spi_get_state` | D-QUERY | A/D |
| `os_spi_transfer` | D-SYNC → D.4专业操作 | A/B/C/E |
| `os_spi_submit` | D-SUBMIT → D.4专业操作 | A/B/C/E |
| `os_spi_request_get_result` | D-QUERY | A/D |
| `os_spi_subscribe` | D-SUBSCRIBE → 专业事件路径 | A/B/C/E |
| `os_spi_close` | D-CLOSE → D.4专业producer/父链屏障 | A/B/C/E |
| `os_spi_release` | D-RELEASE | A/B/C/E |
| `os_spi_backend_register` | D-REGISTER | A/D |
| `os_spi_backend_report_progress` | D-FINISH ingress → D.4专业事实处理 | A/B/C/E |
| backend `ops.describe` | D-OPEN/D-REGISTER 能力快照校验 | B/D/E |
| backend `ops.prepare_config` | D-CONFIG/D.4 纯频率预检，无硬件副作用 | B/D/E |
| backend `ops.configure` | D.4 总线lease下apply/observe | B/D/E |
| backend `ops.start` | D-SUBMIT → D.4执行计划 | B/D/E |
| backend `ops.request_stop` | D-FINISH停止意图，不代表静止 | B/D/E |
| backend `ops.query_progress` | D-FINISH读取marker真实进度 | B/D/E |
| backend `ops.shutdown` | D-CLOSE全部专业屏障后停止自身硬件 | B/D/E |

### D.4 SPI总线原子域与逐segment执行

controller单active slot和target队列引用；target保存requested/resolved/observed配置与epoch；R持最多max_segments个owned descriptor及各方向映射记录。segment元数据和dummy/sink需求都在CS前备齐，不在片选期间申请pool或等待channel。完整重叠只在IN_PLACE能力允许时准备安全同域计划；部分重叠拒绝。

```text
TRANSFER: 全段检查word_count*ceil(word_bits/8)、高unused位、重叠、flag
 → D-SUBMIT → worker prepare全部方向/段 → 独占controller lease
 → prepare_config(requested) → configure/observe与resolved比对
 → CS assert + setup → for segment i:
      clock精确word_count；记录TX clock/RX已写完整word；等段线路完成
      非末段执行delay；若CS_TOGGLE_AFTER则hold/deassert/inactive/assert/setup
      否则保持CS，不调度其它target
 → 最后一位完成 → hold → CS deassert → inactive约束后允许下一事务
 → SCK/DMA/IRQ quiesced且cs_released → D-FINISH。
```

停止可以发生在任一segment；不得为了“完成事务”继续发送尚未启动的后续段。lower停止SCK/DMA，按允许的电气次序释放CS，报告已完成段数和active段确知word前缀；前缀不可靠时valid=0，相应计数不伪造，所有未确认RX不copyback。成功后active_segment及active量按前文结果编码，不能把DMA残量当线路时钟数。硬件仍拉住CS则保留controller lease并Unavailable，不允许另一target启动。配置恢复流程严格用本页8.1；整个共享controller门禁一起关闭/恢复。

附加验收：三段事务对另一target完全不可穿插；中间toggle只改变CS不归还总线；第2段前prepare失败整个事务零CS；第2段半word停止只计完整可证word；TX DMA TC早于busy清除不得terminal；24bit容器3B和64bit mask验证；EXACT不匹配零启动，CEILING实际值可查；restore失败所有target拒新I/O。

### D.5 确定验收（交付后执行；本轮未执行）

- **A 接纳/输出**：逐一调用D.3每入口的合法输入与不合法ABI/范围/权限；正常返回对应快照/操作结果，不合法输入不改查询out、不启动硬件；Submit拒绝out为空、零callback。填满各pool后再调用，核对NoMemory/Busy及全部原记录不变。
- **B 正常/失败进度**：D.4正常序列逐步注入报告；在每个硬件/父步骤之前拒绝、步骤中失败、步骤后失败，分别核对已确认前缀、未知范围和未触及尾部；TX成功必须满足本family线路/持久边界。RX用尾部哨兵检查仅有效区可见。
- **C 竞争/关闭**：在接纳前、排队、start、最终IRQ、copyback、callback运行中分别注入Cancel、deadline、Close、移除；接纳后仅一个terminal/每receipt一次，拒绝零callback。故意保持callback/lease/父请求不drain使Close超时，确认backing/context未释放；解除阻塞后重复Close成功。
- **D 配置/查询/注册**：两owner竞争、配置与Submit/Close并发、实际配置观察失配、恢复失败；失败不发布假Ready/新epoch，读接口仍返回最后合法或明确Unavailable快照。重复注册/错family/缺op拒绝；控制guard留到真实静止。
- **E 下层契约与资源**：为D.3每个backend op/report分别验证正常、立即拒绝、重复报告/旧marker、无静止证据四路径；固定DMA下用不可达buffer、bounce耗尽、channel忙验证明确失败/等待且零PIO fallback。ISR入口不分配、不回调，可靠完成槽满时不丢已接纳终态。

SPI parent backend SDK验收另核旧child token、descriptor复用、controller冒充target和并发改代均不交付Session；新事务在无关child状态发布后可沿同一父Session使用当前兼容epoch，预检至admit改代在接纳前拒绝且零CS，Request代与plan/report/mapping代一致，已接纳的start只由engine执行。这些是实施后检查，当前不表示通过。


## 9. 动态SPI target的唯一CS连接记录

本节补齐CreateSpiTarget到实际CS执行的持久连接；mode/word-bits/bit-order/frequency/setup/hold/inactive仍由既有`os_spi_config` default唯一拥有，不在connection重复。公开配置声明拟放`include/nuttx/typed/spi.h`，backend计划仍在`include/nuttx/typed/backend/spi.h`。本节与Host/Loader投影同源，不增加运行时选择CS的应用API。

```c
typedef struct {
  os_abi_header abi;
  os_device_id controller_device_id;
  uint32_t chip_select_id;
  uint32_t reserved;
} os_spi_target_connection;
```

C与canonical布局均24B/align8：abi offset0、controller_device_id offset8/u64、chip_select_id offset16/u32、reserved offset20/u32。schema1.0，abi_size=24，reserved=0。专业binding为SPI family2、local_id=1、binding_id=`0x10000201`、PRIMARY role、option_kind=DEVICE_DEFAULT。它与基础SPI配置及TRANSPORT_POLICY附件通过不同binding_id区分，复用现有device_defaults/option block，不增加root表。每个动态target恰好一条connection；controller_device_id必须等于同一规范图中该target的controller父身份，不能截断为descriptor或用路径推导。chip_select_id必须非零，是BSP catalog的稳定选择号，不是原始硬件槽号或GPIO pin编号。

### 9.0 Primary身份与配置附件

| 用途 | family/role | binding / SourceKey | 完整归属 |
|---|---|---|---|
| controller primary | 2/PRIMARY1 | 65538 (0x10002) | controller DeviceId；不是SpiTarget |
| target primary | 2/PRIMARY1 | 0x10000201 (268435969) | target DeviceId，parent必须controller primary65538 |
| target config附件 / SPI接口profile | 2/PRIMARY1 | 65538 / S:1292 | `(target DeviceId,1,65538)`；48B SPI config |
| target connection附件 | 2/PRIMARY1 | 0x10000201 / S:1298 | `(target DeviceId,1,0x10000201)`；24B controller/CS连接 |
| target transport附件 | 2/PRIMARY1 | 0x100002ff / S:2000 | `(target DeviceId,1,0x100002ff)`；40B fixture策略 |

同一binding值在primary identity和default attachment两个位置使用，不代表两个record是同一用途。target connection不能因其数字等于primary binding而删除；config不能因主binding不同而转写成connection类型。compiled binding catalog必须分别登记controller与target的完整family/role/HostConnectionRole、source要求及parent，不在selector中兜底。

ROM template target key精确为 `(OS_MODULE_SPI=11, primary_binding_id=0x10000201, primary_family_id=2, primary_role=1)`；其SPI interface row `(family=2,binding=0x10000201,role=1)`，profile四字段为 `(65538,1,0,1292)`；adapter tuple `(module11,binding0x10000201)`。controller key `(11,65538,2,1)` 的模板count=0：本轮没有另行登记SPI-controller应用接口literal，不能把target SPI接口暴露在controller上。controller保持family2/PRIMARY身份与内部backend/parent职责。其canonical path如fixture的/dev/spi0仍公开于共同namespace，GenericOpen取得只提供公共身份/Close/Release管理的BasicUnknown，不安装target profile、不启动target事务；零接口不等于不可Open。QuerySPI与typed SPI Open因无SPI target接口返回TypeMismatch。[core02 §9.1](../core/02-device-namespace.md)明确内部controller允许零接口切片；staticIndex行仍存在，first取受控合法位置、count0、不占entry，不由接口计数反推backend不存在。该规则不放宽target必需非空SPI接口的约束。

W25 primary `(module MTD21,family12,binding0x10000c01,PRIMARY1)` 的parent token精确要求 `(family2,binding0x10000201,PRIMARY1)`，父target再追controller65538。NorBlock parent仍是W25 MTD。Host `CreateSpiTarget`返回此真实target身份；P2/容量selector/compiled template均读取同一catalog，controller65538不能匹配target selector。

### 9.1 BSP具名选择到固定能力事实

BSP单源能力中每条`SpiChipSelectRef`拥有StableName、所属controller引用和稳定chip_select_id；同一controller内id唯一、跨包版本保留，删除的号不复用于另一根线。Host内部constructor防止任意造引用，用户仅选择BSP具名成员。输入catalog与目标固件中的compiled catalog必须同版本/相同条目；Build将controller引用经identityMap归一为完整DeviceId，将该选择号写connection。target稳定名/id可动态创建，CS物理能力必须已由BSP导出，不需BSP预声明target。

跨程序集测试Board Host只预生成不可变`GeneratedSpiChipSelectMember(ModuleTarget,ModuleVersion,StableName,ControllerStableName)`具名描述值，不直接构造有authority的`SpiChipSelectRef`。SDK公开`ConfigContext.SelectSpiChipSelect(IDeviceRef<SpiController> controller,GeneratedSpiChipSelectMember member)`：核该member与P0已pin Board/只读CS catalog逐项相等、controller属于当前context且与row完整身份相符、selector非零且未占用，随后在SDK内调用原`SpiChipSelectRef` internal constructor。`CreateSpiTarget`和`CanonicalImageWriter.ChipSelectId`均再核此ref的authority/stableName及相同controller/selector；错误context/controller、未选成员或重复占用在图变更前拒。公开descriptor的精确SDK record与方法签名只在[Host §9](../tooling/01-host-platform-config-compiler.md)定义，本页仍不公开数字CS或ST private pinmap。

compiled catalog每项固定保存以下typed事实；它是既有BSP能力manifest的一部分，并同源生成目标C私有常量表，不是另一个可由DT任意修改的资源图：

| 字段 | 类型/编码 | 约束 |
|---|---|---|
| controller引用 | 完整os_device_id投影 | 表归属于此controller；源使用稳定具名引用，MCU从同代identityMap得到ID |
| chip_select_id | uint32，1..UINT32_MAX | controller内稳定唯一 |
| kind | uint32，HARDWARE=1、GPIO=2 | 未定义值拒绝 |
| hardware_slot | uint32 | HARDWARE时为真实native槽（允许0）；GPIO时0 |
| pin_provider_resource_id | os_resource_id/u32 | GPIO时非零、引用已声明pin provider资源；HARDWARE时0 |
| pin_id | uint32 | GPIO时是该provider能力内pin选择（允许0）；HARDWARE时0 |
| active_level | uint32，0低有效、1高有效 | 对应真实选择能力，inactive为1-active_level |
| required-resource refs | 既有typed资源引用列表 | clock/pin/mux等完整闭包沿现有ResourceRefs投影，不复制其布局 |

下一PC批的单测试Board SPI1/PA4低有效GPIO CS在原BSP `spiChipSelects[]` 输入中声明，复用上述同一compiled CS catalog，不给候选图第二份片选权威。Core schema仅新增Host选中能力用的芯片中立`SourceKey(0,2130)`，九个u32字段按FieldId 1..9依次为`chip_select_id,kind,pin_provider_resource_id,pin_id,active_level,mode_mask,word_bits,execution_mask,max_rate_hz`；GPIO kind=2、低有效=0、PIO为execution_mask bit0。它记录selector、provider内opaque pin选择与可执行能力，**不是**connection1298、config1292或可加载wire default，不容纳寄存器基址、ST AF/pinmap编码。该测试Board的`schema/target-instances.json.spiChipSelects[]`逐字段用`SourceFieldKey(SourceKey(0,2130),FieldId)`的`nativeScalarRef`引用同一`native/include/pc_w25_demo_spi1_facts.h`；该私有头从已pin H723 SoC native头取SPI1/PA4–PA7事实并以目标C`_Static_assert`核端口/脚号/AF。原TargetAbi小probe编译包含此头并保存include depfile/provenance，P0只核其生成的中立scalar、已选controller/provider/resource及唯一CS/Mode0/8bit/MSB/PIO/1MHz能力。`PackageFactsReader.ReadBase`与`ConfigTargetBuilder`从已pin row构造只读CS事实/catalog，**不**构造`SpiChipSelectRef`；该ref只由当前`ConfigContext.SelectSpiChipSelect`核具名member与catalog后在SDK内创建。`BindingCatalogEmitter`由该row导出目标私有C CS常量及selector lookup；`CanonicalImageWriter.ChipSelectId`只把同代具名引用归一为非零selector，C/DTB connection与compiled C逐项对拍。Board私有SPI1地址/GPIO编码不进入中立SDK，TargetAbi/probe通过只证明该测试声明可编译，不证明adapter已链接、ICS PCB接线或真实CS执行。

pin_provider_resource_id和pin_id仍不包含寄存器地址；native GPIO执行映射归BSP/SoC-private adapter。条目必须证明lower能够在事务需要的上下文执行该GPIO电平与时序；首版仅声明这种直接可控CS。经I2C/SPI扩展器且不能满足此执行模型的CS不导出为合法选择，能力不足Unsupported，不能持同一SPI总线再递归提交扩展器事务。native硬件CS不支持跨segments保持、极性或toggle最小时序时也必须预检拒绝，不改变既有CS语义。

实现接点只扩`tools/ModuleSdk/targetabi/produce.py:selected_input_groups`识别已登记`spiChipSelects[]`的九个`nativeScalarRef`与该Board inventory `CONSTANT` probe rows，目标编译器仍是原TargetAbi producer；`TargetAbiCatalogReader.Read`核同代header/include依赖、编译器/config/linker与值，`ReadRecordArrays`现有FMC白名单不因本CS scalar输入扩大。缺测试Board同版private header、Kconfig/`.config`、config header、linker MEMORY或已选provider事实须在P0拒绝，不以失败负例冒充可STAGED正例。

本PC demo的SPI1 controller/PA4 GPIO-CS target只在**同一个**`abi.schema.json.claimRoles[]`新增下列三row，原`TargetCatalogGenerator`生成`GeneratedClaimRoleCatalog`；三row均为schema1.0、`claimUse=RUN`、`constraintSource=FRAME_TARGET`、`phase=PROVIDER_ACTIVE`。`wireRole`只在各自binding内唯一，不是全局角色或新resource kind。

| compiled binding / owner | roleToken / wireRole | resource kind | 本demo selected claimLimits与真实资源 |
|---|---|---|---|
| `65538` SPI controller | `SPI_CONTROLLER_CLOCK` / 1 | `OS_RESOURCE_CLOCK=1` | 恰一条`minCount=1,maxCount=1`；controller活跃期持同一已选输出的clock RUN lease，合法别的consumer按原clock provider相容/引用计数共享，不按target数重复claim。 |
| `65538` SPI controller | `SPI_CONTROLLER_ACTIVE_PINS` / 2 | `OS_RESOURCE_PIN_STATE=4` | 恰一条`minCount=1,maxCount=1`；一份PIN pair的ACTIVE仅含PA5 SCK/PA6 MISO/PA7 MOSI，`shared_identical=0`，不与不相容pin owner共享；controller停用且target/事务drain后归还。 |
| `0x10000201` SPI target | `SPI_TARGET_CS` / 1 | `OS_RESOURCE_PIN_STATE=4` | 每个动态GPIO-CS target恰一条`minCount=1,maxCount=1`；**另一**PIN pair的ACTIVE仅含PA4 CS，`output_initial=inactive=1`、`shared_identical=0`；target及其parent/child/在途事务安全drain后归还。 |

controller两条ref及其两项limits由测试Board唯一`target-instances.json.instances[demo/spi1]`声明，按`GeneratedClaimRoleCatalog.ForBinding(65538)`严格核全集、kind与count；`resource_id/parameter`继续走既有`os_platform_resource_ref`的`SourceFieldKey(SourceKey(0,1216),3/5)`，FRAME_TARGET singleton index0指向该Board `resources[]`中真实编入的clock/PIN_STATE provider。PIN options仍只用binding4的`SourceKey(0,2004)`ACTIVE pair，不增pin schema/manager。controller bus pins和target CS须是**两个不同resource ID、互不重叠pad**，即使同一pin provider也不得把同一PIN pair独占两次；target不向controller clock或BUS再取第二份claim，W25 child只依赖父target完整身份，不重复claim这些SPI资源。CS电平仅由所选provider/CS catalog执行，W25包不直接驱GPIO。

同一controller/CS选择只能对应一个现役target实例；多路径访问同器件用alias而非再建target。硬件槽冲突按controller+slot检查，GPIO冲突按provider+pin及现有资源排他规则检查，因此两个不同选择号不能绕过同一物理线冲突。纯catalog事实引用已声明资源；Host/Load不能凭一条connection创建任意GPIO资源。

### 9.2 Build、Load和backend执行路径

```text
CreateSpiTarget:
 校验platform/controller/具名CS引用同源 → 按controller+CS号查BSP catalog
 → 校验协议配置和CS能力、资源冲突、预算
 → 原子加入target、父连接、connection附件、既有SPI config与ResourceRefs
 → 失败撤全部候选变更；用户未填写任何数字CS/DeviceId。
Build/Load（C与DTB共用validator）:
 验证24B ABI/保留字/唯一binding → 完整controller引用及typed parent一致
 → compiled catalog查同controller+非零CS号 → 能力和资源闭包逐项核对
 → 在候选snapshot的SPI target记录保存owned connection副本及catalog引用
 → 激活取得controller及required-resource leases；GPIO用既有pin ACTIVE设置的output_initial=1-active_level建立inactive，硬件CS由controller初始化保持inactive
 → 观察/配置成功才发布target Ready；无匹配选择不注册可用target。
Submit/Prepare:
 取得target同epoch连接及controller → 全buffer prepare、取得bus及pin lease
 → plan.target保持目标descriptor；plan.chip_select_id复制connection选择号
 → prepare_config/configure只解决line/clock，不拉动CS
 → start用本controller compiled表解析plan.chip_select_id
 → 按kind选native slot或SoC-private GPIO执行assert/hold/toggle/deassert
 → cs_released+hardware_quiesced才归还bus/pin与buffer。
```

本demo target由`CreateSpiTarget`动态加入，不在Board `instances[]`伪造固定target。唯一已选`spiChipSelects[demo/spi1/cs-pa4]` row同时给出controller稳定身份与CS PIN_STATE resource ref；`CreateSpiTarget`据此派生该target effective `DeviceCapabilities.RequiredResources`的一条`SPI_TARGET_CS` role1，动态`claimLimits`也只从这一ref派生并按同一`GeneratedClaimRoleCatalog.ForBinding(0x10000201)`核kind/provider/resource/count1，不让应用填wireRole或另手写限制表。`ConfigContext.AddDevice`把RequiredResources克隆为`DeviceDescription.ResourceRefs`，原`CanonicalGraphNormalizer`从设备唯一收集并按完整target DeviceId/slice归一；canonical C、DTB与source-map只消费此同一图。`BindingCatalogEmitter`仅从该CS row产selector/私有C catalog，**不**再输出另一份resource refs。P0先核clock与两份不同PIN pair/provider、PA4不交PA5–PA7、CS唯一和可编译TargetAbi事实；P2核资源kind/id、controller-parent、CS排他及当前target有效facts。缺clock、bus pins、CS pin、错role/kind、同pad双占、第二target复用CS或target重复claim controller clock均在Stage前拒且旧CURRENT不变。

上述`PROVIDER_ACTIVE`是已选配置及预期寿命合同；本批Host Stage只证明声明/claim编码与同源C/DTB投影，不证明实际MCU provider lease取得、释放、故障保留或SPI1/PA4板级电平执行。运行闭包仍由既有resource owner和后续固件/板证据验收，不因Stage `STAGED`就报告硬件Ready。

backend_plan原`expected_frequency_hz`后的reserved字段正式改为`chip_select_id`，字段大小/顺序不增加；0不合法，不能继续当保留0填充。没有新增backend op。controller backend.context保留自己编译能力表及controller身份；lower只查这份表，不需从动态target descriptor猜槽或新建target身份映射。framework在start前验证plan.target、连接controller、CS号、lease和report_epoch一致；lower再检查CS号在自己表内。prepare_config/configure已有target参数用于配置关联，但不承担CS连接解码。此变更要同步生成header/plan构造/adapter/schema样例，验收中逐字段检查；本轮不生成或实现。

加载缺连接、0号或保留字非法为InvalidArgument；controller身份不存在或该controller的CS号不存在为NotFound；typed parent/family不符为TypeMismatch；声明选择但目标编译执行能力不支持为Unsupported；资源引用不存在为NotFound；GPIO/硬件槽排他冲突或pin ACTIVE初值不等于inactive为ConfigConflict。Host映射到既有REFERENCE/类型/能力/冲突诊断。全部在任何assert/SCK前失败，不存在“默认CS0”。预声明target的连接可来自其compiled模板，但Normalize仍物化同一record再核验；不能让静态目标和动态目标走不同解析规则。

平台切换修改连接时闭包包含原/新controller及CS资源和全部子MTD/block消费者；按既有freeze/flush/quiesce先使旧CS inactive，再准备新连接并统一epoch发布。任一步失败保留旧/故障连接及其资源，不能把尚在执行的plan按新CS号解释。旧Request持旧snapshot/capability引用直到静止；新连接不重标旧plan。

### 9.3 实施覆盖与确定验收

- Host同一脚本选择CS0与另一合法具名GPIO CS：C/DTB解析得到各自完全一致的24B record；controller_device_id使用完整identityMap映射，mode等只留既有config。
- 两个动态target选择同一CS（含不同选择号映射同一GPIO）应拒绝，候选图无半节点；alias访问既有target合法。
- 缺connection、0号、其它controller的号、保留字段非零、父controller不符、缺pin资源、未编译GPIO执行能力分别拒绝且零CS/SCK。
- fake lower收到动态target descriptor与准确chip_select_id，按其compiled表验证硬件CS0和GPIO active-high/low；绝不以descriptor、路径、创建次序选择CS。
- SPI整事务跨段保持、toggle、cancel/CS释放在两种CS kind下具有同样外部语义；GPIO保持失败不报告cs_released，不释放pin lease或启动下一target。
- 更换连接与在途transfer、Close、子MTD WIP交错，旧plan不跳线，新连接仅完整闭包安全结束及epoch提交后生效；回滚失败保Unavailable和真实资源引用。


## 通用上层与OS消费者交付边界

本family在被应用选中时，其改造同时遵守[迁移契约](../implementation/03-driver-consumer-migration.md)及[参考索引](../implementation/04-migration-inventory.md)，闭合所选器件、协议中间层和OS/app消费者；不能只改控制器签名。模块owner复用原算法并迁typed接口/生命周期，Host/native同步交付；未选历史包不要求批量迁移。公共API仍唯一由本页定义。
