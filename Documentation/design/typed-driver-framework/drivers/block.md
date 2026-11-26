# 块设备与分区

Contract version：1.0。状态：产品设计候选，尚未批准实施。

上层文件 FD 保留；文件系统内部以本接口访问块设备。

## Host具名endpoint到本专业的映射

公共Host签名及resource选择唯一归[Host §2/§4/§9.2](../tooling/01-host-platform-config-compiler.md)，本页只拥有专业输入/运行算法/能力与生命周期，不复制公共C#类型或root登记表。以下是全资源覆盖边界，不表示全部芯片/器件已支持；实际instance没有的资源不虚构：

Named physical/logical block or parent package, partition offset/length/read-only options.

B parent/protocol/partition; inherits physical parent C/R/P/S/I/D/M; native direct block only if actual master/path exists.

Actual geometry cannot be overwritten by requested quota; FS consumers forward without duplicate physical cache.

Board只编写实际PCB/部件/source/线路与允许profile，产品Enable只记录该专业的合法业务选项，enabled集合才展开并合并完整共享闭包。配置字段分immutable fact、Board/package选择、product/runtime专业选项；变更phase由原owner规定。已批准ROOT/NESTED/NONE/runtime-only分类仍以[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)及本页默认recipe为准，不因Host endpoint存在创造新root或假adapter。Load纯验证；activation按实际reset/power/clock/pins/IRQ/DMA顺序prepare/apply/Observe，IRQ仅backend准备好后unmask。运行/重配/stop仍遵本页及core的实际quiesce、失败保留与反序释放，不允许HAL_OK代替Ready。

## 默认profile与GenericOpen初始化

分类与canonical投影见[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)，本页拥有专业验证及初始化recipe。本接口 profile按该唯一分类投影，不从当前schema遗漏推断支持范围。

普通BLOCK NONE，Open从真实backend读取冻结geometry/限制；Nor包先验证P:1与父MTD，不能从零geometry造介质。

安装配置与执行运行操作分开；Query不重复初始化。全部必需默认/连接/transport/资源和配额须发布前验证完毕，不能以全零options试开，或在缺容量时静默补值。

## 职责与公共依赖

统一扇区读写、范围、完成量和持久化契约，不暴露SD命令、DMA或厂商HAL。公共 ABI及生命周期引用 core/01-c-api-contract.md、core/05-request-event-lifecycle.md；本文不重新定义公共结果/Request编码。

```c
typedef struct os_block_session os_block_session;
typedef struct {
  os_abi_header abi;
  uint32_t capability_mask;
  uint32_t max_blocks_per_request;
} os_block_caps;
typedef struct {
  uint64_t block_count;
  uint64_t media_generation;
  uint32_t block_bytes;
  uint32_t physical_block_bytes;
  uint32_t discard_granularity_blocks;
  uint32_t write_protected;
} os_block_geometry;
typedef struct { uint64_t lba; uint64_t count; } os_block_range;
typedef struct {
  uint64_t lba;
  uint32_t count;
  uint32_t buffer_bytes;
  uint8_t *buffer;
} os_block_read;
typedef struct {
  uint64_t lba;
  uint32_t count;
  uint32_t buffer_bytes;
  const uint8_t *buffer;
} os_block_write;
typedef struct {
  os_completion_header completion;
  uint32_t completed_blocks;
  uint32_t uncertain_blocks;
  uint64_t media_generation;
} os_block_progress;
typedef void (*os_block_completion)(void *context, os_request_id id,
  const os_block_progress *result);
os_result os_block_open(const char *path, uint32_t open_flags, os_block_session **out);
os_result os_block_get_caps(os_block_session *block, os_block_caps *out);
os_result os_block_get_geometry(os_block_session *block, os_block_geometry *out);
os_result os_block_read_blocks(os_block_session *block,
  const os_block_read *read, os_deadline deadline, os_block_progress *out);
os_result os_block_write_blocks(os_block_session *block,
  const os_block_write *write, os_deadline deadline, os_block_progress *out);
os_result os_block_submit_read(os_block_session *block,
  const os_block_read *read, const os_submit_options *options,
  os_block_completion completion, void *context, os_request **out);
os_result os_block_submit_write(os_block_session *block,
  const os_block_write *write, const os_submit_options *options,
  os_block_completion completion, void *context, os_request **out);
os_result os_block_flush(os_block_session *block, os_deadline deadline);
os_result os_block_discard(os_block_session *block,
  const os_block_range *range, os_deadline deadline);
os_result os_block_request_get_result(os_request *request, os_block_progress *out);
os_result os_block_close(os_block_session *block, os_deadline deadline);
os_result os_block_release(os_block_session *block);
```

capability bits：0 read、1 write、2 flush、3 discard、4 removable、5 volatile-write-cache。块尺寸非0，physical≥logical且为logical整数倍；不强制所有介质512B。`write_protected`=0/1。max_blocks非0。geometry在generation内不可变化。

`lba/count`单位逻辑块；buffer_bytes单位byte。count要求1..max，先验证 `lba < block_count` 且 `count <= block_count-lba`，再用checked64位乘法验证count×block_bytes≤buffer_bytes且≤公开长度上限。拒绝前不借用buffer，无callback。描述结构Submit时复制；payload普通借用到terminal，TX即使bounce也不能提前修改；同步任何返回归还借用。

`completed_blocks`≤count且只计从起始LBA连续完整有效的块；read末尾不完整扇区不在有效范围也不复制未初始化内容。write的completed表示设备已确认接受/完成该块，持久化还需Flush契约；uncertain表示随后可能已改变但未获确认的连续块，二者和≤count。不提供硬件无法证明的精细计数：只能证明全成/未知的后端失败时completed=0、uncertain=count。read失败uncertain=0。GetResult用公共请求结果的family payload复制本结果，重复读取不改变它。

## 顺序、持久化与分区

单介质调度器维护操作序列。允许非重叠读并发，重叠写/读按接纳顺序串行。Flush为barrier：成功表示其前面已接纳写均完成并越过后端声明的持久化边界，后续写不能插到前面。后端无volatile cache且写完成本身达到该边界可原生实现barrier；不支持真实flush时返回Unsupported，不能以队列空冒充成功。不承诺掉电原子多扇区写，也不把卡内部未知缓存保证伪造为断电安全。

Discard是可选操作，范围非空、完整包含于设备且满足granularity，成功仅表示该范围可回收；之后读值未定义，不能当成零填充。超时中途未完成的discard区域可能已改变。Close排空借用与callback；它不是Flush替代，不隐式承诺持久化。PLANNED文件系统卸载必须显式Flush成功再关闭；失败保留错误供上层决定，不隐藏丢写。确证physical-loss的[core04 §7.6安全隔离](../core/04-runtime-compat-diagnostics.md)仅允许Removed发布安全推进，保留FAULT/dirty/unknown及旧FD/父引用；它不构成Flush成功，不授权强制卸载或丢弃dirty。

partition实例有独立范围视图但共享同一介质generation、调度器和cache权威。partition地址检查在其自身容量内，然后checked加base_lba转换；没有第二套底层控制器。alias仅另一路径指向同实例，不形成partition或新容量。分区表读取是普通block请求；更新布局需排空/卸载所有受影响分区，旧会话generation失效。

```mermaid
flowchart LR
  FS[文件系统] --> P[partition范围检查]
  P --> Q[同介质顺序/barrier]
  Q --> M[buffer prepare]
  M --> B[SD/USB/NVMe等后端]
  B --> T[实际完整块/不确定块终态]
```

## 设备树与厂商边界

静态binding `os,block-partition-v1`：parent-device引用、start-lba（uint64）、block-count（uint64）、read-only（bool）、stable identity/aliases。容量不能超实际父介质；动态卡分区来自枚举/分区解析同一权威。block controller能力来自下层family，不在partition重复DMA路由。

厂商报告geometry、request最大块数、volatile cache与flush真实边界、discard粒度、进度和quiesce；框架处理分区、检查、barrier、bounce/缓存和完成。可选加密/压缩不属于本基线。预算为共享队列、request容量和有界映射；资源不足 Busy/NoMemory，不截断请求。

## 验收

STORAGE detail0x0201 media write protection、0x0202 media failure、0x0203 durability unavailable、0x0204 range conflict；operation0x0201 read、0x0202 write、0x0203 flush、0x0204 discard。Open的 `open_flags` 使用公共位，可SHARED，CONFIG_OWNER不支持（geometry归实际介质权威）。COPY_TX仅SubmitWrite支持，read拒绝。backend plan operation用上述低16bit操作号，flush无payload，discard count/LBA按块。

- 大LBA加法/乘法边界、分区末尾和越界请求在接纳前拒绝。
- 部分读只产生完整块有效区，部分写明确不确定区；byte计数不能替代块计数。
- Flush顺序及真实backend边界、Unsupported、失败传播独立验证。
- 旧generation在移除/布局切换后不复活；alias无重复实例。
- filesystem活跃且不能freeze/unmount时DT切换Busy，不能abort写后切配置。
- completion恰好一次，Request与buffer/callback寿命符合公共屏障。

## 实施落点与专业 Backend 契约

拟定头为 `include/nuttx/typed/block.h` 与 `include/nuttx/typed/backend/block.h`；框架实现 `drivers/typed/block/`；芯片实际操作放 `arch/<arch>/<chip>/typed/`，板级资源实例和连接放board目录。这里只规定契约，尚未创建这些源码。

```c
 typedef struct {
  os_abi_header abi;
  os_request_id marker;
  os_epoch report_epoch;
  uint32_t route; /* PIO=1 IRQ=2 DMA=3 FORWARDED=4; internal only */
  uint32_t direction;
  uint8_t *cpu_bytes;
  uint32_t length_bytes;
  os_dma_mapping_info dma;
  uint32_t operation;
  uint32_t block_bytes;
  uint64_t lba;
  uint32_t block_count;
  uint32_t reserved;
} os_block_backend_plan;
 typedef struct {
  os_request_id marker;
  os_result status;
  uint64_t completed_units;
  uint64_t uncertain_units;
  uint32_t notice_kind;
  uint32_t unit_kind;
} os_block_backend_notice;
 typedef struct {
  os_abi_header abi;
  os_result (*describe)(void *context, os_block_caps *out);
  os_result (*initialize)(void *context, os_descriptor_id descriptor);
  os_result (*start)(void *context, const os_block_backend_plan *plan);
  os_result (*request_stop)(void *context, os_request_id marker);
  os_result (*get_geometry)(void *context, os_block_geometry *out);
  os_result (*shutdown)(void *context);
} os_block_backend_ops;
 os_result os_block_backend_register(os_descriptor_id descriptor,
  const os_block_backend_ops *ops, void *context);
 os_result os_block_backend_report(os_descriptor_id descriptor,
  const os_block_backend_notice *notice);
```

ops/context注册后保持有效至实例关闭、所有IRQ与报告drain及解绑。initialize消费已规范化descriptor ID，资源lease已由框架取得，不在backend重新解析DT。Start立即接纳或拒绝，不等待操作完成；失败须确认硬件从未访问payload，若已开始则必须走接纳/报告/停止契约。plan和有界packet表由框架保存到quiesce，后端不能保存caller临时描述指针。route=1 PIO、2 IRQ、3 DMA、4 FORWARDED；FORWARDED是下节定义的内部逻辑转发，不是Host传输模式。direction=0无数据、1 TX、2 RX。PIO/IRQ/FORWARDED使用cpu_bytes（无payload时NULL/length=0），FORWARDED不prepare DMA、不租硬件channel；DMA仅使用平台owner的os_dma_mapping_info中bus_address/length/master/path，dma字段非DMA时为零，不能把bus address强转CPU指针。report_epoch必须等于准备时现役报告，旧epoch禁止启动。

notice_kind=1 progress、2 operation-complete、3 hardware-quiesced；每个marker的累计进度单调且不超计划范围。Complete只提供业务完成证据，归还buffer仍需该buffer相关bus master/IRQ已经quiesced；可在一次实际硬件停止后依次上报两种notice，不能把HAL OK等同quiesce。request_stop OK仅接纳停止意图，必须报告quiesce；不支持立即abort也要在自然完成后报告。ISR report只写有界预留记录，不分配堆、不cache操作、不调用应用。框架拥有cache/copy-back、结果仲裁和唯一terminal，backend不销毁Request或lease。

Backend notice的unit_kind与本家族公共完成单位对应：SDMMC/block为完整block（1）；MTD为byte（1）或erase-block（2）；Ethernet为完整packet（1）；USB为byte（1）且iso各包另按plan packet表保留；Display为latch（1）或surface-idle（2）；Camera为完整frame（1）；Audio为完整sample-frame（1）。不可证实的进度不捏造。Display latch notice不能生成surface-idle；Camera/Audio一循环只能把已实际停止访问的buffer移交lease，producer用新的Free buffer重新start，避免持续DMA覆盖交付数据。

输出规则：能力输出由调用者提供abi容量/major；版本不符不改输出。专业typed Request GetResult校验公共family_operation，方法OK时交付terminal，其状态位于completion.result；Pending/Timeout保持out不变。同步数据操作交付完整terminal时返回该terminal结果，out.completion.result与其一致；同步参数/能力/接纳前失败遵循公共唯一权威：有效且版本兼容的专业out初始化为completion.request_id=0、completion.result=本次错误、所有有效量/lease为0或NULL，不保留上次进度；out自身指针/容量/版本不合法时不得写入。typed查询Pending/Timeout及其他方法失败仍保持out不变。Close与Release沿公共语义，查询不等待IRQ；阻塞方法仅线程上下文，callback只用非阻塞Submit/query/归还lease。


配置/enable/reset/halt等backend control hook由框架线程在资源与状态验证后调用，bool参数0/1；Busy保留现役状态，失败不得假装已配置。control hook OK只表示控制动作已完成；reset/stop若需要等待硬件静止，以专业report证明才通过生命周期屏障。禁用不主动回收AppLease。shutdown仅在所有plan、IRQ、callback和lease不再访问该实例后调用。describe/get_geometry只返回真实能力，不修改硬件；报告与DT冲突时不进入Ready。

## NOR MTD到block适配包的组合边界

/dev/disk0示例由应用选用时须迁移实现并验证的树外NOR block适配包创建，不能直接把W25 MTD节点改family或路径冒充block。Host NorBlockAdapter.Add与FtlRmw profile见tooling/01 §5；返回独立BlockDevice引用，parent为MTD。示例包专业subbinding为BLOCK local_id=1（0x10000b01）、PRIMARY/schema1.0；typed输入及待实施adapter声明为：

```c
typedef struct {
  os_abi_header abi;
  uint32_t profile; /* FTL_RMW=1，与包Host枚举同源 */
  uint32_t reserved;
} os_nor_block_options; /* 16B align4 */
os_result nor_block_register_instance(os_descriptor_id descriptor,
    os_device_id mtd_parent, const os_nor_block_options *options);
```

注册只连接已编译包实现与规范parent，不启动媒体操作。FtlRmw选用时须迁移`drivers/mtd/ftl.c`读改擦写算法，512B NOR软件视图、scratch/缓冲、父typed I/O及Flush错误处理见[消费者迁移§3](../implementation/03-driver-consumer-migration.md)。不含日志/断电原子性，不虚构保留区；runtime GetGeometry报告真实可用块数。包缺失拒绝Ready是运行检查，不允许选中包缺实现仍发布Ready。停止与平台switch先flush/freeze/unmount消费者，再停止MTD/总线，失败保留依赖。


## 内部FORWARDED执行与MTD父请求

OS_BLOCK_ROUTE_FORWARDED=4只用于compiled binding声明的逻辑block适配器，本例NorBlockAdapter固定使用它；不是Host第四种传输模式。物理block驱动仍用PIO/IRQ/DMA。FORWARDED plan沿用cpu_bytes/length_bytes、lba/block_count/block_bytes及marker，dma为零；无需将父SPI配置DMA改写成block PIO。block层不做硬件DMA prepare/cache/bounce/channel租用，按已验证MTD parent Session调用typed read/program/erase/sync；实际SPI物理层唯一执行配置的传输方式和内存维护。

start非阻塞地从包有界池预留marker关联context并排入现有worker，保存稳定plan引用、块/元数据阶段与已确认/未知进度；不在ISR/dispatcher执行同步MTD控制或等待。每个外层marker至多一个未drain MTD Request，后续步骤只在父terminal、callback drain和Request Release后推进；内部scratch/staging容量在包profile预算中预留，不无界扩队列、不默认每设备线程。父callback只写有界记录并唤醒worker；worker在普通线程执行需要等待的控制、停止、WaitCallbacks。父MTD若自身FORWARDED，逐层遵守同一规则，不重复租底层channel。

尚未排入且无父Request接纳/后台访问时start可拒绝；排入后所有父Submit拒绝或完成失败均通过原backend notice报告，不能静默撤回已接纳外层请求。父操作部分成功时累计完整逻辑块和可证实未知范围，不能拿某个MTD页当整块成功；操作错误与cleanup错误分别保存。请求和父Session一直保留至所有关联父请求/回调及自身worker不再访问外层buffer，才报告notice_kind=3；notice_kind=2只报告专业业务结果，两者均满足才由block framework发布唯一terminal。

request_stop停止启动新的业务块操作，向已接纳父Request提交取消意图，并在worker等待真实归还及callback drain；为了RMW安全收尾而必需的有限已擦除块恢复写入或WIP查询仍按该profile明确步骤执行，不因用户取消开始下一业务块。不能撤销已发生的介质写入，不能因deadline抛弃恢复状态；无法确认安全则保留context和完整父依赖，Close超时允许重试。取消/父完成以同一context仲裁，marker及slot不复用至drain结束。

Write/Flush成功条件继续归原block及包profile：Flush须所有先前写入和适配元数据达到所声明持久边界（含必要MTD Sync/WIP），不以某次SPI传输/MTD请求接纳代替。NOR读改擦写算法复用旧FTL，本交付负责typed迁移和持久边界改造，算法细节与验收归消费者迁移§3。验收同一组合父SPI PIO/IRQ/DMA下结果一致，每段物理transfer只由实际硬件层维护DMA，各协议分段可有独立mapping，不承诺整次block I/O仅一次cache操作；父拒绝/失败、分段部分成功、cancel竞争及flush失败保留正确进度和唯一终态，未drain父callback不得归还外层buffer。


## 实施算法与逐入口覆盖（详细设计交付）

本节为前述契约的实施分解；只规定拟议源码、内部对象与验收，不表示代码或验证已交付。

### D.0 源码落点与接入边界

本轮直接阅读确认现有接入位置为`drivers/mtd/ftl.c` 的ftl_flush_direct/BIOC_FLUSH、`drivers/mmcsd/mmcsd_sdio.c` 的块传输以及`include/nuttx/fs/fs.h`块接口。拟议实现文件位于本页既定`drivers/typed/block/`：`block_session.c`（geometry/分区）、`block_queue.c`（共享介质顺序/barrier）、`block_request.c`（整块结果）；拟议包内`modules/drivers/nor-block/native/nor_block_typed.c`（typed MTD衔接）。公开/后端header沿用本页原路径；SoC-private落点为`modules/ST/soc/stm32/h7/h723/native/typed/`下无通用SoC block adapter；SD/USB等物理family或已编译NorBlock包提供backend。board仅编译注册胶水与资源描述。未来将family加入`drivers/typed/{Kconfig,Make.defs,CMakeLists.txt}`并并入`drivers/libdrivers`；不在本轮创建这些文件。旧字符/网络/块驱动不得与typed adapter同时拥有同一控制器IRQ、DMA和reset；编译选择/实例绑定在资源注册前拒绝重复owner。可复用寄存器辅助逻辑，不能将旧阻塞方法的返回值直接当异步quiesce。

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
| `os_block_open` | D-OPEN | A/D |
| `os_block_get_caps` | D-QUERY | A/D |
| `os_block_get_geometry` | D-QUERY | A/D |
| `os_block_read_blocks` | D-SYNC → D.4专业操作 | A/B/C/E |
| `os_block_write_blocks` | D-SYNC → D.4专业操作 | A/B/C/E |
| `os_block_submit_read` | D-SUBMIT → D.4专业操作 | A/B/C/E |
| `os_block_submit_write` | D-SUBMIT → D.4专业操作 | A/B/C/E |
| `os_block_flush` | D-SYNC → D.4 FLUSH | A/B/C/E |
| `os_block_discard` | D-SYNC → D.4 DISCARD | A/B/C/E |
| `os_block_request_get_result` | D-QUERY | A/D |
| `os_block_close` | D-CLOSE → D.4专业producer/父链屏障 | A/B/C/E |
| `os_block_release` | D-RELEASE | A/B/C/E |
| `os_block_backend_register` | D-REGISTER | A/D |
| `os_block_backend_report` | D-FINISH ingress → D.4专业事实处理 | A/B/C/E |
| `nor_block_register_instance` | D-REGISTER → D.4 NOR context预留/父身份连接 | A/D |
| backend `ops.describe` | D-OPEN/D-REGISTER 能力快照校验 | B/D/E |
| backend `ops.initialize` | D-OPEN资源已持有后硬件初始化 | B/D/E |
| backend `ops.start` | D-SUBMIT → D.4执行计划 | B/D/E |
| backend `ops.request_stop` | D-FINISH停止意图，不代表静止 | B/D/E |
| backend `ops.get_geometry` | D-OPEN几何验证并冻结generation快照 | B/D/E |
| backend `ops.shutdown` | D-CLOSE全部专业屏障后停止自身硬件 | B/D/E |

### D.4 block顺序、Flush及NorBlock父MTD

同介质一个scheduler，partition只是base/count视图；每R记录接纳序号、范围、generation、整块完成/未知量。基线实施串行执行所有介质I/O（满足允许非重叠读并发而非强制并发的契约），减少范围锁；不跨Flush重排。串行范围仅同一介质，共享worker以有界步骤推进，等待父完成时让出worker，独立介质可并行。NorBlock context保存迁移后FTL阶段状态引用、单个MTD parent Request、owned staging与待提交逻辑块索引，容量由包profile上限校验。

```text
READ/WRITE: 校验partition本地范围 → checked加base_lba → checked字节数
 → D-SUBMIT在共享队列分配sequence → 固定route prepare或FORWARDED
 → backend start → 只将连续完整逻辑块计completed；read未知量总0
 → quiesce/cache有效整块copyback → D-FINISH。
FLUSH: 同队列插barrier sequence → 等此前accepted write全部结算
 → 调用backend flush操作 → backend真实持久边界 → 才允许后续write越过。
DISCARD: 验证cap/完整范围/granularity → 同队列无payload操作
 → 返回真实结果；成功不承诺之后读零，失败保留已可能改变范围。
NOR_START: 入包worker → 迁移后的FTL RMW产生合法MTD read/program/erase步骤
 → 逐项typed Submit；每个parent terminal+WaitCallbacks+Release后才下一项
 → 由完整逻辑块program及WIP完成证据推进completed，不能用单页写量换算
 → 持有parent/context直到全部访问消失 → notice2业务、notice3静止。
NOR_FLUSH: 写出此前dirty RMW/cache并保留失败 → MTD Sync达到WIP/持久边界
 → 无覆盖写错误且所有已写数据完成 → 报告Flush OK。
NOR_STOP: 阻下一业务块 → Cancel已接纳MTD Request并drain
 → 仅按RMW阶段执行必要有限安全收尾 → 保留原失败与cleanup诊断
 → 无安全证据保留完整Block→MTD→SPI依赖，不能提前notice3。
```

写完成数只代表设备确认，Flush提供声明的持久边界。首个前序写失败使覆盖该序列的Flush不能掩盖为OK；barrier报告原失败并仍进行必要安全收尾，后续新的Flush可对其真实覆盖范围重新判定。移除锁住旧generation后所有旧partition不可再启动，未完成写unknown由实际已启动范围给出，未启动排队写unknown=0。同步Discard没有专业进度out时通过result flags/detail与诊断保留真实失败，不新增另一套result API。

FtlRmw作为树外参考包，在应用选用时交付实现：复用旧FTL RMW，逐项完成typed父调用、512B NOR视图、缓存错误/Flush与生命周期迁移；见[消费者迁移](../implementation/03-driver-consumer-migration.md)。不声明begin/commit日志事务或掉电重放能力，不以缺少外部日志包推迟存储链交付。

附加验收：两个partition共享顺序且越界零父请求；write A/Flush/write B确保B不越barrier；A失败不被Flush掩盖；MTD页成功但完整逻辑块与WIP未完成时block completed不增加；parent Sync失败不能Flush OK；父callback未退栈不notice3；read半块尾部哨兵不动；拔卡重新插入后旧partition仍Removed；三种父SPI固定mode链上逻辑层零重复mapping。

### D.5 确定验收（交付后执行；本轮未执行）

- **A 接纳/输出**：逐一调用D.3每入口的合法输入与不合法ABI/范围/权限；正常返回对应快照/操作结果，不合法输入不改查询out、不启动硬件；Submit拒绝out为空、零callback。填满各pool后再调用，核对NoMemory/Busy及全部原记录不变。
- **B 正常/失败进度**：D.4正常序列逐步注入报告；在每个硬件/父步骤之前拒绝、步骤中失败、步骤后失败，分别核对已确认前缀、未知范围和未触及尾部；TX成功必须满足本family线路/持久边界。RX用尾部哨兵检查仅有效区可见。
- **C 竞争/关闭**：在接纳前、排队、start、最终IRQ、copyback、callback运行中分别注入Cancel、deadline、Close、移除；接纳后仅一个terminal/每receipt一次，拒绝零callback。故意保持callback/lease/父请求不drain使Close超时，确认backing/context未释放；解除阻塞后重复Close成功。
- **D 配置/查询/注册**：两owner竞争、配置与Submit/Close并发、实际配置观察失配、恢复失败；失败不发布假Ready/新epoch，读接口仍返回最后合法或明确Unavailable快照。重复注册/错family/缺op拒绝；控制guard留到真实静止。
- **E 下层契约与资源**：为D.3每个backend op/report分别验证正常、立即拒绝、重复报告/旧marker、无静止证据四路径；固定DMA下用不可达buffer、bounce耗尽、channel忙验证明确失败/等待且零PIO fallback。ISR入口不分配、不回调，可靠完成槽满时不丢已接纳终态。
