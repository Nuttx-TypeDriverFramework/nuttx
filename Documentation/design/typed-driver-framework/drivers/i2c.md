# I²C 主机事务详细设计

Contract version：1.0。状态：产品设计候选，尚未批准实施。

目标头文件 `<nuttx/typed/i2c.h>`。本模块是I²C master，不将slave模式伪装为master事件；slave在可选扩展中单独冻结C接口后才能声明支持。文件/socket FD保留，I²C硬件无FD入口。

## Host具名endpoint到本专业的映射

公共Host签名及resource选择唯一归[Host §2/§4/§9.2](../tooling/01-host-platform-config-compiler.md)，本页只拥有专业输入/运行算法/能力与生命周期，不复制公共C#类型或root登记表。以下是全资源覆盖边界，不表示全部芯片/器件已支持；实际instance没有的资源不虚构：

Named mounted target/connector + typed package, existing I2cConfig/OpenOptions.

C/R/P/S/I/D/M+B address/straps/parent and optional part reset/IRQ.

Seven/ten-bit/address/rate/mode checks; clock stretching/timing capability; no hardware parent guessed by string.

Board只编写实际PCB/部件/source/线路与允许profile，产品Enable只记录该专业的合法业务选项，enabled集合才展开并合并完整共享闭包。配置字段分immutable fact、Board/package选择、product/runtime专业选项；变更phase由原owner规定。已批准ROOT/NESTED/NONE/runtime-only分类仍以[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)及本页默认recipe为准，不因Host endpoint存在创造新root或假adapter。Load纯验证；activation按实际reset/power/clock/pins/IRQ/DMA顺序prepare/apply/Observe，IRQ仅backend准备好后unmask。运行/重配/stop仍遵本页及core的实际quiesce、失败保留与反序释放，不允许HAL_OK代替Ready。

## 默认profile与GenericOpen初始化

分类与canonical投影见[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)，本页拥有专业验证及初始化recipe。本接口 profile按该唯一分类投影，不从当前schema遗漏推断支持范围。

先核默认1160与既有typed target地址/parent，再首次装bus默认；Session绑定已声明地址，不运行消息。flags映射同SPI，typed Open的合法flags来自调用者；不把0冒充专业非owner合法值。没有queue open参数，调度配额来自已生成I2C profile。

安装配置与执行运行操作分开；Query不重复初始化。全部必需默认/连接/transport/资源和配额须发布前验证完毕，不能以全零options试开，或在缺容量时静默补值。

本owner的私有纯validator精确为 `os_result os_i2c_validate_default_config(const os_i2c_config *source, uint32_t source_bytes)`，版本1.0，验证ABI、字段、递归引用及专业静态限制，禁止调用Configure或启动硬件；native离散可实现性仍由既有prepare/describe核实际能力。source/view同名专业类型，私有default_index selector。

## 1. 层级与依赖

依赖[公共ABI](../core/01-c-api-contract.md)、核心请求/事件生命周期、设备树资源、memory/report和buffer服务。Session绑定目标地址实例，共享bus；目标最大速度和地址来自DT。应用不用HAL/DMA控制接口；框架按平台配置的target固定模式执行每个事务，BSP报告可达性/真实完成/停止。

## 2. 固定类型及字段

```c
typedef struct os_i2c_session os_i2c_session;
typedef struct {
  os_abi_header abi;
  uint32_t flags, reserved;
} os_i2c_open_options;
typedef struct {
  os_abi_header abi;
  uint32_t frequency_hz, clock_stretch_timeout_us;
  uint32_t reserved0, reserved1;
} os_i2c_config;
typedef struct {
  os_abi_header abi;
  uint32_t flags, frequency_max_hz, max_messages, max_bytes_per_message;
  uint32_t max_requests, reserved;
} os_i2c_capabilities;
typedef struct {
  os_abi_header abi;
  const uint8_t *tx;
  uint8_t *rx;
  uint32_t length, flags;
} os_i2c_message;
typedef struct {
  os_abi_header abi;
  const os_i2c_message *messages;
  uint32_t message_count;
  uint16_t address;
  uint8_t address_bits, reserved;
} os_i2c_transaction;
typedef struct {
  os_completion_header completion;
  uint32_t completed_messages, active_message;
  uint32_t active_tx_acked_bytes, active_rx_valid_bytes;
  uint32_t tx_progress_valid, rx_progress_valid;
  uint64_t stop_complete_ns;
} os_i2c_progress;
typedef struct {
  os_abi_header abi;
  uint32_t state, configured_frequency_hz;
  uint64_t config_epoch;
} os_i2c_state;
typedef struct {
  os_abi_header abi;
  uint32_t kind, reserved;
  os_result result;
  uint32_t result_reserved;
  os_i2c_state state;
} os_i2c_event;
typedef void (*os_i2c_completion)(void *context, os_request_id request_id,
                                 const os_i2c_progress *result);
typedef void (*os_i2c_callback)(void *context, const os_i2c_event *event);
```

open.flags取公共OS_OPEN_CONFIG_OWNER/SHARED，owner独占bus共享配置权限，不能因打开一个target无声改其它target的bus。Configure只在bus队列/在途为空时成功；非ownerPermissionDenied。frequency_hz>0且不超过所有启用target与controller上限，实际离散速度≤请求，GetState给实际值。clock_stretch_timeout_us>0，硬件无法实现其上限时Unsupported，不将0当无限等待；operation截止仍独立生效。

cap.flags TEN_BIT=0x01/REPEATED_START=0x02/BUS_RECOVERY=0x04/ADDRESS_PROBE=0x08（前缀OS_I2C_CAP_）。address_bits仅7/10；7bit为0x08..0x77，保留地址首版Unsupported，10bit为0..0x3ff且需能力；每transaction地址必须等于Session绑定地址（否则InvalidArgument），不支持任意转地址绕过DT target。message.flags READ=0x01/STOP_AFTER=0x02，READ只用rx，WRITE只用tx，另一个指针必须null；length>0，≤max，禁止任意0长度当地址probe。最后message必须STOP_AFTER，非最后无STOP_AFTER时下一message repeated START（必须有能力）；有STOP则先STOP并按规格等待bus-free后新START。整组message保留总线lease，其他OS请求不插入。外部multi-master仲裁不受OS lease保证。

描述符在Submit接纳前复制到有界槽，payload按公共options.buffer_policy借用；CopyTX仅纯write事务支持，带read返回Unsupported，不能暗中将RX复制模式当早归还。priority/deadline公共定义。所有buffer与route预检和预约先完成，再发START；任意准备失败无总线动作。address ACK、TX ACK、RX有效量分别报告；active_tx_acked_bytes是已经得到ACK的数据字节，不含地址字节；RX只有完成cache/copyback后才算有效。completed_messages为完整前缀；active_message为首个未完成，全部完成UINT32_MAX；相应valid 0/1，无硬件精度则0且计数0。成功需全部message、最终STOP实际完成、本控制器静止及buffer结算；不证明外设完成其内部写周期，EEPROM轮询由目标驱动完成。

state READY=0/BUSY=1/STUCK=2/REMOVED=3（OS_I2C_STATE_）；event kind STATE=1/ERROR=2/REMOVED=3，mask=`1u<<(kind-1)`；事件不传RX字节，master RX是transaction结果。domain detail NONE=0/ADDRESS_NACK=1/DATA_NACK=2/ARBITRATION_LOST=3/BUS_ERROR=4/STRETCH_TIMEOUT=5/BUS_STUCK=6/PROGRESS_UNKNOWN=7（OS_I2C_DETAIL_）。NACK地址和数据必须分开，有硬件精度才报告；数据NACK处字节不记ACK。仲裁丢失不得对别的master强发STOP或clock recovery。

## 3. 全部公开API

```c
os_result os_i2c_open(const char *path, const os_i2c_open_options *options, os_i2c_session **out);
os_result os_i2c_get_capabilities(os_i2c_session *i2c, os_i2c_capabilities *out);
os_result os_i2c_configure(os_i2c_session *owner, const os_i2c_config *config);
os_result os_i2c_get_state(os_i2c_session *i2c, os_i2c_state *out);
os_result os_i2c_transfer(os_i2c_session *i2c, const os_i2c_transaction *transaction, os_deadline deadline, os_i2c_progress *out);
os_result os_i2c_submit(os_i2c_session *i2c, const os_i2c_transaction *transaction, const os_submit_options *options, os_i2c_completion completion, void *context, os_request **out);
os_result os_i2c_request_get_result(os_request *request, os_i2c_progress *out);
os_result os_i2c_subscribe(os_i2c_session *i2c, uint32_t mask, os_i2c_callback callback, void *context, os_subscription **out);
os_result os_i2c_recover_bus(os_i2c_session *owner, os_deadline deadline);
os_result os_i2c_probe_address(os_i2c_session *i2c, os_deadline deadline);
os_result os_i2c_close(os_i2c_session *i2c, os_deadline deadline);
os_result os_i2c_release(os_i2c_session *i2c);
```

所有path/结构/out必需，Subscribe callback非null，Submit completion可null，context仅有callback时保留；out结构调用者初始化ABI。查询失败/Pending/Wait超时out不变。同步Transfer返回专业terminal且out.completion.result一致；typed query的OS_OK只表示获得结果，校验family_operation高16bit为I2C domain、低16bit TRANSFER=1。Submit OK只接纳，拒绝无token/零callback。Probe仅Session地址，专用零数据地址事务，ADDRESS_PROBE能力必需，不能让message length0改变核心语义；地址NACK返回IO_ERROR/ADDRESS_NACK。

RecoverBus在bus gate下仅owner、queue为空且无inflight时接纳，否则Busy无脉冲；原子关闭新Submit/启动gate并取得独占bus及pin/clock/reset lease，直到恢复终态才重新开放；已确认本控制器不在multi-master活动段，真实释放SDA/SCL并验证bus-free，Unsupported平台不得空成功。recover可能采用最多9个SCL脉冲与STOP，具体由binding/backend声明；禁止对尚在外部传输的bus操作。普通失败不自动反复reset全部target、不自动重试write；如产品需要重试由目标业务明确决定，避免重复写副作用。

## 4. 请求与关闭契约

```mermaid
stateDiagram-v2
  Prepared --> Queued: 全buffer预检
  Queued --> Addressing: 获bus lease
  Addressing --> Transferring: ACK
  Transferring --> Stopping: 最后STOP 或异常或取消
  Stopping --> Terminal: 本控制器静止与copyback
```

Cancel使用公共Request，不等于停止；仲裁丢失后只停止本DMA/IRQ，不等待别的master永久idle才归还本buffer。同步deadline触发停止并可能超过期限直到本硬件不访问buffer；Wait deadline仅限等待。部分RX只拷确知有效前缀，未写区哨兵保持。可靠completion在接纳时预留，每接收者一次；状态事件允许合并，不取代terminal。dispatcher可Query/非阻塞Submit，禁止Transfer、Recover、Probe、Wait及阻塞Close。callback payload只在回调期可用，context到成功WaitCallbacks/SubscriptionClose/SessionClose保活。

Close阻止新request、终结队列与在途、等待回调退出，Timeout保持Closing，RepeatClose续屏障。Session方法os_i2c_release仅归还一个Owned管理引用，规则唯一引用[core02管理引用契约](../core/02-device-namespace.md)：非最后一个管理引用可在Open/Closing归还；只有最后一个管理引用在未成功Close时返回Busy，成功Close后才能归还。Unknown、InterfaceRef及typed view共同计数，由核心同一引用锁原子检查；Request/Subscription/lease内部保活引用不计管理者，不能借它们弃最后Close责任；Release不隐式Close。Closed后保留terminal Request结果至公共Release；设备移除不复活Session。普通退订仅公共os_subscription_close/release。

## 5. 设备树、预算与必选可选能力

DT controller含bus频率期望、stretch上限、clock/reset/pin/IRQ/DMA/上拉电气约束、recovery能力；target包含7/10bit地址与最大速度。外部上拉不是软件可自动满足的条件。RAM上界=`Q*(request+Mmax*message_desc+progress+receipts)+bounce_payload`，pure-write CopyTX额外计请求自有源副本。耗时下界约 `9*(地址字节+数据字节)/f_actual+START/STOP+stretch`，deadline不能由字节数保证无外部stretch。同target短寄存器握手与长块均执行其已配置DEFAULT模式，不按长度逐operation选择；DMA channel忙仍按接纳/期限规则等待或失败，不能切PIO/IRQ。

必选7bit master、combined message、同步/Submit、可靠完成、进度与关闭；10bit/recovery/probe可选。没有重复START能力时compound不降级为STOP+START。slave接口首版不声明能力，无未定义回调支路。

## 6. 实施验收

需实施：寄存器write+repeated-start read逻辑分析；STOP分界和队列原子性；7/10bit地址；地址/data NACK差异；仲裁丢失不发非法STOP；stretch timeout与恢复owner；TX重复副作用不自动retry；第三message失败部分RX哨兵；TCM/bounce/direct路线；接纳后cancel/close/remove每completion一次；dispatcher拒绝阻塞；Close/Wait超时context/buffer flags真实。当前未执行测试，首板需外部target与总线分析仪。


事件result在ERROR tag包含公共失败code/本domain detail，其它tag为OS_OK；result_reserved为0。所有专业固定编码常量以前文所列OS_I2C_前缀的大写形式生成，同名字段表只有本模块单一权威。



常量全名：message.flags为OS_I2C_MESSAGE_READ=0x01、OS_I2C_MESSAGE_STOP_AFTER=0x02；event为OS_I2C_EVENT_STATE=1/ERROR=2/REMOVED=3。Open非owner使用OS_OPEN_SHARED，owner可同时SHARED，同bus所有target只有一个配置owner；duplicate owner为Busy，与core实例配置lease一致。COPY_TX成功接纳后全部TX源可立即归还，BORROW到terminal。

## 7. typed backend 与实施落点

公开header `include/nuttx/typed/i2c.h`，lower `include/nuttx/typed/backend/i2c.h`，framework `drivers/typed/i2c/`，arch/board实现lower。注册身份和基本规则引用[core03](../core/03-bsp-porting.md)，mapping_info只引用[platform01](../platform/01-memory-master-dma.md)。

```c
typedef struct {
  const uint8_t *pio_tx;
  uint8_t *pio_rx;
  os_dma_mapping_info dma;
  os_resource_id dma_channel;
  uint32_t length, flags, execution;
} os_i2c_backend_message;
typedef struct {
  os_abi_header abi;
  os_request_id marker;
  os_epoch report_epoch;
  os_descriptor_id target;
  uint32_t message_count;
  uint16_t address;
  uint8_t address_bits, reserved;
  uint32_t reserved1;
  os_i2c_config config;
  const os_i2c_backend_message *messages;
} os_i2c_backend_plan;
typedef struct {
  os_abi_header abi;
  os_request_id marker;
  os_result status;
  uint32_t hardware_quiesced, stop_observed;
  uint32_t completed_messages, active_message;
  uint32_t active_tx_acked_bytes, active_rx_valid_bytes;
  uint32_t tx_progress_valid, rx_progress_valid;
  uint64_t stop_complete_ns;
} os_i2c_backend_progress;
typedef struct {
  os_abi_header abi;
  os_result (*describe)(void *context, os_i2c_capabilities *out);
  os_result (*configure)(void *context, const os_i2c_config *desired, os_i2c_config *actual);
  os_result (*start)(void *context, const os_i2c_backend_plan *plan);
  os_result (*request_stop)(void *context, os_request_id marker);
  os_result (*query_progress)(void *context, os_request_id marker, os_i2c_backend_progress *out);
  os_result (*recover_bus)(void *context, os_deadline deadline, os_i2c_state *actual);
  os_result (*probe_address)(void *context, uint16_t address, uint8_t address_bits, os_deadline deadline);
  os_result (*shutdown)(void *context);
} os_i2c_backend_ops;
os_result os_i2c_backend_register(os_descriptor_id controller, const os_i2c_backend_ops *ops, void *context);
os_result os_i2c_backend_report_progress(os_descriptor_id controller, const os_i2c_backend_progress *progress);
```

execution为PIO=0/IRQ=1/DMA=2（OS_I2C_EXEC_）；PIO/IRQ仅对应CPU pointer有效，DMA用已映射bus_address+已取得dma_channel，另一方向pointerNULL；非DMA的mapping/channel清零。length为byte，flags/address遵循公开message，config为actual设置。全部messages/plan在静止前稳定，framework先prepare全部buffer再gate下取得bus，不在START后等待池。lower不能插入STOP或擅改repeatedSTART。

progress为硬件ACK/已写RX进度，框架cache/copyback后才发布用户有效范围。hardware_quiesced仅本控制器DMA/IRQ/descriptors不再访问；成功还要求最后stop_observed=1。ARBITRATION_LOST可stop_observed=0且hardware_quiesced=1，不能替别master强STOP。query/report多次进入预留Request槽，marker唯一绑定bus在途事务，核心terminal一次；立即非OK start必须无START/访问，否则接纳后report失败和静止。已Public接纳的start拒绝仍产生失败completion；Public拒绝零callback。request_stop只意图，HAL Abort不能替静止证据。

recover_bus/probe为独占bus gate内线程同步调用，不给dispatcher/IRQ调用；框架先证明queue/inflight为空并阻新Submit，probe也按相同gate避免与事务交错。恢复仅确认外部master不活动且board允许时进行，无法证明则Busy/Unsupported；actual结果必须来自观察，恢复失败不假设READY。可选能力未声明时两指针可NULL；其它ops必需。注册启动前、ops/context永久、重复ConfigConflict运行替换Busy，report可IRQ且不调用应用；shutdown在完全静止后。DMA/cache/callback单一owner仍是framework。



Backend注册descriptor须存在并匹配family/binding，0无效；registry绑定compiled ops/context，不能由DT指定函数地址。框架在configure/start前取得该descriptor声明的clock/reset/pin/IRQ/DMA等lease并准备buffer，backend.context只保留厂商控制器私有状态及既有硬件基址，不成为新的资源owner。第一个configure负责已供资源控制器的必要硬件初始化，最后shutdown仅停自己控制器，公共provider协调clock/reset。DMA plan每个mapping.report_epoch必须等于plan.report_epoch，dma_channel为已租provider资源ID；PIO/IRQ对应channel为0。struct abi/reserved规则和结果输出仅OS_OK写out，错误详因只使用本family detail。


I2C transaction的传输方式按platform02 §6.1实例策略固定，所有message沿同mode，不因buffer/资源改方式或插入STOP；DMA bounce不改变事务边界。


## 实施算法与逐入口覆盖（详细设计交付）

本节为前述契约的实施分解；只规定拟议源码、内部对象与验收，不表示代码或验证已交付。

### D.0 源码落点与接入边界

本轮直接阅读确认现有接入位置为`drivers/i2c/i2c_writeread.c` 的两message与I2C_M_NOSTOP、`include/nuttx/i2c/i2c_master.h` 及 `arch/arm/src/stm32h7/stm32_i2c.c` 的sendstart/sendstop/transfer。拟议实现文件位于本页既定`drivers/typed/i2c/`：`i2c_session.c`（地址/配置/恢复）、`i2c_transfer.c`（message计划/总线调度）。公开/后端header沿用本页原路径；SoC-private落点为`modules/soc/st/stm32/h7/h723/native/typed/`下stm32_i2c_typed.c。board仅编译注册胶水与资源描述。未来将family加入`drivers/typed/{Kconfig,Make.defs,CMakeLists.txt}`并并入`drivers/libdrivers`；不在本轮创建这些文件。旧字符/网络/块驱动不得与typed adapter同时拥有同一控制器IRQ、DMA和reset；编译选择/实例绑定在资源注册前拒绝重复owner。可复用寄存器辅助逻辑，不能将旧阻塞方法的返回值直接当异步quiesce。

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
D-SUBMIT: 验证描述及checked范围 → 预留R/描述/receipt、必要COPY_TX源副本
          → gate内复查Open/generation并发布Submitted（唯一接纳点）
          → worker准备固定route资源与全部buffer → Prepared
          → gate内占执行槽并复查停止/epoch → 无锁backend start → InFlight。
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
| `os_i2c_open` | D-OPEN | A/D |
| `os_i2c_get_capabilities` | D-QUERY | A/D |
| `os_i2c_configure` | D-CONFIG → D.4专业空闲/配置屏障 | A/D |
| `os_i2c_get_state` | D-QUERY | A/D |
| `os_i2c_transfer` | D-SYNC → D.4专业操作 | A/B/C/E |
| `os_i2c_submit` | D-SUBMIT → D.4专业操作 | A/B/C/E |
| `os_i2c_request_get_result` | D-QUERY | A/D |
| `os_i2c_subscribe` | D-SUBSCRIBE → 专业事件路径 | A/B/C/E |
| `os_i2c_recover_bus` | D.4 RECOVER | A/B/C/E |
| `os_i2c_probe_address` | D.4 PROBE | A/B/C/E |
| `os_i2c_close` | D-CLOSE → D.4专业producer/父链屏障 | A/B/C/E |
| `os_i2c_release` | D-RELEASE | A/B/C/E |
| `os_i2c_backend_register` | D-REGISTER | A/D |
| `os_i2c_backend_report_progress` | D-FINISH ingress → D.4专业事实处理 | A/B/C/E |
| backend `ops.describe` | D-OPEN/D-REGISTER 能力快照校验 | B/D/E |
| backend `ops.configure` | D-CONFIG专业配置应用/观察 | B/D/E |
| backend `ops.start` | D-SUBMIT → D.4执行计划 | B/D/E |
| backend `ops.request_stop` | D-FINISH停止意图，不代表静止 | B/D/E |
| backend `ops.query_progress` | D-FINISH读取marker真实进度 | B/D/E |
| backend `ops.recover_bus` | D.4 RECOVER | B/D/E |
| backend `ops.probe_address` | D.4 PROBE | B/D/E |
| backend `ops.shutdown` | D-CLOSE全部专业屏障后停止自身硬件 | B/D/E |

### D.4 I2C地址、重复START和恢复流程

controller一个bus active marker及恢复gate，target保存固定7/10bit address；R有max_messages个owned descriptor、ACK/RX进度和全部buffer记录。地址字段不从消息payload猜测，不截断10bit地址。所有message准备完才占bus，START后不再申请buffer。

```text
TRANSFER: 校验地址/length/READ和STOP_AFTER组合 → prepare全部message
 → 占bus lease → 按target地址发START+地址（10bit由lower执行合法序列）
 → 对每message传输数据：TX仅ACK字节推进，RX仅已写有效byte推进
 → 若还有message且当前无STOP_AFTER：repeated START+下一个方向地址
 → 若有STOP_AFTER：发STOP并确认，再START，但不让别的本机Request穿插
 → 最后STOP确认、本控制器quiesce → 有效RX copyback → terminal。
NACK: 地址阶段记ADDRESS_NACK且该message数据进度0；数据阶段记DATA_NACK
      并保留此前已ACK量；需要且合法时STOP，不自动重发任何write。
ARBITRATION_LOST: 停本控制器DMA/IRQ → 不强发STOP → 自身quiesce即可归还buffer。
PROBE: capability+同一bus独占gate → 地址专用无数据lower probe → ACK/地址NACK
       → stop/quiesce后退出control guard；不构造length=0普通message。
RECOVER: owner、空queue/active、确认外部master不活动 → 关gate并持资源
         → lower受限SCL脉冲/STOP → 观察SDA/SCL bus-free → 恢复gate。
```

clock stretch超限记录领域失败并停止自身；recover失败保留实际bus状态，不假Ready。外部master在活动或不可确认时Busy/Unsupported且不发脉冲。消息之间已确认RX完整段保留，active前缀valid=0时不猜计数；TX ACK不代表目标业务已经持久化。Cancel/Close在repeated START之间不能让另一个本机请求偷占尚未释放bus。

附加验收：write寄存器+read应见一个repeated START而非STOP；7bit/10bit读址序列逐线核验；第二message地址NACK保留第一message进度；数据NACK不自动retry；仲裁丢失后其它master继续且本buffer可归还；Recover与Submit同时进入只能一个先过gate，未接纳恢复零脉冲。

### D.5 确定验收（交付后执行；本轮未执行）

- **A 接纳/输出**：逐一调用D.3每入口的合法输入与不合法ABI/范围/权限；正常返回对应快照/操作结果，不合法输入不改查询out、不启动硬件；Submit拒绝out为空、零callback。填满各pool后再调用，核对NoMemory/Busy及全部原记录不变。
- **B 正常/失败进度**：D.4正常序列逐步注入报告；在每个硬件/父步骤之前拒绝、步骤中失败、步骤后失败，分别核对已确认前缀、未知范围和未触及尾部；TX成功必须满足本family线路/持久边界。RX用尾部哨兵检查仅有效区可见。
- **C 竞争/关闭**：在接纳前、排队、start、最终IRQ、copyback、callback运行中分别注入Cancel、deadline、Close、移除；接纳后仅一个terminal/每receipt一次，拒绝零callback。故意保持callback/lease/父请求不drain使Close超时，确认backing/context未释放；解除阻塞后重复Close成功。
- **D 配置/查询/注册**：两owner竞争、配置与Submit/Close并发、实际配置观察失配、恢复失败；失败不发布假Ready/新epoch，读接口仍返回最后合法或明确Unavailable快照。重复注册/错family/缺op拒绝；控制guard留到真实静止。
- **E 下层契约与资源**：为D.3每个backend op/report分别验证正常、立即拒绝、重复报告/旧marker、无静止证据四路径；固定DMA下用不可达buffer、bounce耗尽、channel忙验证明确失败/等待且零PIO fallback。ISR入口不分配、不回调，可靠完成槽满时不丢已接纳终态。


## 通用上层与OS消费者交付边界

本family在被应用选中时，其改造同时遵守[迁移契约](../implementation/03-driver-consumer-migration.md)及[参考索引](../implementation/04-migration-inventory.md)，闭合所选器件、协议中间层和OS/app消费者；不能只改控制器签名。模块owner复用原算法并迁typed接口/生命周期，Host/native同步交付；未选历史包不要求批量迁移。公共API仍唯一由本页定义。
