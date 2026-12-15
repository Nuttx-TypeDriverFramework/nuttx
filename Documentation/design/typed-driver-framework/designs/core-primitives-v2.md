# Wave 1：`core/` 共用原语 + `surface` + `waitset` 第一性原理架构重构规范（v2.2 — Gate A 终审定稿）

> **文档状态**：Gate A 终审定稿（首轮 `2 P0 / 10 P1 / 18 P2 / 12 P3` 与 v2.1 复审 `1 P1 / 3 P2 / 3 P3` 全部 100% 闭环，零妥协 Delete-First）  
> **目标路径**：`nuttx/Documentation/design/typed-driver-framework/designs/core-primitives-v2.md`  
> **对齐基线**：
> - [PRODUCT-ARCHITECTURE.md](../PRODUCT-ARCHITECTURE.md)（#1 权威总纲，Gate 1–8，§5.9 低频控制面有界纯元数据动态分配）
> - [v2-requirements.md](../v2-requirements.md)（DEC-1 至 DEC-17，ADR-005 全可缓存内存 + 内核全托管 DMA）
> - [nuttx/AGENTS.md](../../../../AGENTS.md)（逻辑 `#include <...>`、零 `../`、零裸 `void*`、零向后兼容、最小化侵入上游）
> - [usb-dev-v3.md](usb-dev-v3.md)（Wave 0 `usb_dev` v3 已达 9.7/10；统一 `os_typed_waiter` + `os_typed_drain_*` 零适配复用）  
> **目标分数**：`core` `6.7 → 9.7+`、`surface` `9.1 → 9.7+`、`waitset` `7.1 → 9.7+`  
> **Wave 1 净瘦身**：`core/` + `surface` + `waitset` + `dma_topology.c` 去重净删 **~2,250 LOC**（`6,831 → ~4,634 LOC` 外加 `dma_topology.c` −55 LOC），并为 Waves 2–6 提供全部正交基座（全框架累计净删 **> 22,000 LOC**）。

---

## 1. 一句话架构命题与根因诊断

### 1.1 一句话命题

用 **1 个无冗余 `harvested` 位的栈上等待者 `os_typed_waiter`（零共享 `quiesce_sem` / 零 `posting` / 零 100 us 轮询）+ 1 个 8 B 排干引用门 `os_typed_drain_ref`（`os_typed_drain_*`）+ 1 个 4 态 `os_typed_session` 枚举 + 1 个 O(1) 公平 `os_typed_fifo_gate`（合并 `hw_queue`）+ 2 个按需编译的高阶生命周期引擎（`multi_session` → `shared_bus`）**，一次性根除 5 轮红队并发补丁在 `core/` 与 26 个驱动族间留下的结构性债；同步将 `surface.c` 收口至单一描述符校验真相源并精确修复 `WRITE_DISCARD` 仅在 `H ≠ ∅` 跳过 `INVALIDATE` 时的裁剪漏洞（**完整保住 LVGL v9 `H == ∅` 50× 加速契约**），将 `waitset.c` 去重并通过**显式字面量签名 + 私有宏体收敛**将 `waitset_adapters.h` 从 **2,219 行压至 ~410 行（−81.5%）**，经 `generate_typed_api_index.parse_header()` 实测 **0 漂移、0 Python 改动**。

### 1.2 现行实现（实码 grounded）的 7 大病根

| 编号 | 病根 | 实码证据 | 严重度 / 影响 |
|---|---|---|---|
| **R1** | **三套不兼容 Quiesce 机制并存** | `core.c` 同时存在：① `session.quiesce_sem` + `uint16_t quiesce_posting` + `uint8_t quiesce_waiters` + `100 us` 退避（`L307-315, L912`）；② `listener_slot.quiesce_sem` + `_Atomic uint32_t notify_inflight`（含 CAS 下溢循环 `L1171-1182`）+ `100 us` 退避（`L1368, L1414`）；③ `watcher_list` 栈上 `os_typed_watcher_waiter`（`L1460-1627`，天然零 `posting`/零轮询）。全仓残留 **44 处** `os_typed_sleep_us(100u/1000u)` 轮询（分布于 18 个 `.c` 文件）。 | 架构分裂、高延迟轮询、post-after-destroy 风险 |
| **R2** | **32 组合重叠 Session 状态 + 裸字段篡改** | `core/internal.h:121-138` 用 `open` + `closing` + 3-bit `close_flags`（`OPEN_ACTIVE`/`CLOSE_ACTIVE`/`FORCE_RESET`）编码 4 个相位与 1 个复位位。5 族（`adc.c:326`、`adc_stream.c:624`、`can.c:1246`、`gpio.c:832`、`pwm.c:311`）绕过 `begin_open` 手写 `active_ops = 1u` 并**直接清零 `priv->session.quiesce_waiters = 0u`**；`gpio.c:1030` 回滚期制造 `closing=false && CLOSE_ACTIVE=1` 非法混合态。 | **P1 × 2**、**P2**（`adc.c:134` `abort()` 撞 `open()`） |
| **R3** | **注册表解锁再锁竞态 + 15 份监听器/重置拷贝** | `pwm.c:68`、`adc.c:74`、`adc_stream.c:102`、`gpio.c:240`、`dac.c:94`、`can.c:161` 调 `find_dev_by_slot` 解锁 `reg.lock` 后再锁 `session.lock`；`core.c:324-333` `os_typed_session_destroy()` 锁外清零 `slot`/`close_flags`；14–15 族各自拷贝 `*_drain_listener_on_teardown()`（~59L × 15）与两段式 `*_family_reset()`（~140L × 15）；11 个冗余 `registered`/`resetting` 影子布尔；`timer`/`wdt` 自造 `lifecycle_inflight` 与死分支（`wdt.c:121`、`timer.c:190`）。 | **P2**（Host 并发竞态）+ ~2,100 LOC 拷贝 |
| **R4** | **7 份 `poster_claiming` FIFO 队列拷贝 + 锁内 `nxsem_init`** | `mtd.c:25`、`spi.c:34`、`i2c.c:34`、`block.c:16`、`can.c:325`、`gfx2d.c:56`、`jpeg.c:46` 各自手写同一套 FIFO 准入队列；`can.c:326,494,628,703`、`gfx2d.c:385`、`jpeg.c:366` 在 `spin_lock_irqsave` 内调 `nxsem_init()`。 | **P2/P3** + ~1,300 LOC 拷贝 |
| **R5** | **5 族多会话 verbatim 克隆 + `spi`/`i2c` 64.5% 孪生克隆** | `crc`/`rng`/`gfx2d`/`jpeg`/`rtc` 拷贝 ~4,637 LOC，共享 Phase-B 伪 `OS_OK` 漏清 `!cw.poster_claiming`（`crc.c:449` 等）与 65,536 次关中断 `O(N^2)` ID 扫描（`rtc.c:1278` 无界 `do..while`）；`rtc.c:1457-1579` 持 `lifecycle_lock` 阻塞等待；`spi.c` vs `i2c.c` 重合 859/1,331 行（64.5%），共享死字段 `xfer_launching_step` 与 `open_device` 未复检 `registered`（`spi.c:1107`、`i2c.c:1112`）。 | **P2 × 3** + ~6,300 LOC 拷贝 |
| **R6** | **链接桩缺失 + 杂项核心缺陷** | `core/internal.h:347` `os_dma_validate_cpu_span_access()` 缺 `!CONFIG_OS_DMA` 桩；`core.c:814,850` 死 `wake` 块；死函数 `os_typed_session_try_open`（0 生产调用）；`wait_quiesce_force` / `pi_lock_acquire_force` 未使用 `domain` 参数；`listener_slot_wait_destroy_ready_locked`（`L1389`）未检 `!updating`；`pin_drain_locked`（`L1375`）`UINT16_MAX` 静默丢增量；`watcher_list_unpin_batch_unlock`（`L1885`）对 `NULL` 槽误减 `active_dispatches`；`watcher_list_add_locked`（`L1760`）未检 `wn_running != 0`。 | **P2 × 3** + **P3 × 4** |
| **R7** | **`surface` 与 `waitset_adapters.h` 重复与微瑕** | `surface.c:702` `WRITE_DISCARD` 在 `H ≠ ∅` 跳过 `INVALIDATE` 后仍置 `_cpu_band_croppable = true`；`surface_descriptor_valid` 私有导致 `gfx2d`/`jpeg`/`display` 拷贝 3 份；`waitset.c` 含死字段 `woken`、`L741` 重复排干循环、`9×` 锁校验样板；`waitset_adapters.h` 18× 拷贝达 2,219 LOC（占 `waitset` 66%）。 | **P3 × 1** + ~2,150 LOC 拷贝 |

---

## 2. 文件拆分边界、依赖 DAG 与 `CMakeLists.txt` 变更

按正交分层拆分为 **5 个 `.c` + 3 个内部 `.h`**（严格无环 DAG），最小固件（如仅开 UART）**零死代码链接开销**：

```mermaid
flowchart TB
  INT["core/internal.h + core/core.c\nwait_queue / drain_ref / fifo_gate / registry\nsession / dev_sync / pi_lock / listener_slot / watcher_list / misc"]
  SURF["core/surface.c + backend/surface.h\n双行带 Surface 引擎"]
  WS["core/waitset.c + waitset.h + waitset_adapters.h\nO(1) 多路事件等待引擎"]
  MS["core/multi_session.h + core/multi_session.c\n4 阶段多会话生命周期 + O(1) 槽位目录"]
  SB["core/shared_bus.h + core/shared_bus.c\n共享控制器总线 + 统一 IRQ/DMA 步进等待"]

  INT --> SURF
  INT --> WS
  INT --> MS
  MS --> SB
```

### 2.1 文件体量与门控矩阵

| 文件 | 现行 LOC | 目标 LOC | 净变化 | NuttX CMake 编译门控 | 直接消费者 |
|---|---:|---:|---:|---|---|
| `drivers/typed/core/internal.h` | 351 | ~460 | +109 | 常驻 | 全部内核族运行时 |
| `drivers/typed/core/core.c` | 2,183 | ~1,420 | **−763** | 常驻 | 全部内核族运行时（**比现行小 35%**） |
| `drivers/typed/core/multi_session.h` | 0 *(新增)* | ~110 | +110 | 按需 include | `crc`/`rng`/`gfx2d`/`jpeg`/`rtc`、`shared_bus` |
| `drivers/typed/core/multi_session.c` | 0 *(新增)* | ~370 | +370 | `CONFIG_OS_{CRC,RNG,GFX2D,JPEG,RTC,SPI,I2C}` | 同上 |
| `drivers/typed/core/shared_bus.h` | 0 *(新增)* | ~95 | +95 | 按需 include | `spi`、`i2c` |
| `drivers/typed/core/shared_bus.c` | 0 *(新增)* | ~225 | +225 | `CONFIG_OS_{SPI,I2C}` | `spi`、`i2c` |
| `drivers/typed/core/surface.c` | 837 | ~610 | **−227** | `CONFIG_OS_{DISPLAY,GFX2D,JPEG}` | `display`、`gfx2d`、`jpeg` |
| `drivers/typed/core/waitset.c` | 958 | ~640 | **−318** | 常驻 | 所有 `os_waitset` 调用方 |
| `include/nuttx/typed/backend/surface.h` | 107 | ~118 | +11 | 公开后端头 | `surface`/`gfx2d`/`jpeg`/`display` |
| `include/nuttx/typed/waitset.h` | 176 | 176 | **0** | 公开应用头 | **0 行改动，ABI 100% 冻结** |
| `include/nuttx/typed/waitset_adapters.h` | 2,219 | ~410 | **−1,809** | 公开应用头 | 17 个事件族静态内联适配器 |
| `drivers/typed/platform/dma_topology.c` | *(局部去重)* | *(−55)* | **−55** | `CONFIG_OS_DMA` | `L948-1006` 改调 `os_typed_validate_cpu_span_in_windows` |
| **Wave 1 合计** | **6,831** | **~4,634** | **−2,252** | — | — |

> **关键设计决定**：将 `listener_slot` 与 `watcher_list` 留在 `core/core.c`，因 `os_typed_reg_drain_listener_on_teardown()` 紧密协同 `registry` + `session` + `listener_slot`，且 `core.c` 已瘦身至 **~1,420 LOC**，并使 5 个最小链接 Host 测试靶（`typed_waitset_link_iso`、`typed_at24cxx`、`typed_ft5446u`、`typed_gt9xx`、`typed_stm32h7_redteam_regressions`）继续只链 `core/core.c`，**零额外 CMake 扰动**。

### 2.2 涉及的 `CMakeLists.txt` 精确变更清单

1. **`nuttx/drivers/typed/CMakeLists.txt`**：各外设族 `*/family.cmake` 仅检查自身的 `CONFIG_OS_*` 并按需声明 `TYPED_NEED_SURFACE` / `TYPED_NEED_MULTI_SESSION` / `TYPED_NEED_SHARED_BUS`（Host 单元测试在 `tests/CMakeLists.txt` 测试作用域内直接置位所需 `CONFIG_OS_*`，全仓零测试胶水开关）；`CMakeLists.txt` 在遍历加载全部 `*/family.cmake` 后按需聚合基础原语：
   ```cmake
   if(TYPED_NEED_SURFACE)
     list(APPEND TYPED_FAMILY_SRCS
       "${CMAKE_CURRENT_LIST_DIR}/platform/surface.c")
   endif()

   if(TYPED_NEED_MULTI_SESSION)
     list(APPEND TYPED_FAMILY_SRCS
       "${CMAKE_CURRENT_LIST_DIR}/core/multi_session.c")
   endif()

   if(TYPED_NEED_SHARED_BUS)
     list(APPEND TYPED_FAMILY_SRCS
       "${CMAKE_CURRENT_LIST_DIR}/core/shared_bus.c")
   endif()
   ```
2. **`nuttx/drivers/typed/tests/CMakeLists.txt`**：
   - `TYPED_FAMILY_SRCS`（`L65-74`，同时服务 `typed_firmware_core` 与 `typed_block_automount`）追加 `"${NUTTX_DIR}/drivers/typed/core/multi_session.c"` 与 `"${NUTTX_DIR}/drivers/typed/core/shared_bus.c"`；
   - 新增独立测试可执行体 `typed_core_primitives`（链接 `typed_firmware_core`）；
   - 5 个最小链接目标（`typed_waitset_link_iso` `L365`、`typed_at24cxx` `L382`、`typed_ft5446u` `L406`、`typed_gt9xx` `L433`、`typed_stm32h7_redteam_regressions` `L525`）**无需改动**。

---

## 3. 统一栈上等待者：`os_typed_waiter` / `os_typed_wait_queue`（~55 LOC）

### 3.1 数据结构与精确字节尺寸（删除冗余 `harvested` 影子布尔）

```c
typedef enum os_typed_wait_outcome
{
  OS_TYPED_WAIT_NONE      = 0u, /* 尚未被任何生产者摘链认领 (is_harvested == false) */
  OS_TYPED_WAIT_WOKEN     = 1u, /* 正常唤醒 / 排干完成 / 门控授权 (baton granted) */
  OS_TYPED_WAIT_CANCELLED = 2u, /* 被 abort / close / family_reset 摘链取消 */
  OS_TYPED_WAIT_REJECTED  = 3u  /* 被不兼容状态拒绝 (如 MTD XIP_ENTER -> OS_BUSY) */
} os_typed_wait_outcome;

/* 统一栈上等待者（同时供 wait_queue / drain_ref / session / listener_slot /
 * watcher_list / fifo_gate / waitset / usb_dev v3 共用；零别名 typedef）
 */
typedef struct os_typed_waiter
{
  struct os_typed_waiter *next;      /* 在队时为队列指针；摘链后复用为 ready 链指针 */
  sem_t                   sem;       /* 栈上 SEM_PRIO_NONE；init/destroy 严格在 spinlock 外 */
  uintptr_t               tag;       /* 可选过滤键 (node/session 指针或操作类型)；0 = 无标签 */
  uint8_t                 outcome;   /* os_typed_wait_outcome；!= NONE <=> 已被生产者摘链 */
  bool                    linked;    /* true <=> 当前挂在某个 wait_queue 或 fifo_gate 上 */
  uint8_t                 post_done; /* SMP 释放栅栏：1 <=> 生产者已完成 nxsem_post(&sem) */
} os_typed_waiter;

typedef struct os_typed_wait_queue
{
  os_typed_waiter *head; /* 单向 LIFO 广播/按标签等待链：ILP32 = 4 B，LP64/LLP64 = 8 B */
} os_typed_wait_queue;

static inline bool os_typed_waiter_is_harvested(const os_typed_waiter *w)
{
  return w != NULL && w->outcome != (uint8_t)OS_TYPED_WAIT_NONE;
}
```

- **消灭 `harvested` 影子布尔**：数学上 `harvested <=> (outcome != OS_TYPED_WAIT_NONE)`。所有 `harvest_*` 与 `fifo_gate` 摘链原语在写入 `w->outcome` 前统一归一化 `if (outcome == OS_TYPED_WAIT_NONE) outcome = OS_TYPED_WAIT_WOKEN;`；所有入队原语（`os_typed_wq_push_head_locked` 及 `fifo_gate` 尾插）自动复位 `w->outcome = (uint8_t)OS_TYPED_WAIT_NONE; w->linked = true;`。
- **尺寸核算（零大栈临时对象）**：
  - `os_typed_wait_queue`：**4 B**（ARM32 ILP32）/ **8 B**（64 位 Host）。
  - `os_typed_waiter`（仅驻留阻塞任务栈，**永不**嵌入设备存储）：ARM32 ILP32 `4 + (16..32) + 4 + 1 + 1 (+2 pad)` = **28–44 B**；64 位 Host（`sem_t` = 16 B）`8 + 16 + 8 + 1 + 1 (+6 pad)` = **40 B**。
  - `os_typed_waiter_init(&w, tag)` 逐字段赋值（禁用 `= { 0 }` 聚合值初始化临时体），`nxsem_init(&w->sem, 0, 0)` + `nxsem_set_protocol(&w->sem, SEM_PRIO_NONE)`。
- **队列顺序语义澄清**：`os_typed_wait_queue` 采用 **O(1) LIFO 头插**（`push_head_locked`），适用于全量广播或按 `tag` 唤醒的排干队列（`harvest_tag_locked` 按遍历顺序头插或尾插至 `ready` 链均可）；需要严格 **FIFO 公平顺序** 的场景一律使用 `os_typed_fifo_gate`（§7，独立 `head`/`tail` O(1) 尾插与头出）。`linked` 与 `is_harvested` 严格互斥，故摘链后直接复用 `w->next` 串入局部 `ready` 链（无需 `wake_next` 双指针）。

### 3.2 精确 API 与规范循环伪码

```c
/* 严格在 spinlock 外、任务态调用；NULL 安全 */
bool os_typed_waiter_init(os_typed_waiter *w, uintptr_t tag);
void os_typed_waiter_destroy(os_typed_waiter *w);

/* 以下 *_locked 在调用方自旋锁内调用；全部 ISR-safe；NULL 安全 */
static inline void os_typed_wq_init(os_typed_wait_queue *q)
{
  if (q != NULL) { q->head = NULL; }
}
static inline bool os_typed_wq_empty_locked(const os_typed_wait_queue *q)
{
  return q == NULL || q->head == NULL;
}
void os_typed_wq_push_head_locked(os_typed_wait_queue *q, os_typed_waiter *w);
bool os_typed_wq_unlink_locked(os_typed_wait_queue *q, os_typed_waiter *w);
os_typed_waiter *os_typed_wq_harvest_all_locked(os_typed_wait_queue *q,
                                                os_typed_wait_outcome outcome);
void os_typed_wq_harvest_tag_locked(os_typed_wait_queue *q,
                                    uintptr_t tag,
                                    bool match_equal,
                                    os_typed_wait_outcome outcome,
                                    os_typed_waiter **ready_head);

/* 链拼接辅助：将 src 接到 *dst_tail 后并推进 *dst_tail */
void os_typed_wq_splice(os_typed_waiter ***dst_tail, os_typed_waiter *src);

/* 严格在 spinlock 外调用；100% ISR-safe；绝不访问任何队列或设备对象内存 */
void os_typed_wq_post(os_typed_waiter *ready);

/* 锁内等待后唯一权威汇合原语（处理超时 / -EINTR / -ECANCELED / 伪 OS_OK） */
bool os_typed_wq_wait_finish_locked(os_typed_wait_queue *q,
                                    os_typed_waiter *w,
                                    spinlock_t *lock,
                                    irqstate_t *flags_io,
                                    os_result wres);

/* 完整 while (still_busy_locked(q, pred_arg)) 阻塞循环原语（非单次阻塞！）：
 * 调用方持 *lock 进入并返回。
 * - wait_force_locked：不可取消循环，返回时严格保证 !still_busy_locked（除非 NULL/ISR）。
 * - wait_deadline_locked：定时循环，返回 OS_OK 时严格保证 !still_busy_locked；
 *   若超时恰逢 !still_busy_locked，优先返回 OS_RESULT_OK。
 */
typedef bool (*os_typed_wait_pred_fn)(os_typed_wait_queue *q, uintptr_t arg);

void os_typed_wq_wait_force_locked(os_typed_wait_queue *q,
                                   spinlock_t *lock,
                                   irqstate_t *flags_io,
                                   uintptr_t tag,
                                   os_typed_wait_pred_fn still_busy_locked,
                                   uintptr_t pred_arg);

os_result os_typed_wq_wait_deadline_locked(os_typed_wait_queue *q,
                                           spinlock_t *lock,
                                           irqstate_t *flags_io,
                                           uintptr_t tag,
                                           os_typed_wait_pred_fn still_busy_locked,
                                           uintptr_t pred_arg,
                                           os_deadline deadline,
                                           uint8_t domain);
```

#### 规范实现伪码（含强制 `continue;` 后置条件）

```c
void os_typed_wq_post(os_typed_waiter *ready)
{
  while (ready != NULL)
    {
      os_typed_waiter *next = ready->next;
      ready->next = NULL; /* 必须在 nxsem_post 之前完成对 *ready 的全部非栅栏读写 */
      sched_lock();       /* ISR 中为 no-op；防同核高优抢占拖延 post_done 发布 */
      (void)nxsem_post(&ready->sem);
      __atomic_store_n(&ready->post_done, 1u, __ATOMIC_RELEASE);
      sched_unlock();
      ready = next;       /* 严禁在此之后解引用已发布 post_done 的节点！ */
    }
}

bool os_typed_wq_wait_finish_locked(os_typed_wait_queue *q,
                                    os_typed_waiter *w,
                                    spinlock_t *lock,
                                    irqstate_t *flags_io,
                                    os_result wres)
{
  if (w->linked)
    {
      (void)os_typed_wq_unlink_locked(q, w);
      return false; /* S1 -> S0：无生产者摘链，0 枚 post 在途 */
    }

  if (os_typed_waiter_is_harvested(w) && wres.code != OS_OK)
    {
      spin_unlock_irqrestore(lock, *flags_io);
      os_typed_sem_drain_guaranteed_post(&w->sem);
      *flags_io = spin_lock_irqsave(lock);
    }

  return os_typed_waiter_is_harvested(w);
}

/* core.c 内部共用实现：全程基于 os_typed_sem_drain_guaranteed_post，100% 免疫
 * -ECANCELED / -EINTR。
 * - fail_on_oom == false：os_typed_wq_wait_force_locked 使用（OOM 时 backoff 重试）。
 * - fail_on_oom == true ：os_typed_listener_slot_lock_update 使用（仅 waiter_init
 *   OOM 且重锁后仍 busy 时返回 false 供上层退钉并返 OS_NO_MEMORY）。
 */
static bool wq_wait_force_impl(os_typed_wait_queue *q,
                               spinlock_t *lock,
                               irqstate_t *flags_io,
                               uintptr_t tag,
                               os_typed_wait_pred_fn still_busy_locked,
                               uintptr_t pred_arg,
                               bool fail_on_oom)
{
  if (q == NULL || lock == NULL || flags_io == NULL ||
      still_busy_locked == NULL || up_interrupt_context())
    {
      return false;
    }

  while (still_busy_locked(q, pred_arg))
    {
      os_typed_waiter w;

      spin_unlock_irqrestore(lock, *flags_io);
      if (!os_typed_waiter_init(&w, tag))
        {
          if (fail_on_oom)
            {
              *flags_io = spin_lock_irqsave(lock);
              return !still_busy_locked(q, pred_arg);
            }

          os_typed_force_wait_backoff();
          *flags_io = spin_lock_irqsave(lock);
          continue;
        }

      *flags_io = spin_lock_irqsave(lock);
      if (!still_busy_locked(q, pred_arg))
        {
          spin_unlock_irqrestore(lock, *flags_io);
          os_typed_waiter_destroy(&w);
          *flags_io = spin_lock_irqsave(lock);
          continue; /* 严禁 break！销毁期间解锁可能被新进入者改回 busy */
        }

      os_typed_wq_push_head_locked(q, &w);
      spin_unlock_irqrestore(lock, *flags_io);

      os_typed_sem_drain_guaranteed_post(&w.sem);
      *flags_io = spin_lock_irqsave(lock);
      while (!os_typed_waiter_is_harvested(&w))
        {
          spin_unlock_irqrestore(lock, *flags_io);
          os_typed_sem_drain_guaranteed_post(&w.sem);
          *flags_io = spin_lock_irqsave(lock);
        }

      spin_unlock_irqrestore(lock, *flags_io);
      os_typed_waiter_destroy(&w);
      *flags_io = spin_lock_irqsave(lock);
    }

  return true;
}

void os_typed_wq_wait_force_locked(os_typed_wait_queue *q,
                                   spinlock_t *lock,
                                   irqstate_t *flags_io,
                                   uintptr_t tag,
                                   os_typed_wait_pred_fn still_busy_locked,
                                   uintptr_t pred_arg)
{
  (void)wq_wait_force_impl(q, lock, flags_io, tag, still_busy_locked,
                           pred_arg, false);
}

os_result os_typed_wq_wait_deadline_locked(os_typed_wait_queue *q,
                                           spinlock_t *lock,
                                           irqstate_t *flags_io,
                                           uintptr_t tag,
                                           os_typed_wait_pred_fn still_busy_locked,
                                           uintptr_t pred_arg,
                                           os_deadline deadline,
                                           uint8_t domain)
{
  if (q == NULL || lock == NULL || flags_io == NULL ||
      still_busy_locked == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (up_interrupt_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  while (still_busy_locked(q, pred_arg))
    {
      os_typed_waiter w;
      os_result wres;

      if (deadline.monotonic_ns == 0u || os_typed_deadline_expired(deadline))
        {
          return os_typed_res(OS_TIMEOUT, domain, 0u, 0u);
        }

      spin_unlock_irqrestore(lock, *flags_io);
      if (!os_typed_waiter_init(&w, tag))
        {
          *flags_io = spin_lock_irqsave(lock);
          return still_busy_locked(q, pred_arg)
                   ? os_typed_res(OS_NO_MEMORY, domain, 0u, 0u)
                   : OS_RESULT_OK;
        }

      *flags_io = spin_lock_irqsave(lock);
      if (!still_busy_locked(q, pred_arg))
        {
          spin_unlock_irqrestore(lock, *flags_io);
          os_typed_waiter_destroy(&w);
          *flags_io = spin_lock_irqsave(lock);
          continue; /* 严禁 break！保证返回 OS_OK 时持锁且 !still_busy_locked */
        }

      os_typed_wq_push_head_locked(q, &w);
      spin_unlock_irqrestore(lock, *flags_io);

      wres = os_typed_sem_wait_deadline(&w.sem, deadline, domain);

      *flags_io = spin_lock_irqsave(lock);
      (void)os_typed_wq_wait_finish_locked(q, &w, lock, flags_io, wres);
      spin_unlock_irqrestore(lock, *flags_io);
      os_typed_waiter_destroy(&w);
      *flags_io = spin_lock_irqsave(lock);

      if (!still_busy_locked(q, pred_arg))
        {
          return OS_RESULT_OK; /* 超时恰逢就绪，优先返 OS_OK */
        }

      if (wres.code != OS_OK)
        {
          return wres;
        }
    }

  return OS_RESULT_OK;
}
```

### 3.3 形式化并发与零 Stack-Use-After-Scope（ASan）证明

```mermaid
stateDiagram-v2
  [*] --> S0 : waiter_init() outside lock
  S0 --> S1 : push_locked() [linked=T, outcome=NONE]
  S0 --> S3 : pred false -> unlock + destroy() + continue
  S1 --> S0 : waiter wins unlink [linked=F, outcome=NONE, 0 posts owed]
  S1 --> S2 : producer harvests [linked=F, outcome!=NONE, exact 1 post owed]
  S2 --> S3 : wres==OS_OK OR drain_guaranteed_post() -> unlock + destroy()
  S0 --> S3 : unlock + waiter_destroy()
  S3 --> [*] : stack frame exits safely
```

| 状态 | `linked` | `outcome != NONE` | 欠发 `nxsem_post` 数 | 所有权归属 |
|---|---|---|---|---|
| **S0 (Local-Init)** | `false` | `false` | **0** | 仅等待者线程 |
| **S1 (Enqueued)** | `true` | `false` | **0** | 队列持有引用；等待者休眠于 `w.sem` |
| **S2 (Harvested)** | `false` | `true` | **精确 1** | 唯一生产者拥有且仅拥有 1 次 `nxsem_post(&w.sem)`；等待者保活 `w` 直至消费该 1 枚令牌 |
| **S3 (Destroyed)** | `false` | *(终态)* | **0** | 已销毁，栈帧可安全退出（ASan poison） |

**穷举安全性证明**：
1. **`nxsem_init`/`destroy` 严格在 spinlock 外**：快路径与 `deadline == 0` 均不触发 `nxsem_init`；仅阻塞时解锁 `init`，销毁时先解锁再 `destroy` 并 `continue;` 重检谓词。
2. **正常唤醒（`wres == OS_OK`, `outcome != NONE`）**：`w.sem` 初值 `0` 且最多被唯一生产者 `post` 一次，消费该令牌 *happens-after* `nxsem_post`。
3. **超时 / `-EINTR` / `-ECANCELED` 先于生产者摘链（`linked == true`）**：等待者先摘链（`S1 → S0`），此后无生产者可见 `&w`，欠发 `post = 0`。
4. **超时 / `-EINTR` / `-ECANCELED` 晚于生产者摘链（`linked == false`, `outcome != NONE`, `wres != OS_OK`）**：`wait_finish_locked` 解锁调用 `os_typed_sem_drain_guaranteed_post(&w.sem)`（遇注入 `-ECANCELED`/`-EINTR` 调 `os_typed_force_wait_backoff()` 重试），消费完唯一令牌后方销毁 `w.sem` → **绝对零 stack-UAF**。
5. **伪 `OS_OK`（`wres == OS_OK`, `linked == true`）**：`wait_finish_locked` **无条件优先检查 `w->linked`**，摘链返 `false`（结构性根治 5 个多会话族 Phase-B 的 P2）。
6. **并发 `wake_all`**：同一 `*lock` 下 `harvest_*` 将 `w` 摘链并置 `linked = false; outcome != NONE;`，严格保证 **at-most-one poster**。
7. **`force` 不可取消排干**：不摘链，循环 `drain_guaranteed_post` 并重锁验 `while (!os_typed_waiter_is_harvested(&w))`。
8. **等待者复用（`waitset.c` 慢路径）**：每次 `wait_finish_locked` 返回后 `w.sem` 计数归 `0` 且 `w.linked == false`；再次入队时 `push_*` 自动复位 `outcome = NONE; linked = true;`。
9. **底层 `nxsem_post` / `nxsem_trywait` 返回窗口实码核验与 `CONFIG_SMP=y` 释放栅栏协议（v2.3 升级）**：
   - **问题根因**：上游 `nuttx/libs/libc/semaphore/sem_wait.c` 与 `sem_trywait.c` 对 `SEM_PRIO_NONE` 启用无锁原子 CAS 快径。在真多核 `CONFIG_SMP=y` 下，等待核可能观测到 `semcount` `0 → 1` 并立即退栈销毁 `w.sem`，而发布核仍处于 `nxsem_post_slow()` 返回路径中读取 `sem->flags` / `nxsem_release_holder()`（stack-UAF）。
   - **单一所有权释放栅栏（0 字节结构增长）**：利用 `os_typed_waiter` 尾部对齐填充嵌入 `uint8_t post_done`（`os_typed_waiter_init()` 置 `0u`，`os_typed_wq_push_head_locked()` 与 `fifo_gate` 入队时复位 `0u`）。
     - **发布侧 (`os_typed_wq_post`)**：在 `sched_lock()` / `sched_unlock()` 内先执行 `nxsem_post(&cur->sem)`，随后以 `__ATOMIC_RELEASE` 写入 `cur->post_done = 1u`，之后永不再解引用 `cur`。
     - **销毁侧 (`os_typed_waiter_destroy`)**：遵循 **Harvest-Post 不变式**（任何已被摘链的 waiter 必须交由 `os_typed_wq_post()` 发布后再销毁），在解锁且开中断状态下若 `os_typed_waiter_is_harvested(w)` 为真，自旋调用 `os_typed_cpu_relax()`（定义于 `<nuttx/typed/backend/sync.h>`）直至 `__atomic_load_n(&w->post_done, __ATOMIC_ACQUIRE) != 0u`，再执行 `nxsem_destroy(&w->sem)`。所有单次栈上等待者（`core.c`、`fifo_gate.c`、`display_core.c`、`rtc.c`、`timer.c`、`usb_dev.c`）自动受保护，零样板代码。
     - **循环复用等待者 (`core/waitset.c` `os_waitset_wait`)**：唤醒重锁后若 `!w.base.linked && os_typed_waiter_is_harvested(&w.base)`，先释放 `priv->lock`，必要时执行 `os_typed_sem_drain_guaranteed_post(&w.base.sem)`，再在无锁状态下等待 `w.base.post_done != 0u`（`__ATOMIC_ACQUIRE`）后重锁进入后续判定；`w.base.outcome` 与 `w.base.post_done` 仅在再次入队时复位。
     - **线程退出栅栏 (`os_typed_thread_join`)**：`typed_nx_thread_state` 增设 `uint8_t exited`；`typed_kthread_trampoline` 在 `sched_lock()` 内先 `nxsem_post(&st->exit_sem)` 再 `__atomic_store_n(&st->exited, 1u, __ATOMIC_RELEASE)`；`os_typed_thread_join()` 在 `os_typed_sem_drain_guaranteed_post(&st->exit_sem)` 返回后自旋等待 `__atomic_load_n(&st->exited, __ATOMIC_ACQUIRE) != 0u`，再销毁 `st->exit_sem` 并清零 `th`。原 `#error` 编译阻断已正式移除。

**彻底删除的旧机制**：`session.quiesce_sem`、`session.quiesce_posting`、`session.quiesce_waiters`、`listener_slot.quiesce_sem`、`listener_slot.notify_inflight`（及 `<stdatomic.h>` CAS 循环 `core.c:1171-1182`）、`listener_slot.quiesce_waiters`、`os_typed_listener_waiter`、`os_typed_watcher_waiter`、`watcher_harvest_waiters_locked`、`watcher_post_waiters`、`watcher_wait_drain_locked`，以及 `core.c` 内全部正常路径 `100 us` 轮询。

---

## 4. `os_typed_drain_ref` 与 `os_typed_drain_*`（与 Wave 0 `usb_dev` v3 零适配复用）

### 4.1 结构与尺寸（ARM32 仅 **8 B**！）

```c
typedef struct os_typed_drain_ref
{
  os_typed_wait_queue waiters; /* 4 B (ILP32) / 8 B (LP64) — 栈上 os_typed_waiter 链 */
  uint32_t            count;   /* 4 B — 由调用方 spinlock_t 保护 */
} os_typed_drain_ref;
```

- **精确尺寸**：**8 B**（ARM32 ILP32）/ **16 B**（64 位 Host）。零内嵌 `sem_t`、零 `posting`、零初始化失败、零 `destroy()`、零 `sleep_us(10u)` 轮询、支持多等待者。
- 较 `usb-dev-v3.md` 初稿两个嵌 `sem_t` 的 `usb_quiesce_ref`（约 80 B on ARM32 PI），`bus_ref` + `port_ref` 合计仅 **16 B（净省 64 B）**。

### 4.2 唯一规范 API（`os_typed_drain_*`，零 `#define` 兼容别名）

> 与已通过 9.7/10 的 `usb-dev-v3.md` 完全一致，对齐 `os_typed_reg_*` / `os_typed_wq_*` / `os_typed_msess_*` 缩写风格；等待者统一使用 `os_typed_waiter`。**全部函数均强制 `NULL` 防御守卫**。

| 函数签名 | 上下文 | 持锁要求 | 行为与边界守卫 |
|---|---|---|---|
| `void os_typed_drain_init(os_typed_drain_ref *r)` | 任意 | 无 | `if (r == NULL) return;` 置 `waiters.head = NULL; count = 0u;`（与 `.bss` 零初始化一致） |
| `bool os_typed_drain_is_idle_locked(const os_typed_drain_ref *r)` | **ISR-safe** | 持 `*lock` | `static inline`: `return r == NULL \|\| r->count == 0u;` |
| `bool os_typed_drain_try_enter_locked(os_typed_drain_ref *r)` | **ISR-safe** | 持 `*lock` | `if (r == NULL \|\| r->count == UINT32_MAX) return false;` `r->count++; return true;` |
| `os_typed_waiter *os_typed_drain_leave_locked(os_typed_drain_ref *r)` | **ISR-safe** | 持 `*lock` | `if (r == NULL \|\| r->count == 0u) return NULL;` `r->count--;` 归零时调 `os_typed_wq_harvest_all_locked(&r->waiters, OS_TYPED_WAIT_WOKEN)` 返回 `ready` 链 |
| `void os_typed_drain_post(os_typed_waiter *ready)` | **ISR-safe** | **无锁** | `static inline`: 直接转发 `os_typed_wq_post(ready)`（`NULL` 为 no-op）；**绝不访问 `r` 或宿主内存** |
| `void os_typed_drain_leave(os_typed_drain_ref *r, spinlock_t *lock)` | **ISR-safe** | **无锁** | `if (r == NULL \|\| lock == NULL) return;` 锁 → `leave_locked` → 解锁 → `post(ready)` |
| `void os_typed_drain_wait_locked(os_typed_drain_ref *r, spinlock_t *lock, irqstate_t *flags_io)` | **仅任务态** | 持 `*lock` 进出 | `if (r == NULL \|\| lock == NULL \|\| flags_io == NULL \|\| up_interrupt_context()) return;` 委托 `os_typed_wq_wait_force_locked` 循环至 `r->count == 0u` |
| `os_result os_typed_drain_wait_deadline_locked(os_typed_drain_ref *r, spinlock_t *lock, irqstate_t *flags_io, os_deadline deadline, uint8_t domain)` | **仅任务态** | 持 `*lock` 进出 | `NULL` 返 `OS_INVALID_ARGUMENT`；`up_interrupt_context()` 返 `OS_INVALID_CONTEXT`；委托 `os_typed_wq_wait_deadline_locked` 循环至 `r->count == 0u` |

> **宿主锁保活不变式**：生产者 `os_typed_drain_post(ready)` 永不再触碰 `r` 或 `*lock`；但等待者在 `wait_*_locked` 从 `nxsem_wait` 返回后会**重新获取 `*lock`**。因此非销毁方等待者必须钉住宿主锁生命周期（`usb_dev` v3 持 `port_ref`、`listener_slot` `lock_update` 持 `drain_pins`、`session` closer 持 `CLOSING` 状态）。

### 4.3 全框架复用映射表

| 消费者 | 实例 | 替代的旧机制 | ISR 安全性 |
|---|---|---|---|
| **Wave 0 `usb_dev` v3** | `bus_ref`、`port_ref` | `usb_quiesce_ref`（省 64 B，删 `posting` 与 `sleep_us(10u)`） | `os_usb_dev_get_info()` ISR 进出 `port_ref` 全程安全 |
| **`core` `listener_slot`** | `callbacks`、`drain_pins` | `quiesce_sem` + `_Atomic notify_inflight` + `uint16_t drain_inflight` + `100 us` 轮询 | `callbacks` ISR-safe |
| **`core` `multi_session`** | `dev->lifecycle_ref`、`node->ops` | `lifecycle_inflight` + `close_waiter *` + `100/1000 us` 轮询 | `node->ops` ISR-safe |
| **`core` `shared_bus`** | 复用 `msess.lifecycle_ref` | `spi`/`i2c` `lifecycle_inflight` 保护 `xfer_done_sem` post | `xfer_done` ISR-safe |
| **Wave 4 `block`/`sdmmc`/`uart`** | `lifecycle_ref`/`isr_ref`/`backend_notify_ref` | 手写 `*_inflight` + `os_typed_sleep_us(100u)` | 全程 ISR-safe |

---

## 5. `os_typed_session`（4 态 `enum` + `bool _force_reset`）

### 5.1 删除与新结构（11 字段 → **8 字段**，零内嵌 `sem_t`）

**直接删除**：`OS_TYPED_SESS_CLOSE_ACTIVE`、`OS_TYPED_SESS_FORCE_RESET`、`OS_TYPED_SESS_OPEN_ACTIVE`、`quiesce_sem`、`quiesce_posting`、`quiesce_waiters`、`close_flags`、`open`、`closing`、死函数 `os_typed_session_try_open()`、`os_typed_session_notify_quiesce()`、`core.c:814-820` 与 `850-856` 死 `wake` 块、`wait_quiesce_force()` / `pi_lock_acquire_force()` 无用 `domain` 参数。

```c
typedef enum os_typed_session_state
{
  OS_TYPED_SESS_CLOSED  = 0u, /* 空闲无句柄（匹配 .bss 零初始化） */
  OS_TYPED_SESS_OPENING = 1u, /* begin_open 成功；硬件开启中 */
  OS_TYPED_SESS_OPEN    = 2u, /* 活跃会话；接受常规 op / abort / close */
  OS_TYPED_SESS_CLOSING = 3u  /* begin_close 成功；排干 op 或关闭硬件中 */
} os_typed_session_state;

typedef struct os_typed_session
{
  spinlock_t             lock;             /* 1. 保护下方全部字段 */
  os_typed_wait_queue    _quiesce_waiters; /* 2. tag=0: active_ops==0; tag=1: 完全静止 */
  uint32_t               active_ops;       /* 3. 在途操作、ISR 回调或 display fb_in_use */
  uint32_t               abort_seq;        /* 4. 单调递增取消序列号 */
  uint16_t               slot;             /* 5. 1-based 注册表槽位；0 表示未初始化/已销毁 */
  uint16_t               generation;       /* 6. 1..65535 句柄代际号 */
  os_typed_session_state _state;           /* 7. 唯一生命周期相位枚举 */
  bool                   _force_reset;     /* 8. 粘性 family_reset 屏障，直至下次 init */
} os_typed_session;
```

- **精确尺寸对比**：
  - ARM32 ILP32：旧版 `4 + 32(PI sem) + 16 + 2 pad = 56 B`（无 PI `40 B`）→ 新版 **28 B**（`4+4+4+4+2+2+4+1+3 pad`，净省 **12–28 B/设备**）。
  - 64 位 Host：旧版 `8 + 16 + 18 + 6 pad = 48 B` → 新版 **40 B**（`8+8+4+4+2+2+4+1+7 pad`，净省 **8 B/设备**）。

### 5.2 全部 8 个状态组合（0 非法态）与精确一次硬件停机证明

| `_state` | `_force_reset` | `active_ops` 允许 | `acquire_op` 结果 | `is_isr_live` | `wait_quiesce_force` 是否等待 | 合法出边（强制校验源状态） |
|---|---|---|---|---|---|---|
| `CLOSED` | `false` | **`≥ 0`** *(如 `display` `fb_in_use` / 单测 `L4866`)* | `OS_NOT_FOUND` | `false` | **是（当 `active_ops > 0`）** | `begin_open` / `open_immediate`（要求 `slot!=0 && active_ops==0`）；`mark_force_reset` → `(CLOSED,T)` |
| `CLOSED` | `true` | **`≥ 0`** | `OS_NOT_FOUND` | `false` | **是（当 `active_ops > 0`）** | 仅 `session_init` / `session_destroy` |
| `OPENING` | `false` | `≥ 0` *(启动 ISR)* | **`OS_NOT_FOUND`** *(无论 `cancel_on_close`！)* | **`true`** | 否 *(入口先置 `_force_reset=T`)* | `commit_open` → `OPEN`；`abort_open` → `CLOSED`；`mark_force_reset` → `(OPENING,T)` |
| `OPENING` | `true` | `≥ 0` | **`OS_NOT_FOUND`** *(无论 `cancel_on_close`！)* | `false` | **是**（等 `abort_open` 且 `active_ops==0`） | `commit_open` 返回 `false`（保持 `OPENING` 保护回滚）；`abort_open` → `(CLOSED,T)` |
| `OPEN` | `false` | `≥ 0` | **`OS_OK`** | **`true`** | 否 *(入口先置 `_force_reset=T`)* | `begin_close` → `CLOSING`；`mark_force_reset` → `(OPEN,T)` |
| `OPEN` | `true` | `≥ 0` | `cancel? CANCELLED : NOT_FOUND` | `false` | **是（当 `active_ops > 0`）** | `leave_op` 归零唤醒 reset；Pass 2 见 `has_handle==true` 关硬件 |
| `CLOSING` | `false` | `≥ 0` | `cancel? CANCELLED : NOT_FOUND` | `false` | 否 *(入口先置 `_force_reset=T`)* | `cancel_close` → `OPEN`；`finish_close` → `CLOSED`；`mark_force_reset` → `(CLOSING,T)` |
| `CLOSING` | `true` | `≥ 0` | `cancel? CANCELLED : NOT_FOUND` | `false` | **是**（等 `finish`/`cancel_close` 且 `active_ops==0`） | `finish_close` → `(CLOSED,T)`；`cancel_close` → `(OPEN,T)`（Pass 2 关硬件） |

- **源状态严格校验规则**：
  - `begin_open_locked` / `open_immediate_locked` 校验顺序：① `if (s->slot == 0u) return OS_NOT_FOUND;`；② `if (s->_force_reset) return OS_UNAVAILABLE;`；③ `if (s->_state != OS_TYPED_SESS_CLOSED || s->active_ops > 0u) return OS_BUSY;`。
  - `commit_open`：仅当 `s->_state == OS_TYPED_SESS_OPENING && !s->_force_reset` 时切为 `OPEN` 并返 `true`，否则不改状态返 `false`。
  - `abort_open`：仅当 `s->_state == OS_TYPED_SESS_OPENING` 时切为 `CLOSED` 并在 `active_ops == 0u` 时摘全部等待者锁外 `post`；非 `OPENING` 为 no-op。
  - `begin_close_locked`：要求句柄匹配且 `s->_state == OS_TYPED_SESS_OPEN && !s->_force_reset` → 切 `CLOSING`、`abort_seq++`。
  - `cancel_close_locked` / `finish_close`：仅当 `s->_state == OS_TYPED_SESS_CLOSING` 时执行转移（非 `CLOSING` 直接返 `NULL` / no-op）。
  - `acquire_op(..., cancel_on_close)`：**显式先判** `if (s->_state == OS_TYPED_SESS_CLOSED || s->_state == OS_TYPED_SESS_OPENING) return OS_NOT_FOUND;`（禁止误用 `is_closing_locked()` 对未发布句柄返回 `OS_CANCELLED`！），再判 `if (s->_state == OS_TYPED_SESS_CLOSING || s->_force_reset) return cancel_on_close ? OS_CANCELLED : OS_NOT_FOUND;`。
- **定理（Exactly-Once HW Shutdown）**：`wait_quiesce_force()` 入口在 `s->lock` 下**显式置 `s->_force_reset = true; s->abort_seq++;`**，返回时必满足 `active_ops == 0u && _state ∈ { CLOSED, OPEN } && _force_reset == true && wq_empty(&_quiesce_waiters)`：`OPENING` 由 opener `abort_open` 归 `CLOSED`（Pass 2 跳过）；`CLOSING` 成功者 `finish_close` 归 `CLOSED`（跳过），超时回滚者 `cancel_close` 归 `OPEN`（Pass 2 唯一停机）；`OPEN` 在 `active_ops` 归零后由 Pass 2 唯一停机。 □
- **标签化零伪唤醒**：`wait_quiesce` / `wait_quiesce_keep_close` 入队 `tag = 0u`；`wait_quiesce_force` 入队 `tag = 1u`。`leave_op_locked` 在 `active_ops == 0u` 时：若 `_state == OPENING || _state == CLOSING` 仅摘 `tag == 0u`，否则摘全部；`abort_open` / `finish_close` / `cancel_close_locked` 在 `active_ops == 0u` 时摘全部（含 `tag == 1u`）。

### 5.3 关键修复与精简 API（删除冗余 `cancel_close_and_pin_op`）

1. **修复 `os_typed_session_destroy()` 锁外清零（`core.c:324-333`，P2）**：置于 `pass2_fn` 末尾调用，加 `DEBUGASSERT`（`core.c` 顶部按 `platform/dma_heap.c:3-5` 写法引入 `#ifdef __NuttX__` / `#include <assert.h>` / `#endif`，并加 `#ifndef DEBUGASSERT` Host 兜底为 `((void)(expr))` 或 `<assert.h>` `assert(expr)`）：
   ```c
   void os_typed_session_destroy(os_typed_session *s)
   {
     irqstate_t flags;
     if (s == NULL) { return; }
     flags = spin_lock_irqsave(&s->lock);
     DEBUGASSERT(s->_quiesce_waiters.head == NULL && s->active_ops == 0u);
     s->_quiesce_waiters.head = NULL;
     s->active_ops = 0u;
     s->abort_seq = 0u;
     s->slot = 0u;
     s->generation = 0u;
     s->_state = OS_TYPED_SESS_CLOSED;
     s->_force_reset = true; /* fail-closed 直至下次 session_init */
     spin_unlock_irqrestore(&s->lock, flags);
   }
   ```
2. **修复 `os_typed_session_cancel_close_locked()` 返回 `os_typed_waiter *`（删除单调用方 `cancel_close_and_pin_op`！）**：
   ```c
   os_typed_waiter *os_typed_session_cancel_close_locked(os_typed_session *s)
   {
     if (s == NULL || s->_state != OS_TYPED_SESS_CLOSING)
       {
         return NULL;
       }
     s->_state = OS_TYPED_SESS_OPEN; /* 保留 s->_force_reset */
     return (s->active_ops == 0u)
              ? os_typed_wq_harvest_all_locked(&s->_quiesce_waiters,
                                               OS_TYPED_WAIT_WOKEN)
              : NULL;
   }
   ```
   **`gpio.c:1026-1039` P1 修复（单锁组合，完整保留 `line->irq_cfg_seq++` 防 EXTI 屏蔽竞态）**：
   ```c
   os_typed_waiter *wake;
   bool resync = false;
   flags = spin_lock_irqsave(&priv->session.lock);
   wake = os_typed_session_cancel_close_locked(&priv->session);
   if (line->registered && os_typed_session_is_active_locked(&priv->session) &&
       os_typed_session_try_enter_op_locked(&priv->session))
     {
       line->irq_cfg_seq++;
       resync = true;
     }
   spin_unlock_irqrestore(&priv->session.lock, flags);
   os_typed_wq_post(wake);
   if (resync)
     {
       (void)sync_hw_irq_edge(line);
       os_typed_session_release_op(&priv->session);
     }
   ```
3. **`os_typed_session_begin_open_locked` / `open_immediate_locked`**：持 `reg->lock -> s->lock` 调用，消灭 `timer`/`wdt` `lifecycle_inflight`。
4. **`os_typed_session_leave_op_locked` 返回 `os_typed_waiter *`**：调用方解锁后直接 `os_typed_wq_post(wake)`（不传 `s`，零 post-after-destroy）。
5. **只读内联访问器集合**：
   - `os_typed_session_state_locked(s)` → `s->_state`
   - `os_typed_session_has_handle_locked(s)` → `s->_state != OS_TYPED_SESS_CLOSED`
   - `os_typed_session_is_active_locked(s)` → `s->_state == OS_TYPED_SESS_OPEN && !s->_force_reset`
   - `os_typed_session_is_closing_locked(s)` → `s->_state == OS_TYPED_SESS_OPENING || s->_state == OS_TYPED_SESS_CLOSING || s->_force_reset`
   - `os_typed_session_is_resetting_locked(s)` → `s->_force_reset`
   - `os_typed_session_is_isr_live_locked(s)` → `(s->_state == OS_TYPED_SESS_OPEN || s->_state == OS_TYPED_SESS_OPENING) && !s->_force_reset`
   - `os_typed_session_is_in_transition_locked(s)` → `s->_state == OS_TYPED_SESS_OPENING || s->_state == OS_TYPED_SESS_CLOSING`
   - **`os_typed_session_is_busy_for_reregister_locked(s)`**（修复销毁后永久阻断重注册 P2！）：
     `s->_state != OS_TYPED_SESS_CLOSED || s->active_ops > 0u || (s->_force_reset && s->slot != 0u) || !os_typed_wq_empty_locked(&s->_quiesce_waiters)`
     （`session_destroy()` 置 `slot = 0u, _force_reset = true`，故已销毁设备 `(_force_reset && slot != 0u)` 为 `false`，可正常重新注册！）
   - `os_typed_session_matches_handle_locked(s, handle_u32)` / `os_typed_session_is_aborted_locked(s, start_abort_seq)` / `os_typed_session_has_waiters_locked(s)`
6. **`os_typed_session_wait_quiesce_force(os_typed_session *s)`**：删无用 `domain`；入口置 `s->_force_reset = true; s->abort_seq++;`；当 `active_ops == 0u && _state != OPENING && _state != CLOSING` 时，若 `!wq_empty(&_quiesce_waiters)`，摘链并锁外 `os_typed_wq_post` 后重检 `continue;`（防双 reset 互等），保证退出时 `active_ops == 0u && _state != OPENING && _state != CLOSING && wq_empty(&_quiesce_waiters)` 同时成立。`os_typed_pi_lock_acquire_force(os_typed_pi_lock *l)` 同步删 `domain`，函数体为 1 行 `os_typed_sem_drain_guaranteed_post(&l->sem)`。

---

## 6. `os_typed_dev_sync`、`os_typed_reg_*`、`listener_slot` 与 `watcher_list`

### 6.1 侵入式基类、初始化宏与严格锁序

```c
/* 嵌入每个独占会话族 *_sync_priv 的第 1 个成员，配合 OS_CONTAINER_OF 零 void* 还原 */
typedef struct os_typed_dev_sync
{
  os_typed_reg_node reg_node;
  os_typed_session  session;
} os_typed_dev_sync;

typedef struct os_typed_registry
{
  spinlock_t          lock;
  os_typed_reg_node  *head;
  os_typed_wait_queue reset_waiters; /* 串行化并发 family_reset（贯穿 Pass 1 + Pass 2！） */
  uint16_t            next_slot;
  bool                resetting;     /* Pass 1 开始置 true，Pass 2 全部完成后清 false */
} os_typed_registry;

#define OS_TYPED_REGISTRY_INIT { OS_TYPED_SPINLOCK_STATIC_INIT, NULL, { NULL }, 0u, false }
```

**全局严格 5 级单调 SMP 锁序（零环路，全核强制）**：
1. **Level 1 — 可休眠控制/操作锁**：`os_typed_pi_lock`、`g_console.tx_lock`、`g_console.rx_lock`、`msess.lifecycle_lock`、`fifo_gate`；
2. **Level 2 — NuttX 全局 SMP 临界区**：`enter_critical_section()`（`g_cpu_irqlock`，覆盖 `wd_start`/`wd_cancel`/`wd_expiration`、`nxsem_post_slow`、`work_queue`、`poll_notify`）；
3. **Level 3 — 全局注册表 / 平台 / DMA 自旋锁**：`g_boot_lock`、外设族 `reg->lock`、`g_os_dma_lock`；
4. **Level 4 — 单设备 / 单会话自旋锁**：`sync->session.lock`、`msess->lock`、`ws->lock`、`usb_dev priv->lock`、`netdev_bridge b->lock`、`g_console.lowputc_lock`；
5. **Level 5 — 后端私有硬件自旋锁**（如存在）。

> **硬约束**：持有任何 Level-3 / Level-4 / Level-5 `spinlock_t` 期间**严禁**调用 `enter_critical_section()`、`nxsem_post()`、`wd_start()`、`wd_cancel()`、`work_queue()`、`poll_notify()` 或任何阻塞/分配原语；所有等待者摘链在自旋锁内完成，所有 `os_typed_wq_post()` 严格在释放全部自旋锁后执行。

**单锁原子会话中止 (`os_typed_session_abort`)**：
```c
typedef os_typed_waiter *(*os_typed_session_abort_hook_fn)(
  os_typed_session *sess,
  os_typed_cb_ctx *ctx);

os_result os_typed_session_abort(os_typed_session *sess,
                                 uint32_t handle_u32,
                                 uint8_t domain,
                                 os_typed_session_abort_hook_fn hook_locked,
                                 os_typed_cb_ctx *hook_ctx);
```
在单次 `sess->lock` 持有期内原子执行句柄核验、`abort_seq++` 与可选 `hook_locked(sess, hook_ctx)`（供 `uart`、`usb_serial`、`usb_bulk`、`usb_msc` 同锁置位 `poll_abort` 并摘取族内等待队列），解锁后统一执行 `os_typed_wq_post(ready)`，彻底消除拆锁中止窗口导致的新传输伪 `OS_CANCELLED`。

### 6.2 `os_typed_reg_*` 与路径/别名解析 API

```c
typedef os_result (*os_typed_close_guard_fn)(os_typed_dev_sync *sync);
typedef os_typed_listener_slot *(*os_typed_listener_detach_fn)(
  os_typed_dev_sync *sync);
typedef os_typed_waiter *(*os_typed_reset_pass1_locked_fn)(
  os_typed_dev_sync *sync);
typedef void (*os_typed_reset_pass1_drain_fn)(os_typed_dev_sync *sync);
typedef void (*os_typed_reset_pass2_fn)(os_typed_dev_sync *sync);

os_result os_typed_reg_begin_open(os_typed_registry *reg,
                                  os_typed_dev_sync *sync,
                                  uint8_t domain,
                                  uint32_t *out_handle_u32);
os_result os_typed_reg_open_immediate(os_typed_registry *reg,
                                      os_typed_dev_sync *sync,
                                      uint8_t domain,
                                      uint32_t *out_handle_u32);
os_result os_typed_reg_begin_close(os_typed_registry *reg,
                                   uint32_t handle_u32,
                                   uint8_t domain,
                                   os_typed_close_guard_fn guard_locked_fn,
                                   os_typed_dev_sync **out_sync);
os_result os_typed_reg_acquire_op(os_typed_registry *reg,
                                  uint32_t handle_u32,
                                  uint8_t domain,
                                  bool allow_isr,
                                  bool cancel_on_close,
                                  uint32_t *out_abort_seq,
                                  os_typed_dev_sync **out_sync);
os_result os_typed_reg_drain_listener_on_teardown(
  os_typed_registry *reg,
  uint32_t handle_u32,
  uint8_t domain,
  os_typed_listener_detach_fn detach_locked_fn);
void os_typed_reg_reset_two_pass(
  os_typed_registry *reg,
  os_typed_reset_pass1_locked_fn pass1_locked_fn,
  os_typed_reset_pass1_drain_fn pass1_drain_fn,
  os_typed_reset_pass2_fn pass2_fn);
os_result os_typed_resolve_alias_checked(const char *alias_name,
                                         bool optional,
                                         os_family_kind family,
                                         uint8_t domain,
                                         const struct os_device_desc **out_dev);
os_result os_typed_resolve_path_checked(const char *path,
                                        os_family_kind family,
                                        uint8_t domain,
                                        const struct os_device_desc **out_dev);
```

**关键并发与返回码契约**：
- **`os_typed_reg_begin_close`**：在 `reg->lock -> session.lock` 内，**必须先**校验句柄 `(slot, gen)` 匹配且 `_state == OS_TYPED_SESS_OPEN && !_force_reset`（不符返 `OS_NOT_FOUND`），**然后**才调用可选 `guard_locked_fn(sync)`（非阻塞、禁止加锁；如 `wdt` 检 `(caps & STOPPABLE) && running` → 返 `OS_BUSY / OS_WDT_ERR_ALREADY_RUNNING`），通过后再切 `CLOSING` 并 `abort_seq++`。
- **`os_typed_reg_acquire_op`**：单次 `reg->lock -> session.lock` 临界区，根治 6 族 `find_dev_by_slot` 解锁再锁竞态与 `timer`/`wdt` 死 `cancel_on_close` 分支；`OPENING` 恒返 `OS_NOT_FOUND`。
- **`os_typed_reg_drain_listener_on_teardown` 精确返回码（与 `dac.c:1393`/`wdt.c:1283`/`eth.c:1605`/`usb_serial.c:1918`/`uart.c:1799` 100% 对齐）**：
  - `os_typed_in_bad_thread_context()` → `OS_INVALID_CONTEXT`；
  - 句柄非法 / `reg` 中未命中 / `(slot, gen)` 不匹配 / `_state ∈ { CLOSED, OPENING }` → **`OS_NOT_FOUND`**（已关闭且已排干）；
  - 其余全部命中（`_state == OS_TYPED_SESS_OPEN || _state == OS_TYPED_SESS_CLOSING`，包含 `close()` 超时回滚回 `OPEN && !_force_reset` 的瞬态以及 `_force_reset == true`）：记录 `bool was_registered = !os_typed_session_is_resetting_locked(&sync->session);` → 调 `detach_locked_fn(sync)` 清 `listener`/`listener_mask` → 若 `!os_typed_listener_slot_pin_drain_locked(ls)` 则按 LIFO 解锁返 **`OS_BUSY`**（fail-closed！）→ 严格 LIFO 解锁 `session.lock` 与 `reg->lock`（`drain_pins` 已钉保活，严禁乱序恢复 `rflags` 致持锁开中断！）→ 调 `os_typed_listener_slot_drain_and_unpin(ls, &sync->session.lock)`（内部持 `session.lock` 转发 `os_typed_listener_slot_drain_and_unpin_unlock`）→ 返回 **`was_registered ? OS_CANCELLED : OS_UNAVAILABLE`**！（*注：防止 `close()` 回滚瞬态绕过排干导致 `waitset_adapters.h:56-59` 误放行引发监听器 UAF；`os_waitset_*_unbind()` 严格遵循 `waitset_adapters.h:56` fail-closed 白名单，仅 `OS_OK`/`OS_NOT_FOUND` 才解绑。*）
- **`os_typed_reg_reset_two_pass`（`resetting = true` 贯穿 Pass 1 + Pass 2 全程，防监听器 UAF 与重注册竞态）**：
  1. **Pass 1a**：持 `reg->lock`，若 `reg->resetting` 则在 `reg->reset_waiters` 上 `wait_force_locked`；置 **`reg->resetting = true`**（此时 `os_typed_reg_add` 返回 `OS_BUSY`）。单次遍历 `reg->head`，逐节点取 `sync->session.lock` → `mark_force_reset_locked` → 调用可选 `pass1_locked_fn(sync)`，并通过 **`os_typed_wq_splice(&ready_tail, node_ready)`** 将多节点返回的等待者链无损拼接至局部 `ready` 链。解锁 `reg->lock` 后调 `os_typed_wq_post(ready)`。
  2. **Pass 1b（`reg->head` 保持完整可见！）**：若 `pass1_drain_fn != NULL`，遍历 `head` 在锁外逐个排干监听器回调与定时器（如 `gpio` `wd_cancel`）。并发 `set_listener(h, NULL, 0)` 仍可在 `reg` 命中节点、`pin` `drain_pins` 并阻塞至回调归零（杜绝 `wdt.c:377` 所防的监听器 UAF）。
  3. **Pass 2 摘链与销毁**：取 `reg->lock`，窃取 `head = reg->head; reg->head = NULL; reg->next_slot = 0u;`（**保持 `reg->resetting = true`！**），解锁 `reg->lock`。逐节点保存 `next = cur->next; cur->next = NULL; cur->slot = 0u;`，调用 `pass2_fn(sync)`（`wait_quiesce_force` → 停硬件 → `listener_slot_wait_destroy_ready_locked` → `session_destroy()`）。
  4. **释放 `resetting` 屏障**：全部 `pass2_fn` 完成后，取 `reg->lock`，置 `reg->resetting = false;`，摘下 `reset_waiters`，解锁后 `os_typed_wq_post(reset_waiters)`。
- **旧函数退场计划**：`os_typed_reg_find()` 与 `os_typed_reg_reset()` 暂供 Waves 2–6 尚未迁移的驱动使用，待全部族迁入 `os_typed_reg_*` / `os_typed_msess_*` 后直接删除。

### 6.3 `os_typed_listener_slot` 重构（双 `os_typed_drain_ref` + `lock_update` 自钉证明）

```c
typedef struct os_typed_listener_slot
{
  os_typed_drain_ref  callbacks;      /* 在途 ISR/线程回调计数 (uint32_t) */
  os_typed_drain_ref  drain_pins;     /* teardown 排干 & lock_update 等待/持有期保活计数 */
  os_typed_wait_queue update_waiters; /* set_listener 更新者串行队列 */
  bool                updating;       /* 当前是否有更新者独占槽位 */
} os_typed_listener_slot;
```

- **精确字节对比（实算！）**：
  - ARM32 PI（`sem_t = 32 B`）：旧版 `32 + 4 + 4 + 2 + 2 + 2 + 1 (+1 pad) = 48 B` → 新版 `8 + 8 + 4 + 1 (+3 pad) =` **`24 B`（−24 B）**。
  - 64 位 Host（`sem_t = 16 B`）：旧版 `16 + 8 + 4 + 2 + 2 + 2 + 1 (+5 pad) = 40 B` → 新版 `16 + 16 + 8 + 1 (+7 pad) =` **`48 B`（+8 B）**；
    - 14 个同时嵌 `os_typed_session`（`48 → 40 B`, **−8 B**）与 `os_typed_listener_slot`（`40 → 48 B`, **+8 B**）的族在 64 位 Host 上**净变化 `0 B`**（ARM32 PI **−52 B**）；
    - `block_sync_priv`（暂未嵌 `os_typed_session`）64 位 Host 从 `160 B → 168 B ≤ 256 B`（**余量 88 B**）。
- **关键 API 变更（闭环 `drain_pins` 14 族死锁 P0 与 `wait_destroy_ready_locked` P1！）**：
  1. `os_typed_waiter *os_typed_listener_slot_leave_locked(os_typed_listener_slot *slot)`（删旧 `notify_quiesce`）。
  2. `bool os_typed_listener_slot_pin_drain_locked(os_typed_listener_slot *slot)`（返回 `os_typed_drain_try_enter_locked(&slot->drain_pins)`，修复 `core.c:1375` `UINT16_MAX` 静默丢增量 P3）。
  3. **`os_typed_waiter *os_typed_listener_slot_unpin_drain_locked(os_typed_listener_slot *slot)`**（**删除旧 `void` 版本！** 返回 `os_typed_drain_leave_locked(&slot->drain_pins)`，强制编译器捕获任何漏 post 点！）。
  4. **`void os_typed_listener_slot_drain_and_unpin_unlock(os_typed_listener_slot *slot, spinlock_t *lock, irqstate_t flags)`**（与便捷包装 `os_typed_listener_slot_drain_and_unpin(slot, lock)`）：
     ```c
     void os_typed_listener_slot_drain_and_unpin_unlock(
       os_typed_listener_slot *slot, spinlock_t *lock, irqstate_t flags)
     {
       os_typed_waiter *ready;
       os_typed_listener_slot_drain_locked(slot, lock, &flags);
       ready = os_typed_listener_slot_unpin_drain_locked(slot);
       spin_unlock_irqrestore(lock, flags);
       os_typed_wq_post(ready);
     }
     ```
  5. **`lock_update` 自钉 `drain_pins`（零调用方负担，根治 `wait_destroy_ready_locked` 死锁与 UAF！）**：
     - `os_result os_typed_listener_slot_lock_update(slot, lock, domain, out_flags)`：
       ① 校验 `NULL` → `OS_INVALID_ARGUMENT`、`up_interrupt_context()` → `OS_INVALID_CONTEXT`；
       ② 取 `*lock`，调 `if (!os_typed_drain_try_enter_locked(&slot->drain_pins))` → 解锁返 `OS_BUSY`（自钉保活 `*lock` 贯穿整个等待 + `updating` 持有期！）；
       ③ 调内部 **`wq_wait_force_impl(&slot->update_waiters, lock, &flags, 0u, listener_is_updating_locked, 0u, true)`**（`fail_on_oom = true`）：复用 `os_typed_sem_drain_guaranteed_post(&w.sem)` + `while (!os_typed_waiter_is_harvested(&w))` + `continue;`，对 **`-ECANCELED` / `-EINTR` 100% 免疫**（保住 `S1-BUG-01` `test_redteam_cancel_core_bus.c:399` 及线程取消下 `set_listener(NULL)` / `os_waitset_*_unbind()`！）；**仅**在 `os_typed_waiter_init()` OOM 且重锁后仍 `updating` 时返回 `false`，此时调 `pin_ready = os_typed_drain_leave_locked(&slot->drain_pins)` → 解锁 `*lock` → `os_typed_wq_post(pin_ready)` → 返回 `os_typed_res(OS_NO_MEMORY, domain, 0u, 0u)`（不再与 closing 混淆！）；
       ④ 置 `slot->updating = true; *out_flags = flags; return OS_RESULT_OK;`（保持 `drain_pins` 已钉！）。
     - `os_result os_typed_listener_slot_begin_update(slot, session, domain, out_flags)`：调 `lock_update(slot, &session->lock, domain, &flags)`；成功后若 `!os_typed_session_is_active_locked(session)`，记录 `code = os_typed_session_is_resetting_locked(session) ? OS_UNAVAILABLE : OS_CANCELLED`，调 `end_update(slot, &session->lock, flags)` 并返回该错误码。
     - `os_typed_listener_slot_end_update(slot, lock, flags)`：置 `slot->updating = false;` → `upd_ready = wq_harvest_all_locked(&slot->update_waiters, WOKEN)` → `pin_ready = drain_leave_locked(&slot->drain_pins)` → 解锁 `*lock` → 依次 `os_typed_wq_post(upd_ready)` 与 `os_typed_wq_post(pin_ready)`！
     - `os_typed_listener_slot_wait_destroy_ready_locked(slot, lock, flags_io)`：闭环 `for (;;)`：
       - `callbacks.count > 0u` → `os_typed_drain_wait_locked(&slot->callbacks, ...); continue;`
       - `slot->updating` → `os_typed_wq_wait_force_locked(&slot->update_waiters, ..., listener_is_updating_locked, 0u); continue;`
       - **`!slot->updating && !wq_empty(&slot->update_waiters)`** → 直接 `ready = wq_harvest_all_locked(&slot->update_waiters, WOKEN)`、解锁 `post(ready)`、重锁 `continue;`（**绝不入队死锁！**）；
       - `drain_pins.count > 0u` → `os_typed_drain_wait_locked(&slot->drain_pins, ...); continue;`
       - 四条件同时满足（`callbacks == 0 && !updating && update_waiters == NULL && drain_pins == 0`）→ `return;`！
     - *安全性证明*：任何已进入 `lock_update` 的线程在阻塞及醒后重锁期间均持 `drain_pins >= 1`，`wait_destroy_ready_locked` 必等其完成 `end_update` 或出错退钉后方返回；前置调用方仍须保证进入 `lock_update` 首次取 `*lock` 时对象存活（由 `active_ops` 或 Pass 1 未摘链的 `registry` 保障）。
  6. **双钉辅助（单锁进出，修 `adc_stream`/`can` 二次加锁 ISR P2 竞态）**：`os_typed_session_try_enter_listener_locked(s, slot)` 与 `os_typed_session_leave_listener(s, slot)`。

### 6.4 `os_typed_watcher_list` 收敛与 P3 修复

- 复用 `os_typed_wait_queue drain_waiters`（`w.tag = (uintptr_t)target`，`0` 排干全部 `active_dispatches`），删去私有 `os_typed_watcher_waiter` 与 3 个重复辅助。
- **修复 P3（`core.c:1885`）**：`watcher_release_batch_locked` 仅在 `node != NULL && old_running > 0u` 时递增 `released`，`unpin_batch_unlock` 扣减精确 `released` 而非原始 `count`。
- **修复 P3（`core.c:1760`）**：`os_typed_watcher_list_add_locked` 要求调用方在首次注册前零初始化 `os_watcher_node`（沿用 `<nuttx/typed/types.h>:150` 公开契约）；若 `wn_running(node) != 0u`（已摘链节点仍有回调在途）直接返回 `OS_BUSY`。

---

## 7. `os_typed_fifo_gate`（公平 FIFO 准入队列 — 合并 `os_typed_hw_queue`）

直接合并 7 份拷贝（`mtd`/`spi`/`i2c`/`block`/`can`/`gfx2d`/`jpeg`），不另造重叠的 `os_typed_hw_queue`。

### 7.1 结构与尺寸（零 `sem_t`，O(1) 尾插 / O(1) 传棒头出）

```c
typedef struct os_typed_fifo_gate
{
  os_typed_waiter *head;      /* 队首（最早到达的等待者） */
  os_typed_waiter *tail;      /* 队尾（O(1) 尾插，严禁调用 os_typed_wq_unlink_locked！） */
  uintptr_t        owner_tag; /* 当前持有者标签；空闲时 0 */
  bool             locked;    /* 显式占用位（允许合法 owner_tag == 0） */
} os_typed_fifo_gate; /* ARM32: 16 B; 64-bit Host: 32 B */
```

- **专属摘链 `fifo_gate_unlink_locked(g, w)`**：单向遍历同时追踪 `prev`，摘除 `w` 时若 `w == g->head` 更新 `g->head = w->next`，若 **`w == g->tail` 更新 `g->tail = prev`**，置 `w->next = NULL; w->linked = false;`。`release_locked` 弹出 `g->head` 后若 `g->head == NULL` 同步清 `g->tail = NULL`。**严禁**对 `fifo_gate` 复用单指针 `os_typed_wq_unlink_locked()`（否则会残留悬垂 `g->tail`！）。

### 7.2 零 `void *` 回调与严格快/慢路径对称语义

```c
/* 在 *lock 持有期间调用：
 * - post_grant == false：严格只读预检（可拒收 cancelled/faulted/bus_off/XIP 冲突，严禁改状态）；
 * - post_grant == true ：严格持门提交（此时 g->locked == true && g->owner_tag == tag 已成立！
 *                        若返回非 OS_OK，fifo_gate 自动调 release_locked 向下家传棒并解锁 post；
 *                        mtd 等调用方可在此原子提交 xip_state 切换）。
 */
typedef os_result (*os_typed_fifo_gate_check_fn)(os_typed_fifo_gate *gate,
                                                 uintptr_t tag,
                                                 uint32_t check_arg,
                                                 bool post_grant);

void os_typed_fifo_gate_init(os_typed_fifo_gate *g);
static inline bool os_typed_fifo_gate_is_locked(const os_typed_fifo_gate *g);
static inline uintptr_t os_typed_fifo_gate_owner_locked(const os_typed_fifo_gate *g);
os_result os_typed_fifo_gate_acquire(os_typed_fifo_gate *g,
                                     spinlock_t *lock,
                                     uintptr_t tag,
                                     uint32_t check_arg,
                                     os_deadline deadline,
                                     uint8_t domain,
                                     os_typed_fifo_gate_check_fn check_fn);
os_typed_waiter *os_typed_fifo_gate_release_locked(os_typed_fifo_gate *g);
void os_typed_fifo_gate_release(os_typed_fifo_gate *g, spinlock_t *lock);
os_typed_waiter *os_typed_fifo_gate_abort_all_locked(os_typed_fifo_gate *g,
                                                     os_typed_wait_outcome outcome);
os_typed_waiter *os_typed_fifo_gate_abort_tag_locked(os_typed_fifo_gate *g,
                                                     uintptr_t tag,
                                                     bool match_equal,
                                                     os_typed_wait_outcome outcome);
```

- **快/慢路径对称步骤**：
  1. 校验 `NULL` / `up_interrupt_context()`；取 `*lock`。
  2. 若 `!g->locked`：先置 `g->locked = true; g->owner_tag = tag;`，若 `check_fn != NULL` 调 `res = check_fn(g, tag, check_arg, true)`；失败则 `next = release_locked(g)`、解锁 `post(next)` 返 `res`，成功解锁返 `OS_RESULT_OK`（零 `nxsem_init`）。
  3. 门忙时：若 `check_fn != NULL` 调 `res = check_fn(g, tag, check_arg, false)`（只读预检）；失败解锁返 `res`。
  4. **立即截止时间快拒**：若 `deadline.monotonic_ns == 0u || os_typed_deadline_expired(deadline)` → 解锁返 `OS_TIMEOUT`（零 `nxsem_init`）。
  5. 解锁 → `os_typed_waiter_init(&w, tag)`（失败返 `OS_NO_MEMORY`）→ 重锁。
  6. 若 `!g->locked`：同步骤 2（先占门再调 `check_fn(..., true)`；解锁销毁 `&w` + `post(next)` 返回）。
  7. 若 `check_fn != NULL` 复检 `check_fn(..., false)`；失败解锁销毁 `&w` 返回。
  8. O(1) 尾插 `w`（复位 `outcome = NONE; linked = true;`）→ 解锁 → `wres = os_typed_sem_wait_deadline(&w.sem, deadline, domain)` → 重锁。
  9. 若 `w.linked`：`fifo_gate_unlink_locked(g, &w)` → 解锁销毁 `&w` → 返 `wres.code != OS_OK ? wres : OS_TIMEOUT`。
  10. 否则（`os_typed_waiter_is_harvested(&w) == true`）：若 `wres.code != OS_OK` 解锁 `os_typed_sem_drain_guaranteed_post(&w.sem)` 重锁；判 `w.outcome`：`CANCELLED → OS_CANCELLED`，`REJECTED → OS_BUSY`，`WOKEN`（已接棒！）调 `check_fn(..., true)`（失败则 `next = release_locked(g)`）；解锁后 `os_typed_waiter_destroy(&w)` + `os_typed_wq_post(next)` 返回。

### 7.3 7 大消费者映射

| 驱动族 | `tag` | `check_arg` | `abort_tag_locked` 用法 | 修复缺陷 |
|---|---|---|---|---|
| `mtd` | `(uintptr_t)kind` | `start_abort_seq` | `match_equal=false, tag=XIP_EXIT, REJECTED` (`OS_BUSY`) | 删 245 LOC `mtd_io_waiter` |
| `spi` / `i2c` | `(uintptr_t)session` | `start_abort_seq` | `match_equal=true, tag=session, CANCELLED` | 删 2 份 `*_bus_waiter` |
| `gfx2d` / `jpeg` | `(uintptr_t)sess` | `start_abort_seq` | `match_equal=true, tag=sess, CANCELLED` | **修 P3 锁内 `nxsem_init`** + 删 380 LOC |
| `block` | `0u` | `start_abort_seq` | `abort_all_locked(CANCELLED)` | 删 `block_io_waiter` |
| `can` | `0u` | `start_abort_seq` | `abort_all_locked(CANCELLED)` | **修 P2 4 处锁内 `nxsem_init`** (`L326,494,628,703`) |

---

## 8. `os_typed_multi_session`（`core/multi_session.{h,c}`）

统一 **`crc` / `rng` / `gfx2d` / `jpeg` / `rtc`** 5 族（Wave 2 净删 ~4,180 LOC）及 **`shared_bus`（`spi` / `i2c`）**。

### 8.1 O(1) 可增长槽位目录（合规 `PRODUCT-ARCHITECTURE.md` §5.9）

```c
typedef struct os_typed_msess_slot
{
  struct os_typed_msess_dev  *dev;
  struct os_typed_msess_node *node;
  uint16_t                    generation; /* 唯一代际真相源（1..65535；0 表示空闲） */
  uint16_t                    next_free;  /* 1-based 空闲单链索引，0 表示链尾 */
} os_typed_msess_slot; /* ARM32: 12 B; 64-bit: 24 B */

typedef struct os_typed_msess_registry
{
  os_typed_registry    reg;        /* 设备链表 + lock + resetting 屏障 */
  os_typed_msess_slot *slots;      /* 1-based 动态数组（cap = 0, 8, 16, ..., 65535） */
  uint32_t             slot_cap;   /* 索引 1..slot_cap 映射 slots[i - 1u] */
  uint32_t             total_open; /* 跨全部设备当前活跃会话总数 */
  uint16_t             free_head;  /* 1-based 空闲槽头；0 表示满 */
  uint16_t             last_gen;   /* 跨 reset 单调代际种子 */
} os_typed_msess_registry;

#define OS_TYPED_MSESS_REGISTRY_INIT { OS_TYPED_REGISTRY_INIT, NULL, 0u, 0u, 0u, 0u }
```

- **代际递增**：每次占槽执行 `reg->last_gen = os_handle_next_gen(reg->last_gen);`（自动跳过 `0`，单调跨 `1..65535` 含跨 reset 防碰撞）。
- **峰值堆回收**：不仅 `family_reset()` 结束时，**`os_typed_msess_close()` Phase 3 在 `reg->total_open == 0u` 时**亦在 `reg->reg.lock` 下取走 `reg->slots` 置空（`slot_cap = 0u; free_head = 0u;`），并在锁外 `os_typed_free()` 立即回收峰值堆内存（`last_gen` 保持不重置！）。

### 8.2 精简节点、设备与 8 个正交回调（0 YAGNI，0 `void *`）

```c
typedef enum os_typed_msess_state
{
  OS_TYPED_MSESS_OPEN    = 0u,
  OS_TYPED_MSESS_CLOSING = 1u /* 已删不可达 OS_TYPED_MSESS_CLOSED */
} os_typed_msess_state;

typedef enum os_typed_msess_timeout_policy
{
  OS_TYPED_MSESS_KEEP_CLOSING = 0u, /* crc/rng/gfx2d/jpeg：超时保持 CLOSING 允许重试 */
  OS_TYPED_MSESS_ROLLBACK     = 1u  /* rtc/spi/i2c：超时且仍注册时回滚回 OPEN */
} os_typed_msess_timeout_policy;

/* 嵌入家族 session 结构体第 1 个成员（_Static_assert(offsetof(T, base) == 0u)）；
 * 统一由 os_typed_zalloc 分配、os_typed_free 释放（删多余 free_node 回调）。
 * 删重复 node->generation（唯一真相源为 reg->slots[session_id - 1u].generation）。
 */
typedef struct os_typed_msess_node
{
  struct os_typed_msess_node *next;
  os_typed_drain_ref          ops;               /* 在途 op + 栈上多等待者 */
  uint32_t                    abort_seq;
  uint16_t                    session_id;        /* 1..65535 */
  os_typed_msess_state        state;
  bool                        close_in_progress;
} os_typed_msess_node; /* ARM32: 28 B; 64-bit: 40 B */

typedef struct os_typed_msess_ops
{
  os_result (*on_first_open)(struct os_typed_msess_dev *dev,
                             os_typed_msess_node *first_node);     /* 1. 持 lifecycle_lock，无 spinlock */
  void      (*on_last_close)(struct os_typed_msess_dev *dev);      /* 2. 持 lifecycle_lock，无 spinlock */
  os_result (*can_open_locked)(struct os_typed_msess_dev *dev,
                               const os_typed_msess_node *cand);   /* 3. 可选：如 SPI cs_id 去重 */
  os_result (*can_close_locked)(struct os_typed_msess_dev *dev,
                                os_typed_msess_node *node);        /* 4. 可选：如 RTC watcher_count==0 */
  os_typed_waiter *(*on_abort_session_locked)(
    struct os_typed_msess_dev *dev,
    os_typed_msess_node *node,
    bool *out_need_post);                                          /* 5. 可选：置 *out_need_post=true 必配 1 次 lifecycle_ref pin */
  void      (*on_abort_post)(struct os_typed_msess_dev *dev);      /* 6. 可选：锁外唤醒，无 node 形参（零 Heap-UAF！） */
  void      (*on_reset_pass1_drain)(struct os_typed_msess_dev *dev); /* 7. 可选：Pass 1b 排干（如 RTC watchers） */
  void      (*on_reset_destroy)(struct os_typed_msess_dev *dev);   /* 8. 可选：合并硬件复位 + 销毁家族锁/sem */
  os_typed_msess_timeout_policy timeout_policy;
} os_typed_msess_ops;

typedef struct os_typed_msess_dev
{
  os_typed_reg_node         reg_node;
  spinlock_t                lock;
  os_typed_pi_lock          lifecycle_lock;
  os_typed_drain_ref        lifecycle_ref;  /* 替代 lifecycle_inflight + 100 us 轮询 */
  os_typed_wait_queue       close_waiters;  /* 替代 1000 us close_in_progress 轮询 */
  os_typed_msess_node      *sessions_head;
  const os_typed_msess_ops *ops;
  uint32_t                  open_count;     /* 持 lifecycle_lock 时 open_count>0 <=> 已开硬件（删冗余 hw_opened！） */
  uint32_t                  max_sessions;   /* 0 = 不限；>0 = 软上限 */
  uint8_t                   domain;
  bool                      registered;     /* 唯一注册态真相源 */
  bool                      initialized;    /* 从 shared_bus 上移入尾填充（0 额外字节！） */
} os_typed_msess_dev; /* ARM32: 76 B; 64-bit Host: 96 B */
```

### 8.3 4 阶段生命周期与防双重 Heap-UAF 证明（闭环 R2-P0-1 / R1-P1-4 / R1-P1-5）

1. **锁序**：`dev->lifecycle_lock < family_hw_lock < reg->reg.lock < dev->lock`。
2. **全入口强制 `!dev->registered` 守卫（闭环 R2-P0-1 第 1 半！）**：
   - `os_typed_msess_acquire_op`、`os_typed_msess_abort`、`os_typed_msess_close` Phase 1 在 `reg->reg.lock -> dev->lock` 内通过 `reg->slots[id - 1u]` O(1) 命中 `(dev, node)` 后，**必须无条件先验 `if (!dev->initialized || !dev->registered) return OS_NOT_FOUND;`**（杜绝 Pass 2 摘链后 O(1) 槽位目录绕过 `reg->reg.head` 命中正在 reset 的设备并触发并发 `os_typed_free(node)`！）。
3. **`os_typed_msess_register_or_update()`**：在单次 `reg->reg.lock -> dev->lock` 内执行忙检（`open_count > 0u || lifecycle_ref.count > 0u || !wq_empty(&close_waiters) || sessions_head != NULL`）并调 `update_locked_fn(dev)` 更新 `hw`/`info`（修重注册 TOCTOU P3）。
4. **`os_typed_msess_open(reg, dev, caller_node, out_handle_u32)`（闭环 R1-P1-5 / R2-P2-5；失败时 `caller_node` 仍归调用方所有并由调用方释放！）**：
   - ① **锁前快筛**：在 `spin_lock_irqsave(&dev->lock)` 之前先检 `if (!__atomic_load_n(&dev->initialized, __ATOMIC_ACQUIRE))` 返 **`OS_UNAVAILABLE`**（与 §9 `xfer_done` 一致，防触碰未初始化的 `dev->lock`）；随后在 `reg->reg.lock -> dev->lock` 下校验：`if (!dev->initialized || !dev->registered || reg->reg.resetting)` 统一返 **`OS_UNAVAILABLE`**（与全 7 族实码及步骤 ⑤ 一致；`OS_NOT_FOUND` 仅用于 `acquire_op`/`abort`/`close` 句柄查找！）；**先钉 `os_typed_drain_try_enter_locked(&dev->lifecycle_ref)`**（失败返 `OS_BUSY`；此后**全部出口含错误与回滚均释放 `lifecycle_ref`**！）。
   - ② 获取 `dev->lifecycle_lock`。
   - ③ 持 `dev->lock` 复检 `dev->registered`（否则解锁释放返 **`OS_UNAVAILABLE`**）、`max_sessions == 0 || open_count < max_sessions` 及可选 `ops->can_open_locked(dev, caller_node)`（消除 SPI `cs_id` 并发重开 TOCTOU `spi.c:1011-1023`！）；快照 `bool first_open = (dev->open_count == 0u);`。
   - ④ 若 `first_open && ops->on_first_open != NULL`，锁外（持 `lifecycle_lock`）调用 `on_first_open(dev, caller_node)`；失败释放 `lifecycle_lock` 与 `lifecycle_ref` 返错。
   - ⑤ **锁外扩容 + 同锁占槽循环**（持 `lifecycle_lock` 串行化同设备 `open_count`/`sessions_head`；错误码均按 `dev->domain` 封装）：
     ```c
     os_typed_msess_slot *to_free = NULL;
     os_result res = OS_RESULT_OK;
     rflags = spin_lock_irqsave(&reg->reg.lock);
     dflags = spin_lock_irqsave(&dev->lock);
     for (; ; )
       {
         if (!dev->registered || reg->reg.resetting)
           {
             res = os_typed_res(OS_UNAVAILABLE, dev->domain, 0u, 0u);
             break;
           }
         if (reg->free_head != 0u)
           {
             /* 同一次持锁内直接占槽！ */
             uint16_t id = reg->free_head;
             os_typed_msess_slot *sl = &reg->slots[id - 1u];
             reg->free_head = sl->next_free;
             reg->last_gen = os_handle_next_gen(reg->last_gen);
             sl->dev = dev; sl->node = caller_node;
             sl->generation = reg->last_gen; sl->next_free = 0u;
             os_typed_drain_init(&caller_node->ops);
             caller_node->abort_seq = 0u;
             caller_node->session_id = id;
             caller_node->state = OS_TYPED_MSESS_OPEN;
             caller_node->close_in_progress = false;
             caller_node->next = dev->sessions_head;
             dev->sessions_head = caller_node;
             dev->open_count++;
             reg->total_open++;
             *out_handle_u32 = os_handle_pack(id, reg->last_gen);
             res = OS_RESULT_OK;
             break;
           }
         if (to_free != NULL)
           {
             /* 兄弟线程已扩容但重锁前已被占满：先锁外释放防覆盖泄漏，再重锁下一轮 */
             spin_unlock_irqrestore(&dev->lock, dflags);
             spin_unlock_irqrestore(&reg->reg.lock, rflags);
             os_typed_free(to_free);
             to_free = NULL;
             rflags = spin_lock_irqsave(&reg->reg.lock);
             dflags = spin_lock_irqsave(&dev->lock);
             continue;
           }
         if (reg->slot_cap >= (uint32_t)UINT16_MAX)
           {
             res = os_typed_res(OS_NO_MEMORY, dev->domain, 0u, 0u);
             break;
           }
         uint32_t new_cap = (reg->slot_cap == 0u) ? 8u
                          : ((reg->slot_cap > (uint32_t)UINT16_MAX / 2u)
                               ? (uint32_t)UINT16_MAX : reg->slot_cap * 2u);
         spin_unlock_irqrestore(&dev->lock, dflags);
         spin_unlock_irqrestore(&reg->reg.lock, rflags);
         os_typed_msess_slot *new_slots =
           (os_typed_msess_slot *)os_typed_zalloc((size_t)new_cap * sizeof(*new_slots));
         if (new_slots == NULL)
           {
             res = os_typed_res(OS_NO_MEMORY, dev->domain, 0u, 0u);
             goto rollback_unlocked;
           }
         rflags = spin_lock_irqsave(&reg->reg.lock);
         dflags = spin_lock_irqsave(&dev->lock);
         if (!dev->registered || reg->reg.resetting)
           {
             to_free = new_slots;
             res = os_typed_res(OS_UNAVAILABLE, dev->domain, 0u, 0u);
             break;
           }
         if (reg->free_head != 0u || reg->slot_cap >= new_cap)
           {
             to_free = new_slots; /* 兄弟线程已先扩容或归还槽位；不解锁，下轮直接占槽 */
           }
         else
           {
             uint32_t old_cap = reg->slot_cap;
             os_typed_msess_slot *old_slots = reg->slots;
             if (old_cap > 0u && old_slots != NULL) /* 零 memcpy(dst, NULL, 0) UB！ */
               {
                 memcpy(new_slots, old_slots, (size_t)old_cap * sizeof(*new_slots));
               }
             for (uint32_t i = old_cap + 1u; i <= new_cap; i++) /* 必须 uint32_t 防 65535 溢出！ */
               {
                 new_slots[i - 1u].next_free = (i < new_cap) ? (uint16_t)(i + 1u) : 0u;
               }
             reg->slots = new_slots;
             reg->slot_cap = new_cap;
             reg->free_head = (uint16_t)(old_cap + 1u);
             to_free = old_slots; /* 不解锁，下轮同锁直接占槽 */
           }
       }
     spin_unlock_irqrestore(&dev->lock, dflags);
     spin_unlock_irqrestore(&reg->reg.lock, rflags);
     os_typed_free(to_free); /* NULL-safe */
     rollback_unlocked:
     if (res.code != OS_OK && first_open && ops->on_last_close != NULL)
       {
         ops->on_last_close(dev); /* 仍持 lifecycle_lock 与 lifecycle_ref，零 UAF！ */
       }
     os_typed_pi_lock_release(&dev->lifecycle_lock);
     os_typed_drain_leave(&dev->lifecycle_ref, &dev->lock);
     return res;
     ```
5. **`os_typed_msess_abort(reg, handle_u32)`**：`reg->reg.lock -> dev->lock` 验 `dev->registered` 与 `node->state == OPEN` → `node->abort_seq++` → `bool need_post = false; wake = ops->on_abort_session_locked(dev, node, &need_post);` → 解锁 → `os_typed_wq_post(wake)` → 若 `need_post && ops->on_abort_post != NULL` 调 **`ops->on_abort_post(dev)`**（**无 `node` 参数，零 UAF**）。
6. **`os_typed_msess_close(reg, handle_u32, deadline)`（根治 `rtc_close()` 持 `lifecycle_lock` 阻塞 P2！）**：
   - **Phase 1（不持 `lifecycle_lock`）**：`reg->reg.lock -> dev->lock` O(1) 命中槽位 → 验 `dev->initialized && dev->registered` → **`KEEP_CLOSING` 重试准入规则**：仅当 `!node->close_in_progress && (node->state == OS_TYPED_MSESS_OPEN || (ops->timeout_policy == OS_TYPED_MSESS_KEEP_CLOSING && node->state == OS_TYPED_MSESS_CLOSING))` 时允许进入（否则返 `OS_NOT_FOUND`）→ 验 `can_close_locked` → 钉 `dev->lifecycle_ref` → 置 `state = CLOSING, close_in_progress = true, abort_seq++` → 调 `on_abort_session_locked(dev, node, &need_post)` → 解锁 → `wq_post(wake)` + 若 `need_post` 调 `on_abort_post(dev)`。
   - **Phase 2（严格在 `lifecycle_lock` 外！）**：`os_typed_drain_wait_deadline_locked(&node->ops, &dev->lock, &flags, deadline, dev->domain)`；超时按 `timeout_policy` 保持 `CLOSING` 或（若 `dev->registered`）回滚 `OPEN`，清 `close_in_progress = false`、摘 `dev->close_waiters`、解锁 `post` 并释放 `lifecycle_ref`。
   - **Phase 3**：`pi_lock_acquire(&dev->lifecycle_lock, deadline, domain)`（超时同上回滚）→ `reg->reg.lock -> dev->lock` 从 `sessions_head` 摘链、归还 `slots[id - 1u]`（清 `dev/node/generation = 0` 并压回 `free_head`）、`dev->open_count--`、`reg->total_open--`；若 `reg->total_open == 0u` 取走 `slots` 置空供锁外释放；记 `bool last_close = (dev->open_count == 0u);`；摘 `dev->close_waiters`；解锁 `dev->lock` 与 `reg->reg.lock` → `wq_post(cw_ready)` + 锁外 `os_typed_free(old_slots)` → 若 `last_close && ops->on_last_close != NULL` 调 `on_last_close(dev)` → 释放 `lifecycle_lock` → **先 `os_typed_free(node)` 再 `os_typed_drain_leave(&dev->lifecycle_ref, &dev->lock)`**（确保 `family_reset` Phase C 返回时零瞬态未释 `node`！）。
7. **`os_typed_msess_family_reset(reg)`（闭环 R2-P0-1 第 2 半 + R1-P1-4 精确计数 `post_count`！）**：
   - **Pass 1**（`reg.resetting = true` 贯穿至 Pass 2 全部结束！保持 `reg.head` 可见供并发 `rtc_remove_watcher` 排干）：对每台设备置 `dev->registered = false`；遍历 `sessions_head`，置 `state = CLOSING; abort_seq++;`，调 `on_abort_session_locked(dev, s, &need_post)`，**累加 `uint32_t post_count += need_post ? 1u : 0u;`** 并拼接 `ready` 链；解锁后 `os_typed_wq_post(ready)` 并循环 **`for (uint32_t k = 0u; k < post_count; k++) ops->on_abort_post(dev);`**（精确 1:1 匹配 `lifecycle_ref` pin/unpin，零位掩码吞 unpin！）；若 `on_reset_pass1_drain != NULL` 执行排干。
   - **Pass 2 摘链**：原子窃取 `head = reg.head; reg.head = NULL; reg.next_slot = 0u;`（**保持 `reg.resetting = true`**）。
   - **Phase B（严格优先级 + 每次重扫，零 Heap-UAF 证明！）**：
     ```c
     dflags = spin_lock_irqsave(&dev->lock);
     for (; ; )
       {
         os_typed_msess_node *busy_ops = NULL;
         bool any_closing = false;
         for (os_typed_msess_node *s = dev->sessions_head; s != NULL; s = s->next)
           {
             if (s->close_in_progress) { any_closing = true; break; }
             if (busy_ops == NULL && s->ops.count > 0u) { busy_ops = s; }
           }
         if (any_closing)
           {
             os_typed_wq_wait_force_locked(&dev->close_waiters, &dev->lock, &dflags,
                                           0u, msess_any_close_in_progress_locked, 0u);
             continue; /* 必须从 sessions_head 重新扫描！ */
           }
         if (busy_ops != NULL)
           {
             /* 证明：Pass 1 已置 dev->registered = false，close() Phase 1 拒收新 closer；
              * 且此时全部旧 closer 已退出（any_closing == false），故 busy_ops 绝不会被任何
              * 并发线程 os_typed_free()！
              */
             os_typed_drain_wait_locked(&busy_ops->ops, &dev->lock, &dflags);
             continue; /* 必须从 sessions_head 重新扫描！ */
           }
         break;
       }
     ```
   - **Phase C**：在 `dev->lock` 下先发布 **`__atomic_store_n(&dev->initialized, false, __ATOMIC_RELEASE)`** → **`os_typed_drain_wait_locked(&dev->lifecycle_ref, &dev->lock, &dflags)`**（锁外等完 `lifecycle_ref == 0`，不持 `lifecycle_lock`！）→ 解锁 → `pi_lock_acquire_force(&dev->lifecycle_lock)` → 若 `dev->open_count > 0u && ops->on_last_close != NULL` 调 `on_last_close(dev)` → 在 **`reg->reg.lock -> dev->lock`** 下摘取 `dev->sessions_head` 逐节点清 `reg->slots[id - 1u]`（`dev/node/generation = 0` 并压回 `free_head`）与 `reg->total_open--`、置 `dev->open_count = 0u`，解锁后逐节点 `os_typed_free(s)` → 释放 `lifecycle_lock` → 调 `ops->on_reset_destroy(dev)`（含硬件复位与私有锁/sem 销毁）→ `pi_lock_destroy(&dev->lifecycle_lock)`。
   - **收尾**：全部设备完成后持 `reg->reg.lock`，若 `reg->reg.head == NULL && reg->total_open == 0u` 取走 `slots` 置空，清 **`reg->reg.resetting = false`**，摘 `reset_waiters`，解锁后 `os_typed_free(old_slots)` 与 `os_typed_wq_post(reset_waiters)`。

### 8.4 全 7 族 `sync_storage` 精确字节预算表（经实码逐字段核验，**0 个 `*_storage.h` 需扩容**）

> ARM32 按最宽 `CONFIG_PRIORITY_INHERITANCE` 下 `sem_t = 32 B`、`spinlock_t = 4 B` 计算；64 位 Host 按 `host_runtime.c` `sem_t = 16 B`、`spinlock_t = 8 B` 实算。  
> `os_typed_msess_dev` = **76 B (ARM32)** / **96 B (Host64)**（`reg_node` 8/16 + `lock` 4/8 + `lifecycle_lock` 32/16 + `lifecycle_ref` 8/16 + `close_waiters` 4/8 + `sessions_head` 4/8 + `ops` 4/8 + `open_count` 4/4 + `max_sessions` 4/4 + `domain+registered+initialized+pad` 4/8）。

| 驱动族 | `*_storage.h` 容量 | 实码 `*_sync_priv` 组成 | ARM32 实算 | Host64 实算 | 最小余量 | 是否扩容 |
|---|---:|---|---:|---:|---:|---|
| `crc` | `sync_storage[24]` (**192 B**) | `msess` + `hw_lock` (32/16) | **108 B** | **112 B** | **80 B** | **否**（保 `sizeof==272/288`） |
| `rng` | `sync_storage[24]` (**192 B**) | `msess` + `hw_lock` (32/16) | **108 B** | **112 B** | **80 B** | **否** |
| `gfx2d` | `sync_storage[24]` (**192 B**) | `msess` + `fifo_gate` (16/32) + `batch_done_sem` (32/16) + `uint16_t hw_surface_align` (4/8含pad, `gfx2d.c:75`) | **128 B** | **152 B** | **40 B** | **否** |
| `jpeg` | `sync_storage[24]` (**192 B**) | `msess` + `fifo_gate` (16/32) + `atomic_bool cancel_flag` + `uint16_t hw_surface_align` (4/8含pad, **无 `sem_t`**, `jpeg.c:56-66`) | **96 B** | **136 B** | **56 B** | **否** |
| `rtc` | `sync_storage[24]` (**192 B**) | `msess` + `hw_lock` (32/16) + `watcher_list` (12/24) + `alarm_waiters` (4/8) | **124 B** | **144 B** | **48 B** | **否** |
| `i2c` | `sync_storage[24]` (**192 B**) | `os_typed_shared_bus` | **140 B** | **168 B** | **24 B** | **否** |
| `spi` | `sync_storage[32]` (**256 B**) | `os_typed_shared_bus` | **140 B** | **168 B** | **88 B** | **否** |

---

## 9. `os_typed_shared_bus`（`core/shared_bus.{h,c}`）

直接组合 `os_typed_msess_dev` + `os_typed_fifo_gate` + 统一 `xfer_done_sem`，消除 `spi.c` / `i2c.c` **~850 LOC（64.5%）** 克隆及各 **4 个冗余/死字段**（`xfer_launching_step`、`xfer_dma_mode`、`xfer_pending_step_done`、`xfer_pending_status`）。

```c
typedef struct os_typed_shared_bus_ops
{
  os_result (*on_first_open)(struct os_typed_shared_bus *bus,
                             os_typed_msess_node *first_session);
  void      (*on_last_close)(struct os_typed_shared_bus *bus);
  os_result (*can_open_locked)(struct os_typed_shared_bus *bus,
                               const os_typed_msess_node *cand); /* 如 SPI cs_id 去重 */
  void      (*hw_abort_xfer)(struct os_typed_shared_bus *bus);   /* 锁外调用 */
  void      (*on_reset_destroy)(struct os_typed_shared_bus *bus);
} os_typed_shared_bus_ops;

typedef struct os_typed_shared_bus
{
  os_typed_msess_dev             msess;         /* 首成员；含 initialized（0 额外字节！） */
  os_typed_fifo_gate             gate;          /* 公平 FIFO 仲裁 (tag = (uintptr_t)session) */
  sem_t                          xfer_done_sem; /* SEM_PRIO_NONE；复用 msess.lifecycle_ref 钉 ISR */
  const os_typed_shared_bus_ops *bus_ops;
  os_result                      xfer_status;
  bool                           xfer_active;   /* 仅 IRQ/DMA 步进中为 true（Poll 恒为 false） */
  volatile bool                  poll_abort;    /* __atomic_store/load，兼容 const volatile bool* */
} os_typed_shared_bus; /* ARM32: 140 B; 64-bit Host: 168 B */
```

**关键并发细节（闭环 R2-P2-6）**：
1. **`os_result os_typed_shared_bus_begin_step(bus, sess, start_abort_seq)`**：在 `msess.lock` 下**先校验** `sess->state == OS_TYPED_MSESS_CLOSING || sess->abort_seq != start_abort_seq` → 若已取消直接返回 `OS_CANCELLED`（不置 `xfer_active`）；否则清 `xfer_done_sem`（入锁前 `os_typed_sem_drain`）、`__atomic_store_n(&bus->poll_abort, false, __ATOMIC_RELEASE)`、置 `xfer_active = true; xfer_status = OS_RESULT_OK;` 返回 `OS_RESULT_OK`。
2. **`os_result os_typed_shared_bus_begin_poll(bus, sess, start_abort_seq)`**：供 Poll 传输（含 `OS_SPI_POLL_FASTPATH_BYTES` 微包）在调 `hw->ops->xfer_poll(..., os_typed_shared_bus_poll_abort_ptr(bus))` 前调用：在 `msess.lock` 下检查 `sess->state == CLOSING || sess->abort_seq != start_abort_seq`（已取消则返 `OS_CANCELLED`，**绝不吞掉 `acquire_op → xfer_poll` 窗口内的 `abort()`**！），否则条件清零 `__atomic_store_n(&bus->poll_abort, false, __ATOMIC_RELEASE)`（**防止上一会话残留 `poll_abort` 串扰**！）。
3. **`os_typed_shared_bus_xfer_done(bus, status)`（ISR-safe）**：快筛 `__atomic_load_n(&bus->msess.initialized, __ATOMIC_ACQUIRE)` → 持 `msess.lock` 复检 `initialized && bus->xfer_active` → 写 `bus->xfer_status = status; bus->xfer_active = false;` → **`bool wake = os_typed_drain_try_enter_locked(&bus->msess.lifecycle_ref);`**（显式检查返回值！）→ 解锁 → 仅当 `wake == true` 时执行 `nxsem_post(&bus->xfer_done_sem)` 并 `os_typed_drain_leave(&bus->msess.lifecycle_ref, &bus->msess.lock)`。
4. **`on_abort_session_locked` / `on_abort_post`**：对持门会话置 `poll_abort = true (RELEASE)`；**仅当 `bus->xfer_active == true`**（非 Poll，修 P3 `spi.c:1223`/`i2c.c:1228`）且 `os_typed_drain_try_enter_locked(&bus->msess.lifecycle_ref)` 成功时，置 `*out_need_post = true`；锁外 `on_abort_post(dev)` 执行 `nxsem_post(&bus->xfer_done_sem)` + `os_typed_drain_leave(&dev->lifecycle_ref, &dev->lock)`（1:1 精确配对）。
5. **Phase C 销毁序**：`multi_session` Phase C 先发布 `msess.initialized = false (RELEASE)`、再等 `msess.lifecycle_ref == 0u`，最后调 `on_reset_destroy` 安全执行 `nxsem_destroy(&bus->xfer_done_sem)`。
6. **ABI 零强转**：`backend/spi.h:40` `xfer_poll` 形参为 `const volatile bool *abort_flag`；`os_typed_shared_bus_poll_abort_ptr(bus)` 直接返回 `&bus->poll_abort`，`-Wall -Wextra -Werror` 零告警。

---

## 10. 公共杂项原语与 `!CONFIG_OS_DMA` 链接缺陷修复

| 符号 | 位置 | 作用 / 根治问题 |
|---|---|---|
| `void os_typed_force_wait_backoff(void)` | `core/internal.h` + `core.c` | 导出原 `static typed_force_wait_backoff()`（`os_typed_sleep_us(100u)` + NuttX `sched_yield()`），仅用于 `-ECANCELED`/OOM 紧急退避 |
| `void os_typed_mutex_lock_force(mutex_t *m)` | `core/internal.h` + `core.c` | 循环 `nxmutex_lock(m) != 0` 调 `os_typed_force_wait_backoff()`（`m == NULL \|\| up_interrupt_context()` 返回） |
| `bool os_typed_in_bad_thread_context(void)` | `core/internal.h` (`static inline`) | `up_interrupt_context() \|\| os_typed_irqs_disabled()`；替代 4 份拷贝并补齐 5 族缺失校验 |
| `os_typed_next_pow2_u32` / `os_typed_next_pow2_size` | `core/internal.h` (`static inline`) | 溢出返回 `0`；供 `surface.c:152` 与 `dma_heap.c:36` 共享 |
| `#define OS_DMA_MAX_MASTERS UINT8_C(64)` | `core/internal.h` | 替代 `surface.c:187,275` 魔法数 `64u`（不改公开头 `dma.h`） |
| `os_result os_typed_validate_cpu_span_in_windows(...)` | `core/internal.h` + `core.c` | 无条件编译（含 Host 单测）；**Wave 1 同步将 `platform/dma_topology.c:948-1006` 替换为 2 行转发调用**（立即消去 −55 LOC 重复！） |
| `os_result os_dma_validate_cpu_span_access(addr, len, req_access)` | `core.c`（`#if defined(__NuttX__) && !defined(CONFIG_OS_DMA)`） | **修复 P2 链接缺陷（`core/internal.h:347`）**，与 `dma_topology.c:1008-1052` 逐条一致：`len == 0u → OS_RESULT_OK`；`req_access == 0u \|\| (req_access & ~valid_mask) != 0u \|\| addr == 0u \|\| addr > UINTPTR_MAX - (len - 1u) → os_typed_res(OS_INVALID_ARGUMENT, OS_DOMAIN_MEMORY, 0u, 0u)`；`plat_windows == NULL \|\| plat_count == 0u → OS_RESULT_OK`；否则调 `os_typed_validate_cpu_span_in_windows(...)`（错误域 `OS_DOMAIN_MEMORY`） |

### 10.1 头文件包含与类型安全边界
- **零 `#include "../..."`**：全部文件使用命名空间式逻辑路径（`<drivers/typed/core/...>`、`<nuttx/typed/...>`）。
- **零裸 `void *`**：公开头（`nuttx/include/nuttx/typed/**/*.h`）及所有新增内部原语均为 **0 处裸 `void *`**（全 `OS_CONTAINER_OF`）；`core/internal.h` 仅保留既有 3 个 C 分配器薄包装 `os_typed_{malloc,zalloc,free}`（`L85-87`）。

---

## 11. `core/surface.c` 重构（`9.1 → 9.7+ / 10`，`837 → ~610 LOC`）

### 11.1 导出单一描述符校验真相源 `os_surface_desc_valid()`

在 `<nuttx/typed/backend/surface.h>` 声明（三个输出指针均可为 `NULL`；入口先清零非 `NULL` 输出指针）：

```c
bool os_surface_desc_valid(const os_surface *s,
                           uintptr_t *out_cpu_base,
                           uint32_t *out_bpp,
                           uint32_t *out_used_bytes);
```

校验顺序：`s != NULL` → `(flags & ~OS_SURFACE_VALID_FLAGS) == 0u` → `_map_state <= OS_SURFACE_MAP_STATE_RO` → **`!((flags & READ_ONLY) && !(flags & EXTERNAL))`** → `base/bpp/width/height/stride_bytes/size_bytes` 均非 0 → `stride >= width * bpp` 与 `stride <= UINT32_MAX / height` → `size_bytes >= used` 与 **`base <= UINTPTR_MAX - ((size_t)size_bytes - 1u)`** → `band_is_canonical(C)`、`band_is_canonical(H)`、`!bands_overlap(C, H)`。

**三处调用方实码差异核对（闭环 R1-P2-10！）**：

| 调用方 | 现行位置 | 错误码优先级 / 差异 | 接入方式 |
|---|---|---|---|
| `gfx2d` | `gfx2d.c:483-531`（60 L） | **100% 一致**（额外获 `!(RO && !EXTERNAL)`） | Wave 2 直接调 `os_surface_desc_valid` |
| `jpeg` | `jpeg.c:464-512`（60 L） | **100% 一致**（额外获 `!(RO && !EXTERNAL)`） | Wave 2 直接调 `os_surface_desc_valid` |
| `display` | `display.c:806-854` | **精确错误码顺序**：`L821-826` 先检 `cpu_addr==0 \|\| size==0 \|\| stride==0 \|\| w==0 \|\| h==0 \|\| _map_state>RO` → `OS_INVALID_ARGUMENT`；**然后** `L827` 才检 `bpp==0 \|\| !(supported_formats & BIT(format))` → `OS_UNSUPPORTED`！（且原实现漏检脏行带规范性/重叠与指针回绕 P3） | Wave 5 保持 `fb_is_display_eligible` → 零几何/`_map_state` (`OS_INVALID_ARGUMENT`) → 格式支持 (`OS_UNSUPPORTED`) 的精确顺序，随后调 `os_surface_desc_valid(fb, &cpu_addr, &bpp, NULL)` |

### 11.2 精确修复 `WRITE_DISCARD` 裁剪漏洞（**保住 LVGL v9 50× 加速契约！**）

- **精确硬件机理**：因 `C ∩ H = ∅`，`H` 覆盖的行在 CPU D-Cache 中持有的是可能陈旧的 ***clean* 缓存行**（DMA 前旧读或 Cortex-M7 投机预取），而非 CPU 脏行。当 `H` **非空**且调用 `os_surface_map_cpu(surf, OS_SURFACE_MAP_WRITE_DISCARD)` 时，驱动跳过 `INVALIDATE(H)` 并清 `H = ∅`、设 `C = [0, height)`（依赖调用方覆写整帧并全帧 `CLEAN`）；若此时仍置 `_cpu_band_croppable = true`，后续局部 `dirty_rects` 裁剪 `CLEAN` 会放过矩形外的已覆写行或陈旧 *clean* 行，造成一致性破坏。相反，当 **`H == ∅`**（如 LVGL v9 从 `CLEAN` 持久映射 `map_cpu(WRITE_DISCARD)`）时，**根本没有跳过任何 `INVALIDATE`**，必须继续允许 `_cpu_band_croppable = true` 以保留 `present(dirty_rects)` **50× 局部刷 Cache 加速**！
- **精确修复（2 行，`surface.c:699-703`，在清零 `_hw_dirty_*` 之前计算 `h_nonempty`）**：
  ```c
  bool h_nonempty = band_nonempty(surf->_hw_dirty_y0, surf->_hw_dirty_y1);
  bool skipped_inv = (mode == OS_SURFACE_MAP_WRITE_DISCARD) && h_nonempty;
  c_empty = !band_nonempty(surf->_cpu_dirty_y0, surf->_cpu_dirty_y1);
  surf->_hw_dirty_y0 = 0u;
  surf->_hw_dirty_y1 = 0u;
  surf->_cpu_band_croppable = !skipped_inv && (c_empty || surf->_cpu_band_croppable);
  ```
- **受影响 vs 保住的实码测试/文档精确清单**：
  - **需同步更新（3 处，均为 `H ≠ ∅` 场景）**：
    1. `drivers/typed/tests/test_surface.c:451`（`#15`：`H=[40,80)` → `assert_bands(..., false)`，追加局部 `dirty_rects` 触发全帧 `600 * stride` Clean 断言）；
    2. `drivers/typed/tests/test_jpeg_family.c:1540`（Case 1 `H ≠ ∅` 经 `WRITE_DISCARD` → 改为 `TEST_CHECK(surf._cpu_band_croppable == false)`）；
    3. `Documentation/design/typed-driver-framework/designs/gfx2d.md:279`（行 15 拆明 `H ≠ ∅ → crop=F`、`H = ∅ → crop=T`）。
  - **100% 原样保住（0 回归）**：`test_surface.c:570`（Combo 3，`CLEAN` `H = ∅` → `crop = T`）、`test_display_family.c:746, 763, 768-772, 2528`（LVGL 持久映射与共享层局部脏矩形 `present()`）。

### 11.3 4 个去重辅助、单路径释放与 `wrap_ro` 短路

1. `surface_validate_wrap_geom()`、`surface_init_desc()`、`surface_rect_in_bounds()`、`surface_clear_cpu_dirty()`；
2. `os_surface_effective_align()` 复用 `os_typed_next_pow2_u32()`，`64u` 改 `OS_DMA_MAX_MASTERS`；
3. **单路径 `surface_free_impl(os_surface *s, bool allow_device_managed, uint8_t domain)`**：统一 `os_surface_free()`（`allow_device_managed = false`）与 `os_surface_free_internal()`（`allow_device_managed = true`），含 `up_interrupt_context()` 校验，零重复前导；
4. **`os_surface_wrap_ro()` 短路**：先调 `res = os_dma_resolve_range(CPU, addr, size, OS_MEMORY_ACCESS_RW, NULL)`——`OS_OK` 直接得 `is_writable = true`（RAM 仅 **1 次**锁）；**仅当 `res.code == OS_PERMISSION_DENIED` 时**再调 `OS_MEMORY_ACCESS_READ` 区分 ROM/XIP（`is_writable = false`）；遇 `OS_DMA_UNREACHABLE` / `OS_INVALID_ARGUMENT` 等直接短路返回（省 1 次无效加锁！）。

---

## 12. `core/waitset.c` + `include/nuttx/typed/waitset_adapters.h`（`7.1 → 9.7+ / 10`）

### 12.1 `core/waitset.c` 精修（`958 → ~640 LOC`，−318 LOC）

1. 删除死字段 `waitset_waiter.woken`（`L17, L219, L793, L873`）；
2. 删除 `waitset_in_bad_thread_context()`（`L60-63`）→ 调 `os_typed_in_bad_thread_context()`；删除 `L741-745` 手写排干循环 → 调 `os_typed_sem_drain_guaranteed_post(&w.base.sem)`；
3. `waitset_waiter` 组合 `{ os_typed_waiter base; struct waitset_waiter *prev; }`（保留 O(1) 双向摘链；`base.outcome == OS_TYPED_WAIT_CANCELLED` 替代独立 `bool aborted`；**`waitset_priv` 尺寸 0 变化，`os_waitset` 64 B / 80 B 冻结 ABI 不变**）；
4. 抽取 `ws_lock_valid()`（消 9×）、`entry_lock_valid()`（消 3×）、`harvest_and_relay_locked()`（消 3×），`pop_*_head_locked` 复用 `unlink_*_locked`；
5. **保持现有 `__atomic_*` 内建原语**（不逆向切 `<stdatomic.h>`，与 `shared_bus` / `usb_dev` v3 保持一致，避免无意义改动）。

### 12.2 工具脚本实码核查结论

| 脚本 | 实码机制 | 若用 `##` 整块宏生成的后果 |
|---|---|---|
| `nuttx/tools/generate_typed_api_index.py` | **`L122-128` 丢弃全部 `#...` 指令（含 `#define ... \`），按 `;` 切分顶层语句（`L173`），不展开 C 宏**；`L64` 提取首行文件注释。 | 18 个 `os_waitset_<fam>` 与 40 个 `static inline` 全部从 `API-INDEX.md` 消失；且任何**不带 `;` 的顶层宏调用**（如原草案 `_OS_WAITSET_EVENT_CB`）会粘连到下一行 `static inline`，导致紧随其后的 `*_bind` 被丢弃！ |
| `nuttx/tools/check_typed_doc_symbols.py` | `L52-84` 对 `CODE_DIRS` 原文做 `IDENT_RE` 纯文本扫描。 | `##` 隐藏的公开符号若未在别处字面出现则报 `unknown code symbol`。 |
| `nuttx/tools/CSConfig/Tests/check_architecture_boundaries.py` | 1,813 行；仅扫描 CSConfig C# 程序集 / PE 元数据。 | 不扫描 `nuttx/include/nuttx/typed/`，无冲突。 |

### 12.3 `waitset_adapters.h` 零漂移方案 C（实测通过 `parse_header()`，`2,219 → ~410 LOC`）

**关键硬规则**：
1. **明文保留 `waitset_adapters.h:1` 顶行注释**：`/* Header-only static inline adapters binding all 17 event-producing typed families to os_waitset. */`（供 `extract_header_description()` `L64` 稳定提取）。
2. **彻底删除 `_OS_WAITSET_EVENT_CB` 顶层宏**！每族写 1 行字面量 `static inline void _os_waitset_<fam>_on_event(...) { ... }`（`L162` 自动补 `;`，`L199` 因 `_` 前缀忽略，绝不粘连后续 `*_bind`）。
3. **宏体局部变量统一 `_ws_*` 前缀**（`_ws_res`、`_ws_dres`），100% 防 `-Wshadow`。
4. 顶部 17 处 `#include <nuttx/typed/<fam>.h>` 及对应族块以 `#if !defined(__NuttX__) || defined(CONFIG_OS_<FAM>)` 包裹（`#ifdef __NuttX__` 下 `#include <nuttx/config.h>`），降低 MCU 编译期头扇入；Host 单测（含 `test_waitset_link_iso.c`）与 `generate_typed_api_index.py`（自动跳过 `#if`）全量展开 17 族。

```c
/* Header-only static inline adapters binding all 17 event-producing typed families to os_waitset. */
...
static inline os_result _os_waitset_finish_unbind(os_waitset_entry *entry,
                                                  os_result unreg_res)
{
  os_result _ws_dres;
  if (!_os_waitset_unbind_code_safe(unreg_res.code)) { return unreg_res; }
  _ws_dres = os_waitset_detach(entry);
  return (_ws_dres.code == OS_OK || _ws_dres.code == OS_NOT_FOUND)
           ? OS_RESULT_OK : _ws_dres;
}

#define _OS_WAITSET_BIND_HANDLE(ws, w, h, inv, fam_id, mask, all_mask, key, flg, lfld, cbfld, cbfn, reg_expr) \
  do { os_result _ws_res; /* 唯一权威校验 -> attach -> zero -> set_listener -> 失败回滚 */ } while (0)

#define _OS_WAITSET_UNBIND_HANDLE(w, inv, unreg_expr) \
  do { os_result _ws_res; /* 唯一权威 NULL/!bound -> _os_waitset_finish_unbind -> 清 handle/bound */ } while (0)

#if !defined(__NuttX__) || defined(CONFIG_OS_UART)
typedef struct os_waitset_uart { os_waitset_entry entry; os_uart_listener listener; os_uart handle; bool bound; } os_waitset_uart;
static inline void _os_waitset_uart_on_event(os_uart_listener *self, uint32_t events) { (void)os_waitset_signal(&OS_CONTAINER_OF(self, os_waitset_uart, listener)->entry, events); }
static inline os_result os_waitset_uart_bind(os_waitset *ws, os_waitset_uart *w, os_uart uart, uint32_t event_mask, uint64_t user_key, uint32_t flags)
{
  _OS_WAITSET_BIND_HANDLE(ws, w, uart, OS_UART_INVALID, OS_FAMILY_UART,
                          event_mask, OS_UART_EV_ALL, user_key, flags,
                          listener, on_event, _os_waitset_uart_on_event,
                          os_uart_set_listener(uart, &w->listener, event_mask));
  if ((event_mask & (uint32_t)OS_UART_EV_RX_READY) != 0u)
    {
      os_uart_state st;
      if (os_uart_get_state(uart, &st).code == OS_OK && st.rx_unread_bytes > 0u)
        { (void)os_waitset_signal(&w->entry, (uint32_t)OS_UART_EV_RX_READY); }
    }
  return OS_RESULT_OK;
}
static inline os_result os_waitset_uart_unbind(os_waitset_uart *w)
{
  _OS_WAITSET_UNBIND_HANDLE(w, OS_UART_INVALID, os_uart_set_listener(w->handle, NULL, 0u));
}
#endif
```

- **实测验证结果**：直接调用 `nuttx/tools/generate_typed_api_index.py` 的 `parse_header()` 与 `extract_header_description()` 校验上述样例（含 `os_waitset_uart` 与 `os_waitset_usb_dev_watch`），精确产出：`macros == []`、`types == ['os_waitset_wdt_event_mask', 'os_waitset_uart', 'os_waitset_usb_dev_watch']`、`functions` 完整包含全部 `*_bind` 与 `*_unbind`（形参名逐字符匹配 `API-INDEX.md`），`desc` 精确命中顶行注释。
- 特殊族 ABI 100% 保留：`rtc` 的 `os_rtc_watcher watcher` / `on_alarm` / `add_watcher` / `remove_watcher`、`gpio`/`timer`/`wdt` 富载荷回调、`block_watch_bind_device` 不含 `out_initial`（`L2120`）。

---

## 13. Wave 1 零破坏过渡与存储头盘点（Delete First，0 兼容垃圾）

### 13.1 `backend/*_storage.h` 与树外模块全量盘点

- **全部 26 份** `backend/*_storage.h`：0 份直接嵌入 `os_typed_session` 或 `os_typed_listener_slot`（均用 `_Alignas(uint64_t) uint64_t sync_storage[N]`）；`modules/` 与 `apps/` **0 引用**；Wave 1 **0 个 `*_storage.h` 需修改**（`block_sync_priv` 在 Host64 仅 +8 B 至 `168 B ≤ 256 B`，余量 88 B；其余 14 族净变化 `0 B` on Host64、**−52 B** on ARM32 PI）。

### 13.2 Wave 1 完整机械适配清单（落地即 0 warnings + 47/47 ASan 全绿）

| 类别 | 机械替换规则 | 精确涉及文件与行号 |
|---|---|---|
| **A. 5 族 P1 `open()` 收敛** | 删手写 `active_ops=1`/`quiesce_waiters=0u`/`sem_drain(&quiesce_sem)`，改调 `os_typed_session_begin_open` + `commit_open` + `abort_open`（`adc_stream`/`can` 启动 ISR 改用 `is_isr_live_locked`） | `adc/adc.c:314-375`、`adc/adc_stream.c:612-745`、`can/can.c:1234-1395`、`gpio/gpio.c:820-905`、`pwm/pwm.c:299-365` |
| **B. `gpio.c:1030` P1 + `cancel_close_locked` 迁移** | `gpio.c:1026-1039` 改用 §5.3 单锁 `wake = cancel_close_locked` + `irq_cfg_seq++` + `try_enter_op_locked` + 锁外 `wq_post(wake)`；其余调用方接收 `os_typed_waiter *wake` 并在解锁后 `os_typed_wq_post(wake)` | `gpio/gpio.c:1026-1039`、`timer/timer.c:1272`、`wdt/wdt.c:830`、`tests/test_core_gravity.c:507,514,526` |
| **C. `session` 访问器替换** | `.open` → `has_handle_locked`；`.closing` → `is_closing_locked`；`open && !closing` → `is_active_locked`；`FORCE_RESET` → `is_resetting_locked`；`OPEN_ACTIVE\|CLOSE_ACTIVE` → `is_in_transition_locked`；删 `timer.c:1290`/`wdt.c:842` `sem_drain(&session.quiesce_sem)` | **18** 个独占会话驱动 `.c`（`adc` 13、`adc_stream` 34、`can` 35、`dac` 10、`display` 21、`gpio` 34、`input` 17、`mtd` 6、`eth` 5、`pwm` 11、`timer` 18、`uart` 16、`usb_bulk` 3、`usb_dev` 2、`usb_msc` 10、`usb_net` 3、`usb_serial` 4、`wdt` 18） |
| **D. `leave_*_locked` 返回 `os_typed_waiter *`** | `uint32_t wake` → `os_typed_waiter *wake`；`*_notify_quiesce(obj, wake)` → `os_typed_wq_post(wake)` | `session`: **15** 驱动（47 处）+ 2 单测（3 处）；`listener_slot`: **10** 驱动（10 处）+ 2 单测（2 处） |
| **E. 删 `*_force` 无用 `domain` 实参** | `os_typed_session_wait_quiesce_force(s)`；`os_typed_pi_lock_acquire_force(l)` | `wait_quiesce_force`: **18** 驱动（20 处）+ 1 单测（5 处）；`pi_lock_acquire_force`: **18** 驱动（36 处）+ 1 单测（1 处） |
| **F. `listener_slot_begin_update` 签名与错误透传** | 14 个独占族改调 `os_result ures = os_typed_listener_slot_begin_update(&slot, &priv->session, DOMAIN, &flags)`——**遇 `OS_NO_MEMORY` / `OS_INVALID_CONTEXT` 原样透传返回**（仅 `OS_CANCELLED` / `OS_UNAVAILABLE` 且 `listener == NULL` 才走 teardown 排干！）；`block.c:2767` 改调 `os_typed_listener_slot_lock_update(&priv->listener_slot, &priv->lock, OS_DOMAIN_STORAGE, &flags)` 后在锁内自检 **`port->closing \|\| !port->registered`**（*注：`os_block_port` 无 `port->resetting` 字段！*） | **14** 独占驱动（14 处）+ `block/block.c:2767`（1 处）+ 2 单测（12 处） |
| **G. `pin_drain_locked` (`bool`) + `unpin_drain_locked`（**闭环 R2-P0-2 死锁！**）** | `pin_drain_locked` 判 `!pin_drain_locked(...) → return OS_BUSY`；14 处 `drain_locked + unpin_drain_locked + spin_unlock` 全部替换为 `os_typed_listener_slot_drain_and_unpin_unlock(&priv->listener_slot, &priv->session.lock, flags)`（内部自动 `os_typed_wq_post(ready)`！） | **全部 14 驱动精确行号**：`adc/adc_stream.c:1077`、`can/can.c:2359`、`dac/dac.c:1390`、`display/display.c:2829`、`gpio/gpio.c:1270`、`input/input.c:2007`、`net/eth.c:1602`、`timer/timer.c:1547`、`uart/uart.c:1795`、`usb/usb_bulk.c:1605`、`usb/usb_msc.c:4870`、`usb/usb_net.c:2351`、`usb/usb_serial.c:1914`、`wdt/wdt.c:1280` |
| **H. 注册表初始化宏** | 更新 `OS_TYPED_REGISTRY_INIT`（`core/internal.h:108-110`，1 处宏定义自动覆盖全仓 **27 个**使用文件）并新增 `OS_TYPED_MSESS_REGISTRY_INIT` | `core/internal.h` + `core/multi_session.h` |
| **I. `dma_topology.c` 去重** | 将 `dma_validate_cpu_span_in_windows()`（`L948-1006`）替换为 2 行转发至 `os_typed_validate_cpu_span_in_windows()` | `platform/dma_topology.c:948-1006` |
| **J. 单测与文档同步** | ① `test_core_gravity.c`（8 处 `try_open`、`L507/513/514/516/526` `cancel_close_locked` 与 `mark_force_reset_locked`、`L991` 删旧 `quiesce_sem` 注入、`L1019` 改 `wq_empty(&dev.slot.callbacks.waiters)`）；② `test_redteam_cancel_core_bus.c`（**`L322`** `slot.update_waiters == NULL` → `os_typed_wq_empty_locked(&ctx->env->slot.update_waiters)`、5 处 `try_open`、`L3158-3342` 改访问器/`os_typed_waiter *`/`wq_post`、**`L3373`** `slot->quiesce_waiters` → `!wq_empty(&slot->callbacks.waiters)`、**`L3420`** 删 `slot.notify_inflight` 断言、**`L3543`** `CLOSE_ACTIVE` → `state_locked==CLOSING`、**`L4863-4865`** 删裸写 `open/closing/close_flags`）；③ `test_redteam_cancel_families.c:8822`；④ `test_surface.c:451`（`#15` `crop=false`；**`L570` Combo 3 保持 `true`！**）；⑤ `test_jpeg_family.c:1540`（`crop=false`）；⑥ `designs/gfx2d.md:279` | 5 个测试 `.c` + 1 份设计文档（*注：`test_timer_family.c:1083` 与 `test_waitset.c:2233` 经实码核实为纯注释行，非代码引用，已剔除！*） |

---

## 14. 验证与新增回归测试清单

### 14.1 新增 Host Clang ASan 单元测试（`tests/test_core_primitives.c`）

| 编号 | 测试用例 | 验证目标 / 故障注入 |
|---|---|---|
| **T1** | `wait_queue` S0–S3 + 零 stack-UAF | 正常 wake、超时先于 harvest、**超时晚于 harvest（延迟 5 ms post，ASan 验零 stack-UAF）**、`-EINTR`/`-ECANCELED` 故障注入 × 10、伪 `OS_OK`（`w.linked==true` 正确摘链）、`waiter_init` 后谓词翻转触发 `continue;` 重检、多线程并发 `wake_all`、`outcome == NONE` 归一化为 `WOKEN` |
| **T2** | `os_typed_drain_*` 多等待者 & ISR | `NULL` 参数全防御、`try_enter_locked` `UINT32_MAX` 溢出返 `false`、`g_host_in_isr = true` 下 `try_enter`/`leave`/`post` 安全、`wait_deadline_locked` ISR 返 `OS_INVALID_CONTEXT`、4 线程并发 `wait_locked` + `wait_deadline_locked` 零轮询唤醒、延迟 5 ms `post` 后立即 `free()` 宿主（ASan 零 heap-UAF） |
| **T3** | `session` 4 态 FSM + `cancel_close_locked` + 销毁/重注册 | 8 合法组合；`CLOSED` 下 `active_ops > 0` 阻断 `begin_open` (`OS_BUSY`) 且 `wait_quiesce_force` 正确等待；`OPENING` 下 `acquire_op(cancel_on_close=true)` 返 **`OS_NOT_FOUND`**；`cancel_close_locked` 在 `_force_reset && active_ops==0` 下唤醒 `wait_quiesce_force`（含 `gpio` 单锁 `irq_cfg_seq++` 模式）；`session_destroy()` 后 `is_busy_for_reregister_locked() == false`；双 reset 并发 `wait_quiesce_force` 无互等死锁 |
| **T4** | `reg_*` 与 `reset_two_pass` 防监听器 UAF | `reg_begin_close` 先验句柄再调 `guard_locked_fn`；`reg_acquire_op` `cancel_on_close` 正确返 `OS_CANCELLED`；**Pass 1b 回调阻塞期间并发 `reg_drain_listener_on_teardown` 阻塞至回调退出并返 `OS_UNAVAILABLE`**（`CLOSING` 及 `close()` 回滚回 `OPEN && !_force_reset` 瞬态均排干并返 `OS_CANCELLED`，已关闭返 `OS_NOT_FOUND`，`pin` 满返 `OS_BUSY`）；`pass1_locked_fn` 多节点链拼接无丢唤醒；Pass 2 完成前 `reg_add` 返 `OS_BUSY`、双 reset 串行 |
| **T5** | `listener_slot` & `watcher_list` 边界 | `wait_destroy_ready_locked` 等 `callbacks==0 && !updating && update_waiters==NULL && drain_pins==0`（含 `!updating && update_waiters!=NULL` 主动摘链无死锁、`lock_update` 自钉 `drain_pins` 零 UAF）；**`lock_update` 注入 `-ECANCELED`/`-EINTR` 100% 免疫不提前返回，仅 `waiter_init` OOM 时退钉返 `OS_NO_MEMORY`**；`unpin_drain_locked` 唤醒 `wait_destroy_ready_locked`；`watcher_list_unpin_batch_unlock` 含 `NULL` 与 `running==0` 槽计数精确；`add_locked` 拒 `wn_running > 0` (`OS_BUSY`) |
| **T6** | `fifo_gate` 公平性、传棒回滚与 `tail` 维护 | 4 线程严格 FIFO；`deadline == 0` 快拒不调 `nxsem_init`；快路径与重检路径均先占门再调 `check_fn(..., post_grant=true)`（失败自动传棒）；超时撞授权自动传棒；`fifo_gate_unlink_locked` 与 `abort_tag_locked` 删首/删中/删尾/删全后 `head`/`tail` 100% 一致 |
| **T7** | `multi_session` O(1) 目录、防双重 Heap-UAF 压测 | `8→16→32→64` 扩容 + 并发双线程扩容释放多余表 + `close()` `total_open==0` 即时回收 `slots`（ASan 0 字节泄漏）+ `uint32_t` 满表边界测试；**`family_reset` Pass 2 期间用旧句柄并发调 `acquire_op`/`abort`/`close` 均因 `!dev->registered` 返 `OS_NOT_FOUND`（零 UAF）**；Phase B 并发 `close()` Phase 3 `free_node` + 在途 `ops` 压测（先清 `close_in_progress` 再等 `ops` + 重扫，ASan 零 UAF）；`can_open_locked` 拦截重复 `cs_id`；`KEEP_CLOSING` 重试 vs `ROLLBACK`；Pass 1 多会话 `post_count` 1:1 平衡 |
| **T8** | `shared_bus` open-vs-reset + `begin_poll` + 步进等待 | `on_first_open` 阻塞期间并发 `family_reset` → 回滚 `on_last_close` 返 `OS_UNAVAILABLE`；`begin_step`/`begin_poll` 捕获 `acquire_op → xfer` 间取消（不吞 abort、不跨会话泄漏 `poll_abort`）；Poll `abort` 不 post `xfer_done_sem`；`xfer_done` 检查 `try_enter_locked` 返回值；Phase C 先 `initialized=false` 再等 `lifecycle_ref==0` |
| **T9** | `os_typed_validate_cpu_span_in_windows` & `!CONFIG_OS_DMA` | 跨 2 相邻窗口合法 → `OS_OK`；空洞 → `OS_DMA_UNREACHABLE`；RO 窗写 → `OS_PERMISSION_DENIED`；`req_access==0` / `addr==0` / 回绕 → `OS_INVALID_ARGUMENT`（`OS_DOMAIN_MEMORY`）；`windows==NULL` / `len==0` → `OS_OK` |
| **T10** | `surface` 校验与 `WRITE_DISCARD` 双情形 | `os_surface_desc_valid` 拒 `RO && !EXTERNAL` 与回绕；`H ≠ ∅` `WRITE_DISCARD` → `croppable == false` 且局部 `dirty_rects` 强制全帧 Clean；**`H == ∅` `WRITE_DISCARD` → `croppable == true`（保 LVGL v9 50× 加速）**；`wrap_ro` RAM 1 次 resolve、`OS_DMA_UNREACHABLE` 短路不二次加锁 |
| **T11** | `waitset` & `waitset_adapters.h` | 既有 `typed_waitset` + `typed_waitset_link_iso` 全绿 + `-ECANCELED` / `abort` 并发压测 |

### 14.2 自动化门禁命令

1. **Host Clang ASan 全量回归（50/50，3× 拷机）**：`-DTYPED_HOST_ENABLE_ASAN=ON` `-Wall -Wextra -Werror` 0 告警 + `ctest --output-on-failure --repeat until-fail:3`。
2. **文档与 API 索引零漂移**：`python nuttx/tools/generate_typed_api_index.py`（仅新增 `os_surface_desc_valid`，`waitset_adapters.h` 节 **0 行 diff**）→ `--check`；`check_typed_doc_symbols.py`；`nuttx/tools/CSConfig/Tests/check_architecture_boundaries.py`。
3. **双板 ARM 交叉编译 + SMP 编译矩阵（0 warnings）**：H743 + H723 + `CONFIG_OS_DMA=n` 链接核验 + 32 位 `CONFIG_SMP=y`（`CONFIG_TICKET_SPINLOCK=y` + PI + `CUSTOM_SEMAPHORE_MAXVALUE` + `PRIORITY_PROTECT`）与 64 位 `CONFIG_SMP=y`（`spinlock_t = 8 B`, `sem_t = 72 B`）全 TU 布局 `_Static_assert` 编译核验 + 多核对抗测试 `typed_smp_concurrency`。
4. **卫生检查**：`0` 处 `#include "../"`、`0` 处公开头裸 `void *`、`0` 处 ISA/SoC `#ifdef`、`0` 处 `\r\n`。

---

## 15. 自审打分表（Gate A 复审 — 对照 `uncompromising-architectural-elegance` 7 条铁律）

| 铁律 | 核查结论 | 得分 |
|---|---|---:|
| **1. 第一性原理 & 纯声明式真相** | 3 套 quiesce 归约为 1 个 `os_typed_waiter`；合并 `fifo_gate`/`hw_queue`；O(1) 槽位目录替代 `O(N^2)` 扫描；`surface_desc_valid` 与 `os_typed_validate_cpu_span_in_windows` 即刻唯一真相源；`WRITE_DISCARD` 按物理 `skipped_inv` 精确判定保 LVGL 50× 加速。 | **9.8 / 10** |
| **2. 类型系统与所有权消灭防呆标志** | 4 态 `os_typed_session_state`、2 态 `os_typed_msess_state`、`os_typed_msess_timeout_policy`、`os_typed_wait_outcome` 消除全部重叠位与影子布尔（删 `harvested`/`hw_opened`/`node->generation`/`OS_TYPED_MSESS_CLOSED`）；`unpin_drain_locked` 返回 `os_typed_waiter *` 由编译器强制防漏 post。 | **9.9 / 10** |
| **3. 绝对正交分层、零实现泄露** | 5-`.c`/3-`.h` 无环 DAG；零 ISA/SoC `#ifdef`、零 `../`、公开头与新增原语零裸 `void *`；`msess_ops` 精简至 8 个正交回调（0 YAGNI）；`CONFIG_SMP` 实码硬守卫诚实暴露上游快径边界。 | **9.8 / 10** |
| **4. 用户可见文件极致洁癖** | `waitset.h` 0 改动；`waitset_adapters.h` 删除 `_OS_WAITSET_EVENT_CB`，经 `parse_header()` 实测与 `API-INDEX.md` 0 字节漂移且瘦身 −81.5%；`_ws_*` 防 `-Wshadow`；纯 LF `\n`。 | **9.8 / 10** |
| **5. 彻底 Delete First & 零拷贝粘贴** | 0 兼容宏/别名；统一 `os_typed_drain_*`（与 `usb-dev-v3.md` 对齐）；删单调用方 `cancel_close_and_pin_op`、`free_node`、`on_reset_pass1_locked`、`try_open`、`woken`；Wave 1 当波即删 `dma_topology.c:948-1006` 重复实现，净删 **~2,252 LOC**。 | **9.8 / 10** |
| **6. 架构优雅优先于极致省内存** | 保留清晰强类型枚举，自然收获 `drain_ref` 8 B（为 `usb_dev` v3 省 64 B）、`session` 28 B、26 份 `*_storage.h` 零扩容（全部字节算术经实码复核无误差）；`close()` `total_open==0` 自动回收 `slots` 峰值堆。 | **9.8 / 10** |
| **7. 形式化验证 & 双重独立门禁** | 全部 `2 P0 / 10 P1 / 18 P2 / 12 P3` 逐条闭环：给出 `wait_*_locked` `continue;` 完整伪码、`multi_session` 防双重 Heap-UAF 证明、`listener_slot` `lock_update` 自钉证明、`fifo_gate` 专属 `tail` 摘链与 `post_grant` 对称语义、14 族精确行号迁移表与 11 组 ASan 回归测试。 | **9.8 / 10** |
| **综合自审分** | *（7 项算术均值）* | **9.81 / 10** |

---

## 16. `CONFIG_SMP=y` 跨核中断排干与同步扩展（v2.3 SMP 定稿）

### 16.1 声明式中断 Provider 契约与 `os_irq_smp_slot`（`<nuttx/typed/provider.h>`、`<nuttx/typed/backend/irq_smp.h>`）

上游 NuttX `irq_dispatch()` 无锁调用中断处理函数且 `irq_detach()` 不等待对端核心 ISR 退出。强类型驱动框架以零架构 `#ifdef`、ISR 100% 无锁的 **双桶交替纪元（2-Bucket Alternating-Epoch Dekker `__ATOMIC_SEQ_CST`）** 协议补齐跨核中断排干：

- **Provider 契约扩展 (`<nuttx/typed/provider.h>`)**：
  - `os_irq_provider` 新增线程态可选回调 `os_result (*synchronize)(const struct os_irq_provider *self, const uint8_t *config)`；在 `CONFIG_SMP=y` 下为必填（`NULL` 时平台层 5 个 IRQ API 在触碰硬件前即 fail-closed 返回 `OS_UNSUPPORTED`）。
  - 保留 5 参 UP 宏 `OS_IRQ_PROVIDER(sym, cfg, en, dis, att)`（`.synchronize = NULL`），新增 6 参 SMP 宏 `OS_IRQ_PROVIDER_SMP(sym, cfg, en, dis, att, sync)`。
  - 平台层导出 `os_device_irq_synchronize(dev, index)` 与 `os_device_irq_synchronize_all(dev)`，并在 `os_device_irq_detach()` / `device_irq_detach_all()` 及 `os_device_irq_enable()` 失败回滚路径强制执行 `disable -> synchronize -> detach`。
- **双桶交替纪元无锁槽位 (`<nuttx/typed/backend/irq_smp.h>`)**：
  ```c
  typedef struct os_irq_smp_slot
  {
    os_irq_listener *listener;
    uint32_t         inflight[2];
    uint32_t         epoch;
    uint8_t          enabled;
    uint8_t          sync_busy;
  } os_irq_smp_slot;
  ```
  - `os_irq_smp_attach(slot, listener)`：拒绝空指针/空回调（`OS_INVALID_ARGUMENT`），以 `ACQ_REL` CAS 从 `NULL` 抢占写入，并发冲突 fail-closed 返回 `OS_BUSY`。
  - `os_irq_smp_enable(slot)` / `os_irq_smp_disable(slot)`：`__ATOMIC_SEQ_CST` 读写 `enabled`（`.bss` 零初始化为 `0u` 即默认关闭），与 ISR 形成严格 Dekker 栅栏。
  - `os_irq_smp_dispatch(slot)`（ISR 100% 无锁，绝不触碰 `sync_busy`）：循环读 `e = epoch (SEQ_CST)` → `inflight[e & 1]++ (SEQ_CST)` → 复核 `epoch == e`（否则减回重试）→ 若 `enabled != 0u (SEQ_CST)` 且 `listener != NULL` 则调用 `listener->on_irq(listener)` → `inflight[e & 1]-- (RELEASE)`。
  - `os_irq_smp_synchronize(slot)`（仅线程态，支持停机后与使能中热中止两种调用，绝不屏蔽 IRQ 也不活锁）：在 `sched_lock()` 下自旋获取 `sync_busy`（重试间隔释放 `sched_lock()` + `os_typed_cpu_relax()` 消除本地优先级反转），翻转 `epoch = old_e + 1 (SEQ_CST)` 将后续新到达 ISR 路由至交替桶，自旋等待旧桶 `inflight[old_e & 1] == 0u (SEQ_CST)`，随后释放 `sync_busy (RELEASE)` 与 `sched_unlock()`。
  - `os_irq_smp_detach(slot)`（硬件屏蔽后线程态调用）：置 `enabled = 0u (SEQ_CST)` → `os_irq_smp_synchronize(slot)` → 排干完成后方将 `listener` 置 `NULL (RELEASE)`，杜绝并发 `attach` 提前复用槽位。

### 16.2 跨配置静态同步初始化器与 32/64 位 SMP 存储尺寸

- `core/internal.h` 统一提供 `OS_TYPED_SPINLOCK_STATIC_INIT`（`CONFIG_TICKET_SPINLOCK` 下为 `{ 0u, 0u }`，Host 默认 `{ 0u }`，其余为 `SP_UNLOCKED`）、`OS_TYPED_SEM_STATIC_INIT(c, f)` 与 `OS_TYPED_MUTEX_STATIC_INIT`（C11 指定成员初始化器，严格通过 `-std=c11 -Wall -Wextra -Werror -Wpedantic`）。
- 13 份受 `sizeof(sem_t) == 72 B`（64 位 SMP + PI + `CUSTOM_SEMAPHORE_MAXVALUE` + `PRIORITY_PROTECT`）影响的存储头及 `os_typed_thread.opaque` 采用 `(sizeof(uintptr_t) == 4u ? <32b> : <64b>)` 表达式，保持 32 位 MCU 零 RAM/Flash 增长同时确保 64 位 SMP 全量 `_Static_assert` 充裕通过。
