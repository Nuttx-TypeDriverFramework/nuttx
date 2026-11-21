# Console软件服务与整包Shell命令

Contract version：1.0。状态：Console装配身份与数值接纳窄合同已独立批准并同步；UART/Console实际实现、编译及运行仍按各自证据判定。

## 1. 分层、依赖与范围

层次固定为 `typed UART byte transport → UART通用分隔符packet assembler → Console软件服务 → Shell命令解析/执行`。完整packet组装归[UART](../drivers/uart.md)，Console不再拼接原始DMA/IRQ chunks，Shell不在driver callback里解析或执行命令。DMA与非DMA完全隐藏在UART执行policy中。

UART不认识Shell。服务选择OS_UART_RX_DELIMITED_PACKET与CR/LF/CRLF profile，收到如`PS\r`的完整bytes并保留terminator。Shell才按该packet的delimiter去掉末尾，按ASCII大小写无关匹配`ps`。不加入TTY/termios、历史、自动补全、逐字符echo、backspace行编辑、管道/重定向或job control。

普通file/socket FD保留。Console提供stdio、stdin/stdout/stderr及dup/read/write/poll所需软件服务FD，内部消费typed UART，没有UART硬件FD和硬件ioctl。服务对象和接口不属于语言包装。

## 2. 类型与固定参数

```c
typedef struct os_console os_console;
typedef struct os_console_packet_lease os_console_packet_lease;
typedef struct os_shell os_shell;
typedef struct os_shell_invocation os_shell_invocation;
typedef struct {
  os_abi_header abi;
  uint32_t input_route;
  uint32_t packet_queue_count;
  uint32_t packet_bytes;
  uint32_t flags;
} os_console_options;
typedef struct {
  os_abi_header abi;
  os_device_id source_device_id;
  uint64_t packet_id;
  os_epoch configuration_epoch;
  const uint8_t *bytes;
  uint32_t length;
  uint32_t delimiter;
} os_console_packet_view;
typedef struct {
  os_abi_header abi;
  uint32_t command_capacity;
  uint32_t maximum_arguments;
  uint64_t command_timeout_ns;
  uint32_t flags;
  uint32_t reserved;
} os_shell_options;
typedef struct {
  const uint8_t *bytes;
  uint32_t length;
  uint32_t reserved;
} os_shell_argument;
typedef os_result (*os_shell_command_handler)(os_shell_invocation *invocation,
                                              void *context);
typedef struct {
  os_abi_header abi;
  uint32_t command_id;
  uint32_t flags;
  char name[32];
  os_shell_command_handler handler;
  void *context;
} os_shell_command_desc;
typedef struct {
  os_abi_header abi;
  uint64_t packets_received;
  uint64_t whole_packets_dropped;
  uint64_t parse_errors;
  uint64_t unknown_commands;
  uint64_t completed_commands;
  uint32_t queue_used;
  uint32_t queue_high_water;
} os_console_shell_diagnostics;
```

input_route固定STDIO1、SHELL2，flags首版0。该UART冻结RX profile必须是`OS_UART_RX_DELIMITED_PACKET`；`1<=packet_queue_count<=Consoles[本UART].QueueCount`，`packet_bytes==该Session冻结rx_profile.max_packet_bytes`且`packet_bytes<=Consoles[本UART].PacketBytes`，不截短/扩容。`Consoles[].QueueCount/PacketBytes`是唯一产品容量输入，options仅在本次Open选择值；Console内部pool固定该额度，不能因输入长就扩堆。delimiter复用UART唯一编码，每个Console packet保存源os_uart_rx_view.terminator_kind的快照（CR_OR_LF profile实际完成时为CR或LF），GetView不读当前profile推断旧包尾部；length包含完整terminator；这个view是借用的CPU只读数据，非存盘格式。

command_capacity与maximum_arguments均为正且预算内；command_timeout_ns=0表示无限，其余为handler合作式期限，不能强杀任意C函数。name是1..31字符的ASCII字母/数字/`_`/`-`，首字符字母，NUL终止；command_id非0且此Shell唯一，flags/reserved0。注册表复制name与handler/context，代码/context有效到Shell成功Close并释放。

## 3. 公开C API

```c
os_result os_console_open_uart(os_uart_session *uart,
                               const os_console_options *options,
                               os_console **out);
os_result os_console_acquire_packet(os_console *console, os_deadline deadline,
                                    os_console_packet_lease **out);
os_result os_console_packet_get_view(os_console_packet_lease *lease,
                                     os_console_packet_view *out);
os_result os_console_packet_release(os_console_packet_lease *lease);
os_result os_console_write(os_console *console, const uint8_t *bytes,
                           uint32_t length, os_deadline deadline,
                           uint32_t *out_written);
os_result os_console_create_stdio_fd(os_console *console, uint32_t direction,
                                     int32_t *out_fd);
os_result os_console_close(os_console *console, os_deadline deadline);
os_result os_console_release(os_console *console);
os_result os_shell_create(os_console *console, const os_shell_options *options,
                          os_shell **out);
os_result os_shell_register_command(os_shell *shell,
                                    const os_shell_command_desc *command);
os_result os_shell_start(os_shell *shell);
os_result os_shell_invocation_get_arguments(os_shell_invocation *invocation,
                                            const os_shell_argument **out,
                                            uint32_t *out_count);
os_result os_shell_invocation_get_deadline(os_shell_invocation *invocation,
                                          os_deadline *out);
os_result os_shell_invocation_is_cancelled(os_shell_invocation *invocation,
                                           uint32_t *out_cancelled);
os_result os_shell_reply_write(os_shell_invocation *invocation,
                               const uint8_t *bytes, uint32_t length,
                               uint32_t *out_written);
os_result os_shell_close(os_shell *shell, os_deadline deadline);
os_result os_shell_release(os_shell *shell);
os_result os_console_shell_get_diagnostics(os_console *console,
                                          os_console_shell_diagnostics *out);
```

Open保留上述公开签名。`Consoles[].StableName`精确等于传入UART在规范图中的StableName，生成只读容量表以该UART**完整DeviceId**排序；不创建Console虚拟DeviceId或第二同键容量行。`os_typed_view_session(uart,OS_FAMILY_UART,&session)`只初筛magic/family并交borrowed Session，`os_typed_session_device_id(session)`只交DeviceId，二者均不能证明Ready或同代。新增**私有**`console_admit_uart_view`：在core registry/publication gate中pin同一frame，核view→Session仍Open、registry entry实际Ready及完整DeviceId/epoch/generation与该frame的device entry一致，随后用**这份pinned frame**按DeviceId读取只读Console容量。锁序遵core02 §9.1：先pin frame并放publication短spin，才进入Session/服务gate；在同一逻辑接纳事务中预约同UART RX独占consumer与该代queue/lease/description/Shell定额，必要时重核epoch/blocker，不能持短spin调用backend或阻塞。不得仅凭DeviceId读全局最新容量、裸读Session私有字段或将旧Session绑定新代额度。

同一UART最多一个active或Closing Console RX consumer；再次Open为`OS_CONFIG_CONFLICT`，直到旧Console成功Close、RX lease/callback完全drain才释放独占权。不同UART各自有容量和独占gate，可同时Open。Ready/epoch/generation/retired不符为`OS_UNAVAILABLE`，已确认Removed沿core返回`OS_REMOVED`；同UART占用`OS_CONFIG_CONFLICT`；容量不足`OS_NO_MEMORY`。任何失败归还所有临时reservation/frame/Session pin、`*out=NULL`且**不消费**caller唯一Owned UART引用，不交半开Console。成功发布时才将该唯一Owned typed UART引用移交Console，保留frame/Session pin至Close成功及RX lease/callback drain；Close Timeout保持Closing、Owned引用和独占gate。Console负责最终统一Session Close及引用Release，不接纳/撤销调用者另持的Unknown、InterfaceRef或typed view；移交方必须协调这些管理者，成功后不能继续用原引用或同Session其它view并行Close。未协调额外管理者不得移交。Open读冻结RX profile并按§2核数值，绝不改UART配置；profile错或额外服务consumer占用时失败无移交。

Console内部订阅RX_PACKET metadata，精确AcquirePacket→GetView，复制**整个已组包packet**到有界Console内部pool后立即ReleaseRx；不是第二个assembler。UART packet backing和Console复制payload是两个实际owner池，各按自身容量计，不能把同一backing计两次或在旧Closing时抢占。copy成本按packet_bytes预算，callback不分配、不等资源、不执行命令。queue满整包drop并统计，源lease仍完整归还；queue仅由QueueCount限制，PacketLeases/FD/Shell额外槽不扩大queued额度。

ConsolePacket lease只借用已复制的完整packet，Acquire只在SHELL route有效，OS_OK时交付一个Owned lease；否则Timeout/Busy/Closed不交半包。GetView只query，Release非阻塞归还buffer，closing仍允许归还。一个packet只交一个consumer，不向多个Shell和stdin无声明地广播；同Console仅一个Shell可取得输入consumer权。STDIO route不允ShellCreate；SHELL route的stdin软件FD仍存在，但没有分配给stdin的packet，nonblocking read为EAGAIN，blocking read可等待服务关闭或正确route重建，不能抢读Shell命令。

write串行化输出，每个调用borrow bytes到typed UART实际线路TC/DE完成或安全停止后返回；out_written为可靠发送前缀，失败不伪造完整量。FD write沿同一阻塞语义返回实际写数量/errno，不把已入软件队列当物理完成；不在dispatcher调用write。out_written无效时参数错误不写；有效out接纳前错误置0。

create_stdio_fd的direction为READ1/WRITE2；service registry建立软件FD引用，返回由OS FD table分配的int32值，不从指针强转。多个dup共享其open-file-description cursor和服务引用。Close拒绝新输入/输出，等待既有ConsolePacket lease、Shell consumer、FD引用归还并关闭内部UART；Timeout保留Closing。应用先Close Shell、close这些FD再完成ConsoleClose；Release未成功Close为Busy。

## 4. FD行为与无TTY约束

STDIO read只从已经完成的packet内部drain。POSIX调用者buffer比packet小可以分次read，cursor保持至terminator全部读出；Shell typed接口始终wholepacket，不能把FD的partial规则套到Shell。read count0立即0；无packet按阻塞/nonblocking规则等待/EAGAIN；关闭并排空后EOF。FD软件cursor与队列锁由Console服务唯一拥有。

poll按wholepacket已入队或已有partial cursor可读、输出执行额度可写、关闭HUP报告；dup和stdhandles保持既有PAL规则。isatty返回0，tcgetattr/tcsetattr为ENOTTY；无硬件termios/ioctl、逐字符echo或key编辑。上层ReadLine可读取保留terminator的服务字节；不为ReadKey等旧TTY能力提供隐藏模拟。

## 5. Shell解析、命令执行与回复

ShellCreate成功即保留一个内部Console backing引用，直到ShellRelease归还；该引用不是输入consumer，Created Shell因此不会因Console先Close/Release而悬空。ConsoleClose只等待活动Shell输入consumer、在途输出、应用packet lease及FD使用，不等待纯Shell backing引用；backing最终回收仍须全部引用归还。ConsoleClosing/Closed后ShellStart返回Unavailable，不能新建consumer。ShellClose在Created也可直接成功Closed；Running先停止执行并归还consumer，成功后ShellRelease才归还Console内部引用。ShellRelease未成功Close为Busy。Shell状态Created→Running→Closing→Closed。Register只在Created成功，Running改注册表Busy，重复name按ASCII大小写无关ConfigConflict，不允handler=NULL。Start成功取得Console独占typed输入consumer并绑定、唤醒该Console在内部RAM窗口预建的parked普通服务worker；重复Start为Busy。不在Start时新建线程。取得consumer与确认Console仍Open在同一服务锁内完成，不能在状态检查之后与ConsoleClose竞争；锁内不调用UART或handler。

worker取得wholepacket，在不修改底层bytes的情况下验证对应CR/LF/CRLF尾部，仅解析范围排除该terminator。按ASCII space/tab拆有界argv，argv[0]保留原大小写供handler读；匹配command name时仅A..Z折叠，不改变参数bytes。空白空命令正常消费且不调用handler；超过maximum_arguments或无匹配命令分别记录parse_error/unknown_command并消费整包，不将余下字节猜成另一命令。引号、转义、pipe和redirect无特殊语法，作为普通token字节处理。

arguments是只读byte views，不保证NUL结尾，有效期仅handler调用。invocation也是仅此次handler内有效；不能存指针供异步稍后使用。handler执行在普通worker，允许同步专业API/回复，不在UART dispatcher或ISR执行。deadline到期或ShellClose设合作cancel标记，handler用is_cancelled查询；未退出不能强制释放packet/context，Close等待Timeout保留Closing。

回复只由handler显式调用reply_write，不自动echo原输入或每字符提示。它使用同Console串行化typed UART输出和该invocation期限，任何返回后结束reply buffer借用；输入PS\r可以匹配注册ps，但实际ps业务函数由产品实现，不在本设计偷偷实现历史NSH。

### 5.1 内置ls与统一/dev目录

ShellCreate自动按`os_shell_register_command`同一注册机制装入内置命令`ls`，固定command_id=1，flags=0、context为Shell自身；应用command_id须≥2，重复注册ls返回ConfigConflict。command_capacity包含内置ls占用的1项。唯一内部handler原型如下（不作为新的应用注册API）：

```c
static os_result os_shell_builtin_ls(os_shell_invocation *invocation,
                                     void *shell_context);
```

handler通过os_shell_invocation_get_arguments取得argc/argv。`ls`（argc=1）默认列`/dev`；`ls /dev`、`ls /dev/bus`（argc=2）列指定绝对目录，其他参数组合InvalidArgument。path参数由byte view验证UTF-8并复制到服务pool的256B NUL buffer，不依赖argv NUL终止；含相对路径/`..`按core02拒绝，不增加shell选项/递归语法。handler用core02的os_namespace_open_enum/read_next/enum_get_interface/close_enum/release，在普通Shell worker执行，不占UART dispatcher。

输出通过os_shell_reply_write给同一Console，固定UTF-8首行`Name\tPath\tKind\tDeviceState\tInterfaces\r\n`。每个直接子项按快照排序输出一行；Kind为Directory/File/Device/Alias，普通file/directory的DeviceState为`-`，typed/alias使用core02的REGISTERED/INITIALIZING/READY/SUSPENDED/REMOVING/REMOVED/FAILED/RECONFIGURING。Interfaces按快照每项输出完整128bit ID的32位小写hex再加`@major.minor`，多项逗号分隔、无接口为`-`；不依赖厂商名称或路径字符串猜family。Alias保持Kind=Alias且输出目标的state/interface，不另开目标。Path始终完整规范路径，因此`ls /dev`可直接看到当前注册的设备路径。仅一级目录而非隐式展开整个设备图。

handler每行/每接口段分块回复，不在栈构造560B entry或全部文本；Shell预算包含一个服务pool entry、256B path、128B格式化scratch及namespace snapshot容量。`maximum_entries`取生成产品的namespace snapshot上限；超限OpenEnum返回NoMemory并报告失败，不显示被截短的成功列表。ReadNext的has_entry=0结束；路径不存在NotFound、节点非目录TypeMismatch。接口列表来自cursor快照，不对当前generation另Lookup从而混用新旧状态。

循环在每行前检查invocation_is_cancelled，退出Cancelled；reply_write部分成功或失败按其out_written及期限处理，不能把未写字节视为成功；首个输出失败即停止，无自动重发整行导致重复。所有路径都CloseEnum再Release，返回最初失败；cleanup失败返回cleanup实际错误并保持cursor可追踪，不能丢弃引用。正常目录API的CloseEnum非阻塞且无硬件，所以不会因设备移除阻塞cleanup。ls只读namespace，不调用DeviceOpen，不启动外设，不改变配置；快照生成后热插拔可使输出滞后一次，下一次ls建立新快照。

## 6. 重配、ownership与失败

Console内部pool与运行metadata置于始终可用的服务内存，不能放到本次可能关闭的UART/FMC external domain。快callback复制完整packet后源UART lease已归还；因此软件FD partial cursor/Shell argv不会阻碍因RX lease导致的UART硬件关闭，也不会因新generation覆盖旧packet。

runtime service freeze依[core04](../core/04-runtime-compat-diagnostics.md)：停新packet ingress，关闭UART订阅并drain，等待正在执行命令/输出；尚未执行的queued输入按§8.5整包drop并统计；已经取得的FD partial cursor保留在服务内存，但不把半包移给新UART。commit只在新UART profile兼容且真实Ready后重绑新Session；旧Session不复活，软件FD身份保持。恢复失败如实Unavailable。改变delimiter/packet capacity需关闭Shell并重新创建匹配profile，不在运行中让一包混用两个规则。

CORE detail0x0600..0x06FF：PACKET_PROFILE_REQUIRED0x0601、INPUT_CONSUMER_BUSY0x0602、PACKET_QUEUE_FULL0x0603、COMMAND_DUPLICATE0x0604、ARGUMENT_LIMIT0x0605、COMMAND_NOT_FOUND0x0606、HANDLER_PENDING0x0607、CONSOLE_FD_BUSY0x0608。公共code/flags只引用core01，停止失败保持相关UART/服务父依赖，不强关硬件。

## 7. 实施落点、预算与验收

公开header拟定 `include/nuttx/typed/console_service.h`、`shell.h`；实现 `drivers/typed/services/console.c`、`shell.c`与`builtin_ls.c`；软件FD adapter在运行服务/PAL目录，仅read/write/poll/dup/stdhandles，不注册硬件UARTfile ops。UART packet assembler仍只在UARTframework文件。SPI/CAN等其它命令handler自行调用专业API，与Shell token解析层分离。

预算按产品Consoles[]分别计queue、lease/FD/poll、ShellInstances份对象及每实例command表、ShellWorkers份执行argv/line/ls scratch和早期预建线程的内部caller栈/真实NuttX kernel对象；大payload在服务pool，禁任务栈值初始化大聚合。复制最坏cost按packet_bytes与dispatcher预算验证；不能无限linebuffer或每字符任务。

验收：默认ls与ls /dev列直接子项，目录/普通文件/Device/Alias类型正确，完整路径及稳定接口版本可见；移除后旧cursor安全，下次快照更新；namespace容量满明确NoMemory、无截短伪成功；慢输出/取消归还cursor且不重发前缀；ls执行只在worker；PS\r wholepacket含CR只匹配一次ps；CRLF跨DMA/chunk仍一个包；RAW_CHUNK拒绝ServiceOpen；unknown命令/超argc整包消费；callback只boundedcopy/release无命令执行；queue满无半包/lease泄漏；stdin部分read保cursor与terminator而typedShell不partial；无echo/编辑/TTY；reply在线路TC后归还；关闭慢handler保context与input，FD/stdhandles身份保留；UART重绑期间旧softwarepacket不被新ring覆盖；DMA/PIO路线均不影响Shell API。




内置ls可显示GPIO、ADC等typed节点，唯一来源为core02 namespace catalog的metadata快照；不打开设备，硬件访问只经typed API。原NSH的stat/opendir/readdir接入不在本轮契约内；其目录FD是目录流的软件句柄，不是GPIO/ADC硬件FD。普通file/socket FD保留，不为显示设备而复制第二份目录或实现通用硬件read/write/ioctl。

## 8. Console与Shell的实施算法

### 8.1 记录、锁与软件FD接入

拟议`console.c`私有`ConsoleRecord`含Open/Closing/Closed、移交的UART引用、RX订阅、独占输入consumer、packet free/ready链、queue_reserved计数、active_write数、packet_lease数、open-file-description引用数和诊断。每个PacketSlot含source ID/packet ID/epoch/delimiter/length、固定packet_bytes backing及free/copy_reserved/queued/leased/cursor状态；FD cursor保存slot和read_offset，Shell invocation保存slot与argv views。ShellRecord含Created/Running/Closing/Closed、复制命令表、worker、当前invocation、cancel位、Console backing引用。所有bytes/argv/ls scratch来自服务pool，不来自callback栈。

Console状态mutex保护队列及consumer，TX mutex串行整次write，Shell mutex保护注册/状态。次序固定为Shell状态检查后放Shell锁，再取得Console锁；禁止同时持Shell锁等待Console或UART。TX mutex取得后可短暂拿Console状态锁检查Open并增加active_write，放状态锁后发送；Close从不在持Console锁时等待TX mutex。UART API/handler/namespace枚举和FD poll通知均在状态锁外执行。回调仅短暂队列锁，不等TX mutex。关闭计数改变后唤醒等待者并由其重查predicate。

软件FD拟落`drivers/typed/services/console_fd.c`，公开API仍归console_service.h。当前NuttX已有`fs/inode/fs_files.c`的`file_allocate_from_inode`及VFS open/dup/poll；adapter创建软件服务inode及file_operations并由现有FD表分配，inode只持Console服务引用，不注册UART硬件inode。方向校验后构造open-file-description，配置READ/WRITE标志，再发布FD；失败反序释放file/inode/服务引用，out_fd不交无效编号。dup复用原open-file-description的共享cursor及服务引用；独立create_fd得到独立description，但输入队列仍只有一次消费，不广播packet。最后一个dup关闭时归还partial cursor packet并减description引用。标准句柄安装/继承沿用既有FD机制，未增加语言包装。

服务内部错误映射到软件FD固定为：InvalidArgument→EINVAL、NoMemory→ENOMEM、Busy→EBUSY、Unavailable/Removed→ENODEV、Timeout→ETIMEDOUT、Cancelled→ECANCELED、Unsupported→ENOTSUP、IO_ERROR及无更具体映射的专业错误→EIO。nonblocking队列/输出额度未就绪为EAGAIN；已输出正数量则POSIX write返回该数量，下一次调用才报告后续错误，不把正进度丢掉。typed write始终同时返回os_result及out_written真实前缀。fd poll可写只是当时额度，不承诺下一线程write不会竞争。

### 8.2 RX入队、读取与输出

RX callback按metadata取得对应完整UART packet，在Console服务锁内先检查Open/ingress gate、`queue_used + queue_reserved < packet_queue_count`及free slot三个条件。任一不满足整包drop-new并累计whole_packets_dropped，仍必须ReleaseRx。满足时同时取一个free slot、将其置copy_reserved、queue_reserved加1；只有这个reservation拥有队列额度，复制中的并发callback也计入上限，不能等到提交才判满。锁外复制完整length字节（长度大于配置packet_bytes属于profile错误，整包拒绝并诊断，不能截断），保存实际terminator/epoch；回锁复核ingress gate及复制结果。成功时在同一临界区将copy_reserved改queued、queue_reserved减1且queue_used加1，再入尾、增加packets_received并通知；失败/关闭时只归free、queue_reserved减1并drop计数，不增加queue_used。reservation状态只允许一次提交或放弃，关闭worker不得同时回收callback尚在复制的slot；ConsoleClose还须等待queue_reserved为0。Acquire/STDIO取得queued包时同锁将queued改leased/cursor、queue_used减1，归还packet仅归free，不再次减少queued额度。整个过程不拼接chunk、不执行Shell，源lease在回调返回前归还；没有slot或queued额度时不借用UART backing等待消费者。

SHELL Acquire在Console锁内检查route及consumer。Shell Running后只有其worker可Acquire，外部Acquire返回Busy防止抢包；未绑定Shell时显式调用者可一次取得lease并计数。有queued则摘头置leased交token，没有则在同deadline循环等待，Closing时不再发新lease而返回Unavailable。GetView只复制metadata与backing地址，Release在Closing也可将slot归free、减lease计数。STDIO read由该description的cursor锁串行，在Console锁内取一个完整queued packet；按min(count,剩余)复制，满包后归free。关闭后先drain已取得cursor/排队输入再EOF；ConsoleClose可等待FD归还，但不妨碍该FD读完/close。

write先验证参数及普通线程，等待TX mutex时使用同一绝对deadline；取得后检查Open，active_write++，放状态锁调用UART同步发送直至线路TC/DE结束或安全停止。返回前active_write--并归TX mutex；安全停止可能超过deadline但绝不提前归还源buffer。并发write A/B不交错字节，先获得TX mutex者先发送；失败仅该调用前缀有效，不自动重发。Closing拒新write，已计入active_write的调用由关闭worker安全结算。

### 8.3 worker、解析和关闭

Create预留一份Shell instance及该Shell的command上限，插入唯一ls记录后持Console backing；不占Running worker的argv/line/ls scratch。任何一步失败反序归还且不消费Console。Register在Created验证全部name字节、id/大小写折叠name唯一、容量及handler非空，再复制一项；失败不占槽。Start在Console锁检查Open并一次取得consumer，再绑定已预建的parked worker及其执行scratch；若绑定失败撤销consumer，Shell保持Created可重试。Running仅在worker绑定且consumer仍有效时发布；不得在外RAM加入KMM后临时创建线程。

worker循环等待wholepacket，按已保存delimiter精确核对包尾，移除其解析长度。用两个索引扫描：跳space/tab；记录token起点；扫描到space/tab或末尾；每插入一个argv先检查maximum_arguments。无token直接释放packet；超限parse_errors++，不调handler；找不到大小写折叠的命令unknown_commands++。找到后生成invocation绝对deadline：timeout=0用无限，否则以handler开始的单调时间加timeout并检查溢出，超过表示范围饱和为最大有限值（UINT64_MAX-1）；设置cancel=0，再锁外调用handler。handler返回后无论成功失败均completed_commands++、清invocation、释放packet；handler不得保存argv/invocation指针。is_cancelled返回Close标志或now≥deadline的逻辑或，reply_write使用同期限。

ShellClose将Created直接Closed；Running先设Closing/cancel并唤醒worker，worker不再取新packet，当前handler退出后归还packet和consumer、解绑Shell并回到parked、置Closed。Timeout留Closing及context；再次Close继续等同predicate，成功后Release销毁该Shell实例及其命令表并归Console backing；parked worker及执行scratch保持Console的预建容量位直到系统退出安全删除。ConsoleClose先关ingress/write gate、drain RX subscription、停止新Acquire，等待queue_reserved、active_write、packet leases、Shell consumer与FD descriptions归零，逐项释放queued packet并对每项queue_used恰减1后统一Close UART并Release移交引用。UART Close失败保留其引用及Console Closing；成功后Console Closed，Release只在纯backing引用也归零时最终free。普通Closed后的诊断可读，不能访问已释放UART context。

### 8.4 全入口覆盖

| 精确入口 | 流程/结果 |
|---|---|
| os_console_open_uart | 核对真实RX profile→预留pool/订阅→独占consumer→发布；成功才移交Owned UART，失败仍归caller |
| os_console_acquire_packet、os_console_packet_get_view、os_console_packet_release | §8.2队列/lease路径，get_view失败不改out，release允许Closing |
| os_console_write、os_console_create_stdio_fd | §8.1/8.2；输出真实前缀、FD表合法编号，失败不遗留description |
| os_console_close、os_console_release | §8.3统一关闭；Busy/Timeout不消费对象，纯Shell backing只延迟回收 |
| os_shell_create、os_shell_register_command、os_shell_start | §8.3三阶段事务；重复Start Busy，失败Created不丢Console引用 |
| os_shell_invocation_get_arguments、os_shell_invocation_get_deadline、os_shell_invocation_is_cancelled | 仅当前handler invocation有效，复制view表地址/期限/合作cancel；不延长packet寿命 |
| os_shell_reply_write | §8.2串行输出，沿invocation期限，返回即源borrow结束 |
| os_shell_close、os_shell_release | §8.3等待handler合作退出；Timeout保留argv/context/consumer |
| os_console_shell_get_diagnostics | Console锁一致复制饱和计数及queue；合法out成功才写，Closed仍可查 |
| 内置os_shell_builtin_ls | §5.1 namespace cursor→逐行取消检查→分段reply→所有路径Close/Release，不Open设备 |

### 8.5 容量与确定验收

packet_queue_count定义queued容量；另外预留每个允许同时持有的ConsolePacket lease、每个STDIO description partial cursor、Shell正在执行的packet槽。产品profile必须给出这些同时持有上限；总slot数=queue_count+lease上限+READ description上限+Shell worker数（本Console最多1），总payload字节=slot数×packet_bytes。queued额度与slot池是两个独立准入条件：始终保持0≤queue_used+queue_reserved≤packet_queue_count；额外lease/cursor/Shell槽不能扩大queued上限。任一额度或slot耗尽按§8.2 drop-new，不无限扩堆。FD table满不消耗Console描述配额。每个已创建Shell的命令表均含内置ls，最大argv包含argv[0]；只有1个命令槽时ls可用而新Register NoMemory。ls执行时每Running worker独占560B entry、256B path及128B scratch，namespace快照来自core02 pool并独立核算。Shell instance/command按Created至Release计，argv/line/ls scratch按同时Running计。

| 输入/交错 | 确定验收结果 |
|---|---|
| PS加CR在两个UART chunk分裂 | UART只交1完整packet，Shell调用ps一次、argv[0]保留PS |
| 3 token而maximum_arguments=2 | parse_errors加1，零handler，整包归pool |
| queue_count=2且另外有4个FD cursor槽，无消费者，连续输入3包 | 前2包入队，第3包drop-new；queue_used=2而非占满全部slot，全部源lease归还 |
| queue_used=1/queue_count=2，两个RX callback同时预约 | 只有一个能将queue_reserved从0增1，另一个drop；提交后queue_used=2，reserved=0 |
| callback复制期间ConsoleClose或profile长度失败 | reservation恰一次归还，queue_used不增、Close待reserved=0后推进，源lease仍归还 |
| STDIO read小buffer再dup读 | 两个FD共享cursor续读至terminator，不重读首段 |
| Running Shell与外部Acquire竞争 | 外部Busy，worker是唯一输入consumer |
| A write发送一半失败、B排队 | A返回真实前缀且安全归还，B后执行，不重发A前缀 |
| ShellClose时handler不退出 | Timeout保留invocation/context；handler合作退出后同Close成功 |
| FD还开着调用ConsoleClose | Timeout保留软件FD及UART引用；FD关闭后可完成屏障 |
| 早期预建worker失败或内部KMM预算不足 | Ready前拒绝，保留真实owner并清理；外RAM Ready后的ShellStart不创建线程 |

freeze时固定整包drop未执行queued输入（同锁逐项queue_used减1并归free）并累计whole_packets_dropped（不保留第二route选项）；正在handler的packet保留到handler退出，FD partial cursor在服务内存保留并可继续drain。commit仅在新UART delimiter/capacity与原profile相同且实际Ready时重绑；不兼容返回ConfigConflict并保持Unavailable，需关闭重建服务。启动逆序清理与关闭均不得撤销仍被callback/handler持有的pool。本章是实施规范，本轮未运行Console/FD/UART测试。

### 8.6 Shell实例、预建worker与内部峰值

`ShellWorkers` 只表示每个 Console 可同时 **Running** 的普通 worker 数，首版为 0/1；它既不限制 `os_shell_create` 后仍处于 Created 的 Shell 个数，也不等于 Shell 对象池大小。`Consoles[]` 新增唯一产品字段 `ShellInstances:uint32_t`（可同时 Created/Running/Closing/Closed 但未 Release 的 Shell 上限）、`ShellWorkerStackBytes:uint32_t`、`ShellWorkerPriority:uint32_t`。同一`os_console_capacity` profile-only source record `SourceKey(0,2124)` 原 field2…10 保持九项、field11=`PollWaiters`，追加 field12=`ShellInstances`、field13=`ShellWorkerStackBytes`、field14=`ShellWorkerPriority`；不加 public Shell/Console 方法、DTB option 或第二 worker Kconfig 数。`ShellInstances=0` 时 ShellCreate 拒绝容量、ShellWorkers/Commands/Argv/LineBytes/StackBytes/Priority 均0；`ShellInstances>=1` 时 `ShellWorkers=1`、`ShellCommands>=1`（每 Shell 含内置 ls）、`ShellArgv>=1`（含 argv[0]）、`ShellLineBytes>=1`、`ShellWorkerStackBytes` 合法、`ShellWorkerPriority` 在目标调度范围。允许多个 Created Shell，但同一 Console 只有一个 input consumer 与一个 Running worker；第二个 Start Busy，纯 Created Shell 持 Console backing 引用且不占 worker，直到该 Shell Release。`ShellInstances>=ShellWorkers`，不由 ShellWorkers=1 推出只能创建一只 Shell。

产品 `ShellCommands` 是 **每个 Shell** 的 command 表容量；`os_shell_create(options.command_capacity)` 要求 `1..ShellCommands`，`maximum_arguments` 要求 `1..ShellArgv`，`command_timeout_ns` 沿已有语义。完整预留按上界计：`shell.instance` count=`Σ ShellInstances_i`，`shell.command_slots` count=`Σ ShellInstances_i*ShellCommands_i`，而 `shell.argv/shell.line/shell.ls_scratch` 只需按同时 Running 的 `Σ ShellWorkers_i` 各自上限计；不能用 `ShellWorkers_i*ShellCommands_i` 漏掉其它 Created Shell 的注册表，也不能为每 Created Shell 额外启动线程。`shell.instance` 固定 type=`os_shell_record`、`shell.command_slots`=`os_shell_command_slot`、`shell.argv`=`os_shell_argv_slot`、`shell.line`=`uint8_t`、`shell.ls_scratch`=`os_shell_scratch`、`shell.worker_control`=`os_shell_worker_control`，除 `uint8_t` 外均在唯一拟新增 `drivers/typed/services/shell_internal.h` 声明并用目标 C `sizeof/_Alignof` probe，全部 placement=`InternalCritical`。receiver/lifetime：ShellCreate 预约 instance+该 Shell 的 command 上界、Release 才归还（Created/Closed 未 Release 仍占）；Register 只用已预约 command slot；ShellStart 预约一个 parked worker、argv/line/scratch 及 Console input consumer，ShellClose 完整 handler/callback/packet drain 后解绑并把 worker 重新 parked；Close Timeout 不解绑/不复用。内置 ls 每 Shell 的注册 metadata 占其 command 上界 1，而执行时 560B entry/256B path/128B scratch 是**每 Running worker** 独享的实际 target C scratch，不能落任务栈或按 ShellInstances 重复计。

`ShellWorkerStackBytes` 的 product 值仅在 `ShellWorkers=1` 时为正，至少为selected target C catalog的`shell_worker_min_stack_bytes`产品floor，满足`kthread_create_with_stack`的目标栈对齐/最大范围；实际.su/map/栈高水位与guard在集中目标验收核；不填假想固定 2048。`ShellWorkerPriority` 仅在启用时为目标 `SCHED_PRIORITY_MIN..SCHED_PRIORITY_MAX`（当前头为1..255）及所选调度策略许可值，且目标调度/预算设计须容纳worker与core dispatcher/engine的持续负载；禁用时二者均0。生成 `OS_CFG_CONSOLES_SHELL_INSTANCES_TOTAL=ΣShellInstances`、`OS_CFG_CONSOLES_SHELL_WORKERS_TOTAL=ΣShellWorkers`、按 UART DeviceId 的只读三字段表及 `capacity.fieldMap` 中 `SourceFieldKey(SourceKey(0,2124),12/13/14)`；每个 worker 的静态 caller 栈是链接在内部 RAM 的独立 aligned `uint8_t[align_up(ShellWorkerStackBytes_i,targetStackAlign)]`，poolId=`shell.worker_stack`，总 bytes=`Σ ShellWorkers_i*align_up(ShellWorkerStackBytes_i,targetStackAlign_i)`，类型 `<stdint.h>`，placement 固定 IC，不能挪到未来可能被关闭的外 RAM。`shell.worker_control` count=`ΣShellWorkers`，probe/IC；另 `shell.worker_kernel` 逐 worker 计真实 NuttX `kmm` TCB/group/env/file/wait object 以及 parked semaphore，和 caller 栈不同 poolId/不同物理 owner，不得只算栈。ABI/link layout、高水位和实际地址由 core06 启动 coordinator 验证；若目标无法给这些附加对象确定上界，拒绝 Ready，不把未知 heap 当零。

启动阶段按 core06 **外 RAM 尚未并入 KMM/UMM 的内部 heap 窗口**，与 dispatcher/engine 两 worker 一起，为产品 profile 所有 selected Console 的 `ShellWorkers` 预创建 parked 普通 `kthread_create_with_stack` worker；其 caller 栈来自上述生成静态 IC 对象，TCB/group/env/file/wait 从此时 internal `kmm` 分配。coordinator 串行创建、记录每个 thread 的 KMM delta/地址及总 high-water，并与 target bound、SoC emergency 固定区、FMC BSS、PUB frame 和全部池相加；超预算不发布 Console/Session Ready。一个 worker 永久归该 Console 的产品容量位，未绑定 Shell 时阻塞在有界 parked wait；`ShellStart` 仅在既有服务锁中取得 Console consumer、绑定并唤醒已存在 worker，**不再普通创建线程**；创建失败只能发生在早期启动并拒绝 Ready。`ShellClose` 结束当前 handler、归还 packet/consumer、解绑且停回 parked，worker仍存活；系统退出在 Console/Shell/FD/回调全部 drain 后终止并删除 worker。不同 UART 各有自己的已预算 worker，可并行 Running；同 UART 多 Created/一 Running 保持现 public API 语义。配置切换改变 Shell mode 只能在这批固定产品 worker/stack/实例池内；候选要求超过 boot 已创建数则在 P5/Load 拒绝该次切换，不能在外 RAM heap 已开放后临时 `kthread_create` 使内核对象落错内存。old Shell 纯 backing、正在执行的 worker、retired packet/description/poll pin 继续占各自池，按 oldLive+newRequired 验峰值。

`ProductProfileCompiler`/manifest 必须对 ShellInstances/Commands、worker control/stack/kernel overhead/argv/line/ls scratch分别给稳定 poolId/countFormula/target probe/placement/receiver/lifetime；既有 `console.payload` 的 `+ShellWorkers` 只为 Running worker 保留 packet backing，不可顺手用它代表 ShellRecord 或 kernel thread。重点验收：同UART创建两只Shell且各有独立命令表，只有一只可Running；Close后第二只复用同parked worker，Start不创建线程；Created/Closed未Release继续占ShellInstances；慢handler的Close Timeout保留worker与Console pin。目标内存地址、.su/map与栈高水位留集中目标gate。此节是正式设计合同；实施与目标验证仍需独立证据。
