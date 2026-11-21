# 通用驱动、中间层与OS消费者迁移契约

Contract version：1.0。状态：本文迁移合同已完成设计审核；最小 PC/Host 预览节点已获有限范围独立测试 PASS，当前 N1 Core + UART 软件闭环实施不包含本文的驱动消费者迁移。SPI + W25 是后续已授权节点，须独立给出源码、测试与产品接线证据。本文拥有迁移范围、装配与消费者适配规则；36模块仍分别拥有公开API、ABI和状态机。逐文件范围见[迁移清单](04-migration-inventory.md)。

## 1. 当前交付与按需迁移范围

总体设计交付范围包括核心framework、Host配置、静态模块SDK/树外接入、通用FS/socket/console内部桥及用户指定ics-stm32h723zg首目标所需支持，完整模块合同见[05](05-module-packages.md)；当前最小 PC/Host 节点只做手动预览。历史通用驱动、其它芯片和板以后按选用模块迁移，不要求批量改造。本文第2/3节保留真实旧接口到typed的迁移recipe：选中W25、FTL、MMCSD或其它包时必须连其上层依赖闭合，不能只改底层签名；未选历史包不算本次未完成项。

[04参考索引](04-migration-inventory.md)是选包迁移时查源码入口的导航，不是全仓验收分母。W25Qxx/NorBlock是完整树外参考包契约，native实现按首应用实际选择交付；既不假设外部包已完成，也不承诺所有旧器件本次迁移。普通file/socket与core04通用桥是核心交付，不能以按需驱动为理由遗漏。旧硬件API不能留在选中typed模块路径中，未迁历史源码不得同时拥有选中硬件。

## 2. 分类、接口替换与归属

| 类别/真实入口 | 旧边界 | 迁移规则/唯一owner |
|---|---|---|
| SPI外设：`drivers/mtd/w25.c`、`w25n.c`及清单中SPI项 | `spi_dev_s`、SPI_LOCK/SELECT/SET*/EXCHANGE/SNDBLOCK/RECVBLOCK | SPI owner把一次CS原子域变为`os_spi_transaction`的segments；器件owner保留命令/页/状态机，使用`os_spi_transfer/submit`。跨CS的busy轮询释放bus，器件业务串行性由实例gate维持；不以一连串独立Transfer替代要求连续CS的操作 |
| QSPI外设：`drivers/mtd/w25qxxxjv.c`及清单QSPI_OSPI项 | QSPI_COMMAND/QSPI_MEMORY | QSPI/MTD owner复用器件协议，改typed QSPI间接操作；不迁入普通SPI事务，不重复map/cache |
| I2C外设：清单中的audio/sensors/input/IO扩展/电源/RTC等 | `i2c_master_s`、I2C_TRANSFER、i2c_read/write/writeread | I2C owner将原message序列映射`os_i2c_transaction`；保留地址宽度、方向、repeated-start/STOP及每次频率要求。普通寄存器访问不经/dev/i2c ioctl；器件ID、延迟和校准归原器件包 |
| MTD器件与组合：`drivers/mtd/` | `mtd_dev_s`、MTD_*与MTDIOC_* | MTD owner移至typed geometry/read/program/erase/sync/bad-block方法；字节、program单位、erase单位checked换算。partition/rwbuffer/mirror等组合保留算法，父对象改Session，逻辑层FORWARDED，不重复DMA/cache |
| SD卡：`drivers/mmcsd/mmcsd_sdio.c`、`mmcsd_spi.c`、`sdio.c` | SDIO_*、SPI_*、register_blockdriver | SDMMC owner吸收原枚举、状态响应、卡代次、写保护、分区与传输协议到`sd_protocol.c/sd_media.c`；SDIO host走本family backend命令阶段；SPI卡走typed SPI协议包。公开host使用`os_sd_host_*`，卡数据消费者使用typed block；不把SDIO宏包装为新的公共API |
| FTL：`drivers/mtd/ftl.c`、`drivers/misc/rwbuffer.c` | MTD_*、g_bops、BIOC_FLUSH、rwb_* | Block/MTD owner交付第3节FtlRmw包；保留读改擦写与缓冲算法，替换父I/O、错误传播、对象生命周期和注册；不是新增日志FTL |
| SMART/BCH：`drivers/mtd/smart.c`、`drivers/bch/` | MTD_*、block_operations、字符block proxy | SMART算法保留并接typed MTD，SMARTFS内部继续消费其软件协议；BCH缓存/块字节转换只作为受控软件内部帮助程序复用，不为硬件发布字符FD。直接打开BCH原设备的应用迁typed block或真实文件 |
| 文件系统：`fs/fat/`、`fs/littlefs/`、`fs/nxffs/`、`fs/spiffs/`、`fs/smartfs/`、`fs/romfs/`及清单其它项 | i_bops/i_mtd、MTD_*、find/open_blockdriver、BIOC_* | core04/storage owner提供第4节私有mount桥；文件格式算法与普通file FD保留；littlefs的MTD与block分支分别使用typed父对象，不能把可擦MTD误当可覆写block |
| 分区/块代理：`fs/partition/`、`fs/driver/fs_blockpartition.c`、`fs_mtdpartition.c`、`fs_blockproxy.c`、`fs_mtdproxy.c` | inode路径注册、扇区/擦除偏移及字符代理 | Block/MTD owner复用解析与边界算法，生成typed子视图与统一namespace身份；删除typed配置下的应用硬件代理入口；不改变磁盘分区格式 |
| CAN：`drivers/can/`、`net/can/`、`apps/canutils/`、`apps/examples/can/`及清单命中 | 字符can_msg_s/ioctl、PF_CAN/CAN_RAW、netdev控制器路径 | CAN owner迁`os_can_open/send/submit/add_filter/subscribe`，保持CAN ID/DLC/RTR/FD/BRS/时间戳与bus-off规则。协议库迁transport调用点并保留协议算法；CAN_RAW直访路径在typed配置不注册，不用socket壳隐藏旧控制器 |
| 其余25家族通用upper/consumer | 各旧lowerhalf、硬件FD、驱动私有回调 | 对应family owner逐行接其typed操作/事件/lease；软件协议层保留，硬件操作退出FD。NIC接网络栈，USB class接typed host/device，audio/video/sensor等依各owner数据单位和回调寿命。所有父SPI/I2C依赖同时迁移，不保留旁路 |

同一文件涉及多family时由该目录器件/服务owner整合，transport owner审核其调用；不能两人复制两份驱动。树外包的Kconfig、CMakeLists、公开初始化声明、board调用胶水、apps测试/fixture均随源迁移。

## 3. 两条存储主链与真实FTL范围

主链A：SPI target → W25 MTD → FtlRmw block → 私有mount桥 → FAT → 普通文件FD。主链B：SDMMC host → 复用MMCSD协议 → typed card block → 私有mount桥 → FAT。另须交付MTD → littlefs/NXFFS/SPIFFS以及MTD → SMART → SMARTFS；USB mass-storage、RAM/loop等块提供者按清单走同一mount桥。

`w25.c`是SPI W25协议源，`w25qxxxjv.c`是独立QSPI器件源，`w25n.c`为另一器件实现，不能统一替换文件名后声称型号支持。包按实际接口和geometry分别生成binding；W25Qxx示例仅选其实际受支持型号，复用命令/JEDEC/WIP/页边界处理并迁typed SPI。其它MTD器件在实际选用时按同样规则迁移。

NorBlock示例profile统一为`FtlRmw=1`（C `FTL_RMW=1`）。该包选用时交付对已有`ftl.c`擦除块读改写算法的typed迁移：geometry检查、完整擦除块scratch、头尾非对齐合并、直接整块路径、可选读前缓存/写缓冲。已有坏块映射另属支持该能力的MTD组合profile：正常I/O不可沿用旧FTL失败即markbad路径，必须服从MTD maintenance-owner且无挂载消费者的门禁，不能把瞬时超时当坏块；首个NOR FtlRmw不启用该路径。不虚构保留日志区；逻辑block_bytes按下段NOR视图转换，不把MTD program page机械等同文件系统sector。

为了主链A固定FAT可用，FtlRmw包的NOR视图以512B逻辑扇区提供，内部把512B拆为父program单位；要求erase_bytes可被512整除，且512与父program/read最小单位可整除转换，容量按完整erase块计算，checked验证。坏块介质使用父实际geometry和受支持映射模式，不能套用NOR profile。这里的512B是软件视图转换，非父geometry谎报，也不代表日志/断电原子性。

迁移必须修改的实际逻辑：所有MTD短读/短写转为确切前缀与错误，擦除后部分program失败保留整擦除范围可能改变事实；未完成scratch/dirty cache不得在close或flush失败时清掉；rwb延迟写错误必须记录并由下一次Flush/close报告，不允许后台错误丢失；Sync须在缓冲写出后等待MTD WIP完成。串行介质队列保证同一erase块的RMW不互相覆盖，Flush watermark覆盖先前已接纳写与缓存；失败保留首因、未知范围和可重试状态。借用buffer、父Request与scratch直到父terminal/drain才回收。

已有RMW算法不保证擦除中掉电后的原子恢复，不声明wear-level/journal/事务回滚。成功Flush表示已完成写及必要元数据到父介质声明持久边界；不等于断电原子性。恢复只使用该算法实际具有的状态，不捏造重放日志。未来journal profile必须独立设计布局/恢复与验收后注册，不是此轮FtlRmw交付的先决条件。

## 4. 私有VFS存储桥与FD边界

拟议`fs/driver/fs_typed_storage.c`及私有头`fs_typed_storage.h`由core04/storage owner交付；只供`fs/mount/fs_mount.c`、`fs_umount2.c`与FS内部调用，不安装到公共typed头。一个永久storage manager在启动期注册core04服务，运行mount只操作它的有界表，不动态注册/注销服务。普通文件FD保持；source按同一typed namespace解析，私有block inode没有路径、不调用register_blockdriver/register_driver、不允许fs_open/blockproxy取得应用硬件FD。

### 4.1 私有入口与FS参数通道

以下私有接口不构成公共设备ABI。int返回负errno，out失败为空；所有有I/O方法仅在线程上下文调用，deadline取core04或管理入口的现有期限。

```c
struct fs_typed_storage;
struct fs_typed_adapter {
  int (*typed_bind)(struct fs_typed_storage *storage,
                    const void *user_data, void **handle);
  int (*sync)(void *handle); /* FS cache -> parent Flush/Sync */
  int (*prepare_unmount)(void *handle, unsigned int flags);
  void (*commit_unmount)(void *handle, struct inode **returned_block_inode);
};
int fs_typed_storage_acquire(const char *source, const char *fstype,
    unsigned long mountflags, struct fs_typed_storage **out);
int fs_typed_storage_bind(struct fs_typed_storage *storage,
    const void *user_data, void **handle);
int fs_typed_storage_unmount(struct fs_typed_storage *storage,
    unsigned int flags);
int fs_typed_storage_cleanup(struct fs_typed_storage *storage);
```

`fs_typed_storage_bind`按fstype及已Query得到的BLOCK/MTD tag选择只读私有适配表，调用`typed_bind(storage,user_data,handle)`；原user_data原样传入，禁止占用其字段或全局临时变量。acquire调用GenericOpen/QueryInterface，归还临时Unknown并保留typed owned引用；不能按`/dev/`前缀猜接口。无source的tmpfs/procfs/网络FS保持原路径。

| 实际FS路径与私有适配函数（proposed） | bind / I/O / unbind通道 |
|---|---|
| `fs/fat/fs_fat32.c`: `fat_typed_bind` | 从storage取私有block inode，转既有FAT bind并原样传user_data；FAT保存inode。新增fat_typed_prepare_unmount检查打开文件、排空操作并写回FAT/目录/数据cache，再parent Flush；commit仅做无I/O销毁并返回inode |
| `fs/littlefs/lfs_vfs.c`: `littlefs_typed_bind` | storage tag选择MTD或block，将storage指针放该mount的lfs context；MTD read/program/erase/sync直接调用typed MTD，block read/write/flush走私有bops。block支持覆写的逻辑介质没有物理Erase要求，littlefs block erase回调为显式逻辑no-op（底层write承担覆写）；MTD分支必须实际Erase，不把Unsupported洗成成功 |
| `fs/spiffs/src/spiffs_vfs.c`及`spiffs_mtd.c`: `spiffs_typed_bind`；`fs/mnemofs/`同类具名适配 | typed_bind获得storage并在每mount context保留借用指针；不造mtd_dev_s。原user_data选项照旧解析；所有read/program/erase/sync回调由context到typed父；prepare检查FS句柄和cache，commit销毁该FS context |
| `fs/nxffs/nxffs_initialize.c`: `nxffs_typed_bind` | 将原先行initialize的MTD输入改为storage；最小迁移保留一个`g_volume`但增加永久单实例gate。第二次bind在第一实例BINDING/MOUNTED/UNMOUNTING时返回EBUSY，不能覆写g_volume。首bind在gate预留后无锁初始化，volume保存storage而非mtd_dev_s；失败排空并清volume绑定后归还slot；prepare检查打开文件/dirty并sync，commit销毁volume状态、清storage指针并释放单实例gate。不是全局临时参数传递 |

其它存储FS逐项交付同一私有适配表项；Block适配可以委托旧mops->bind，MTD必须有上述typed_bind通道。FS context只借用storage，manager表持有storage与owned父Session直到commit和全部活动调用结束；不另暗增typed管理引用。bind失败适配函数自行销毁未发布FS context并返回其临时inode引用，manager随后处理父cleanup。NXFFS初始分类为non-block的事实不豁免typed_bind。

### 4.2 有界对象、引用和mount发布

storage槽包含state、adapter、fshandle、BLOCK/MTD tag、owned Session、Device ID/generation/epoch、geometry、active_calls、transition_pins、bops_open_count、dirty/sticky错误、内嵌block inode及manager表索引。无第二份设备图；依赖判断查询被pin的registry graph。Block inode初始化`i_crefs=1`（manager持有）、私有类型标记、`i_private=storage`和常量bops；不入inode树。

| 阶段 | inode / FS / parent引用的唯一动作 |
|---|---|
| acquire | manager槽持1个inode引用和1个owned父Session；MTD没有block inode |
| Block bind前 | inode_addref取得1个待转交FS的引用，i_crefs=2；bops.open只增bops_open_count，不改i_crefs或typed引用 |
| bind失败 | adapter配对bops.close并由bind wrapper归还那1个待转交inode引用；FS handle为空；保留manager引用进入cleanup |
| bind成功 | 待转交引用成为FS持有引用，不再addref；manager保存唯一handle |
| commit_unmount | adapter配对bops.close（仅计数），销毁FS并返回其持有inode；wrapper恰一次inode_release归还FS引用，i_crefs回1；原fs_umount2不得再对同一返回引用release |
| cleanup成功 | parent Close/Release均完成、active_calls/pins/open_count为0后，manager归还最后inode引用；私有inode销毁分支只归还其storage槽，不执行普通heap free；MTD直接归还槽 |

`fs/inode/fs_inoderelease.c`沿用i_crefs唯一计数，最终销毁路由私有类型的storage-pool destructor；通用inode_free不处理内嵌对象。任何条件未满足都保留manager最后引用，不能让析构函数再执行可失败I/O。close不归还inode引用，避免双减。

nx_mount先在manager gate预留BINDING槽和目标mount点短引用/占位，释放gate与全局inode锁后执行acquire/bind。注册窗口已关闭，bind成功仅把槽转MOUNTED并以inode锁短临界区发布挂载点，不调用os_runtime_service_register。发布失败走与卸载相同的prepare→commit→cleanup，尚无可用mount路径；若prepare失败，保留BINDING_FAILED槽、handle与父引用供显式重试，不丢dirty。所有退出路径最终从manager表删槽后再归还池；cleanup在表中仍可诊断，不是假装挂载成功。

### 4.3 卸载状态机与失败数据保护

`MOUNTED → PREPARING_UNMOUNT → UNBOUND_CLEANUP → FREE`。与平台transition互斥后，先将mount gate关新FS调用、等待active_calls归零，在**不持全局inode锁或manager gate**时调用prepare_unmount。该非破坏阶段检查所有打开文件/目录/映射及原FS限制、刷FS数据/元数据cache→adapter cache→parent Flush/Sync。Busy或写回失败时FS handle、dirty和父引用均保留，恢复MOUNTED gate（介质Unavailable时只返回真实I/O错误）；错误不能靠强制卸载丢弃。MNT_FORCE不绕过dirty、在途和打开句柄规则。

prepare成功后该mount gate保持关闭，commit_unmount必须无I/O、无分配、无可失败父操作；迁移原unbind时将所有可能失败检查/写回移到prepare，commit仅销毁FS内存、平衡open计数并返回inode引用。wrapper立即置fshandle=NULL、UNBOUND_CLEANUP，永久不再调用该handle的sync/unbind。短inode锁临界区将挂载点改成cleanup占位：普通open返回ENODEV、再次mount该target返回EBUSY、再次umount只触发cleanup。不得恢复已销毁的FS或宣称仍可使用原挂载。

cleanup仅排空已接纳父请求/回调后重试尚未成功的parent Close、Release；每一步完成位防止重复释放。失败返回原错误并保留UNBOUND_CLEANUP及父引用；成功撤占位、从表删除，再归还最后inode/槽引用。bind成功但发布失败的cleanup无mount占位，仍有manager槽与错误记录，由内部管理重试入口按slot identity访问。cleanup_step复用服务/平台管理worker，Busy按core04既有退避调度；非重试错误保留FAULT诊断并由后续显式umount/管理员重试，不自动重复业务写入。没有未预算的新线程/队列节点。

私有bops每次I/O取得active_calls许可后释放短gate，调用typed同步操作，返回后记确认整扇区前缀与sticky错误并退许可；不完整扇区不得报成功。fsync和freeze必须从adapter.sync开始，不能仅刷parent而漏FS cache。所有需要等待的FS操作均移出原fs_umount2全局inode锁；以mount短引用及状态gate防止并发销毁。物理移除保留旧generation的FAULT槽、FS handle/cache/inode/父Session、dirty/sticky错误及unknown写范围；旧FD读写/fsync返回真实I/O/无设备错误，close不表示已落盘。新卡获新身份，旧FD不得访问新卡，原mountpoint仍占用且重挂Busy；普通umount仍须原写回/打开文件规则，不新增discard/force捷径，失败槽保留至既有成功清理或重启。

### 4.4 永久storage manager与平台transition

core04 `kind=STORAGE(1)`明确为唯一storage-manager角色：每系统最多注册一个，永久context到关机。boot catalog生成其静态consumers为当时所有可挂载Block/MTD节点，受Services.ConsumerRefs预算；动态USB子节点不伪装成启动期已存在ID。协调器每次Prepare **无条件选入该唯一STORAGE角色**（与普通服务consumer交集选择去重），不按名称字符串识别、不扩展公开API或通配ID。manager从source_epoch现役registry graph的真实依赖闭包筛选mount/cleanup槽；因此运行新增设备亦被覆盖，无受影响槽时返回有效空cookie。

Prepare在manager短gate设置transition_active，核对无BINDING/PREPARING_UNMOUNT/cleanup执行器正变更槽；遇到这些状态返回Busy并撤本次gate。成功snapshot并pin受影响MOUNTED槽，cookie记录slot identity/generation及原state，不做I/O；PLANNED对受影响BINDING_FAILED、UNBOUND_CLEANUP或FAULT槽仍须原cleanup屏障；确证PHYSICAL_LOSS则按[core04 §7.6](../core/04-runtime-compat-diagnostics.md)将同失效父链保留槽纳入cookie，确认执行器停止后保留原状态/handle/dirty/父引用，不要求不可能写回。transition_active期间所有新mount/unmount/cleanup结构变动返回Busy，不在gate内等待。没有受影响槽也保持该结构屏障至cookie release，防止prepare后新挂载遗漏。

Freeze逐pin槽先关闭该mount的新FS入口，释放短gate后drain已接纳FS调用。PLANNED再以专用内部管理permit调用adapter.sync并允许其继续父typed I/O，成功后确认冻结；确证PHYSICAL_LOSS不发不可达writeback，硬件/borrow/callback/lease安全后记LOST_MEDIA_ISOLATED与FAULT/sticky错误，freeze OK只表示隔离成功；管理permit不对普通FS调用开放。失败仍保持冻结及cookie/pin，由core04 Restore按实际状态恢复，不能先sync再关门；需要unmount且有打开使用者按core04返回Busy。Commit只在实际新epoch/registry发布后更新槽epoch与可用状态；同一Device且媒体generation不变才允许保留FS视图，新媒体或geometry变化不能透明换父，prepare必须拒绝需unmount的变更；实际恢复失败标Unavailable。Restore仅按已证实旧介质/实际epoch恢复NORMAL项，不能把旧handle指到新卡；LOST_MEDIA_ISOLATED旧generation不可恢复，按实际Removed/Failed commit，其他项可restore，逐项结算允许并存。Release在所有服务恢复/提交屏障通过后于短gate归还pins、清transition_active；服务cookie的释放不关闭mount Session。真正cookie访问/硬件Request/borrow/callback未结束仍按core04保留。旧FD/dirty/父Session由mount槽独立拥有不等于cookie仍被访问，不能因此永久占唯一transition；release不清dirty、不关闭父Session、不销毁FS。

manager使用`Storage.Mounts`个槽（含失败/cleanup），cookie预留同数量pin记录；每槽只一项cleanup状态，复用固定槽作为工作项，无额外动态队列。池满acquire返回ENOMEM，不销毁旧失败槽腾位置。峰值同时包括旧FAULT mount/FS私有bytes/父Session/旧frame和新卡candidate/actual report；Removed预留不足可pending/Busy，但旧generation门禁立即生效。容量不承诺无限插拔而永不重启。其预算字段/公式唯一见Host §15；Services.Registrations必须为manager预留1，Services.Transitions仍1。

Shell的mkfatfs/分区/擦除/块测试等直访source工具由apps/nshlib与fsutils owner迁typed服务调用；文件cat/cp/dd保持。SMART专用控制留在内部软件服务，BCH缓存仅内部使用，不重新导出硬件字符FD或通用MTD ioctl。

### 4.5 单一硬件选择与legacy Kconfig迁移验收

SoC/HAL numeric事实、Board C# PCB接线、产品Enable业务字段共同归一为一份硬件声明；ADC instance/channel/sample/trigger/DMA/batch、CAN bitrate、UART line/IRQ、SPI mode/rate、SD bus与外接W25/display型号均不在Kconfig重复选择。原legacy symbol按芯片事实派生的architecture/chip/native宏、真实OS软件feature、应移除产品硬件参数分类，必须同步迁移实际CMake/native消费者后才能删除菜单；不能机械搬旧common/Kconfig称完成。新OS_CONFIG只管scheduler/FS/net/diagnostics等软件，缺所请求FAT等报具体软件功能，不自动enable或换硬件；旧文件若手填相反ARCH/CHIP要报来源与迁移诊断，不默默覆盖。

后续验收须证明一次C#声明→派生closure/hidden native flags→probe→确定性绑定，无callback重跑；39角色FMC单一Board wiring与same-generation native/neutral parity；全resource共享冲突同时指出Board与Enable来源；fixed/early clock不replay、IRQ合法/固定/共享/OS-call约束及DMA IRQ独立。以下均为未来验收，不是本次生成/构建/板测证据。

## 5. 包交付、初始化与资源

每个选中的通用器件/组合驱动交付Host包（可按同族合包）、同源连接/options schema、生成typed Add/引用、native C源或archive构建项、注册导出和能力声明。包位置遵循树外`modules/drivers/<package>/`；native可引用本仓唯一实现源，不复制算法第二份。以后按需加入的sensor/display/audio包使用同一机制，不要求本次批量实现。BSP只提供真实controller/引脚/电源等角色引用，器件型号、总线parent、可选IRQ/reset、校准及容量输入由各包schema拥有；普通用户组合Add而不手写DeviceId或注册函数。

C#早期声明唯一选择chip/Board/instances/外接器件；唯一resolver由芯片CPU事实选公共arch模块及兼容工具链并派生native driver/protocol依赖/catalog与内部Kconfig符号；Kconfig人工输入只选OS软件设施并核派生能力；树外包只要求CMake链接唯一实现；现有受支持核心Make入口只有确受影响时维护，不新增树外Make验收。缺包、缺父family、接口能力不符在生成/Load明确拒绝，不默认所有包入镜像；未选历史包不作为本次交付项；选中但未实现的包不得宣称能力已支持。每项必须有最小Host配置fixture及native符号联编验收。选用第三方CAN/USB等库时其本地构建描述也在该模块迁移范围，实施时锁定取得的源码并迁transport适配点，不能以源码尚未下载为“无需适配”。

初始化按controller→transport target→器件→组合块→storage service→mount的依赖拓扑执行；注册无媒体I/O，启动在具备worker后验证能力和媒体，全部成功才Ready/发布typed路径。失败逆序停止已启动子项，未quiesce/flush成功的对象及父引用保留；绝不同时调用旧board初始化与新catalog初始化拥有同一硬件。停止按反序，完整关闭Request/Subscription/lease，再关闭父Session，最后归还context。

组合层只保存CPU buffer、协议scratch及父Request；物理SPI/I2C/SDMMC等层唯一进行DMA map/cache/bounce/channel。MMCSD旧DMAPREFLIGHT/专用DMA allocator和upper cache操作删除或转为普通预算scratch，不成为第二套物理映射。容量包含每器件context、最大erase scratch、FS cache、父子请求、服务cookie与回调队列，不给每个器件无条件新增线程；复用共享worker且不得在dispatcher等待父回调。

## 6. 分批完成闸

| 批/验收ID | 必交范围 | 验收计划（尚未执行） |
|---|---|---|
| MIG-01 / B0-B1 | 选中包分类、schema/catalog与CMake接入 | 每个选中模块有owner/处理结论；选择包fresh生成与精确符号联编；旧API残留扫描逐命中归档，不能只搜新目录 |
| MIG-02 / B2 | W25 typed SPI、FtlRmw、mount桥、FAT | 创建/写/读/fsync/unmount/remount；跨页跨erase边界；短写/flush失败保dirty；应用硬件open拒绝；父PIO/IRQ/DMA固定模式各自验证且无重复cache |
| MIG-03 / B3 | SDIO与SPI MMCSD协议及card block | 枚举/分区/FAT，卡busy后才完成；拔卡在read/write/flush，旧FD不读新卡；旧DMA allocator不再决定物理buffer |
| MIG-04 / B3-B4 | 应用选中SPI/I2C/MTD包，littlefs/NXFFS/SPIFFS/SMARTFS/BCH内部链 | 每包协议输入、真实geometry、错误/关闭资源守恒；每FS文件持久链；SPI连续CS、I2C restart不改变；不是仅编译一个示例 |
| MIG-05 / B3-B4 | 选中CAN协议库/工具及其它选中family consumer | 正常收发、过滤/超时/bus-off，取消不重发旧帧；每family消费者数据/lease回归；普通网络socket/file ABI回归 |
| MIG-06 / B4 | 选中模块闭包、产品配置与SDK包发行 | 选中模块闭包完成或证据确认无改动；首目标及所选driver至少一有效配置compile/link证据；硬件另列NOT_RUN，不阻编译级交付；运行重配/卸载计划另行验证，代码、Host、集成、板测、发行分别报告 |

断电注入只按每profile声明核对，不把FtlRmw无日志能力伪装成失败后原子回滚。所选模块编译级交付按05的MOD验收关闭，不要求每个历史驱动迁移或实板/仿真。没有执行的硬件协议、DMA/cache、性能及掉电行为均为NOT_RUN/未证实；编译通过不代表这些运行保证已经验证。

### MIG-07 mount与transition胶水验收（计划，NOT_RUN）

1. FS cache写回失败/打开文件Busy：state回MOUNTED，handle与dirty保留；MNT_FORCE亦不绕过，下一动作是修复原因后重新prepare。
2. commit成功后父Close失败：UNBOUND_CLEANUP、handle=NULL；open ENODEV/mount EBUSY，重复umount仅cleanup；最后成功才撤占位归池，不能再进unbind。
3. bind成功后发布失败：执行prepare/commit，失败保留BINDING_FAILED；无可用mount路径，manager记录仍持父依赖，显式重试不得重复释放inode。
4. MTD littlefs、Block littlefs、NXFFS各从typed_bind到prepare/commit，user_data原样传递；block erase是软件no-op、MTD真实erase；NXFFS第二mount EBUSY且首实例不变。
5. 启动后mount→freeze/restore→unmount→remount，只有一次STORAGE注册；动态USB block在受影响闭包内同样freeze；transition pin期间新mount/unmount Busy，解除后正常；cleanup影响目标时Prepare Busy。
6. 每条成功/失败路径核对i_crefs=manager1+FS1或manager1，bops.close只减open_count；父Close/Release各成功一次，最后析构只归池。FS写回等待期间其他无关inode查找可继续；全局inode锁内零等待I/O。
7. Mounts/pin cookie/consumer配额分别耗尽拒绝，Host公式与真实对象stride对拍；禁用storage字段全0不增加SPI fixture峰值。




MIG-01..07为选中相关模块的迁移/运行验收计划；通用storage桥MIG-07保持完整。模块SDK与首目标编译交付按[05 MOD验收](05-module-packages.md)确定，未执行的运行用例如实NOT_RUN。
