# UART / RS-485 字节流详细设计

Contract version：1.0。状态：产品设计候选，尚未批准实施。

目标头文件 `<nuttx/typed/uart.h>`。原始UART硬件不提供FD；console/Shell软件服务可内部独占UART并保留runtime所需软件FD；本设计不沿用TTY/termios或交互行编辑器。Session第一版独占line配置及原始RX，TX在同Session内排队序列化；不会把CAN广播接收规则套到UART。

## Host具名endpoint到本专业的映射

公共Host签名及resource选择唯一归[Host §2/§4/§9.2](../tooling/01-host-platform-config-compiler.md)，本页只拥有专业输入/运行算法/能力与生命周期，不复制公共C#类型或root登记表。以下是全资源覆盖边界，不表示全部芯片/器件已支持；实际instance没有的资源不虚构：

Named endpoint Enable with existing line/default RX profile, explicit TX/RX modes and Board-permitted InterruptOverride/resource profile.

C/R/P/S/I/D/M; optional RTS/CTS/DE pins under mode, Board transceiver.

IRQ priority/OS-call constraint, line/ring/chunk/profile limits; callbacks remain dispatcher data, not ISR callbacks.

Board只编写实际PCB/部件/source/线路与允许profile，产品Enable只记录该专业的合法业务选项，enabled集合才展开并合并完整共享闭包。配置字段分immutable fact、Board/package选择、product/runtime专业选项；变更phase由原owner规定。已批准ROOT/NESTED/NONE/runtime-only分类仍以[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)及本页默认recipe为准，不因Host endpoint存在创造新root或假adapter。Load纯验证；activation按实际reset/power/clock/pins/IRQ/DMA顺序prepare/apply/Observe，IRQ仅backend准备好后unmask。运行/重配/stop仍遵本页及core的实际quiesce、失败保留与反序释放，不允许HAL_OK代替Ready。

## 默认profile与GenericOpen初始化

分类与canonical投影见[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)，本页拥有专业验证及初始化recipe。本接口 profile按该唯一分类投影，不从当前schema遗漏推断支持范围。

按2003 initial_line→open ring/chunk/rx_profile→启动RX→发布，完全沿原UART合同；typed Open只覆盖自己的open部分。

安装配置与执行运行操作分开；Query不重复初始化。全部必需默认/连接/transport/资源和配额须发布前验证完毕，不能以全零options试开，或在缺容量时静默补值。

## 1. 职责与依赖

[公共ABI](../core/01-c-api-contract.md)拥有status、time、Request/Subscription；core生命周期拥有停止/terminal/drain。UART框架拥有line配置、发送最后位完成、RX transport ring、通用有限delimiter组包、packet/RAW lease和RS-485方向。控制器resource_ref到claim的唯一映射见[platform02 §3.4.1](../platform/02-device-tree-dynamic-config.md)：UART binding65540的binding-local role1–8由同源`claimRoles[]`给出，实际每role数量由选中实例有限min/max声明而非家族统一假定。SESSION的clock/reset/ACTIVE_PIN/IRQ/power/regulator组在Open发布前取并在Close真实TX/RX/IRQ静止与引用drain后归；RX_DMA按producer generation、TX_DMA按Request另取到各自quiesce/TC/DE/cache结算，PIO/IRQ不取DMA。role6/7 parameter0不是DMA constraint index，该index只由本方向选中transport policy/path和DMA_ROUTE同表投影。PIN RUN只取pair.ACTIVE，GenericOpen/Open不触发sleep切换；缺compiled role/选中实例连线或真实Ready时按其阶段拒绝，不改用别mode。

UART不认识Shell；Shell服务选择DELIMITED_PACKET及terminator，只接收完整packet并解析命令，TX/RX传输方式由平台配置分别指定，框架/lower只执行既定方式。平台服务拥有DMA可达、cache、bounce、allocator及报告。DT绑定clock/pin/IRQ/DMA、flow-control、DE资源、ring及队列预算；厂商只做prepared启动、真实进度/TC、停止与报告。

## 2. 精确类型与数据范围

```c
typedef struct os_uart_session os_uart_session;
typedef struct os_uart_rx_lease os_uart_rx_lease;
typedef struct {
  os_abi_header abi;
  uint32_t mode, delimiter, max_packet_bytes, packet_pool_count;
} os_uart_rx_profile;
typedef struct {
  os_abi_header abi;
  uint32_t flags, rx_ring_bytes, rx_chunk_bytes, reserved;
  os_uart_rx_profile rx_profile;
} os_uart_open_options;
typedef struct {
  os_abi_header abi;
  uint32_t baudrate, data_bits, parity, stop_half_bits;
  uint32_t flow_control, rs485_mode, de_assert_ns, de_release_ns;
  uint32_t rx_idle_us, reserved;
} os_uart_config;
typedef struct {
  os_abi_header abi;
  os_uart_open_options open;
  os_uart_config initial_line;
} os_uart_default_options;
typedef struct {
  os_abi_header abi;
  uint32_t flags, baudrate_min, baudrate_max, data_bits_mask;
  uint32_t rx_ring_max_bytes, rx_chunk_max_bytes, max_tx_bytes, max_requests;
  uint32_t max_packet_bytes, packet_pool_max_count;
} os_uart_capabilities;
typedef struct {
  os_completion_header completion;
  uint32_t bytes_on_wire, progress_valid, line_complete, reserved;
  uint64_t line_complete_ns;
} os_uart_progress;
typedef struct {
  os_abi_header abi;
  const uint8_t *bytes;
  uint32_t length, flags;
  uint64_t packet_id;
  os_device_id source_device_id;
  uint32_t delivery_mode, terminator_kind;
  uint64_t first_timestamp_ns;
  uint32_t timestamp_valid, reserved;
  uint64_t config_epoch;
} os_uart_rx_view;
typedef struct {
  os_abi_header abi;
  uint32_t state, actual_baudrate, outstanding_rx_leases, reserved;
  uint64_t config_epoch;
  uint64_t rx_lost_bytes, rx_available_bytes;
} os_uart_state;
typedef struct {
  uint32_t errors, affected_bytes, count_valid, reserved;
} os_uart_rx_error;
typedef struct {
  uint64_t packet_id, config_epoch;
  os_device_id source_device_id;
  uint32_t length, flags;
  uint64_t first_timestamp_ns;
  uint32_t timestamp_valid, delivery_mode;
  uint32_t terminator_kind, reserved;
} os_uart_packet_metadata;
typedef struct {
  uint64_t discarded_bytes, discarded_packets;
  uint32_t bytes_count_valid, packets_count_valid, reason, reserved;
} os_uart_rx_drop;
typedef struct {
  os_abi_header abi;
  uint32_t kind, reserved;
  union {
    os_uart_state state;
    os_uart_rx_error error;
    os_uart_rx_drop drop;
    os_uart_packet_metadata packet;
  } data;
} os_uart_event;
typedef void (*os_uart_completion)(void *context, os_request_id request_id,
                                   const os_uart_progress *result);
typedef void (*os_uart_callback)(void *context, const os_uart_event *event);
```

open.flags使用公共OS_OPEN_CONFIG_OWNER/SHARED；公开便利os_uart_open首版要求显式完整options与CONFIG_OWNER，SHARED为Unsupported；GenericOpen flags=0经同一Session factory取得独占、非配置owner的UART会话，可TX/RX/Query但Configure返回权限错误；GenericOpen带CONFIG_OWNER请求同一独占配置权。已有会话Busy，不能由第二次Open重置line/RX。rx_ring_bytes/rx_chunk_bytes正数且≤能力；ring≥2*chunk，chunk数整数≥2，拒绝隐式取整；ring及cacheline padding不占任务栈。config baudrate为正bit/s且可实现，data_bits只7/8且mask支持；9bit协议不是byte流首版Unsupported。parity NONE=0/EVEN=1/ODD=2；stop_half_bits仅2（1bit）/3（1.5bit）/4（2bit），硬件能力不足Unsupported。flow_control NONE=0/RTS_CTS=1；rs485_mode OFF=0/HALF_DUPLEX=1，flow-control与RS485并用首版Unsupported。de_assert/release_ns为最小前/后置时间，真实硬件或定时provider实现，不静默忽略。rx_idle_us为0（关闭idle切块）或声明IDLE_DETECT能力下可实现的正值，仅切chunk通知，无应用帧协议推断。

cap.flags RS485=0x01/RTS_CTS=0x02/IDLE_DETECT=0x04/RX_TIMESTAMP=0x08/BREAK=0x10/RX_STOP=0x20，前缀OS_UART_CAP_；data_bits_mask=`1u<<bits`。UART byte数据7bit时TX高位必须0，RX高位0；8bit任意。progress.bytes_on_wire是已移出线路的数据byte，非DMA入FIFO数量，0..length；未知partial时progress_valid=0/bytes=0。line_complete=1仅所有byte最后stop位已结束，RS485 DE后置时间完成并回收DE，cache/buffer归还；line_complete_ns只有valid成功时单调ns，否则0。成功Send必须line_complete=1，DMA TC与UART TC分离；不证明对端收到。

RX view.flags IDLE_END=0x01/PARTIAL=0x02/ERROR_PRESENT=0x04/PACKET_COMPLETE=0x08/TERMINATOR_INCLUDED=0x10（OS_UART_RX_）；RAW_CHUNK length>0为连续有效bytes；DELIMITED_PACKET length为完整包含terminator的packet且不能有PARTIAL；timestamp_valid0/1，首byte时刻只在真实RX_TIMESTAMP支持时有效。错误字段errors PARITY=0x01/FRAMING=0x02/NOISE=0x04/OVERRUN=0x08，前缀OS_UART_ERROR_；不能定位具体byte的硬件报告affected_bytes=0/count_valid=0，不能把整个chunk一概标有效无错。RAW模式不可恢复损坏byte丢弃并报告，已验证前缀仍可lease；DELIMITED_PACKET模式任何byte丢失/损坏都使当前packet失效，discard-until-delimiter，禁止给Shell一条拼接错误的正常packet。UART domain detail NONE=0/PARITY=1/FRAMING=2/OVERRUN=3/FLOW_STALLED=4/LINE_FAULT=5/PROGRESS_UNKNOWN=6。state READY=0/TX_BUSY=1/RX_PAUSED=2/CLOSING=3/REMOVED=4/UNAVAILABLE=5；event kind RX_AVAILABLE=1/RX_IDLE=2/RX_ERROR=3/RX_OVERFLOW=4/STATE=5/REMOVED=6/RX_PACKET=7/RX_DISCARD=8（OS_UART_EVENT_），mask=`1u<<(kind-1)`。RX_AVAILABLE/IDLE/STATE/REMOVED只读state，RX_ERROR读error，RX_OVERFLOW/RX_DISCARD读drop，RX_PACKET读packet metadata。RAW RX_AVAILABLE/IDLE为可合并通知；DELIMITED_PACKET只在完整packetReady后发RX_PACKET，IDLE不得提前交包；STATE可合并，不逐byte回调。

## 3. 完整公开方法

```c
os_result os_uart_open(const char *path, const os_uart_open_options *options, os_uart_session **out);
os_result os_uart_get_capabilities(os_uart_session *uart, os_uart_capabilities *out);
os_result os_uart_get_rx_profile(os_uart_session *uart, os_uart_rx_profile *out);
os_result os_uart_configure(os_uart_session *owner, const os_uart_config *config);
os_result os_uart_get_state(os_uart_session *uart, os_uart_state *out);
os_result os_uart_send(os_uart_session *uart, const uint8_t *bytes, uint32_t length, os_deadline deadline, os_uart_progress *out);
os_result os_uart_submit(os_uart_session *uart, const uint8_t *bytes, uint32_t length, const os_submit_options *options, os_uart_completion completion, void *context, os_request **out);
os_result os_uart_request_get_result(os_request *request, os_uart_progress *out);
os_result os_uart_receive(os_uart_session *uart, os_deadline deadline, os_uart_rx_lease **out);
os_result os_uart_try_receive(os_uart_session *uart, os_uart_rx_lease **out);
os_result os_uart_acquire_packet(os_uart_session *uart, uint64_t packet_id, os_uart_rx_lease **out);
os_result os_uart_rx_get_view(os_uart_rx_lease *lease, os_uart_rx_view *out);
os_result os_uart_release_rx(os_uart_rx_lease *lease);
os_result os_uart_subscribe(os_uart_session *uart, uint32_t mask, os_uart_callback callback, void *context, os_subscription **out);
os_result os_uart_drain(os_uart_session *uart, os_deadline deadline);
os_result os_uart_set_break(os_uart_session *owner, uint64_t duration_ns, os_deadline deadline);
os_result os_uart_close(os_uart_session *uart, os_deadline deadline);
os_result os_uart_release(os_uart_session *uart);
```

path/结构/out非null，bytes非null且length1..max_tx_bytes。Subscribe.callback必需，Submit.completion可null。输入/输出abi按公共契约。Open/Submit失败无handle/零callback；Query失败/等待timeout输出不改。typed Result验证family_operation高16bit UART domain、低16bit SEND=1，OS_OK表示读到terminal，out.completion.result才是专业状态；同步Send二者一致。

Configure调用者只须TX无queued/inflight且全部AppLeased归还；框架在配置gate下阻新Submit/Acquire、自动freeze RX producer并确认quiesced，调用者不需要pause接口。全部旧Ready数据保留；RAW模式旧Producer有效前缀结算成PARTIAL旧格式chunk。DELIMITED_PACKET模式若assembler有未完成packet或正discard-until-delimiter则Busy，freeze观察到新partial也恢复旧producer并Busy，不跨line格式拼包；完整旧packet保存旧epoch，再启动新epoch transport，格式不混合。无有界空间保留旧数据或无法安全freeze则Busy且不改变line。应用配置失败时恢复原line和原producer，重新观察实际状态；恢复成功才恢复Ready，恢复失败保存真实Unavailable及既有backing并返回PartialFailure，不伪造Ready。成功边界前后数据由config_epoch标记，事务过程中不改baud/DE。Drain建立调用时已接纳TX序列的watermark，只等此前请求物理结算，不被后续Submit无限延长；失败返回该范围首个失败，期限只限等待，不取消队列。Break duration_ns>0，BREAK能力、owner、TX队列空必需；同步持line lease，等待真实break释放，deadline触发停止后安全退出，不能在dispatcher调用。

Receive返回所选profile队列中最早RAW chunk或完整SHELL packet lease，deadline到期无lease，未终止packet保留组包状态，不截成完成packet；TryReceive非阻塞，无可用返回Pending，dispatcher内可用。AcquirePacket仅DELIMITED_PACKET模式按非零packet_id从Ready队列取得同一完整packet，已被其它Receive取得或不存在返回NotFound，不再次交付，RAW模式Unsupported；此方法不阻塞。GetView只查询lease，lease在Closing/Removed仍可读、ReleaseRx；释放后pointer/handle失效。lease存储纯框架拥有，应用只读，不能把指针当可写DMA缓存。借用不要求应用自分配RX buffer，也不向应用泄漏原始DMA ring自由指针。

## 4. RX 有界所有权与停止

RAW 接收端可按需同时订阅 `OS_UART_EVENT_RX_AVAILABLE` 与 `OS_UART_EVENT_RX_IDLE`。后者表示以空闲结束的有效块已就绪，应用用 `GetView` 读取其 `OS_UART_RX_IDLE_END` 标志。`rx_idle_us=0` 关闭这一切块条件，满槽、已验证的错误前缀和停止时的有效尾块仍按原合同交付。具体芯片可实现的空闲值、轮询服务间隔和持续输入速率见对应端口的实施合同。[H723 收发模式](../implementation/06-h723-uart-device-node.md#收发模式与资源合同)

RAW RX backing按chunk分为ProducerOwned→Ready→AppLeased→Free；DELIMITED_PACKET模式transport chunk另经assembler，应用只拿独立packet pool backing，详见第8节。DMA只写ProducerOwned，cache/copyback完成后Ready；AppLeased不可被复用/覆盖，包括环形wrap。无Free时优先RTS/停止RX（真实能力才用），否则drop-new输入并累计lost_bytes；不可drop-old覆盖未归还lease。硬件连续DMA无法安全暂停则必须双缓冲/复制到独立lease pool，不让circular DMA覆盖应用持有区。RX_READY队列满也是drop-new已确认新chunk，计overflow；事件通知满可合并，但chunk是否可取由真实队列决定。环形DMA IRQ只归属已冻结period，处理生产索引与wrap竞争。

```mermaid
stateDiagram-v2
  ProducerOwned --> Ready: 硬件不再写加cache结算
  Ready --> AppLeased: Receive或TryReceive
  AppLeased --> Free: ReleaseRx
  Free --> ProducerOwned: 框架复用
```

RS485半双工默认发送期停止接收（不声明echo）；TX最后位与de_release后恢复RX。后端须报告DE实际状态及外设TC，不能用DMA完成替代。Cancel/操作timeout停止DMA与发送器，已有byte可能已上线路；报告可信partial，终态buffer归还。已全部完成的cancel竞争保留OK。公共Request Wait/Cancel/WaitCallbacks/Release为唯一控制；可靠completion预留、不丢弃、一次。

Close先关闭新接收Acquire/Submit，停止RX producer与TX，组包中的最终不完整packet明确丢弃并发布RX_DISCARD诊断（若有订阅），不会交成完整packet；排空回调；现有AppLeased保留backing并允许ReleaseRx。成功Close要等待所有应用RX lease归还，不能静默回收；timeout保持Closing/context/backing。调用者先ReleaseRx再无限Close，避免等待自己持有lease。terminal Request token可Closed后读/Release。Subscription退订用公共Close/Release。callback默认dispatcher，允许Query/TryReceive/AcquirePacket/ReleaseRx/非阻塞Submit，禁止Receive、Send、Drain、Break、Wait、阻塞Close；payload回调期借用，context保持至相应成功drain。TX业务完成通过completion而非可丢RX事件。

## 5. 配置、预算与性能

DT对每个已选UART只提供一份pointerfree `os_uart_default_options={abi,open,initial_line}` DEVICE_DEFAULT root：`open`含原`os_uart_open_options`的ring/chunk与嵌套RX profile，`initial_line`含原`os_uart_config`的baud/data/parity/stop/flow/RS485/DE/idle初始线参数。root的`open.flags=0`是默认值而非权限授权；配置权由本次GenericOpen调用flags决定。clock/pin/IRQ/DMA连接仍来自平台图，RX/request等同时容量仍来自产品profile，不在root重写。总工已对当前唯一schema registry核空并保留新root唯一`SourceKey(0,2003)`（避开I2C候选2002），field1/2/3依次为abi/open/initial_line，嵌套ref沿已有`SourceKey(0,5)/(0,1308)/(0,1306)`与open.rx_profile的`(0,1313)`；不预填core slice局部号。CompiledInterface的UART默认root/binding65540/PRIMARY/validator指向Core现有私有通用default helper os_typed_session_default_get（UART实施时按generated root key接通）按generated root key消费同一snapshot；UART私有validator固定为os_uart_validate_default_options(const os_uart_default_options *,uint32_t)，不新增公开或第二private getter。Host P2与Load用专业validator在发布前核真实capability、Kconfig、profile/池和线参数；失败不发布Session或遗留RX。

同一Session factory先读当前candidate epoch按`(descriptor,65540,PRIMARY)`选唯一默认、深复制验证，再准备`initial_line`和ring/chunk/queue/frozen RX profile，启动RX后最后发布Session。GenericOpen仅用DT默认；便利`os_uart_open(path,options,out)`的显式owner options只在发布前覆盖该Session的ring/chunk/RX profile，**不覆盖`initial_line`**，因为现有options没有line字段。后续`os_uart_configure(owner,config)`只改实际line状态，遵守原freeze/恢复门禁，不写回DT或变更该Session冻结RX profile；变profile须Close/Release后再Open。内存账仍含ring、chunk/packet lease元数据、TX COPY/bounce，任务栈不放大buffer。

必选byte TX、独占RX lease、错误/overflow、同步/Submit、TC完成及关闭。RS485/RTS/时间戳/break可选，硬件缺能力Unsupported，不重复定义console服务。

## 6. 实施验收

H7 SoC 私有投影验收必须从本页唯一 `os_uart_config.data_bits/parity` 源覆盖 7N→HAL 7B、7E/7O→8B、8N→8B、8E/8O→9B，尤其断言 7E1 与 8E1 的 `Init.WordLength/Parity`、生成 C 和 canonical `initial_line` 一致；运行时 `os_uart_configure` 同表转换。真实目标能力不支持则明确拒绝，不把 8E1 错映成 8B+parity。映射及本地 HAL 证据见[H7 port §7](../ports/stm32h7-clock-binding.md#7-厂商字段对齐示例)。这些是待执行验收，不表示本次运行了生成或板测。

需执行：7/8bit/parity/stop合法配置；DMA TC早于外设TC；DE前后置逻辑分析；RX idle与环wrap；AppLeased跨多周期不覆盖；无Free停止/真实drop计数；RX错误prefix；Configure带未还lease拒绝；Close timeout保持backing直到归还；context drain；cancel partial bytes真实；TCM源bounce/cache哨兵；console内部typed消费且服务FD保留。host验证生命周期/池，H7示波器验证最后位、DE与cache/IRQ。N1同源hosted软件子集已于R6重编57 TU并独立运行PASS；本段完整UART模式/服务、H7外设与板级示波验收仍另证。

UART Submit支持公共BORROW及COPY_TX：COPY_TX在接纳前复制全部TX bytes，成功Submit归还源区间；BORROW直到terminal归还，内部bounce不改变寿命。priority和操作deadline按公共os_submit_options验证。


其余常量全名前缀：parity OS_UART_PARITY_；flow_control OS_UART_FLOW_；rs485_mode OS_UART_RS485_；state OS_UART_STATE_；detail OS_UART_DETAIL_。data_bits/stop_half_bits使用规定数值，不额外枚举。Configure缺IDLE_DETECT时rx_idle_us允许0且不会产生RX_IDLE；声明支持时才接纳正idle。

## 7. typed backend 与实施落点

公开header `include/nuttx/typed/uart.h`，lower `include/nuttx/typed/backend/uart.h`，framework `drivers/typed/uart/`；arch/board实现硬件适配与DE/TC/IRQ，console服务使用公开UART API。注册引用[core03](../core/03-bsp-porting.md)，mapping引用[platform01](../platform/01-memory-master-dma.md)，不复制公共DMA服务。

```c
typedef struct {
  os_abi_header abi;
  os_request_id marker;
  os_epoch report_epoch;
  const uint8_t *pio_tx;
  os_dma_mapping_info dma;
  os_resource_id dma_channel;
  uint32_t length, execution, reserved;
} os_uart_backend_tx_plan;
typedef struct {
  os_abi_header abi;
  os_request_id marker;
  os_result status;
  uint32_t hardware_quiesced, dma_consumed_bytes;
  uint32_t bytes_on_wire, progress_valid;
  uint32_t uart_tc, de_released;
  uint64_t line_complete_ns;
} os_uart_backend_tx_progress;
typedef struct {
  uint32_t slot, capacity;
  uint8_t *pio_rx;
  os_dma_mapping_info dma;
} os_uart_backend_rx_slot;
typedef struct {
  os_abi_header abi;
  uint64_t producer_marker;
  os_epoch report_epoch, config_epoch;
  const os_uart_backend_rx_slot *slots;
  uint32_t slot_count, execution;
  os_resource_id dma_channel;
  uint32_t reserved;
} os_uart_backend_rx_plan;
typedef struct {
  os_abi_header abi;
  uint64_t producer_marker;
  uint32_t slot, valid_bytes, slot_quiesced, idle_end;
  os_uart_rx_error error;
  uint64_t first_timestamp_ns;
  uint32_t timestamp_valid, producer_quiesced;
} os_uart_backend_rx_progress;
typedef struct {
  os_abi_header abi;
  os_result (*describe)(void *context, os_uart_capabilities *out);
  os_result (*configure)(void *context, const os_uart_config *desired, os_uart_config *actual);
  os_result (*start_tx)(void *context, const os_uart_backend_tx_plan *plan);
  os_result (*request_stop_tx)(void *context, os_request_id marker);
  os_result (*query_tx)(void *context, os_request_id marker, os_uart_backend_tx_progress *out);
  os_result (*start_rx)(void *context, const os_uart_backend_rx_plan *plan);
  os_result (*request_stop_rx)(void *context, uint64_t producer_marker);
  os_result (*query_rx)(void *context, uint64_t producer_marker, os_uart_backend_rx_progress *out);
  os_result (*set_break)(void *context, uint64_t duration_ns, os_deadline deadline);
  os_result (*shutdown)(void *context);
} os_uart_backend_ops;
os_result os_uart_backend_register(os_descriptor_id descriptor, const os_uart_backend_ops *ops, void *context);
os_result os_uart_backend_report_tx(os_descriptor_id descriptor, const os_uart_backend_tx_progress *progress);
os_result os_uart_backend_report_rx(os_descriptor_id descriptor, const os_uart_backend_rx_progress *progress);
```

execution PIO=0/IRQ=1/DMA=2（OS_UART_EXEC_）。PIO/IRQ 使用准备好的 CPU 指针，DMA 使用 mapping.bus_address/length 和已租用的 dma_channel；非 DMA 的 mapping/channel 为零，DMA CPU 指针为 NULL。TX marker 为 Request ID，硬件静止前不复用。producer_marker 为框架分配的非零 64 位 RX 接收代，与 TX Request 独立。初始 plan 的槽编号为 0..slot_count-1，每槽 capacity>0。后端只写框架本次交付的 ProducerOwned 槽，各 plan、槽描述和 backing 在对应操作静止前保持有效。已结束的一批可按下述接口接续同代已准备的 DMA 槽；既无初始槽也无接续槽时应停止，随后由框架启动新一代。

RX report.valid_bytes≤capacity，表示该槽从头起连续、已确认有效的字节数。有线路错误时，错误边界位于该前缀之后。后端取走损坏字符，并从有效长度中排除它；无法定位错误时只能报告可以证实的前缀。框架先交付该前缀，再让分隔符组包器丢弃当前候选包，直到识别到下一个完整分隔符。

PIO、IRQ、DMA 的每一代计划均可包含多个空闲槽，DMA 每槽有独立映射。后端先按初始计划顺序使用槽并报告。一次 `slot_quiesced=1` 归还该次交给硬件的槽，`producer_quiesced=1` 表示整代已停止访问。提前停止时，后端也逐一报告尾部已接纳但未使用的槽，有效长度为零。框架确认单槽静止后完成 cache/copyback，RAW 进入 Ready，分隔符模式进入组包器。应用持有的 lease 可跨多代。缺少无损背压能力时，保留接收槽记录实际丢弃的字节数。

支持连续 DMA 的后端可在用完当前批次时调用 `os_uart_backend_take_rx_slot(descriptor, producer_marker, &slot)`。框架在任务上下文为已归还的空闲 backing 准备并提交新 mapping。后台准备完成后，此函数可在 DMA 完成中断中领取一个槽，传回地址、容量和槽号，保持原接收代及 DMA 通道。后续报告使用原 `producer_marker` 和刚领取的槽号；同一物理 backing 只有在此前的完成报告已消费、应用已归还时才可再次领取。无预备槽返回 `OS_PENDING`，正在关闭、改配置或代不匹配时返回 `OS_BUSY`。后端按原路径结算已拿到的槽并报告整代静止。整代结束后，框架释放未交给硬件的预备映射、剩余映射及 DMA 通道。

RX 计划的 config_epoch 保存到 RAW view 或组包起始 epoch。配置冻结前，旧槽按旧 epoch 结算。report_rx 可以在 IRQ 中记录进度，应用只能获取已静止的槽。报告队列满时保存每槽完成事实并停止 producer。

运行中 Configure 先保留 Session 并阻止本端口接纳新收发。RX 静止且其映射已归还后，框架领取 Core 控制 guard 改线。独立的未归还映射仍可阻止控制调用。拒绝或改线失败时恢复原配置和接收。并发 Close 则继续关闭。

TX dma_consumed_bytes不等于bytes_on_wire，uart_tc/de_released为0/1，RS485 OFF的de_released固定1；只有hardware_quiesced且uart_tc且de_released、已全部byte上线路才能成功。line_complete_ns为最后bit与DE后置已完成时刻。即使DMA完成，lower仍监听UART TC再上报；request_stop_tx只意图，最终query/report给真实静止及已知partial。report入口可IRQ，可靠TX存预留Request槽；重复报告去重，不能产生第二terminal。

start_tx立即非OK只允许硬件未启动且无buffer访问；已Public接纳仍形成失败terminal/一次completion，Public拒绝才零callback。start_rx同样拒绝须零访问，否则最终报告producer_quiesced；Close/Configure不能用HAL stop返回代替query证据。configure仅framework已gate并freezeRX、TX空时调用，actual为真正line值，失败由framework调用旧配置并重启旧producer；恢复失败保持Unavailable，不释放backing。set_break可选NULL，其他ops必需。表/context启动注册永久有效，重复ConfigConflict运行替换Busy；查询/configure/shutdown线程上下文，shutdown须TX及RX全部静止；不执行用户callback、allocator或cache。





Backend注册descriptor须存在并匹配family/binding，0无效；registry绑定compiled ops/context，不能由DT指定函数地址。框架在configure/start前取得该descriptor声明的clock/reset/pin/IRQ/DMA等lease并准备buffer，backend.context只保留厂商控制器私有状态及既有硬件基址，不成为新的资源owner。第一个configure负责已供资源控制器的必要硬件初始化，最后shutdown仅停自己控制器，公共provider协调clock/reset。DMA plan每个mapping.report_epoch必须等于plan.report_epoch，dma_channel为已租provider资源ID；PIO/IRQ对应channel为0。struct abi/reserved规则和结果输出仅OS_OK写out，错误详因只使用本family detail。

## 8. DMA / 非DMA一致的完整packet交付

这是UART框架的正式接收契约。lower UART driver只送有序byte/已冻结transport chunk及硬件错误；有限receive assembler在framework中拥有唯一组包状态；上层Shell收到完整packet再解析命令。Shell不看DMA、ring wrap、HAL状态或逐字符IRQ。UART不实现TTY/termios、行编辑、历史、提示符、自动补全、echo/backspace解释或控制键处理；这些字节全是普通payload。也不为UART追加CRC或CAN帧parser。

### 8.1 专业profile与固定编码

`os_uart_open_options.rx_profile`为必填ABI结构，open验证profile完整后才启动RX。mode只有 `OS_UART_RX_RAW_CHUNK=0` 与 `OS_UART_RX_DELIMITED_PACKET=1`。RAW要求delimiter=`OS_UART_DELIMITER_NONE=0`，max_packet_bytes=0，packet_pool_count=0，沿用transport chunk lease；DELIMITED_PACKET要求delimiter为 `OS_UART_DELIMITER_CR=1`、`OS_UART_DELIMITER_LF=2` 或 `OS_UART_DELIMITER_CRLF=3`之一，max_packet_bytes至少terminator长度、且不超过cap.max_packet_bytes，packet_pool_count为2..cap.packet_pool_max_count。该pool数包含最多一个Assembling槽与Ready/AppLeased槽；预算必须静态配置。profile在Session内固定，改变profile需Close/Release再Open，不和line Configure产生第二套共享配置权限。

只有所配置terminator结束packet，终止符原样保留在bytes/length中。CR只认0x0d；LF只认0x0a；CRLF只认连续0x0d,0x0a，不把单CR或单LF结束，CRLF跨任意transport chunk仍只结束一次。选择CR时其后的LF是下一packet的普通payload，选择LF时前面的CR是当前payload；无自动兼容单双终止符、trim、NUL结尾添加或转码。空命令也有一个仅含terminator的完整packet（CR/LF length1，CRLF length2）。CRLF识别保存一个前byte的匹配状态；非LF跟在CR后时CR仍是payload，连续CR正确检测最后CR+LF。没有delimiter的输入永不伪装complete。

RAW cap必选；启用DELIMITED_PACKET须cap.max_packet_bytes>0且packet_pool_max_count≥2，否则Unsupported。不承诺fixed-length/idle-packet或任意protocol parser。profile只定义有限delimiter framing，应用二进制协议使用RAW自行解析。rx_idle_us、DMA半满/满和ring wrap只把transport bytes交assembler，不是DELIMITED_PACKET结束符；PIO轮询逐byte和IRQ模式ISR逐byte均只在各自已配模式内积累，应用不收到逐byte回调。框架按平台配置的TX/RX方式执行DMA/IRQ/PIO，实际能力不支持则拒绝；公开profile、方法及事件与方式无关，不能运行时自动换方式。

### 8.2 完整包事件、精准Acquire与只读lease

`OS_UART_EVENT_RX_PACKET=7`的 `event.data.packet`为 `os_uart_packet_metadata`，字段：packet_id为非零64bit且在Session存活/metadata派发期间不重复；source_device_id为真实UART Device身份；config_epoch为包起始line代次；delivery_mode固定DELIMITED_PACKET；terminator_kind保存该packet组包profile的CR/LF/CRLF固定编码（非NONE），reserved为0；length为包含终止符的完整长度；flags固定 `OS_UART_RX_PACKET_COMPLETE|OS_UART_RX_TERMINATOR_INCLUDED`（0x18），不能带PARTIAL；首byte时间戳只在timestamp_valid=1有效，否则0。source只标硬件来源，不泄漏DMA/PIO路线。metadata只在callback期间借用，保留时复制；它不自动转移packet backing所有权。

callback在dispatcher中调用 `os_uart_acquire_packet(uart, event->data.packet.packet_id, &lease)`，取得后 `os_uart_rx_get_view(lease, &view)`，只把完整 `view.bytes[0..length)`交Shell，结束调用 `os_uart_release_rx(lease)`。Receive/TryReceive也按FIFO取得完整packet。所有取得方式共享唯一Ready→AppLeased转换，不可能同一packet二次取得；另一线程已取得则AcquirePacket返回NotFound，Closing/Removed不接纳新Acquire。订阅不是第二个packet消费者，多个订阅只各收到metadata，应用须指定一个消费方；不广播复制packet backing。metadata可能因并发消费/Close而不再可Acquire，不承诺事件等于自动lease。

每个完整packet在发布Ready时快照其RX_PACKET订阅并预留metadata派发receipt；容量计入pool及订阅上限，无容量则当前已完整包drop-new并立即回Free，不进入等待下一terminator的Discarding，不能发布Ready后静默少交某订阅。每个接纳metadata接收者恰好一次，独立于可合并STATE/RAW通知。Unsubscribe撤出新快照并等待已预留metadata退出；Close排空这些metadata callback，context不能早释放。Receive先取packet也不删已预留metadata，因此callback要处理已取NotFound。此机制不是Request终态、没有新的Request handle。

### 8.3 有界组包、溢出和重同步

packet pool生命周期 `Free→Assembling→Ready→AppLeased→Free`，专用Assembling槽只有CPU assembler写；DMA仅写transport pool，cache完成后内部消费，再释放transport槽。整packet线性连续，可跨DMA chunk，应用不拼碎片。AppLeased packet绝不覆盖；完整Ready未消费也不被drop-old。没有Free packet槽时可用真实RTS/安全RX stop背压；无法无损暂停则丢整个新packet直到下一完整configured terminator恢复边界，不能复用未归还槽。transport槽同样无free时不得circular覆盖。

max_packet_bytes包含terminator。先逐byte更新delimiter匹配再判完整长度：完整packet恰好max合法，超过max则本packet整体失效；如果当前使length超限的byte同时完成configured terminator，立即结算该丢包并回Free，不继续吞下一包；只有当前byte尚未形成terminator才进入Discarding继续识别。此前prefix不交应用，随后确认terminator时回Free/新Assembling。超长输入不存在“截短正常包”。RX byte损坏/未知丢失也进入Discarding，到下一确认terminator才允许新包，不拼接缺字节的命令。不能暂停且不知道丢失byte位置时保守丢当前packet，清除gap之前的CRLF匹配prefix，再按gap后已确认连续bytes重同步；丢失前CR与丢失后LF不能拼成重同步terminator。drop统计不增加假造CRC。

`OS_UART_EVENT_RX_DISCARD=8`与RX_OVERFLOW使用 `os_uart_rx_drop`：reason固定 `OS_UART_DROP_PACKET_TOO_LONG=1`、`OS_UART_DROP_PACKET_POOL_FULL=2`、`OS_UART_DROP_TRANSPORT_LOSS=3`、`OS_UART_DROP_CLOSE_PARTIAL=4`、`OS_UART_DROP_READY_ON_CLOSE=5`、`OS_UART_DROP_RX_ERROR=6`。discarded_bytes/packets为本次聚合的丢弃量；bytes_count_valid/packets_count_valid仅0或1，未知对应计数0；同reason任一未知观察使该计数本次聚合valid=0，不把unknown算已知0。完整扫描到terminator的超长或pool-drop能确知丢了一个packet及所见bytes；硬件overrun无法知道丢byte/packet数时标unknown。不同reason分别有界累计，可合并diagnostic，不把诊断当正常RX_PACKET。未终止packet Close可知当前累积byte数、discarded_packets=1表示一个被取消的组包候选，不声称一条完整命令。

Receive等待超时仅结束该次等待，assembler及未终止bytes保留，后续收到terminator继续生成同包，不发partial callback。首版没有隐式timeout-flush或应用cancel-receive组包API。Close显式停止producer并丢弃最终不完整候选，RX_DISCARD诊断如有订阅应派发退出；未Acquire的Ready包在metadata drain后按READY_ON_CLOSE归还并诊断，已有AppLeased直到应用Release保留；READY_ON_CLOSE等最终diagnostic也须完成最后一次callback drain，成功Close之后零callback。Close成功仍遵守lease及全部callback屏障。line Configure在DELIMITED_PACKET未完成组包/Discarding时Busy，不跨配置时代拼包。

```mermaid
stateDiagram-v2
  Free --> Assembling: 首byte且有packet槽
  Assembling --> Ready: 配置terminator且长度合法
  Assembling --> Discarding: 超长或byte损坏
  Free --> Discarding: 无槽且不能无损背压
  Discarding --> Free: 下一完整terminator
  Ready --> AppLeased: Receive或AcquirePacket
  AppLeased --> Free: ReleaseRx
```

### 8.4 例子、预算与针对性验收

DELIMITED_PACKET+CR：输入 `50 53 0d`（`PS\r`），即使DMA分别给 `[50] [53] [0d]`或PIO三次轮询读取、或IRQ模式三次中断读取，只有收到0d后生成一次RX_PACKET，length3，lease bytes仍为 `50 53 0d`。此前没有 `P→PS`提示、补全或逐字符应用callback。

DELIMITED_PACKET+CRLF：`[50 53 0d]`后硬件IDLE不交包；下一chunk `[0a]`生成一次length4包。`[50 0d 58 0d 0a]`生成完整length5包，内部0d普通payload。LF profile输入 `[50 53 0d 0a]`形成length4包且不trim CR。max_packet_bytes=3且CR模式`PS\r`合法；`PSX\r`整包丢弃，随后`OK\r`独立完整交付。

新增RAM预算为 `packet_pool_count*round_up(max_packet_bytes,CPU_pool_alignment)+packet_meta/receipt_slots+assembler_fixed_state`，加原transport ring、Request与TX bounce；不默认packet pool需要DMA对齐，因为DMA不直接写packet池。明确配置metadata接收者上限，所有槽预留，禁止任务栈大数组。assembler工作O(received_bytes)，最多一次transport→packet copy；长度判断和双byte delimiter有限状态，不引入正则或通用解析器。已有UART TC/DE发送语义保持原契约。

针对性实施验收：同bytes在DMA/IRQ/PIO下完整包序列相同；CR/LF/CRLF所有chunk拆分、CRLF跨wrap/IDLE/halfIRQ；单CR未完成等待Timeout保留；普通backspace/escape/控制键不解释；包长边界与超长丢整包后恢复；多个完整包单chunk依序；pool全AppLeased不覆盖且wholepacket drop计数真实；未知overrun标unknown并重同步；超限byte恰是CR时PSX\r丢一包而OK\r正常；metadata容量不足丢完整包后下一包正常；CR后unknown gap再LF不作为CRLF、需后续完整CRLF恢复；精准packet_id acquire与FIFO竞争只一次；Close partial不交正常packet且lease/context保留；Configure partial Busy与格式epoch分界；Shell只解析wholepacket且不识别执行路线。当前仅详细设计，无实现、构建或DMA/非DMA板测证据。







### 8.5 唯一只读profile与逐包终止符元数据

`os_result os_uart_get_rx_profile(os_uart_session *uart, os_uart_rx_profile *out)`为非阻塞只读Query，输入Session及out非null，调用者先初始化out.abi；仅OS_OK写out，失败不改out，可在dispatcher调用。Open后直到Session销毁，committed rx_profile固定；GetProfile输出该DTO本体，不加入第二份line配置或可变epoch。Closing/Closed但尚未Release的Session仍可查询其固定profile。没有SetProfile接口；改变profile只能Close/Release后重新Open，生成新的实例使用关系。schema/header常量及字段由UART模块唯一拥有。

Shell服务Open后用GetRxProfile确认DELIMITED_PACKET及terminator配置，不自造delimiter参数；但每个旧Ready/AppLeased packet必须用其packet metadata/view里的delivery_mode、terminator_kind和config_epoch解释。terminator_kind CR/LF对应尾1byte，CRLF尾2byte；length必须至少该尾长，尾值必须等于规定byte，驱动已验证完整packet。Shell解析视图可以不包括尾terminator，原始lease bytes及length始终保留，不修改driver payload。RAW view的packet_id=0、terminator_kind=NONE，不能由Shell当完整packet。

UART line Configure可保留旧Ready包，旧包metadata/view仍保留原config_epoch与组包时terminator_kind。Getter不是旧包解释权威，不依据当前actual line或GetState epoch重标旧包；即使未来versionedprofile支持变化，也必须维持逐包profileattributes或明确drain门禁。当前没有该mutation能力。验收增加：GetRxProfile只成功写out；RAW被ShellOpen拒绝；旧Ready包跨line Configure仍用旧epoch和逐包terminator尾长；CR/CRLF packet metadata与view一致且Shell不复制delimiter authority。

Session引用说明：os_uart_release只归还Owned管理引用，唯一规则见[core02](../core/02-device-namespace.md)：非最后管理引用在Open/Closing可归还，最后管理引用只有成功Close后归还，Release不隐式Close。Unknown/typed/interface共同计入管理引用；Request/Subscription/lease内部保活不计管理者，不能借此弃最后Close责任。Unavailable拒绝I/O不禁止非最后管理引用归还，所有Request/Subscription/packet/RX等专业Release屏障保持原契约。


UART平台策略按platform02 §6.1分别给TX/RX固定mode，RX ring与TX buffer均在已选模式内准备；池/通道不足不得切方式，变更需平台switch。


## 实施算法与逐入口覆盖（详细设计交付）

本节为前述契约的实施分解；只规定拟议源码、内部对象与验收，不表示代码或验证已交付。

### D.0 源码落点与接入边界

本轮直接阅读确认现有接入位置为`drivers/serial/serial_io.c` 的uart_xmitchars/uart_recvchars、`drivers/serial/serial_dma.c` 及 `arch/arm/src/stm32h7/stm32_serial.c`。拟议实现文件位于本页既定`drivers/typed/uart/`：`uart_session.c`（line/profile/Drain）、`uart_tx.c`（TX与DE）、`uart_rx.c`（transport/lease）、`uart_packet.c`（delimiter assembler）。公开/后端header沿用本页原路径；SoC-private落点为`modules/ST/soc/stm32/h7/h723/native/typed/`下stm32_uart_typed.c。board仅编译注册胶水与资源描述。未来将family加入`drivers/typed/{Kconfig,Make.defs,CMakeLists.txt}`并并入`drivers/libdrivers`；不在本轮创建这些文件。旧字符/网络/块驱动不得与typed adapter同时拥有同一控制器IRQ、DMA和reset；编译选择/实例绑定在资源注册前拒绝重复owner。可复用寄存器辅助逻辑，不能将旧阻塞方法的返回值直接当异步quiesce。

### D.1 内部存储、执行线程与锁

下列为实现私有字段和过程标签，不增加公开 ABI、另一套 Request 状态机或配置接口。每实例拥有 `gate`（core 的 Session/config/control gate）、配置/generation快照、待执行索引队列与active索引；每请求扩展保存owned描述、当前步骤、已确认进度、停止意图、首个业务失败、cleanup失败及映射/父请求引用。可靠完成使用core接纳时预留的result/receipt，不经过可丢事件队列。所有计数由产品profile给出正的上限；请求/描述/receipt先预留，硬件buffer/channel在Prepared之前备齐。无空request/receipt/描述槽为NoMemory，独占配置或正在恢复冲突为Busy；已接纳后的prepare资源失败走唯一失败terminal。无无界heap扩容、每设备新线程或栈上持久plan。

锁顺序：先以core入口取得短引用及gate许可，随后释放registry锁；需要同时持锁时只能 `family gate → request短锁 → ingress短锁`。ISR仅持ingress短锁写预留事实，释放后唤醒共享worker；worker先取走事实再取gate，绝不反向嵌套。调用backend、父typed API、buffer服务、Wait/WaitCallbacks、callback以及任何可睡眠动作前释放上述短锁；用generation、控制guard和忙标志保留操作权，返回后重新校验。配置、恢复、break等控制均进入core control guard；Close看到同一个活跃控制计数，不另计一份。应用callback由dispatcher无family锁调用。

### D.2 可复用执行过程与线性化点

这些过程均落入本页指定的family文件；`R`为core Request，`G`为core control guard。

```text
D-OPEN: 验证路径/ABI/options → core factory解析descriptor并取得引用
        → 核对family/binding/权限、预留session及专业pool
        → 读取已验证cap/config快照 → gate内发布Open；失败逆序归还、out=NULL；尚未安全归还的硬件、DMA、producer或相关资源按[core02 §9.2](../core/02-device-namespace.md)保留未发布Session及引用至真实归还。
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
| `os_uart_open` | D-OPEN | A/D |
| `os_uart_get_capabilities` | D-QUERY | A/D |
| `os_uart_get_rx_profile` | D-QUERY | A/D |
| `os_uart_configure` | D-CONFIG → D.4专业空闲/配置屏障 | A/D |
| `os_uart_get_state` | D-QUERY | A/D |
| `os_uart_send` | D-SYNC → D.4专业操作 | A/B/C/E |
| `os_uart_submit` | D-SUBMIT → D.4专业操作 | A/B/C/E |
| `os_uart_request_get_result` | D-QUERY | A/D |
| `os_uart_receive` | D.4 ACQUIRE（等待Ready，deadline只终止本次等待） | A/B/C/E |
| `os_uart_try_receive` | D.4 ACQUIRE（无Ready为Pending） | A/B/C/E |
| `os_uart_acquire_packet` | D.4 ACQUIRE（按id） | A/B/C/E |
| `os_uart_rx_get_view` | D-QUERY（lease拥有的固定view） | A/D |
| `os_uart_release_rx` | D.4 RELEASE_RX | A/B/C/E |
| `os_uart_subscribe` | D-SUBSCRIBE → 专业事件路径 | A/B/C/E |
| `os_uart_drain` | D.4 DRAIN | A/B/C/E |
| `os_uart_set_break` | D.4 BREAK | A/B/C/E |
| `os_uart_close` | D-CLOSE → D.4专业producer/父链屏障 | A/B/C/E |
| `os_uart_release` | D-RELEASE | A/B/C/E |
| `os_uart_backend_register` | D-REGISTER | A/D |
| `os_uart_backend_report_tx` | D-FINISH ingress → D.4专业事实处理 | A/B/C/E |
| `os_uart_backend_report_rx` | D.4 RX/ASSEMBLE | A/B/C/E |
| backend `ops.describe` | D-OPEN/D-REGISTER 能力快照校验 | B/D/E |
| backend `ops.configure` | D-CONFIG专业配置应用/观察 | B/D/E |
| backend `ops.start_tx` | D.4 TX | B/D/E |
| backend `ops.request_stop_tx` | D-FINISH/TX停止意图 | B/D/E |
| backend `ops.query_tx` | D-FINISH/TX真实TC/DE/quiesce | B/D/E |
| backend `ops.start_rx` | D.4 RX只交Free槽 | B/D/E |
| backend `ops.request_stop_rx` | D-CLOSE/D-CONFIG producer停止意图 | B/D/E |
| backend `ops.query_rx` | D.4 RX槽/producer真实静止 | B/D/E |
| backend `ops.set_break` | D.4 BREAK | B/D/E |
| backend `ops.shutdown` | D-CLOSE全部专业屏障后停止自身硬件 | B/D/E |

### D.4 UART TX、RX及CRLF逐byte算法

TX队列保存单调接纳序号，Drain只取调用时watermark。RX transport槽和packet槽是两个pool；每槽记录owner状态、producer_marker/epoch、有效长度；packet附非零id、首byte时间戳、terminator及receipt索引。profile固定；packet metadata不持有第二份数据副本。

```text
TX: D-SUBMIT → 若RS485停RX并确认 → assert DE/setup → start_tx
 → DMA耗尽后仍等UART TC及DE hold/release → quiesce → D-FINISH → 恢复RX。
RX: start_rx只交Free槽 → report slot_quiesced → cache/copyback
 → RAW: 发布Ready chunk；DELIMITED: 交assembler逐byte扫描并及时归还transport槽。
ASSEMBLE(byte): 先按配置更新delimiter状态（CRLF: prevCR && byte==LF）
 → 有Assembling槽则追加；长度恰max且此byte终止则合法
 → 超长/错误/无槽且不能无损暂停：候选失效并进入Discarding
 → 若本byte已形成终止：本丢包就此结算并清匹配；否则持续丢到下一完整终止
 → 合法终止：一次预留全部metadata receipts；无容量整包drop-new
 → 有容量则gate内Assembling→Ready并发布packet_id（可Acquire点）。
ACQUIRE: gate内按FIFO或id找Ready → 唯一Ready→AppLeased → 返回只读lease。
RELEASE_RX: 校验lease owner → AppLeased→Free → 唤醒producer/assembler。
DRAIN: gate内取accepted_seq → 等<=watermark物理结算 → 返回该范围首失败或OK。
BREAK: owner+能力+TX空 → control guard → lower set_break
       → deadline触发停止但等真实break释放才退出。
```

CRLF的prevCR在跨chunk时保留；未知gap时清零，因此gap前CR+gap后LF不能被当终止。Discarding也更新同一delimiter状态；连续CR以最后一个CR匹配。Receive超时不改变assembler；pool压力先实际RTS/安全停RX，不可暂停则按上述整包丢弃，不能覆盖AppLeased。Close停止producer→丢partial→drain metadata→丢未Acquire Ready→最后诊断drain→等AppLeased归还。GetView/ReleaseRx在Closing仍可用。Configure先检查无TX/AppLeased、freeze producer后复查partial/Discarding；有partial则重启旧producer返回Busy，成功才给下一producer新epoch。

附加验收：输入CR/CRLF各跨所有chunk切分、连续CR、仅terminator空包、恰max/超max终止byte；`ABCDE\rOK\r` max5只丢首包；unknown gap打断CRLF；packet pool与metadata pool分别满；Receive和精准Acquire竞争同id仅一次；旧Ready包跨Configure不改epoch；DMA TC早于TC/DE不成功；Drain后续Submit不延长watermark；持AppLeased使Close超时且内容稳定。

### D.5 确定验收（交付后执行；本轮未执行）

- **A 接纳/输出**：逐一调用D.3每入口的合法输入与不合法ABI/范围/权限；正常返回对应快照/操作结果，不合法输入不改查询out、不启动硬件；Submit拒绝out为空、零callback。填满各pool后再调用，核对NoMemory/Busy及全部原记录不变。
- **B 正常/失败进度**：D.4正常序列逐步注入报告；在每个硬件/父步骤之前拒绝、步骤中失败、步骤后失败，分别核对已确认前缀、未知范围和未触及尾部；TX成功必须满足本family线路/持久边界。RX用尾部哨兵检查仅有效区可见。
- **C 竞争/关闭**：在接纳前、排队、start、最终IRQ、copyback、callback运行中分别注入Cancel、deadline、Close、移除；接纳后仅一个terminal/每receipt一次，拒绝零callback。故意保持callback/lease/父请求不drain使Close超时，确认backing/context未释放；解除阻塞后重复Close成功。
- **D 配置/查询/注册**：两owner竞争、配置与Submit/Close并发、实际配置观察失配、恢复失败；失败不发布假Ready/新epoch，读接口仍返回最后合法或明确Unavailable快照。重复注册/错family/缺op拒绝；控制guard留到真实静止。
- **E 下层契约与资源**：为D.3每个backend op/report分别验证正常、立即拒绝、重复报告/旧marker、无静止证据四路径；固定DMA下用不可达buffer、bounce耗尽、channel忙验证明确失败/等待且零PIO fallback。ISR入口不分配、不回调，可靠完成槽满时不丢已接纳终态。
