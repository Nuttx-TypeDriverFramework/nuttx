# Device命名空间、接口身份与配置权限

Contract version：1.0。状态：产品设计候选，尚未批准实施。

## 1. 职责、依赖与权威

本模块唯一拥有Device身份、registry查找、接口身份信息、配置owner授权和设备状态事件。公共标量/结果布局引用[core01](01-c-api-contract.md)，Session与callback寿命引用[core05](05-request-event-lifecycle.md)，设备描述/alias生成引用[platform02](../platform/02-device-tree-dynamic-config.md)。专业参数、capabilities与方法由family定义，不放进namespace万能执行入口。

一个Device是有稳定身份的物理、逻辑或动态实例；Session是一次open。别名指向同一实例，不重复注册硬件。变化后新generation不使旧Session自动重绑。普通文件仍通过VFS open得到FD，typed硬件Open得到自己的opaque Session；classification检查真实节点和interface，不检查路径含有can等文本。

## 2. 数据契约

```c
typedef struct {
  os_abi_header abi;
  _Alignas(8) os_device_id device_id;
  uint64_t generation;
  os_descriptor_id descriptor_id;
  uint16_t family_domain;
  uint16_t state;
  os_epoch configuration_epoch;
  uint32_t interface_count;
  uint32_t alias_count;
} os_device_info;

typedef struct {
  os_abi_header abi;
  os_interface_id interface_id;
  uint16_t interface_major;
  uint16_t interface_minor;
  uint32_t flags;
} os_device_interface_info;

typedef struct {
  os_abi_header abi;
  os_device_info device;
  uint32_t event_kind;
  uint32_t reserved;
} os_registry_event;

typedef struct os_platform_config_owner os_platform_config_owner;
typedef void (*os_registry_callback)(void *context,
                                     const os_registry_event *event);
```

os_device_info大小48，offset：abi0/id8/generation16/descriptor24/domain28/state30/epoch32/interface_count40/alias_count44；interface_info大小32。state编码REGISTERED1、INITIALIZING2、READY3、SUSPENDED4、REMOVING5、REMOVED6、FAILED7、RECONFIGURING8。generation不为0；configuration_epoch只说明关联现役配置，不替代状态检查。flags首版为0。interface major/minor独立于结构abi major/minor，不能用header版本冒充某family支持版本。

registry event_kind：ADDED1、READY2、STATE_CHANGED3、REMOVED4。payload是当时的具名快照；事件不是活Device指针，保留时需复制。readonly capability_bits不放入通用info，应用通过家族专用capability查询，避免混淆不同领域的位含义。

### 2.1 唯一家族、接口与binding身份catalog

`os_family_id`是core01唯一声明的uint32_t。下表是稳定literal编号，SDK/Host/OS从本表schema生成；不是当前数组位置、类型名、domain或InterfaceID的转换。family定义专业绑定角色，domain只解释os_result.detail，128bit InterfaceID定义可查询的调用契约，三者独立且不可互换。InterfaceID的实际bytes只引用[core01公共catalog](01-c-api-contract.md)，本表不再复制GUID值。主家族25种，USB interface/endpoint另有2个子角色，共27项；0固定OS_FAMILY_NONE，只供无专业接口的资源provider，不可供typed Query或硬件family backend注册。

| os_family_id常量 | 固定u32 | InterfaceID符号 | role | result domain |
|---|---:|---|---|---|
| OS_FAMILY_CAN | 1 | OS_INTERFACE_CAN | PRIMARY | CAN |
| OS_FAMILY_SPI | 2 | OS_INTERFACE_SPI | PRIMARY | SPI |
| OS_FAMILY_I2C | 3 | OS_INTERFACE_I2C | PRIMARY | I2C |
| OS_FAMILY_UART | 4 | OS_INTERFACE_UART | PRIMARY | UART |
| OS_FAMILY_GPIO | 5 | OS_INTERFACE_GPIO | PRIMARY | GPIO |
| OS_FAMILY_TIMER | 6 | OS_INTERFACE_TIMER | PRIMARY | TIMER |
| OS_FAMILY_PWM | 7 | OS_INTERFACE_PWM | PRIMARY | PWM |
| OS_FAMILY_ADC | 8 | OS_INTERFACE_ADC | PRIMARY | ADC |
| OS_FAMILY_DAC | 9 | OS_INTERFACE_DAC | PRIMARY | DAC |
| OS_FAMILY_SD_HOST | 10 | OS_INTERFACE_SD_HOST | PRIMARY | STORAGE |
| OS_FAMILY_BLOCK | 11 | OS_INTERFACE_BLOCK | PRIMARY | STORAGE |
| OS_FAMILY_MTD | 12 | OS_INTERFACE_MTD | PRIMARY | STORAGE |
| OS_FAMILY_QSPI | 13 | OS_INTERFACE_QSPI | PRIMARY | MEMORY |
| OS_FAMILY_FMC | 14 | OS_INTERFACE_FMC | PRIMARY | MEMORY |
| OS_FAMILY_NET | 15 | OS_INTERFACE_NET | PRIMARY | NET |
| OS_FAMILY_USB_HOST | 16 | OS_INTERFACE_USB_HOST | PRIMARY | USB |
| OS_FAMILY_USB_INTERFACE | 17 | OS_INTERFACE_USB_INTERFACE | USB_INTERFACE | USB |
| OS_FAMILY_USB_ENDPOINT | 18 | OS_INTERFACE_USB_ENDPOINT | USB_ENDPOINT | USB |
| OS_FAMILY_USB_DEVICE | 19 | OS_INTERFACE_USB_DEVICE | PRIMARY | USB |
| OS_FAMILY_DISPLAY | 20 | OS_INTERFACE_DISPLAY | PRIMARY | DISPLAY |
| OS_FAMILY_CAMERA | 21 | OS_INTERFACE_CAMERA | PRIMARY | CAMERA |
| OS_FAMILY_AUDIO | 22 | OS_INTERFACE_AUDIO | PRIMARY | AUDIO |
| OS_FAMILY_SENSOR | 23 | OS_INTERFACE_SENSOR | PRIMARY | SENSOR |
| OS_FAMILY_RTC | 24 | OS_INTERFACE_RTC | PRIMARY | RTC |
| OS_FAMILY_WATCHDOG | 25 | OS_INTERFACE_WATCHDOG | PRIMARY | WDT |
| OS_FAMILY_ENTROPY | 26 | OS_INTERFACE_ENTROPY | PRIMARY | ENTROPY |
| OS_FAMILY_CRC | 27 | OS_INTERFACE_CRC | PRIMARY | CRC |

role使用u32固定OS_DEVICE_ROLE_PROVIDER=0、OS_DEVICE_ROLE_PRIMARY=1、OS_DEVICE_ROLE_USB_INTERFACE=2、OS_DEVICE_ROLE_USB_ENDPOINT=3。provider必须family=NONE；PRIMARY必须匹配表内主家族；USB_INTERFACE/ENDPOINT必须匹配对应family并拥有真实父实例，接口节点的parent为USB_HOST实例或该host下动态设备，endpoint的parent为该USB_INTERFACE实例。SDK binding catalog的基础/专业subbinding记录必须核对完整family与role、ABI版本和typed options类型；不能只判断binding_id存在就接纳。

基础provider及专业binding/subbinding ID公式唯一引用platform02的compiled binding catalog，core02不重新编号。family的基础binding是该catalog对应family的一项；专业subbinding可以细分同一family的配置/连接角色，但不能借subbinding越过本表声明成另一个family。厂商private binding也必须显式声明family/role并经过compiled catalog验证，不从厂商数值范围猜硬件类型。模块代码身份module_id另归core04 compiled module catalog，不是descriptor_id或device_id。

### 2.2 Device身份与descriptor_map

Host编写面使用目标库生成的family/role类型化引用与具名稳定节点；工具按[Host Compiler §4.1](../tooling/01-host-platform-config-compiler.md)自动维护数字映射，用户不手写device_id/descriptor_id。platform02内部device记录承载二者。device_id为非0、bit63=0的64bit稳定身份，descriptor_id为1..0x7fffffff；一个snapshot内分别全局唯一。schema不得把device_id低32bits、数组下标、路径hash、module_id或family编号当descriptor_id。同一实例的新snapshot保留这对身份；同路径换硬件/角色必须使用新StableName并生成新device_id并由registry分配新generation，不悄悄重绑旧Session。alias不分配新的descriptor。

registry唯一拥有descriptor_map，key为完整(descriptor_id,configuration_epoch)，value为device_id、generation、family_id、binding_id、role及compiled binding引用。旧epoch map保留到所有引用旧配置的Session、Request、prepared plan、backend注册、module执行引用及live snapshot都归还。新epoch中descriptor即使数值相同也不得在这些引用未归还前指向无关实例；同一身份的配置更新按epoch区分。移除/退休不等于可立即复用。注册记录不能靠一次GetInfo再无guard使用底层context；持有binding ref到prepared context停止、drain并归还。

动态device_id由registry在bit63=1范围单调分配（0x8000000000000001..0xfffffffffffffffe），动态descriptor_id从0x80000000..0xfffffffe分配，0xffffffff保留。两种分配器独立，绝不互相截断转换；本次boot不复用已用动态值，耗尽返回NoMemory。generation同样非0且每次身份实例重建递增，溢出拒绝创建；boot内唯一性由registry管理，不承诺掉电后动态身份保持。静态descriptor退休后也须上述所有引用归还才能用于无关实例；allocator保留退休记录直到可回收，容量满不能覆盖活map。

```c
/* kernel-only registry header；所有方法由device_registry.c唯一实现。 */
typedef struct os_device_binding_ref os_device_binding_ref;
typedef struct {
  os_abi_header abi;
  os_device_id parent_device_id;
  os_family_id family_id;
  uint32_t binding_id;
  uint32_t role;
  uint32_t flags;
} os_dynamic_device_desc;
typedef struct {
  os_abi_header abi;
  os_device_id device_id;
  uint64_t generation;
  os_epoch configuration_epoch;
  os_descriptor_id descriptor_id;
  os_family_id family_id;
  uint32_t binding_id;
  uint32_t role;
} os_device_binding_info;
os_result os_registry_dynamic_reserve(const os_dynamic_device_desc *description,
                                      os_device_info *out);
os_result os_registry_dynamic_discard(os_device_id device_id,
                                      uint64_t generation);
os_result os_registry_descriptor_acquire(os_descriptor_id descriptor_id,
                          os_epoch expected_epoch, os_family_id expected_family,
                          uint32_t expected_binding_id, uint32_t expected_role,
                          os_device_binding_ref **out);
os_result os_registry_descriptor_get_info(os_device_binding_ref *binding,
                                          os_device_binding_info *out);
os_result os_registry_descriptor_release(os_device_binding_ref *binding);
```

DynamicDesc大小32/align8：abi0、parent8/u64、family16/u32、binding20/u32、role24/u32、flags28/u32；flags首版0。BindingInfo大小48/align8：abi0、device8、generation16、epoch24、descriptor32、family36、binding40、role44。这些是kernel本地ABI，不是DTB格式。Reserve只由热插拔/专业枚举协调器调用，验证compiled catalog、真实parent及capacity后分配身份/descriptor；它在registry锁内捕获当前source epoch并写out.configuration_epoch，建立INITIALIZING的staged map，不启动硬件、不公开路径。有正在进行的epoch transition时返回Busy，协调器完成reserve后把身份注入同一source epoch的candidate，Prepare必须匹配该source，否则撤销/重建reservation，不跨epoch沿用staged map。输出结构由调用者设置abi，失败out不变；设备路径/接口来自同一candidate snapshot及compiled binding，不能在desc塞任意函数指针。初始化过程中family的os_x_backend_register使用返回的descriptor进入同一map；禁止另建family私有身份表。发布后的Owned descriptor/binding读取仍由DescriptorAcquire核完整key；**发布前**Boot与动态stage的backend注册只在唯一registration gate内，从同一未发布registration frame按descriptor私有读取完整DeviceId/generation/descriptor/family/binding/role与借用到registration_end的snapshot，并与选中compiled catalog/本次reservation逐字段核，不查active frame、不捏造非零epoch。staged记录仅允许同source transition的协调器注册，不允许应用Open。现有os_x_backend_register(descriptor,ops,context)不变：注册协调器在这一窗口调用，adapter用该candidate身份值核期望字段，现有backend-register仍写同一candidate row并拒重复；未进入当前唯一窗口则InvalidContext。一个descriptor只允许一个待绑定map；不得在active与候选map之间凭数组位置选一个。设备的published map可随统一epoch发布复制/迁移同一未改身份的compiled backend记录，旧binding refs保留旧冻结info，旧epoch prepared请求按生命周期拒绝新提交；这不要求重复初始化硬件或用descriptor混淆两个generation。

候选snapshot采用已reserve身份，actual report成功并完成依赖验收后由既有registry_epoch_prepare/publish/finish单点发布为Ready及路径；热插拔也服从同一epoch发布器，仅加本节私有pair编排入口，不增加公开dynamic publish API。Discard只在从未公开的INITIALIZING reservation且没有backend注册、binding ref、prepared context或相关请求时成功；否则Busy，不能强撤仍被引用的record。失败初始化需先安全停止、注销backend并归还binding引用，再Discard，已公开设备按统一Remove/Close/epoch流程退休。

SDMMC首版card+BLOCK从现有动态池作**一组私有原子reserve**：同expected_source的active Ready SD host、已选card-metadata factory及BLOCK compiled forwarded binding、两空node/ID/descriptor和两个合法out全通过才一次建立两条未公开INITIALIZING记录，BLOCK的Device parent为本次新card ID、card parent为active host。任一失败不留下半组；普通`os_registry_dynamic_reserve`对任意INITIALIZING parent的拒绝仍不放宽。ADD/REMOVE私有出版只接同组两行且逐项核完整ID/generation/descriptor/family/binding/role/parent/path与本次reserve或现役frame，不能跨source epoch重用reservation；高水位即使abort也不回收。路径与alias沿现有inode staged claim、同一publisher，media callback/ISR不直接提交。

card metadata的精确类型为`(OS_FAMILY_NONE=0,binding_id=0,OS_DEVICE_ROLE_PROVIDER=0)`，仅已选SD host card factory的导出可授权；静态resource-provider metadata也可用该数字组合，但必须来自已选target provider export且被resource.provider_device_id/provider registration引用，二者靠来源和parent区分，任意调用者不能自行造0/0/0。两类均无专业typed interface，`GenericOpen→Unknown→identity query→Close`沿Core基础Session生命周期；`QueryInterface`/typed helper对不存在接口沿既有`OS_TYPE_MISMATCH`返回，不加metadata专属Unsupported码。metadata Open不交硬件lease/配置权或读写/ioctl；真实Ready由provider Observe或card Probe判，不因metadata Open伪造。selected 0/0/0的窄分支可有interface_count0/binding0，其他family0/binding0组合仍拒绝。

DescriptorAcquire验证expected_epoch/family/binding/role全匹配，0 epoch/binding或非法组合InvalidArgument；缺记录NotFound、旧实例/epoch已失效Removed、角色/family错误TypeMismatch、catalog版本错误VersionMismatch。成功返回一个Owned binding ref，GetInfo交付冻结映射，Release归还一次且不阻塞。family adapter通过自己的typed context getter核对该ref与相同prepared context的descriptor/epoch/role，不能将ref强转HAL context或读取device_id低位定位实例。binding ref保活map及compiled module代码，不代表已获得硬件资源lease或免除core05停止屏障。方法只允许kernel普通线程，有界资源满NoMemory，不能在ISR分配或推进注册。实际可达性/内存/cache仍由platform01报告，不由family_id推断。

## 3. 公开C接口

```c
os_result os_device_lookup(const char *path, os_device_info *out);
os_result os_device_get_info(os_device_id device_id, uint64_t generation,
                             os_device_info *out);
os_result os_device_get_interface(os_device_id device_id, uint64_t generation,
                                  uint32_t index, os_device_interface_info *out);
os_result os_device_get_alias(os_device_id device_id, uint64_t generation,
                              uint32_t index, char *utf8, uint32_t capacity,
                              uint32_t *out_required);
os_result os_registry_subscribe(uint32_t event_mask,
                                os_registry_callback callback, void *context,
                                os_subscription **out);
os_result os_platform_config_owner_acquire(os_deadline deadline,
                                          os_platform_config_owner **out);
os_result os_platform_config_owner_release(os_platform_config_owner *owner);
```

Lookup要求绝对、NUL终止且有效UTF-8路径，大小写敏感，最大255byte（不含NUL）；非法UTF-8、空路径、相对路径及`.`/`..`分量均返回InvalidArgument，重复斜线规范化。根目录只保留一个斜线；末尾斜线仅目录允许，不能把device改成directory。注册节点basename必须非空，不含斜线、NUL或`.`/`..`特殊分量；生成输入/二进制中声明长度内出现NUL视为非法，C API以首NUL作为字符串结束且不读取其后字节。alias只能直接指向真实Device身份，不允许alias链或循环；Lookup解析alias后返回同一target身份/generation，移除target后alias不可Open。路径注册/alias碰撞构建或Load阶段报配置冲突；运行新注册碰撞同样失败。普通文件节点返回TypeMismatch，不进入file ops执行。Lookup只读metadata，不建Session、不启动硬件；非Ready状态允许查询但typed Open拒绝。

GetInfo/GetInterface/GetAlias必须同时匹配id与generation；旧generation返回Removed，不错误返回新插入实例。index从0起，越界InvalidArgument；输出结构先由调用者设置abi header，方法成功才写完整结果。GetAlias返回required包含NUL；capacity不足返回InvalidArgument、detail=ALIAS_BUFFER_TOO_SMALL，utf8和out_required均保持不变。capacity=0、utf8=NULL允许纯长度查询，返回OK并给required；其余NULL组合非法。调用者先查询长度再提供完整容量，不依赖失败时的半个输出。

event_mask按event_kind的bit0..3选择，0非法。Subscribe成功返回Subscription，dispatcher派发，不在ISR执行应用。系统registry事件队列有界，状态快照可合并，但REMOVED需要保留最终失效状态及可查询generation；overflow有统计和可读registry快照恢复，不影响Request的可靠terminal。退订统一用core01的os_subscription_close/release，不另造unsubscribe寿命。

## 4. 统一Open、接口发现与共享Session

公共opaque声明和open参数由core01唯一拥有：`os_unknown`、`os_interface_ref`、`os_session_id`及`os_device_open_options`。后者固定24字节、align8：abi offset0/8B，deadline offset8/8B，flags offset16/u32，reserved offset20/u32。flags仅公共OS_OPEN_CONFIG_OWNER、OS_OPEN_SHARED；reserved为0。deadline限制资源等待和初始化；失败必须完成硬件安全回滚才返回，因此安全停止可能超过期限。无权限不等待。所有out handle在接纳前置NULL，失败不遗留对象。

```c
/* device.h：本模块唯一声明权威；使用core01的类型。 */
os_result os_device_open(const char *path, const os_device_open_options *options,
                         os_unknown **out);
os_result os_device_open_checked(const char *path, os_device_id expected_device,
                         uint64_t expected_generation,
                         const os_device_open_options *options, os_unknown **out);
os_result os_unknown_query_interface(os_unknown *object,
                         const os_interface_id *interface_id,
                         uint16_t major, uint16_t minimum_minor,
                         os_interface_ref **out);
os_result os_unknown_get_info(os_unknown *object, os_device_info *out);
os_result os_unknown_get_session_id(os_unknown *object, os_session_id *out);
os_result os_unknown_retain(os_unknown *object);
os_result os_unknown_release(os_unknown *object);
os_result os_device_close(os_unknown *object, os_deadline deadline);
os_result os_interface_ref_get_info(os_interface_ref *view,
                         os_device_interface_info *out);
os_result os_interface_ref_get_session_id(os_interface_ref *view,
                         os_session_id *out);
os_result os_interface_ref_retain(os_interface_ref *view);
os_result os_interface_ref_release(os_interface_ref *view);
os_result os_interface_ref_close(os_interface_ref *view, os_deadline deadline);
```

Open查找真实typed节点并取得一个Owned Unknown引用，固定device_id、generation及非0 session_id。同一路径再次Open创建独立Session；alias打开同一个Device的不同Session，不能重复初始化物理硬件。directory与普通file不是设备对象，返回TypeMismatch；普通file仍POSIX open，网络仍socket。接口major必须相等、实际minor必须≥minimum_minor；找不到ID为TypeMismatch，版本不足VersionMismatch。Query成功取得同一Session的一个Owned接口引用，不再次open硬件、不改变默认配置。InterfaceRef提供身份/版本查询、受控的全Session Close管理和引用释放，不提供专业I/O，也不可转换为应用执行函数表。

GenericOpen先验证该候选每接口声明的唯一profile或显式NONE，以及全部必需连接/transport/资源、队列预算和共享策略；只安装该family实际需要的设备/会话状态，全部成功才发布可用Session。仅原owner明确具有常驻接收的family启动接收；NONE或运行操作输入不被补造成默认配置。缺必需profile则ConfigConflict；显式NONE合法，不交付只能靠事后configure修补的半可用对象。默认无配置owner；flags=0采用该实例生成的允许共享政策，并按专业recipe翻译为合法flags；SD raw-host仍必须显式CONFIG_OWNER。显式SHARED要求该接口支持共享。owner flag只获得实例配置权。每Session的全部接口共享同一实例配置lease，Query不会扩大权限。第二配置owner申请返回Busy；Configure不得获取或升级配置权，所有便利Open也遵循此规则。每family的方法仍检查对应绑定角色和实际能力。

各family的os_x_open是便利入口：内部使用同一个Session factory，按该family公开options和既定recipe构造待发布的会话状态，再验证typed binding，最后一次性发布。不能先公开GenericOpen/启动RX，再修改queue或profile。family方法及参数仍由家族拥有；便利Open失败回滚并out=NULL。通过GenericOpen取得的typed view采用该接口声明的生成profile或NONE，需要改变共享硬件配置时走owner专业Configure；队列/profile的open-time字段不能在公开后偷偷替换。只有专业owner声明的真实默认root须生成并验证，runtime-only/NONE不生成伪默认。factory不是另一个公开open API。

UART的唯一GenericOpen默认见[UART §5](../drivers/uart.md)：compiled interface给同代pointerfree`os_uart_default_options` root，候选snapshot按`(descriptor,65540,PRIMARY)`取得并验证`open{ring/chunk/rx_profile}+initial_line`，UART factory按line→ring/profile→启动RX→发布Session顺序执行。GenericOpen flags=0取得独占非配置owner会话，仍可TX/RX/Query；CONFIG_OWNER取得同一设备的独占配置权；SHARED首版Unsupported、已有会话Busy。公开便利`os_uart_open`仍要求owner options，只覆盖该Session的ring/chunk/profile，initial_line仍来自同一默认；Configure只改line、不改已冻结profile。root的open.flags=0不能授予配置权。缺default、版本/能力/profile不符则发布前拒绝，不用空options补半可用会话。

SessionKernelRecord、实例配置lease和引用guard唯一由drivers/typed/core/device_session.c拥有；family framework消费core binding adapter授予的专业view，不能把lower context冒充Session。compiled family registration（core03及各family的os_x_backend_register）提供descriptor→interface ID/major/minor/BindingId/角色映射；BindingId为SDK catalog中的固定u32身份，角色由compiled adapter记录。生成的默认profile是各family options的typed值，由对应family验证并安装；核心不以void* options执行万能操作。接口新增须同时新增SDK catalog条目、专业adapter、typed Query helper及家族能力/关闭验收。Query仅调用compiled adapter做安全view包装；全Session Close通过core05统一结算，backend无独立引用图。

以下表是`device_query.h`的唯一声明清单，各family头仅包含它；每行精确prototype是`os_result os_unknown_query_<name>(os_unknown *object, <type> **out);`。major固定当前family 1，minimum_minor固定0；版本探查使用通用QueryInterface。表中的类型由各family头唯一前置声明，生成SDK消除循环include。

| name | type | interface ID符号（16B SDK生成常量） |
|---|---|---|
| can | os_can_session | OS_INTERFACE_CAN |
| spi | os_spi_session | OS_INTERFACE_SPI |
| i2c | os_i2c_session | OS_INTERFACE_I2C |
| uart | os_uart_session | OS_INTERFACE_UART |
| gpio | os_gpio_session | OS_INTERFACE_GPIO |
| timer | os_timer_session | OS_INTERFACE_TIMER |
| pwm | os_pwm_session | OS_INTERFACE_PWM |
| adc | os_adc_session | OS_INTERFACE_ADC |
| dac | os_dac_session | OS_INTERFACE_DAC |
| sd_host | os_sd_host_session | OS_INTERFACE_SD_HOST |
| block | os_block_session | OS_INTERFACE_BLOCK |
| mtd | os_mtd_session | OS_INTERFACE_MTD |
| qspi | os_qspi_session | OS_INTERFACE_QSPI |
| fmc | os_fmc_session | OS_INTERFACE_FMC |
| net | os_net_session | OS_INTERFACE_NET |
| usb_host | os_usb_host_session | OS_INTERFACE_USB_HOST |
| usb_interface | os_usb_interface_session | OS_INTERFACE_USB_INTERFACE |
| usb_endpoint | os_usb_endpoint_session | OS_INTERFACE_USB_ENDPOINT |
| usb_device | os_usb_device_session | OS_INTERFACE_USB_DEVICE |
| display | os_display_session | OS_INTERFACE_DISPLAY |
| camera | os_camera_session | OS_INTERFACE_CAMERA |
| audio | os_audio_session | OS_INTERFACE_AUDIO |
| sensor | os_sensor_session | OS_INTERFACE_SENSOR |
| rtc | os_rtc_session | OS_INTERFACE_RTC |
| watchdog | os_watchdog_session | OS_INTERFACE_WATCHDOG |
| entropy | os_entropy_session | OS_INTERFACE_ENTROPY |
| crc | os_crc_session | OS_INTERFACE_CRC |

```c
os_result os_unknown_query_can(os_unknown *object, os_can_session **out);
os_result os_unknown_query_spi(os_unknown *object, os_spi_session **out);
os_result os_unknown_query_i2c(os_unknown *object, os_i2c_session **out);
os_result os_unknown_query_uart(os_unknown *object, os_uart_session **out);
os_result os_unknown_query_gpio(os_unknown *object, os_gpio_session **out);
os_result os_unknown_query_timer(os_unknown *object, os_timer_session **out);
os_result os_unknown_query_pwm(os_unknown *object, os_pwm_session **out);
os_result os_unknown_query_adc(os_unknown *object, os_adc_session **out);
os_result os_unknown_query_dac(os_unknown *object, os_dac_session **out);
os_result os_unknown_query_sd_host(os_unknown *object, os_sd_host_session **out);
os_result os_unknown_query_block(os_unknown *object, os_block_session **out);
os_result os_unknown_query_mtd(os_unknown *object, os_mtd_session **out);
os_result os_unknown_query_qspi(os_unknown *object, os_qspi_session **out);
os_result os_unknown_query_fmc(os_unknown *object, os_fmc_session **out);
os_result os_unknown_query_net(os_unknown *object, os_net_session **out);
os_result os_unknown_query_usb_host(os_unknown *object, os_usb_host_session **out);
os_result os_unknown_query_usb_interface(os_unknown *object, os_usb_interface_session **out);
os_result os_unknown_query_usb_endpoint(os_unknown *object, os_usb_endpoint_session **out);
os_result os_unknown_query_usb_device(os_unknown *object, os_usb_device_session **out);
os_result os_unknown_query_display(os_unknown *object, os_display_session **out);
os_result os_unknown_query_camera(os_unknown *object, os_camera_session **out);
os_result os_unknown_query_audio(os_unknown *object, os_audio_session **out);
os_result os_unknown_query_sensor(os_unknown *object, os_sensor_session **out);
os_result os_unknown_query_rtc(os_unknown *object, os_rtc_session **out);
os_result os_unknown_query_watchdog(os_unknown *object, os_watchdog_session **out);
os_result os_unknown_query_entropy(os_unknown *object, os_entropy_session **out);
os_result os_unknown_query_crc(os_unknown *object, os_crc_session **out);
```

这些27个helper是QueryInterface的安全typed形式：内部复用相同身份/版本检查，再核对compiled BindingId与角色，返回一个Owned专业view；应用无需也不得把Unknown/InterfaceRef强转成os_x_session。通用Query适合发现和保留接口，正常业务直接typed helper取得可调用view，不需要先取得InterfaceRef再强转。接口ID的实际16字节常量已在core01公共catalog固定；SDK生成器仅复制catalog literal，禁止按domain、类型名、hash或运行地址推导。同一core01 catalog是ID数值唯一权威。familyCapabilities通过os_x_get_capabilities查询，不制造跨family通用capabilities union。

所有view引用同一SessionKernelRecord；os_x_close与os_device_close进入同一全Session屏障，任一view Close会停止该Session全部接口。Close先原子进入Closing，拒新I/O、Query及Retain；完成全部Request、安全停止、subscription callback drain、应用lease归还后Closed，Timeout保留Closing。纯Unknown/InterfaceRef/typed view引用不阻碍Close，避免调用者持有自己返回对象造成死锁；它们只延后backing回收。已有Request结果和lease归还遵循core01/core05，不能因Unknown已Closed而失效。

Close成功后身份/版本/结果查询及Release仍可用，I/O禁止，方法以Unavailable/detail=SESSION_CLOSED返回；Closing新操作同样拒绝。Unknown、InterfaceRef与typed view均计入调用者管理引用；os_interface_ref_close提供同一Session屏障，纯inspect引用不阻Close但也可负责最终Close。非最后一个管理引用可在Open/Closing时Release；最后一个管理引用在未成功Close时Release返回Busy。核心在同一引用锁中原子检查计数并归还，Request/Subscription/lease等内部保活引用不计作可负责Close的管理引用，不能借它们丢弃最后管理者。Release不会隐式Close。成功Release仅归还一次Owned引用，最后所有内部/外部引用都归还才回收。typedOpen只交付typed引用也能通过其familyClose完成统一屏障。移除先进入Closing并形成Removed终态，成功屏障后允许Release。

多线程各自持有Owned引用；Retain只在已有有效引用保护下调用，不能与同一个最后引用Release竞争。API入口在核心handle table内取得短暂调用guard，不解引用用户vtable；protect模式是受控handle，flat模式opaque对象也不暴露lower函数表。Query/metadata/Retain/Release是有界非阻塞，dispatcher允许（未Close的Release可返回Busy）；Open/Close含等待只在普通线程，dispatcher/ISR返回InvalidContext。callback不得Close自己的Session等待自身drain。

### 4.1 命名空间目录快照与ls

/dev是可枚举的namespace目录。VFS普通目录/file节点和typed registry在一个namespace catalog拥有路径，typed Device只注册身份/接口一次，不伪造read/write/ioctl file_ops。alias是显式节点，指向同一device_id/generation；类型来自真实节点字段而不是路径文本。目录API仅返回metadata，不打开硬件。

```c
typedef struct os_namespace_enum os_namespace_enum;
typedef struct {
  os_abi_header abi;
  uint32_t maximum_entries;
  uint32_t reserved;
} os_namespace_enum_options;
typedef struct {
  os_abi_header abi;
  os_device_id device_id;
  uint64_t generation;
  os_epoch snapshot_epoch;
  uint32_t node_kind;
  uint16_t state;
  uint16_t family_domain;
  uint32_t interface_count;
  uint32_t reserved;
  char name[256];
  char path[256];
} os_namespace_entry;
os_result os_namespace_open_enum(const char *directory,
                    const os_namespace_enum_options *options,
                    os_namespace_enum **out);
os_result os_namespace_read_next(os_namespace_enum *cursor,
                    os_namespace_entry *out, uint32_t *out_has_entry);
os_result os_namespace_enum_get_interface(os_namespace_enum *cursor,
                    uint32_t index, os_device_interface_info *out);
os_result os_namespace_close_enum(os_namespace_enum *cursor);
os_result os_namespace_enum_release(os_namespace_enum *cursor);
```

options大小16/align4，abi0、maximum_entries8/u32、reserved12/u32；maximum_entries>0且≤产品snapshot容量。entry大小560/align8，abi0、id8、generation16、epoch24、kind32、state36/domain38、interface_count40、reserved44、name48、path304。kind DIRECTORY=1、FILE=2、TYPED_DEVICE=3、ALIAS=4，前缀OS_NAMESPACE_NODE_。非设备id/generation/state/domain/interface_count为0；name是直接子项basename，path为完整规范路径，两者UTF-8且NUL终止，未用尾字节为0。typed/alias state及接口是snapshot时间的事实，不承诺随后可Open。

OpenEnum对伪文件系统/typed目录在共同namespace锁下原子捕获直接子项、alias目标身份及各接口列表，按UTF-8字节升序排列；普通挂载目录按§9.5有界收集后冻结，不承诺底层文件系统单瞬间快照；不递归，传file/device为TypeMismatch，不存在NotFound。namespace变更和registry epoch同一catalog锁序发布，snapshot_epoch使用捕获时现役epoch；运行热插拔在该epoch中以id/generation表达变化，cursor快照本身不跟随变更。容量不足NoMemory/out=NULL，不截短列表。snapshot复制metadata到有界pool，绝不保留可悬空Device指针；热移除不阻止cursor读完旧快照。快照不占路径，之后普通Open可能打开新generation。需要打开快照中的确切实例时必须调用os_device_open_checked(path,entry.device_id,entry.generation,options,out)：两个expected值须非0，框架在与registry发布相同锁/gate内比较身份并pin该generation，再进入同一factory。路径已消失、alias重绑或id/generation不符均返回Removed/detail=GENERATION_STALE，out=NULL，绝不先Lookup再普通Open形成竞争窗口；此入口不改变24B Open options，也不产生第二套初始化流程。

ReadNext成功时has_entry为1并写完整out，末尾has_entry为0且out保持不变。参数/ABI失败不推进cursor、不改两个输出；调用者设置out.abi。GetInterface查询最近一次ReadNext成功返回entry的0-based列表，之前没有entry或index越界InvalidArgument；末尾返回0后清除最近entry。Close非阻塞关闭cursor；Release未Close为Busy，成功后释放snapshot。游标不可并行ReadNext/GetInterface，调用者串行化；普通线程可OpenEnum，dispatcher/ISR禁止有界snapshot分配。read/close/release不调用硬件。所有UTF-8最大路径255byte的限制同Lookup。

### 4.2 应用调用全流程

以下函数通过错误返回进行资源清理；frame/event结构和常量来自can.md，公共结果/deadline来自core01。应用callback本身仅消费事件，不能保留event指针。示例中caller callback/context必须保活到成功Close；Close未成功时所有对象交回调用者继续屏障，不能走Release路径。

```c
/* 调用者提供四个输出供失败时继续等待/关闭；不隐藏Timeout ownership。 */
os_result send_one(const os_can_frame *frame, os_can_callback events,
                  void *context, os_deadline deadline,
                  os_unknown **pending_object, os_can_session **pending_can,
                  os_request **pending_request, os_subscription **pending_subscription)
{
  os_unknown *object = NULL;
  os_can_session *can = NULL;
  os_subscription *subscription = NULL;
  os_request *request = NULL;
  os_device_open_options open = {{24, 1, 0}, deadline, OS_OPEN_SHARED, 0};
  os_submit_options submit = {{32, 1, 0}, deadline, OS_BUFFER_BORROW, 0, 0, 0};
  os_can_send_result terminal = {.completion = {.abi = {sizeof(terminal), 1, 0}}};
  os_result result = os_device_open("/dev/can0", &open, &object);
  *pending_object = NULL; *pending_can = NULL; *pending_request = NULL;
  *pending_subscription = NULL;
  if (result.code != OS_OK) return result;
  result = os_unknown_query_can(object, &can);
  if (result.code == OS_OK)
    result = os_can_subscribe(can, OS_CAN_EVENT_ALL, events, context, &subscription);
  if (result.code == OS_OK)
    result = os_can_submit(can, frame, &submit, NULL, NULL, &request);
  if (result.code == OS_OK) {
    os_request_result waited = {.completion = {.abi = {sizeof(waited), 1, 0}}};
    result = os_request_wait(request, deadline, &waited);
    if (result.code == OS_OK) {
      result = os_can_request_get_result(request, &terminal);
      if (result.code == OS_OK) result = terminal.completion.result;
    }
  }
  os_result closed = os_device_close(object, deadline);
  if (closed.code != OS_OK) {
    *pending_object = object; *pending_can = can; *pending_request = request;
    *pending_subscription = subscription;
    /* frame/context保持有效；由调用者重试Close及Release四个token。 */
    return closed;
  }
  if (request != NULL) os_request_release(request);
  if (subscription != NULL) os_subscription_release(subscription);
  if (can != NULL) os_can_release(can);
  os_unknown_release(object);
  return result;
}
```

示例的四个pending输出在调用前必须有效；失败Close时调用者保存它们，保活frame/context，继续Close，成功后依次Release Request、Subscription、typed view、Unknown。不支持通过抛弃pending输出退出；生产应用应将四个token放入其owned上下文。参数验证的通用规则同core01。

自带Shell内置ls通过本节namespace快照可列出GPIO、ADC等typed节点及alias；枚举不Open子设备、不启动外设，硬件仍只经typed API。普通file/socket/console的软件FD保留。目录FD与硬件FD不同：原生NuttX opendir/readdir可能使用目录FD读取metadata，并不因此给目录内GPIO/ADC分配设备FD。

本轮只冻结自带Shell→os_namespace_*的接入契约；原NSH的stat/opendir/readdir尚无读取typed catalog的接入契约，不宣称原NSH兼容、VFS inode共享或固定POSIX拒绝errno已经落定。此边界不允许另建一份可独立写入的设备目录：namespace catalog是唯一发布路径/alias权威，registry是唯一设备身份/寿命权威，底层文件目录条目仅作为其既有文件来源。实现索引可以派生，不成为第二权威；本轮不新增VFS桥接设计。

## 5. 配置权限与owner寿命

平台配置owner代表被授权的全局配置事务lease。Acquire先验证权限，再按FIFO在deadline内等待该lease；无权限PermissionDenied，到期Timeout。允许线程调用，不允许dispatcher/ISR阻塞Acquire，返回InvalidContext。Flat产品的权限来源是产品配置的调用者角色，protected产品来自受控进程权限；平台授权只有这一条服务，不在driver重建第二份权限图。

Platform switch Begin必须传有效owner；pending switch持有owner内部引用。Owner Release有pending switch时Busy，不销毁lease；terminal及相关drain后成功，后续新Acquire可进入。一个owner可顺序做多次switch，不能并发激活第二个pending事务。Load/查询不需要配置owner，因为不会改硬件。

family OS_OPEN_CONFIG_OWNER只申请该实例配置lease，不授予全平台重配权；OS_OPEN_SHARED按family语义申请共享Session。平台switch开始时阻止影响闭包中的新family open/configure，现存family配置者也必须按生命周期停止；不能在family锁内等待全局owner形成反向锁序。锁顺序为platform transaction gate → registry身份快照 → provider lease；dispatcher从不持这些锁调用应用。

## 6. 状态、失败与预算

初始化成功才Ready；Suspend/Remove/重配先拒绝新Open/operation再停止。dynamic remove立即查询为Removed，但旧对象/backing到全部Session/Request/lease归还才回收。初始化失败保存Failed/原因；可查询但不能Open。恢复成功重新Ready需要新的实际能力报告，不靠状态赋值替代硬件事实。

CORE namespace detail范围0x0100..0x01FF：PATH_FORMAT=0x0101，ALIAS_COLLISION=0x0102，GENERATION_STALE=0x0103，ALIAS_BUFFER_TOO_SMALL=0x0104，OWNER_NOT_AUTHORIZED=0x0105，OWNER_TRANSACTION_PENDING=0x0106，SESSION_CLOSED=0x0107。公共code仍由core01定义；没有附加原因用detail0。

静态identity/alias/interface表在ROM，运行态按实际启用Device数量分配；动态registry容量、Session上限、subscription容量显式配置。查找可用生成索引，open后不每次重查字符串。容量满返回NoMemory，不能挤掉活generation或未归还对象。诊断输出id/generation/descriptor/epoch与state以关联实际请求。

## 7. 内部epoch准备与单点发布

平台switch协调器调用以下内核接口；它们不是应用可绕过switch的公开apply API。snapshot与report类型分别引用platform02/01唯一owner：

```c
typedef struct os_registry_epoch_transition os_registry_epoch_transition;
typedef struct {
  os_device_id device_id;
  uint16_t state;
  uint16_t reserved;
  os_result reason;
} os_registry_publish_state;
typedef struct {
  os_abi_header abi;
  os_epoch effective_epoch;
  uint32_t affected_count;
  uint32_t reserved;
} os_registry_publication_result;

os_result os_registry_epoch_prepare(os_platform_config_owner *owner,
                                    const os_platform_snapshot *candidate,
                                    os_epoch expected_source,
                                    os_registry_epoch_transition **out);
os_result os_registry_epoch_publish(os_registry_epoch_transition *transition,
                                    const os_platform_report *actual_report,
                                    const os_registry_publish_state *states,
                                    uint32_t count,
                                    os_registry_publication_result *out);
os_result os_registry_epoch_restore(os_registry_epoch_transition *transition,
                                    const os_platform_report *actual_report,
                                    const os_registry_publish_state *states,
                                    uint32_t count,
                                    os_registry_publication_result *out);
os_result os_registry_epoch_finish(os_registry_epoch_transition *transition);
```

Prepare验证owner、现役expected_source和候选，保留旧/新snapshot及report引用，按canonical依赖图计算影响闭包并关闭该闭包的新Open/Submit/configure gate；没有硬件副作用。等待不属于本方法，已有epoch transaction返回Busy。输出token由协调器保留到Finish；不能Release候选使token引用悬空。

Publish只在相关Request、callback、应用lease及服务freeze均已安全、且actual_report验证完成时允许；核对states恰好覆盖影响实例，Ready必须有真实能力/资源证明，Failed/Unavailable不得伪装Ready。内部先按§9.3预建同代独占frame，在同一个短publication gate**只交换一次active frame指针**，registry对象表、资源图、report和epoch由reader从该frame一同捕获，旧plan epoch随后不可提交。每个实际发布分配新非0 epoch，包括部分恢复失败的实际状态发布；BSP/DT不能自写epoch。

Restore用于确认原硬件/服务恢复后的旧topology和实际report发布；恢复为新的epoch快照而非倒退重用旧epoch。原实例身份可恢复，但已关闭Session不会复活；generation按身份与接口变化规则管理。若无法完整恢复，协调器选择对应实际topology进行Publish并把受影响实例标Failed，不能调用Restore伪称回到旧状态。

Publish/Restore完成后gate仍关闭，协调器须完成service commit/restore与实际启动验收，再Finish打开仅Ready且服务允许的gate并释放transition引用；失败实例gate继续关闭。Finish前token/graph/report不回收。未发布且无硬件修改时Finish也只在旧状态安全确认后撤候选、打开原Ready gate；有未结算硬件或callback时Busy。public facade仅平台协调器调用，family/backend不能私自发布memory report或改registry状态。

## 8. 实施落点与验收

拟定公开header：`include/nuttx/typed/device.h`、`include/nuttx/typed/device_query.h`及目录快照/枚举的`include/nuttx/typed/namespace.h`；内核动态reservation、descriptor绑定和epoch准备/发布声明在`drivers/typed/core/registry_epoch.h`，单frame私有协调合同在同目录`publication_internal.h`，均不进入应用公开头；registry事件公开Subscribe及event/callback类型仍由device.h拥有。实现：`drivers/typed/core/device_registry.c`、`registry_epoch.c`、`device_session.c`、`namespace_enum.c`与`config_owner.c`；generated registry输入由platform02拥有，family Open用统一内核binding routine。接口表仅compiled backend可注册，不运行加载代码。

验收：27项family literal与Interface/role/domain交叉验证；64bit device与32bit生成descriptor不截断，静态/动态分区拒冲突，退休活引用未归还不可复用，staged注册核对完整epoch/binding/role，动态publish只有既有epoch发布器；通用Open→typed Query→专业操作→通用Close→各引用Release；Query不重复初始化；多interface同Session Close全部停止；纯Query引用不阻Close；dispatcher拒阻塞Close；Open前安装默认RX profile；typed便利Open与统一factory同路；ls枚举alias/interface/完整path，热移除后cursor安全，snapshot满不截短；示例Close超时保留全部四token/frame/context；alias同Device不重复init；普通file路径typed Open拒绝但VFS正常；错误family/version失败out=NULL；旧generation不绑新实例；配置owner权限/timeout/BUSY和串行化；shared family配置不被后Open重置；remove保留旧backing；registry overflow可查询恢复；callback外无锁、Close后不访问context；图/report/epoch同点发布；恢复用新epoch不复活Session；service未确认前gate不开放；静态/动态容量和ROM/RAM满足产品预算。











## 9. registry、factory与目录的实施细化

### 9.1 内部记录、索引与锁

本节记录均为拟实施私有C结构，放`drivers/typed/core/registry_epoch.h`、`publication_internal.h`及`device_session.c`的私有头，不是wire/SDK布局。`DeviceRecord`持有device_id、generation、descriptor_id、epoch、state、冻结interface表、backend binding ref、配置owner引用、session链和gate状态；`SessionKernelRecord`持有session_id、DeviceRecord引用、管理引用数、内部保活引用数、Open/Closing/Closed及core05关闭计数。`ViewRecord`只含Session引用、interface catalog索引和本view Owned计数；不复制设备配置或HAL context。`NamespaceCursor`含closed、next_index、last_index/无当前项标记、entry_count及独占snapshot槽。descriptor_map key严格是(descriptor_id,epoch)，另设(device_id,generation)排序索引；path索引按规范UTF-8字节排序，alias条目直接保存目标身份。索引是同一record的派生访问路径，不另持可修改配置。

`B1-CATALOG`多接口模板为**已编入事实**，不是某产品revision的descriptor白名单。`drivers/typed/core/internal.h`私有ROM `os_compiled_interface_entry`逐行含`os_interface_id interface_id`(16B)、`uint16_t interface_major/interface_minor`、`os_family_id family_id`(u32)、`uint32_t binding_id/binding_role`、`uint32_t profile_binding_id/profile_role/profile_namespace_binding_id/profile_record_id`（显式NONE profile时四项全0）、`os_module_id adapter_module_id`(u32)、`uint32_t adapter_binding_id`。ROM `os_compiled_interface_template_index`字段为`os_module_id module_id;uint32_t primary_binding_id;os_family_id primary_family_id;uint32_t primary_role;uint32_t first;uint32_t count`；按完整`(module_id,primary_binding_id,primary_family_id,primary_role)`唯一排序，binding catalog将每个primary binding精确映唯一owner module_id。`first+count` checked不越永久ROM行表，模板切片按16B InterfaceID排序、不重复且profile/adapter精确版本兼容。内部SPI controller `(11,65538,2,1)` 模板count=0，first仍是合法位置且静态index行存在、不占entry；其backend/parent身份不因零接口消失。GenericOpen可得仅公共管理BasicUnknown，QuerySPI/typed SPI Open为TypeMismatch。SPI target `(11,0x10000201,2,1)` 必需非空SPI接口，profile `(65538,1,0,1292)`、adapter `(11,0x10000201)`，详见[SPI §9.0](../drivers/spi.md)。adapter module+binding tuple由静态链接直接引用的typed adapter证明，候选配置不能提供函数指针或改变接口literal。Host `DeviceCapabilities.Interfaces`取同源模板，定义在[Host §3](../tooling/01-host-platform-config-compiler.md)。P6初代可生成`os_compiled_descriptor_interfaces{os_descriptor_id descriptor_id;uint32_t first;uint32_t count;}`作**初代对拍镜像**；后续候选新静态descriptor不得因不在此ROM镜像而拒绝。

这些接口模板的core机器源是唯一`abi.schema.json.compiledInterfaceTemplates`：每行符号引用已有InterfaceID、module、binding selector、family、role和profile SourceKey/root或NONE，SchemaReader核完整tuple与版本；本轮包含SPI controller count0、SPI target SPI1.0及N1 UART1.0。既有Generator从同一已解析schema产按完整key排序的`generated/typed/core_interface_templates.json`，它是受`--check/--source-check`管理的机器中间产物，不参与目标链接。中立ModuleSdk producer只合并此core manifest与已pin选中包的接口行（本轮W25 MTD P:1），产唯一目标ROM entry/index；不得在Python、W25包或fixture重写SPI/UART literal、profile或module ID。Host `PlatformConfigSdk/PackageFactsReader.BuildTarget`消费相同已解析core模板及同代选中包行来填`DeviceCapabilities.Interfaces`，支持controller零接口而仍保留其配置default；`platform-config/BindingCatalogEmitter.EmitInstances`生成使用下述snapshot slice getter的登记胶水，不再输出每descriptor可独立填写的interface/major/minor三数组。`CoreBindingTemplates.FromSchema`仍只处理core资源/source binding投影，不是接口模板来源。此处限定同源SPI/UART/W25事实及本C片消费，生产Host Add/P0–P9仍另证。

每次候选静态`Load/Prepare`由自身identityMap、启用的88B`os_platform_device`完整deviceId/descriptor/family/binding/parent/defaults、compiled wire role与ROM完整key派生snapshot-owned私有`os_epoch_descriptor_interfaces{os_descriptor_id descriptor_id;uint32_t first;uint32_t count;}`和`os_epoch_interface_entry{uint32_t template_index;uint32_t profile_default_index;}`；NONE profile的default index为UINT32_MAX，索引0合法。每entry从**该候选**`(device_id,profile_binding_id,profile_role)`解析唯一default，核SourceKey/版本/owner validator及parent/adapter tuple，entry.template_index引用ROM模板，interface切片按literal排序。descriptor唯一、first/count乘加checked、不重叠；`staticIndexCount=#启用静态device`，`staticEntryCount=Σ对应template.count`，两数组及owned元数据计入每份`Platform.SnapshotBytes`，再由`Platform.SnapshotCount`计总峰值，不重复加；超过`Core.StaticDevices`、每份SnapshotBytes或compiled接口容量发布前拒绝。上述只生成候选自身epoch slice，不用初代ROM descriptor镜像判合法性，也不增加canonical device role/interface字段。

具体build在`config_load.c:os_typed_config_load_bounded_image`的全部default materialize/validator/typed_store及inline校验完成之后、`snapshot_seal`之前唯一执行；DTB末尾也走此同一Load。未发布candidate的私有build-view扫描已经核边界的device/default span及同index填好的`typed_slots`，查唯一`(device_id,profile binding,role,SourceKey)`，核view在本snapshot arena、ABI/版本及同一selected catalog validator；不能调用现有只允许sealed的`os_typed_config_snapshot_default_find/typed_get`，也不能让普通getter读半物化candidate。build-ready后才seal；私有`os_typed_config_snapshot_interfaces_get`只从已seal、仍pin的snapshot返回只读借用entry/ROM。每候选/revision重新checked计算`N=#enabled static devices`（family0/provider metadata保留原resource-provider校验并占count0 index）及`E=Σtyped template.count`；N受既有`OS_CFG_CORE_STATIC_DEVICES`限，E受ROM `first/count`边界、checked乘加及现有`OS_CFG_PLATFORM_SNAPSHOT_BYTES-image.length`的`carve_snapshot`限制。两个数组按目标size/align在arena前占位并计入`Platform.SnapshotBytes`与`SnapshotCount`峰值；**不新增`OS_CFG_CORE_STATIC_INTERFACE_ENTRIES`宏或第二容量权威**。缺profile、错parent/adapter/codec、ROM乱序/重行或容量不足均在发布前拒且CURRENT不变。

loader在`os_typed_registry_registration_begin(epoch)`后、backend注册前，从本epoch slice构造每静态descriptor唯一一次的`os_typed_registry_register_static(instance,snapshot)`；私有`os_typed_registry_instance`把原三条并行`interfaces/majors/minors`数组改为`const os_epoch_interface_entry *interfaces;const os_compiled_interface_entry *template_rows;uint32_t interface_count`，其中interfaces指本epoch first起点，template_rows指永久ROM表。内部`os_typed_backend`增`os_module_id adapter_module_id`，其注册须核descriptor/epoch/family/binding/role/module与本slice及primary device吻合。registry `(descriptor,epoch)` map持该snapshot的Owned引用和冻结slice；旧epoch Session/Request/Query view/plan引用未drain前继续保留旧index、entry、defaults与snapshot，不让新候选覆盖。`os_device_get_info.interface_count`、`os_device_get_interface`、GenericOpen发布前全部必需默认profile/连接/transport验证与Session状态安装、QueryInterface/typed Query、namespace enum和`os_interface_ref_get_info`均从这一map→epoch entry→ROM template读，不保第二可变接口数组；多interface共享一个Session和Close。缺一接口default/adapter、错literal或版本均在发布前失败，不把一个接口能Query当全闭合。

Core在现有注册窗口由descriptor的snapshot slice→选中ROM及唯一binding owner推导`adapter_module_id`，核直接链接adapter的tuple，不要求所有family的`backend_register`增加module参数。SPI target虽经controller backend转发，仍以target template的adapter tuple和真实controller-parent关系核，不能拿controller binding充当target行。原core_uart、spi_w25及新MTD fixture均迁移到同一私有instance shape；动态metadata拷贝保留其原来源snapshot与有界dynamic entry，不借新静态candidate的指针。

动态Reserve复用同一ROM完整key和profile/parent校验，但从**独立有界registry dynamic interface pool**分配自己的index/entry，不查/修改静态候选表，不能以dynamic Reserve替产品revision新增静态节点。其index≤`Core.DynamicDevices`，entry≤`Core.DynamicDevices*max(selected dynamic template.count)`（checked），固定shape pool row和同时存活峰值纳入Host P5；超量NoMemory。动态map同样持本epoch来源snapshot/slice到drain。验收：revision1已编入SPI/W25/Nor模板，revision2同binding新增合法StableName/静态descriptor，Load/Prepare派生新增slice且Info/Open/两次typed Query同序同版本、同Session仅一次初始化；回滚revision1为新epoch并恢复对应切片，旧revision2 Session仍指旧map/generation，不复活或绑新实例；错parent/profile、缺模板或超SnapshotBytes拒绝且CURRENT不变。

静态identity/path索引由Host生成排序数组，接口索引按上段对每候选epoch派生；动态条目用产品容量内排序数组插入/删除，二分查找，发布时更新。预计最大元素数由profile限制，热路径通过已pin的record直接进入，不反复字符串查找。不引入哈希冲突策略或运行无界容器。每个counter增量先检查容量/溢出，失败NoMemory且不回绕；Session ID按boot内单调非0计数生成，耗尽停止接纳新Session。

锁次序固定：platform transaction gate → namespace锁（复用现有inode rw锁）→ **publication短spin gate**。取得同一frame及组件owned引用并释放publication gate后，才可取得registry/graph mutex、Session短锁或provider lease锁；这些锁内不得反取publication gate。无需namespace的reader可直接取得publication gate。namespace锁就是inode rw锁，已有持锁的inode reserve/remove直接检查typed占名/临时reservation，不重复加锁；ISR不取得inode或registry mutex。所有backend、service hook、应用callback、等待、排序及大表复制在短状态临界区外进行。factory先pin同一frame的map/snapshot/generation并登记blocker，再在锁外初始化，回锁复核generation/gate；不能只读一次epoch后无blocker启动硬件。

普通GenericOpen的flags=0不直接传给要求SHARED的专业Open：CAN/SPI/I2C/ADC/Sensors等按各专业owner recipe翻译为合法SHARED，CONFIG_OWNER须原配置lease，不隐式提升；SD raw-host只能显式CONFIG_OWNER。每个接口逐行选唯一profile或显式NONE；NONE不免除资源/parent/recipe/容量校验。首次physical配置只由既有初始化/配置事务安装，后续Session仅装自己的会话状态，Query不得再configure。完整逐family recipe唯一见各driver“默认profile与GenericOpen初始化”节，分类见[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)。

### 9.2 普通Open及checked Open的逐步事务

factory保存`reserved → initializing → published/rollback`的内部阶段，不把未发布对象交应用。先验证path/options/out并预留Session/view槽；在namespace/registry锁内查node kind，alias解析一次，checked版本同时比对expected id/generation，pin该Device与配置snapshot，检查Ready/gate及owner/share；注册pending factory使Close/remove/switch能观察正在打开的操作。backend Open失败后若硬件、DMA或producer尚未证实静止，或相关资源尚未安全归还，factory保留未发布的Session、同代绑定及必要资源引用，在现有Core执行器内有界清理；应用out始终为NULL，只有安全归还完成才释放预留，同实例后续Open在清理期间返回Busy。

锁外调用compiled family adapter验证/安装完整默认profile；设备已初始化时只建立本Session状态，不能对每次alias Open再reset硬件。第一个物理启动由Device初始化状态和单一初始化worker串行，后来Open在其deadline内等结果。回锁复核同一generation仍Ready且gate允许，原子把Session入Device链、分配管理引用并交付Unknown（family便利Open交付typed view）。这一发布是Open成功线性化点；若启动期间进入Closing/重配，撤本Session、停止本次新建资源并等待安全回滚，再返回Unavailable。初始化错误保存Device真实Failed/原因；不能撤掉其它Session的共享资源。

Query取得调用guard，在同一Session短锁内检查Open，按literal接口ID查compiled表，核对版本及binding/role，预留一个view并增加管理计数后发布。没有资源NoMemory；状态/版本失败零增量。Retain同锁增加已有view及Session管理计数；Release同锁先判断“本次是否最后管理引用且未Closed”，是则Busy且不减数，否则减一次。最后的内部保活引用只在core05完成后回收控制块；Closed metadata取冻结副本，不访问已拆backend。

### 9.3 快照算法、容量与epoch事务

伪树/typed目录的OpenEnum先取得一个cursor及其整块容量（entry数组与每项interface列表），再持namespace读锁/registry mutex复制直接子项及alias目标快照；复制总量超maximum_entries或interface总容量即全部归还并NoMemory。普通文件与typed相同path在注册时拒绝，不能用排序时去重掩盖冲突。释放来源锁后排序独占snapshot，设置next=0/last=无，再交cursor。捕获期间没有硬件Open，也不借用Device指针；cursor无须阻止设备退休。ReadNext先验证两个输出，复制当前项后同时推进next及last；到尾清last、has_entry=0，out不动。Close标closed并使ReadNext/GetInterface返回Unavailable，但保留snapshot直至Release；重复Close成功。Release未Close Busy，成功归还整块。

core02是启动、switch、restore的**唯一**u64 epoch分配与publication owner。一个已发布frame持有同一epoch的immutable registry/descriptor/path/state map、snapshot view、actual report、graph topology及allocator eligibility view；它们在同一次publication gate捕获。每次stage独占新的frame/report/map/path/state/graph/snapshot-view全部带epoch头和数组，初始epoch0；旧frame/ReportAcquire/Session/plan持有的epoch永不原地改变。仅无epoch的immutable canonical payload及稳定`(kind,id)` provider实体/lease故障账可由新旧frame分别持引用共享。若snapshot对象兼有payload与epoch，拆成共享payload与每代独占view；不得把旧snapshot的epoch改写。普通reader在publication gate内一次pin所需frame/组件再解锁；跨两个独立API取得report及map时须比较epoch并拒绝或重试，不能宣称跨调用自动同代。raw `os_platform_report_acquire`也从该frame pin report，不许另读报告active指针。

私有C合同唯一落`drivers/typed/core/publication_internal.h`，由`registry_epoch.c`实现；公共头及canonical V1不增加方法或字段：

```c
typedef struct os_typed_publication_frame os_typed_publication_frame;
typedef struct os_typed_publication_stage os_typed_publication_stage;
os_result os_typed_publication_prepare(os_registry_epoch_transition *transition,
    const os_platform_snapshot *snapshot, os_platform_report *actual_candidate,
    const os_registry_publish_state *states, uint32_t state_count,
    uint32_t stage_kind, os_typed_publication_stage **out);
os_result os_typed_publication_seal_irreversible(os_typed_publication_stage *stage);
os_result os_typed_publication_attach_actual(os_typed_publication_stage *stage,
    os_platform_report *actual_candidate);
os_result os_typed_publication_commit(os_typed_publication_stage *stage,
    os_registry_publication_result *out);
os_result os_typed_publication_acquire(os_typed_publication_frame **out);
os_epoch os_typed_publication_epoch(const os_typed_publication_frame *frame);
const os_platform_report *os_typed_publication_report(
    const os_typed_publication_frame *frame);
const os_platform_snapshot *os_typed_publication_snapshot(
    const os_typed_publication_frame *frame);
os_result os_typed_publication_release(os_typed_publication_frame *frame);
```

`stage_kind`仅私有BOOT_ONLY/BOOT_READY/BOOT_DEVICE_STATE_UPDATE/SWITCH/RESTORE/DYNAMIC_ADD/DYNAMIC_REMOVE/DYNAMIC_ADD_RECOVERY（仅§9.3.2失败ADD的host实际状态收尾）；boot在唯一transition槽使用source=0特例，switch/restore必须匹配当前非零source。Prepare保留旧/候选snapshot、受影响集合与门禁原状态，在关gate前预留frame/report/map/path/graph与所有ref/retired容量，校验完整states、Ready/backend/实际report、影响闭包停止、服务/Request/callback/lease屏障及资源图；stage build不能改active。失败未改硬件时旧frame/epoch/门禁不变；关gate后失败保留token并由coordinator恢复。`BOOT_ONLY`及`BOOT_READY`各可由其私有阶段以`actual_candidate=NULL`先在**同一stage**预留独占frame/map/path/state/graph及空epoch0最终report槽，`attached=false`；空slot不可供reader/DMA planner、不能Commit或打开Session gate。BOOT_ONLY是可逆阶段：resource boot execute先消费这个stage的graph/祖先账，SAFE_INTERNAL临时actual report只供私有epoch0 critical，不附stage；CORE_CLOCKS完成并Observe后用原reserved slot重新normalize**最终BootOnly**实际报告、核真实祖先状态并attach，之后才可普通Commit，**不调用seal_irreversible**。BOOT_READY沿原不可逆seal→addregion→同slot重收真实allocator事实→attach→固定提交，失败依core06 fatal。SWITCH/RESTORE仍须传完整epoch0 report。 BOOT_READY的Prepare/final state校验表示平台memory/report/graph与早期服务Ready，**不要求全部enabled Device已初始化**：未启动行保持REGISTERED/INITIALIZING，实际已初始化成功且Observe的行才READY，真实失败才FAILED；每个READY行仍核同代backend/provider/实际观察。全局`gate_states_valid`核已提交平台frame/report/graph及各READY行，worker/早期ledger交接与service屏障完成才打开全局gate；每个Device的Open/Request/lease仍只在该行READY时准入，不能借全局gate让REGISTERED/INITIALIZING变可用。其后remaining Device实际init/Observe结论由同一publisher私有BOOT_DEVICE_STATE_UPDATE发布**新immutable frame/report/map/path/graph view与新epoch**，canonical payload可同代保留；不原地改active state，不另建registry/epoch。未影响live Session的新操作遵§9.3.1兼容active execution frame，旧Request/ISR marker继续持旧frame。

CLOCK前后可逆BOOT_ONLY失败的私有清理顺序固定：先逆序undo/保留resource boot group、祖先与fault，确认没有live staged boot group/fault才`publication_abort(stage,true)`丢未提交frame/空最终report槽/路径claim，最后唯一`boot_abort(transition,true)`只对source0、**尚未发布任何active frame**且真实零写或已restore+Observe的BootBegin token清transition/gate到未发布初态。它不调用`gate_open(0)`、不使应用Ready，也不用只能在BOOT_READY后成功的Finish清理。已发布BootOnly、硬件已写但状态未知、外RAM live或不可逆修改，不能普通abort：保留stage/fault/祖先走core06 retained/fatal。一个空最终slot和独立SAFE_INTERNAL临时slot由原`Platform.Reports>=PublicationFrames>=2`支付，不增新池；Commit前不分配可见epoch。

普通Commit先取inode写锁，逐条复核新增/变更device path和alias为**规范合法绝对路径、确实不存在且祖先类型兼容**；存在/祖先冲突拒绝，`inode_search`的`-ENOMEM/-ELOOP/-EINVAL`等非不存在错误原样失败，零发布。随后才取publication spin，复核source frame、gate、独占槽和`UINT64_MAX`边界，在仅stage私有的epoch头写next，**一次release-store active frame指针**；短spin内不得分配、遍历、调用backend/allocator/service或等待。旧frame退役后仍由report reader、binding、Session、Request、graph lease、service cookie等引用保活，最后引用与故障依赖归还才回收；槽满Busy/NoMemory，不覆盖。恢复先重新Observe/normalize实际报告，再以新epoch提交旧或安全的部分topology与真实Failed状态，不复活旧Session。Finish待core04 commit/restore与drain、core05安全屏障成功，仅打开实际Ready且服务允许的gate；Busy保留transition及引用。未发布且未改硬件的撤销不推进epoch。动态reserve/discard沿同一publisher，不建第二路径。

BootOnly→Ready的外RAM addregion前，唯一transition排他及allocator gate保持关闭；`seal_irreversible`先在inode写锁做上述可区分错误的最终路径检查，并建立同一规范/祖先规则的staged reservation以阻普通`inode_reserve`，再在publication gate预留next并seal source/slot。之后不可运行普通可失败准备；addregion明确零修改失败可撤stage保留BootOnly，部分/成功修改或无法证明零修改而report/commit失败，必须进入内部fatal，不可返回旧BootOnly可继续。添加成功后只确认本stage持续持有的reservation，不重新做可失败inode搜索；在已占报告槽attach真实allocator事实后执行no-fail固定指针commit。路径reservation到commit或fatal为止。此规则也适用于获准的其它不可逆heap extent变更；安全撤不回的运行变更可在preflight直接拒绝。

所有池由生成产品profile提供；除既有Core/Resources/Platform池，增加私有`Platform.PublicationFrames=F`和`Core.PublishedPaths=P`。`D=Core.StaticDevices+Core.DynamicDevices`，`N=Resources.Nodes`，`E=Resources.Edges`，每frame固定上界为目标ABI逐项对齐的`frame_header + D*(device_map+device_state) + P*path + N*graph_node_view + E*graph_edge_view + snapshot_view + stage字段/指针数组`，其真实stride由target layout catalog给出。`F*frame_stride`与report、snapshot、emergency区等现有池同时计入`InternalCriticalBytes`；ReportAcquire只增已有report slot引用，BindingRef/cursor/lease分别用原owner池。启用切换要求`F>=2`、`Platform.Reports>=F`、`SnapshotCount>=2`，且后者仍须容纳全部不同canonical payload及candidate。若有R个pinned retired frame，要再发布须`F>=R+2`；任何frame/report/snapshot或pin owner槽满即Busy/NoMemory，不能覆盖或临时借外RAM heap。boot BootOnly→Ready需两槽，随后若旧BootOnly引用尚在，两槽已满。生成器核每candidate paths≤P/device≤D/node≤N/edge≤E及全部目标stride峰值。启动先分配/验证pool、建静态索引并注册binding，再按core06两次提交BootOnly/Ready；失败按真实硬件阶段回收或fatal，不将部分addregion说成零变化。全局退出须drain外部引用，仍有引用Busy。

#### 9.3.1 SDMMC两子动态发布与跨epoch执行

私有`DYNAMIC_ADD/DYNAMIC_REMOVE`扩展的是**本节同一个**Prepare→stage/资源/服务/namespace gate→Commit→Finish publisher，不是另一个动态发布API或active指针。候选frame设备行来自本代canonical enabled静态行、source frame现役动态行及本组card/BLOCK两行的增减；不再硬要求frame.device_count等于canonical静态数。ADD两条未公开INITIALIZING身份、真实epoch0 normalized report、已注册的本次immutable card/BLOCK backend context、path/map/interface/graph槽都预留核完才一次release-store发布同epoch的card+BLOCK；report事实可相同但必须独占新slot，不改旧epoch。REMOVE先关两子新Open/Submit并令旧generation失效，真实停止command/data/DMA、terminal/lease/callback安全drain，并完成[core04 §7.6](04-runtime-compat-diagnostics.md)的PHYSICAL_LOSS服务隔离（PLANNED仍须持久化）后才同次frame去掉或标实际REMOVED；旧Session/Request/旧frame到最后引用才退。路径冲突/池满/adapter缺失或stale source拒绝零半组。card→BLOCK→host为**Device parent**，只在registry/affected-device/metadata图维护；resource graph只存真实`os_resource_key`和资源依赖，插拔无资源变化可复用同语义graph，不塞parent边。

每次插入card与BLOCK各有不可变media/backend context，不能从host当前卡可变字段重解释旧Session。动态node按已有有界池持每个staging/committed frame引用；frame真正retire时仅drop那一份ref，只有node已从现役移除、全部frame refs及Session/Request/binding/callback/DMA/context阻塞归零，才对该descriptor作**一次**`os_result backend.retire(context,descriptor,epoch)`。BLOCK wrapper成功本身调用void context retire并释放adapter，Core不得再调用第二次析构；Busy/错误保留最后retired frame/node及pending owner交原frame reaper重试。静态/permanent backend跨frame共享context也须区分每frame drop与最终destroy，不能一帧退就释放另一帧仍用context。未公开stage abort同样先安全停backend再按BLOCK→card discard；仍Busy就保留未公开记录，不强free。

每个未受影响且仍有live Session/Request/lease的设备，Prepare把**每个旧pinned epoch**的frozen row与候选active row比较完整DeviceId/generation/family/binding/interface、default/profile、依赖资源、选中transport/path及actual report可达/Ready；不兼容就纳入影响闭包quiesce，不能称unchanged。兼容时旧Session身份/原epoch/已接纳Request与ISR marker不改，新操作由同一registry/session admission私有`execution_acquire(session,&active_frame,&execution_epoch)`取得当前兼容active frame引用，按该frame policy/report/typed constraint为新Request与DMA/resource claim写**新epoch**；旧Request仍用旧frame结算。此私有能力不增加第二graph或公开Session字段，受影响card/BLOCK旧generation绝不借它复活。

SD host为插卡时可继续存在的控制器。Commit前验证并预留本次card/BLOCK与host当前transport/report/DMA/资源及新execution epoch的关联；active-frame交换后的短闭gate窗口只作**已准备且无失败**的media generation、context引用/epoch标量handoff，必须在gate_open与Ready media event之前。预检不能保证这个handoff则不提交Ready；新BLOCK forwarded请求用本次不可变card metadata和host当前execution frame，旧已接纳SD请求/producer保留其旧epoch/marker/report直到terminal，不能只改host单个epoch把旧工作重标。首次私有BOOT_ONLY state validator只把未启动enabled行标真实REGISTERED/INITIALIZING，已Observe内部祖先才READY；BOOT_READY按本节平台Ready规则仍可保留未启动行，后续私有状态更新只在实际init/Observe后将该行发布READY/FAILED。公共每Device Open/Request仍严格要求该行READY；动态扩展不放宽应用准入。

SPI在每笔新事务的target config、connection、transport、controller身份及resource预检期间pin上述当前兼容frame，并以其execution_epoch填写plan.report_epoch。Core私有Request admit接受可选expected_epoch；非零时，在自身execution acquire之后、任何Request接纳前核两代相同，改代则Removed、out=NULL且零callback/硬件动作；零值维持其它family既有调用语义。成功接纳的Request独立pin同代，已接纳旧Request仍依原代停止和结算；Prepared/Started及lower start由现有typed engine执行，不在Submit调用线程执行。此expected_epoch仅为内核协作参数，不进入公共Request或应用API。

### 9.3.2 SD未发布ADD恢复的私有publisher入口

精确声明仅属 `drivers/typed/core/publication_internal.h`，不安装到公共SDK、不加入API-INDEX公共导出表：

```c
typedef struct os_typed_sd_add_recovery_proof os_typed_sd_add_recovery_proof;
os_result os_typed_registry_private_stage_discard(
    os_epoch expected_source,
    const os_device_id *affected_card_block_ids,
    uint32_t affected_count,
    const os_typed_sd_add_recovery_proof *proof);
os_result os_typed_registry_private_add_recovery_publish(
    os_epoch expected_source,
    const os_typed_sd_add_recovery_proof *proof,
    os_platform_report *actual_candidate,
    os_registry_publication_result *out);
```

完整SD协议、opaque proof内容/寿命、普通Probe terminal/receiver-drain handoff和source-change分支唯一见[SDMMC D.4.1](../drivers/sdmmc.md)。stage_discard仅接受当前唯一未提交DYNAMIC_ADD、精确card/BLOCK顺序count=2及同source/host/generation/父链proof；SD_RESET_WITNESSED与MEDIA_PHYSICALLY_LOST分别要求本次卡响应恢复见证或真实loss证据，两者都需真正hardware/borrow/callback/registration静止。proof是受控记录view，不接受裸bool。类型/owner/身份不符零释放，尚未安全Busy；只撤本transition未发布stage/build及其引用并记完成位，不drop source/transition、不开放gate、不替调用者释放report或discard nodes。Busy原owner同完成位重试，不双析构。

仅在stage/caller-report及reverse BLOCK→card本地cleanup完成后，原Probe将proof/latch移至host内嵌独立metadata record，正常唯一FAIL terminal并可靠receiver drain；元数据随后不发旧硬件命令、不占active Request/control。无transition只清原host自己的source-bound latch，不造abort token。source相容且有原匹配transition才scoped abort；source不相容需真实发布时，add_recovery_publish原地将其purpose转私有DYNAMIC_ADD_RECOVERY，沿同一publisher Prepare/stage/Commit/Finish，不另建transition。原无transition时才准入一个真实host actual-state事务；初始pair从未发布则候选topology不含它们、不发其Removed事件。

该publish入口需local_cleanup_done/probe_terminal/receivers_drained，未Commit的actual_candidate为本次fresh epoch0 Observe且调用者保引用直到明确接管；失败不偷引用。实际不满足Ready的原host标Failed/Unavailable，受影响其它设备纳同一闭包和已预算屏障。Commit后只用stored transition/publication result续服务/Finish，actual_candidate必须NULL，不再Observe/分配/stage/Commit第二epoch。最终只清自己结构latch，loss/generation失效及旧FD/dirty事实保留。原Probe冻结首因永不改写或再次回调。已Commit ADD或REMOVE只能续原服务/Finish，再按普通published REMOVE处理，禁止stage_discard/abort已发布身份。

两个槽只覆盖source未变且无额外retired代的local rollback；原host Session保A而active=B时A仍由S独立合法保活，Request Release/metadata repin不能Close/detach/rebase S。按§9.3的F>=R+2、Reports>=F选择包络；R>=1且产品要求保S继续恢复才派生>=3，未配置则pending/Busy，不新增第三池。所有本record过时execution/report pins真正归还后才按全部真实owner账取得fresh slot；Session/reader/graph/service引用按各自合同释放。metadata pin只保context存储寿命，不是active-operation drain阻塞。

### 9.4 全入口覆盖表

表中省略前缀仅为排版：每个名字均以`os_`开头；27个typed helper逐个按§4清单由同一Query路径实现，不以wildcard导出未登记接口。

| 入口集合（本文件声明的全部入口） | 唯一路由/失败后状态 |
|---|---|
| device_lookup、device_get_info、device_get_interface、device_get_alias | registry metadata快照；id/generation联合匹配；ABI/索引失败不改out；alias长度查询按§3 |
| device_open、device_open_checked | §9.2同一factory；checked比较与pin同锁；失败out=NULL且回滚完毕 |
| unknown_query_interface；unknown_query_can/spi/i2c/uart/gpio/timer/pwm/adc/dac/sd_host/block/mtd/qspi/fmc/net/usb_host/usb_interface/usb_endpoint/usb_device/display/camera/audio/sensor/rtc/watchdog/entropy/crc | §9.2 Query；同Session，失败零view引用，typed包装只选compiled adapter |
| unknown_get_info、unknown_get_session_id；interface_ref_get_info、interface_ref_get_session_id | 调用guard保护冻结metadata，Closed仍可查，失败out不变 |
| unknown_retain、unknown_release；interface_ref_retain、interface_ref_release | §9.2管理计数；Retain拒Closing；最后未Closed Release Busy |
| device_close、interface_ref_close | core05同一Session屏障；Timeout保持Closing，成功不撤纯metadata引用 |
| namespace_open_enum/read_next/enum_get_interface/close_enum/enum_release | §9.3 cursor；GetInterface取last项，所有失败不推进游标 |
| registry_subscribe | core05订阅pool与registry有界事件源；event_mask校验，拒绝out=NULL；Close/Release用公共入口 |
| platform_config_owner_acquire/release | config_owner.c FIFO等待队列；普通线程，deadline取消等待节点；pending事务Release Busy，否则转交队首并唤醒 |
| registry_dynamic_reserve/discard | §2.2 staged map；无发布副作用；Discard有binding/request引用Busy |
| registry_descriptor_acquire/get_info/release | 完整联合key匹配并pin；GetInfo冻结copy；Release只减binding引用不停止硬件 |
| registry_epoch_prepare/publish/restore/finish | §9.3唯一事务；失败保持token、已发布事实和gate；Restore发布新epoch |

确定验收：checked Open与alias重绑交错，若pin先完成则仅旧generation成功（或随后安全拒绝），重绑先完成则Removed，永不返回新generation冒充旧实例；两个并行Query增加两个Owned引用但硬件init次数不变；最后Release与Close同锁排序，未Closed必Busy，Closed后可成功；cursor捕获后移除目标，旧cursor完整读完、下一cursor反映新状态；以N+1项请求N容量返回NoMemory且零条列表；Publish校验缺一affected state时epoch/path/report均不变；Open初始化阶段发生gate关闭，out保持NULL且无遗留producer；普通file仍由VFS打开且typed Open TypeMismatch。上述为实施验收输入/结果，不是本次执行记录。

### 9.5 既有inode和挂载目录的来源接入

源码核对：`nuttx/fs/driver/fs_registerdriver.c`在调用`inode_reserve`前已经`inode_lock`，`fs_unregisterdriver.c`在`inode_remove`前也已加锁；`fs/inode/fs_inode.c`实际以rw_semaphore实现`inode_lock/inode_rlock`及对应unlock。因此namespace共同锁直接复用此锁，不新增catalog mutex。`fs/inode/fs_typed_namespace.c`的claim检查及`fs_inodereserve.c/fs_inoderemove.c`在已有锁下使用**同一规范化路径/祖先冲突规则**，并让staged reservation阻普通VFS占名。当前claim实现把`inode_search`所有负值当空路径，必须修成仅确定的不存在可通过，`-ENOMEM/-ELOOP/-EINVAL`等原样拒绝；不能拿现有函数直接宣称本合同已实现。typed提交在同一namespace写锁下验证、再取publication spin交换frame，索引不可异步补写造成同名。inode仍是普通文件条目唯一来源，typed record仍是硬件身份唯一来源，无第二目录树。实施须逐调用者核对inode锁约定，出现registry→inode反序调用须拆为锁外准备、namespace→publication提交。

对于挂载文件系统目录，OpenEnum在namespace锁内定位并pin mount引用、复制选择来源所需metadata，然后释放namespace/registry锁，使用该FS既有opendir/readdir/closedir语义一次有界收集。不得持namespace/registry锁调用mount ops、等待存储、应用callback或排序。读取到结束后关闭内部目录流，排序并冻结到相同cursor pool；返回后ReadNext语义完全相同。底层枚举期间创建/删除按该FS原生规则可出现或不出现于本次列表，不宣称所有项在同一时刻存在，不无限重试追求原子；I/O错误/移除或容量不足使整个OpenEnum失败、out=NULL并清理目录流/引用，不交付部分成功列表。普通文件条目的id/generation/interface为0。snapshot_epoch记录开始收集时registry epoch，用于关联typed配置，不作为挂载FS内容版本。

这种接入让自带Shell的`ls /dev`及普通挂载目录`ls /files`均走统一namespace API；只有typed/伪树来源享有共同锁下原子快照，挂载内容享有返回后稳定的有界副本。挂载点本身是Directory。保持既有文件和socket FD、目录流内用FD的语义；该内部只读适配不接原NSH到typed catalog，不打开枚举得到的硬件Device，不增加硬件POSIX入口。实现落点均为proposed，当前源码只作为锁及VFS调用的证据。
