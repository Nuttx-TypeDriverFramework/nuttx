# 模块交付覆盖与验收矩阵

Contract version：1.0。本页只为36个规范owner分配稳定交付验收ID，不定义第二份API/状态机。每个M-ID包含其owner全部公开函数、类型、backend成员及详细验收；不得只测本表摘要。本表仍是完整生产链的验收计划；已完成的最小 PC/Host 节点单独记录有限范围的源码及 Host 检查证据，不能把它计作全表通过。

**当前交接状态：最小PC/Host节点、Core+UART/Core+SPI/树外W25Qxx有限hosted C软件gate、测试Board单W25的PC Host R17 Stage gate分别独立PASS。** C gate为W25 R5 72 TU七进程及N1 R6 57 TU、N-SPI R6 64 TU新身份回归各runner/exe exit0；该C节点最终独立整体review已APPROVE0（P0–P3全0）。早期手动PC结果限STM32 HAL `pre-native candidate` C；R17另以24命令runner exit0覆盖78份生成输出检查、五Host项目/demo file-app编译、真实ARM TargetAbi、CLI/直接file-app SPI target→W25 `Add`的canonical C/DTB/P7 Stage、defaults/三claim/Catalog/source-map应用来源及原有限负例。本有限PC Host节点最终独立review已APPROVE0（P0–P3全0）。N1 test-only fixture不代表产品Host或真实NuttX VFS；R17 demo不代表ICS PCB或完整ICS Stage，Stage未发布CURRENT。N2 H723 HAL IRQ仅设计批准；MCU栈/RAM map、外部HEAP拒绝负例、DMA、动态switch、P9、native adapter link/CMake、固件和板测均未验证。新Cortex-M7配置的同代TargetAbi probe、一次CLI Stage及原assert_stage均PASS；9文件同SHA短路径副本上的单份`diagnostics.c` ARM目标`-c` exit0，depfile确认新P6与ARMv7-M IRQ头，nm核`g_modules` 128 B，原atomic宏重定义warning留存。该有界复验未重跑R17的直接file-app Stage及有限负例，也不证明P9/固件/板。上述PASS不把未执行的完整生产矩阵条目改写为通过。

Host authoring验收必须覆盖：SDK→SoC→Board→产品真实独立程序集的public/protected typed factory与composition；C#唯一精确chip/package及外接器件声明先于native configure/probe，callback只执行一次；精确芯片CPU事实经唯一resolver选公共arch模块/兼容工具链并派生内部Kconfig架构/芯片符号，Kconfig人工输入只管OS软件并验证派生能力；同.o SoC route/constraint事实与Board single wiring的neutral/native parity；NativeStartupearly artifact单一reset执行及immutable后期Observe；全资源固定/选择/共享IRQ/clock/DMA/power等合法性，实际HAL/LL prepared-buffer/marker/quiesce错误映射。保留RCA CRC/Timer/GPIOedge/CANfilter运行输入、SPI identities、SD独立metadata/retained容量及FS数据保护。精确合同见Host/core/platform/family owner，本页不再另定义API。未执行验收不得写PASS。

架构来源的首板验收另核：H723精确芯片事实→公共ARM arch实现→兼容toolchain/ABI策略→内部ARCH/CHIP投影与olddefconfig相等；OS_CONFIG仅给软件项，旧手填相反ARCH/CHIP、缺CPU事实、ISA/float ABI/endianness/toolchain或OS能力冲突均须在相应阶段带来源拒绝，不得静默覆盖或fallback。TargetAbi probe与最终native编译的compiler/flags一致。此为设计验收项，当前未执行。

## 1. 交付覆盖索引

路径均为proposed，根相对nuttx；`H`=`include/nuttx/typed/`，`D`=`drivers/typed/`。公共header/backend精确签名只看owner。所有family依赖core01/02/05/06，涉及DMA另依赖platform01，配置依赖platform02/Host；附加依赖写在行内。测试目录为Host C `tests/typed/`、Host SDK `tests/PlatformConfig.Tests/`、目标应用`../apps/testing/typed/`，子测试以M-ID归档。

| 验收ID | 接口唯一owner | 拟议主要文件/目录 | 附加依赖与证明主题 |
|---|---|---|---|
| M-C01 | [core01](../core/01-c-api-contract.md) | H`types.h,request.h`；D`core/abi.c` | 公共ABI/结果；Host与目标C ABI断言、无手写镜像 |
| M-C02 | [core02](../core/02-device-namespace.md) | H`device.h`；D`core/`命名/Session | core01/platform02；通用Open/Query、alias/目录快照、owner冲突 |
| M-C03 | [core03](../core/03-bsp-porting.md) | H`backend/`注册头；树外`modules/soc/st/stm32/h7/h723/` | core06/platform01；真实BSP实例catalog、能力最小ops、不双注册 |
| M-C04 | [core04](../core/04-runtime-compat-diagnostics.md) | H`runtime_services.h`；D`core/`服务/诊断 | FS/net/console；file/socket保持、服务停止恢复与错误传播 |
| M-C05 | [core05](../core/05-request-event-lifecycle.md) | D`core/request.c,subscription.c` | core01/02；终态一次、cancel竞争、callback drain、lease归还 |
| M-C06 | [core06](../core/06-resource-startup-pm.md) | D`core/`启动/PM | core02/platform02；依赖图、失败保留、反序释放与重试 |
| M-C07 | [core07](../core/07-platform-resource-providers.md) | H`platform_provider.h`；D`providers/` | core03/06/platform01/02；clock/reset/pin/IRQ/power/regulator所有注册与动作 |
| M-P01 | [platform01](../platform/01-memory-master-dma.md) | H`memory.h`；D`platform/memory_report.c,dma_mapping.c,dma_pool.c` | core05/06；事实归一化、CPU/master可达、cache/bounce与池耗尽 |
| M-P02 | [platform02](../platform/02-device-tree-dynamic-config.md) | H`platform.h`；D`platform/`loader/switch | core02/05/06/P01；C/DTB同义、Load无副作用、影响闭包与原子发布 |
| M-S01 | [Console/Shell](../services/01-console-shell.md) | H`console_service.h,shell.h`；D`services/` | UART/core04；整包命令、worker、软件FD及输出回压 |
| M-T01 | [Host Compiler](../tooling/01-host-platform-config-compiler.md) | `tools/platform-config/`,`PlatformConfigSdk/`,`PlatformConfigSchema/` | platform02+所有family；生成身份、source诊断、外接包、全字段投影 |
| M-CAN | [CAN](../drivers/can.md) | H`can.h,backend/can.h`；D`can/` | 帧/过滤/总线关闭、可靠TX终态 |
| M-SPI | [SPI](../drivers/spi.md) | H`spi.h,backend/spi.h`；D`spi/` | target/CS事务连续性、实际频率、fixed mode |
| M-I2C | [I2C](../drivers/i2c.md) | H`i2c.h,backend/i2c.h`；D`i2c/` | message/restart/stop、NACK/部分完成 |
| M-UART | [UART](../drivers/uart.md) | H`uart.h,backend/uart.h`；D`uart/` | packet lease、TC真实完成、drop/恢复 |
| M-GPIO | [GPIO](../drivers/gpio.md) | H`gpio.h,backend/gpio.h`；D`gpio/` | line共享/edge取消与排空 |
| M-TIMER | [TIMER](../drivers/timer.md) | H`timer.h,backend/timer.h`；D`timer/` | deadline/capture、取消和wrap边界 |
| M-PWM | [PWM](../drivers/pwm.md) | H`pwm.h,backend/pwm.h`；D`pwm/` | 共享timer频率、原子输出更新与idle |
| M-ADC | [ADC](../drivers/adc.md) | H`adc.h,backend/adc.h`；D`adc/` | channel/scan/校准、sample stream停流 |
| M-DAC | [DAC](../drivers/dac.md) | H`dac.h,backend/dac.h`；D`dac/` | value/waveform、period lease、underflow |
| M-SDMMC | [SDMMC](../drivers/sdmmc.md) | H`sdmmc.h,backend/sdmmc.h`；D`sdmmc/` | Block；枚举/移除、实际bus、介质代次 |
| M-BLOCK | [BLOCK](../drivers/block.md) | H`block.h,backend/block.h`；D`block/` | MTD/SD按包；geometry、partial progress、persistence |
| M-MTD | [MTD](../drivers/mtd.md) | H`mtd.h,backend/mtd.h`；D`mtd/` | SPI/QSPI按包；erase/program/bad-block和W25Qxx外接 |
| M-ETHERNET | [ETHERNET](../drivers/ethernet.md) | H`ethernet.h,backend/ethernet.h`；D`ethernet/` | 网络栈；packet ownership/link/停栈 |
| M-USB_HOST | [USB_HOST](../drivers/usb-host.md) | H`usb-host.h,backend/usb-host.h`；D`usb-host/` | 拓扑/endpoint/iso、断开终态 |
| M-USB_DEVICE | [USB_DEVICE](../drivers/usb-device.md) | H`usb-device.h,backend/usb-device.h`；D`usb-device/` | class/control token、reset与endpoint停用 |
| M-DISPLAY | [DISPLAY](../drivers/display.md) | H`display.h,backend/display.h`；D`display/` | surface/present、扫描完成和buffer归还 |
| M-CAMERA | [CAMERA](../drivers/camera.md) | H`camera.h,backend/camera.h`；D`camera/` | I2C按sensor；frame capture/停流/overflow |
| M-AUDIO | [AUDIO](../drivers/audio.md) | H`audio.h,backend/audio.h`；D`audio/` | period、clock依赖、XRUN和恢复 |
| M-SENSOR | [SENSOR](../drivers/sensors.md) | H`sensor.h,backend/sensor.h`；D`sensor/` | SPI/I2C按包；物理单位/channel/batch |
| M-RTC | [RTC](../drivers/rtc.md) | H`rtc.h,backend/rtc.h`；D`rtc/` | calendar/backup/alarm、失电/校时 |
| M-WATCHDOG | [WATCHDOG](../drivers/watchdog.md) | H`watchdog.h,backend/watchdog.h`；D`watchdog/` | window、不可停、真实feed及关闭限制 |
| M-ENTROPY | [ENTROPY](../drivers/entropy.md) | H`entropy.h,backend/entropy.h`；D`entropy/` | bytes/health、partial output与失败 |
| M-CRC | [CRC](../drivers/crc.md) | H`crc.h,backend/crc.h`；D`crc/` | profile/反射/seed、增量context隔离 |
| M-FMC | [FMC](../drivers/fmc-memory.md) | H`fmc.h,memory_domain.h,backend/fmc-memory.h`；D`fmc/` | platform02；外部RAM/heap/XIP禁止不安全重配 |
| M-QSPI_OSPI | [QSPI_OSPI](../drivers/qspi-ospi.md) | H`qspi.h,backend/qspi-ospi.h`；D`qspi/` | mapped/XIP、间接传输、无payload固定DMA语义 |

ports/stm32h7-clock-binding是core03/core07/P02/T01的芯片例证，纳入INT-03，不另计第37个公共模块。两篇历史调研/产品架构文档为背景，不覆盖36个owner的正式字段与行为。

## 2. 跨模块验收ID

| ID | 场景与执行层 | 输入/动作 | 完成判据与失败探针 |
|---|---|---|---|
| INT-01 | 构建与裁剪；Host/MCU编译 | CMake构建总开关关、选中SPI闭环与产品模块配置；逐项裁掉依赖；核心现有Make仅按受影响范围维护 | 选中模块目标/导出一致；缺计划binding/family在生成或Load拒绝；map无重复IRQ/注册、无未启用family代码；关总开关的file/socket回归正常 |
| INT-02 | ABI及schema单源；Host/目标编译 | fresh schema生成→SDK/C projection→C11 ABI probe；对32位目标与Host分别按pointer/canonical规则校验 | size/align/offset、enum、reserved、major/minor一致；故意改生成字段宽度/删字段必须失败；canonical不能混入Host pointer尺寸 |
| INT-03 | BSP与启动；模拟+H7 | 同一board catalog，固定/可调clock、缺hook、依赖失败、实际memory报告 | 不可变资源无需空ops；能力要求的方法缺失拒绝；失败设备不Ready；图资源只初始化一次；board实际寄存器/clock观测与报告一致 |
| INT-04 | transport与数据完整性；模拟+H7 | 同一操作分别配置PIO/IRQ/DMA；可达/不可达buffer、alignment/cache边界、bounce许可开关、池/channel耗尽 | 实际mode等于配置；DMA仅在许可内direct/bounce；不支持在副作用前失败；长度/timeout不能自动切模式；RX cache后bytes正确 |
| INT-05 | Request/service并发；Host+MCU | cancel/complete竞争、Close遇callback/lease、timeout、工作队列饱和 | 接纳一次终态；未接纳无ownership转移；Close成功后无callback/硬件访问；失败保留占用，重试仅释放一次 |
| INT-06 | file/socket/console边界；真实进程+MCU | 普通文件create/read/write/seek/close；socket收发；FS通过typed block读写；console完整packet与目录ls | 应用FD语义保持；硬件GenericOpen/Query唯一；无通用硬件ioctl后门；部分IO/flush失败如实暴露；ls消费同一命名树 |
| INT-07 | canonical/switch；Host+模拟+H7 | 同一normalized模型生成C与DTB并独立加载；重排合法表、错误span/引用、容量边界；激活各阶段注入失败 | 比较排序后的完整语义记录/字段、身份、依赖、transport、defaults、预算与binding，不仅比计数；Load无硬件副作用；同frame report/map/graph epoch及retired pin安全；BootOnly/Ready两次真实提交；最终inode检查不吞ENOMEM/ELOOP/EINVAL；addregion前后失败分界与内部fatal；禁止unsafe RAM/XIP切换 |
| INT-08 | 交付与资源；编译+运行测量 | SDK/header/lib/schema/package同版本；选中最大容量和耗尽；首板真实吞吐/延迟/栈水位 | manifest匹配；RAM/ROM/map、pool peak、worker stack、ISR耗时有实测；未定board预算不伪造PASS；包注册不被静态归档裁剪 |

INT-07正常对拍由两条独立loader输出同一个标准化观察结构，再逐字段比较；该观察结构由schema生成，不人工维护另一份期望布局。还需使用owner规定的已知字段值fixture，避免“两端共同遗漏字段但对拍通过”。覆盖LIST/嵌套options/有符号值/边界单位/外接包私有options、资源key及transport所有枚举。结构合法但语义不支持、版本不兼容、record重复及真实外部输入截断属于必要负例；不添加与正常流程无关的包哈希防御协议。

## 3. 每个M-ID的最小验收包

1. 导出清单：从owner覆盖表逐个函数/类型/backend成员定位拟文件、调用者与测试用例；不把一个family计数替代全部API覆盖。
2. 正常路径：合法最小/最大输入、共享资源串联、真实终态与可观察结果；setter后由query/实际backend观察验证。
3. 错误与ownership：参数、能力缺失、容量耗尽、执行失败、timeout/cancel/close竞争；每个失败断言资源守恒、输出有效范围及副作用边界。
4. 构建：该family开/关及所需consumer联编；schema/ABI生成fresh；禁用实例不占RAM。
5. 板证据：仅对选择的真实backend宣称已验证，记录固定执行模式和BSP事实。纯Host验证不能证明DMA/cache/IRQ或介质持久化。

未适用场景写出owner条款与理由；未执行为NOT_RUN，支持但缺板证据为NOT_VALIDATED。所选模块编译级完成按05 MOD验收的静态/compile/link范围及独立审查finding清零判定；本表运行用例未执行单列NOT_RUN，不阻该编译级状态；已知问题不能改记“不阻塞”而跨批累计。


本轮ABI对拍补充入口：audio owner的`os_audio_caps`能力位、PWM owner的`os_pwm_capabilities`有理数时基、ADC owner的`os_adc_capabilities`存储宽度/编码与backend plan编码均纳入INT-02。精确字段、数值、ABI扩展规则只在相应owner维护；验收必须分别覆盖旧尺寸输入/新尺寸输出及缺失能力时的合法拒绝，不能只检查新header可以编译。这些是既有类型扩展，不计为新增函数。


## 通用驱动与消费者整链迁移

完整交付还必须覆盖[通用驱动、中间层与OS消费者迁移](../implementation/03-driver-consumer-migration.md)及其[逐文件范围](../implementation/04-migration-inventory.md)。MIG-01..07与B0..B4及既有M/INT验收联合收口，不另计公共模块；36模块数量不变。所选器件包连同其MMCSD/FTL等consumer按需迁移；通用FS/socket桥本次交付，未选历史driver无迁移义务。VFS私有存储桥可保留FS内部block_operations，不发布应用硬件FD；普通file/socket边界不变。


MIG-07为存储整链必过验收：永久STORAGE manager只在启动注册，运行挂载进入有界表；私有typed_bind保留用户data；prepare-unmount先检查/写回，commit销毁后UNBOUND_CLEANUP只重试父释放。Host Storage池及Services cookie/pin预算同步交付；具体状态/引用/失败矩阵见[迁移§4](03-driver-consumer-migration.md)，每项当前NOT_RUN。




## 模块与首目标验收

MOD-01..05完整合同见[模块包规范](05-module-packages.md)，覆盖SDK来源与目标导出、隔离子构建、树外唯一H723 board/SoC、按需driver、可达注册表及核心历史板清理。MOD-06按[交接§6](01-implementation-handoff.md)检查实施设计变更的专家决策、独立review与唯一正式规范同步。未选历史驱动不是验收分母，1943旧defconfig不构成必跑矩阵。当前所有MOD均NOT_RUN。
