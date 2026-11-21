# 运行兼容、服务停机hooks与诊断

Contract version：1.0。状态：产品设计候选，尚未批准实施。

## 1. 职责与边界

本模块唯一拥有runtime服务与硬件重配的prepare/freeze/commit/restore/release契约、软件FD边界及诊断快照API。核心结果引用[core01](01-c-api-contract.md)，registry/gate/epoch引用[core02](02-device-namespace.md)，Request/drain引用[core05](05-request-event-lifecycle.md)，切换协调器归[platform02](../platform/02-device-tree-dynamic-config.md)。它不能自行apply硬件或发布第二份graph/report。

普通file POSIX/FD、network socket FD和pipe/poll/dup等非硬件PAL机制保留。C#仅是上层运行兼容约束，不新增语言包装。FS内部block/MTD与network controller内部改typed，应用file/socket ABI不变。CAN_RAW直接硬件访问迁typed CAN，不删除通用socket基础。

Console向stdio与标准流提供软件服务FD，内部typed UART；Shell只消费UART完整分隔符packet并在普通服务worker解析命令，具体契约见[Console/Shell](../services/01-console-shell.md)。不实现TTY/termios行规、history/echo或逐字符编辑，不能借软件FD恢复UART硬件ioctl。独立串口库若直开UART FD属于应迁移消费者，不能用runtime兼容作为豁免。

## 2. 服务描述与计划

```c
typedef uint32_t os_runtime_service_id;
typedef struct os_runtime_service_cookie os_runtime_service_cookie;
typedef struct os_runtime_service_transition os_runtime_service_transition;
typedef struct {
  os_abi_header abi;
  os_runtime_service_id service_id;
  uint32_t kind;
  const os_device_id *consumers;
  uint32_t consumer_count;
  uint32_t capabilities;
  uint32_t reserved;
} os_runtime_service_desc;
typedef struct {
  os_abi_header abi;
  os_epoch source_epoch;
  const os_device_id *affected_devices;
  uint32_t affected_count;
  uint32_t action;
  os_deadline deadline;
  uint32_t remove_cause;
  uint32_t reserved;
} os_runtime_service_options;
typedef struct {
  os_abi_header abi;
  os_result result;
  os_epoch effective_epoch;
  os_runtime_service_id failed_service;
  uint32_t phase;
} os_runtime_service_result;
```

service ID非0，kind为STORAGE1、NETWORK2、CONSOLE3、CPU_MEMORY4、OTHER_TYPED_SERVICE5。consumer数组是该服务实际依赖Device ID，不另写资源图；framework按现役registry闭包选受影响服务；唯一STORAGE manager始终参与每次transition，再按其内部mount表与同一graph筛选，规则见§7.5。descs/ops永久有效，注册时复制identity/consumer表进预算内metadata，不能借短生命周期调用栈。

capabilities bits：SAFE_FREEZE0x1、SAFE_RESUME0x2、NEEDS_UNMOUNT0x4、PRESERVES_FD_IDENTITY0x8；不支持安全冻结不能硬切，必须Busy/Unsupported。action为RECONFIGURE1、REMOVE2、SUSPEND3、RESUME4。remove_cause为PLANNED=0、PHYSICAL_LOSS=1；reserved=0，非REMOVE必须cause0，结构ABI size按本地目标版本更新。PHYSICAL_LOSS只能由§7.6同source身份真实证据授权，不是跳过flush选项。phase为PREPARED1、FROZEN2、COMMITTED3、RESTORED4、FAILED5。flags不隐藏policy：description只声明能力，实际服务状态由hook报告。

## 3. typed hooks与调用接口

```c
typedef struct {
  os_abi_header abi;
  os_result (*prepare)(void *context,
                       const os_runtime_service_options *options,
                       os_runtime_service_cookie **out);
  os_result (*freeze)(void *context, os_runtime_service_cookie *cookie,
                      os_deadline deadline);
  os_result (*commit)(void *context, os_runtime_service_cookie *cookie,
                      os_epoch applied_epoch);
  os_result (*restore)(void *context, os_runtime_service_cookie *cookie,
                       os_epoch actual_epoch);
  os_result (*release)(void *context, os_runtime_service_cookie *cookie);
} os_runtime_service_ops;

os_result os_runtime_service_register(const os_runtime_service_desc *desc,
                                      const os_runtime_service_ops *ops,
                                      void *context);
os_result os_runtime_services_prepare(const os_runtime_service_options *options,
                                      os_runtime_service_transition **out);
os_result os_runtime_services_freeze(os_runtime_service_transition *transition,
                                     os_deadline deadline,
                                     os_runtime_service_result *out);
os_result os_runtime_services_commit(os_runtime_service_transition *transition,
                                     os_epoch applied_epoch,
                                     os_runtime_service_result *out);
os_result os_runtime_services_restore(os_runtime_service_transition *transition,
                                      os_epoch actual_epoch,
                                      os_runtime_service_result *out);
os_result os_runtime_services_release(os_runtime_service_transition *transition);
```

只平台switch/PM协调器调用prepare/freeze等内核方法，不向普通应用开放绕过配置owner的入口。Register在启动前，所有hooks必需；永久context到系统关机，重复ID返回ConfigConflict，启动后替换Busy。private cookie为该服务唯一preparation上下文，由service hook持有受控storage，不承载无类型执行命令。

Prepare核对source_epoch与现役gate token，把affected ID列表复制/绑定到transition并持有core02旧graph/report引用；按service ID排序调用prepare，成功cookie保留。Prepare只检查能力和预留元数据，不断开FD或flush介质；失败逆序release已准备cookie，成功才返回token。payload中CPU memory使用约束不能靠一个服务声明自动搬迁heap对象。

Freeze逐服务调用freeze：阻止新的受影响I/O，排空或明确失败当前I/O，并按PLANNED完成必要持久化/队列冻结，或按§7.6完成确证loss隔离，返回OK仅表示服务访问已不妨碍停硬件。已冻结部分与cookie保留至commit/restore；Timeout不能自动解冻或释放graph，需要继续Freeze同token或由协调器Restore旧实际状态。无外部调用者能跳过该状态直接变硬件。

Commit在actual_report与registry新epoch已发布、相关backend实际Ready或已确认Unavailable后调用，依据实际状态更新服务视图；它不能自行发布epoch或启动未Ready设备。所有prepared项按实际状态完成各自commit或restore前registry gate保持关闭。Restore只按已确认实际恢复的epoch解除原冻结/恢复软件状态，失败保持该服务Failed/Unavailable及必要cookie；不能说原FD还在就等于介质/连接已恢复。

Release仅在每个prepared项分别已Committed或Restored，且无访问/恢复工作引用cookie时成功；允许同transition逐项结算不同，global phase只是摘要。旧FD/dirty/父Session由mount槽独立保留本身不构成cookie访问；其余Busy。成功逆序调用cookie release并归还transition/旧graph/report引用。release hook失败保留该cookie及父依赖，不强行释放。外层registry Finish才最终开放Ready gate，service不能私自放行会使用未发布配置的请求。

## 4. storage、network与console具体行为

Storage prepare检查mount、打开文件、dirty cache、pending writeback、分区/介质变化。PLANNED配置先阻止新写入，flush到该Block/MTD持久化契约，等待在途后冻结；需要unmount且仍有活动使用者返回Busy。确证PHYSICAL_LOSS逐槽按§7.6安全隔离，保留FAULT/dirty/错误，不要求不可能的写回，不宣称持久化。不能通过取消请求假装已持久化，也不能强杀写入或重初始化仍承载FS缓存/heap的RAM。实际恢复失败后旧FD依旧存在，但该介质I/O返回真实Unavailable/IOError。

Network freeze协调协议栈停止受影响NIC队列、排空已接纳packet/lease并报告link down或临时不可用；socket对象/FD不销毁，未受影响网络接口继续。重配允许连接中断或packet失败，commit根据实际link状态恢复队列，不承诺TCP连接透明保持；socket错误通过既有PAL errno/I/O语义传达。

Console freeze序列化输出与输入ring，停止向typed UART提交新请求，完成已接纳请求和订阅drain；软件stdin/stdout/stderr FD保持。无法安全停console而产品要求持续输出时prepare拒绝或选已编译独立console通路，不能保留UART硬件FD兼容层。terminal状态与硬件line配置的owner分开。

CPU_MEMORY服务只声明实际code/stack/heap/XIP依赖，无法停止活对象时Busy；安全self-refresh/内部critical路径依core03与memory模块，不因为service Frozen就宣称外存可断电。runtime可见错误沿既有接口映射（Busy→EBUSY/明确重试，不可用→ENODEV或对应I/O错误），具体PAL保持原ABI，不新建语言桥接。

## 5. 诊断接口与版本清单

```c
typedef struct {
  os_abi_header abi;
  os_device_id device;
  os_epoch epoch;
  uint64_t accepted_requests;
  uint64_t completed_requests;
  uint64_t rx_overflow;
  uint64_t callback_pending;
  uint32_t request_slots_used;
  uint32_t request_slots_high_water;
} os_device_diagnostics;
typedef struct {
  os_abi_header abi;
  uint16_t contract_major;
  uint16_t contract_minor;
  os_module_id module_id;
  uint64_t capabilities;
} os_contract_info;

os_result os_device_get_diagnostics(os_device_id device,
                                   os_device_diagnostics *out);
os_result os_contract_get_info(os_module_id module_id, os_contract_info *out);
```

查询只读一致快照，不阻塞dispatcher；不返回指向临时内存的内部表。module_id是下表独立编译模块身份，与Device、实例descriptor和family不同；capabilities表示该module启用能力，不冒充Device专业caps。current epoch与request/device可关联，detail trace可裁剪。完整master→region/routing/unknown矩阵通过platform01 query唯一提供，不复制矩阵算法。

### 5.1 固定模块catalog

| os_module_id | 常量（OS_MODULE_前缀） | 模块 |
|---:|---|---|
| 1 | C_API | core01 |
| 2 | DEVICE_NAMESPACE | core02 |
| 3 | BSP_PORTING | core03 |
| 4 | RUNTIME_SERVICES | core04 |
| 5 | REQUEST_LIFECYCLE | core05 |
| 6 | RESOURCE_STARTUP_PM | core06 |
| 7 | PLATFORM_PROVIDERS | core07 |
| 8 | MEMORY_MASTER_DMA | platform01 |
| 9 | PLATFORM_DESCRIPTION | platform02 |
| 10 | CAN | can |
| 11 | SPI | spi |
| 12 | I2C | i2c |
| 13 | UART | uart |
| 14 | GPIO | gpio |
| 15 | TIMER | timer |
| 16 | PWM | pwm |
| 17 | ADC | adc |
| 18 | DAC | dac |
| 19 | SDMMC | sdmmc |
| 20 | BLOCK | block |
| 21 | MTD | mtd |
| 22 | ETHERNET | ethernet |
| 23 | USB_HOST | usb-host |
| 24 | USB_DEVICE | usb-device |
| 25 | DISPLAY | display |
| 26 | CAMERA | camera |
| 27 | AUDIO | audio |
| 28 | SENSORS | sensors |
| 29 | RTC | rtc |
| 30 | WATCHDOG | watchdog |
| 31 | ENTROPY | entropy |
| 32 | CRC | crc |
| 33 | FMC_MEMORY | fmc-memory |
| 34 | QSPI_OSPI | qspi-ospi |
| 35 | CONSOLE_SHELL | services01 |
| 36 | HOST_CONFIG_COMPILER | tooling01 |

这是SDK/schema生成模块manifest的唯一数值源，禁止按目录排序或数组index重新编号；新增模块追加明确记录，删除不复用旧值。SoC ports是适配实现，报告归其逻辑模块，不另伪造某实例module_id。MCU compiled catalog只返回已链接本地模块的契约，未链接的合法模块ID返回NotFound（例如Host36仅PC存在），未知/0 ID为InvalidArgument。Host产物manifest记录同一module ID/version，不把code的config版本混成实例generation。schema/编译器与BSP两个独立实现读本表得到相同数字。

`drivers/typed/core/diagnostics.c`现有五条bootstrap编译模块记录保持原顺序及id/major/minor/capabilities值，只移到私有`diagnostics_layout.h`的**一份**`OS_TYPED_BOOTSTRAP_MODULE_ROWS(X)` X-macro作者清单；同一头以每行`+1`生成编译期`OS_TYPED_BOOTSTRAP_MODULE_COUNT`。`diagnostics.c`由该清单展开`g_modules[OS_CFG_COMPILED_MODULES]`初始化并以该count初始化`g_module_count`，静态断言`OS_CFG_COMPILED_MODULES >= OS_TYPED_BOOTSTRAP_MODULE_COUNT`。前者是产品物理slot quota、后者才是初始逻辑条数，不能把本节最大module ID36、selected包数或bootstrap条数反推为数组容量；满时原`os_typed_contract_register`返回`OS_NO_MEMORY`，不截断/自动扩容，查重/追加/查询规则不变。清单与计数是静态C数据/编译期展开，不新增任务栈大临时对象或runtime分配路径。

原TargetAbi TYPE `id=65632`已由`diagnostics_layout.h`提供owner头；同一次目标C小probe可从该头读取`OS_TYPED_BOOTSTRAP_MODULE_COUNT`，作为[Host §15](../tooling/01-host-platform-config-compiler.md)的P0最低quota事实。core固定`CONSTANT id=8,name=CoreBootstrapModuleCount,parentId=0,expression=OS_TYPED_BOOTSTRAP_MODULE_COUNT`紧接既有core常量1..7，原`target-abi-v1.json`和`targetabi/produce.py`的固定集合/其余CONSTANT范围同批改为core 1..8、包native scalar仍用`0x1000..0xffff`；不为本数再造ID图、头文件或probe。此处只是已审实施合同，本轮未据此宣称C源或目标编译通过。

diagnostics counter为u64，更新可用architecture安全原子/锁；query不会改变状态。饱和至UINT64_MAX并记录counter overflow诊断，不绕回使累计量误导；counter仅观测，不作为业务决策权威。所有结构保留common abi头、读取失败out unchanged。

## 6. 失败、预算、实施落点与验收

CORE runtime detail0x0500..0x05FF：SERVICE_NOT_FREEZABLE0x0501、STORAGE_MOUNT_BUSY0x0502、FLUSH_FAILED0x0503、NETWORK_QUEUE_BUSY0x0504、CONSOLE_BUSY0x0505、SERVICE_RESTORE_FAILED0x0506、LIVE_MEMORY_DEPENDENCY0x0507。数据/协议失败保留其专业domain，不用这些detail掩盖硬件原因。

预算明确service注册数、consumer引用总量、同时transition数1、cookie和结果容量、诊断计数开关。Prepare不无限堆分配；参数深复制/引用均受预留预算。未使用FD服务不链接其hook，但保留runtime实际依赖接口，不能因硬件API裁剪删除pipe/poll等基础。

拟定header：`include/nuttx/typed/runtime_services.h`、`diagnostics.h`；实现：`drivers/typed/core/runtime_services.c`、`diagnostics.c`；FS/network/console在各自服务目录实现typed ops并消费family接口，不增加语言包装代码。core02/平台协调器共享epoch/gate，不另建配置authority。

验收：file/socket/stdio FD正常；硬件UART无FD兼容入口；Prepare零硬件/I/O副作用；Freeze先阻止新I/O；PLANNED flush真实完成，确证loss安全隔离但保留dirty/错误；Timeout保留cookie/graph可继续或安全restore；commit依实际新epoch；恢复失败如实Unavailable且引用不早释放；活动FS/外存对象拒绝危险切换；网络packet终态和link可见；counter/schema布局与资源容量；全模块导出/类型owner唯一。

## 7. 服务事务与诊断实施细化

### 7.1 私有表、hook次序与恢复游标

`runtime_services.c`拟定义只读`ServiceRegistration`表（service_id排序，复制consumers、ops引用/context）、唯一`ServiceTransition`（source/actual epoch引用、affected列表、逐服务cookie及phase、next_prepare/freeze/commit/restore/release游标、in_call标志）。每项另存prepared/frozen/committed/restored/released事实位，phase是对外摘要，不能仅一个全局phase猜已完成哪些副作用。所有容量由生成产品profile的service数、consumer总数及每服务cookie预算提供；transition固定一个。注册表与诊断表为不同索引，不用module_id当service_id。

事务mutex仅保护transition身份、游标与in_call；任何hook在锁外执行。协调器串行推进同token，第二个并行推进返回Busy，不同时进入同一个hook。hook返回后重获锁提交这一项完成位，下一次从首个未完成项继续。各hook成功后不重复调用；失败freeze/commit/restore允许同cookie重试，hook必须保留自己的阶段游标，禁止重复flush已确认区间、重复Close已回收handle。prepare返回失败不得交付cookie且须撤自己的尚未发布reservation。没有引用进入用户callback线程，所有hook普通协调worker执行。

prepare按service ID升序，freeze同序，commit同序；restore按成功prepare的逆序处理，包含已经开始但返回失败的freeze/commit项，不能只恢复FROZEN标志项而漏掉部分副作用。restore还原的目标是协调器给出的真实actual_epoch，不能由cookie旧epoch自行重启硬件。release逆序处理每个已准备cookie，成功项立即标released且不再调用；失败项保留，后续重试从此项继续。prepare中途失败的反序release若失败，框架保留内部清理记录、graph及该cookie，返回原prepare失败且*out=NULL；阻止下一事务Prepare（Busy），由§7.4的唯一coordinator清理任务按确定调度继续，不向调用者丢一个无法取回的隐藏外部token。清理记录占唯一transition槽并在§7.4内核诊断记录标failed_service/phase，不能默默泄漏或强制free。

prepare不能flush或关闭FD；freeze第一步在服务自身锁内拒绝新影响I/O，再放锁执行planned flush/drain，或§7.6确证loss的drain/安全隔离。freeze失败时该服务仍冻结或正在冻结；绝不能先重新开放再返回Timeout。commit/restore成功只是准备好新的服务视图；对应用新I/O的gate仍由registry Finish统一打开。恢复失败标服务Unavailable，保留所有尚被恢复worker使用的cookie和设备依赖。

### 7.2 全入口覆盖与数据持有

| 入口/ops成员 | 实现步骤与失败后状态 |
|---|---|
| os_runtime_service_register | 启动前检查ABI/ID/全部ops及consumer身份，预留metadata，复制consumers后一次插入排序表；重复ConfigConflict，启动后Busy，失败零注册 |
| os_runtime_services_prepare / ops.prepare | 校验owner协调上下文/source epoch/能力，预留唯一transition及所有项，按§7.1调用；成功持有old graph/report，失败反序清理 |
| os_runtime_services_freeze / ops.freeze | 从首个未frozen项继续，deadline贯穿所有服务而非每项重新计时；Timeout保留cookie和I/O gate，out报告失败项与实际阶段 |
| os_runtime_services_commit / ops.commit | 验证applied_epoch等于已发布actual epoch；逐项绑定实际Ready/Unavailable状态，失败保留已完成位不回滚软件假状态 |
| os_runtime_services_restore / ops.restore | 协调器确认硬件实际恢复后逆序恢复，失败项保留Unavailable；参数epoch不匹配拒绝且不进hook |
| os_runtime_services_release / ops.release | 每个prepared项分别Committed或Restored且cookie访问0才逆序release；中途失败保留未释放项，成功项不重做 |
| os_device_get_diagnostics | 按device pin现役诊断record，在其短锁一次复制计数、epoch和slot快照；NotFound/ABI失败out不变，不碰硬件 |
| os_contract_get_info | 检查catalog合法ID，再查已链接module只读表；未知InvalidArgument，未链接NotFound，成功复制固定记录 |

`diagnostics.c`使用每Device短锁保护u64饱和计数和high-water；更新只在对应接纳/终态/队列丢弃/派发退出的实际线性化点发生。accepted仅Submit成功接纳加1，completed仅Terminal发布加1，request_slots_used在pool reservation成功增、rollback/Release减，high_water取实际最大值；callback_pending计尚未退出的已承诺接收者。GetDiagnostics与这些更新同锁，不能混合两次epoch的数据。Removed记录在core02退休元数据寿命内仍可按ID查其最终计数，回收后NotFound；不得为诊断无限保活所有已拔设备。

### 7.3 真实源码接入与退出

核对当前树，普通FD实现已在`nuttx/fs/vfs/fs_open.c`、`fs_dup.c`、`fs_poll.c`及`fs/inode/fs_files.c`；原NSH入口已在apps的`system/nsh/nsh_main.c`。这些都是existing，typed core及服务hooks为proposed。保留既有普通FD调用链；拟议Console软件FD adapter为`nuttx/drivers/typed/services/console_fd.c`，消费既有file对象/FD table，具体软件FD规则唯一见services01。原NSH不作为本服务入口，不宣称自动兼容。

启动顺序：先初始化service表/诊断池，注册产品实际启用的FS/network/Console/CPU_MEMORY服务，验证consumer对现役描述可解析，封闭注册阶段，再允许平台switch；任一必需注册失败时不启用switch能力。退出先阻止新transition，完成或安全restore当前事务，再让各服务关闭其I/O及外部引用，最后释放注册metadata；没有运行unregister API，不伪造动态删除。硬件仍使用的cookie/CPU_MEMORY引用使退出Busy并保留恢复worker。

| 确定场景 | 验收结果 |
|---|---|
| 3服务prepare第3项失败 | 第2、1项逆序release，FD与硬件零变化；清理失败则新Prepare Busy且cookie可追踪 |
| freeze第2项Timeout | 第1项不重复freeze，第2保留进度，第3尚未执行；同token可继续或Restore |
| commit第2项失败 | 第1完成位保留、全局gate仍关闭，不能让第1提前提交硬件I/O |
| release逆序第2项失败 | 已释放项不二次release，失败与余项仍持引用；重试后才释放transition |
| dirty存储flush失败 | 失败向上传递，介质未被宣称可断电，普通FD仍存活且返回真实错误 |
| NIC重配 | 未受影响socket可继续，受影响packet按专业终态结算，不宣称TCP透明保持 |
| counter达到UINT64_MAX再更新 | 保持饱和值，记录溢出；查询不绕回、不影响业务状态 |

这些是后续实现的执行判据；当前只核对源码路径和文档，不执行服务/FD测试。

### 7.4 Prepare失败后的无外token清理任务

此流程仅处理Prepare中已成功取得的cookie；Prepare无硬件/I/O副作用，故撤销其reservation不要求Committed/Restored。`runtime_services.c`在唯一ServiceTransition内部增加`cleanup_state`（NONE/PENDING/RUNNING/FAULT）、`cleanup_next`逆序索引、`cleanup_enqueued`、`cleanup_attempt`、`cleanup_due_ns`、`cleanup_failed_service`、`cleanup_last_result`、尾部引用归还完成位和源epoch诊断字段；全部存于原已预留transition记录，不另分配队列节点。以上是私有运行状态，不是新增公开结构或profile输入。

1. 第j项prepare失败后，当前Prepare线程按既有逆序release前缀回滚。若第i项release返回非OK，先在事务mutex内记`cleanup_next=i`、保留该项cookie及0..i所有未释放项、按下面第3/4步立即分类该首次失败：Busy/Timeout标PENDING并设置首次10ms到期，其它错误标FAULT并记录诊断；设置一次性enqueued位，将该记录链接到既有platform coordinator worker的内嵌待办槽，再唤醒该worker，最后返回原prepare失败且*out=NULL。下一次Prepare看到PENDING/RUNNING/FAULT均Busy，不覆盖旧记录。此前已成功release的项均标released，不再访问。工作线程取得记录时清enqueued；FAULT只保留诊断而不调用hook，PENDING尚未到due则安装/维持timer后退出，到期才置RUNNING调用hook。整个生命周期只允许一个worker处理，不与Prepare线程继续并行清理。
2. 清理每次dispatch最多调用一个尚未released的cookie.release，并且只调用该服务私有ops.release；绝不调用`os_runtime_services_release`，所以不误触其Committed/Restored gate。hook在所有framework状态锁外调用，必须为有界非阻塞资源归还；尚有内部引用用Busy，不能等待同一coordinator工作导致死锁。成功时同锁标released、清该cookie、cleanup_next退到前一未释放项并清该项attempt；仍有项则立即重新排入worker尾部并唤醒，让其它待办获得执行机会。
3. 返回Busy或Timeout时保留同索引和cookie、标PENDING，并设置单调timer到`now + min(10ms × 2^attempt, 1000ms)`；attempt在达到1000ms档后饱和。第一次延迟10ms，之后20/40/80/160/320/640/1000ms，每次只调用一次hook，不在worker循环自旋。定时器到期只通过同一enqueued位投递已有记录并唤醒coordinator，不分配对象；无需调用者再次Prepare或提交任何外部token。系统已有worker/timer是唯一调度来源，不新建恢复线程；晚调度可延迟清理但不能提前释放引用。这是固定内部公平性预算，每轮一个hook；不增加Host配置旋钮，Busy持续多久就保留多久，不能因重试次数耗尽强制free。
4. 其它非OK是不可自动重试的清理fault：置FAULT、撤该timer且不再自动调用release，保存failed_service、source_epoch、phase=FAILED、cleanup_next、attempt及完整os_result。第一次进入FAULT向既有coordinator诊断日志写一条固定大小记录；记录同时常驻内核transition供调试/诊断导出，重复Prepare Busy不会刷屏。原公开Prepare返回仍为首个业务错误；没有伪造成功，也不新增可由应用跳过安全屏障的cleanup API。FAULT要求产品故障处理/系统重启，不以新Prepare隐式重试非重试错误；关机清理返回Busy并保留记录及依赖，不销毁worker所需存储。
5. 最后一项release成功后，worker按反序归还旧graph/report及affected副本引用，取消timer、清pending链接，再持事务mutex释放唯一transition槽；这一步之后新Prepare才可能成功。每成功归还一个尾部引用立即设置其完成位并清指针，重试不得重复归还；若这些引用的归还有可报告的Busy/失败，使用同一记录继续上述调度/FAULT规则，不能先释放槽再漏最后引用。完成后发送coordinator内部完成通知（现有待办唤醒），由platform02推进因本记录保留而暂缓的事务收尾；无新的公开transition/回调。系统退出在PENDING/RUNNING/FAULT期间一律Busy，避免退出先杀worker令清理永远不能完成。

内核诊断导出只消费上述固定记录，不新建配置权威或公开service查询API。实现路径是既有拟`drivers/typed/core/runtime_services.c`的`typed_services_cleanup_step`及平台coordinator现有worker/timer待办处理；函数名为私有落点，platform02必须引用本节，不另写清理状态机。

确定验收：prepare第3项失败、第2项release第一次Busy第二次OK；即使应用不再调用任何API，第一次10ms timer唤醒后继续第2再第1，已释放项调用次数保持1，最终新Prepare可成功。两次timer/worker通知并发时enqueued与RUNNING互斥只允许一次release。release返回IO_ERROR时保存FAULT完整身份/结果、下一Prepare Busy且不自动重试；退出Busy。正常最后引用归还前阻止新Prepare，全部归还后才释放唯一槽。此为文档验收规范，尚未执行测试。

## 通用驱动与消费者整链迁移

完整交付还必须覆盖[通用驱动、中间层与OS消费者迁移](../implementation/03-driver-consumer-migration.md)及其[逐文件范围](../implementation/04-migration-inventory.md)。MIG-01..07与B0..B4及既有M/INT验收联合收口，不另计公共模块；36模块数量不变。所选器件包连同其MMCSD/FTL等consumer按需迁移；通用FS/socket桥本次交付，未选历史driver无迁移义务。VFS私有存储桥可保留FS内部block_operations，不发布应用硬件FD；普通file/socket边界不变。


### 7.5 STORAGE永久manager与运行挂载

kind=STORAGE(1)在本版本唯一表示storage-manager角色，每系统最多一个；第二个同kind注册ConfigConflict（无论service_id是否不同）。它在启动期注册，context永久到关机；每次mount只使用其有界私有槽，不调用Register。consumer数组由启动catalog的全部可挂Block/MTD节点生成并深复制，动态设备无需伪造启动ID。服务选择器按现有kind字段把该唯一STORAGE项无条件并入每次Prepare的服务集合，并与consumer匹配去重；不按服务名字猜角色、不引入通配ID/动态注册API。运行新增USB/card等节点由manager的当前表和被pin的source graph判断是否受影响。无受影响mount也返回有效空cookie，保留结构变动屏障至release。

manager在短gate下阻mount/unmount结构变动，snapshot并pin相关槽；不持gate或全局inode锁执行FS I/O。BINDING/卸载执行器尚未安全退出仍Busy。PLANNED遇失败bind/UNBOUND_CLEANUP/FAULT按原cleanup屏障处理；确证PHYSICAL_LOSS把失效父链内保留槽纳同cookie，原状态/父引用保留，不要求无法完成的写回。Prepare不flush；planned Freeze从FS adapter.sync逐层写回至parent Flush/Sync，loss Freeze按§7.6安全隔离。Commit/Restore依据实际epoch和media generation结算；planned换介质/geometry先卸载，loss旧mount永久留旧generation，不静默换盘。Release只归cookie pins和结构gate，mount独立拥有的FS/dirty/Session继续保留；返回失败遵守§7.4保留/重试规则。

私有typed_bind、非破坏prepare-unmount、无I/O commit、UNBOUND_CLEANUP后父Close/Release重试与inode引用表唯一见[迁移§4](../implementation/03-driver-consumer-migration.md)。FS销毁后handle=NULL，不能重进unbind或恢复假挂载；有打开文件或dirty错误不接受MNT_FORCE绕过。manager槽、内嵌inode、cleanup状态、cookie pins和FS私有对象均纳Host §15 Storage容量，不存在无预算动态注册记录。

验收追加MIG-07：运行mount/freeze/restore/unmount/remount只有一次服务注册；动态节点受影响被选中；FS写回失败保留handle/dirty，父Close失败只留cleanup；transition期间变表Busy；inode引用/全局锁零I/O与预算耗尽分别验证。

### 7.6 物理失介质的source证据、安全隔离与保留数据

唯一coordinator在现有 `ServiceTransition` 上保存绑定到source epoch的不可变loss evidence，逐项包含现有完整binding info（device_id/generation/descriptor/family/binding/role）及首个真实失介质结果。事实来源是该media context的card-detect/协议确认的实际不可达；Timeout、Flush失败、用户REMOVE、配置变更均不构成physical-loss证据。SD在自己的media锁内先将**确切旧media generation**标不可启动，工作项携带其immutable context到coordinator。prepare核当前唯一registry transition/gate/source epoch与此证据逐项相符，受影响存储槽父链必须落在这个失效闭包内，才允许PHYSICAL_LOSS。affected集合中的其它未物理丢失设备仍执行planned规则。验证或并发source冲突失败时保留旧generation禁止启动事实与有界pending removal，不改成PLANNED恢复，更不复活旧媒体。

私有证据行精确为 `struct os_typed_media_loss_evidence { os_device_binding_info binding; os_result cause; uint32_t reserved; };`，reserved0，binding.configuration_epoch必须等source_epoch，cause必须为本次非OK实际媒体丢失首因。证据由本次immutable media context在既有coordinator工作项交给现有transition，prepare复制到预算内owned数组，不借用ISR栈/调用者数组。其count等于确证丢失根与已失效枚举子身份数；依赖它们的mount通过source graph closure映射，不把每个mount复制成新硬件证据。普通FS/应用不能填这张私有表，options.remove_cause=1但当前transition无对应证据即拒绝。ABI probe确定真实stride并计原transition预算，不新增公共wire record。

这是既有transition的附加事实和每槽disposition，不建立新service/action/公开discard方法或第二publisher。证据存储按affected条目已有transition预算逐项加真实stride，由Host target layout计入Services/Platform峰值；不能只存一个全局bool把未丢失媒体也豁免。cookie pin record增加单个 `uint32_t disposition`：NORMAL=0 / LOST_MEDIA_ISOLATED=1；仅这一事实决定freeze完成含义。

#### 7.6.1 严格顺序与状态语义

1. 物理检测先在旧generation门禁线性化点拒绝该卡/BLOCK及其旧mount新业务I/O；已有Request发停止意图，旧引用不释放。不尝试把旧介质重新标可写来完成flush。
2. 同一REMOVE source transition/preflight预留实际frame/report、service cookie与必要retained槽，Prepare pin受影响mount。正在bind/unmount的mount保持该操作owner直到其安全退出；未完成即Pending/Busy并保留loss事实，不并发销毁handle。已存在FAULT/UNBOUND_CLEANUP槽若其父链属于本次loss，不能要求“不可能完成的写回”作为删除事件前提：纳入同一个cookie，确认其既有cleanup停止访问后按其原状态保留。
3. Freeze关mount gate，在锁外drain已接纳FS调用/typed Request/parent DMA/borrow/callback/lease。已开始的write只报告实际可确认前缀；可能改动的范围按原block/MTD结果及FS/adapter cache事实记录为unknown，不把全部排队未启动写算成已写。未启动写失效terminal，unknown=0。每个已接纳Request仍唯一terminal；buffer/callback生命周期不因Removed提前结束。
4. 仅planned路径调用adapter.sync并要求成功越过FS→adapter→parent Flush/Sync持久边界，失败保留冻结/cookie。确证physical-loss的槽不执行注定不可达的writeback重试；在排空与硬件静止证据齐备后设 `LOST_MEDIA_ISOLATED`，mount state沿用**FAULT**并记录sticky真实IOError/Removed/Unavailable、dirty retained及unknown范围。`freeze`返回OK只证明安全隔离完成；该槽未声明Flush成功、未宣称dirty为clean，诊断/原I/O错误仍保留。FROZEN phase是service安全屏障摘要，不是持久化证明。
5. 同一publisher在所有硬件/Request/service安全屏障成立后，以新frame/report/epoch一次发布card+BLOCK Removed；旧mount/FD仍指旧generation。`services_commit(applied_epoch)`把LOST_MEDIA_ISOLATED项结算为COMMITTED且Unavailable。COMMITTED只表示实际Removed视图已接纳，不能擦除sticky数据错误。其它服务仍按实际report结算，不允许以loss分支跳过它们的屏障。
6. cookie release只归还cookie pins、transition old frame/report和structure gate；前提是无worker/调用持cookie且每槽保留的mount/parent引用已由原slot独立拥有。**持有旧FD/dirty/parent Session本身不等于cookie仍在被使用。** 旧mount槽继续持FS handle/cache/private inode/parent Session与必要旧snapshot/frame引用，继续计Storage.Mounts、FsBytesPerMount、Core.Sessions/Views和相应retired预算。因此唯一service transition可释放，旧数据不会被释放或转绑。registry Finish只打开实际Ready且允许的设备gate；已Removed的旧generation/mount不开放。
7. 若尚有hardware访问、借用buffer或callback未安全结束，freeze/release仍Pending/Busy并保留全部引用，不以“媒体没了”推断DMA已停。若服务commit/release技术失败，仍走原游标/重试/retained路径，不能强制完成。

Restore仅能依据真实媒体/实际report恢复NORMAL项。LOST_MEDIA_ISOLATED项的旧generation不可恢复：整体切换失败也应发布真实Removed/Failed部分topology并commit该项，而非要求恢复不存在的卡；其它服务可按已证实实际状态restore。同一transition允许逐项 committed/restored事实并存：Release判据是每个prepared项已committed **或** restored且无cookie访问，不要求所有项全局选择同一种结算。global phase只摘要，首因及逐项状态仍保留。

#### 7.6.2 用户行为与保留成本

普通planned umount规则不放松：有打开文件返回Busy、写回失败保留handle/dirty，不允许MNT_FORCE丢数据。物理拔卡后原FD读写/fsync返回真实I/O/无设备错误；原FD close可按FS原语义释放文件对象，但不得以close声称缓存已落盘。普通umount尝试仍按原prepare规则；无法写回则保留FAULT槽，不伪造unmount成功。新卡获得新card/BLOCK身份，可被枚举；旧FD不访问新卡。旧mountpoint仍占用，重挂同point返回Busy；容量还有其它空槽时可用其它mountpoint，不自动remount。未授权主动放弃dirty的API，本设计保留失败槽至既有成功清理或产品重启；没有新增discard/force/unmount捷径。

Host预算将同时保留旧FAULT mount、其父/旧frame及新卡candidate/actual report计峰值。已保留槽满时拒绝新挂载/发布预留，错误是容量不足；不能静默腾掉旧槽。预算不足可能令Removed publication等待，但generation门禁仍即刻生效，旧卡不可再访问；不保证无限插拔且从不重启的无界服务。
