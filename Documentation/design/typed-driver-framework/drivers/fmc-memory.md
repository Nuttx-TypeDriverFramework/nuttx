# FMC、多目标外部总线与内存域详细设计

Contract version：1.0。状态：产品设计候选，尚未批准实施。

C API 名称和行为为实施契约；硬件板级值待 STM32H7 具体型号/器件选型。公共类型引用 [核心 ABI](../core/01-c-api-contract.md)，memory/master/report 引用 [内存服务](../platform/01-memory-master-dma.md)，实例与重配引用 [设备树](../platform/02-device-tree-dynamic-config.md)。没有语言封装或硬件 FD。

## Host具名endpoint到本专业的映射

公共Host签名及resource选择唯一归[Host §2/§4/§9.2](../tooling/01-host-platform-config-compiler.md)，本页只拥有专业输入/运行算法/能力与生命周期，不复制公共C#类型或root登记表。以下是全资源覆盖边界，不表示全部芯片/器件已支持；实际instance没有的资源不虚构：

Generated Board controller/actual target children Enable, existing part model and MemoryUseOptions/profile-derived pool placement.

C/R/P/V/S/M+B target bank/geometry/timing and initialization role; I/D only if actual family target implements them.

All signal roles/source/reset/part constraints; actual SDRAM Ready/MPU/admission/lifetime, no fake configurable memory size or repeated timing table.

Board只编写实际PCB/部件/source/线路与允许profile，产品Enable只记录该专业的合法业务选项，enabled集合才展开并合并完整共享闭包。配置字段分immutable fact、Board/package选择、product/runtime专业选项；变更phase由原owner规定。已批准ROOT/NESTED/NONE/runtime-only分类仍以[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)及本页默认recipe为准，不因Host endpoint存在创造新root或假adapter。Load纯验证；activation按实际reset/power/clock/pins/IRQ/DMA顺序prepare/apply/Observe，IRQ仅backend准备好后unmask。运行/重配/stop仍遵本页及core的实际quiesce、失败保留与反序释放，不允许HAL_OK代替Ready。

## 默认profile与GenericOpen初始化

分类与canonical投影见[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)，本页拥有专业验证及初始化recipe。本接口 profile按该唯一分类投影，不从当前schema遗漏推断支持范围。

校验1152及嵌套record，初始化归原Core资源/boot事务；Open观察现役bank，不configure/reset硬件。

安装配置与执行运行操作分开；Query不重复初始化。全部必需默认/连接/transport/资源和配额须发布前验证完毕，不能以全零options试开，或在缺容量时静默补值。

## 1. 对象与依赖

FMC controller 拥有 bank；每个 target 是唯一 Device，kind 为 SDRAM、异步 SRAM、NOR、NAND 或 LCD。不同 kind 不能套一个 read/write 包。SDRAM/SRAM 经 memory-domain provider 向 allocator/DMA 服务提供 RAM；NOR/NAND 经 MTD 专业接口；LCD 经 display/command 接口。FMC API 为资源 owner 和诊断服务，不作为绕过 MTD/LCD ownership 的任意总线访问入口。

依赖：clock/reset/pin/power、共享 bank 寄存器、memory report、架构安全执行 hook。 FMC binding65550的四个binding-local `claimRoles[]`（clock/reset/ACTIVE_PINS/power）由[platform02 §3.4.1](../platform/02-device-tree-dynamic-config.md)同源机器表决定，实际每role有限数量归selected native instance；现有target clock_resource_id/pin_group_id/power_resource_id与对应resource_ref完整kind/id须一致，reset只由实例ref声明。Core06在target及关联RAM开始使用前取PROVIDER_ACTIVE/RUN group，跨BootOnly→Ready交同一账本，直至heap/code/stack、mapped view、DMA与消费者均真实安全退出才释放；FMC观察Open/Close只查不取得或释放该组。PIN RUN从同一pair root选择ACTIVE，PM的RETENTION/SLEEP另走显式状态，Load compiled provider可用不等硬件Ready。DTS 声明真实目标的 geometry、容量、timing 和启动命令；board 报告实际器件与映射，framework 核对并计算，backend 只执行已合法的寄存器计划和器件命令。换受支持器件只改描述；未支持协议不凭字符串猜初始化。

首次controller初始化的reset只由所选binding65550`FMC_INIT_RESET` role2表达：同frame、同controller本次first-init target集合总计0条表示无需pulse，1条表示[core06私有BOOT_PULSE](../core/06-resource-startup-pm.md)先于backend.configure完成唯一一次真实pulse+Observe，>1条Host P2/MCU Load零硬件动作拒绝。普通reset已deassert依赖仍由既有resource→resource lease表达，支持pulse的caps本身不是意图。脉宽和shared闭包、安全RAM门禁/失败retained规则归core07/core06；同一选中controller reset线若已由role2 pulse，后续`TARGET_RESET`专业命令不得再次切它，独立target真实reset继续由其专业validator执行。Open/Close仍只观察，不拥有此PROVIDER_ACTIVE生命周期。

## 2. C 类型与发现接口

声明位于 `include/nuttx/typed/fmc.h`、`include/nuttx/typed/memory_domain.h`（调用方 `<nuttx/typed/fmc.h>`、`<nuttx/typed/memory_domain.h>`），所有 status/kind 为 uint32 固定编码。

```c
typedef struct os_fmc_session os_fmc_session;
typedef struct os_memory_domain os_memory_domain;
#define OS_FMC_SDRAM UINT32_C(1)
#define OS_FMC_SRAM  UINT32_C(2)
#define OS_FMC_NOR   UINT32_C(3)
#define OS_FMC_NAND  UINT32_C(4)
#define OS_FMC_LCD   UINT32_C(5)
#define OS_MEM_DESCRIBED UINT32_C(1)
#define OS_MEM_CONFIGURED UINT32_C(2)
#define OS_MEM_INITIALIZED UINT32_C(3)
#define OS_MEM_DOMAIN_READY UINT32_C(4)
#define OS_MEM_PUBLISHED UINT32_C(5)
#define OS_MEM_ALLOCATOR_ELIGIBLE UINT32_C(6)
#define OS_MEM_SELF_REFRESH UINT32_C(7)
#define OS_MEM_UNAVAILABLE UINT32_C(8)
typedef struct {
  os_abi_header abi;
  uint32_t bank_id, target_kind;
  os_device_id target_id;
  os_backing_id backing_id; /* 0 for non-memory targets */
  uint64_t mapped_base, capacity_bytes;
} os_fmc_bank_info;
typedef struct {
  os_abi_header abi;
  uint32_t row_bits, column_bits, internal_bank_count;
  uint32_t data_width_bits, rank_count;
  uint64_t capacity_bytes, mapped_base;
} os_memory_geometry;
typedef struct {
  os_abi_header abi;
  uint32_t state, allocator_eligible;
  uint64_t report_epoch, actual_clock_hz;
  os_result last_status;
} os_memory_state;
typedef struct {
  os_abi_header abi;
  uint32_t supports_self_refresh, supports_retention;
  uint32_t runtime_timing_change, internal_execution_hook;
} os_memory_retention_caps;
typedef struct {
  os_abi_header abi;
  uint32_t maximum_banks, supported_kind_mask;
  uint32_t data_width_mask, timing_cycle_max, shared_timing_mask;
  uint32_t supports_runtime_retention;
  uint32_t refresh_counter_min_cycles, refresh_counter_max_cycles;
  uint32_t refresh_fixed_latency_cycles;
} os_fmc_caps;
os_result os_fmc_open(const char *path, os_fmc_session **out);
os_result os_fmc_get_caps(os_fmc_session *fmc, os_fmc_caps *out);
os_result os_fmc_get_banks(os_fmc_session *fmc, os_fmc_bank_info *items,
                           uint32_t capacity, uint32_t *out_count);
os_result os_fmc_get_bank(os_fmc_session *fmc, uint32_t bank_id,
                          os_device_id *out);
os_result os_fmc_close(os_fmc_session *fmc, os_deadline deadline);
os_result os_fmc_release(os_fmc_session *fmc);
os_result os_memory_domain_open(os_device_id target,
                                os_memory_domain **out);
os_result os_memory_domain_get_state(os_memory_domain *memory,
                                     os_memory_state *out);
os_result os_memory_domain_get_geometry(os_memory_domain *memory,
                                        os_memory_geometry *out);
os_result os_memory_domain_query_retention(os_memory_domain *memory,
                                          os_memory_retention_caps *out);
os_result os_memory_domain_close(os_memory_domain *memory,
                                 os_deadline deadline);
os_result os_memory_domain_release(os_memory_domain *memory);
```

Open 返回查询/资源观察 session，不隐式初始化或重置正在服务的 RAM。GetBank 按显式 bank identity，非数组 index；不存在 NotFound。GetBanks 返回总数量；capacity 不足 OS_NO_MEMORY、零写入，items=NULL/capacity=0 仅查询数量成功。Close 只关观察会话，不关闭 heap/code 所在 RAM；memory-domain 使用与电源约束属于系统 provider，不随最后一个观察 handle 关闭。所有 Get 非阻塞线程/callback 可调用，Open/Close 在普通线程；Close Timeout 保留 Closing token。os_fmc_session是GenericOpen/typed Query所得到的同一Session管理引用，os_fmc_release遵循[核心namespace引用契约](../core/02-device-namespace.md)：还有其它可负责Close的调用者管理引用时，Open/Closing状态也可归还本引用；最后一个管理引用只有Session已成功Closed才可Release，否则OS_BUSY。计数检查与归还由核心同一引用锁原子执行，Request/Subscription/lease等内部保活引用不算可负责Close的管理引用。os_memory_domain_open创建独立memory-domain观察handle，不是FMC GenericSession的typed视图；该独立观察handle仍须自己的Close成功后才能Release，否则OS_BUSY。上述Session引用规则不改变mapped view、stream、buffer或DMA token各自的Release安全屏障。

## 3. 设备树目标记录与时序计算

```c
typedef struct {
  uint64_t trcd_ns, trp_ns, tras_ns, trc_ns, txsr_ns, tmrd_ns, twr_ns;
  uint64_t refresh_max_interval_ns;
  uint32_t minimum_trcd_cycles, minimum_trp_cycles;
  uint32_t minimum_tras_cycles, minimum_trc_cycles;
  uint32_t minimum_txsr_cycles, minimum_tmrd_cycles, minimum_twr_cycles;
  uint32_t refresh_safety_cycles;
} os_sdram_timing;
typedef struct {
  uint64_t address_setup_ns, address_hold_ns, data_setup_ns;
  uint64_t bus_turnaround_ns, access_ns, recovery_ns;
  uint32_t wait_signal_mode, synchronous_mode;
} os_fmc_async_timing;
typedef struct {
  os_device_id controller_device_id, target_device_id;
  os_backing_id backing_id;
  uint32_t kind, bank_id, clock_resource_id, pin_group_id, power_resource_id;
  os_memory_geometry geometry;
  uint32_t timing_index, initialization_sequence_index;
  uint32_t cas_latency_cycles, burst_length, burst_type, write_burst_mode;
  uint32_t read_pipe_cycles, read_burst_enabled;
  uint64_t power_up_delay_ns;
  uint32_t refresh_row_count, sdram_mode_register;
  uint32_t ecc_mode, nand_page_bytes, nand_spare_bytes, nand_pages_per_block;
  uint32_t lcd_command_offset, lcd_data_offset;
} os_fmc_target_desc;
```

canonical root不增加FMC专属表；external_memory.default_index引用root defaults中的binding option，option_bytes内部承载下文唯一FMC aggregate。aggregate各offset相对自身首字节，不借用root外记录。kind 决定有效字段，unused 字段必须为零。所有 ID 由 schema/生成器校验，编译 C 聚合不含 wire pointer。SDRAM 容量 `2^(row_bits+column_bits) × banks × width/8 × ranks` 必须经 overflow 检查等于 board 容量及映射范围；SRAM 使用显式容量，NOR/NAND 容量由存储介质契约核对，LCD 不伪造 RAM capacity。STM32H7 FMC 支持的 target/bank/width/rank/CAS组合由 backend caps 声明，错误返回 OS_CONFIG_CONFLICT。

`supported_kind_mask` 使用唯一 `OS_FMC_KIND_MASK_*` 表，与既有 `OS_FMC_SDRAM=1` 等 kind 值对应：SDRAM=bit1/0x02、SRAM=bit2/0x04、NOR=bit3/0x08、NAND=bit4/0x10、LCD=bit5/0x20；有效位只有0x3e，bit0和bit6..31保留且必须为0。`data_width_mask` 的 `OS_FMC_WIDTH_8/16/32` 分别为bit0/1/2，其余位0。`shared_timing_mask` 的bit0..7依次为 `OS_FMC_SHARED_TRCD/TRP/TRAS/TRC/TXSR/TMRD/TWR/REFRESH`，bit8..13依次为 `OS_FMC_SHARED_ADDRESS_SETUP/ADDRESS_HOLD/DATA_SETUP/BUS_TURNAROUND/ACCESS/RECOVERY`，其余位0。每个位只表示同一controller适用bank共用该真实周期字段；非周期mode/CAS/ECC耦合仍由SoC验证。上述数值由FMC唯一schema常量表生成C头和Host binding常量，SoC `describe`与Host引用同一表，不按enum顺序自行计算。

最小等待：`cycles=max(minimum_cycles,ceil(ns×actual_hz/10^9))`；`timing_cycle_max`仅是普通timing的粗上界，不代替SoC逐寄存器编码范围。实际写寄存器编码由SoC backend声明并验证（如cycles-minus-one），framework plan不混淆编码和真实周期。SDRAM的`refresh_max_interval_ns`为**每次**最大间隔；若datasheet定义整片周期，Host按`refresh_row_count`转换并保留来源。controller实际refresh clock未Ready不得求解。

仅当`supported_kind_mask & OS_FMC_KIND_MASK_SDRAM`非零，caps中`refresh_counter_min_cycles/max_cycles`要求`1<=min<=max`，`refresh_fixed_latency_cycles`由SoC实际计数机制给出；它描述`effective_interval_cycles=counter_cycles+fixed_latency_cycles`，不能由板或通用代码填STM特殊常数。完全无SDRAM时三字段和`OS_FMC_SHARED_REFRESH`均为0，SRAM/NOR/NAND/LCD照常走async/专业初始化。混合controller只有SDRAM plan参与refresh，非SDRAM的`refresh_cycles=0`，其普通async timing仍转换/编码。首版不符合上述线性计数模型的SDRAM控制器明确拒绝该SDRAM能力，不牵连可实现的其它target kind。

每个SDRAM bank按实际Hz计算`limit=floor(refresh_max_interval_ns×Hz/10^9)`、`upper=limit-refresh_safety_cycles-refresh_fixed_latency_cycles`；减法下溢或`upper<min`拒绝。非共享取`min(upper,caps.refresh_counter_max_cycles)`；共享先取全部适用SDRAM bank的最小upper，再与caps.max取min，所得未编码counter须`>=caps.min`且通过SoC更严格的温度/器件/编码约束。取caps.max只是更频繁刷新，仍符合最大间隔，不是改用户mode；普通最小timing不得降值。计算overflow、实际clock不符、耦合不可满足则拒绝，不做危险截断。

同一controller的plan数精确等于选中FMC aggregate中该controller的target数，bank ID稳定唯一且`0<count<=caps.maximum_banks`；`maximum_banks`只限target**数量**，不表示最大`bank_id`或命令mask位宽。先求每bank普通字段，再对`shared_timing_mask`标记的普通字段取全部适用bank的最大值回写；共享refresh按上段取最小上界。非适用字段的零值不参与；共享bank时钟域不同或mode耦合不可满足则整组拒绝并报告冲突bank。SoC `configure(plans,count)`在任何硬件写入前核对整组寄存器宽度、计数编码、共享字段与mode；预检失败`OS_CONFIG_CONFLICT`且零写入，写入阶段真实失败交core06故障恢复。framework不从单个bank最后写入推断全controller合法。

初始化序列采用具名命令表，不是任意寄存器脚本：SDRAM CLOCK_ENABLE、等待器件指定稳定时间、PRECHARGE_ALL、AUTO_REFRESH(count)、LOAD_MODE(mode)、SET_REFRESH；确切序列/延迟由器件 binding 规定。NAND RESET/WAIT_READY/识别与坏块/ECC 由 NAND/MTD binding，LCD 初始化由 display target，不复用 SDRAM sequence。

## 4. 薄后端接口

```c
typedef struct {
  os_device_id controller_device_id, target_device_id;
  os_backing_id backing_id;
  uint32_t bank_id, target_kind;
  os_memory_geometry geometry;
  uint32_t cas_latency_cycles, burst_length, burst_type, write_burst_mode;
  uint32_t read_pipe_cycles, read_burst_enabled, sdram_mode_register;
  uint64_t actual_clock_hz;
  uint32_t trcd, trp, tras, trc, txsr, tmrd, twr, refresh_cycles;
  uint32_t address_setup, address_hold, data_setup, bus_turnaround;
  uint32_t access, recovery, wait_signal_mode, synchronous_mode;
  uint32_t ecc_mode, nand_page_bytes, nand_spare_bytes, nand_pages_per_block;
  uint32_t lcd_command_offset, lcd_data_offset;
} os_fmc_register_plan;
typedef struct {
  uint32_t opcode, bank_mask, count, mode;
  uint64_t minimum_delay_ns;
} os_fmc_init_command;
typedef struct {
  os_abi_header abi;
  os_result (*describe)(void *context, os_device_id device, os_fmc_caps *out);
  os_result (*configure)(void *context, os_device_id device,
                         const os_fmc_register_plan *plans, uint32_t count);
  os_result (*execute_init)(void *context, os_device_id device,
                            const os_fmc_init_command *command,
                            os_deadline deadline);
  os_result (*get_actual_state)(void *context, os_device_id target, os_memory_state *out);
  os_result (*enter_self_refresh)(void *context, os_device_id target, os_deadline deadline);
  os_result (*leave_self_refresh)(void *context, os_device_id target, os_deadline deadline);
} os_fmc_backend_ops;
os_result os_fmc_backend_register(os_descriptor_id controller,
                                  const os_fmc_backend_ops *ops, void *context);
```

register_plan的普通timing字段是实际等待周期，`refresh_cycles`是已扣SoC固定延迟与产品safety后的**未编码refresh counter**，非SDRAM为0；SoC只能在完整controller计划预检成功后编码成私有寄存器格式。公共plan不携带HAL枚举或已编码位段。

OS 保持计划/command 存储到调用结束，backend 不留裸指针。返回 OK 的 configure 只证明控制器设置完成，不证明 RAM Initialized/Ready。execute_init 返回前确认命令完成、规定延迟满足；Timeout 不可将外 RAM 发布 Ready。get_actual_state 报告实际 controller/device readiness，不通过未知 RAM 破坏性探测猜容量。ops 与 backend 实例由 provider SDK 注册，保持设备寿命，不能任意替换运行 ops。boot 操作在内部 RAM 的串行协调线程/启动上下文完成，不调用应用 callback。

## 5. 状态、内存发布与运行时变更

外 RAM：Described → Configured → Initialized → Ready → ReportPublished → AllocatorEligible。任何失败保持 Unavailable、不进入 DMA pool/heap；allocator 发布与 report epoch 相同事务。内部 code/stack/loader/report 工作区和所有初始化依赖必须先存在，不能用待初始化 SDRAM 支撑自己的初始化。

geometry/base/capacity/placement 在已成为 CPU heap/code/stack 的 RAM 上运行期固定，第一版不自动迁移对象。设备树允许提出候选，但活动分配、CPU 执行、DMA/应用 leases、文件缓存、XIP 等全部纳入 preflight；不能仅停 FMC 请求即开始重新初始化。完全未使用且可证明无访问者的 bank 可以停机重建；否则 Busy 或要求冷启动。观察 handle 不等于活跃数据 lease。

保持地址和 geometry 的 timing/clock 修改，仅当芯片具备 retention/self-refresh 且 architecture 内部执行 hook 已注册才支持：停所有访问者/masters、各 CPU dirty cache clean/ordering、进入 self-refresh、切 clock、按实际频率重算 timing/refresh、退出确认、重采集 MPU/cache/report、发布新 epoch。critical code、stack、vector/必要 IRQ、其他 CPU 执行路径均不能依赖受影响 RAM。没有 hook 返回 Unsupported；仍有无法停止访问者 Busy。对不可停 watchdog 的喂狗及时间基准也要证明可维护。不能对正在停的 RAM 执行普通 heap 分配或 callback。

恢复失败时报告数据有效性丧失，相关 domain Unavailable，allocator 不再提供新块；不能把原 heap 对象标为可信。系统基础 RAM 丧失时进入产品明确 fatal recovery 策略，不返回虚假成功。平台重配和 PM 负责状态协调，本模块不另建 apply API 或第二套回滚权威。

## 6. 预算、错误和验收

每 profile 指定 controller/bank/观察 session 数、init command 最大条数、timing table 数；计划放 provider 固定工作区，禁止任务栈巨大聚合。RAM 消耗为 bank 状态表、observer handle 表和一个有界重配工作区；RAM payload 由 memory allocator 单独预算，不能在 FMC 元数据重复计费。不为未启用 target kind 预留空 handler。

Unsupported 表示没有该 target/retention/运行切换能力，OS_CONFIG_CONFLICT 表示 geometry/timing/clock 引用矛盾，Busy 表示实际使用者不允许停止，Timeout 表示截止时间内尚未完成且保留真实状态，OS_IO_ERROR 表示硬件序列失败。成功 Close 没有关闭 RAM 的含义，接口查询 OK 不证明系统内存健康。

验收逐项：geometry/容量及 overflow；ns 向上取整、refresh 上限及补偿；共享 bank 冲突；未 Ready 时 allocator/DMA 拒绝；初始化命令顺序与最小等待；active heap/code/stack 重初始化拒绝；未使用 bank 可重配；self-refresh安全路径数据保持；失败与恢复失败状态真实；NOR/NAND/LCD 进入各自消费者且不能误入 RAM allocator。Host 验证计算/状态，H7 板测验证 refresh/timing/retention/安全执行，二者不能互替。


## 7. ABI、编码与首版容量冻结

含 abi 的输入输出采用 common容量/版本检查；`os_fmc_caps` 增三字段后，schema/生成头须以同一新增结构尺寸与相应ABI版本门禁校验，旧尺寸不能当新caps读取。schema内的geometry/timing记录属于受版本管理的描述，不直接持有pointer。选中controller数与每个controller的target/timing/command数从唯一canonical FMC aggregate及选中设备图导出，compiled硬上限仍为controller16/bank64/observer128/command256/timing128；observer实际容量从Core.Sessions及对应设备子配额承接，不能再手填第二套同义FMC计数。每controller`target_count*sizeof(os_fmc_register_plan)`、共享合并scratch、command游标及持久bank快照由tooling §15计入内部工作区/专业容量与InternalCriticalBytes峰值，初始化前不足拒绝，不在外RAM Ready前无预算malloc。OS_MEMORY_OP不为纯查询注册Request，FMC启用/重配是platform事务。

MEMORY detail固定：0x0101 GEOMETRY_MISMATCH、0x0102 TIMING_OUT_OF_RANGE、0x0103 REFRESH_UNSATISFIED、0x0104 SHARED_BANK_CONFLICT、0x0105 INITIALIZATION_FAILED、0x0106 ACTIVE_SYSTEM_MEMORY、0x0107 RETENTION_UNSUPPORTED、0x0108 DATA_VALIDITY_LOST。与memory服务0x0001段、QSPI0x0201段不冲突。backend及时序数据字段整数均是周期或ns已注明，不使用HAL枚举作为接口值。


## 8. FMC binding option aggregate 与初始化表的唯一 schema

```c
typedef struct { uint32_t offset, count; } os_fmc_option_span;
typedef struct {
  uint32_t first_command, command_count;
} os_fmc_init_sequence;
typedef struct {
  os_abi_header abi;
  uint32_t total_bytes, binding_version;
  os_fmc_option_span targets, sdram_timings, async_timings;
  os_fmc_option_span sequences, commands;
} os_fmc_options;
```

binding FMC option承载一个os_fmc_options头及其紧邻具名数组；span offset相对aggregate首字节，count为记录数，空span=0/0，各非空表按记录对齐且不重叠。targets stride=sizeof(os_fmc_target_desc)，sdram_timings=os_sdram_timing，async_timings=os_fmc_async_timing，sequences=os_fmc_init_sequence，commands=os_fmc_init_command。target.timing_index按kind引用SDRAM或async数组；initialization_sequence_index是sequences零基index，first_command/command_count完整落commands；无悬空sequenceID。DTS/DTB解析与生成C使用这一份owner字段，不维护平台另一份SDRAM profile。

init opcode冻结 CLOCK_ENABLE=1、PRECHARGE_ALL=2、AUTO_REFRESH=3、LOAD_MODE=4、SET_REFRESH=5、DELAY=6、TARGET_RESET=7、WAIT_READY=8；mode对应已校验sdram_mode_register；count在AUTO_REFRESH为次数、SET_REFRESH为plan的未编码refresh counter，其余0。`os_fmc_init_command.bank_mask`是**本controller逻辑bank集合**的u32位图：先验证target `bank_id<32`才取`UINT32_C(1)<<bank_id`，bit0仅逻辑bank0，bank1=0x2、bank2=0x4，可稀疏。有效mask仅为本controller已选且enabled target位的OR；不得命中不存在、disabled或另一controller的bank。被命令引用的bank_id>=32在Host P2与MCU Load/首次controller preflight明确`OS_CONFIG_CONFLICT`，不截断/重编号；未被任何命令选择的高编号观察target仍按其专业配置与Ready合同处理，不因caps.maximum_banks=64就声称u32命令可寻址64个bank。

仅`DELAY`允许`bank_mask=0`，它是**该sequence全局等待**，不是“所有bank”的通配符；其它opcode必须非零。CLOCK_ENABLE/PRECHARGE_ALL/AUTO_REFRESH/LOAD_MODE/SET_REFRESH的每个bit只可选SDRAM，TARGET_RESET/WAIT_READY按target kind真实支持检查；非零DELAY只作用所选target。共享sequence按每个引用controller自己的bank集合验证/执行一次，阶段只推进实际选中的target；Host与MCU核每target必需命令顺序、最低延时、mode/count与完整覆盖，不能让SoC猜逻辑阶段。Host字段仍为`FmcInitCommand.BankMask:uint`、唯一source schema `os_fmc_init_command.bank_mask` recordId1045/fieldId2，同一u32进入C/DTB，不接受STM32原始`FMC_SDCMR_CTB*`位。MCU在任何`backend.configure/execute_init`前复核；SoC binding把逻辑位按该controller的编译事实映射为私有寄存器选择/命令格式，先验证整组可编码和可同发再写，缺映射/不支持组合`OS_CONFIG_CONFLICT`且零写入，不把逻辑mask直接OR进寄存器，也不从bank_id推断物理STM编号。硬件写入失败仍按core06保留故障。最低powerupdelay来自target.power_up_delay_ns，初始化delay不得低于器件要求。SDRAM burst_type=0 sequential/1 interleaved、write_burst_mode=0 programmed/1 single，burst_length只允许1/2/4/8/支持的full-page编码256，CAS/readpipe/rank值由真实caps验证；load_mode与独立CAS/burst字段必须一致，不让两份模式相互覆盖。

SRAM/NOR timing记录含完整addresssetup/hold/data/busturn/access/recovery/wait/synchronous；NAND target含page/spare/pagesperblock/ECC，async记录给timing；LCD target含command/data offset及async timing。register_plan完整携带上述已归一化geometry/width/CAS/burst/timing/wait/NAND/LCD参数，不要求BSP从私有板默认值补齐。backend configure按plan数组只写实际寄存器；初始化command随后逐条execute_init，OS工作区保留到调用结束。

retention/clock安全关键执行唯一接口位于[厂商接入SDK](../core/03-bsp-porting.md)的os_arch_critical_ops注册、os_arch_critical_preflight与os_arch_critical_execute，plan的FMC typedpayload为本页os_fmc_register_plan数组；内部执行phase引用immutable old/new计划，不产生另一publisher。没有注册安全执行能力时不调用enter_self_refresh开始运行切换。


external_memories记录以controller_device_id与bank在FMC option.targets中选择唯一target；同一controller可共享同一个完整option aggregate，不能重复创建bank。region_id就是规范backing身份，base/length必须等于选中target.geometry.mapped_base/capacity_bytes；enabled/status与device节点开关必须一致，任何不一致Load拒绝。rank_count来自该target唯一geometry，DT规范化容量公式包含rank项，不存在平台独立rank默认。



## 9. 稳定目标身份与后端注册

os_fmc_target_desc.controller_device_id/target_device_id为公共u64 Device身份，backing_id为u32物理storage身份；controller/bank/target三元组必须唯一且target的registry parent为controller，bank不能重复映射到另一个target。RAM目标backing非零，external_memory.region_id必须等于该字段，base/length等于geometry；bank_info.target_id就是target_device_id，bank_info.backing_id相同，实际报告不能运行时新造一套bank身份。NOR/NAND/LCD在此FMC RAM报告路径backing_id=0，不得因CPU映射可读而声明RAM/AllocatorEligible；其Flash/显示backing由各专业消费者按自己类型登记。

按common8字节u64对齐，target_desc字段offset：controller0/target8/backing16/kind20/bank24/clock28/pin32/power36/geometry40/timing88/sequence92/CAS96/burst100/type104/write108/readpipe112/readburst116/powerup120/refreshrows128/mode132/ECC136/page140/spare144/pagesper148/lcdcommand152/lcddata156，sizeof=160。register_plan同样携带这些身份，sizeof=208；actualbankinfo及normalized report引用同身份，不依据数组位置或随机运行生成ID。aggregate targets stride因此固定160，schema/generator/typed DTO须同时更新，不为plain描述增加hash。

os_fmc_backend_register输入controller为core02映射的os_descriptor_id，不是DeviceID强转；必须存在并映射到FMC controller家族，ops ABI/caps与已编译binding一致。context为厂商private controller状态，不是descriptor option或默认配置权威；框架每次调用ops传注册context。describe/configure/execute_init/get_actual_state必需；self-refresh两方法必须成对且仅在真实caps支持时必需，否则NULL且调用Unsupported。ops表/context/代码永久驻留且不受其管理external memory重配影响。注册只在启动或本节受控候选registration window允许；metadata-only的同物理不同binding generation重叠不要求先销毁旧Session，真正configure/硬件动作仍必须满足旧Session/Request/memory placement等安全屏障；重复同(descriptor,generation)返回OS_CONFIG_CONFLICT；同物理controller的不同binding generation仅可按下述候选重叠规则登记，运行盲替换OS_BUSY。首版无unregister，不销毁仍被provider引用的context；固件实例寿命内保留注册。非法descriptor/family分别OS_NOT_FOUND/OS_TYPE_MISMATCH，ABI错OS_VERSION_MISMATCH，缺必需方法OS_INVALID_ARGUMENT。注册成功不等于初始化Ready。

**发布前注册**只在[core02唯一候选registration window](../core/02-device-namespace.md)读取registration frame中的完整DeviceId/generation/descriptor/family/binding/role及借到window结束的snapshot，不调用active-only DescriptorAcquire或用epoch0冒充运行epoch。Board在同一窗口先将该候选snapshot中已验证的FMC options附到controller并取得自己长期snapshot/options pin，再注册既有FMC backend ops/context；attach与register只预留静态controller/bank、核span/cap/身份，**零HAL/configure/硬件动作**，失败逆序清理未发布引用。发布后Owned binding查询仍走os_registry_descriptor_acquire/get_info/release。物理adapter键是(descriptor_id,generation)及同代DeviceId/binding一致性，BootOnly→Ready或兼容frame复制同一context不因epoch变化重造controller；每次initialize/Request/DMA/resource动作另从当前兼容active frame取得执行epoch，旧已接纳操作仍持旧epoch。每frame retire只drop其引用，最后frame/Session/Request/observer安全drain后才按已批动态合同最终retire一次；Busy保留原frame reaper owner，不能BootOnly frame退役就释放Ready正用context。资源lease仍独立。当前FMC/QSPI是固件编译静态controller port注册，不支持运行装卸backend机器代码；DT启停/重配不撤销compiled注册或释放永久context。失败候选保留受控注册/故障记录直至正常资源恢复或产品冷启动，不能用dynamic Discard强撤后台引用。

同一稳定controller DeviceId/descriptor、同一compiled binding和同一永久backend ops+context可在不同binding generation保留不同immutable options/bank rows。overlap须target/backing一一一致，并在候选backend注册时复核；仅BackingID相同不证明同物理。该候选阶段仅元数据、零硬件动作；真正写硬件仍须唯一transition的旧Session/Request/observer/mapped/DMA/heap/code/stack全部安全屏障。每个binding独立持snapshot，final retire只释放该binding引用，不销毁另一binding仍用的永久physical context。专业controller/bank/timing/command池与Host P5按old+candidate+retained同时存活record数计峰值，不能按去重后物理controller个数定池；不足在硬件副作用前NoMemory。descriptor稳定但same-physical证明不符则ConfigConflict。H723已发布外部UMM heap不能安全撤回时，改变其FMC timing/geometry仍Busy/Unsupported；未获批在线heap迁移。

该old+candidate+retained专业record峰值同时纳Host P5；只按去重物理controller数计池不合法。

## 10. 施工文件、内部bank记录与完整入口分派

拟定upper实现`drivers/typed/fmc/fmc_core.c`、`fmc_timing.c`、`memory_domain.c`及私有`fmc_internal.h`，backend头仍为`include/nuttx/typed/backend/fmc-memory.h`。已有`arch/arm/src/stm32h7/stm32_fmc.c`具备SDRAM命令、timing、control及refresh寄存器操作，`stm32_allocateheap.c`有早期`stm32_fmc_init()`调用；拟由`modules/soc/st/stm32/h7/h723/native/typed/fmc.c`适配实际操作，并将typed模式下早期调用接入core06唯一引导协调器。旧BOARD宏初始化不能与新目标表同时执行，未启用typed实例的迁移边界按产品构建选择，最终每个控制器只有一个初始化owner。

controller record持descriptor/snapshot、ops/context、bank索引、共享timing求解工作区和串行执行标志；bank record持稳定target/backing身份、规范目标引用、actual clock/state、初始化完成位置和allocator发布位。observer handle只持record引用及Closing/Closed状态，不创建memory资源owner。资源依赖计数由core06持有；FMC不得再维护决定关电的私有refcount。

controller mutex只保护计划/状态提交；调用execute_init或等待ready时释放普通锁，以内部执行引用防止并发重配。平台事务门禁保证同controller共享寄存器只存在一个变更者；查询读取最后提交实际状态，不在查询里触发初始化。固定工作区存全部bank plan及命令游标，不在任务栈构造数组。

| 全部现有入口 | 唯一执行流程 | 错误/副作用 |
|---|---|---|
| fmc_open/close/release | core02同Session发现与观察引用 | 不初始化、不关RAM；Close超时保留Closing |
| fmc_get_caps/get_banks/get_bank | controller只读快照/稳定bank key | 不存在NotFound；列表容量不足零写入并报所需数量 |
| memory_domain_open/close/release | 独立observer slot→target/backing核对→观察引用 | 非RAM目标TypeMismatch；未Closed最后release Busy |
| domain_get_state/get_geometry/query_retention | 复制bank actual/规范geometry/真实能力 | 不做RAM破坏性探测，不以查询OK证明健康 |
| fmc_backend_register | descriptor身份→ABI/required ops→永久实例绑定 | 重复ConfigConflict，错误不启动控制器 |
| backend describe | 返回控制器实际支持集合 | 不读取尚未Ready目标RAM |
| backend configure | 所有bank已求解→一次整组字段范围/共享/编码/时钟预检，失败零写入→写寄存器 | 成功仅Configured；写入中途失败记录actual，不发布RAM |
| backend execute_init | 验证具名command→执行→观察完成→满足最短delay | Timeout/IoError停在真实阶段，不继续后续command |
| backend get_actual_state | 控制器/协议状态观察 | 未知不能填Ready或数据有效 |
| backend enter/leave_self_refresh | 仅core03安全上下文且全部master停止→命令→确认 | 不支持Unsupported；失败不放CPU/依赖 |

观察API与平台停机并发时保持record寿命，状态可返回Unavailable但句柄不改绑新target。Close观察者不会改变allocator发布位；使用中的系统RAM禁止因最后observer释放而shutdown。

### 10.1 冷初始化与发布算法

```
validate all targets and shared controller constraints before first write
acquire boot parent closure using internal static graph storage
observe actual clock; solve timing for every enabled bank
configure(plans); mark Configured only after successful observed control setup
for each selected sequence command:
  execute_init(command, deadline); record completed index only on success
mark Initialized; get_actual_state each RAM target; require real Ready
collect MPU/cache/region actual report; normalize candidate including reservations
platform commit: publish Ready report epoch with allocator gate still closed
core06 builds parked engine/dispatcher and all extra kernel objects while KMM/UMM remain internal-only; verify internal addresses and budget
install approved free extents into allocator; open allocator gate; mark eligible
open worker gate and hand off the same boot node/lease records; then allow Session admission
on any earlier failure: allocator receives no extent; keep Unavailable and rollback safely
```

allocator gate在publish与首次可分配之间一直关闭，避免读到Ready后从尚未安装或未核对reservation的区间分配。安装阶段必须在提交前预留所有元数据并验证范围，使发布后安装不产生可预期容量失败；架构/heap接口无法保证时将安装置于不可见事务准备阶段再统一开放。首次交给通用NuttX heap的区间以后不假设可以任意撤回；heap/code/stack固定placement依赖随系统寿命保留。系统已使用内存发生不可恢复错误采用core03 fatal recovery，不能声称关闭新分配能修复现有对象。

pool与heap从同backing reservation扣除不同、不重叠extent。ReportPublished未必AllocatorEligible：ROM、MMIO、NOR/NAND/LCD及未选择纳入allocator的RAM永不因映射地址存在而入heap。早期internal工作区也作为reservation排除，不把自身覆盖。

### 10.2 时序求解、retention与失败保留

求解先校验ns/Hz乘积可表示，或采用有检查的商余分解实现ceil/floor；不允许溢出后取模。普通字段以器件minimum cycle与时间约束取严格较大值，按共享mask对全部适用bank归并，随后由SoC对整组未编码plan预检/编码，不能逐bank写入让后者覆盖前者。refresh采用每次最大间隔向下取整，扣产品safety与SoC fixed latency，再取不超过上界的合法counter；`upper>caps.max`取max合法，`upper<min`/耦合不可编码才拒绝。不能用minimum timing的向上取整算法处理refresh；非SDRAM继续async路径且refresh为0。

运行retime预先根据候选clock求解old/new计划。critical中先Observe真实clock；若与求解前提不匹配，不在外存停用期间分配/运行未准备solver，而进入受控恢复。允许的实际频率范围必须在prepare时已证明对应plan满足所有时序；否则确切频率不符即失败。旧目标恢复同样需观察，不能把旧plan写回当作数据必然有效。冷init sequence不用于retention exit，不重新LOAD_MODE/清空现有数据。

| 故障位置 | 必须保留/返回 |
|---|---|
| geometry/时序/共享冲突 | ConfigConflict，configure次数0、allocator发布0 |
| command N超时 | Timeout且游标停N前，Ready/eligible均未发布 |
| actual Ready确认失败 | IoError/Unavailable，不能靠内存读写探测补成功 |
| active heap geometry变更 | Busy/ACTIVE_SYSTEM_MEMORY，硬件写次数0 |
| self-refresh后clock apply失败 | 内部恢复路径保留parent lease及CPU屏障，恢复前不开放访问 |
| retention数据有效性无法确认 | DATA_VALIDITY_LOST，domain Unavailable；系统RAM触发fatal profile |
| 一bank失败且共享寄存器影响另一bank | 受影响共享闭包均保留；不能仅回滚失败bank并误关controller |

验收需分别给出正常冷启动每条命令顺序/最短延时、未Ready时allocator分配失败、两个bank共享字段合成、有效范围内ns边界取整与refresh边界、observer close不关RAM、retime保留数据及上述失败注入结果。Host静态/模型验证和真实H7时序/retention板证据分开归档；本轮只定义设计。
