# Display：模式、Surface与扫描输出

Contract version：1.0。状态：产品设计候选，尚未批准实施。

Present完成与Surface backing归还属于不同阶段，不允许显示DMA仍扫描时CPU改写。

## Host具名endpoint到本专业的映射

公共Host签名及resource选择唯一归[Host §2/§4/§9.2](../tooling/01-host-platform-config-compiler.md)，本页只拥有专业输入/运行算法/能力与生命周期，不复制公共C#类型或root登记表。以下是全资源覆盖边界，不表示全部芯片/器件已支持；实际instance没有的资源不虚构：

Named display/panel Enable with owner mode and supported presentation policy.

C/R/P/V/S/I/D/M+B panel/data/control bus/backlight/component timing.

Pixel-clock/source/timing/bus width/buffer reachability; current surface/pointer is runtime, not saved config.

Board只编写实际PCB/部件/source/线路与允许profile，产品Enable只记录该专业的合法业务选项，enabled集合才展开并合并完整共享闭包。配置字段分immutable fact、Board/package选择、product/runtime专业选项；变更phase由原owner规定。已批准ROOT/NESTED/NONE/runtime-only分类仍以[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)及本页默认recipe为准，不因Host endpoint存在创造新root或假adapter。Load纯验证；activation按实际reset/power/clock/pins/IRQ/DMA顺序prepare/apply/Observe，IRQ仅backend准备好后unmask。运行/重配/stop仍遵本页及core的实际quiesce、失败保留与反序释放，不允许HAL_OK代替Ready。

## 默认profile与GenericOpen初始化

分类与canonical投影见[platform02 §3.5.2](../platform/02-device-tree-dynamic-config.md)，本页拥有专业验证及初始化recipe。本接口 profile为NONE；不安装算法/操作默认。

NONE，所选panel包验证模式列表/timing；Open只观察或按原显式mode控制使用已声明mode，不能构造隐式framebuffer/present。

安装配置与执行运行操作分开；Query不重复初始化。全部必需默认/连接/transport/资源和配额须发布前验证完毕，不能以全零options试开，或在缺容量时静默补值。

## 类型与API

引用公共ABI及生命周期；默认独占display配置会话。plane/blend能力为可选扩展，首版一primary plane、完整帧present。

```c
typedef struct os_display_session os_display_session;
typedef struct os_surface_lease os_surface_lease;
typedef struct {
  os_abi_header abi;
  uint32_t format_mask;
  uint32_t max_width_pixels;
  uint32_t max_height_pixels;
  uint32_t surface_pool_count;
} os_display_caps;
typedef struct {
  uint32_t mode_id;
  uint32_t width_pixels;
  uint32_t height_pixels;
  uint32_t refresh_millihz;
  uint32_t pixel_clock_hz;
} os_display_mode;
typedef struct {
  os_abi_header abi;
  uint32_t width_pixels;
  uint32_t height_pixels;
  uint32_t format;
  uint32_t minimum_stride_bytes;
} os_surface_desc;
typedef struct {
  uint8_t *pixels;
  uint32_t length_bytes;
  uint32_t stride_bytes;
  uint32_t width_pixels;
  uint32_t height_pixels;
  uint32_t format;
} os_surface_view;
typedef struct {
  os_abi_header abi;
  uint32_t mode;
  uint32_t reserved;
} os_present_options;
typedef struct {
  os_completion_header completion;
  uint64_t latched_monotonic_ns;
  uint64_t vsync_sequence;
} os_present_result;
typedef void (*os_display_completion)(void *context, os_request_id id,
  const os_present_result *result);
os_result os_display_open(const char *path, uint32_t open_flags,
  os_display_session **out);
os_result os_display_get_caps(os_display_session *display, os_display_caps *out);
os_result os_display_get_modes(os_display_session *display,
  os_display_mode *modes, uint32_t capacity, uint32_t *out_count);
os_result os_display_set_mode(os_display_session *display, uint32_t mode_id,
  os_deadline deadline);
os_result os_display_create_surface(os_display_session *display,
  const os_surface_desc *desc, os_surface_lease **out);
os_result os_display_map_surface(os_surface_lease *surface, os_surface_view *out);
os_result os_display_unmap_surface(os_surface_lease *surface);
os_result os_display_present(os_display_session *display, os_surface_lease *surface,
  const os_present_options *present, const os_submit_options *options,
  os_display_completion completion, void *context, os_request **out);
os_result os_display_request_get_result(os_request *request, os_present_result *out);
os_result os_display_wait_surface_idle(os_surface_lease *surface, os_deadline deadline);
os_result os_display_release_surface(os_surface_lease *surface);
os_result os_display_stop(os_display_session *display, os_deadline deadline);
os_result os_display_close(os_display_session *display, os_deadline deadline);
os_result os_display_release(os_display_session *display);
```

format1 RGB565 little-endian（2byte/pixel）、2 XRGB8888（4byte/pixel，内存B,G,R,X）、3 ARGB8888（B,G,R,A）；mask bit0..2。基线不隐式转换格式。width/height≥1，stride≥width×pixelbytes并满足实际对齐，length=stride×height用checked计算。pixels只Map成功至Unmap期间可写；Unmap结束CPUview，确保cache准备可在Present前进行。禁止映射计数>1，重复map Busy。

present mode=0 NEXT_VSYNC，1 IMMEDIATE仅caps扩展明确支持时启用；reserved0。DISPLAY detail1 underrun、2 sync failure、3 invalid surface；operation1 present。ModeID非0，刷新单位毫Hz，时钟Hz为实际可实现mode。GetModes容量不足返回NoMemory并写out_count=所需数，不写部分mode，查询capacity0/modesnull允许。

## 双阶段所有权

CreateSurface从scanout-safe池分配，调用者持有lease到Release。Present只接受已Unmap且尺寸/format匹配的surface。普通Submit buffer_policy必须Borrow，此处没有裸TX copy。接纳成功使surface不可Map/Release直到扫描停止；Present terminal OK表示新surface在目标vsync被控制器latch，结果时间戳/sequence此时有效，**并不表示surface已不再被硬件读取**。旧surface在硬件确认不再扫描后进入Idle，WaitSurfaceIdle才可重新Map或Release。没有后续Present的当前surface需Stop才会Idle。失败Present若未latch原surface可立即Idle；已latch但出错先停止scanout后归还。

Request terminal结束该请求描述借用，但独立surface scanout lease继续由display持有，这是显式长期lease而非虚报公共buffer flags。Cancel只能取消尚未latch切换；已latch请求终态不变，停止显示需Stop。latched时间字段只在OK有效，失败时0。Close先Stop、drain completion，再等用户Release全部surface；Closing仍允许Unmap/Release。等待超时backing不早释放，不因Request已完成而释放正在扫描的内存。

```mermaid
stateDiagram-v2
  Idle --> CPUMap: Map
  CPUMap --> Idle: Unmap
  Idle --> Pending: Present接纳
  Pending --> Scanning: latch与Request terminal
  Scanning --> Idle: 被替换或Stop且硬件确认
  Idle --> Released: Release
```

## DT与厂商

binding `os,display-v1`：controller、panel引用、clock/reset/pin/IRQ/power、scanout master route、surface pool、mode表、bus-format。panel timing为hactive/vactive及front/back porch/sync（pixel/line整数）、pixel-clock-Hz、sync polarity、enable/backlight resource；生成合法total和mode，不重复寄存器定义。实际clock必须满足时序；外部SDRAM未Ready不得分配surface。重配需Stop和surface leases归还，不能重新初始化仍作为CPUheap使用的RAM。

BSP执行latch/vsync/scanout stop，框架管理surface、缓存、队列与完成；显示硬件仍可能underrun，不能靠薄HAL返回OK声称frame完整。预算至少两surface才可双缓冲但产品可只配一张并显式Stop再绘制；不默认堆无限surface。

## 验收

- Present terminal后当前surface仍Map/Release Busy，替换或Stop后可复用。
- stride乘法、format/mode不匹配、cache哨兵及SDRAM未ready拒绝。
- vsync时刻实际latch与completion关联，取消竞争无重复terminal。
- Close Timeout保留未归还surface；callback drain与lease归还分别证明。

## 实施落点与专业 Backend 契约

拟定头为 `include/nuttx/typed/display.h` 与 `include/nuttx/typed/backend/display.h`；框架实现 `drivers/typed/display/`；芯片实际操作放 `arch/<arch>/<chip>/typed/`，板级资源实例和连接放board目录。这里只规定契约，尚未创建这些源码。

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
  os_display_mode mode;
  uint32_t format;
  uint32_t stride_bytes;
  uint64_t surface_marker;
} os_display_backend_plan;
 typedef struct {
  os_request_id marker;
  os_result status;
  uint64_t completed_units;
  uint64_t uncertain_units;
  uint32_t notice_kind;
  uint32_t unit_kind;
  uint64_t buffer_marker;
  uint64_t sequence;
  uint64_t monotonic_ns;
} os_display_backend_notice;
 typedef struct {
  os_abi_header abi;
  os_result (*describe)(void *context, os_display_caps *out);
  os_result (*initialize)(void *context, os_descriptor_id descriptor);
  os_result (*start)(void *context, const os_display_backend_plan *plan);
  os_result (*request_stop)(void *context, os_request_id marker);
  os_result (*set_mode)(void *context, const os_display_mode *mode);
  os_result (*stop_scanout)(void *context);
  os_result (*shutdown)(void *context);
} os_display_backend_ops;
 os_result os_display_backend_register(os_descriptor_id descriptor,
  const os_display_backend_ops *ops, void *context);
 os_result os_display_backend_report(os_descriptor_id descriptor,
  const os_display_backend_notice *notice);
```

ops/context注册后保持有效至实例关闭、所有IRQ与报告drain及解绑。initialize消费已规范化descriptor ID，资源lease已由框架取得，不在backend重新解析DT。Start立即接纳或拒绝，不等待操作完成；失败须确认硬件从未访问payload，若已开始则必须走接纳/报告/停止契约。plan和有界packet表由框架保存到quiesce，后端不能保存caller临时描述指针。route=1 PIO、2 IRQ、3 DMA；direction=0无数据、1 TX、2 RX。PIO/IRQ使用cpu_bytes，DMA仅使用平台owner的os_dma_mapping_info中bus_address/length/master/path，dma字段非DMA时为零，不能把bus address强转CPU指针。report_epoch必须等于准备时现役报告，旧epoch禁止启动。

notice_kind=1 progress、2 operation-complete、3 hardware-quiesced；每个marker的累计进度单调且不超计划范围。Complete只提供业务完成证据，归还buffer仍需该buffer相关bus master/IRQ已经quiesced；可在一次实际硬件停止后依次上报两种notice，不能把HAL OK等同quiesce。request_stop OK仅接纳停止意图，必须报告quiesce；不支持立即abort也要在自然完成后报告。ISR report只写有界预留记录，不分配堆、不cache操作、不调用应用。框架拥有cache/copy-back、结果仲裁和唯一terminal，backend不销毁Request或lease。

Backend notice的unit_kind与本家族公共完成单位对应：SDMMC/block为完整block（1）；MTD为byte（1）或erase-block（2）；Ethernet为完整packet（1）；USB为byte（1）且iso各包另按plan packet表保留；Display为latch（1）或surface-idle（2）；Camera为完整frame（1）；Audio为完整sample-frame（1）。不可证实的进度不捏造。Display latch notice不能生成surface-idle；Camera/Audio一循环只能把已实际停止访问的buffer移交lease，producer用新的Free buffer重新start，避免持续DMA覆盖交付数据。

输出规则：能力输出由调用者提供abi容量/major；版本不符不改输出。专业typed Request GetResult校验公共family_operation，方法OK时交付terminal，其状态位于completion.result；Pending/Timeout保持out不变。同步数据操作交付完整terminal时返回该terminal结果，out.completion.result与其一致；同步参数/能力/接纳前失败遵循公共唯一权威：有效且版本兼容的专业out初始化为completion.request_id=0、completion.result=本次错误、所有有效量/lease为0或NULL，不保留上次进度；out自身指针/容量/版本不合法时不得写入。typed查询Pending/Timeout及其他方法失败仍保持out不变。Close与Release沿公共语义，查询不等待IRQ；阻塞方法仅线程上下文，callback只用非阻塞Submit/query/归还lease。

配置/enable/reset/halt等backend control hook由框架线程在资源与状态验证后调用，bool参数0/1；Busy保留现役状态，失败不得假装已配置。control hook OK只表示控制动作已完成；reset/stop若需要等待硬件静止，以专业report证明才通过生命周期屏障。禁用不主动回收AppLease。shutdown仅在所有plan、IRQ、callback和lease不再访问该实例后调用。describe/get_geometry只返回真实能力，不修改硬件；报告与DT冲突时不进入Ready。

持续producer使用框架内部有界operation marker，不要求为每帧分配应用Request。buffer_marker为frame/period/surface的独立非零64位标识，未归还backing期间不复用；sequence单调计数，monotonic_ns单位ns。Display latch报告携带surface_marker和vsync sequence；旧surface-idle报告按buffer_marker关联而不依赖已经Release的Present Request。Camera frame和Audio period报告携带buffer_marker/sequence及捕获起点时间。报告只借用调用期间的结构，框架复制到预留槽位；相同buffer generation的后续ready/idle不得重复交付lease。

## 详细实施规格：surface 与 scanout 的两条寿命

现有 `drivers/video/fb.c`、`include/nuttx/video/fb.h` 以及 `arch/arm/src/stm32h7/stm32_ltdc.c` 是 framebuffer/扫描控制迁移点。拟议 `drivers/typed/display/display.c` 管公开方法与 mode，`surface.c` 管 pool/map/scanout，`display_internal.h` 定义内部记录；typed display 不同时注册旧 framebuffer 硬件入口。同一 LTDC 只由 typed backend 占用，原渲染者迁移成 Map/Unmap/Present 调用者。公共头沿本章，不增加第二套 frame API。

Device 保存 current_surface、pending FIFO、mode、vsync sequence、Stopping 标志。Surface slot 保存 index/generation、capacity/geometry、Idle/CPUMap/Pending/Scanning、map owner、surface_marker、scanout mapping 引用、idle waiter；Present Request 只存 marker→surface 关联和 latch 结果。即使 Request Release，surface 记录及 scanout mapping 继续存在，直到该 surface 的 idle 证据。slot 的状态变化在一个 display gate；不另加 surface mutex，避免 WaitIdle 与 Close 反序锁。registry 引用在 gate 前；backend/cache/provider 调用和 wait/callback 全在 gate 外，用 core control guard/记录引用防止释放。

profile 给定 surface 数 S、最大 stride Hs、最大 height H、pending present 数 P、core request 数 Q。要求 S>=1、P<=min(S,Q)，每槽容量 align_up(Hs*H,平台对齐)，payload=S*该容量；CreateSurface 检查 desc 可在固定槽容纳，不动态扩池。S=1 时必须 Stop→Map→Unmap→Present；不假装支持连续双缓冲。Present FIFO 满 Busy 保留 surface Idle；Create 无 Free 槽 NoMemory；Map 已映射/正在扫描 Busy。固定 scanout route 不支持时拒绝 mode/实例，不自动 CPU blit 或格式转换。

| Public 方法（os_display_，surface 方法亦见本章原名） | 实施路径 | backend |
|---|---|---|
| open/get_caps/get_modes | core open，能力与 mode 固定副本 | describe/initialize；mode 表来自规范平台描述 |
| set_mode | control guard，Stop 且无旧 surface lease→配置 mode→发布 | set_mode |
| create_surface/map_surface/unmap_surface | 分配槽→CPUMap→Idle，Unmap 结束 CPU 访问 | 无；cache 在平台 prepare |
| present/request_get_result | 预留 request、独立 scanout 引用→Pending→真实 latch terminal | start/report |
| wait_surface_idle | 等 surface 自身 Idle，不等 Request terminal 代替 | surface-idle report 唤醒 |
| release_surface | 仅 Idle、未 map 时归还槽 | 无 |
| stop | 接纳屏障、取消 pending、停当前扫描，全部 surface idle 后返回 | request_stop/stop_scanout |
| close/release | Stop→drain→等所有 lease 归还→关闭 | shutdown |
| backend_register/report | 注册、复制 latch/idle 事实，buffer_marker 定位 | 不推断 DMA TC 为 idle |

Present 执行顺序：锁内验证 Idle 和 mode/generation→预留公共 Request/可靠派发→平台 prepare 唯一 scanout mapping→start→成功接纳 Pending。接纳前失败释放预留资源，surface 仍 Idle；start 已访问硬件后必须按已接纳报告。latch 报告只把 Pending→Scanning 和写 present 结果；旧 current_surface 留在 Scanning，直到旧 buffer_marker 的 idle 证明到达。之后平台 finish 旧 mapping，旧 Surface→Idle 并唤醒 waiter。新 surface 的 mapping 此时保持。取消尚未 latch 的请求须停止 pending 硬件并收到静止后才能 Idle；latch 已提交则取消不倒退结果，停止扫描使用 Stop。

Stop 关闭扫描并等待所有 surface 的真实 idle，不能只有新 Present 的 request_stop。无 request 的当前扫描由 backend 的控制停机 hook 停止，control guard 在后端不再扫描/报告该对象之后归还；任何不能证明静止的错误保持 Stopping/backing。Close 等应用 Unmap/Release，超时留 Closing；CPUMap 的 view 不因 Close 请求失效。

| 验收序列（未运行） | 必须观察 |
|---|---|
| A latch，A Request Release，B latch，A idle | A 在 idle 前 Map Busy，之后可 Map；A Request 释放不影响 A idle 关联 |
| 单 surface 持续扫描 | WaitIdle 到期，不擅自停止；Stop 后可复用 |
| pending cancel 与 latch 同时到达 | 一个请求终态；若真实已 latch 保留扫描引用，不能提前归池 |
| underrun/Stop Timeout | 不宣称 frame 完整；所有仍被扫描的 buffer 保留 |
| Close 与已映射 surface | backing 有效，Unmap/Release 后且 callback drain 才 Close OK |

### 公共实现约束与交接

本章内部记录不是新增 ABI。所有配置/enable/disable/stop 控制统一进入 `core/05-request-event-lifecycle.md` 的 control guard；公开 Request、Subscription、结果及可靠派发槽复用 core，不实现第二套终态/关闭计数。每个在途 plan 使用 core 已预留 report/completion 槽；progress 可合并，operation-complete/quiesced 不能被提示事件挤掉。产品预算在 Host profile 归一化后确定，以上字母是预算量说明而非新增配置字段；生成工具将其映射到平台描述已有 pool/capacity 配置。缺少必需容量或硬件能力时拒绝实例 Ready，不在运行时猜默认值。

拟议家族目录由 `drivers/typed/Kconfig`、`drivers/typed/Make.defs`、`drivers/typed/CMakeLists.txt` 接入既有 drivers/libdrivers；SoC 首板后端在 `modules/soc/st/stm32/h7/h723/native/typed/`，公共 header 保持 chip-neutral。实施验收用例落于 `nuttx/tests/typed/` 的 Host C 契约检查及 `apps/testing/typed/` 的 MCU 场景；上表只定义输入序列和预期，不代表已实现或已运行。Close/停止超时、报告与取消竞争、lease 最后归还均须用确定性后端控制时间点，再由板级证据证明真实 DMA/线路/扫描静止。
