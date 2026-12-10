# Docs · 开发文档索引

> 考核提交要求：Markdown、含方案选择 / 关键参数 / 测试数据 / 问题记录，附在仓库中。

| 文件 | 内容 | 状态 |
|---|---|---|
| [01-architecture.md](01-architecture.md) | 分层架构图、依赖规则、BSP 再分两半 | 🟡 骨架 |
| [02-directory.md](02-directory.md) | 目录说明、命名规范、Keil Group 对应 | 🟡 骨架 |
| [03-interfaces.md](03-interfaces.md) | 统一错误码、日志接口、三态 API 命名、自查表 | 🟡 规范已定 |
| [04-porting.md](04-porting.md) | ZET6↔C8T6 差异、移植只改 3 处、验收标准 | 🟡 待 W8 验证 |
| [05-task-design.md](05-task-design.md) | FreeRTOS 任务划分 + **为什么这样分** | ⬜ W7 |
| [06-test-report.md](06-test-report.md) | 指标、原始数据、问题记录（逐条） | 🟢 持续追加 |
| [07-demo-script.md](07-demo-script.md) | 演示视频分镜脚本 + 录制清单 + Plan B | 🟢 已就绪 |
| [08-verification-summary.md](08-verification-summary.md) | **一页看完所有验证数据** | 🟢 已就绪 |
| [09-submission-checklist.md](09-submission-checklist.md) | 提交四件套自查 + 邮件模板 + 倒排时间 | 🟢 已就绪 |
| [10-bringup-manual.md](10-bringup-manual.md) | **上机调试手册**：烧录→串口→I2C→CAN→换芯片 | 🟢 已就绪 |
| [11-freertos-integration.md](11-freertos-integration.md) | **FreeRTOS 集成**：SysTick 冲突、优先级、RAM 预算、栈水位验证 | 🟡 待真机验证 |
| [12-status-and-next.md](12-status-and-next.md) | **★ 当前状态与下一步（开新对话先读这份）** | 🟢 已就绪 |
| `Tests/host/check_submission.ps1` | **上面那张清单的可执行版**（退出码即结论） | 🟢 已就绪 |
| [ai-sessions/](ai-sessions/) | 与 AI Agent 的对话记录（**考核要求提交**） | 🟢 持续追加 |
| [weekly/](weekly/) | 每周复盘，是本文档的素材来源 | 🟢 W1 起 |

---

## 写作约定

1. **先说结论，再说过程**。评审没时间看你绕圈。
2. **每个设计决定都要写"为什么不选另一个"**——考核原文强调「如何取舍」，这比"我做了什么"值钱。
3. **失败的尝试也要写**。`06-test-report.md` 里留「问题记录」一节，这体现的是调试能力。
4. **贴数字，不贴形容词**。不写"速度很快"，写"10 秒 10002 tick，误差 0.02%"。

---

## 文档篇幅建议

| 文档 | 目标页数 |
|---|---|
| 01 架构 | 2–3 页 |
| 02 目录 | 1–2 页 |
| 03 接口 | 3–4 页 |
| 04 移植 | 2 页 |
| 05 任务 | 2 页（表格为主） |
| 06 测试 | 2–3 页（数据为主） |
