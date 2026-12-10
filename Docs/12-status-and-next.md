# 12 · 当前状态与下一步（交接用）

> 用途：**开新对话时先读这一份**，不用从头回忆。
> 最近更新：**2026-12-10 21:31**

---

## 一、一句话状态

框架已经**在 C8T6 真机上跑起来**（1ms 时基 + 1Hz 心跳灯），
仓库 **23 条提交 / 已推送 GitHub**，八道自动检查全绿。

**提交物只差一件：演示视频。**

---

## 二、已经验证过的（有证据）

| 项 | 证据 |
|---|---|
| 分层架构没塌 | `check_layering.ps1`：14 个 Interface 文件零硬件依赖 |
| 纯逻辑正确 | `build.ps1`：**8 个测试套件**全过（含 GPIO 抽象层 16 项断言） |
| 驱动能编译 | `check_drivers.ps1`：14 文件（HAL + FreeRTOS 桩） |
| 文档完整 | `check_docs.ps1`：头文件导出的函数全在文档里 |
| 文档无死链 | `check_links.ps1` |
| 声明都有实现 | `check_api_impl.ps1`：防 Keil 链接时 undefined symbol |
| Keil 工程可用 | `check_projects.ps1`：引用文件齐全、无 BOM |
| 仓库自包含 | `check_clone.ps1`：clone 后四道检查仍全过 |
| **真机跑通** | `06-test-report.md` **记录 10**：TIM4 时基 + mod_led + GPIO 全链路 |

---

## 三、还没做的（按优先级）

### ① 演示视频（**唯一缺的提交物**）

```powershell
# 看还差什么
cd D:\deepseek\rm-2027\rm-framework-2027\Tests\host
powershell -ExecutionPolicy Bypass -File .\check_submission.ps1
```

分镜见 `Docs/07-demo-script.md` 第六节（已按"现在能拍到什么"重排）。

**现在就能拍**：架构讲解 + 八道检查 + Keil 编译 + 下载 + **心跳灯**。

### ② 串口输出（如果有 USB-TTL 模块）

改一个宏：

```c
/* D:\deepseek\stm32\rm-c8t6\Core\Src\main.c */
#define BSP_BRINGUP_NO_LOG   0    /* 排障时是 1，改回 0 日志就回来 */
```

接线：`PA9 → 模块 RX`、`PA10 → 模块 TX`、`GND`，115200。

期望输出：

```
[I][APP ] boot, board=F103C8
[I][TICK] tick ready, board=F103C8
[I][APP ] alive 1003 ms
```

### ③ FreeRTOS 集成（考核要求 2）

`Docs/11-freertos-integration.md` 里有完整步骤，关键点：

- `FreeRTOSConfig.h` 已按四个任务调好（`Projects/freertos/`）
- **必须把 HAL 时基挪到 TIM3**（`stm32f1xx_hal_timebase_tim.c` 已备好）
- 工程 Define 加 `BSP_HAL_TIMEBASE_TIM3`
- 删掉 `stm32f1xx_it.c` 里的 `SysTick_Handler` / `PendSV_Handler` / `SVC_Handler`

### ④ ZET6（要求 5 的另一半）

ZET6 仍卡在调试器：那台 **CMSIS-DAP 无线仿真器**在 ZET6 侧报
`No Debug Unit Device found`（只枚举出串口）。

**建议**：借一个 ST-Link V2（十几块），比继续折腾那台 DAP 快。

> 即使 ZET6 不通，要求 5 也有替代证据：两份 port 表并列 +
> C8T6 工程能编译 + 文档写清差异（`Docs/04` §六）。

---

## 四、关键路径

| 东西 | 位置 |
|---|---|
| 框架仓库 | `D:\deepseek\rm-2027\rm-framework-2027` |
| 在线仓库 | <https://github.com/Noble3339/rm-framework-2027> |
| 可编译工程 | `Projects\rm-c8t6-keil\MDK-ARM\rm-c8t6.uvprojx` |
| 可运行工程（本地） | `D:\deepseek\stm32\rm-c8t6` |
| 上机手册 | `Docs/10-bringup-manual.md`（含"灯不闪四步定位"） |
| 缺陷全过程 | `Docs/06-test-report.md`（10 条记录） |
| AI 协作记录 | `Docs/ai-sessions/`（3 份） |

---

## 五、常用命令

```powershell
cd D:\deepseek\rm-2027\rm-framework-2027\Tests\host

# 全部单元测试（8 套件）
powershell -ExecutionPolicy Bypass -File .\build.ps1

# 八道检查
powershell -ExecutionPolicy Bypass -File .\check_scripts.ps1
powershell -ExecutionPolicy Bypass -File .\check_drivers.ps1
powershell -ExecutionPolicy Bypass -File .\check_layering.ps1
powershell -ExecutionPolicy Bypass -File .\check_docs.ps1
powershell -ExecutionPolicy Bypass -File .\check_links.ps1
powershell -ExecutionPolicy Bypass -File .\check_api_impl.ps1
powershell -ExecutionPolicy Bypass -File .\check_projects.ps1
powershell -ExecutionPolicy Bypass -File .\check_clone.ps1

# 提交前总检（退出码 0 = 可以交）
powershell -ExecutionPolicy Bypass -File .\check_submission.ps1
```

---

## 六、最近踩过的坑（细节见 `06-test-report.md`）

| # | 坑 | 一句话 |
|---|---|---|
| 1 | 用 CMSIS-DAP 却在 Keil 里选 ST-Link | 看实物确认型号 |
| 2 | `.uvprojx` 被加了 BOM | Keil 打不开；改工程文件要按文本改 |
| 3 | `HAL_I2C_MODULE_ENABLED` 没开 | port 表的类型就未定义 |
| 4 | **`main()` 漏 `bsp_gpio_init()`** | 所有写引脚被保护挡掉，灯不亮且无报错 |
| 5 | `mod_led` 用 `(void)` 吞掉错误 | **静默失败**，靠闪码才定位 |
| 6 | HSE 失败时 `Error_Handler()` 静默死循环 | 已改两级时钟 + 闪码 |

**记住**：`bsp_gpio_*` 必须先 `bsp_gpio_init()`，否则一切写引脚都是空操作。

---

## 七、时间线（考核）

| 节点 | 日期 | 状态 |
|---|---|---|
| 仓库 + 骨架 | 12-07 | ✅ |
| 真机跑通（C8T6） | 12-07 夜 | ✅ |
| **三总线通（检查点 A）** | 12-31 | 🟡 UART 部分通（无 TTL 模块看不出来）；I2C/CAN 待验 |
| 双板移植（检查点 B） | 1-31 | 🟡 C8T6 已通；ZET6 待调试器 |
| 文档 + 视频（检查点 C） | 2-14 | 🟡 文档齐；**视频缺** |
| **投递** | **2027-02-21 23:59** | 投 `2836095326@qq.com` |
