# 内存、总线主设备报告与 DMA 执行契约

Contract version：1.0。状态：产品设计候选，尚未批准实施。

只覆盖 OS/驱动 C 接口。公共 ABI、结果码、截止时间与 Request 生命周期以 [C ABI](../core/01-c-api-contract.md) 及核心生命周期文档为权威；设备树以 [平台描述](02-device-tree-dynamic-config.md) 为权威。

## 1. 职责和单一权威

BSP 报告真实资源并执行 cache、ordering、硬件启动/停止原语。OS 收集、核对、归一化、封存和发布报告；执行策略只读现役报告。DTS 是期望配置，BSP 是实际观察，二者分别保存，不能覆盖对方。报告矩阵回答谁能访问哪块内存；routing 回答谁能接受哪个外设 request；channel 是执行资源，三者不能混为一个 DMA 可用布尔值。

CPU0/CPU1、DMA1/2、MDMA、BDMA、SDMMC IDMA、MAC 等真实 bus master 分别报告；普通 channel 不生成新 master。首版提供连续仿射地址视图及分段视图，不设计通用 IOMMU。未知权限不是许可，未就绪 RAM 不是可分配内存。

## 2. 报告数据定义

下列声明位于 `include/nuttx/typed/memory.h`（调用方 `<nuttx/typed/memory.h>`）；ID 为本产品稳定身份，0 无效，数组顺序不是身份。固定宽字段采用 common ABI 对齐规则；每张表的记录版本由 report schema 管理。所有 offset/length 单位为 byte；物理及 master 地址为 uint64_t，转换为本机指针必须先确认可表示。

```c
typedef uint32_t os_memory_id;
typedef uint32_t os_backing_id;
typedef uint32_t os_master_id;
typedef uint32_t os_memory_view_id;
typedef uint32_t os_memory_domain_id;
typedef uint32_t os_cache_domain_id;
typedef uint32_t os_memory_hook_id;
typedef uint32_t os_transport_path_id;
typedef uint32_t os_reservation_id;

#define OS_MEM_READ       UINT32_C(1)
#define OS_MEM_WRITE      UINT32_C(2)
#define OS_MEM_EXECUTE    UINT32_C(4)
#define OS_MASTER_CPU     UINT32_C(1)
#define OS_MASTER_DMA     UINT32_C(2)
#define OS_MASTER_MDMA    UINT32_C(3)
#define OS_MASTER_IDMA    UINT32_C(4)
#define OS_MASTER_OTHER   UINT32_C(5)
#define OS_MEMORY_RAM     UINT32_C(1)
#define OS_MEMORY_ROM     UINT32_C(2)
#define OS_MEMORY_FLASH   UINT32_C(3)
#define OS_MEMORY_MMIO    UINT32_C(4)
#define OS_MEMORY_UNKNOWN UINT32_C(0)
#define OS_MEMORY_NOT_READY UINT32_C(1)
#define OS_MEMORY_READY   UINT32_C(2)
#define OS_MEMORY_LOST    UINT32_C(3)
#define OS_CACHE_NONE     UINT32_C(0)
#define OS_CACHE_WRITE_THROUGH UINT32_C(1)
#define OS_CACHE_WRITE_BACK UINT32_C(2)
#define OS_RES_CODE       UINT32_C(1)
#define OS_RES_STACK      UINT32_C(2)
#define OS_RES_HEAP       UINT32_C(3)
#define OS_RES_DMA_POOL   UINT32_C(4)
#define OS_RES_FIRMWARE   UINT32_C(5)

typedef struct {
  os_backing_id id;
  uint32_t kind;
  uint64_t physical_base, length;
  os_memory_domain_id domain_id;
  uint32_t readiness;
  uint32_t allocator_eligible;
  uint32_t source_node_id;
} os_memory_region_desc;
typedef struct {
  os_master_id id;
  uint32_t kind, instance;
  os_device_id controller_id;
  os_cache_domain_id coherent_domain_id; /* 0 means no coherent domain */
  uint32_t source_node_id;
} os_bus_master_desc;
typedef struct {
  os_memory_view_id id;
  os_backing_id backing_id;
  os_master_id master_id;
  uint64_t backing_offset, address_base, length;
} os_master_address_view;
typedef struct {
  os_master_id master_id;
  os_memory_view_id view_id;
  uint32_t access; /* explicit read/write/execute */
  uint32_t known;  /* 0: no conclusion; 1: observed capability */
} os_master_region_edge;
typedef struct {
  os_master_id cpu_id;
  os_memory_view_id view_id;
  uint64_t view_offset, length;
  uint32_t access, cache_mode, cache_line_bytes;
  uint32_t shareable;
  os_cache_domain_id cache_domain_id;
  os_memory_hook_id hook_id;
} os_cpu_memory_snapshot;
typedef struct {
  os_reservation_id id;
  os_backing_id backing_id;
  uint64_t offset, length;
  uint32_t purpose;
  os_device_id owner_id; /* 0: system */
} os_memory_reservation;
typedef struct {
  os_transport_path_id id;
  os_device_id device_id;
  os_master_id master_id;
  uint32_t direction_mask; /* TX=1 RX=2 */
  uint32_t width_mask; /* bit 0/1/2/3: 1/2/4/8 bytes */
  uint32_t address_alignment, length_granule;
  uint32_t maximum_bytes, burst_bytes, boundary_bytes; /* boundary 0: none */
  uint32_t route_id, channel_group_id;
  uint32_t supports_pio, supports_irq;
} os_transport_path_desc;
typedef struct {
  os_abi_header abi;
  uint16_t schema_major, schema_minor;
  uint32_t platform_id, boot_stage;
  const os_memory_region_desc *regions; uint32_t region_count;
  const os_bus_master_desc *masters; uint32_t master_count;
  const os_master_address_view *views; uint32_t view_count;
  const os_master_region_edge *edges; uint32_t edge_count;
  const os_cpu_memory_snapshot *cpu_state; uint32_t cpu_state_count;
  const os_memory_reservation *reservations; uint32_t reservation_count;
  const os_transport_path_desc *paths; uint32_t path_count;
} os_platform_report_view;
typedef struct os_platform_report os_platform_report;
typedef struct {
  uint32_t table_kind, record_index, field_id, reason;
  uint32_t source_node_id;
} os_report_error;

os_result bsp_collect_platform_report(uint32_t boot_stage,
                                     os_platform_report_view *out);
os_result os_platform_report_normalize(const os_platform_report_view *view,
                                      os_platform_report **out,
                                      os_report_error *error);
os_result os_platform_report_acquire(os_platform_report **out);
os_result os_platform_report_get_view(const os_platform_report *report,
                                     os_platform_report_view *out,
                                     uint64_t *out_epoch);
os_result os_platform_report_release(os_platform_report *report);
```

collector 返回 ROM/静态只读借用表，成功后直到 normalize 返回保持稳定；不 malloc、不猜测未知地址、不赋 epoch。`platform_id`为非零u32 **silicon能力catalog身份**，不等于platform02的资源`os_platform_id`、不由canonical u64 `product_id`截断。SoC/Board同源目标catalog投影Host/MCU期望ID；BSP只读取确实可运行观测的芯片标识/修订，按SoC规则验证再填report，未知/不兼容silicon拒绝。晶振/走线/无可读board revision由固定Board包/生产配置的静态约束核对并在capability-reference保留来源；有可读board ID才运行比较，不伪造板上感测。不能区分而能力不同的目标须拆静态生产约束或拒绝。normalize复制进OS有界工作区，输出owned、不可变epoch0 candidate，不发布、不改变硬件。Acquire从core02**同一publication frame**捕获现役report owned引用，GetView借用到Release；ReportAcquire单独取到旧报告仍可读其旧事实，但与另一独立registry调用合用前须核同epoch。epoch只由core02唯一publisher分配，不由BSP或report私锁伪造。

Boot CORE_CLOCKS的`SAFE_INTERNAL`阶段可先采/normalize一份epoch0**临时actual** report，只供经Core私有BootBegin token核准的Platform boot critical range/cache/master预检和执行；它不绑定active frame、不作为BootOnly最终候选，引用按candidate原有规则归还。完成CORE_CLOCKS且Observe实际clock后，必须重新collector/normalize受变更影响的memory/cache/master事实，**最终BootOnly actual**才交唯一core02 publication stage；不能把pre-clock临时report冒充最终Ready或猜非零epoch。选中memory hooks仍须在第一次临时normalize前注册并冻结；公共ReportAcquire只读已发布frame，不用临时报告绕过公开critical非零epoch门禁。



normalize 检查计数/乘加溢出、非空表、ID 唯一、引用完整、同一BackingID的owned offset/claim区间不冲突、view 完整落在 backing、CPU 区间无属性矛盾、cache line 为实际支持值、hooks 真实注册、reservations 不重复分配、路径可达与资源引用。合法别名映射同一 backing offset，cache/allocator 独占依据 backing 判断，不能按虚拟地址重复分配。分段 view 必须逐段证实。unknown 边可存在但不可执行；基础内部 RAM 不可安全表达时启动失败。失败 `*out=NULL`，error 定位首个问题，旧现役保持原样。

`os_platform_placement`是期望，`os_memory_reservation`是collector从真实linker code/stack/firmware及USR_HEAP/KMM/UMM占用观察所得actual；二者不能memcpy或按相同数字purpose直接比较。purpose只按语义映射：desired HEAP1→actual OS_RES_HEAP3，DMA_POOL2→OS_RES_DMA_POOL4，FIRMWARE_RESERVED3→按linker section选OS_RES_CODE1/OS_RES_FIRMWARE5，EARLY_ARENA4与SERVICE_BUFFER5→OS_RES_FIRMWARE5；actual OS_RES_STACK2是独占live claim，不能被desired固件区吞并。`os_platform_placement.owner_id=0`表示系统；非零值就是同一sealed snapshot内已选`os_platform_device.descriptor_id:u32`，Host/Load以该唯一descriptor反查完整`device_id:u64`作为actual owner，缺失、未选、重复或actual不一致均在claim前拒绝，不截断DeviceId，也不建第二build-owner catalog。每个物理claim以`(BackingID,[offset,end))`和完整owner/purpose为键，checked算end并核Ready、CPU/DMA view；相同数值physical_base在不同BackingID不自行断定alias，也不把physical_base当CPU指针。真实硬件alias由BSP以**同一BackingID、多个master view**报告；同一master的view在其地址域不能矛盾，访问通过master+view+backingOffset转换，不靠跨master数值巧合判别。


## 3. Cache 与实际状态 hooks

```c
typedef struct {
  os_abi_header abi;
  os_memory_hook_id id;
  os_result (*clean)(os_master_id cpu, uint64_t address, uint64_t length);
  os_result (*invalidate)(os_master_id cpu, uint64_t address, uint64_t length);
  os_result (*barrier)(os_master_id cpu, uint32_t phase);
} os_memory_hook_ops;
os_result os_memory_register_hooks(const os_memory_hook_ops *ops);
```

这里的clean/invalidate明确只维护**D-cache数据一致性**，按实际报告的cache domain/cacheline执行；普通DMA传输不做I-cache失效。框架内存服务决定范围、方向、时机和跨核协调，SoC/architecture hook执行真实操作，应用与family backend不重复维护。无D-cache/真实coherent路径可省略数据维护但不得省略所需ordering。加载/生成可执行代码或改变XIP映射属于执行映射发布流程：其拥有者在写入及设备静止后先完成必要D-cache清理，再通过架构既有指令同步机制对所有取指核完成I-cache失效与指令屏障，最后才发布可执行状态；不得把这项工作塞进每次数据DMA。实际架构不能保证该同步时拒绝可执行映射/代码发布，不能依赖用户自行清cache。

phase 1 为向设备移交前 release，2 为设备静止后向 CPU 归还 acquire。注册只允许启动期，ops 存储保持整个系统寿命，同 ID 重复失败。长度是已校验并取整到 cache line 的 extent。hooks 由 OS 在适当 CPU 执行；跨核 cache 域通过架构 rendezvous 协调，不能假定 CPU0 clean 可维护 CPU1 私有缓存。必要 hook 缺失时 direct 不合法；若可通过已知合法非缓存池 bounce 则使用该池，否则 Unsupported。实际 MPU/cache 变化必须走平台切换并形成新报告；BSP 不得绕开该事务。

## 4. 有界内存池与映射 token

此接口属于 OS 家族框架内部，应用只调用专业 API。同步与 Submit 的借用规则以 Request 文档为准，普通 borrow 不因内部 bounce 自动缩短。

```c
typedef struct os_dma_buffer os_dma_buffer;
typedef struct os_dma_mapping os_dma_mapping;
typedef struct {
  void *data;
  uint32_t length;
  void *allocation_base;
  uint32_t allocation_length;
  uint32_t exclusive_extent; /* caller contract, checked for OS-owned pools */
} os_cpu_buffer_range;
typedef struct {
  os_device_id device_id;
  os_master_id cpu_id;
  os_transport_path_id path_id;
  uint32_t direction; /* TX=1, RX=2 */
  uint32_t allow_bounce;
  os_cpu_buffer_range range;
} os_dma_prepare_options;
typedef struct {
  uint64_t report_epoch, bus_address;
  uint32_t length, route; /* direct=1 bounce=2 */
  os_master_id master_id;
  os_transport_path_id path_id;
} os_dma_mapping_info;
typedef struct {
  uint32_t valid_bytes;
  uint32_t hardware_quiesced;
  os_result status;
} os_dma_completion_info;
os_result os_dma_buffer_allocate(os_transport_path_id path, uint32_t direction,
                                uint32_t length, os_dma_buffer **out);
os_result os_dma_buffer_get_range(os_dma_buffer *buffer,
                                 os_cpu_buffer_range *out);
os_result os_dma_buffer_release(os_dma_buffer *buffer);
os_result os_dma_prepare(const os_dma_prepare_options *options,
                         os_dma_mapping **out);
os_result os_dma_mapping_get_info(const os_dma_mapping *mapping,
                                  os_dma_mapping_info *out);
os_result os_dma_mapping_mark_submitted(os_dma_mapping *mapping);
os_result os_dma_mapping_complete(os_dma_mapping *mapping,
                                  const os_dma_completion_info *completion);
os_result os_dma_mapping_release(os_dma_mapping *mapping);
```

Allocate 从被报告确认 Ready/AllocatorEligible 的专用大小类池取完整 cache line 独占区；池资格由实际report/path确定：必须同时CPU可访问和所选DMA master按direction可达，起址、长度、粒度、最大extent与禁止跨越边界满足该path，allocation包含取整后完整cacheline且排他；带cache时具备合法hooks，bus地址由DMA map转换，不能把CPU指针当DMA地址。无任何合格池/route返回Unsupported；有合格池但当前容量不足返回NoMemory，不等待、无任务栈大buffer。返回 buffer 由调用者持有；GetRange 输出借用指针只到 Release，映射引用存在时 Release 返回 Busy。长度 0 不是 DMA 请求，prepare 返回 InvalidArgument，命令无数据走专业命令路径。

Prepare以调用者已按专业API提供有效buffer为契约，检查长度运算及所选DMA的allocation extent、alias backing、route、master方向、宽度/边界/粒度与cache所有权；不增加通用任意指针探测或全地址合法性扫描。需要CPU staging/copy时才结合已知内存报告核对TX可读/RX可写；bounce不能修复已知CPU不可访问的原始区。未知 allocation extent 或不能独占 RX cache line 时禁止 direct。RX pool 在移交前 clean/invalidate（以架构 hook 定义避免 dirty line 延后覆盖），结束后 invalidate；TX 移交前 clean。共享 coherent 域仍执行 ordering。报告无 coherent 事实不能推测一致性。

普通应用只需提供专业API要求的有效buffer、长度及借用寿命，不要求自己满足DMA/cacheline对齐或管理相邻变量。framework根据真实allocation记录检查line所有权，不能把普通buffer长度取整后假定邻居也属于请求；缺extent/line独占证明时direct RX禁止，按allow_bounce转合格bounce，否则明确失败。pool分配extent可向上取整，但DMA在线传输长度不能因此padding：SPI/I2C/UART不得额外发送或接收协议字节，SD不得超出请求扇区；不能精确表达实际长度时只能在已选DMA方式内按专业允许的分段执行，否则Unsupported。bounce对原始用户buffer只按有效字节CPU复制，不对其相邻cacheline做破坏性invalidate；池也必须满足上一段完整资格。allow_bounce仅0/1；0时direct不合法为Unsupported，不能以NoMemory表示根本不存在可行route。原始范围/溢出非法为InvalidArgument，CPU权限不足为PermissionDenied；有合法route但mapping/bounce池耗尽为NoMemory，channel临时忙按§5接纳规则Busy。任何失败都不启动硬件、不把未完成接纳伪造成成功。

Prepare 不拿 channel，不启动硬件，持有现役报告与 mapping、bounce 资源，失败完全回滚。TX bounce 在 prepare 复制；源仍按 Request 保持借用。RX 不预填用户数据，complete 仅复制 `valid_bytes` 有效前缀；离散 RX 进度由家族分段 mapping 表表达，不用单一计数伪造完整数据。cacheline 独占从 prepare 到 complete 保持；输出有效范围以专业结果为准。

状态：Prepared → Submitted → Quiesced/Completed → Released。MarkSubmitted 是框架紧邻硬件 Start 前的状态移交，检查 epoch 仍现役及切换门禁；失配返回 OS_BUSY 且不得启动。Start 立即拒绝时框架以 `hardware_quiesced=1, valid_bytes=0` complete 回滚 mapping；若 Request 已接纳，仍发布唯一失败 terminal 及承诺的 callback。只有接纳前拒绝才零 callback；prepare 失败遵循同一接纳边界。硬件接纳后 Start/abort 返回值不是静止证据；必须收到真实 idle、IRQ 不再访问、descriptor 不再被取用的确认。Complete 只在线程上下文调用，quiesced=0 返回 Busy 并保留全部借用；实际完成量超 length 返回错误且不 copy，受控隔离后记录故障。Complete 成功后 buffer cache/copy 完成方能发布 Request terminal。重复 Complete 返回 OS_BUSY，不重复 copy。

Release 允许 Prepared（放弃未启动）或 Completed；Submitted 返回 Busy，不能用 release 取消 DMA。取消/超时由家族 Stop → quiesce → Complete → terminal；同步 API 可超过 deadline 等待安全归还。完成元数据失败不能宣称用户 buffer 已安全归还，Request 进入停止/恢复路径并保留所有权。

Host只选择有真实身份的MemoryBacking/Master/View/cache policy、合法DMA path/channel集合与各专业phase/mode；连接签名归[Host §2.4](../tooling/01-host-platform-config-compiler.md)。Board固定actual路由/可用集合，运行allocator仅在该声明集合内选闲channel，不替换配置源。物理层唯一按actual report进行map/cache/bounce；薄HAL/LL backend只能消费prepared device address/length/plan，不再次cache维护。普通caller borrow、mapping/channel/PM在terminal前安全归还；输出Rx packet/period/result lease的backing保留至专业Return/Release，callback/result元数据另持至自身drain。

## 5. 执行策略、调度与专业边界

策略顺序：校验业务操作 → 按platform02 §6.1配置确定唯一operation class/direction的PIO、IRQ或DMA方式 → 核对实际能力与指定path → DMA方式内选择合法direct或允许的bounce → 获取资源 → 再检查epoch → 启动。DMA engine 是路径选择，channel/group 是有界调度资源；资源 provider 按 priority 和相同 priority FIFO 获取 lease，无默认每设备线程，无无界等待。Submit 没有接纳资源时立即 Busy；同步请求允许在 deadline 内等待。不允许因不可达、未对齐、长度、通道不足或deadline改走另一方式；配置不受支持为Unsupported，临时channel忙为Busy/等待超时Timeout，合法池不足NoMemory。

SD command-only 不准备 buffer，SCR/EXT_CSD 是 metadata，即便 512 bytes 也不变成 sector bulk；SPI 分段不得破坏 CS；I²C 不得插入 STOP；网络 USB 不得拆坏 packet。最大长度超限时只有专业语义允许才分段。PIO 和 IRQ 能否满足 FIFO/时序由 backend capability 决定，不是万能兜底。frame/block/segment 等专业完成单位由家族转换，DMA 服务只报告字节有效范围，不宣称介质写入持久化或 UART 线发送完毕。

## 6. 启动、epoch 与诊断

启动：内部可信 RAM 初始化工作区 → 基础 SoC/board 报告 → 外部控制器初始化 → 实际 CPU MPU/cache 采集 → normalize → 发布 → 开放 DMA/allocator。外部 RAM 必须依次 Described/Configured/Initialized/Ready/ReportPublished/AllocatorEligible；Ready 不等于已纳入 allocator。报告修改必须停依赖闭包及 prepared mappings，所有旧 plan 不再提交；保持旧报告引用到相关对象释放。active CPU heap/code/stack/XIP 无法由停 driver 消除，见 FMC/QSPI 契约。

```c
typedef struct {
  uint64_t epoch, direct_count, bounce_count, copy_bytes;
  uint32_t mapping_active, mapping_high_water, pool_used, pool_high_water;
  uint32_t last_reason; os_transport_path_id last_path;
} os_dma_diagnostics;
os_result os_dma_get_diagnostics(os_device_id device,
                                os_dma_diagnostics *out);
```

线程非阻塞快照；diagnostics 返回 OK 表示快照成功，不表示最后传输成功。统计为有界计数器，epoch 与 route/rejection 理由必须可关联；可裁剪详细 trace，不能无限日志。原因稳定编码：1 CPU_ACCESS、2 MASTER_ACCESS、3 NOT_READY、4 CACHE_EXTENT、5 ALIGNMENT、6 ROUTING、7 POOL_FULL、8 CHANNEL_BUSY、9 STALE_EPOCH、10 HOOK_MISSING。

## 7. 容量、上下文、错误与验收

所有 API 输出非空；失败初始化 handle 为 NULL，不部分交付。Collector/normalize/hooks/prepare/complete 在启动协调或框架线程调用，禁止 ISR/应用 callback 阻塞；diagnostics/GetInfo 非阻塞。资源不足 NoMemory，格式/范围 InvalidArgument，引用/事实冲突 OS_CONFIG_CONFLICT，状态 Busy/OS_BUSY，未支持路径 Unsupported；具体 code 名按 common 映射，不私建整数 errno。

profile用唯一`Pools[]`项声明mapping与pool大小类需求，`Platform.Reports`声明report同时保留数；七张报告表上限、hooks及channel事实从选中catalog/拓扑派生，生成期checked溢出校验。RAM 预算为实际表记录 sizeof 之和乘保留快照数，加 mapping/pool管理元数据与§10.3唯一class布局计算得到的pool backing extent；不得另用max_transfer简式估算可分配容量。表工作区与大 buffer 绝不放任务栈；没有启用 DMA 的配置不链接该服务。板级数字待具体 H7 型号/linker/MPU 冻结，不把假定地址写成事实。

验收：普通未对齐buffer按allow_bounce适配或失败且绝不改PIO/IRQ，allow_bounce=0不可行Unsupported而池耗尽NoMemory，TX/RX并发访问按借用权禁止，bounce池方向可达与边界核对，D-cache/I-cache职责独立；别名归一且不可重复分配；跨 region 完整范围拒绝/合法分段；CPU 无权限不能 bounce；CPU0/1 hooks 正确；DMA 读写分开；可达但 routing 不支持拒绝；未 Ready 外 RAM 不入池；cacheline 哨兵不被 RX 破坏；TX/RX bounce 与实际有效长度一致；complete 前停止证据不足保留借用；epoch 变动拒绝旧 plan；资源耗尽拒绝且无泄漏；metadata/bulk 同实例选择不同路线。Host 证明模型和状态机，H7 实板证明真实地址/cache/IRQ/quiesce，分别记录证据。


## 8. 首版 profile 上限与编码冻结

schema major=1/minor=0。产品唯一内存输入是[Host §15](../tooling/01-host-platform-config-compiler.md)的一个平台范围`Pools[0]`：`PoolBytes,MaxMappings,PoolClasses[]{BlockBytes,BlockCount,PlacementBackingId,PermittedPathIds}`；未编入本服务时`Pools=[]`。`PoolBytes`是u64 JSON整数/Host ulong，端到端不收窄，按selected target SIZE_MAX及P5预算核，无全局u32上限；其余MaxMappings及class block/count/backing/path字段仍为u32。唯一profileCapacityCatalog平台metadata身份为(0,2118)（abi1、PoolBytes2、MaxMappings3、PoolClasses LIST4→(0,2119)）及(0,2119)（abi1、BlockBytes2、BlockCount3、PlacementBackingId4、PermittedPathIds LIST5→既有u32 primitive(0,10)），不生成C struct、family DTO或INPUT_DEFAULT。原PoolClasses[j]及逐path输入位置穿过确定性排序保留给诊断/fieldMap，不改变放置身份，详Host §15.3。`Platform.Reports`是唯一可写retained-report数量。报告七表`max_regions/max_masters/max_views/max_edges/max_cpu_snapshots/max_reservations/max_paths`不是手填profile数，从所选包实际typed拓扑行、BootOnly/Ready明确版本化范围及所声明dynamic-template实例有限上界逐表取**单份报告同时出现**的最大行数；不跨epoch求和，也不纳入假想未来硬件组合。必需行族缺失/无有限边界在P5前拒绝包，实际候选超已声明envelope在stage前拒绝、现役不变。硬上限依次为256/64/512/2048/1024/512/512；超限`OS_CONFIG_CONFLICT`。`max_retained_reports=Platform.Reports`，硬上限8且BootOnly/Ready候选保留需至少2槽。`max_mappings=Pools[0].MaxMappings`，硬上限1024。hook注册ID集合由所选SoC/Board catalog以闭合、唯一、有provenance的列表导出，包含选中目标支持的非DMA cache/execute hooks；`OS_CFG_MEMORY_HOOKS`取该集合精确基数，硬上限64，没有`MaxHooks`人工字段。缺所需hook集合、report引用未注册ID或超硬上限均拒绝；空集合逻辑容量为0，C零长占位单列实际物理字节。`pool_class_count=PoolClasses.Count`，硬上限32，`block_bytes/block_count`均正且上限/布局checked。任何值不得以缺省无限代替。

reservation行的自动容量另按[platform02 §5.1](../platform/02-device-tree-dynamic-config.md)的实际旧claim+新增差集语义计算：`A=max(BootOnlyBase.Reservations,ReadyBase.Reservations)+DynamicMax.Reservations`，`P=本代canonical placementCount`，`MaxReservations=checked_u64(A+P*(A+1))`，再核memory01硬上限/目标预算。这是保守slot上界，不表示每个placement都变actual row；用户不再填第二quota。旧actual row、新增OS-owned差集和live heap均以真实report/count/owner逐项核，不能从desired伪造actual。

`B1-CATALOG`单源映射：这里的`max_retained_reports`是[产品profile `Platform.Reports`](../tooling/01-host-platform-config-compiler.md)的只读memory01投影，必须相等，产品/board不得另填第二可写值；P6输出`OS_CFG_MEMORY_RETAINED_REPORTS=Platform.Reports`，同时决定`memory_report.c:g_reports`与`dma_pool.c:g_pools`槽数。`OS_CFG_MEMORY_POOL_BLOCKS=checked Σ selected pool_classes[].block_count`，是各class物理块数之和，不是class数或payload字节；`pool_set`的block元数据从内嵌`OS_CFG_MEMORY_POOL_BLOCKS`数组拆成独立固定stride槽后，其物理数量为`Platform.Reports*OS_CFG_MEMORY_POOL_BLOCKS`。layout probe、精确pool row与fieldMap见[Host §15.1](../tooling/01-host-platform-config-compiler.md)；report与DMA池payload/boundary仍按本模块原公式另计。`Reports=2`且两class块数2、3的验收，须分别见2个report header、2个pool_set header及10个os_dma_buffer元数据槽，生成常量为2与5；别名3、误取class数2或overflow都在发布前拒绝。

MEMORY领域 detail编码：1 CPU_ACCESS、2 MASTER_ACCESS、3 NOT_READY、4 CACHE_EXTENT、5 ALIGNMENT、6 ROUTING、7 POOL_FULL、8 CHANNEL_BUSY、9 STALE_EPOCH、10 HOOK_MISSING、11 REPORT_CONFLICT、12 CAPACITY。诊断 last_reason复用这些编码，不建第二份表。不存在额外公共Stale/InvalidState状态；过期epoch用 OS_BUSY + STALE_EPOCH，非法状态 OS_BUSY，表/配置矛盾 OS_CONFIG_CONFLICT，记录/参数非法 OS_INVALID_ARGUMENT。所有可扩展结构以 os_abi_header 开始；collector view同时有schema版本，既检查本地ABI又检查语义schema。


## 9. DMA route、channel 与资源组的精确桥接

本节接口仅供OS SDK。调度队列/priority/FIFO/reservation与lease状态的唯一owner为core/06-resource-startup-pm.md的资源provider，不增第二调度器。DT binding DMA_ROUTE=6的option为os_dma_route_options，MEMORY_DOMAIN=7为os_memory_domain_options；immutable constraints按同epoch生成，以下均无wire pointer。

```c
typedef uint32_t os_dma_channel_id;
typedef struct os_resource_group os_resource_group;
typedef struct os_resource_lease os_resource_lease;
typedef struct {
  os_abi_header abi;
  os_transport_path_id path_id;
  os_resource_id channel_group;
  os_master_id master_id;
  uint32_t route_id, direction_mask, width_mask, burst_bytes;
  uint32_t channel_ids_offset, channel_ids_count; /* u32 list in same option */
  uint32_t reservation_id; /* 0 none */
  uint32_t maximum_waiters;
} os_dma_route_options;
typedef struct {
  os_abi_header abi;
  os_backing_id backing_id;
  uint32_t require_ready, retention_required, runtime_change_mask;
} os_memory_domain_options;
typedef struct {
  os_abi_header abi;
  os_transport_path_id path_id;
  os_master_id master_id;
  uint32_t direction, width_bytes, burst_bytes, reservation_id;
  uint32_t priority;
} os_dma_channel_constraint;
typedef struct {
  os_abi_header abi;
  os_epoch epoch;
  os_resource_id channel_group;
  os_dma_channel_id channel_id;
  os_master_id master_id;
  os_transport_path_id path_id;
  uint32_t route_id, reservation_id;
} os_dma_channel_info;
os_result os_dma_resource_group_get_channel(os_resource_group *group,
                                            os_resource_id channel_group,
                                            os_dma_channel_info *out);
os_result os_dma_resource_lease_get_channel(os_resource_lease *lease,
                                            os_dma_channel_info *out);
```

canonical route option channel_ids_offset相对option首字节，channel IDs非零真实硬件资源，重复/未知拒绝；reservation_id在provider reservation表中属于指定consumer，0为普通请求。UART等专业binding的RX/TX DMA resource_ref.role和parameter来自[platform02 §3.4.1](02-device-tree-dynamic-config.md)同源claimRoles；DMA_SELECTED_POLICY的parameter=0只是该映射约定，不是constraint索引。constraint_index须从选中方向的transport policy/path及DMA_ROUTE option经当前候选snapshot或现役typed getter取得并核group/route/direction/width/burst/reservation；route option channel_ids_offset、path序号和parameter均不能冒充该值。constraint_index是core06 claim.resource对应DMA_CHANNEL group的immutable os_dma_channel_constraint数组零基index；0有效，与route option不是同一index。constraints由DTS所允许path/方向/宽度/burst/reservation/priority组合在normalize生成，每条必须可匹配至少一个真实channel。family选该profile授权的constraint_index构造普通os_resource_claim(epoch/consumer/use=RUN/resource=group)，通过os_resource_group_acquire或lease_acquire取得资源；Submit接纳前使用deadline=当前单调时刻，仅尝试立即获取。同步等待使用调用期限，任何资源claim失败整组回滚。

provider选择满足constraint的channel，reservation优先排除他人专用channel；同优先级FIFO、已有stream lease不抢占、maxwaiters容量超限OS_NO_MEMORY。查询返回已经选中的唯一channel/route/master/path/epoch，未含该group OS_NOT_FOUND；不能返回候选列表冒充已选择。backend start收到此info与mapping，master/path/epoch必须一致；stale返回OS_UNAVAILABLE不启动。Prepared mapping与channel引用均保留到idle；完成先cache/copy并release mapping再core06释放group。release前查询结果为借用事实，不授予独立第二lease。reservation/route变化走platform switch依赖闭包。

MEMORY_DOMAIN option runtime_change_mask：bit0 retention entry/exit、bit1同地址timing、bit2unused-region geometry；其余零，未支持bit由Load拒绝。require_ready=1规定provider在报告Ready/发布前不可enable；retention_required=1要求硬件和architecture hook都存在。memory provider生命周期apply/observe由FMC/QSPI typed backend与core06生命周期ops协作，实际get_state/report字段是观察权威，option不伪造ready。

DMA profile另需max_channels/max_channel_constraints/max_channel_waiters，硬上限256/4096/1024；每group实际constraint表与等待容量分别生成，不预分配全部硬上限。查询selected channel方法在普通内核线程非阻塞，输出ABI初始化依common；group/lease须由调用者保活且不与Release并发。channel IDs表所用option_offset范围/对齐归binding loader检查，wire不是C对象memcpy。

## 10. 内部实现记录、入口分派与现有系统衔接

本节所有记录名和伪代码均为实现说明，不增加导出C ABI。拟在`drivers/typed/platform/memory_report.c`、`dma_mapping.c`、`dma_pool.c`实现本页既有入口，私有声明在同目录`memory_internal.h`；公共声明仍只在本页指定头。现有`arch/arm/src/armv7-m/arm_cache.c`负责架构cache原语，`arch/arm/src/stm32h7/stm32_dma.c`负责芯片DMA操作，`arch/arm/src/stm32h7/stm32_allocateheap.c`负责当前heap接入。这些是迁移衔接点，不能让旧DMA路径与typed路径同时拥有同一channel/IRQ，也不能直接把旧heap初始化调用当作report已发布证明。

内部report slot保存状态（空闲/候选/现役/退役）、引用数、epoch、各表storage及按ID排序索引；mapping slot保存report引用、device generation、CPU/backing范围、path、方向、direct/bounce、池块引用、状态、已完成cache阶段位及最后错误。pool class保存backing范围、块大小、块位图、可用计数与高水位；不保存第二份master能力。统计使用同一个短临界区快照，64位计数在32位CPU上不得撕裂。

core02 publication spin gate唯一保护active frame捕获、report owned ref与epoch指派；本模块report私有slot锁只保护未发布候选normalize及局部ref状态，不另持active指针或last_epoch作为可读发布权威。锁序为inode rwsem（若需要namespace）→publication短spin，解锁后才取mapping/pool/provider等锁；这些锁内不得反取publication spin。表发布后只读，退役报告及其所属frame要保留到所有report reader/ref归还。禁止持短锁调用cache hook、copy、等待channel或硬件。调用期间先取得内部执行引用再解锁，末尾重锁提交阶段；同mapping的complete/release冲突返回Busy。更换epoch的唯一平台事务门禁覆盖prepare进入与mark_submitted检查，不能在检查后、Start前让switch漏算该mapping。mark_submitted成功计入受影响在途集合；立即Start失败也由complete解除该集合。

| 全部现有入口 | 私有流程及成功副作用 | 拒绝/失败后的保留 |
|---|---|---|
| bsp_collect_platform_report | 按boot阶段采集静态事实与actual；不封存 | 失败不交付有效view，禁止读未ready外存 |
| normalize | reserve report slot→检查表→复制→索引→候选 | InvalidArgument/ConfigConflict/NoMemory；退还slot，现役不变 |
| acquire/get_view/release | core02 publication gate内从同一frame抓report owned引用；只读借用；release减引用，最后引用才准退役slot/frame回收 | 无现役Unavailable；借用到release；不发布候选；独立map调用须比epoch |
| register_hooks | boot注册表校验ID/方法并保留永久ops | 重复ConfigConflict；注册冻结后Busy；不运行cache动作 |
| buffer_allocate/get_range/release | 资格筛选→取一块；借用range；无mapping时归还 | 无合法池Unsupported、可行池耗尽NoMemory、在用Busy |
| prepare/get_info | 固定policy下选route→reserve mapping/池→map/cache/copy；查询只读 | out=NULL，清理未提交资源；不会start/channel acquire |
| mark_submitted | 门禁内核对epoch与状态→登记在途 | Busy无硬件动作，仍Prepared可release |
| complete | 检查静止证据→post-cache→RX copy→Completed | Busy或hook错误保留mapping/借用，绝不terminal成功 |
| mapping_release | Prepared或Completed撤引用/块/slot | Submitted或正在complete返回Busy |
| get_diagnostics | 锁内复制统计 | device不存在NotFound，查询不重试操作 |
| resource_group_get_channel/lease_get_channel | core06已持有DMA lease的只读selected记录 | 未持该group NotFound；不分配channel、不修改调度 |

### 10.1 报告建立、冻结与候选寿命

启动先注册全部memory hooks，随后在第一次normalize前冻结hook注册表；BootOnly和Ready报告复用该表，运行期不得补注册以修补错误报告。collector的静态表借用窗口由启动/平台事务单写者保证。normalize按regions→masters→views→edges→CPU snapshots→reservations→paths顺序校验，错误采用表顺序及record index第一个确定性位置；建索引后按backing而非CPU alias核对重叠。未知edge不导致整张表失败，但不能据此建立可执行mapping。capacity检查在复制前完成。

候选get_view的epoch为0（未发布）；每次stage使用**独占新report slot**，现役/退役报告保留原epoch，绝不把旧report原地改代。core02在唯一短提交点为新frame/report/map/graph私有头指派同一非零单调epoch，并一次交换active frame；本模块不单独交换active report。旧report连同owning retired frame保留到所有report reader与其它引用归还；Reports槽满拒绝新候选，不能覆盖旧槽。epoch不回绕重用，无法分配新代次时拒绝事务；失败normalize/apply不消耗可见epoch。BootOnly与Ready分别采epoch0候选，分别由core02两次真实发布；Ready外RAM allocator资格按core06 §11.1先seal再addregion后采真实事实，不以BootOnly报告伪称Ready。相关Prepared mapping须撤销并重新prepare，Submitted必须真实quiesce，才能改变其依赖；无关mapping是否继续由影响闭包确定。

### 10.2 DMA动作算法与恢复边界

```
prepare(options):
  validate call contract, fixed path/direction, lengths and current gate
  hold active report; reserve mapping slot
  translate CPU range -> backing offset -> selected master view
  test full direct extent, cache ownership, direction, alignment, granule, boundary
  if direct invalid: require allow_bounce; select eligible pool and reserve whole block
  if TX bounce: copy exactly length from user into pool
  on DMA range only: TX clean; RX clean then invalidate where cache requires
  run release ordering on required CPUs; commit Prepared
  on failure before submission: unwind block/report/slot, return error with NULL
start in family worker:
  acquire configured resource group; verify selected channel matches mapping
  mark_submitted; invoke typed backend start with exact byte count
  on immediate rejection with proven no access: complete(quiesced=1, valid=0)
complete:
  require hardware_quiesced && valid_bytes <= mapping length
  perform acquire ordering and RX invalidate on all required cache domains
  if RX bounce: copy exactly valid_bytes into original buffer
  commit Completed; then family may publish its terminal
cancel/timeout:
  family Stop -> IRQ/descriptor/hardware quiesce -> complete -> terminal
  release mapping before channel/group; release Request according to core05
```

非coherent跨CPU原始TX staging同样需要生产者已按调用借用契约完成交接；内存服务根据报告涉及的CPU cache域在相应核执行clean/ordering，然后CPU copy。RX bounce copy的CPU可见性在交还给允许消费的CPU前完成相应数据同步，不能只维护DMA池而遗漏跨核用户目的范围。无需设备失效的普通用户目的范围不做破坏性invalidate；由执行copy的CPU清理其实际写入线并按架构共享内存协议交接，保留相邻字节。

prepare cache hook失败时尚无硬件访问，可撤销mapping；维护可能已改变cache但不得改用户有效数据。complete维护失败时即使硬件已静止也不能宣布CPU数据可用：保存完成元数据及已完成阶段，保留mapping、bounce和父资源，由恢复worker重试未完成同步阶段；不得再次启动DMA或重复RX copy。若架构确认不可恢复，故障记录接管闭包并向Request报告其仍保留所有权，后续关闭不得假成功。copy只在全部必要维护成功后执行一次，普通有效buffer契约不引入可恢复任意地址探测。

可执行发布额外由映射/代码发布owner调用现有架构I-cache同步路径；逐取指CPU完成D-cache清理、I-cache失效和指令屏障ack后才能开放执行。跨核ack超时保留旧映射/禁止新执行，不把data DMA complete当作指令同步完成。报告若无法表达可执行范围所需维护能力，加载时Unsupported。

### 10.3 池选择、碎片与明确验收结果

每个生成block是`(backingId,backingOffset,BlockBytes)`，必须完整放入已选正向`DMA_POOL` reservation窗口，不与代码/栈/其它排斥reservation或其它块重叠。每条permitted path和实际CPU view用转换后的DMA/CPU地址核起点`address_alignment`、需要cache维护时的整块CPU cache-line独占边界，以及该块可支持请求extent的真实bus `boundary_bytes`；不能用backing-relative offset的对齐替代已转换地址检查。`length_granule`只约束**实际请求长度**，同时核`maximum_bytes`；不要求`BlockBytes % length_granule == 0`。例如64B cache-line块可承载6/12/.../60B且granule为6的请求，只要其translated address/boundary和path其它约束通过。有效请求长度集合从既有path granule/maximum、BlockBytes及块址boundary谓词导出，不加产品字段；无合格route/class Unsupported，有合格类但已满NoMemory，DMA长度不padding。

`PoolBytes`按真实backing布局覆盖已放置块payload及对齐/boundary切分、不能使用的区间/尾部损耗，重叠损耗只计一次；位图/记录属另列元数据。Host checked-u64计算、输出确定backing offsets与损耗，MCU按实际report验证兼容，不再运行另一放置算法。每个class声明的BlockCount就是可同时分配的物理合格块数；pool选择最小能容纳**本次请求**的合格class，平局取生成class索引，小类空可选更大合格类，但不跨不可达path/master降级。

| 设计验收输入 | 必须观察的精确结果 |
|---|---|
| RX普通buffer与相邻哨兵共cacheline、allow_bounce=1 | bounce；只写valid_bytes，哨兵不变，线上字节数不增加 |
| 同输入allow_bounce=0 | Unsupported/CACHE_EXTENT，无start、无资源泄漏 |
| alignment=8、granule=6、cacheline=32的class且boundary产生尾部损耗 | 64B cacheline块可接纳6/12/.../60B的实际请求；每块translated CPU/DMA起点与boundary分别通过，Host输出offset与MCU实际report兼容，损耗不计作可分配块 |
| 合法池全部占用；另一不可达池仍有空间 | NoMemory，不能选择不可达池或PIO |
| prepare后切换门禁关闭，再mark_submitted | Busy，start次数0，Prepared仍可release |
| 两线程complete同mapping | 一个取得执行引用，另一个Busy，copy及terminal至多一次 |
| quiesced=0或valid_bytes大于length | 不copy、不归还mapping、不发布成功terminal |
| CPU1 hook失败而CPU0已完成 | 保留mapping及阶段记录；恢复后不重复copy，CPU1确认前不可交还 |
| 退役report仍被mapping持有 | 不复用slot；容量不足拒绝新候选，旧查询仍稳定 |

以上为待实施验收规格，不是已执行测试结果。
