# rm-framework-2027

Omnissiah Link 战队 · 2027 赛季电控组招新考核 **任务 01 · Frameworks** 交付仓库。

**仓库地址**：<https://github.com/Noble3339/rm-framework-2027>

> 作者：沈奕辰（电控）
> 截止：**2027-02-21 23:59**
> 交付物：Git 仓库（完整 commit）· 开发文档 · 测试视频 · AI Session 记录

---

## 一、这是什么

一套基于 STM32 的分层嵌入式框架，目标是：

1. 把 **UART / CAN / I2C** 三种总线封装成统一接口；
2. 支持**阻塞 / 中断 / DMA** 多种工作方式，并说明各自适用场景；
3. 用 **FreeRTOS** 做任务划分，给出优先级、周期、栈大小与通信方式；
4. 有**统一错误码与日志**，不允许静默失败；
5. 能在 **两个不同型号的 STM32** 之间最小移植——本项目用 **STM32F103ZET6**（主）与 **STM32F103C8T6**（移植目标）。

---

## 二、分层架构（一句话版）

```
Applications（业务：这辆车/这台云台要干什么）
        ↓
Modules（模块：电机、IMU、云台、底盘……只调 BSP 接口）
        ↓
BSP & hardware level algorithms（板级：串口、CAN、I2C、定时器）
        ↓
STM32 HAL（ST 官方库）
        ↓
LL / CMSIS（寄存器级 / 内核）
```

**硬规矩：Applications 和 Modules 不许直接调 HAL。** 详细见 [Docs/01-architecture.md](Docs/01-architecture.md)。

---

## 三、目录导航

| 目录 | 放什么 | 文档 |
|---|---|---|
| `Applications/` | 业务逻辑、任务入口 | [README](Applications/README.md) |
| `Modules/` | 设备模块（电机/IMU/云台） | [README](Modules/README.md) |
| `BSP/` | 板级驱动（串口/CAN/I2C） | [README](BSP/README.md) |
| `BSP/Interface/` | **硬件无关**接口头文件 | [接口说明](Docs/03-interfaces.md) |
| `BSP/Driver/` | 具体芯片实现 | [目录说明](Docs/02-directory.md) |
| `Docs/` | 开发文档 | [文档索引](Docs/README.md) |
| `Tests/host/` | PC 端测试与四道自动检查 | [README](Tests/README.md) |

> 板子到手第一件事：看 [上机调试手册](Docs/10-bringup-manual.md)。
> 想直接编译：打开 [Projects/rm-c8t6-keil](Projects/README.md)（Keil 工程，clone 即用）。
> 想知道还差什么：跑 `Tests/host/check_submission.ps1`。

---

## 四、考核要求对照表

| 考核要求 | 落在哪里 | 当前状态 |
|---|---|---|
| 1. 分层架构 | `BSP/ Modules/ Applications/` | 🟢 **已落地**，并有自动红线检查 |
| 2. FreeRTOS 任务划分 + 理由 | `Docs/05-task-design.md` | ⬜ 待 W7 |
| 3. 每外设 ≥2 种方式（阻塞/中断/DMA） | `BSP/Interface/*.h` | 🟢 **UART 三种 ✔ ／ I2C 两种 ✔ ／ CAN 两种 ✔** |
| 4. 统一错误码 + 日志 | `bsp_err.h` / `bsp_log.h` | 🟢 **已打通**（错误码 + 日志 + 串口 sink） |
| 5. 另一型号 STM32 最小移植 | `Docs/04-porting.md` | 🟡 port 表已分两型号，**待真机验证** |

---

## 五、开发约定（先看这两条，避免返工）

1. **所有代码只能写在 CubeMX 的 `USER CODE BEGIN/END` 区间内**，否则重新生成会被删。
2. **一次只改一个变量**：改完能编译、能跑、能验证，再改下一处。每次验证完提交一次 commit。

---

## 六、提交记录规范

```
<type>: <一句话说清改了什么>

type ∈ feat | fix | docs | refactor | chore | test
```

例：
- `chore: init repo skeleton`
- `feat(bsp): add uart blocking transmit`
- `docs: add porting steps for C8T6`

**不接受只留一个"最终版"提交。** 评审要看的是过程。
