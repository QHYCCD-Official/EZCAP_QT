# EZCAP_QT 文档

> 编码: UTF-8 无 BOM | 换行: LF
> 仓: EZCAP_QT（SDK 工种库，目录用 `doc/`，不新建 `docs/`，不套 System/Project）

本目录放给开发/生产看的结论和手册。能跑的脚本不放这里。

## 分类表

| 目录 | 放什么 | 现有文档 |
| --- | --- | --- |
| （本层） | 客户使用手册原文 | [EZCAP_QT User Manual.docx](EZCAP_QT%20User%20Manual.docx)、[EZCAP_QT User Manual.pdf](EZCAP_QT%20User%20Manual.pdf) |
| [Requirement](Requirement/) | 需求与验收口径 | [客户与工厂能力边界.md](Requirement/客户与工厂能力边界.md) |
| [Design](Design/) | 原理、模块边界、两套软件怎么拆 | [工具整合架构.md](Design/工具整合架构.md) |
| Guide/ | 以后还要重复做的步骤 | （暂无） |
| Debug/ | 仍有效的调试结论 | （暂无） |
| [Record](Record/) | 工作日志、决策、风险、待办 | [工作日志.md](Record/工作日志.md)、[待办事项.md](Record/待办事项.md)、[问题日志.md](Record/问题日志.md)、[经验教训登记册.md](Record/经验教训登记册.md) |
| [Change](Change/) | 已落地的版本变更 | **最新交接**：[2026-10-22_升级向导合并入库与交接.md](Change/2026-10-22_升级向导合并入库与交接.md)；[2026-09-12_客户升级向导UI迭代与交接.md](Change/2026-09-12_客户升级向导UI迭代与交接.md)（功能结构说明，上一版见 [2026-09-11_客户升级向导骨架.md](Change/2026-09-11_客户升级向导骨架.md)） |

升级工具页的操作说明在另一仓，这里只链接、不复制：

- `D:\work\QHY_UPDATE_TOOL\readme\README_Upgrade_PC.md`
- `D:\work\QHY_UPDATE_TOOL\doc\Juno_PH1A90升级支持.md`

## 阅读顺序（工具整合）

1. [客户与工厂能力边界.md](Requirement/客户与工厂能力边界.md) — 谁能用什么、怎样算过。
2. [工具整合架构.md](Design/工具整合架构.md) — 客户 EZCAP + 独立工厂工具包、防误发、模块、迁移阶段。
3. [2026-10-22 交接文档](Change/2026-10-22_升级向导合并入库与交接.md) 与 [待办事项.md](Record/待办事项.md) — 接手升级向导先看这两份。
4. [工作日志.md](Record/工作日志.md) — 当天讨论原文。
