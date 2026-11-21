# MTD：原始闪存

> 客户工程当前只交付 UART。下文涉及的独立 W25Qxx 包、PC 样板和 hosted MTD 测试均已退出当前源码树，对应路径、命令和验证结果仅供回顾原阶段。

Contract version：1.0。状态：产品设计候选，尚未批准实施。

## Host具名endpoint到本专业的映射

公共Host签名及resource选择唯一归[Host §2/§4/§9.2](../tooling/01-host-platform-config-compiler.md)，本页只拥有专业输入/运行算法/能力与生命周期，不复制公共C#类型或root登记表。以下是全资源覆盖边界，不表示全部芯片/器件已支持；实际instance没有的资源不虚构：

Named part/region or typed package Add with offset/length/read-only options.

B actual SPI/QSPI/parallel parent, optional part reset/IRQ/power; inherited D/M or actual direct path.

Actual geometry/program/erase limits; sole physical layer mapping; no make-believe capacity.

Board只编写实际PCB/部件/source/线路与允许profile，产品Enable只记录该专业的合法业务选项，enabled集合才展开并合并完整共享闭包。配置字段分immutable fact、Board/package选择、product/runtime专业选项；变更phase由原owner规定。已批准ROOT/NESTED/NONE/runtime-only分类仍以[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)及本页默认recipe为准，不因Host endpoint存在创造新root或假adapter。Load纯验证；activation按实际reset/power/clock/pins/IRQ/DMA顺序prepare/apply/Observe，IRQ仅backend准备好后unmask。运行/重配/stop仍遵本页及core的实际quiesce、失败保留与反序释放，不允许HAL_OK代替Ready。

## 默认profile与GenericOpen初始化

分类与canonical投影见[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)，本页拥有专业验证及初始化recipe。本接口 profile按该唯一分类投影，不从当前schema遗漏推断支持范围。

普通MTD NONE，Open读取已启动实例的实际geometry；W25先验证P:1与父SpiTarget，设备启动的普通coordinator执行JEDEC并发布真实child状态；注册和首次Open不识别器件，Query不重复识别。

安装配置与执行运行操作分开；Query不重复初始化。全部必需默认/连接/transport/资源和配额须发布前验证完毕，不能以全零options试开，或在缺容量时静默补值。

## 类型和接口

公共 os_result/os_request/os_submit_options/os_deadline引用 core/01-c-api-contract.md 与 core/05-request-event-lifecycle.md。所有offset/length相对该MTD实例，partition转换由框架一次完成。

```c
typedef struct os_mtd_session os_mtd_session;
typedef struct {
  os_abi_header abi;
  uint32_t capability_mask;
  uint32_t max_transfer_bytes;
} os_mtd_caps;
typedef struct {
  uint64_t capacity_bytes;
  uint64_t erase_block_count;
  uint32_t erase_bytes;
  uint32_t program_bytes;
  uint32_t program_alignment_bytes;
  uint32_t program_page_bytes;
  uint32_t erased_byte_value;
} os_mtd_geometry;
typedef struct { uint64_t offset; uint32_t length; uint8_t *buffer; }
  os_mtd_read_description;
typedef struct { uint64_t offset; uint32_t length; const uint8_t *buffer; }
  os_mtd_program_description;
typedef struct { uint64_t first_block; uint64_t count; } os_mtd_erase_range;
typedef struct {
  os_completion_header completion;
  uint64_t completed_units;
  uint64_t uncertain_units;
  uint32_t unit_kind;
  uint32_t corrected_bit_count;
} os_mtd_progress;
typedef void (*os_mtd_completion)(void *context, os_request_id id,
  const os_mtd_progress *result);
os_result os_mtd_open(const char *path, uint32_t open_flags, os_mtd_session **out);
os_result os_mtd_get_caps(os_mtd_session *mtd, os_mtd_caps *out);
os_result os_mtd_get_geometry(os_mtd_session *mtd, os_mtd_geometry *out);
os_result os_mtd_read(os_mtd_session *mtd, const os_mtd_read_description *read,
  os_deadline deadline, os_mtd_progress *out);
os_result os_mtd_program(os_mtd_session *mtd, const os_mtd_program_description *program,
  os_deadline deadline, os_mtd_progress *out);
os_result os_mtd_erase(os_mtd_session *mtd, const os_mtd_erase_range *range,
  os_deadline deadline, os_mtd_progress *out);
os_result os_mtd_submit_read(os_mtd_session *mtd, const os_mtd_read_description *read,
  const os_submit_options *options, os_mtd_completion completion,
  void *context, os_request **out);
os_result os_mtd_submit_program(os_mtd_session *mtd,
  const os_mtd_program_description *program, const os_submit_options *options,
  os_mtd_completion completion, void *context, os_request **out);
os_result os_mtd_submit_erase(os_mtd_session *mtd,
  const os_mtd_erase_range *range, const os_submit_options *options,
  os_mtd_completion completion, void *context, os_request **out);
os_result os_mtd_sync(os_mtd_session *mtd, os_deadline deadline);
os_result os_mtd_query_bad_block(os_mtd_session *mtd,
  uint64_t erase_block, uint32_t *out_bad);
os_result os_mtd_mark_bad_block(os_mtd_session *mtd, uint64_t erase_block);
os_result os_mtd_request_get_result(os_request *request, os_mtd_progress *out);
os_result os_mtd_close(os_mtd_session *mtd, os_deadline deadline);
os_result os_mtd_release(os_mtd_session *mtd);
```

capability bits 0 program、1 erase、2 bad-block-query、3 bad-block-mark、4 ECC-report、5 sync、6 uniform-geometry。基线为uniform geometry；混合sector NOR以子region实例描述，禁止返回错误的统一erase尺寸。unit_kind=1 byte（read/program）、2 erase-block（erase）。ECC corrected count为本请求已纠正bit数量；无精度能力时0不表示无纠错，capability区分。erased_byte_value范围0..255。

program_bytes是一次原子编程粒度的业务约束，不保证掉电原子；alignment是offset/length合法粒度，均非0。erase_bytes非0，capacity为erase_bytes×block_count；所有乘加checked。read长度1..max；program还满足offset、length对齐和页面边界限制（框架按geometry/后端page限制分段）；buffer长度由length给出，零长度拒绝。不在此API自动erase或读改写，以免破坏相邻数据；未擦除目标的可编程位转换约束由真实flash能力检查，后端检测违规返回领域错误。

## 数据完整性和生命周期

`program_page_bytes`单位byte，0表示没有page boundary限制；非0须为program_bytes及program_alignment_bytes的整数倍，并不小于两者。program_bytes为最小完整编程粒度，program_alignment_bytes为合法offset/length对齐，二者要求alignment为program_bytes整数倍。caps.max_transfer_bytes须至少alignment且为alignment整数倍。所有geometry在初始化时核验，不允许BSP藏一个只在内部知道的page限制。

框架按offset递进：remaining为剩余byte；page_remaining在page非0时为page-(offset%page)，否则remaining；chunk=min(remaining,page_remaining,max_transfer_bytes)，向下取alignment整数倍，chunk必须非0。每chunk独立发program并等待flash busy/完成，buffer推进chunk、offset checked加chunk；不能把跨page payload一次交给薄backend。页尾跨页合法请求因此拆成多个chunk，禁止NOR回卷。completed计已确认chunk连续前缀；故障chunk的真实未知范围计uncertain，后续未启动chunk不计完成或未知；取消在页间不撤销前页内容。

读结果completed byte为连续有效前缀；未校正ECC区域不标为有效。program completed byte仅计确认完成的完整编程粒度，uncertain表示可能已改变的后续范围；erase completed/uncertain按擦除块计。失败不假装回滚已编程/已擦除数据。query_bad_block输出0/1仅OK有效；不支持返回Unsupported。mark_bad_block是持久改变，限maintenance配置owner、设备无挂载消费者且无在途请求，重复mark可幂等成功；不能把偶发超时自动当坏块。

Sync是已接纳操作的顺序barrier，包括busy结束和后端声明持久边界；不能承诺文件系统一致性或多页事务原子。未知write-cache持久保证返回Unsupported。软件FTL/文件系统承担映射、磨损均衡、日志恢复和逻辑事务，不藏在薄BSP。

同设备program/erase串行，read与冲突范围串行；支持read-while-write能力需显式扩展，首版不默认开启。请求描述在Submit接纳时复制，TX/RX普通借用到terminal；同步返回即归还。erase无应用payload，但仍有唯一终态、可取消意图与真实quiesce。芯片擦除不可中断时Cancel只等busy结束，超时不释放在途资源。

```mermaid
flowchart LR
  F[FS/FTL] --> V[范围/编程/擦除粒度检查]
  V --> Q[共享顺序/barrier]
  Q --> E[prepare执行与flash busy]
  E --> R[完整有效进度与不确定范围]
```

## 设备树与BSP

binding `os,mtd-region-v1`：parent controller、region-offset-byte/length-byte（uint64）、read-only、program/erase几何能力引用、identity/aliases。片选、SPI/QSPI bus mode、clock/pin/DMA由控制器或芯片节点描述；capacity/型号可由静态芯片描述与实际识别核对，不能以DTS凭空扩大。NAND的bad-block/OOB/ECC geometry属于可选NAND binding，未实现不宣称NAND支持。NOR XIP/mapped view在QSPI模块规定，活跃执行/映射禁止这里擦写冲突区域。

BSP只执行实际读/program/erase、busy/status/ECC、quiesce并报告限制；框架负责范围、分段、buffer与状态。动态重配前flush/sync并freeze/unmount；无法安全停止返回Busy，不能强改闪存时序。预算为request和page工作池，无栈上大page缓存。

## 验收

STORAGE detail0x0301 uncorrectable ECC、0x0302 illegal program transition、0x0303 erase failure、0x0304 bad block、0x0305 program failure；operation0x0301 read、0x0302 program、0x0303 erase、0x0304 sync。Open的 `open_flags` 使用公共位，SHARED允许普通访问，CONFIG_OWNER取得maintenance权且不能与活跃挂载消费者冲突。COPY_TX仅SubmitProgram允许。backend plan的read/program offset和count单位byte，erase offset/count单位erase-block；sync无payload。ECC corrected count通过专业补充报告：

```c
os_result os_mtd_backend_report_ecc(os_descriptor_id device,
  os_request_id marker, uint32_t corrected_bits);
```

每marker仅一次总计报告，必须在operation complete之前，禁止把重复累计相加。

- offset越界、erase块溢出、program对齐错误拒绝；不能自动擦相邻页。
- ECC纠正与不可纠正范围区分，部分写/erase明确不可恢复区。
- 不可abort擦除期间Wait Timeout保留资源，最终completion一次。
- bad-block能力/maintenance权限、sync真实边界、挂载期切换Busy可证明。
- 单一partition转换与XIP冲突处理，无重复容量权威。

## 实施落点与专业 Backend 契约

头为 `include/nuttx/typed/mtd.h` 与 `include/nuttx/typed/backend/mtd.h`；框架实现 `drivers/typed/mtd/`；芯片实际操作放 `arch/<arch>/<chip>/typed/`，板级资源实例和连接放board目录。本页只规定合同；源码、生成头、构建和运行状态分别以独立证据为准。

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
  uint32_t unit_kind;
  uint64_t offset;
  uint64_t count;
  uint64_t chunk_serial;
} os_mtd_backend_plan;
 typedef struct {
  os_request_id marker;
  os_result status;
  uint64_t completed_units;
  uint64_t uncertain_units;
  uint32_t notice_kind;
  uint32_t unit_kind;
  uint64_t chunk_serial;
} os_mtd_backend_notice;
 typedef struct {
  os_abi_header abi;
  os_result (*describe)(void *context, os_mtd_caps *out);
  os_result (*initialize)(void *context, os_descriptor_id descriptor);
  os_result (*start)(void *context, const os_mtd_backend_plan *plan);
  os_result (*request_stop)(void *context, os_request_id marker);
  os_result (*get_geometry)(void *context, os_mtd_geometry *out);
  os_result (*query_bad_block)(void *context, uint64_t block, uint32_t *out_bad);
  os_result (*mark_bad_block)(void *context, uint64_t block);
  os_result (*shutdown)(void *context);
  void (*resume)(void *context, os_request_id marker);
} os_mtd_backend_ops;
 os_result os_mtd_backend_register(os_descriptor_id descriptor,
  const os_mtd_backend_ops *ops, void *context);
 os_result os_mtd_backend_report(os_descriptor_id descriptor,
  const os_mtd_backend_notice *notice);
 os_result os_mtd_backend_kick(os_descriptor_id child_descriptor,
  os_device_id expected_child_device,
  uint64_t expected_child_generation,
  os_epoch expected_request_epoch,
  os_request_id outer_marker);
 os_result os_mtd_backend_registration_identity(os_descriptor_id child_descriptor,
  uint32_t expected_binding_id, os_device_id *out_child_device,
  uint64_t *out_generation);
```

`os_mtd_backend_registration_identity`由schema生成到`<nuttx/typed/backend/mtd.h>`，只在Core唯一registration window内的普通注册线程调用。descriptor和expected_binding_id须非零、两个out指针须非NULL；MTD owner经Core私有registration info核descriptor所指family12/PRIMARY1及固定binding；成功才同时输出完整child DeviceId和非零generation，失败保持两个out原值，零硬件动作、零Owned引用。W25注册传binding`0x10000c01`并把这对输入型token保存在实例context，设备启动时交SPI backend SDK核现役child，不能仅凭重用的descriptor或启动后的active-only查询取得身份。该投影不开放Core私有头给树外包。

`os_mtd_backend_ops`由同一schema生成完整ABI 1.1，`resume`只追加在尾部；本轮所有MTD backend注册均要求`abi_major=1`、`abi_minor>=1`、`abi_size>=sizeof(完整1.1 ops)`，旧minor0或短尺寸返回`OS_VERSION_MISMATCH`，不作前缀复制。compiled FORWARDED binding还要求`resume!=NULL`，完整1.1物理MTD可`resume=NULL`，其余必需ops仍按专业能力核。family对**每个backend plan/chunk**只调用一次`start`；同一已接纳Public outer Request可由family在前chunk的notice2及真实quiesce notice3均到齐后，按下一`chunk_serial`再次调用`start`。MTD worker在engine确认原外层marker仍在途后以`void resume(context,marker)`续当前chunk，不在IRQ重入start；resume不能再次start当前chunk。已Public接纳后的resume没有“拒绝start”返回通道：内部失败冻结原业务错误与进度，安全收尾后用当前chunk的notice_kind=2报告业务结论，父Request、timer及worker真实静止后用同serial的notice_kind=3报告quiesce；无法证明安全则保留context/依赖、Close可Timeout。

`os_mtd_backend_kick`是生成到`<nuttx/typed/backend/mtd.h>`的backend-only入口，可从IRQ或普通线程调用，不执行SPI、等待、分配或应用回调。五个输入均须非零且指向同一仍在途FORWARDED操作，零/坏参数返回InvalidArgument；MTD owner先经Core以`outer_marker`和MTD family查Request并取得内部pin，Terminal/RELEASING/不存在返回NotFound，再以IRQ-safe短锁核descriptor、全宽child DeviceId、generation、**该Request自己pin的**execution epoch、marker、route及未退役context；身份/代次错返回Removed，不排程、不报notice。Core pin保护operation context至本次排程结束，所有出口归还pin；不持MTD锁嵌套获取Core锁。核对通过只合并原MTD worker/context的一位pending并唤醒现有typed engine，重复kick不生成第二工作或第二start。若交错后已非在途返回Removed；仍在途却排程失败属worker不变量故障，必须在受pin保护的operation context记首错、阻新写并登记IRQ-safe停止意图，唤醒原engine走可达安全恢复及真实notice2/3，不能丢掉唯一唤醒、忙转或伪造进度。树外包只include生成backend头，不include Core私有头。

ops注册表保持到adapter retire；raw context保持到所有plan/IRQ/报告及借用不再访问且一次性shutdown成功，FAILED启动清理可先消费context而adapter仍留旧frame。initialize消费已规范化descriptor ID，资源lease已由框架取得，不在backend重新解析DT。Start立即接纳或拒绝，不等待操作完成；失败须确认硬件从未访问payload，若已开始则必须走接纳/报告/停止契约。plan和有界packet表由框架保存到quiesce，后端不能保存caller临时描述指针。route=1 PIO、2 IRQ、3 DMA、4 FORWARDED；FORWARDED是下节定义的内部逻辑转发，不是Host传输模式。direction=0无数据、1 TX、2 RX。PIO/IRQ/FORWARDED使用cpu_bytes（无payload时NULL/length=0），FORWARDED不prepare DMA、不租硬件channel；DMA仅使用平台owner的os_dma_mapping_info中bus_address/length/master/path，dma字段非DMA时为零，不能把bus address强转CPU指针。report_epoch必须等于本次Request接纳所pin的兼容报告代；未接纳的新请求不得凭冻结的旧epoch启动，已接纳Request仍沿原代安全执行/停止/结算。

notice_kind=1 progress、2 operation-complete、3 hardware-quiesced；每个marker的累计进度单调且不超计划范围。Complete只提供业务完成证据，归还buffer仍需该buffer相关bus master/IRQ已经quiesced；可在一次实际硬件停止后依次上报两种notice，不能把HAL OK等同quiesce。request_stop OK仅接纳停止意图，必须报告quiesce；不支持立即abort也要在自然完成后报告。ISR report只写有界预留记录，不分配堆、不cache操作、不调用应用。框架拥有cache/copy-back、结果仲裁和唯一terminal，backend不销毁Request或lease。

MTD family是唯一外层分段owner：一个已接纳outer Request持原marker、payload借用和累计结果，同刻最多一个active chunk。read按max_transfer，program按page/max_transfer/alignment的本页公式，erase每次完整一个erase-block，sync只有一段；每段plan的offset/count/length_bytes/cpu_bytes只覆盖本chunk，marker/report_epoch/冻结route仍属于同一outer。W25一次`start`至多执行该页内program chunk或一个4KiB erase block；块内256B读回仅为验证，不另分public chunk。`abi.schema.json`在backend-only plan与notice尾部各生成`uint64_t chunk_serial`，public `mtd.h`不变；family按outer marker从1单调分配，溢出在下一chunk启动前失败。backend每条notice回显当前serial，completed_units/uncertain_units仍是整笔outer累计单位且只增当前已发chunk；family核单调、单位、边界与当前serial，旧/重复notice2/3不得结算新chunk。每chunk的2/3均到齐才可推进下一start，notice1不推进；失败/Cancel不发尾部、已确认前缀保留，unknown只含当前可能改变范围。第N>1个chunk的start若证实零payload/硬件访问而即时拒绝，family以本serial、原前缀及当前增量0结算**已接纳outer**，无需backend为未接纳chunk伪造notice2/3，也不回退Public Submit拒绝；已发生访问必须接纳并报真实2/3。外层仅一次terminal/callback。

Backend notice的unit_kind与本家族公共完成单位对应：SDMMC/block为完整block（1）；MTD为byte（1）或erase-block（2）；Ethernet为完整packet（1）；USB为byte（1）且iso各包另按plan packet表保留；Display为latch（1）或surface-idle（2）；Camera为完整frame（1）；Audio为完整sample-frame（1）。不可证实的进度不捏造。Display latch notice不能生成surface-idle；Camera/Audio一循环只能把已实际停止访问的buffer移交lease，producer用新的Free buffer重新start，避免持续DMA覆盖交付数据。

输出规则：能力输出由调用者提供abi容量/major；版本不符不改输出。专业typed Request GetResult校验公共family_operation，方法OK时交付terminal，其状态位于completion.result；Pending/Timeout保持out不变。同步数据操作交付完整terminal时返回该terminal结果，out.completion.result与其一致；同步参数/能力/接纳前失败遵循公共唯一权威：有效且版本兼容的专业out初始化为completion.request_id=0、completion.result=本次错误、所有有效量/lease为0或NULL，不保留上次进度；out自身指针/容量/版本不合法时不得写入。typed查询Pending/Timeout及其他方法失败仍保持out不变。Close与Release沿公共语义，查询不等待IRQ；阻塞方法仅线程上下文，callback只用非阻塞Submit/query/归还lease。


配置/enable/reset/halt等backend control hook由框架线程在资源与状态验证后调用，bool参数0/1；Busy保留现役状态，失败不得假装已配置。control hook OK只表示控制动作已完成；reset/stop若需要等待硬件静止，以专业report证明才通过生命周期屏障。禁用不主动回收AppLease。正常实例最终shutdown要等所有plan、IRQ、callback和lease不再访问；初始化失败的清理按下段即时试探、Busy保留并继续排空，不得强制消费context。describe/get_geometry只返回真实能力，不修改硬件；报告与DT冲突时不进入Ready。

初始化失败的W25 cleanup不得使typed engine retire等待未来期限：`ops.shutdown`在任何线程都只即时发一次必要Cancel、查父Request Terminal、以`os_request_wait_callbacks(deadline=0)`核drain、成功才Release，再以`os_spi_close(deadline=0)`/Release即时清父Session；未就绪返回Busy并保留父token、BORROW字节、Session/context及依赖，不PANIC、不早free。MTD adapter记`initialize_attempted`，即使`initialized=false`，retire仍走同一非阻塞shutdown检查；`cleanup_running`排除普通清理与retire并发。成功的raw backend shutdown**消费其context一次**：MTD family的单一`mtd_shutdown_once(adapter)`在排他声明下、短锁外调用raw ops，Busy不改context；OK后只访问仍存活adapter，置`shutdown_done`、清`context`/`initialized`，此后普通cleanup或retire均不得再以旧指针调用raw shutdown。retire只在helper已OK且无open/active/worker/IRQ访问时释放adapter；不加ABI字段、全局registry或第二管理队列。

`mtd_shutdown_once`的调用方先持adapter的`cleanup_running`或`retiring`排他；短锁见`shutdown_done`即跳过raw调用。raw OK后的W25 context已由backend自身释放，family只能写受同代frame pin保活的adapter，绝不再读raw指针；`initialize_attempted`只是历史/需清理提示，不能代替done位。注册失败且尚未把context交给adapter时，由包注册失败路径归还，不能借此helper双重释放。

普通配置owner在FAILED旧行仍属当前committed frame、移除尚未发布前，可调用MTD私有`os_result os_typed_mtd_cleanup_failed_device(os_descriptor_id descriptor, os_device_id expected_child_device, uint64_t expected_generation, os_deadline deadline);`。该入口pin同代frame，核descriptor/全宽ID/generation/family12/PRIMARY/FAILED，短锁取得`cleanup_running`，锁外重试同一非阻塞`mtd_shutdown_once`；Busy时普通线程以NuttX一tick `nxsig_nanosleep`（最多剩余时间）让出并受绝对deadline约束，Timeout保持旧FAILED实例和全部引用。清理OK后配置owner才提交既有移除/重配，待旧generation实际reap，再注册新generation重新INITIALIZING/JEDEC；retire见`shutdown_done`只作零资源核验并释放adapter，不重调已消费context。ISR/dispatcher/engine不能调用该有界管理入口。

## 外接W25Qxx包的Host与C接入契约

示例包的Host类型/工厂唯一见tooling/01 §5；它接收IDeviceRef<SpiTarget>，由应用具名创建独立MTD节点，控制器/CS/mode/rate由所选SPI target负责，不要求BSP含W25专用节点。W25Qxx包的MTD专业subbinding固定local_id=1（0x10000c01）、PRIMARY role、schema1.0；不是MTD全部设备通用型号表。其规范输入记录和已存在C adapter契约为：

```c
typedef struct {
  os_abi_header abi;
  uint32_t model; /* W25Q32JV=1，与包Host枚举同源 */
  uint32_t reserved;
} os_w25qxx_options; /* 16B align4；包输入default，非runtime ops */
os_result w25qxx_register_instance(os_descriptor_id descriptor,
    os_device_id spi_target, const os_w25qxx_options *options);
```

函数由包实现，生成胶水在registration window调用；只取得上述child token、注册该MTD的ops及有界实例context，并保存规范options副本、descriptor和完整spi_target，不在注册阶段开父Session或开始Flash I/O。spi_target是归一化后的完整身份，框架核对真实SPI target绑定，不能DeviceId截断。设备启动时先在同一现役状态链确认父target Core READY、全局gate及engine/dispatcher可用，再由配置owner按config1292 Configure/Observe确认专业`OS_SPI_STATE_READY`且frequency_valid=1；仅Core READY而专业STOPPED不得识别或发布child READY。普通coordinator线程用`os_spi_parent_open_for_child(descriptor, child_id, generation, spi_target, &parent, &epoch)`取得Owned SHARED父Session，再用backend-only `os_spi_parent_get_active_config`读取同次`observed+state`实际快照，核Mode0或3、8bit、MSB、实际频率正且不超过50MHz，并保存专业`config_epoch`；`out_execution_epoch`只是本次publication frame执行代，不与配置计数等同。每个新外层MTD操作重取该快照、核相同约束；若已观察的配置计数改变，拒绝新业务并停child重新验证，SHARED父Session不调用Configure。getter不给后续Submit配置租约；本软件fixture的唯一受信CONFIG_OWNER在child活跃期不重配，需要重配时先阻新业务、停child、排空父Request/回调/lease并关闭父子依赖，再Configure和重验JEDEC/配置后发布。产品须由既有DeviceTree affected闭包或同序协调另证，不能把普通Configure当成自动stop child。随后提交JEDEC `9F`并等待父Request terminal、WaitCallbacks、Release；不得在engine/dispatcher/ISR或持自旋锁时同步等待。识别与geometry核验成功后，由Core同一`BOOT_DEVICE_STATE_UPDATE` publisher把child从INITIALIZING发布READY；失败发布FAILED及真实reason，未安全静止的父链保留待恢复。产品启动配置owner及device-start胶水须另行交付；软件fixture可由普通main/coordinator手动配置和发布，不构成生产boot实现。寄存器命令、页边界、busy与erase处理由通用W25 C包持有，与厂商HAL无关。固定软件W25Q32JVSSIQ示例核JEDEC `EF 40 16`、4MiB、256B page和4KiB erase；`model=W25Q32JV=1`不自动覆盖其它后缀/JEDEC。包工厂加入options及parent依赖后，最终C/DTB/manifest同源对拍；本页只定义集成契约，不声称已经交付W25实现。


## 内部FORWARDED执行与父typed请求

`drivers/typed/mtd/private.h`有唯一普通coordinator入口`os_result os_typed_mtd_start_device(os_descriptor_id descriptor);`，非public/backend ABI。它pin当前committed frame，核descriptor的family12/PRIMARY、完整child DeviceId/generation、INITIALIZING状态及同代backend/context，adapter短锁排重和retire，放锁调`ops.initialize(context,descriptor)`，随后核真实caps/geometry并冻结；任何失败保存原首错及未安全清理的父链，不把旧身份标initialized。coordinator必须先证父Core及SPI专业READY、配置owner和全局gate/engine/dispatcher可用，成功才经既有`os_typed_registry_device_state_publish`发布child READY，失败以原因发布FAILED；发布前复核仍为同一child generation/INITIALIZING和当前兼容frame。注册及首次Open均零JEDEC，Open仅接受READY且initialized。产品自动启动胶水属后续生产gate，软件fixture的普通main可调用同一私有入口/真实publisher。

W25 `initialize`用实例context持固定JEDEC命令/RX BORROW字节及一个Owned父Request槽，普通coordinator以一次checked monotonic计算固定1秒绝对probe期限；取时失败在Submit前返回。用`os_spi_submit`的options.deadline及后续`os_request_wait`、`os_request_wait_callbacks`同一期限，不用同步`os_spi_transfer`的无限终态等待；接纳后Wait超时只发一次非阻塞Cancel并返回原Timeout。Terminal后取真实SPI结果，WaitCallbacks成功才Release；任何drain/Release/Close未安全完成时保留父token、buffer、Session及依赖，不PANIC、不发布READY。安全完成后再核实际配置/JEDEC与geometry；父专业STOPPED或错ID均发布FAILED。FAILED旧行不能原地变READY或靠Open隐式重试。

OS_MTD_ROUTE_FORWARDED=4只供已编译的逻辑MTD adapter（本例W25Qxx）使用；物理MTD backend仍使用原PIO/IRQ/DMA route。执行形态由compiled binding固定，不由应用或Host增加第四种传输模式；W25Qxx绑定明确为FORWARDED，缺少父SPI target/不相容绑定时拒绝初始化。framework给它原plan的cpu_bytes/length_bytes、offset/count/unit_kind及marker，dma全部为零；CPU指针保持原借用方向与有效范围，不反转DMA bus地址。

compiled route只取同代`os_platform_binding_entry.flags`的生成bit0 `OS_PLATFORM_BINDING_FLAG_FORWARDED=1u`：本W25包的`module.json.bindings[].executionRoute="FORWARDED"`由ModuleSdk/Host schema reader验证，仅在有parentFamilyId及`EXTERNAL_PARENT_OPTIONS_V1`的MTD binding合法，再由选中product extension与将来`BindingCatalogEmitter`投影同一个bit。未知flags位或reserved非0拒绝，flags0是物理binding；`resume!=NULL`只满足FORWARDED ops要求，不构成route判据。MTD register在registration window按已核binding取compiled row并冻结adapter->forwarded，后续每plan据此取FORWARDED或真实选定PIO/IRQ/DMA；W25 initialize须再核同一row的bit，缺bit/父不相容在READY前失败。本软件fixture只证物理父SPI的PIO，不由此声称IRQ/DMA通过。

W25Qxx只通过父SPI Session的typed Submit/控制API发送命令、数据及状态查询。SPI target按平台配置执行PIO/IRQ/DMA；只有SPI物理层为实际传输buffer调用prepare/map、D-cache/bounce和DMA channel lease。MTD逻辑层可用包预算内命令头/状态字节及专业staging，但不得为同次SPI传输重复prepare/cache/租channel。调用父API继续使用普通CPU buffer；框架自身COPY_TX得到的owned副本可借给父层，普通BORROW不因转发提前归还。每个新MTD/SPI Request的plan.report_epoch取其当前兼容execution frame；child发布READY或无关状态更新后，可继续使用同一父Session，不把启动Open输出的epoch误当后续事务固定epoch。MTD generation、父Session身份及各Request原代pin保留，平台switch必须覆盖整条依赖。

start只预留有界实例context/队列slot并排入现有worker后立即返回，不等待SPI、WIP或父callback；不在任务栈保存持久plan/命令buffer、不默认每设备一线程。context保存外层marker、不可变plan引用、当前阶段、有效/未知进度与本次已接纳父Request及callback关联；容量由包profile与产品Request预算限制。本例每个外层marker串行最多一个未drain父Request，下一项只在上一项terminal、全部callback/内部pin drain且Core backend receipt完成父Release后提交；无无界子请求队列。父SPI completion只复制结果并参与移交，不在dispatcher推进协议或直接Release。Submit返回端保存Owned handle与completion在同一W25短锁汇合，后到者取得handoff及receipt两份context保活、标记移交独占，放锁调用`os_backend_request_release_on_drain(&owned_parent,resume,context)`；移交期间Stop/Close/重配只记意图和阻新业务，任何W25路径不得读写、Cancel或Release同一parent字段，也不得回收context。成功后parent字段为NULL，Core在engine完成父Release后异步resume；失败parent字段不变、零receipt，由W25清移交标记并持原token安全处理。Core resume可以早于登记API返回：若标记尚在，只记receipt已到并归还receipt引用，返回端清标记后向原外层MTD worker排一次续步；否则resume在engine直接续步。两序都先核stop，不因Close竞争发下一业务写；context持有到resume完整返回。实际需阻塞的父控制/Close在普通可等待线程执行，engine与dispatcher不得同步等待，任何Core调用前均释放W25/provider/registry短锁。

start只有在尚未排入工作、未有任何父接纳且无后台访问时才能返回拒绝；框架仍按外层Public Submit是否已接纳履行唯一终态规则。排入成功后即使第一项父Submit拒绝，也走backend notice完成错误并确认静止，不能把已成功start改回未接纳。若后续子项失败，保存原业务错误与cleanup错误、已确认连续完成量/未知范围；已接纳父Request全部安全归还前不得销毁context或报告外层quiesced。不可把失败子项的未知写入算成完成，也不可丢弃此前成功页的进度。

request_stop仅原子记录停止意图、唤醒worker并返回接纳结果；停止启动新的业务program/erase/read子项。未移交的在途父Request可发非阻塞Cancel并等其Terminal/后台receipt安全归还；移交标记或Core已持token时不得再碰旧parent handle。取消与完成通过同一context状态仲裁，不重复report。允许继续执行确认安全所需的有限状态查询/停止步骤，不再发起新写入；已发出的Flash program/erase不可撤销，必须等待WIP结束或达到包定义的真实安全静止状态并保留故障依赖，不能用SPI DMA完成当Flash完成。安全无法证实时保留context/父Session/依赖并交恢复worker；Wait或Close超时不Release剩余对象。

W25的WIP BUSY轮询采用每有界在途operation context一只NuttX一次性watchdog，固定正`1` OS tick作为驱动节流策略，不是器件规定时间、Host字段或产品开关。只在前一父SPI Request已由Core receipt Release后arm，故等待tick时不占父transfer slot；先核`1 <= WDOG_MAX_DELAY`及该型号busy上限，不能把tPP/tSE当轮询周期。**outer deadline只由Core Request持有**；到期时engine登记stop intent并调MTD `request_stop`，W25在start/resume及新父业务Submit前核stop，不另从plan/context读取outer绝对期限，也不为此添加backend query或plan字段。stop与timer kick在同一W25 context仲裁；截止后只作已发Flash的有限安全WIP/读回收尾，不发新业务写。到期IRQ只用冻结的child descriptor/全宽ID/generation、Request epoch、outer marker调用`os_mtd_backend_kick`，记录结果并在最后一次context访问后归还本次timer引用；RDSR、WIP判断、新父Submit仅在原typed engine的MTD worker。timer arm前冻结token/arm序号并取得恰一份timer-owned context引用，ARMING至结算不可复写；`wd_start` callback可早于返回，IRQ若先运行只记完成并清一次引用，返回端不得重标或二次归还。Stop/Close先阻新写，ARMING只记cancel-after-start；其它状态放锁调用`wd_cancel`，其成功只证明仍active的timer已移除，可由取消方归还一次引用并kick安全收尾；非成功不等于callback已join，保留引用到IRQ最后访问完成。一次arm仅由明确未入队的start失败、成功取消active timer或IRQ末尾三者之一归还引用；外层notice3/free还须等timer、父receipt和worker全部drain。arm/kick故障冻结首错、当前可能改变单元标uncertain，阻新业务并走可达停止/恢复路径，不退成无间隔RDSR自旋或假quiesce。

同一arm的SMP/host早醒排序：operation context在同一W25短锁下维护arm serial/phase、`arm_call_inflight`及一位`resume_deferred`。IRQ持旧timer引用先用冻结的全宽token调用MTD kick；worker若在`IRQ_RUNNING`或`wd_start`尚未返回时先醒，只置deferred并退出，不重装同一watchdog或忙自排。IRQ在最后一次访问context时同锁复制serial、deferred及数字token，置`DONE`、结清旧arm引用；若start已返回且曾延期，放锁后仅用局部token补一次kick，之后IRQ不再读context。若callback早于`wd_start`返回，返回端由既有外层worker pin保活，清`arm_call_inflight`后同锁核`DONE+deferred`并在锁外补kick。两处与worker的`DONE`判定共用短锁；worker仅在同serial已DONE且start已返回时消费deferred并推进RDSR/下一arm，旧重复kick由现有MTD pending位合并，不额外发SPI。deferred未被worker消费前，Stop/Close不得报notice3或释放context。host watchdog seam须同步已出队callback与同一watchdog的重用，不能让回调继续访问已释放内存。

FORWARDED的notice_kind=3（既有hardware-quiesced名称）意为所有父请求真实quiesced、父callback/内部pin和Core receipt已drain、父token已Release、timer IRQ/worker/staging不再访问本plan/payload；不表示该逻辑层自己拥有DMA硬件。notice_kind=2保留独立业务结果：成功program/erase/sync须满足原MTD WIP/持久性边界；取消/失败保留原结果与部分进度。`void resume`中的业务失败也须经notice2报告，不能当成新的start拒绝；同chunk_serial的notice2/3两项证据齐全只完成当前chunk；family随后按剩余/stop/错误决定下一chunk，所有chunk结束且真实静止后才由原Core发布唯一外层terminal、归还借用。父链清理错误不覆盖原操作失败，故障诊断保存cleanup状态。

验收：同一W25包在父SPI分别固定PIO/IRQ/DMA时都用CPU buffer提交，每段实际物理transfer的DMA准备/cache/channel仅SPI负责，逻辑层不重复；分段协议可依法产生多次SPI transfer及各自mapping；第一父Submit拒绝、后续父失败、取消/完成竞争、WIP等待及跨页部分成功均只有一个外层terminal；父callback仍在运行时外层不quiesced、不早还buffer；pool满不排入半任务、不泄漏父引用。


## 实施算法与逐入口覆盖（详细设计交付）

本节为前述契约的实施分解；只规定拟议源码、内部对象与验收，不表示代码或验证已交付。

### D.0 源码落点与接入边界

本轮直接阅读确认现有接入位置为`drivers/mtd/w25.c` 的w25_waitwritecomplete和页写/擦除调用、`include/nuttx/mtd/mtd.h`。旧SPI宏入口仅用于辨识协议落点；新包调用typed SPI。拟议实现文件位于本页既定`drivers/typed/mtd/`：`mtd_session.c`（geometry/maintenance）、`mtd_request.c`（page分段/Sync/进度）；包内`modules/drivers/w25qxx/native/w25qxx_typed.c`（FORWARDED worker与命令阶段）。公开/后端header沿用本页原路径；SoC-private落点为`modules/soc/st/stm32/h7/h723/native/typed/`下stm32_mtd_typed.c（仅物理片内MTD；W25不创建SoC专用MTD adapter）。board仅编译注册胶水与资源描述。启用family须接`drivers/typed/{Kconfig,Make.defs,CMakeLists.txt}`并并入`drivers/libdrivers`；交付由实际构建证据确认。旧字符/网络/块驱动不得与typed adapter同时拥有同一控制器IRQ、DMA和reset；编译选择/实例绑定在资源注册前拒绝重复owner。可复用寄存器辅助逻辑，不能将旧阻塞方法的返回值直接当异步quiesce。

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
| `os_mtd_open` | D-OPEN | A/D |
| `os_mtd_get_caps` | D-QUERY | A/D |
| `os_mtd_get_geometry` | D-QUERY | A/D |
| `os_mtd_read` | D-SYNC → D.4专业操作 | A/B/C/E |
| `os_mtd_program` | D-SYNC → D.4专业操作 | A/B/C/E |
| `os_mtd_erase` | D-SYNC → D.4专业操作 | A/B/C/E |
| `os_mtd_submit_read` | D-SUBMIT → D.4专业操作 | A/B/C/E |
| `os_mtd_submit_program` | D-SUBMIT → D.4专业操作 | A/B/C/E |
| `os_mtd_submit_erase` | D-SUBMIT → D.4专业操作 | A/B/C/E |
| `os_mtd_sync` | D-SYNC → D.4 SYNC | A/B/C/E |
| `os_mtd_query_bad_block` | D.4 BAD_BLOCK query | A/B/C/E |
| `os_mtd_mark_bad_block` | D.4 BAD_BLOCK mark | A/B/C/E |
| `os_mtd_request_get_result` | D-QUERY | A/D |
| `os_mtd_close` | D-CLOSE → D.4专业producer/父链屏障 | A/B/C/E |
| `os_mtd_release` | D-RELEASE | A/B/C/E |
| `os_mtd_backend_report_ecc` | D.4 READ/ECC；累计已纠正事实 | A/B/C/E |
| `os_mtd_backend_register` | D-REGISTER | A/D |
| `os_mtd_backend_kick` | IRQ-safe identity/pin校验 → 原worker续步排程；不执行协议 | A/C/E |
| `os_mtd_backend_report` | D-FINISH ingress → D.4专业事实处理 | A/B/C/E |
| `os_mtd_backend_registration_identity` | D-REGISTER窗口取得child全宽身份token | A/D |
| `w25qxx_register_instance` | D-REGISTER → W25 context预留并保存child token/父全宽ID；零父I/O | A/D |
| backend `ops.describe` | D-OPEN/D-REGISTER 能力快照校验 | B/D/E |
| backend `ops.initialize` | 设备启动时初始化；W25由普通coordinator在父双READY后识别，首次Open不调用JEDEC | B/D/E |
| backend `ops.start` | D-SUBMIT → D.4每chunk独立plan/start；同outer只一Request/terminal | B/D/E |
| backend `ops.request_stop` | D-FINISH停止意图，不代表静止 | B/D/E |
| backend `ops.resume` | 已接纳marker在engine续步；void结果由notice2/3结算 | B/C/E |
| backend `ops.get_geometry` | 设备启动时验证并冻结generation快照；D-OPEN只读已验证几何 | B/D/E |
| backend `ops.query_bad_block` | D.4 BAD_BLOCK query | B/D/E |
| backend `ops.mark_bad_block` | D.4 BAD_BLOCK mark | B/D/E |
| backend `ops.shutdown` | 正常D-CLOSE真实屏障；FAILED启动清理/engine retire仅即时试探，Busy保留context，成功由MTD adapter一次消费 | B/D/E |

### D.4 MTD页计划、W25父SPI和安全结算

MTD instance持串行操作序号/Sync watermark、geometry快照；R有当前offset/remaining/chunk、已确认连续量、当前可能变化范围。W25包context有固定命令头/状态字节、阶段、单一parent Request引用、parent callback receipt和WIP状态；均来自包pool，不能把局部命令数组借给异步SPI。

```text
PROGRAM: checked范围/粒度 → D-SUBMIT → 对remaining按本页page公式得chunk
 → 启动一个backend plan → 等本chunk业务完成及quiesce → completed += chunk
 → 停止意图则不启动下一chunk，否则推进offset；失败保留当前uncertain。
ERASE: 逐合法erase unit执行并等busy结束；只将已确认unit计completed。
READ: 已校正/有效连续前缀才完成；uncorrectable ECC处停止有效前缀。
W25_START: 有界context预留并入worker → 每阶段最多一个父SPI Request
 → READ: 指令+地址+RX为同一SPI事务跨segments保持CS
 → PROGRAM: WREN事务 → 确认WEL → 页指令+地址+TX一个保持CS事务
 → ERASE: WREN/WEL → 擦除命令事务
 → 每个父terminal后由Core backend receipt待callback/pin归零、原子Release并在engine续步，才下一个父项
 → PROGRAM/ERASE遇WIP BUSY时在父Release后arm固定1 tick watchdog，到期IRQ仅kick原worker
 → worker轮询状态WIP直到清零并检查失败状态 → 确認chunk完成。
W25_STOP: stop位阻后续业务项 → 未移交parent可Cancel；已移交等Core receipt完整drain
 → 若命令可能已写入Flash则仅继续有限安全状态查询；禁止下一页/擦除项
 → WIP安全边界和父引用全部归还 → 同chunk_serial的notice2 + notice3
 → family决定下一chunk或一次外层terminal；失败/Stop不发尾部。
SYNC: 在设备队列插入barrier → 前序全部业务完成且WIP清零/持久边界确认
 → 后续业务才越过barrier；不以SPI空闲替代Flash ready。
BAD_BLOCK: query先校验cap/索引再control guard调用；mark额外owner、无挂载及空队列
 → lower持久mark → 真实完成才更新快照；普通超时不自动mark。
```

状态查询有包指定的每型号busy上限；outer Request deadline由Core登记Timeout stop并经MTD `request_stop`传至W25，backend不独自读另一份deadline。停止后不继续新业务，仅作有限安全查询；型号busy上限到期也记录真实Timeout/unknown，不能无界轮询。无法证明Flash安全时进入故障保留状态，恢复worker持context/父Session；Close可超时但不能丢弃正在使用的命令buffer。NOR内部busy不再读取应用TX也不能假称本页成功；uncertain仅当前已可能触及chunk，后续未发chunk不算unknown。父Submit立即拒绝时该未启动子项零进度；父传输已发送部分页命令则按可证实可能变化范围记unknown，不能用SPI transferred全数代替program completed。

附加验收：跨页尾alignment计划无NOR回卷；第一父Submit拒绝、WREN成功后page失败、page成功而状态读失败、WIP超限分别核对不同完成/未知范围；取消页间无下一WREN；父callback持住时notice3禁止；父SPI DMA每次物理transfer仅一次prepare/finish，MTD层零DMA map/cache；Sync等待所有前序页busy而非仅最后SPI TC。

### D.5 确定验收（交付后执行；本轮未执行）

- **A 接纳/输出**：逐一调用D.3每入口的合法输入与不合法ABI/范围/权限；正常返回对应快照/操作结果，不合法输入不改查询out、不启动硬件；Submit拒绝out为空、零callback。填满各pool后再调用，核对NoMemory/Busy及全部原记录不变。
- **B 正常/失败进度**：D.4正常序列逐步注入报告；在每个硬件/父步骤之前拒绝、步骤中失败、步骤后失败，分别核对已确认前缀、未知范围和未触及尾部；TX成功必须满足本family线路/持久边界。RX用尾部哨兵检查仅有效区可见。
- **C 竞争/关闭**：在接纳前、排队、start、最终IRQ、copyback、callback运行中分别注入Cancel、deadline、Close、移除；接纳后仅一个terminal/每receipt一次，拒绝零callback。故意保持callback/lease/父请求不drain使Close超时，确认backing/context未释放；解除阻塞后重复Close成功。
- **D 配置/查询/注册**：两owner竞争、配置与Submit/Close并发、实际配置观察失配、恢复失败；失败不发布假Ready/新epoch，读接口仍返回最后合法或明确Unavailable快照。重复注册/错family/缺op拒绝；控制guard留到真实静止。
- **E 下层契约与资源**：为D.3每个backend op/report分别验证正常、立即拒绝、重复报告/旧marker、无静止证据四路径；固定DMA下用不可达buffer、bounce耗尽、channel忙验证明确失败/等待且零PIO fallback。ISR入口不分配、不回调，可靠完成槽满时不丢已接纳终态。

W25定点验收另核：父receipt在登记返回前/后与Stop/Close交错均只消费一次、释放一次、续步一次；kick错全宽身份/代次/marker拒绝、重复kick合并，合法在途排程故障走可达停止恢复；1 tick BUSY期间不占父SPI槽，watchdog早到/取消/IRQ竞争仅归还一次timer引用，IRQ只kick、engine才运行RDSR；notice2保留真实业务/uncertain结果，notice3等父receipt、timer与worker全drain。本段仍是完整交付验收条件；R5 W25七个hosted软件场景独立PASS仅覆盖其中实际断言，exact IRQ_RUNNING/deferred排列及目标/板级未证，最终独立整体review已APPROVE0，仅限上述有限hosted软件节点。


W25 primary `(family12,binding0x10000c01,PRIMARY)` 的父须为真实 SPI target `(family2,binding0x10000201,PRIMARY)`，target再指controller65538；不能以controller代target。数值与附件职责唯一见[SPI §9.0](spi.md)。

## 通用上层与OS消费者交付边界

本family在被应用选中时，其改造同时遵守[迁移契约](../implementation/03-driver-consumer-migration.md)及[参考索引](../implementation/04-migration-inventory.md)，闭合所选器件、协议中间层和OS/app消费者；不能只改控制器签名。模块owner复用原算法并迁typed接口/生命周期，Host/native同步交付；未选历史包不要求批量迁移。公共API仍唯一由本页定义。
