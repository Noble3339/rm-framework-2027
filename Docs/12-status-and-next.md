# 12 · 当前状态与下一步（交接用）

> 用途：**开新对话时先读这一份**，不用从头回忆。
> 最近更新：**2026-12-10 21:47**

---

## 一、一句话状态

框架**在 C8T6 真机上跑起来了**（1ms 时基 + 1Hz 心跳灯）；
**FreeRTOS 已经进了构建**（五个任务 + 10KB 堆，两个目标都 0 error / 0 warning），
但**还没上电验证**。

仓库 **25+ 条提交 / 已推送 GitHub**，八道自动检查全绿。

**提交物只差一件：演示视频。**
**技术上差一件：RTOS 上电跑通（今晚可以做完）。**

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
| Keil 工程可用 | `check_projects.ps1`：引用文件齐全、无 BOM（两个工程都查） |
| 仓库自包含 | `check_clone.ps1`：clone 后四道检查仍全过 |
| **真机跑通（裸机）** | `06-test-report.md` **记录 10**：TIM4 时基 + mod_led + GPIO 全链路 |
| **FreeRTOS 编译通过** | `06-test-report.md` **记录 11**：两目标 0 error / 0 warning，RAM 68%、Flash 46%（裸机 14,800/2,144 B，RTOS 29,060/13,880 B） |

---

## 三、还没做的（按优先级）

### ① 演示视频（**唯一缺的提交物**）

```powershell
# 看还差什么
cd D:\deepseek\rm-2027\rm-framework-2027\Tests\host
powershell -ExecutionPolicy Bypass -File .\check_submission.ps1
```

分镜见 `Docs/07-demo-script.md` 第六节。**FreeRTOS 跑通后可以多拍一段**：
Watch 窗口里的 `g_heap_free` / `g_tick_skew_ms` / `g_wm_*`（比只有灯闪有说服力得多）。

### ② RTOS 上电验证（**现在就能做**）

```powershell
# 打开这个工程（不是 rm-c8t6.uvprojx，别搞混）
D:\deepseek\rm-2027\rm-framework-2027\Projects\rm-c8t6-keil\MDK-ARM\rm-c8t6-rtos.uvprojx
```

清单在 `Docs/11` §六，五步：编译 → 下载 → 看闪码 → Watch 三个变量 → 录屏。

**期望的闪码**：1 次长闪（HSE 正常）→ 进度 4 次 → 自检 5 快闪 → 1Hz 心跳。

### ③ 串口输出（如果有 USB-TTL 模块）

RTOS 目标已经默认打开日志（`BSP_BRINGUP_NO_LOG=0`），接线即可：

`PA9 → 模块 RX`、`PA10 → 模块 TX`、`GND`，115200 8N1。

期望输出见 `Docs/11` §五-3。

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
| 裸机工程 | `Projects\rm-c8t6-keil\MDK-ARM\rm-c8t6.uvprojx` |
| **RTOS 工程** | `Projects\rm-c8t6-keil\MDK-ARM\rm-c8t6-rtos.uvprojx` |
| FreeRTOS 内核 | `FreeRTOS/`（V10.5.1，入库，来源见其 README） |
| 可运行工程（本地） | `D:\deepseek\stm32\rm-c8t6` |
| 上机手册 | `Docs/10-bringup-manual.md`（含"灯不闪四步定位"） |
| 缺陷全过程 | `Docs/06-test-report.md`（11 条记录） |
| FreeRTOS 集成 | `Docs/11-freertos-integration.md` |
| AI 协作记录 | `Docs/ai-sessions/`（4 份） |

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

# 无头编译两个目标（不打开 Keil GUI，可复现）
$uv = "D:\stm32\keil5\UV4\UV4.exe"
$mk = "D:\deepseek\rm-2027\rm-framework-2027\Projects\rm-c8t6-keil\MDK-ARM"
& $uv -b "$mk\rm-c8t6.uvprojx"      -t rm-c8t6      -j0 -o "$mk\build-bare.log"
& $uv -b "$mk\rm-c8t6-rtos.uvprojx" -t rm-c8t6-rtos -j0 -o "$mk\build-rtos.log"
```

> ⚠️ 无头编译时**别让 Keil GUI 开着同一个工程**：会串到那个常驻实例上，结果不可信。
> 编译完记得看日志里的 `Program Size` 对不对（裸机 14,780 / RTOS 28,992）。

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
| 7 | 一个工程两个 Target，命令行编译串味 | 拆成两个工程文件（记录 11） |
| 8 | **`Projects/.../Framework/` 镜像副本腐化** | Keil 编的是旧 `bsp_hal_callback.c`（没有 TIM3 分支）→ `HAL_Delay` 死等 → 停在 `hal.c:306`。已删镜像，工程直接引用 `BSP/` |
| 9 | 旧版 RAM 预算把 5 个任务栈算成 2.4KB | 实际 6.1KB，6KB 堆必炸 → 改 10KB |

**记住**：`bsp_gpio_*` 必须先 `bsp_gpio_init()`，否则一切写引脚都是空操作。

**再记一条**：改了工程引用的源文件路径后，**必须 Rebuild 而不是 Build** —— 对象文件名没变，Keil 会跳过重编，把旧 .o 链进去。

---

## 七、时间线（考核）

| 节点 | 日期 | 状态 |
|---|---|---|
| 仓库 + 骨架 | 12-07 | ✅ |
| 真机跑通（C8T6 裸机） | 12-07 夜 | ✅ |
| **FreeRTOS 进构建** | 12-10 夜 | ✅ 编译通过，待上电 |
| **三总线通（检查点 A）** | 12-31 | 🟡 UART 部分通（无 TTL 模块看不出来）；I2C/CAN 待验 |
| 双板移植（检查点 B） | 1-31 | 🟡 C8T6 已通；ZET6 待调试器 |
| 文档 + 视频（检查点 C） | 2-14 | 🟡 文档齐；**视频缺** |
| **投递** | **2027-02-21 23:59** | 投 `2836095326@qq.com` |

---

## 八、2026-12-10 收工时状态（明天从这里接着干）

### 已经确认跑起来的（有实测数据）

| 项 | 实测值 | 判读 |
|---|---|---|
| `g_heap_free` | **0x5E0 = 1504 B** | 10KB 堆用了 8736 B，与预算（≈8.2KB）一致；两次采样不变 = 无泄漏 |
| `g_wm_ctrl` | **0xC2 = 194 字**（总 256） | control_task 只用 62 字，余量 76% |
| `g_tick_skew_ms` | **0xAA9 = 2729 ms**，两次采样完全相同 | 差值 = 调度器启动前的引导时间（500+50+2150ms 自检），两路时基**同速** |
| 调度器 | 上述变量能被 `heartbeat_task` 写出来 | **RTOS 已经跑起来了**（不是纸面） |

### 还没解决的（1 个）

| 现象 | 推测 | 明天第一步 |
|---|---|---|
| **PC13 指示灯定住不动** | `heartbeat_task` 能跑 → 调度器活着 → 问题在 `led_task`（优先级 1 / 10ms）或 `mod_led` 状态机 | Watch 加 **`g_fault_pc`**：<br>• = 0 → 没异常，查 `led_task` 是否真在跑（加断点 / 看 `xTickCount`）<br>• ≠ 0 → 把值发知汐，用 axf 反查是哪个函数炸的 |

> `g_fault_pc` 是今晚新加的硬故障取证变量（`stm32f1xx_it.c`）。
> 有它之后，"灯定住"这件事**不用再猜**：先分清"任务没跑"还是"CPU 炸了"。

### 今晚修掉的三个真 bug（都已提交）

| # | bug | 提交 |
|---|---|---|
| 1 | 工程编的是 `Projects/.../Framework/` **过期镜像副本**，里面没有 TIM3 时基分支 → `HAL_Delay` 死等 → 停在 `hal.c:306` | `98c83f7` |
| 2 | 日志走 DMA 但工程没配 DMA（`hdmatx = NULL`）→ HAL 写空指针 → HardFault | `27ac323` |
| 3 | `HardFault_Handler` 只会 `while(1)` 空转，出事无从定位 → 改成取证版 | `27ac323` |

### 明天的顺序（20 分钟内）

1. 看 `g_fault_pc`（决定走哪条路）
2. 修 `led_task` / `mod_led`
3. 灯 1Hz 闪起来 → **录 30 秒**（灯 + Watch 里的 `xTickCount`）
4. 把五个 `g_wm_*` 的实测值回填 `Docs/05` 的栈大小表
5. 写 `Docs/06` 记录 12（含上面这些数字）
