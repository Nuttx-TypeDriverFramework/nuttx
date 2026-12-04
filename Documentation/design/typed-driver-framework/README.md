# 强类型驱动框架与可执行设备树设计文档导航

本目录承载本平台“四大自研支柱 + 一个纯净上游锚点”架构体系的产品宪章、v2 规范性需求规格、架构概要、ADR 决策记录与自动生成的公开 C API 索引。

---

## 1. 权威规范（Authoritative Specs）

所有跨仓开发、架构评审、新芯片/单板/器件包接入与演进，严格按以下优先级执行：

1. **[产品与系统架构总纲（PRODUCT-ARCHITECTURE.md）](PRODUCT-ARCHITECTURE.md)** — **#1 权威产品与架构宪章**
   产品定位（单固件多硬件与预留驱动为第一功能）、最高工程准则、工程角色与目标体验、分层与依赖规则、核心设计准则、上游接缝与验收试金石。
2. **[v2 重构需求规格（v2-requirements.md）](v2-requirements.md)** — **规范性需求与验收依据**
   已确定的设计决策（DEC-1 至 DEC-17）、Host `CSConfig` 六模块解耦与单 `BoardDefinition` / `DerivedBoard<T>` 契约、纯标准 FDT（`0xd00dfeed`）`.dtb` 与固件侧契约、STM32H7 适配要求、自动化测试与板测矩阵。
3. **[NuttX 设备树与驱动开发约定（../../../AGENTS.md）](../../../AGENTS.md)** — **日常工程与审阅验收纪律**

---

## 2. 架构概要、公开 API 索引与 ADR

- **[架构概要（ARCHITECTURE-OVERVIEW.md）](ARCHITECTURE-OVERVIEW.md)** — 四大支柱运行机制、树外 `SOC`/`DRIVER`/`BOARD` 模块解耦边界与标准构建命令速查。
- **[演进与实施清单（ROADMAP.md）](ROADMAP.md)** — 已完成基线、当前 FMC SDRAM 实施计划与后续外设族（GPIO、I2C、PWM、ADC、FDCAN、以太网、OCTOSPI、外部 Flash DTB）路线图。
- **[公开 C API 索引（API-INDEX.md）](API-INDEX.md)** — 由 `nuttx/tools/generate_typed_api_index.py` 直接从 `nuttx/include/nuttx/typed/**/*.h` 生成的完整公开头文件、类型、宏与函数清单。
- **架构决策记录（`adr/`）**：
  - [ADR-001：CSConfig 通用开源底座与 NuttX 宿主插件彻底解耦](adr/ADR-001-csconfig-open-core-separation.md)
  - [ADR-002：纯标准 FDT `.dtb` 引导、编译期时钟结构体与单固件多板预留机制](adr/ADR-002-two-stage-dtb-and-single-firmware-multiboard.md)
  - [ADR-003：零 `void*` 强类型句柄、侵入式后端与会话并发模型](adr/ADR-003-zero-void-ptr-handles-and-session-models.md)
  - [ADR-004：多主控、多内存域与 Cache Line 安全契约](adr/ADR-004-multi-domain-dma-and-cacheline-safety.md)
  - [ADR-005：全可缓存内存、内核全托管 DMA 与 `Poll / Irq / Dma` 三态传输对接设计](adr/ADR-005-framework-managed-dma-ioc-and-split-backend-ops.md)
- **历史诊断与演进背景**：
  - [设计与实现问题审阅报告（design-and-implementation-review.md）](design-and-implementation-review.md) — I1–I40 问题台账与 v2 减法重构推导依据。

---

## 3. 文档一致性自动化校验

```powershell
python nuttx/tools/generate_typed_api_index.py --check
python nuttx/tools/check_typed_doc_symbols.py
```
