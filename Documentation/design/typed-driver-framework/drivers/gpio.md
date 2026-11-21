# GPIO：强类型电气线、边沿与配置权

Contract version：1.0。状态：产品设计候选，尚未批准实施。

公开头文件为 nuttx/typed/gpio.h。公共类型、结果、ABI头、Subscription屏障见 [公共契约](../core/01-c-api-contract.md)。本模块不使用设备FD，不改变普通文件或socket。

## Host具名endpoint到本专业的映射

公共Host签名及resource选择唯一归[Host §2/§4/§9.2](../tooling/01-host-platform-config-compiler.md)，本页只拥有专业输入/运行算法/能力与生命周期，不复制公共C#类型或root登记表。以下是全资源覆盖边界，不表示全部芯片/器件已支持；实际instance没有的资源不虚构：

Named Board pin/group Enable with only the actual owner-defined hardware/default root. Edge subscription options are explicit runtime arguments, not Host/GenericOpen defaults.

S/I plus actual C/P/domain; Board pin purpose/polarity, SoC pin/EXTI capabilities.

GPIO input/output/edge legality and shared-line route/priority consistency; app cannot select hidden chip pin or invent an unused edge default.

Board只编写实际PCB/部件/source/线路与允许profile，产品Enable只记录该专业的合法业务选项，enabled集合才展开并合并完整共享闭包。配置字段分immutable fact、Board/package选择、product/runtime专业选项；变更phase由原owner规定。已批准ROOT/NESTED/NONE/runtime-only分类仍以[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)及本页默认recipe为准，不因Host endpoint存在创造新root或假adapter。Load纯验证；activation按实际reset/power/clock/pins/IRQ/DMA顺序prepare/apply/Observe，IRQ仅backend准备好后unmask。运行/重配/stop仍遵本页及core的实际quiesce、失败保留与反序释放，不允许HAL_OK代替Ready。

## 默认profile与GenericOpen初始化

分类与canonical投影见[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)，本页拥有专业验证及初始化recipe。本接口 profile按该唯一分类投影，不从当前schema遗漏推断支持范围。

按1156首次安装电气配置；public Open本来就是common options，不构造edge options；flags0按生成输入共享政策，输出需owner/独占遵原owner规则；无默认边沿订阅。

安装配置与执行运行操作分开；Query不重复初始化。全部必需默认/连接/transport/资源和配额须发布前验证完毕，不能以全零options试开，或在缺容量时静默补值。

本owner的私有纯validator精确为 `os_result os_gpio_validate_default_config(const os_gpio_config *source, uint32_t source_bytes)`，版本1.0，验证ABI、字段、递归引用及专业静态限制，禁止调用Configure或启动硬件；native离散可实现性仍由既有prepare/describe核实际能力。source/view同名专业类型，私有default_index selector。

## 1. 责任与资源

对象是单条逻辑线，可来自SoC或I²C/SPI扩展器。pin provider拥有实际pad、mux、电气状态；GPIO session申请对应lease，不创建第二套pin所有者。输出线独占配置；输入可共享读取与边沿订阅，但所有session必须接受同一电气配置。扩展器依赖bus target，不承诺SoC GPIO的访问时延。

## 2. 固定类型

以下每个可扩展DTO以os_abi_header abi开头，整数为固定宽度，C enum仅作常量名称。opaque类型不公开定义。

    typedef struct os_gpio_session os_gpio_session;
    typedef struct {
      os_abi_header abi;
      uint32_t direction; /* INPUT=0, OUTPUT=1 */
      uint32_t drive;     /* PUSH_PULL=0, OPEN_DRAIN=1 */
      uint32_t pull;      /* NONE=0, UP=1, DOWN=2 */
      uint32_t active_low; /* 0/1, logical polarity */
      uint32_t initial_value; /* logical 0/1; output only */
      uint32_t slew; /* DEFAULT=0, SLOW=1, FAST=2 */
    } os_gpio_config;
    typedef struct {
      os_abi_header abi;
      uint32_t direction_mask; /* bit0 input, bit1 output */
      uint32_t drive_mask; /* bit0 push-pull, bit1 open-drain */
      uint32_t pull_mask; /* bits0..2 as above */
      uint32_t edge_mask; /* bit0 rising, bit1 falling */
      uint64_t minimum_debounce_ns;
      uint32_t timestamp_kind; /* NONE=0, IRQ_CAPTURE=1, HW=2 */
      uint32_t atomic_initial_value; /* 0/1 */
    } os_gpio_capabilities;
    typedef struct {
      os_abi_header abi;
      uint32_t edges; /* bit0 logical rising, bit1 logical falling */
      uint32_t reserved;
      uint64_t debounce_ns;
    } os_gpio_edge_options;
    typedef struct {
      os_abi_header abi;
      uint64_t sequence;
      uint64_t monotonic_ns;
      uint32_t value; /* logical 0/1 */
      uint32_t edge; /* rising=1, falling=2, overflow=3 */
      uint32_t timestamp_kind;
      uint32_t lost_count;
    } os_gpio_event;
    typedef void (*os_gpio_callback)(void *, const os_gpio_event *);

active_low仅翻转逻辑值和逻辑edge，硬件检测与pull仍是物理定义。输出初值必须在切换输出方向之前写入latch；不能保证无毛刺的硬件不得宣称atomic_initial_value。slew不支持返回Unsupported；input忽略不了非法drive/initial组合，必须配置为push-pull、initial_value=0。

## 3. 完整公开API

    os_result os_gpio_open_line(const char *path, const os_device_open_options *options,
                                os_gpio_session **out);
    os_result os_gpio_get_capabilities(os_gpio_session *, os_gpio_capabilities *out);
    os_result os_gpio_configure(os_gpio_session *, const os_gpio_config *);
    os_result os_gpio_set(os_gpio_session *, uint32_t value);
    os_result os_gpio_get(os_gpio_session *, uint32_t *out_value);
    os_result os_gpio_subscribe_edge(os_gpio_session *, const os_gpio_edge_options *,
                                    os_gpio_callback, void *context, os_subscription **out);
    os_result os_gpio_close(os_gpio_session *, os_deadline);
    os_result os_gpio_release(os_gpio_session *);

Open复用core02同一Session factory及公共os_device_open_options；默认配置在发布Session前一次验证/安装，后续共享Open不重置电气状态，与GenericOpen→typed Query完全一致。CONFIG_OWNER只在Open时申请唯一实例配置lease；Configure只检查owner，非owner即使传入相同配置也PermissionDenied，不隐式升级。flags=0使用生成共享政策且无owner；SHARED显式申请共享输入，硬件不支持时Unsupported。owner不带SHARED时独占Session；owner|SHARED只在同一输入配置下允许共享消费者；已有shared时独占owner或第二owner返回Busy。输出配置/Set需要owner且不允许共享输出，owner|SHARED后改为output须先关闭其它消费者并重新以独占owner打开，否则ConfigConflict。输入有其它消费者时改变电气配置ConfigConflict，不能改动其它Session正在使用的状态。Set仅output、value为0/1；Get读取实际pad逻辑状态，硬件只能读latch则能力不足返回Unsupported，不冒充pad值。外部扩展器同步Set/Get可阻塞bus，dispatcher禁止调用这两种同步方法；capability查询可用。

Subscribe要求input或硬件明确支持output监视，edges非零且仅bits0..1；debounce为0表示不消抖。硬件消抖或软件抑制策略在capability声明，软件消抖只能过滤已捕获事件，不能保证捕获窄脉冲。退订用公共os_subscription_close/release。

## 4. 状态、事件与错误

Ready→Configured→Closing→Closed；同线配置修改须先关闭全部edge订阅或返回Busy。无DMA计划。IRQ只捕获状态，应用回调在dispatcher；timestamp_kind=1是IRQ处理程序读取单调时钟的捕获点，含IRQ进入延迟；=2是硬件捕获边沿时刻，不能把dispatcher派发时刻称为实际边沿时刻。有限队列drop-new并累积lost_count；恢复后发overflow事件，计数饱和到UINT32_MAX，不绕回。

结果domain=GPIO，detail：1=PAD_READ_UNSUPPORTED、2=DEBOUNCE_UNSUPPORTED、3=MUX_CONFLICT、4=EDGE_LOST。资源失败用公共Busy/NoMemory；IRQ丢失是事件完整性状态，不能伪称每边沿必达。Close停止事件源、drain callback、归还line lease；关闭后pin进入DT sleep/default state，不强制输出低。Close超时保留context和session。

## 5. 设备树binding

family=gpio-line；必要字段controller-ref、line-index(uint32)、status、pinctrl-default-ref、pinctrl-sleep-ref；可选direction、drive、pull、active-low、initial-value、slew、debounce-ns。默认配置的唯一权威为该节点；实际supported mask来自backend能力，不由DT扩大。

line-index受provider范围限制；同一pad不得同时声明冲突mux。IRQ与wake引用同一资源图；支持wake是硬件能力及电源图共同成立，GPIO不单独改时钟/PM。运行重配包括共享pad/扩展器bus依赖闭包，停订阅后应用，再发布epoch。

## 6. 使用与验收

    os_gpio_session *line = NULL;
    os_device_open_options options = {
      .abi = { sizeof(os_device_open_options), 1, 0 },
      .deadline = deadline, .flags = OS_OPEN_CONFIG_OWNER, .reserved = 0
    };
    os_result operation = os_gpio_open_line("/dev/led0", &options, &line);
    os_result close_result = {0};
    os_result release_result = {0};
    uint32_t close_attempted = 0, release_attempted = 0;
    if (operation.code == OS_OK) {
      operation = os_gpio_configure(line, &board_led_config);
      if (operation.code == OS_OK) operation = os_gpio_set(line, 1);
      close_attempted = 1;
      close_result = os_gpio_close(line, deadline);
      if (close_result.code == OS_OK) {
        release_attempted = 1;
        release_result = os_gpio_release(line);
        if (release_result.code == OS_OK) line = NULL;
      }
    }

board_led_config和deadline由调用方完整初始化。调用方保留operation、两个attempted标志、相应cleanup结果及line：未attempt的零初始化结果不作为已执行成功。操作失败永不被cleanup成功覆盖；操作成功但Close/Release失败时向上报告对应cleanup失败。Close失败不Release，line/context仍有效，可在有效期限重试Close；Release失败同样保留line重试Release。函数若在此退出必须把剩余line及结果交给调用者继续处理，不能丢失唯一引用或用同一个r覆盖原错误。

验收：GenericOpen(flags=0)/SHARED→Query后Configure拒绝；两种Open使用同owner/sharing策略和默认安装时点；第二owner Busy；Configure/Set失败且清理成功保留原失败，Close失败不Release且可重试，Release失败保留句柄；active-low读写/edge一致；初值切换无毛刺能力符合测量；共享input配置冲突；扩展器bus失败传递；退订/Close成功后零回调；溢出有计数；mux重配阻止旧epoch操作。预算逐产品给出line session数、订阅数、edge队列深度与最坏dispatcher延迟；本文不宣称已经测得。

## 7. 实施落点与typed backend接口

公开include/nuttx/typed/gpio.h；后端include/nuttx/typed/backend/gpio.h；公共策略drivers/typed/gpio/；arch与board目录只放SoC/HAL薄适配和资源报告。以下所有context仅厂商实例私有状态；具体操作参数仍typed，不存在通用void* Execute包。

    typedef struct {
      os_abi_header abi;
      os_result (*get_capabilities)(void *, os_gpio_capabilities *);
      os_result (*configure)(void *, const os_gpio_config *);
      os_result (*set)(void *, uint32_t logical_value);
      os_result (*get)(void *, uint32_t *logical_value);
      os_result (*enable_edges)(void *, const os_gpio_edge_options *);
      os_result (*quiesce)(void *, os_deadline);
    } os_gpio_backend_ops;
    os_result os_gpio_backend_register(os_descriptor_id, const os_gpio_backend_ops *, void *);
    os_result os_gpio_backend_report_edge(os_descriptor_id, uint32_t value,
                                         uint32_t edge, uint64_t capture_ns, uint32_t timestamp_kind);

Register在启动依赖满足前一次注册，descriptor ID来自唯一PlatformDescription schema；ops保存在ROM、context为静态或受控heap，保持到设备注销屏障。必需方法必须非null，未支持可选能力仍提供返回Unsupported的函数，不空指针成功。输入plan/config指针只在调用或已接纳硬件借用期限内有效，由framework持有；厂商不保存应用裸指针。

backend完成/事件上报可以从ISR调用，但仅入有界内部队列/更新完成状态，不直接运行应用callback；quiesce/stop类成功必须表示硬件和相关IRQ已不再访问借用。硬件迟到报告按request/slot关联及设备generation仲裁，不改变已固定终态。与DMA有关的plan地址/epoch由framework准备并持有资源lease，backend不复制、不clean/invalidate、不自行选择pool；没有DMA的数据操作不虚构DMA plan。


### 能力冻结和公共状态对齐

专业domain唯一使用OS_DOMAIN_GPIO；本页detail名称属于该domain内稳定常量，公共code/flags不重新定义。无Request型操作；Subscription归公共屏障。 公共Release/Close失败保留对象，失败Open/Submit不交付handle；GetResult在Pending时out不变，成功只表示得到终态，专业失败见completion.result。

必需Open/Configure/Set/Get/Close/Release与capability；input-only/output-only设备分别对不适用Set/Get返回Unsupported。SubscribeEdge是可选能力。 基础方法也必须校验当前器件类型，例如单channel DAC只支持Set，multi-channel支持SetGroup；无对应硬件能力时返回Unsupported，不能以C函数存在冒称能力支持。DTO的reserved均为0，output只有成功或本页明确partial字段才可读取；ops表abi采用公共版本规范。


## 8. 可直接实施的 GPIO 调度规格

现存集成：`drivers/ioexpander/gpio.c`、`gpio_lower_half.c`与`include/nuttx/ioexpander/gpio.h`承载字符GPIO；typed入口不经其FD/ioctl。拟议`drivers/typed/gpio/gpio.c`负责下表全部公共方法，`gpio_internal.h`保存line记录；两个typed头见第7节。构建挂接共用`drivers/typed/Kconfig`、`CMakeLists.txt`与Make入口，不能同时把同一pad交给两个独立upper half。

line记录保存config副本、epoch、direction、owner引用、共享Session计数、edge enable联合mask；subscription记录保存options、最后通过debounce的capture时刻、sequence、lost_count及core订阅引用。edge队列深度取生成queue budget，订阅各有过滤状态，无全局last-edge。配置失败保留旧config；backend configure必须在写前验证全部参数，硬件异常不能恢复时将实例故障并拒绝Set，不发布新epoch。

| 全部入口 / backend op | 确定执行路径 |
|---|---|
| os_gpio_open_line / os_gpio_backend_register | factory安装一次默认profile；register验证ops与真实pad provider；发布前读取能力 |
| os_gpio_get_capabilities / get_capabilities | 冻结副本查询 |
| os_gpio_configure / configure | owner→无订阅→共享电气冲突检查→预约→初值latch先于direction→成功替换config |
| os_gpio_set / set | owner、独占output、0/1→预约写；backend仅一次logical到physical极性变换 |
| os_gpio_get / get | 预约读实际pad→backend返回logical；读失败out不变 |
| os_gpio_subscribe_edge / enable_edges | 验证input/监视能力→预留订阅与队列→计算所有订阅edge并集→使能成功才发布订阅 |
| os_gpio_backend_report_edge | IRQ复制event到预留队列；满则drop-new、饱和lost_count；worker逐订阅过滤和派发 |
| os_gpio_close / quiesce | 停本session订阅；最后订阅重算/关闭edge源，最后line使用者quiesce并归还pad |
| os_gpio_release | core释放Closed引用，不再次写pad |

伪码：`report→验证实例generation→复制capture→入队；worker: for each subscription, logical edge匹配 && (debounce=0 || capture-last>=debounce) 才计sequence并排派发；有lost先排overflow再排新edge`。backend report参数已经是logical值/edge，framework不再翻转。enable_edges的edges=0为内部关闭源命令（公开Subscribe仍不允许0）；退订以core屏障清除该订阅，重新使能剩余并集失败则所有剩余订阅进入故障诊断并停止源。设备级quiesce不能用于关闭一个共享Session而停止其它Session读写。

验收预期：两个input订阅不同debounce互不抑制；active_low只翻转一次；订阅池满不改变IRQ mask；configure与close竞态只有接纳的一方可访问backend；共享消费者Close不把其余订阅静音；末个close失败保留pad，成功后无callback。

### 实施共用入口的引用与本页记录约束

Open/Release、注册及generation校验调用[namespace factory](../core/02-device-namespace.md)；控制调用调用[control guard与终态仲裁](../core/05-request-event-lifecycle.md)，资源预留与归还调用[provider](../core/07-platform-resource-providers.md)。本页算法中的“接纳”指这些入口全部成功后的一次提交点，不另造owner、active-control计数或Request池。capabilities从注册时验证的冻结副本复制；读取实时硬件必须持control guard。Configure和所有修改入口仅检查现有owner，不隐式获取配置权。

family内部只有设备操作mutex与短IRQ状态锁；按core gate取得对象/配置引用后释放registry锁，再在设备mutex内预约操作并释放mutex，才调用provider/backend。IRQ只持IRQ锁更新预留记录；worker按设备mutex→IRQ锁取快照，释放两锁后做backend、资源归还和用户通知。不得持IRQ锁睡眠，不得持任何family锁执行callback，不得持设备mutex反向进入registry或跨设备provider。预约状态阻止竞争者穿过解锁的硬件调用窗口。

Session/Request/Subscription/control guard容量来自core05产品profile；本页附加pool容量也从同一生成profile/本页binding读取，启动时完整验证并预分配，运行时不扩池。容量耗尽在接纳前返回NoMemory；独占硬件或状态冲突Busy；不把pool不足改成另一执行方式。执行PIO/IRQ/DMA由已发布配置固定，DMA不可用返回原准备错误或Unsupported；bounce仅服从既有memory policy。有效buffer是调用者契约，校验长度、乘法溢出与memory report适配，不新增通用指针可读性探测。

GetResult、Close、Release、Cancel的公共屏障不在此重定义：拒绝不发布handle/不触发callback；已接纳对象通过可靠终态槽归还借用；失败quiesce保留记录、buffer与依赖引用，Close超时可重试。同步包装等待安全归还后才返回，即使因此超过deadline。以下验收是实施后必须执行的预期，当前仅完成文档静态核对。


### CC-02：首个edge 与订阅提交

Subscribe在enable_edges前预留公共subscription槽、接收者与内部Armed reservation，并将公共订阅提交为可接收状态；enable_edges可同步产生首IRQ，该IRQ只入已预留记录。不是Request的订阅不伪造公开Request，但其提交点同样先于硬件触发；在提交前失败仍out=NULL且零callback。使能发生在提交后，失败必须关闭/静止该源并按公共订阅关闭屏障撤销；调用同步等待失败清理完成后不交付句柄，已暂存edge在失败清理时丢弃、禁止向应用派发。直到enable成功发布out前，该reservation处于“可捕获、不可应用派发”状态；公共dispatcher不得消费其事件。使能成功后打开派发gate，失败后清理原临时队列再释放slot，不能让首IRQ访问尚未存在的订阅。共享已有源下只修改联合mask，失败恢复原mask或停止并报告已有源故障，不能回收其它订阅。

