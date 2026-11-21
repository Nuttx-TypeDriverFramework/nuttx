# SDMMC：主机、卡与块设备

Contract version：1.0。状态：产品设计候选，尚未批准实施。

普通文件由文件系统继续提供。

## Host具名endpoint到本专业的映射

公共Host签名及resource选择唯一归[Host §2/§4/§9.2](../tooling/01-host-platform-config-compiler.md)，本页只拥有专业输入/运行算法/能力与生命周期，不复制公共C#类型或root登记表。以下是全资源覆盖边界，不表示全部芯片/器件已支持；实际instance没有的资源不虚构：

Named slot Enable with owner SdHostConfig and Command/Metadata/Sector direction modes.

C/R/P/V/S/I/D/M+B slot/card detect and bus width; Board actual supplies/pins, SoC actual IDMA/channel/master reachability.

<=initialization max from real source; metadata short-transfer capability, no mode fallback; negotiated card geometry/speed remain actual.

Board只编写实际PCB/部件/source/线路与允许profile，产品Enable只记录该专业的合法业务选项，enabled集合才展开并合并完整共享闭包。配置字段分immutable fact、Board/package选择、product/runtime专业选项；变更phase由原owner规定。已批准ROOT/NESTED/NONE/runtime-only分类仍以[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)及本页默认recipe为准，不因Host endpoint存在创造新root或假adapter。Load纯验证；activation按实际reset/power/clock/pins/IRQ/DMA顺序prepare/apply/Observe，IRQ仅backend准备好后unmask。运行/重配/stop仍遵本页及core的实际quiesce、失败保留与反序释放，不允许HAL_OK代替Ready。

## 默认profile与GenericOpen初始化

分类与canonical投影见[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)，本页拥有专业验证及初始化recipe。本接口 profile按该唯一分类投影，不从当前schema遗漏推断支持范围。

安装1278与平台host资源；raw-host专业Open只允许CONFIG_OWNER，GenericOpen同样必须显式CONFIG_OWNER，flags0/SHARED拒绝PermissionDenied/Unsupported，不能自动升级为owner。Open不默默Probe卡；Probe/枚举依原显式启动流程，不在Query触发。

安装配置与执行运行操作分开；Query不重复初始化。全部必需默认/连接/transport/资源和配额须发布前验证完毕，不能以全零options试开，或在缺容量时静默补值。

本owner的私有纯validator精确为 `os_result os_sd_host_validate_default_config(const os_sd_host_config *source, uint32_t source_bytes)`，版本1.0，验证ABI、字段、递归引用及专业静态限制，禁止调用Configure或启动硬件；native离散可实现性仍由既有prepare/describe核实际能力。source/view同名专业类型，私有default_index selector。

## 职责与依赖

主机负责电源、时钟、总线宽度、命令和数据线路；卡对象负责协议枚举、容量与介质 generation；块设备负责用户读写扇区。应用不能发任意 CMD 绕过卡状态机。SD、SDIO、MMC 能力分别声明；首版必需 SD memory，SDIO function 和 eMMC 特性为可选能力，不以成功空实现占位。

公共类型、结果编码、ABI头引用 [公共 ABI](../core/01-c-api-contract.md)；请求、回调和关闭引用 [生命周期](../core/05-request-event-lifecycle.md)。本文中 `os_device_id`、`os_request_id` 均使用公共定义。内存和 DMA 只消费平台规范报告。

## C 数据与入口

```c
typedef struct os_sd_host_session os_sd_host_session;
typedef struct {
  os_abi_header abi;
  uint32_t protocol_mask;
  uint32_t bus_width_mask;
  uint32_t timing_mask;
  uint32_t max_bus_hz;
  uint32_t max_blocks_per_request;
  uint32_t media_event_capacity;
} os_sd_host_caps;
typedef struct {
  os_abi_header abi;
  uint32_t maximum_bus_hz;
  uint32_t allowed_bus_width_mask;
  uint32_t allowed_timing_mask;
} os_sd_host_config;
typedef struct {
  os_device_id card_id;
  uint64_t media_generation;
  uint64_t block_count;
  uint32_t block_bytes;
  uint32_t protocol;
  uint32_t bus_hz;
  uint32_t bus_width_bits;
  uint32_t timing;
  uint32_t write_protected;
} os_sd_card_info;
typedef struct {
  os_completion_header completion;
  os_sd_card_info card;
} os_sd_probe_result;
typedef struct {
  uint32_t kind;
  uint32_t reserved;
  os_device_id card_id;
  uint64_t media_generation;
  os_result status;
} os_sd_media_event;
typedef void (*os_sd_probe_completion)(void *context,
  os_request_id id, const os_sd_probe_result *result);
typedef void (*os_sd_media_callback)(void *context,
  const os_sd_media_event *event);
os_result os_sd_host_open(const char *path, uint32_t open_flags, os_sd_host_session **out);
os_result os_sd_host_get_caps(os_sd_host_session *host, os_sd_host_caps *out);
os_result os_sd_host_configure(os_sd_host_session *host,
  const os_sd_host_config *config);
os_result os_sd_host_probe(os_sd_host_session *host, os_deadline deadline,
  os_sd_probe_result *out);
os_result os_sd_host_submit_probe(os_sd_host_session *host,
  const os_submit_options *options, os_sd_probe_completion completion,
  void *context, os_request **out);
os_result os_sd_host_get_card(os_sd_host_session *host, os_sd_card_info *out);
os_result os_sd_host_subscribe_media(os_sd_host_session *host,
  os_sd_media_callback callback, void *context, os_subscription **out);
os_result os_sd_host_request_get_result(os_request *request, os_sd_probe_result *out);
os_result os_sd_host_close(os_sd_host_session *host, os_deadline deadline);
os_result os_sd_host_release(os_sd_host_session *host);
```

所有 flags/mask 为 `uint32_t`，常量属于 SD 家族：protocol bit0 SD memory、bit1 MMC、bit2 SDIO；width bit0/1/2 对应 1/4/8 位；timing bit0 identification、bit1 default、bit2 high-speed，后续模式需能力扩展。不能从 mask 数值推导频率。媒体事件 kind=1 inserted、2 removed、3 ready、4 failed。`write_protected` 只取0/1。频率单位 Hz，容量单位 block，`block_bytes` 单位 byte。保留字段必须为0。

`Open` 取得控制器配置权；同主机第二个配置会话返回 Busy，卡消费者通过 block API共享。Open 不自动枚举。Configure 仅在无探测及块请求、卡消费者安全冻结时执行；非支持模式 Unsupported，范围/组合错误 InvalidArgument。desired 最大频率不是 actual；Probe 结果报告实际协商值。Probe 成功才发布卡和 block 子实例，失败 card 字段清零，旧实例不被偷偷重置。

一次Probe先由Core私有pair_reserve在同source epoch原子保留card+BLOCK两条INITIALIZING动态身份；card是selected SD factory授权的metadata-only `(family0,binding0,role0)`，无专业typed interface，GenericOpen仅Unknown/身份/Close，Query不存在接口沿Core`OS_TYPE_MISMATCH`；BLOCK是selected BLOCK compiled forwarded binding，parent为本次card、card parent为active SD host。协议/容量与真实bus完成验证后，分别建**本次插入**不可变card/BLOCK media backend context，不从host当前卡可变字段给旧Session重绑；经[core02 §9.3.1](../core/02-device-namespace.md)同一publisher预留新report/frame/path/map/graph，一次提交两子相同epoch，Commit及服务gate成功后才发Ready media event。任一失败若硬件未改或真实恢复已Observe，可安全retire未公开context并按BLOCK→card discard；未安全归还则保留引用，ID高水位不回收。

GetCard 无卡返回 NotFound，插入未就绪返回 Pending；输出只在 OK有效。重复 Probe 对同一就绪卡返回既有 info；强制重枚举必须先安全停止消费者，不增加暗中复位开关。

## 逐 operation 执行

```c
typedef struct {
  os_abi_header abi;
  uint32_t requested_bus_hz;
  uint32_t bus_width_bits;
  uint32_t timing;
  uint32_t signal_microvolt;
} os_sd_bus_settings;
typedef struct {
  uint32_t actual_bus_hz;
  uint32_t bus_width_bits;
  uint32_t timing;
  uint32_t signal_microvolt;
} os_sd_bus_observed;
```

以上settings是框架协议状态机交付的实际选择，不是应用allowed mask；requested频率Hz、width仅1/4/8、timing按本模块编码、signal单位微V。backend ops增加以下唯一typed硬件落点：

```c
os_result (*apply_bus_settings)(void *context,
  const os_sd_bus_settings *settings, os_sd_bus_observed *out);
```

方法在线程且主机command/data/DMA已静止时执行，返回OK才表示控制器已应用；actual频率>0且≤requested，width/timing/voltage必须精确等于请求，否则ConfigConflict且不发布Ready。结果只能来自实际分频/观测，不用desired覆写observed。初始上电按卡协议允许的identification频率上限（SD memory≤400kHz）配置1bit/identification，再发复位与枚举命令。卡身份确认后以卡/主机/板交集选择宽度和timing：在旧参数下完成卡侧switch命令及busy/响应校验，再在无在途数据时apply主机侧匹配宽度/timing；先保持安全频率，确认成功后才提高频率。电压切换只在卡/主机/板均支持且遵守该协议电气顺序时执行，不以通用apply替代必要握手。

卡侧switch失败保持旧模式或按协议复位重枚举；卡侧成功但主机apply失败不得继续旧模式通信并宣称Ready。先停止数据主机，按受支持复位/重新供电恢复identification参数重新枚举；不能证明恢复则卡Failed、块子实例Unavailable，实际bus值保留失败状态诊断。CardInfo只在完整枚举成功后发布已经应用的observed值。框架不得让下一条CMD用卡/主机不一致的宽度发送。

```mermaid
flowchart LR
  P[Probe协议状态机] --> C[无数据CMD:命令控制路径]
  P --> M[metadata:按配置方式]
  B[Block read/write] --> E[sector:按配置方式]
  E --> S[prepare/Start/Quiesce/cache/完成]
```

CMD-only 操作没有 DMA buffer。小数据 metadata 由框架受控工作区承载，不能把协议栈上的小临时量直接送 DMA。metadata、command-only、sector各自方式由platform02 §6.1配置明确，例如command PIO、metadata PIO、sector DMA；同一主机可以按这些固定类别执行，不能按长度或资源临时选方式。硬件不支持已配PIO则拒绝配置，不自动DMA；metadata明确配DMA时使用受控DMA-safe小池。sector明确配DMA时只能direct或允许的bounce，池/通道不足明确失败或按deadline等待，不回退PIO。

枚举包括供电稳定、identification clock、CMD复位/电压协商、卡身份与容量解析、地址模式、总线宽度及 timing协商；参数必须同时满足卡、主机和板连线，不能仅按 requested 设置。软件容量使用64位；SDSC byte address与SDHC block address转换在卡层检查溢出。块传输完成包括数据完成及卡 ready/busy 结束；DMA TC不是介质写完成。错误先停止DMA/数据通道，恢复协议到可用状态；不能确认恢复时标记卡 Failed 并终结后续请求。

卡拔出生成 removed事件、旧generation失效，已接纳请求唯一终态 Removed，读取只归还有效完成块，写入未确认区域标记不确定。

REMOVE先关card/BLOCK新Open/Submit并废止旧media generation，停command/data/DMA并让旧Request/lease/callback安全drain，再以同一publisher发布去除或真实REMOVED状态；旧frame/context由旧Session/Request持到最后ref，不能对已公开row调用INITIALIZING-only discard。新卡必须重新reserve新ID/descriptor/generation。SD host可保持未变化Session，但提交前必须核本次host transport/report/DMA/资源与新frame兼容并预留media/context/execution handoff；active交换后、gate与Ready事件前只做无失败标量/引用切换。新BLOCK forwarded操作用其immutable card metadata及host**当前active execution frame**取策略/epoch；已接纳旧Request/producer保留旧epoch/marker/report直至terminal。重新插卡产生新卡ID/generation，旧block会话不会复活。

## 设备树、BSP 与预算

binding `os,sd-host-v1` 字段：controller资源引用、clock/reset/pin/IRQ/power引用、bus-width（1/4/8）、max-frequency（Hz）、allowed-timings、non-removable（bool）、card-detect GPIO引用/极性/debounce-ns、write-protect GPIO引用/极性、voltage-microvolt列表、tx/rx DMA route引用、request容量及metadata-pool引用。status与引用编码归统一设备树 schema，不复制其C结构。可移除卡容量来自实际枚举，不能在DTS伪造。

BSP报告命令/PIO/DMA能力、FIFO限制、busy检测、真实进度与停止状态；框架管理探测、命令序列、重试上限、内存准备与卡注册。协议重试必须有有限次/总期限，不能无限重发写扇区。PLANNED storage停机先flush并协调文件系统freeze/unmount；确证physical-loss按[core04 §7.6](../core/04-runtime-compat-diagnostics.md)安全隔离且保留dirty与错误。真实硬件/borrow/callback未排空仍Busy，不强制abort后宣称数据安全。

固定预算包括主机request slots、metadata工作区、media队列；无每卡线程。订阅事件可合并存在状态但不得丢失 generation 变化，overflow后 GetCard重同步。

## 实施验收

STORAGE detail0x0101 command timeout、0x0102 command CRC、0x0103 data CRC、0x0104 card busy timeout、0x0105 unsupported card；operation0x0101 probe。CMD response kind=0 none、1 short48、2 long136、3 short48-busy；response语义由protocol状态机决定。backend命令响应用下面结构上报，不用block进度代替响应：

```c
typedef struct {
  os_request_id marker;
  uint32_t response_words[4];
  uint32_t valid_response_bits;
  os_result status;
} os_sd_command_response;
os_result os_sd_host_backend_report_response(os_descriptor_id host,
  const os_sd_command_response *response);
```

response_words按协议高位在word0的逻辑值，不含线路CRC/起止位；valid bits=0/32/128按response kind映射，解析层检查协议要求。报告在ISR复制到预留记录，response指针只在调用期间有效。host public Open的 `open_flags` 使用公共位，只允许CONFIG_OWNER；shared raw-host不支持，block消费者独立共享。

- 同一主机枚举metadata PIO与块DMA交替，既不重开设备也不改变编译选项。
- 已配置DMA时，H7不可达/非缓存行独占buffer按allow_bounce选择安全bounce或明确失败；CMD-only无DMA映射。
- 卡/主机/板不支持的width/timing拒绝或协商到允许值；实际频率可查询。
- 掉卡与DMA完成竞争只有一个terminal，新卡不复活旧Session。
- 超时后同步Probe不保留调用者借用；Submit完成恰好一次、拒绝零回调。
- SD写忙期和filesystem活动期重配置正确阻止；故障不报告已持久化。

## 实施落点与专业 Backend 契约

拟定头为 `include/nuttx/typed/sdmmc.h` 与 `include/nuttx/typed/backend/sdmmc.h`；框架实现 `drivers/typed/sdmmc/`；芯片实际操作放 `arch/<arch>/<chip>/typed/`，板级资源实例和连接放board目录。这里只规定契约，尚未创建这些源码。

```c
 typedef struct {
  os_abi_header abi;
  os_request_id marker;
  os_epoch report_epoch;
  uint32_t route;
  uint32_t direction;
  uint8_t *cpu_bytes;
  uint32_t length_bytes;
  os_dma_mapping_info dma;
  uint32_t command_index;
  uint32_t command_argument;
  uint32_t response_kind;
  uint32_t block_bytes;
  uint32_t block_count;
} os_sd_host_backend_plan;
 typedef struct {
  os_request_id marker;
  os_result status;
  uint64_t completed_units;
  uint64_t uncertain_units;
  uint32_t notice_kind;
  uint32_t unit_kind;
} os_sd_host_backend_notice;
 typedef struct {
  os_abi_header abi;
  os_result (*describe)(void *context, os_sd_host_caps *out);
  os_result (*initialize)(void *context, os_descriptor_id descriptor);
  os_result (*start)(void *context, const os_sd_host_backend_plan *plan);
  os_result (*request_stop)(void *context, os_request_id marker);
  os_result (*configure)(void *context, const os_sd_host_config *config);
  os_result (*apply_bus_settings)(void *context, const os_sd_bus_settings *settings, os_sd_bus_observed *out);
  os_result (*shutdown)(void *context);
} os_sd_host_backend_ops;
 os_result os_sd_host_backend_register(os_descriptor_id descriptor,
  const os_sd_host_backend_ops *ops, void *context);
 os_result os_sd_host_backend_report(os_descriptor_id descriptor,
  const os_sd_host_backend_notice *notice);
```

ops/context注册后保持有效至实例关闭、所有IRQ与报告drain及解绑。initialize消费已规范化descriptor ID，资源lease已由框架取得，不在backend重新解析DT。Start立即接纳或拒绝，不等待操作完成；失败须确认硬件从未访问payload，若已开始则必须走接纳/报告/停止契约。plan和有界packet表由框架保存到quiesce，后端不能保存caller临时描述指针。route=1 PIO、2 IRQ、3 DMA；direction=0无数据、1 TX、2 RX。PIO/IRQ使用cpu_bytes，DMA仅使用平台owner的os_dma_mapping_info中bus_address/length/master/path，dma字段非DMA时为零，不能把bus address强转CPU指针。report_epoch必须等于准备时现役报告，旧epoch禁止启动。

notice_kind=1 progress、2 operation-complete、3 hardware-quiesced；每个marker的累计进度单调且不超计划范围。Complete只提供业务完成证据，归还buffer仍需该buffer相关bus master/IRQ已经quiesced；可在一次实际硬件停止后依次上报两种notice，不能把HAL OK等同quiesce。request_stop OK仅接纳停止意图，必须报告quiesce；不支持立即abort也要在自然完成后报告。ISR report只写有界预留记录，不分配堆、不cache操作、不调用应用。框架拥有cache/copy-back、结果仲裁和唯一terminal，backend不销毁Request或lease。

Backend notice的unit_kind与本家族公共完成单位对应：SDMMC/block为完整block（1）；MTD为byte（1）或erase-block（2）；Ethernet为完整packet（1）；USB为byte（1）且iso各包另按plan packet表保留；Display为latch（1）或surface-idle（2）；Camera为完整frame（1）；Audio为完整sample-frame（1）。不可证实的进度不捏造。Display latch notice不能生成surface-idle；Camera/Audio一循环只能把已实际停止访问的buffer移交lease，producer用新的Free buffer重新start，避免持续DMA覆盖交付数据。

输出规则：能力输出由调用者提供abi容量/major；版本不符不改输出。专业typed Request GetResult校验公共family_operation，方法OK时交付terminal，其状态位于completion.result；Pending/Timeout保持out不变。同步数据操作交付完整terminal时返回该terminal结果，out.completion.result与其一致；同步参数/能力/接纳前失败遵循公共唯一权威：有效且版本兼容的专业out初始化为completion.request_id=0、completion.result=本次错误、所有有效量/lease为0或NULL，不保留上次进度；out自身指针/容量/版本不合法时不得写入。typed查询Pending/Timeout及其他方法失败仍保持out不变。Close与Release沿公共语义，查询不等待IRQ；阻塞方法仅线程上下文，callback只用非阻塞Submit/query/归还lease。

SDMMC平台策略字段/编码唯一引用platform02 §6.1 COMMAND/METADATA/SECTOR，握手PIO与扇区DMA可共存且由配置决定；验收必须证明短sector/长metadata不会跨类别或自动降级。


## 实施算法与逐入口覆盖（详细设计交付）

本节为前述契约的实施分解；只规定拟议源码、内部对象与验收，不表示代码或验证已交付。

### D.0 源码落点与接入边界

本轮直接阅读确认现有接入位置为`drivers/mmcsd/mmcsd_sdio.c` 的mmcsd_probe/mmcsd_mediachange/mmcsd_transferready、`include/nuttx/sdio.h` 及 `arch/arm/src/stm32h7/stm32_sdmmc.c` 的sendcmd/sector_sendsetup/IRQ。拟议实现文件位于本页既定`drivers/typed/sdmmc/`：`sd_host.c`（公开host/control）、`sd_protocol.c`（枚举/阶段切换）、`sd_media.c`（generation/子block连接）。公开/后端header沿用本页原路径；SoC-private落点为`modules/soc/st/stm32/h7/h723/native/typed/`下stm32_sdmmc_typed.c。board仅编译注册胶水与资源描述。未来将family加入`drivers/typed/{Kconfig,Make.defs,CMakeLists.txt}`并并入`drivers/libdrivers`；不在本轮创建这些文件。旧字符/网络/块驱动不得与typed adapter同时拥有同一控制器IRQ、DMA和reset；编译选择/实例绑定在资源注册前拒绝重复owner。可复用寄存器辅助逻辑，不能将旧阻塞方法的返回值直接当异步quiesce。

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
| `os_sd_host_open` | D-OPEN | A/D |
| `os_sd_host_get_caps` | D-QUERY | A/D |
| `os_sd_host_configure` | D-CONFIG → D.4专业空闲/配置屏障 | A/D |
| `os_sd_host_probe` | D-SYNC → D.4 PROBE | A/B/C/E |
| `os_sd_host_submit_probe` | D-SUBMIT → D.4 PROBE | A/B/C/E |
| `os_sd_host_get_card` | D-QUERY | A/D |
| `os_sd_host_subscribe_media` | D-SUBSCRIBE → 专业事件路径 | A/B/C/E |
| `os_sd_host_request_get_result` | D-QUERY | A/D |
| `os_sd_host_close` | D-CLOSE → D.4专业producer/父链屏障 | A/B/C/E |
| `os_sd_host_release` | D-RELEASE | A/B/C/E |
| `os_sd_host_backend_report_response` | D.4 COMMAND预留响应槽 | A/B/C/E |
| `os_sd_host_backend_register` | D-REGISTER | A/D |
| `os_sd_host_backend_report` | D-FINISH ingress → D.4专业事实处理 | A/B/C/E |
| backend `ops.apply_bus_settings` | D.4 PROBE阶段apply/observe | B/D/E |
| backend `ops.describe` | D-OPEN/D-REGISTER 能力快照校验 | B/D/E |
| backend `ops.initialize` | D-OPEN资源已持有后硬件初始化 | B/D/E |
| backend `ops.start` | D-SUBMIT → D.4执行计划 | B/D/E |
| backend `ops.request_stop` | D-FINISH停止意图，不代表静止 | B/D/E |
| backend `ops.configure` | D-CONFIG专业配置应用/观察 | B/D/E |
| backend `ops.shutdown` | D-CLOSE全部专业屏障后停止自身硬件 | B/D/E |

### D.4 SD分阶段协议计划与移除

host私有protocol阶段、当前响应槽、owned metadata工作区、media generation、card候选info及子block引用。一个command在途，response记录预留在Request内，不经过可丢media通知。卡detect debounce使用已有timer/worker；事件槽保留generation变化与overflow重同步标记。

```text
PROBE: 若同generation Ready则返回既有CardInfo；否则D-SUBMIT
 → power稳定 → apply_bus_settings(identification,1bit,<=400kHz)
 → command复位/电压与协议识别 → response校验 → metadata解析容量/地址模式
 → 求卡/主机/板allowed交集 → 旧bus下卡侧宽度/timing switch并校验busy
 → command/data静止 → apply_bus_settings匹配宽度/timing（安全频率）
 → 观察精确width/timing/voltage及实际Hz → 最后升频并再次观察
 → generation复查 → registry原子发布card与block子实例 → Ready/media事件。
COMMAND: 从协议步骤判COMMAND/METADATA/SECTOR类别 → 选择该类固定mode
 → 有payload才prepare；metadata用host pool → start → report_response+notice
 → 响应/数据/busy和quiesce全部满足才推进下一步骤。
REMOVE: gate内废止generation并关host/card/block启动入口（失效点）
 → 停active command/data/DMA → 未完成Request记Removed
 → 归还有效整块前缀，未知写范围保留 → 真实hardware/borrow/callback/lease drain
 → core04确证loss服务安全隔离 → 同一publisher发布Removed；旧FD/dirty/被动引用独立保留。
```

卡侧switch失败不提交新主机参数；卡侧已成功而apply失败不得继续旧宽度通信，执行已支持复位/重上电至identification再有限重枚举；无法证实则Failed/子block Unavailable。正常ACMD41/CMD1等协议busy查询不是错误重试：按协议规定间隔由共享timer/worker重复查询直到ready或原deadline/协议上限，不能限定为一次；接纳Probe必须取得有限的协议阶段超时上限（来自已编译SD协议profile），即使调用deadline无限也不无限轮询。首版发生命令CRC/超时等错误直接终结本次Probe，不自动重发失败命令或写sector。卡侧switch后主机不匹配时只执行前文明确的安全恢复至identification流程；恢复后的重新枚举失败即Failed，不循环重启。CMD响应CRC/格式错误不发布容量；byte/block地址checked转换。相同slot重新插卡分配新id/generation，旧block Session永久Removed；旧IRQ marker不能满足新Probe。media通知丢失后GetCard重同步但不复用旧identity。

附加验收：逐阶段记录apply与CMD次序；卡侧switch成功/主机apply失败后无错宽CMD；短sector仍固定DMA，长metadata仍其固定类别；DMA TC后卡busy时不确认write；掉卡发生在response/TC/Ready提交前后均只有原generation结果；第二张卡不能使旧Session可用；metadata pool耗尽零命令副作用。

### D.4.0 H723执行层只用vendor LL，不建立第二卡协议

Direct call-graph evidence fixes the chosen layer. Actual HAL SD source has `HAL_SD_Init:338` calling `HAL_SD_InitCard:404`; InitCard:469 proceeds through SD_PowerON/SD_InitCard and SDMMC_CmdBlockLength (:523/532/541). `HAL_SD_ReadBlocks_DMA:1235` configures the data path, writes IDMA base/control and issues SDMMC_CmdReadSingleBlock/ReadMultiBlock (:1278-1297). These are whole card/block-protocol operations, not a neutral execution of an already supplied typed SD-host command plan.

The selected design keeps the existing common SD/MMC protocol owner for CMD0/CMD8/ACMD41, addressing, negotiated bus settings, sector commands/stop/recovery and card-ready evidence. The H723 **host backend** uses actual vendor LL `SDMMC_Init`, `SDMMC_SendCommand(SDMMC_CmdInitTypeDef*)`, `SDMMC_ConfigData(SDMMC_DataInitTypeDef*)` and CMSIS/LL IDMA/FIFO/status/interrupt primitives to execute exactly the backend plan. The command DTO's Argument/CmdIndex/Response/WaitForInterrupt/CPSM and data DTO's timeout/length/block-size/direction/mode/DPSM are real native fields. Source clock and negotiated divider/width come from the typed bus-settings plan, not HAL's independent card discovery.

Do not call HAL_SD_Init/InitCard/ReadBlocks_DMA or vendor CmdReadSingleBlock helpers behind a typed plan that already supplies that command. Do not use HAL_SD_IRQHandler's state machine without its expected HAL protocol context. The thin H723 IRQ adapter reads/acks the actual LL status into the existing typed backend's fixed ingress/marker path. A command-only PIO/IRQ plan, metadata transfer and sector IDMA plan retain their separately selected modes. Short metadata receive restrictions must be supported by a real selected hardware path or rejected as a capability; no implicit switch of the agreed phase mode. A stop request stops the actual host execution under the existing contract; a card CMD12/recovery sequence is issued only by the one protocol owner, not invented again by the backend.

Other families make the same layer test against their real HAL call graph before forwarding. UART/SPI/FDCAN transfer primitives may be useful at the existing backend boundary if their start/abort/callback semantics are mapped; an API is not chosen merely because its name resembles the common operation. This chooses existing vendor LL functions where the full HAL driver owns a higher protocol layer; it does not reimplement the vendor register library in common code.

### D.4.1 未发布ADD失败：卡侧恢复证明与独立metadata收尾

本轮选中3.3V SD Memory，不扩到SDIO/MMC/UHS；不增加public/backend ops。

**不能以CMD0无响应发送完成、shutdown返回OK或apply_bus_settings成功单独证明卡恢复。** 正常Probe已经识别卡，但card/BLOCK的ADD因资源/报告预留失败时：

1. 同一已接纳Probe Request保留原marker、source host/Session/frame和recovery latch。关闭新启动；已有command/data/DMA必须operation_complete与hardware_quiesced均确认，归还mapping/channel/借用及回调；不先terminal Probe再穿过关闭gate申请新Request。恢复命令沿现有backend.start/request_stop，不增第二请求池。
2. 确认当前CMD/clock线路仍可工作后用原路由发送无数据CMD0，必须观察operation_complete和hardware_quiesced，包含SD要求的无响应命令尾随时钟；它只证明host路径静止。
3. 不在CMD0与host重配之间发送其它卡命令；设置3.3V/1bit/identification，requested clock>0且≤400kHz；apply_bus_settings真实观察电压/位宽/timing精确相符，实际clock非零且≤requested。
4. 卡侧证明：若本次Probe已证明支持CMD8，必须新收到有效CMD8 R7、电压与check pattern相符，作为Idle状态见证；若先前识别为合法SDv1（不支持CMD8），发送RCA0的CMD55取得有效APP_CMD，再发送**voltage-window参数0的ACMD41 OCR inquiry**，取得有效R3、支持3.3V窗口；该inquiry不启动初始化且卡仍Idle。超时、错R7/OCR、换generation、inactive等都不是恢复证明。协议依据为SD Association Simplified v7.10 §4.2/4.3/4.8。
5. 硬件静止/卡见证/SD资源全归还后，才能清未发布card/protocol与host execution scratch。保留source epoch与controller identity；源状态允许“Ready host+卡物理存在，但无已发布media child/无active data path”，不能假报卡已拔出。

#### D.4.1.1 report槽、独立metadata寿命与保留代容量

source未改变且没有额外retired frame时，source report加unpublished attached ADD report已可占满 `Reports=Frames=2`；先丢弃失败stage才可复用空出的report槽完成恢复证明。source已改变则另按下述真实retained owner数计容量，不承诺所有source-change场景两个槽均能立即推进。不新增report池或无预算槽、不覆盖active/candidate report；将未发布stage丢弃与最终gate重开分为同一transition内两次证明。

恢复证明是私有token，不由调用者传裸bool断言。命令恢复与本地清理阶段由原Probe执行记录持有；在下文的安全handoff点移入**既有host/controller记录内嵌的唯一有界recovery字段**，其所有权独立于Request，不能等Request Release再回收。该字段持有host完整身份、精确card/BLOCK完整ID/generation及父链、原source epoch与Probe ID标量、media generation/latch序号、真实硬件/borrow/callback/registration事实及清理完成位；需要时持comparison_source引用，但不永久保留旧execution report。`proof_kind`只取 `SD_RESET_WITNESSED=1`（本节前述第1–4步卡侧见证）或 `MEDIA_PHYSICALLY_LOST=2`（[core04 §7.6](../core/04-runtime-compat-diagnostics.md)完整身份loss证据，**不表示卡恢复**）；loss只能将1升级为2。元数据proof的最终寿命是recovery record安全完成，不是原Probe terminal/Release；无proof池或第二配置图。

私有publisher helper及opaque proof的精确声明唯一见[core02 §9.3.2](../core/02-device-namespace.md)；proof是上段既有记录的受控视图。`os_typed_registry_private_stage_discard` 使用下述同source/pair证明：


affected_count必须2，数组顺序为card、BLOCK（销毁反序BLOCK→card），必须精确匹配当前唯一未提交DYNAMIC_ADD transition及proof中的完整ID/generation/source frame/host/父链，不接受任意subset/superset、REMOVE、BOOT、已Commit或其它source。proof1要求本次卡见证与quiesce/资源归还；proof2要求本次physical-loss证据与真实quiesce/资源归还，但不要求缺席卡的响应，也不设置hardware_restored。两者都复核无candidate backend访问/registration窗口/borrow或callback阻塞。证据未齐返回Busy保留，identity/owner/类型不符InvalidArgument/ConfigConflict零释放。本地cleanup期间原Probe不得还有指向被丢context的执行引用；清理完成后必须按下段terminal/drain原Probe，不能保留非terminal Probe等待后续publication。

函数只撤该transition的未发布stage/build、stage自身持有的candidate report/context/snapshot引用，并标该项stage_discarded；**不drop transition/source frame、不打开任何gate、不自行dynamic node discard**。Busy保留所有未释放所有权及完成位，原worker同token重试；已成功释放项不重复退引用。后续重复调用仅在同一仍活transition与匹配pair下幂等成功；source改变或transition结束则stale失败。若stage根本未创建，在同一活未提交transition且全部前提成立时只记stage_discarded成功。关闭gate期间新操作仍不得进入。

成功后调用者释放其独立candidate-report引用，再按BLOCK→card检查结果discard INITIALIZING nodes，Busy保留本次cleanup游标/pair/context，不能丢身份；本次cleanup只归还本stage/caller的report引用；独立Session等真实owner是否仍占旧report，另按下述保留代容量规则核对。若尚未创建private transition：原host latch owner按同一proof核前提，先结束registration窗口，按已有build-discard释放其stage/build，再释放调用者candidate report，再checked BLOCK→card discard；**不调用要求活transition的stage_discard**，source host recovery latch仍保持新媒体启动关闭。无论哪一分支，逐项stage_disposed/report_ref_dropped/block_discarded/card_discarded位只在该步成功后置位，Busy/错误保留未完成位与引用，同一owner原地重试，不二次析构。

**普通Request寿命的强制handoff点：** 最后可能的恢复命令结束、真实hardware/borrow/producer/callback安全证据齐备、上述stage/caller-report/pair本地清理全部完成后，先将proof、latch所有权及清理完成位复制/转移至host内嵌recovery record，取得下述独立metadata lifetime pin，再冻结原Probe的失败结果并发布**唯一FAIL terminal**。原Probe的可靠completion/订阅接收者按core05正常派发并drain；**在Probe terminal与全部可靠receiver/callback drain前，不开始host-affecting truthful publication，也不等待占唯一槽的host-changing事务完成。** 原Probe的控制guard、硬件producer、borrow/mapping及execution引用按普通core05终态drain顺序归还，不引入“忽略我这个Request”的屏障例外。Request可由应用保留查询冻结结果或Release，均不拥有/释放独立recovery record，不会重调callback，也不会因metadata后续错误改写已冻结的原失败。

handoff后recovery record严格为**元数据工作**：只可Observe、比较、publisher/服务结算、Finish及清latch；不能再发SD命令/访问payload，不能RequestSchedule(old marker)，不能重用旧Request控制guard，不能借新Request完成后台恢复。若未来确需新硬件命令只能由当前真实host的正常新操作按公开准入开始；本record无此权限。原Probe terminal前若实际命令/borrow/callback仍未安全结束则仍保留正常Request blocker，这是实际安全等待，不是metadata循环。

独立寿命精确由既有host record的metadata pin维护：pin保护host media锁/latch、selected永久ops/context身份及该record本身到recovery_done；proof里的未发布card/BLOCK只留已冻结身份/结果标量，pair已discard后无悬空context指针。metadata阶段不持active-control/producer/Request计数，不占DMA或运行资源lease。Session Close仍必须正常等Probe terminal/receiver drain，此后可以完成I/O关闭；host/backend最终context销毁/retire在metadata pin未释放时Busy并保留既有retire owner，但这个被动寿命pin**不是**platform affected-operation drain条件，不能阻止另一已真实quiesce的事务提交/替换旧binding。旧context仅作为安全元数据对象保活，事务可停止/重配其硬件；continuation发现host换代就只结算旧record，不访问新context。metadata pin最后释放有完成位，不与Session/Request管理引用混算。

continuation调度归原有coordinator/producer的持久pending工作机制，host字段精确定义 `pending/queued/claimed`：handoff在host短锁置pending并置queued后触发现有coordinator wake；worker claim同锁从queued转claimed，单host同时最多一个claimed。worker退出前清claimed：已完成则清pending；Busy/尚缺receiver-drain/等其它transition则pending保持、仅在未queued时重新置queued并由原有事件或既有退避timer唤醒，不能忙等或依赖调用者重试。loss/source事件只更新同一record的序号和pending、合并唤醒，不追加第二记录/新线程/新队列池。原Probe terminal/Request Release都不得清pending；可靠接收者drain通知也通过这一既有wake触发元数据继续。每次执行先读完成位，已完成步骤不重做。

record至少保存以下事实位，均只在实际成功后前进：`hardware_done, local_cleanup_done, probe_terminal, receivers_drained, old_execution_dropped, comparison_pinned, prepared, staged, committed, finished, latch_released, metadata_pin_released`。原有`stage_disposed/report_ref_dropped/block_discarded/card_discarded`仍独立；prepared/staged/committed只指后续实际状态发布，不能从Probe terminal推测。完成条件是finished或合法scoped-abort/latch-only结算完成、latch_released且所有自身临时report/frame/context pins归还；最后清pending、释放metadata pin。非可重试错误保留有界fault记录及未释放引用，由同一现有owner诊断/既有处理继续，不假装完成。

**旧execution/source pin释放与保留代容量：** handoff后原Probe一旦terminal且可靠receiver drain，只释放本Request/recovery record自己已不再执行的旧execution/plan/source-frame/report pins；冻结Request结果保留查询所需标量，不为仍未Release的结果handle额外保活旧report。若metadata还需比较源，则先按完整host身份/generation、defaults、parent/resources、transport及actual兼容规则pin当前comparison frame，随后drop过时comparison_source和本record重复old-source引用；保留原source epoch/身份/失败为标量历史。若本record拥有活transition，其source pin继续由该transition合法拥有，不能提前drop；有活唯一transition时不存在无关publication越过其source的情况。

**原始host Session S仍是独立合法owner。** S在A上Open后，A→兼容B publication不改变S的原epoch、冻结DeviceRecord/map/interfaces/defaults/binding寿命；Probe terminal/Request Release或本record repinB均不Close、Release、detach或rebase S。S及其Query/view/binding引用、ReportAcquire reader、graph/service/cookie与其它正常owner只按各自原合同真正drain后归还，不能借恢复清理偷减这些引用。

因此无transition而A已被B替代时，drop本record/Request旧A引用后，**只有所有真实A owner均已结束，包括原host Session S及其接口/绑定等引用**，A才可退役。在此条件成立时只剩B占用，两个槽仍可fresh Observe并结算；如果S或其它owner仍保留A，则R至少1，A和B占满F=Reports=2，本record保持metadata pending/latch、按现有coordinator wake/退避返回或进度Busy，等真实owner安全结束或既有预算容量可用。原Probe早已冻结FAIL且receiver drain，不再terminal/回调；这是合法配置容量等待，不是active Request循环或释放S的授权。

容量严格引用core02 §9.3：有R个pinned retired frame时新publication所选包络必须满足 `F >= R + 2`、`Platform.Reports >= F`。Host P5根据产品声明允许同时保留的Session/Query/view/binding/report/graph/service等owner计算selected retained envelope及其峰值。若产品要求A→B后**S继续Open时仍可完成这次恢复**，该包络R≥1，须派生F/Reports≥3；这是该选定包络的既有池容量结果，不是全局最小值、不另设第三report池、不自动增长或fallback分配。F=2的产品可在上述真实retained条件下等待；source不变A+failed stage/fresh report且无其它retired代时仍只需两个槽。

按上述真实owner/容量规则存在空report槽后才以**本次真实Observe**收新epoch0 report，按现有语义字段比较器验证与pinned source actual report content_equal，不按struct bytes、desired配置或历史report冒充。相容finalize分支在比较后释放该临时report；不相容、需D.4.1.2 truthful publication时保留这一份fresh report作actual_candidate，不释放后再引用，也不另申请超出既有selected容量的槽。正常reset恢复且相等时，明确分成两种最终结算，不能混用：

- **已有匹配活transition：** 在原Probe已经FAIL terminal/receiver drain且独立metadata record接管后，在唯一coordinator序列化区与host media短锁下重核当前source frame/epoch、host完整身份、media/latch序号及proof，调用既有 `os_typed_registry_private_abort(expected_source, pair, 2, true)`。它可接受stage已disposed，但仅解除该匹配transition的gate/drop其引用。随后该record owner清自己的恢复结构latch并归还metadata pins，不发布第二Probe终态。media lock不跨hook/Observe/等待；Core最后gate修改和host latch清理由同一owner的无等待提交步骤串行完成，期间loss通知只能升级loss_pending、不能被清掉。
- **从未创建transition：** 在相同terminal/drain/handoff前提下做fresh Observe/equality及source/host/media复核，由原host metadata record owner只清自己的source-bound recovery结构latch、归还pins；不调用Core abort，不构造一个只为abort的假transition，不drop不属于自己的Core gate，不再次terminal Probe。latch清除与loss/source检查在原host media锁和coordinator序列化区的同一无等待提交点完成。loss先发生则转D.4.1.2，不清loss事实；loss后发生则其新序号由正常media事件工作项接管。

无transition时source可以因无关设备publication改变：先释放本次临时report，由已经接管的metadata record取得当前frame并按core02兼容规则核同一host完整身份/generation、defaults、parent/resources及selected transport/actual要求未变，才把comparison_source pin换为当前frame、归还过时frame/report并重新Observe/比较；原接纳Probe身份/epoch/失败标量不改。若当下另有transition，**先完成上述本地cleanup/handoff及原Probe FAIL terminal/receiver drain**，再由metadata pending记录等待，不竞争打开对方gate。对方收到的是真实硬件静止、Request Terminal和callback已drain事实；本record以后没有旧硬件命令权限，其被动context pin不计为新的active blocker。若当前host不兼容则保持结构latch及必要metadata引用，按D.4.1.2只处理实际匹配身份，不能宣称旧host复活。

Observe/normalize失败或任一复核失配均保留独立metadata owner/latch及必要comparison/transition引用；普通report分配失败仍可重试而不追加槽。比较不相等不是恢复成功，依D.4.1.2在同一owner下发布真实host状态；不把它误报成永久等卡响应。原Probe在handoff时已冻结业务首因并唯一FAIL terminal，清理/host fault后续另记诊断，不改原结果或再发callback；无路径将原ADD失败改成Probe成功。

#### D.4.1.2 Physical loss中断未发布ADD的同owner收尾

物理丢失先在原host媒体锁更新loss/latch序号并使确切generation不再启动，沿[core04 §7.6](../core/04-runtime-compat-diagnostics.md)取得真实loss evidence；原Probe owner转 `proof_kind=MEDIA_PHYSICALLY_LOST`，终止恢复命令并取得实际command/data/DMA/borrow/callback安全drain。**缺卡响应本身不阻塞元数据回收，硬件仍未静止才可Busy。** 四个位置分别处理：

| loss位置 | 唯一owner与处理 |
|---|---|
| ADD transition尚未创建 | 原host latch owner按proof2结束registration、build-discard、释放caller report、checked BLOCK→card INITIALIZING discard；不调用scoped stage helper/abort，不给这对未发布ID发Removed事件。然后执行下述fresh Observe结算 |
| 匹配ADD transition/stage仍活 | 原coordinator保留同一关闭gate的transition，以proof2调用**同一个**stage_discard；撤stage/backend refs/report后释放caller report，再checked reverse pair discard。绝不申请第二transition，不将INITIALIZING pair送published REMOVE |
| stage已disposed、pair cleanup或fresh Observe期间 | loss只升级原proof/latch并撤销尚未提交的reset-compatible判断；沿已有完成位补完剩余pair cleanup，不重复drop report/context。保持原transition或原host latch，继续fresh Observe |
| ADD已经Commit | 这对身份已发布，不能stage_discard/abort/INITIALIZING discard。先对实际硬件/borrow/callback完成普通安全停止；原Probe若尚未terminal，冻结本次loss失败并唯一FAIL terminal、可靠receiver drain；若已成功terminal则保留该历史成功，不回写结果或二次回调。之后按已发布ADD实际状态续其同一transition service handoff/Finish（loss gate仍关着、不能再发Ready），再由既有普通published DYNAMIC_REMOVE进入core04 §7.6。这是普通Request/发布REMOVE寿命，不使用未发布pair-cleanup或drain豁免。只有published REMOVE可发该对ID的Removed事件。Finish失败保留已发布token重试，不并发起REMOVE |

前三种情况清理完成后没有card/BLOCK对外身份，source拓扑本来就没有这两子；不会制造虚构Removed事件。原loss generation始终不再允许启动。只有stage和caller report引用释放、pair安全discard后，且D.4.1.1真实retained-owner容量规则确认既有池有空槽，才fresh Observe真实host/平台状态；不足则metadata pending/Busy，不能凭已丢stage推断旧Session也已归还。若Observe证明source actual report语义相等、host实际Ready且无active data path/source媒体子，且完整source/host/loss序号复核成立：

- 有活transition可调用原scoped abort；这里true仅表示**source host+无已发布媒体子**的实际状态相容，绝不表示缺席卡已恢复。proof2与loss latch继续禁止旧media，最后只清recovery结构latch，保留媒体absence/新generation约束。
- 无transition则原host metadata record owner原子完成同样复核后清recovery结构latch，保留loss事实与旧generation失效；不调用abort。两分支此前均已完成本地cleanup→metadata handoff→原Probe FAIL terminal/receiver drain，此处不再发第二终态。

若actual host/source状态不能证明相容，使用[core02 §9.3.2](../core/02-device-namespace.md)定义的唯一私有 `os_typed_registry_private_add_recovery_publish` 结算入口：


该函数仅由已经独立接管的host/coordinator metadata record调用；进入前必须 `local_cleanup_done && probe_terminal && receivers_drained`，不豁免普通affected-Request屏障。首次未Commit调用的actual_candidate为本次fresh Observe的epoch0报告，调用者保持一个引用至函数确认是否接管，失败不偷走该引用。proof精确含原未发布pair及已完成cleanup位（两个ID即使已discard仍保留历史身份），核原host和comparison_source完整身份。若已有原未提交ADD transition，**原地转换其私有purpose为DYNAMIC_ADD_RECOVERY**，沿原唯一publisher stage/Prepare→Commit→Finish，不丢/重分配transition，不开放gate；旧ADD stage必须已disposed、pair discard完成、报告槽已空出。若原来没有transition，本入口才按expected_source创建一个真实的host actual-state publication transition并关受影响gate；这是为发布真实状态的正常事务，不是为调用abort而捏造token。唯一slot被别人占时Busy，metadata record pending/latch与仍需report所有权保持；同一owner在对方结束后按最新current host身份revalidate，未Commit分支必要时释放过期fresh report后重新Observe，不反用旧硬件/旧Request。

purpose DYNAMIC_ADD_RECOVERY是既有stage_kind的一个**私有受控值**，仅表示这次失败ADD的host状态收尾，不新增public API/action/wire字段。candidate frame复用comparison_source canonical/topology、**不包含从未发布的pair**；actual report全量同源独占。host行只有完整actual/backend/协议静止事实都满足当前source初始化要求时才Ready，否则保持同一host身份并标FAILED/Unavailable、保存真实首因。其它设备行按source与新actual的既有兼容规则核，实际要求变化的行纳入原transition影响闭包、关gate并按core02/core04安全drain/结算，不能直接保留假Ready；未影响行继续原兼容执行合同。扩大闭包使用同一transition的已预算affected容量，超过上限在Commit前NoMemory且保留关闭gate/引用。Observe无法生成可信报告或仍有真实硬件/服务访问，则Busy/原失败保留，不能编造可发布状态。

函数内部必须保留prepared/staged/committed/finished完成位和publication result：Commit前Busy保留原transition及report slot供继续；**已Commit后**record以stored transition/publication result继续同一调用，actual_candidate必须NULL、expected_source/proof按stored交易核，直接续service commit/Finish，不fresh Observe、不再分配report、不再stage/Commit第二epoch、不重复destroy。成功只有原publisher完成actual状态发布和Finish安全屏障后返回；metadata record owner据out有效epoch在自己的media锁内清本次recovery结构latch、按完成位归还comparison/report/metadata pins，保留loss与旧generation失效。Probe早已唯一FAIL terminal，此处不再terminal/回调。服务cookie、旧frame、backend/context引用仍按[core04 §7.6](../core/04-runtime-compat-diagnostics.md)/Core既有owner寿命；损坏host的FAILED gate不会因结构latch清除变Ready。

source在无transition分支改变时，只允许D.4.1.1完整兼容repin后更新comparison_source、drop过时旧frame/report并重新Observe；不兼容/当前host换代时metadata阶段本来就不能再发命令，也不能替当前新host声明Ready/Failed。原host仍以同一完整身份存在且本次实际问题确实属于它时才运行上述actual-state发布；原host已不在current topology则只清自己的旧generation结构latch/被动pins，记录已superseded完成，不改新host state/latch。原Probe在进入此阶段前已terminal/drain，不保留过时execution/sourceReport阻塞新的比较槽，不把别的transition当自己的token。

普通published REMOVE仍归core04 §7.6：REMOVE已Commit则继续其service handoff/Finish；Finish失败保留已发布token重试。旧BLOCK被动Session/FD/dirty不是硬件访问blocker，真正in-flight/borrow/callback始终必须drain。此处未发布pair的metadata discard与保留dirty的mount数据放弃完全不同，不新增dirty discard/自动remount功能。

### D.5 确定验收（交付后执行；本轮未执行）

- **A 接纳/输出**：逐一调用D.3每入口的合法输入与不合法ABI/范围/权限；正常返回对应快照/操作结果，不合法输入不改查询out、不启动硬件；Submit拒绝out为空、零callback。填满各pool后再调用，核对NoMemory/Busy及全部原记录不变。
- **B 正常/失败进度**：D.4正常序列逐步注入报告；在每个硬件/父步骤之前拒绝、步骤中失败、步骤后失败，分别核对已确认前缀、未知范围和未触及尾部；TX成功必须满足本family线路/持久边界。RX用尾部哨兵检查仅有效区可见。
- **C 竞争/关闭**：在接纳前、排队、start、最终IRQ、copyback、callback运行中分别注入Cancel、deadline、Close、移除；接纳后仅一个terminal/每receipt一次，拒绝零callback。故意保持callback/lease/父请求不drain使Close超时，确认backing/context未释放；解除阻塞后重复Close成功。
- **D 配置/查询/注册**：两owner竞争、配置与Submit/Close并发、实际配置观察失配、恢复失败；失败不发布假Ready/新epoch，读接口仍返回最后合法或明确Unavailable快照。重复注册/错family/缺op拒绝；控制guard留到真实静止。
- **E 下层契约与资源**：为D.3每个backend op/report分别验证正常、立即拒绝、重复报告/旧marker、无静止证据四路径；固定DMA下用不可达buffer、bounce耗尽、channel忙验证明确失败/等待且零PIO fallback。ISR入口不分配、不回调，可靠完成槽满时不丢已接纳终态。


## 通用上层与OS消费者交付边界

本family在被应用选中时，其改造同时遵守[迁移契约](../implementation/03-driver-consumer-migration.md)及[参考索引](../implementation/04-migration-inventory.md)，闭合所选器件、协议中间层和OS/app消费者；不能只改控制器签名。模块owner复用原算法并迁typed接口/生命周期，Host/native同步交付；未选历史包不要求批量迁移。公共API仍唯一由本页定义。
