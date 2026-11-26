# Ethernet：协议栈与网卡之间的包接口

Contract version：1.0。状态：产品设计候选，尚未批准实施。

应用 socket/FD/网络语义保持，只有协议栈到硬件网卡的入口类型化。

## Host具名endpoint到本专业的映射

公共Host签名及resource选择唯一归[Host §2/§4/§9.2](../tooling/01-host-platform-config-compiler.md)，本页只拥有专业输入/运行算法/能力与生命周期，不复制公共C#类型或root登记表。以下是全资源覆盖边界，不表示全部芯片/器件已支持；实际instance没有的资源不虚构：

Mode-specific named RMII/MII endpoint with exact EthernetEnableOptions ，精确类型见Host owner。

C/R/P/V/S/I/D/M+B PHY/management/address/reset/clock and MAC parent.

MDIO conditional on supported PHY model, link/MTU/MAC/defaults/IRQ/shared source; netdev/socket bridge unchanged.

Board只编写实际PCB/部件/source/线路与允许profile，产品Enable只记录该专业的合法业务选项，enabled集合才展开并合并完整共享闭包。配置字段分immutable fact、Board/package选择、product/runtime专业选项；变更phase由原owner规定。已批准ROOT/NESTED/NONE/runtime-only分类仍以[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)及本页默认recipe为准，不因Host endpoint存在创造新root或假adapter。Load纯验证；activation按实际reset/power/clock/pins/IRQ/DMA顺序prepare/apply/Observe，IRQ仅backend准备好后unmask。运行/重配/stop仍遵本页及core的实际quiesce、失败保留与反序释放，不允许HAL_OK代替Ready。

## 默认profile与GenericOpen初始化

分类与canonical投影见[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)，本页拥有专业验证及初始化recipe。本接口 profile按该唯一分类投影，不从当前schema遗漏推断支持范围。

安装1141并按原网络服务启动策略交接；Open不生成socket/packet lease，RX/TX容量由生成NET profile。

安装配置与执行运行操作分开；Query不重复初始化。全部必需默认/连接/transport/资源和配额须发布前验证完毕，不能以全零options试开，或在缺容量时静默补值。

本owner的私有纯validator精确为 `os_result os_net_validate_default_config(const os_net_config *source, uint32_t source_bytes)`，版本1.0，验证ABI、字段、递归引用及专业静态限制，禁止调用Configure或启动硬件；native离散可实现性仍由既有prepare/describe核实际能力。source/view同名专业类型，私有default_index selector。

## 类型与接口

引用 [公共 C ABI](../core/01-c-api-contract.md) 及公共生命周期。帧为完整二层packet，计数单位packet；DMA descriptor属于后端，不交给应用或协议栈。首版连续buffer，scatter/gather与offload为显式扩展。

```c
typedef struct os_net_session os_net_session;
typedef struct os_net_packet_lease os_net_packet_lease;
typedef struct {
  os_abi_header abi;
  uint32_t capability_mask;
  uint32_t max_frame_bytes;
  uint32_t tx_pool_packets;
  uint32_t rx_pool_packets;
} os_net_caps;
typedef struct {
  os_abi_header abi;
  uint8_t mac[6];
  uint16_t reserved;
  uint32_t mtu_bytes;
  uint32_t negotiation;
  uint32_t speed_mbps;
  uint32_t full_duplex;
} os_net_config;
typedef struct {
  uint32_t link_up;
  uint32_t speed_mbps;
  uint32_t full_duplex;
  uint32_t negotiation_complete;
  uint64_t change_sequence;
} os_net_link_state;
typedef struct {
  uint8_t *bytes;
  uint32_t capacity_bytes;
  uint32_t length_bytes;
} os_net_tx_view;
typedef struct {
  const uint8_t *bytes;
  uint32_t length_bytes;
  uint32_t metadata_mask;
  uint64_t monotonic_ns;
} os_net_rx_view;
typedef struct {
  os_completion_header completion;
  uint32_t completed_packets;
  uint32_t uncertain_packets;
} os_net_tx_result;
typedef struct {
  uint32_t kind;
  uint32_t dropped_packets;
  os_net_link_state link;
} os_net_event;
typedef void (*os_net_completion)(void *context, os_request_id id,
  const os_net_tx_result *result);
typedef void (*os_net_callback)(void *context, const os_net_event *event);
os_result os_net_controller_open(const char *path, uint32_t open_flags,
  os_net_session **out);
os_result os_net_get_caps(os_net_session *net, os_net_caps *out);
os_result os_net_configure_link(os_net_session *net, const os_net_config *config);
os_result os_net_get_link_state(os_net_session *net, os_net_link_state *out);
os_result os_net_acquire_tx_packet(os_net_session *net, uint32_t capacity_bytes,
  os_net_packet_lease **out);
os_result os_net_get_tx_view(os_net_packet_lease *packet, os_net_tx_view *out);
os_result os_net_submit_packet(os_net_session *net, os_net_packet_lease *packet,
  uint32_t length_bytes, const os_submit_options *options,
  os_net_completion completion, void *context, os_request **out);
os_result os_net_release_packet(os_net_packet_lease *packet);
os_result os_net_receive_packet(os_net_session *net, os_deadline deadline,
  os_net_packet_lease **out);
os_result os_net_get_rx_view(os_net_packet_lease *packet, os_net_rx_view *out);
os_result os_net_request_get_result(os_request *request, os_net_tx_result *out);
os_result os_net_subscribe(os_net_session *net, os_net_callback callback,
  void *context, os_subscription **out);
os_result os_net_close(os_net_session *net, os_deadline deadline);
os_result os_net_release(os_net_session *net);
```

caps bits0 timestamp、1 TX checksum、2 RX checksum；未启用offload时metadata_mask=0。MTU不含二层header/FCS，frame length含二层header不含FCS；max_frame同时约束帧buffer。negotiation=0 auto、1 fixed；bool字段0/1，speed_mbps允许10/100/1000中能力支持值。auto模式忽略输入speed/full_duplex并要求它们为0，实际值查询link。MAC为6byte单播地址，配置owner验证。configuration只能停机且无在途packet时改变。

NET detail固定1 PHY failure、2 carrier lost、3 TX underrun、4 descriptor failure、5 RX overflow；operation1 TX。事件kind1 link、2 RX available、3 overflow；link仅kind1有效，dropped_packets仅kind3有效。

## Packet ownership

AcquireTx返回可写lease及有界capacity，GetTxView只在未提交TX lease有效。Submit验证packet归属、length范围、链路和request资源，CopyTX策略不支持（本接口已是框架pool）。OK转移lease ownership给框架，调用者所有view与lease操作立即失效；完成时后端已释放descriptor、cache与框架pool，可从completion或GetResult确认一整个packet发送成功/失败。失败接纳保留原lease供重试或Release。terminal completed_packets只能0/1；uncertain只能0/1，和≤1，禁止把局部byte发送报告为半个网络packet成功。MAC真实TX完成不是HAL启动或DMA取走descriptor；它不保证对端已收到。

RX producer只将完整且完成cache维护的帧入队；Receive取出应用lease，GetRxView只读直到ReleasePacket，DMA不能覆盖这块buffer。无可用pool时drop新帧并计数，不回收用户尚持有的lease。GetRxView时间戳只有能力及metadata bit0有效。事件只是提示，多个通知可合并，Receive为空超时/无数据由方法返回，不假定每通知只有一个包。

Close拒绝新Acquire/Submit/Receive，停MAC并终结TX、drain callback；还等待尚未归还的TX草稿/RX lease。Closing/Removed仍允许ReleasePacket。Close Timeout保留backing，不因关闭网卡而释放协议栈正在访问的pbuf。成功Release后所有view失效。上层RX零复制必须把pbuf释放hook连到ReleasePacket，TX成功接纳后协议栈不能继续访问该lease。

```mermaid
flowchart LR
  IP[既有协议栈/socket] --> TX[Acquire/填packet/Submit]
  TX --> MAC[prepare/MAC descriptors]
  MAC --> T[真实TX完成/归还pool]
  MAC --> RX[完整RX/cache完成]
  RX --> L[协议栈持有RX lease]
  L --> R[释放hook归还pool]
```

## PHY、DT与厂商边界

PHY/MDIO为内部资源provider：读取ID、协商/固定模式、link IRQ/poll；禁止应用任意MDIO写改变协议栈网卡状态。binding `os,ethernet-v1`：MAC controller、clock/reset/pin/IRQ/power、PHY引用、phy-mode（MII/RMII等）、MAC-address、max-frame-byte、rx/tx池引用、DMA route、link-poll-ns（无IRQ时）。PHY节点含MDIO bus引用/address 0..31、reset GPIO和电源delay-ns；desired配置与实际link分开。

BSP管理MAC/PHY真实操作、descriptor格式与quiesce，框架管理packet pools、cache、安全所有权和通知。DT切换协调协议栈link-down、TX队列及RX lease，不删除socket FD；连接可能收到既有网络错误，不能承诺重配无感。预算固定packet pool/descriptor/request槽位，背压Busy立即拒绝，未接纳不丢原lease。

## 验收

```c
os_result os_net_backend_report_link(os_descriptor_id net,
  const os_net_link_state *state);
os_result os_net_backend_report_rx(os_descriptor_id net,
  uint32_t descriptor_slot, uint32_t actual_frame_bytes,
  uint64_t monotonic_ns, uint32_t metadata_mask);
```

RX slot必须对应框架已准备且producer持有的Free buffer，report只在该slot硬件不再写后有效；框架cache完成后才生成RX lease。异常长度不发布帧，quiesce后回收。TX marker与descriptor slot映射由同request记录维护，不能以全局last slot关联。

- TX Submit与MAC真实完成分离，失败/取消/移除唯一completion。
- 队列满保留草稿lease；已接纳提交不得再次Release或修改。
- RX lease长持有导致drop计数而非DMA覆盖；cache哨兵正确。
- link-down、PHY协商错误与切换状态真实传播，socket FD接口保持。
- Close Timeout保留应用packet backing，归还后Close可收口。

## 实施落点与专业 Backend 契约

拟定头为 `include/nuttx/typed/ethernet.h` 与 `include/nuttx/typed/backend/ethernet.h`；框架实现 `drivers/typed/ethernet/`；芯片实际操作放 `arch/<arch>/<chip>/typed/`，板级资源实例和连接放board目录。这里只规定契约，尚未创建这些源码。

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
  uint32_t operation;
  uint32_t frame_bytes;
  uint32_t checksum_mask;
  uint32_t descriptor_slot;
} os_net_backend_plan;
 typedef struct {
  os_request_id marker;
  os_result status;
  uint64_t completed_units;
  uint64_t uncertain_units;
  uint32_t notice_kind;
  uint32_t unit_kind;
} os_net_backend_notice;
 typedef struct {
  os_abi_header abi;
  os_result (*describe)(void *context, os_net_caps *out);
  os_result (*initialize)(void *context, os_descriptor_id descriptor);
  os_result (*start)(void *context, const os_net_backend_plan *plan);
  os_result (*request_stop)(void *context, os_request_id marker);
  os_result (*configure)(void *context, const os_net_config *config);
  os_result (*set_running)(void *context, uint32_t enabled);
  os_result (*shutdown)(void *context);
} os_net_backend_ops;
 os_result os_net_backend_register(os_descriptor_id descriptor,
  const os_net_backend_ops *ops, void *context);
 os_result os_net_backend_report(os_descriptor_id descriptor,
  const os_net_backend_notice *notice);
```

ops/context注册后保持有效至实例关闭、所有IRQ与报告drain及解绑。initialize消费已规范化descriptor ID，资源lease已由框架取得，不在backend重新解析DT。Start立即接纳或拒绝，不等待操作完成；失败须确认硬件从未访问payload，若已开始则必须走接纳/报告/停止契约。plan和有界packet表由框架保存到quiesce，后端不能保存caller临时描述指针。route=1 PIO、2 IRQ、3 DMA；direction=0无数据、1 TX、2 RX。PIO/IRQ使用cpu_bytes，DMA仅使用平台owner的os_dma_mapping_info中bus_address/length/master/path，dma字段非DMA时为零，不能把bus address强转CPU指针。report_epoch必须等于准备时现役报告，旧epoch禁止启动。

notice_kind=1 progress、2 operation-complete、3 hardware-quiesced；每个marker的累计进度单调且不超计划范围。Complete只提供业务完成证据，归还buffer仍需该buffer相关bus master/IRQ已经quiesced；可在一次实际硬件停止后依次上报两种notice，不能把HAL OK等同quiesce。request_stop OK仅接纳停止意图，必须报告quiesce；不支持立即abort也要在自然完成后报告。ISR report只写有界预留记录，不分配堆、不cache操作、不调用应用。框架拥有cache/copy-back、结果仲裁和唯一terminal，backend不销毁Request或lease。

Backend notice的unit_kind与本家族公共完成单位对应：SDMMC/block为完整block（1）；MTD为byte（1）或erase-block（2）；Ethernet为完整packet（1）；USB为byte（1）且iso各包另按plan packet表保留；Display为latch（1）或surface-idle（2）；Camera为完整frame（1）；Audio为完整sample-frame（1）。不可证实的进度不捏造。Display latch notice不能生成surface-idle；Camera/Audio一循环只能把已实际停止访问的buffer移交lease，producer用新的Free buffer重新start，避免持续DMA覆盖交付数据。

输出规则：能力输出由调用者提供abi容量/major；版本不符不改输出。专业typed Request GetResult校验公共family_operation，方法OK时交付terminal，其状态位于completion.result；Pending/Timeout保持out不变。同步数据操作交付完整terminal时返回该terminal结果，out.completion.result与其一致；同步参数/能力/接纳前失败遵循公共唯一权威：有效且版本兼容的专业out初始化为completion.request_id=0、completion.result=本次错误、所有有效量/lease为0或NULL，不保留上次进度；out自身指针/容量/版本不合法时不得写入。typed查询Pending/Timeout及其他方法失败仍保持out不变。Close与Release沿公共语义，查询不等待IRQ；阻塞方法仅线程上下文，callback只用非阻塞Submit/query/归还lease。


配置/enable/reset/halt等backend control hook由框架线程在资源与状态验证后调用，bool参数0/1；Busy保留现役状态，失败不得假装已配置。control hook OK只表示控制动作已完成；reset/stop若需要等待硬件静止，以专业report证明才通过生命周期屏障。禁用不主动回收AppLease。shutdown仅在所有plan、IRQ、callback和lease不再访问该实例后调用。describe/get_geometry只返回真实能力，不修改硬件；报告与DT冲突时不进入Ready。

## 详细实施规格：netdev 桥与 packet 调度

### 文件与集成顺序

NuttX 现有落点为 `include/nuttx/net/netdev.h`、`net/netdev/netdev_register.c`、`net/devif/devif_poll.c`；芯片路径以 `arch/arm/src/stm32h7/stm32_ethernet.c` 的 d_ifup/d_ifdown/d_txavail 及 ipv4_input/ipv6_input/arp_input 接线为首板参考。拟议 `drivers/typed/ethernet/net_session.c` 实现公共方法，`net_packet.c` 管 packet 状态，`netdev_bridge.c` 保留 net_driver_s 与网络栈入口，`net_internal.h` 放内部记录；新增目录的 Kconfig 由 `drivers/Kconfig` 纳入，Make.defs 由 `drivers/Makefile` include，CMake 沿 `drivers/CMakeLists.txt` 现有子目录自动发现。同一个 MAC 只能注册 typed 后端，由桥注册一次 netdev，禁止旧 MAC 驱动同时注册/控制 IRQ、DMA。

桥持有一个配置 owner Session；普通 socket、路由和协议处理继续走现有网络栈。初版桥在 RX worker 中把完整 packet 复制到 netdev 输入缓冲，再归还 lease；TX 在 devif_poll 回调中从 d_buf/d_len 复制到 TX lease 后提交。这里是明确的栈适配复制，不改变平台配置的 PIO/IRQ/DMA 模式，不建立 pbuf ABI。未来零复制须适配 NuttX 实际 IOB 引用释放规则，未完成前不得声称有零复制支持。d_txavail 只排工作，不等待 TX；无 TX lease 时停止本次 poll 并保留网络栈待发状态，资源归还后重排 poll。

### 内部记录、容量与锁

Device 保存 netdev、当前 link/config 快照、pending poll 位和 core Session 引用。每个 packet slot 保存 index、generation、TX/RX、capacity/length、Free/Draft/Queued/Hardware/Ready/AppLease、request marker、descriptor slot、平台 mapping 引用；RX ready FIFO 仅存 slot index。TX FIFO 按成功接纳顺序，硬件完成可乱序但用 marker 对应，不用最后提交指针。TX descriptor 数 Dtx、RX descriptor 数 Drx 来自 backend capability/profile；T/R 分别来自绑定 tx/rx pool count，要求 T>=Dtx、R>=Drx。packet stride=align_up(max_frame_bytes,平台 DMA/cache 对齐)，payload 总量=(T+R)*stride，所有乘加检查溢出；request 上限 Q 来自 core profile，TX 排队数<=min(T,Q)，ready FIFO 容量 R。RX 无 Free 时丢新帧并累加计数；Acquire 无槽返回 NoMemory，Submit 无排队资源返回 Busy，均不动原 lease。

netdev bridge 不在持有 family 锁时进入 net_lock；数据面 d_txavail/poll 回调持 net_lock 时仅作非阻塞接纳；管理 d_ifup/d_ifdown 按下述 net_sem 协议释放网络锁等待，family report worker 先退出 family gate 再取得 net_lock。registry 引用在进入 family gate 前取得。family gate 只更新状态/队列，backend/cache/provider 调用和 callback 均在解锁后执行；跨调用通过 core control guard 和 slot generation 固定对象，重新入锁核对。ISR 仅写 core 预留 report，不能取得 net_lock。

### Public API / backend 覆盖

下表名称均为本章已声明符号；前缀为 os_net_。查询和 Release 不触发 backend。

| Public 操作 | 内部路径与完成点 | backend |
|---|---|---|
| controller_open/get_caps | core open、固定配置引用、能力副本 | describe/initialize 一次 |
| configure_link | netdev administratively down、无 packet 借用；control guard 内配置，成功发布快照 | configure |
| get_link_state/subscribe | link 快照/core subscription | report_link 更新快照并提示 |
| acquire_tx_packet/get_tx_view | Free→Draft；只给 Draft view | 无 |
| submit_packet/request_get_result | Draft→Queued→Hardware；完整包完成且 quiesce 后回池/terminal | start/report/request_stop |
| receive_packet/get_rx_view | Ready→AppLease；等待只占等待记录 | report_rx 后 cache→Ready |
| release_packet | Draft 或 AppLease→Free；可在 Closing 归还 | 空闲槽重新准备 RX |
| close/release | link-down、停止 producer/TX、drain、全部 lease 归还；再销毁 | set_running(0)/shutdown |
| netdev d_ifup/d_ifdown | 桥的管理线程取得 core control guard；Ready→Running/停止并等真实静止 | set_running(1/0) |
| backend_register/report/report_rx/report_link | core 注册、marker/slot 关联、累计进度及 link 快照 | 后端只报告事实 |

initialize 不启动收发；d_ifup 先准备 Drx 个 Free 槽并建立平台 mapping，再 set_running(1)，失败逆序撤销未启动资源，已启动部分先静止。d_ifdown 设置 admission barrier、set_running(0)、request_stop 在途 TX，等硬件静止再完成回收；它不销毁 netdev 或 socket FD。link carrier lost 只更新链路并使不能发出的 TX 得到真实领域结果，不将已发包重新发送。配置切换期间 netdev 保持身份，socket 可能按既有网络语义失败/超时；重新配置成功再恢复 administratively up。

DMA prepare/finish 的唯一 owner 为平台层；backend 只读 plan.dma，不再 map/unmap/cache。Close 超时维持 Closing、descriptor/context/mapping；后续 ReleasePacket 可推进回收，但不能重新启动已关闭 producer。

### 可执行验收预期（设计 gate，未运行）

| 场景 | 必须观察 |
|---|---|
| TX poll 连续两包、硬件反序完成 | 每包 callback 一次、各自 packet marker 正确、两槽最终 Free |
| RX R 个 lease 全被占用后再来一帧 | 旧内容不变，drop+1，归还一槽才可重新供 DMA |
| TX pool 满时 netdev poll | 不清除尚未接纳的栈数据；completion 释放槽后再次 poll，无重复包 |
| d_ifdown/重配与 socket 同时运行 | socket FD 仍有效，netdev 不重复注册，网络错误符合原栈规则 |
| Close 与 RX release/TX complete 竞争 | release 可成功，terminal 一次；所有借用归还前 Close 不能 OK |

### 公共实现约束与交接

本章内部记录不是新增 ABI。所有配置/enable/disable/stop 控制统一进入 `core/05-request-event-lifecycle.md` 的 control guard；公开 Request、Subscription、结果及可靠派发槽复用 core，不实现第二套终态/关闭计数。每个在途 plan 使用 core 已预留 report/completion 槽；progress 可合并，operation-complete/quiesced 不能被提示事件挤掉。产品预算在 Host profile 归一化后确定，以上字母是预算量说明而非新增配置字段；生成工具将其映射到平台描述已有 pool/capacity 配置。缺少必需容量或硬件能力时拒绝实例 Ready，不在运行时猜默认值。

拟议家族目录由 `drivers/typed/Kconfig`、`drivers/typed/Make.defs`、`drivers/typed/CMakeLists.txt` 接入既有 drivers/libdrivers；SoC 首板后端在 `modules/ST/soc/stm32/h7/h723/native/typed/`，公共 header 保持 chip-neutral。实施验收用例落于 `nuttx/tests/typed/` 的 Host C 契约检查及 `apps/testing/typed/` 的 MCU 场景；上表只定义输入序列和预期，不代表已实现或已运行。Close/停止超时、报告与取消竞争、lease 最后归还均须用确定性后端控制时间点，再由板级证据证明真实 DMA/线路/扫描静止。

### netdev 行政上下线的同步桥协议

`net/netdev/netdev_ioctl.c` 的现有 `netdev_ifdown` 先清 IFF_UP/报告 carrier-off，再调用 d_ifdown；失败不会恢复 IFF_UP。`netdev_ifup` 在 d_ifup 成功后才设 IFF_UP 并调用 netdev_carrier_on。因此桥必须在 d_ifup 返回 OK 前完成真实启动，不能仅排队返回 OK，亦不要求正常首次 up 返回 EAGAIN 后由用户重试。

实施时在这两个 netdev helper 的 **IFF_UP 判断之前** 为 typed netdev 接入内部行政事务入口/退出：取得桥对象/core Device 的 pin、固定实例 generation，并串行化整个 flag 检查→回调→flag 更新/通知区间。非 typed netdev 保持原路径。这个内部入口不是公共新 API；由 netdev_bridge.c 提供静态适配声明。行政事务号 admin_sequence 单调，事务槽每 netdev 固定一个；等待前一事务的线程只持 pin，不另建无界操作队列。只有普通线程可进入，ISR/dispatcher/网络数据 poll 回调返回 -EWOULDBLOCK，且在任何 flag 修改前拒绝。对象 unregister/remove 先关闭新行政事务 gate，等 pin 和已接纳管理操作 drain，不能在等待期间 free net_driver_s。

等待使用现有 `include/nuttx/net/net.h` / `net/utils/net_lock.c` 的 `net_sem_timedwait_uninterruptible`：它通过 nxrmutex_breaklock/restorelock 暂时释放全部递归 net_lock，恢复原递归深度后返回。桥先在 family gate 下登记等待条件和唤醒 semaphore、退出 family gate，再等待；worker 完成先写状态再 post，故不会丢失早到唤醒。等待时不持 family/provider/registry 锁。每次醒来必须重新验证 generation、admin_sequence、目标状态、Removed 和剩余期限；网络锁恢复只代表可重新检查，不代表设备状态未变。

行政操作期限来自产品内部 profile 唯一 `DeviceManagementTimeoutNs`，必须显式配置为非0有限 uint64 ns，Host/MCU 同源；不增加 Ethernet wire binding。absolute deadline=进入本次行政入口时的 monotonic now+预算（checked）。排队和硬件操作共享此期限。换算 net_sem 的相对毫秒须向上取整、分段限制小于 UINT_MAX（其代表无限等待），每次返回重新检查绝对期限；不因重复唤醒重置预算。

确定流程如下：

1. Down 在取得行政槽后按现有 helper 清 IFF_UP/carrier；d_ifdown 立即关 packet 接纳并记 Stopping/序号，再由管理 worker 执行 set_running(0)、request_stop、等待 quiesce/cache/完成回收及已承诺 callback drain。调用线程用上述 net_sem 等待。只有真实 Stopped 才返回0。成功行政 down 不销毁 socket/netdev；应用仍持有 RX lease 不阻 d_ifdown，但硬件不能再访问这些槽。
2. Down Timeout 返回 -ETIMEDOUT，IFF_UP 保持0，桥保持 Stopping/FaultStopping、packet gate 关闭，旧 descriptor/mapping/context 保留；worker 继续受控静止，不因系统已经行政 down 就释放。错误发布 core 诊断及本章 link-down 事件，get_link_state.link_up=0；不会假恢复 IFF_UP。再次 down 即使现有 helper 会跳过回调，typed 行政入口仍检查 Stopping，并在同一预算内等待既有停止。
3. 紧接 Up 进入串行行政入口后，先等待旧 stop 静止；未静止不得 set_running(1)。旧 stop 确认 Stopped 后 worker prepare RX/启动，记录 HardwareRunning。等待线程恢复 net_lock 并核对序号/generation/仍非 Removed 后，d_ifup 才返回0，由现有 helper 提交 IFF_UP；typed helper 退出时开放 packet gate。PHY 仍未 carrier 时，typed helper 保留原地址/组播初始化顺序，但 carrier_on 改为仅 link snapshot.up 时调用，否则保持 carrier_off；不得用 helper 无条件 carrier_on 伪造链路。真实 link-up worker 后续在 net_lock 下通知。
4. Up 失败返回对应负 errno，IFF_UP 保持0；若已启动一部分，worker 进入 Stopping 并保留引用，不能把失败改作已行政 up。Up Timeout 撤销本次提交意图，worker 即使随后启动成功也立即受控停止，不在调用者收到错误之后私自置 IFF_UP。仅完整真实 Running 且同序号成功提交可置 IFF_UP。
5. Remove 可以关闭全局 admission 并使当前操作失败，但必须保留 pin；原等待者恢复 net_lock 后看见 Removed 返回 -ENODEV。应用显式新 up/down 只排在当前行政事务之后，不覆盖其序号；configure_link 另要求 IFF_UP=0 且实际 Stopped，无在途 packet 借用。

验收必须插入可控屏障：Down 持 net_lock 起步、TX 完成需要 net_lock、另一线程立即 Up。预期 Down 的 net_sem 释放锁让完成前进，Up 等旧静止后才启动，IFF_UP 与实际 Running 提交时一致；Down Timeout 则 IFF_UP=0 且 backing 保留。另验证 Up 等待时 Remove 和行政 Down，不发生 netdev use-after-free 或迟到 worker 私自 up。上述为未来源码衔接规范，尚未修改 netdev 源码。
