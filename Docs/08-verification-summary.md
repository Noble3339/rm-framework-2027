# 08 · 验证总表（一页看完）

> 给评审看的一页纸。**所有数字都是实测，不是估计。**
> 最近更新：**2026-12-13 13:05**（RTOS 上电跑通之后）

---

## 一、当前总览

| 项 | 数字 | 说明 |
|---|---|---|
| 提交数 | **30** | 每步一个 commit，message 写清「改了什么、为什么」 |
| 跟踪文件 | **421** | 其中 FreeRTOS 内核 27 个（第三方，LICENSE 随附） |
| 库代码 | **2,526 行 / 40 文件** | 四层架构（Applications / Modules / BSP / Port） |
| 单元测试 | **719 行 / 8 个套件** | 纯逻辑，PC 上跑，`build.ps1` 一键 |
| 自动检查 | **9 道 / 567 行** | 见 §二 |
| 开发文档 | **13 份 + AI Session 4 份** | 含缺陷全过程（`06`） |
| **真机验证** | ✅ **C8T6：裸机 + RTOS 双跑通** | 见 §三；ZET6 待调试器 |

---

## 二、九道自动检查（退出码即结论）

| # | 检查 | 命令 | 结果 | 能证明什么 |
|---|---|---|---|---|
| 1 | 单元测试（8 套件） | `build.ps1` | ✅ 0 | 错误码 / 日志 / 时基 / 环形缓冲 / CAN 时序 / 电机协议 / 指示灯 / GPIO 抽象 |
| 2 | 语法体检（14 文件） | `check_drivers.ps1` | ✅ 0 | 驱动与任务层编译级正确（HAL + FreeRTOS 桩） |
| 3 | 分层红线（14 文件） | `check_layering.ps1` | ✅ 0 | Interface 层零硬件依赖 |
| 4 | 文档完整性 | `check_docs.ps1` | ✅ 0 | 头文件导出的函数全在文档里（数量由脚本现算，不写死） |
| 5 | 文档链接 | `check_links.ps1` | ✅ 0 | 无死链 |
| 6 | 声明 ↔ 实现 | `check_api_impl.ps1` | ✅ 0 | 防 Keil 链接时 `undefined symbol` |
| 7 | Keil 工程完整性 | `check_projects.ps1` | ✅ 0 | 两个工程的引用文件都在、无 BOM |
| 8 | **仓库自包含** | `check_clone.ps1` | ✅ 0 | **干净 clone 后四道检查仍全过** |
| 9 | 提交包自检 | `check_submission.ps1` | 🟡 1 | 只差演示视频（其余全绿） |

> 第 8 道最容易被忽略，也最能说明问题：**"我本机能跑"和"别人 clone 下来能跑"是两件事。**
>
> ⚠️ **九道全绿也不等于"跑对了"** —— 2026-12-10 的两次翻车（镜像副本过期、DMA 未配）都是 0 error / 全绿，
> 只有上电才暴露。详见 `Docs/06` 记录 11。**所以下面 §三 的真机数据才是主证据。**

---

## 三、真机实测（C8T6，20KB RAM / 64KB Flash）

### 1. 编译产物（Keil ARMCLANG V6.24，`Rebuild` 全量）

| 目标 | Code | RO-data | RW-data | ZI-data | RAM 合计 | 结果 |
|---|---|---|---|---|---|---|
| `rm-c8t6`（裸机） | 14,856 | 980 | 16 | 2,144 | 2,160 B | 0 error / 0 warning |
| `rm-c8t6-rtos`（五任务） | 29,124 | 1,260 | 20 | 13,876 | 13,896 B（**68%**） | 0 error / 0 warning |

> RTOS 版比裸机版多 **14.2KB Flash / 11.7KB RAM**，其中 10KB 是 FreeRTOS 堆（`ucHeap`，`.map` 可查）。
> 余量：RAM 6.6KB、Flash 35KB —— 后面接 MPU6050、CAN 电机都还有地方。

### 2. 上电闪码（串口没接也能读懂的诊断序列）

| 闪法 | 含义 | 证明的层次 |
|---|---|---|
| 1 次长闪（400ms） | HSE 8MHz 起振，72MHz | 时钟 |
| 10 次快闪（1+2+3+4） | GPIO → 串口 → 日志 → 时基，四步全过 | BSP 初始化 |
| 5 次稍慢的快闪 | `bsp_tick_ms()` 在涨（TIM4 中断真的进来了） | 时基 |
| **1Hz 亮灭** | `led_task`（优先级 1 / 10ms）在跑 | **FreeRTOS 调度** |

### 3. 运行期数据（调试器 Watch 窗口，勾 Periodic Window Update 读取）

| 变量 | 实测值 | 判读 |
|---|---|---|
| `g_heap_free` | **1,504 B** | 10KB 堆用了 8,736 B，多次采样不变 → 无泄漏 |
| `g_wm_ctrl` | **194 字**（栈 256 字） | control_task 只用 62 字，余量 76% |
| `g_tick_skew_ms` | **2,729 ms**，恒定 | = 启动前的固定偏移（自检 2,150ms + 延时 550ms）；**不增长 = TIM4 与 SysTick 同速** |
| `g_fault_pc` | **0** | 全程没有一次 HardFault |

> `g_*` 是 `Applications/app_tasks.c` 里的 `volatile` 取证变量：故意放在全局，
> 就是为了**没有串口也能用调试器取证**（C8T6 蓝板无板载 USB-TTL）。

---

## 四、考核五项要求 → 证据

| 要求 | 代码 | 证据 |
|---|---|---|
| 1. 分层架构 | 四层目录 + 逻辑引脚名 | `check_layering.ps1`：14 文件零硬件依赖；`Docs/01` 架构图 |
| 2. FreeRTOS 任务划分 | `app_tasks.c`：5 任务 + 2 队列 + 2 互斥量 | `Docs/05` 逐条"为什么"；**§三-2/3 的真机数据（调度、栈、堆、时基）** |
| 3. 每外设 ≥2 种方式 | UART 三种 / I2C 两种 / CAN 两种 | `Docs/03` §五 适用场景表；驱动实现 |
| 4. 错误码 + 日志 | 9 个错误码 + 分级日志 + 串口 sink | `test_bsp_err` / `test_bsp_log`；**真机 `log_info` 实际输出**（无 TTL，靠调试器与单元测试佐证） |
| 5. 跨型号移植 | 两份 port 表（ZET6 TIM6 / C8T6 TIM4） | `Docs/04` §六 逐项清单；C8T6 侧已真机验证，ZET6 侧待调试器 |

---

## 五、还缺什么（诚实清单）

| 缺口 | 影响 | 怎么补 |
|---|---|---|
| **演示视频** | 提交物缺一项 | 按 `Docs/07` §六 拍，E/F 两段已有台词 |
| ZET6 未上电 | 要求 5 只有一半实物证据 | 借 ST-Link V2（十几块）；否则用"两份 port 表 + diff"作替代证据 |
| I2C / CAN 未接实物 | 要求 1 的三总线只有 UART 真跑过 | CAN 可先做**环回自测**（`bsp_can_set_loopback`，不需要收发器）；I2C 等 MPU6050 |
| 5 个任务栈水位只测到 1 个 | 要求 2 的"实测"只完成 1/5 | 调试器读 `g_wm_comm` / `sensor` / `led` / `beat` 后回填 `Docs/05` |

---

## 六、怎么自己复核（任何人都能）

```powershell
cd Tests\host
powershell -ExecutionPolicy Bypass -File .\build.ps1            # 8 套件
powershell -ExecutionPolicy Bypass -File .\check_drivers.ps1    # 语法
powershell -ExecutionPolicy Bypass -File .\check_layering.ps1   # 分层
powershell -ExecutionPolicy Bypass -File .\check_docs.ps1       # 文档
powershell -ExecutionPolicy Bypass -File .\check_links.ps1      # 链接
powershell -ExecutionPolicy Bypass -File .\check_api_impl.ps1   # 声明↔实现
powershell -ExecutionPolicy Bypass -File .\check_projects.ps1   # Keil 工程
powershell -ExecutionPolicy Bypass -File .\check_clone.ps1      # 自包含
powershell -ExecutionPolicy Bypass -File .\check_submission.ps1 # 提交包
```

**全部返回 0 才算通过。** 任何一道非 0，就是还欠东西。

无头编译（不开 Keil GUI，可复现）：

```powershell
$uv = "D:\stm32\keil5\UV4\UV4.exe"
$mk = "D:\deepseek\rm-2027\rm-framework-2027\Projects\rm-c8t6-keil\MDK-ARM"
& $uv -b "$mk\rm-c8t6.uvprojx"      -t rm-c8t6      -j0 -o "$mk\bare.log"
& $uv -b "$mk\rm-c8t6-rtos.uvprojx" -t rm-c8t6-rtos -j0 -o "$mk\rtos.log"
```

期望：裸机 `Code=14856`，RTOS `Code=29124 ZI=13876`。
