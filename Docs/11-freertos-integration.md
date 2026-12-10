# 11 · FreeRTOS 集成（C8T6）

> 目标：把 `Applications/app_tasks.c` 里的五个任务**真正跑起来**，并且让"它在跑"这件事**能被看见**。
>
> 状态：🟢 **已在 Keil（ARMCLANG V6.24）上编译通过 —— 0 error / 0 warning**
> （2026-12-10 21:45，编译日志与体积见 §五；**上电验证待做**，步骤见 §六）
>
> 这份文档解决的是"一开 FreeRTOS 就 HardFault / HAL 超时全乱 / 链接说重复定义"这三个坑，
> 以及一个更隐蔽的坑：**同一个工程放两个目标时，命令行编译会串味**（§二）。

---

## 一、先讲清楚：谁抢了 SysTick

```
FreeRTOS 要 SysTick  →  做任务调度 tick
HAL      要 SysTick  →  做 HAL_Delay / HAL_GetTick / 各外设超时
```

抢同一个中断的后果：

| 谁赢 | 现象 |
|---|---|
| FreeRTOS 赢 | `HAL_GetTick()` 不涨 → 所有 HAL 超时立刻失效，串口发送报 `HAL_TIMEOUT` |
| HAL 赢 | 调度 tick 不准 → 任务延迟错乱，甚至卡死 |

**本工程的解法**：HAL 时基挪到 **TIM3**，SysTick 让给 FreeRTOS，框架自己的 1ms 时基仍在 **TIM4**。

三个定时器各管一段，互不重叠：

| 定时器 | 归属 | 优先级 | 用途 |
|---|---|---|---|
| SysTick | FreeRTOS | 15（最低） | 调度节拍，1kHz |
| TIM3 | HAL | 0（由 `TICK_INT_PRIORITY` 决定） | `HAL_GetTick()` / `HAL_Delay()` |
| TIM4 | 框架 `bsp_tick` | 2 | `bsp_tick_ms()`，供业务代码用 |

> ⚠️ **TIM4 优先级 2 高于 `configMAX_SYSCALL_INTERRUPT_PRIORITY`（5）**，
> 所以 TIM4 中断里**只能** `bsp_tick_inc()`，**绝对不能**调任何 FreeRTOS API
> （`xQueueSendFromISR` 也不行）。发队列的入口在 CAN/UART 回调，中断优先级设为 6。

---

## 二、为什么是两个工程文件，而不是一个工程两个目标

第一版做的是"一个工程两个目标"（`rm-c8t6` + `rm-c8t6-rtos`），GUI 里点 Build 一切正常。
但**命令行**编译时出现了串味：

```powershell
# 明明指定了裸机目标，日志里却在编 FreeRTOS 的源文件
UV4.exe -b rm-c8t6.uvprojx -t rm-c8t6 ...
#   Build target 'rm-c8t6'
#   ../../../FreeRTOS/tasks.c(39): error: 'FreeRTOS.h' file not found
```

判定为 uVision 命令行在"一个工程文件含多个 Target"时的行为不可复现
（与 GUI 不一致），而**不可复现的构建不能当验收证据**。

**改为两个独立工程文件，一个文件一个目标**：

| 工程文件 | 目标 | 用途 |
|---|---|---|
| `rm-c8t6.uvprojx` | `rm-c8t6` | 裸机版：最短启动路径，排障用（`BSP_BRINGUP_NO_LOG=1`） |
| `rm-c8t6-rtos.uvprojx` | `rm-c8t6-rtos` | RTOS 版：五个任务 + 日志（`BSP_BRINGUP_NO_LOG=0`） |

> 代价：两个文件里的 HAL/框架文件清单是重复的。
> 收益：`-b` 的行为**确定**，任何人在任何机器上跑出的结果是同一个。
> 这个取舍写在这里，是为了让看的人知道"不是不会用多目标，是故意不用"。

---

## 三、加了哪些文件

### 1. FreeRTOS 内核（已入库，clone 即可用）

`FreeRTOS/` 目录，V10.5.1，来源与 commit 见 `FreeRTOS/README.md`：

| 文件 | 说明 |
|---|---|
| `tasks.c` `queue.c` `list.c` `timers.c` | 内核核心 |
| `include/*.h` | 全部头文件 |
| `portable/GCC/ARM_CM3/port.c` | Cortex-M3 移植层 |
| `portable/MemMang/heap_4.c` | 带碎片合并的堆（**别用 heap_1**，它不能 free） |

> **为什么 M3 用 `GCC/` 而不是 `RVDS/`**：本机是 **ARMCLANG V6.24（AC6）**，
> AC6 已不支持 RVDS 的 `__asm void` 语法，FreeRTOS 官方在
> `portable/ARMClang/Use-the-GCC-ports.txt` 里明确写了"AC6 用 GCC 移植层"。

### 2. 工程里新增的三个源文件

| 文件 | 作用 |
|---|---|
| `Applications/app_tasks.c` | 五个任务 + 队列/互斥量 + 内核钩子 |
| `Projects/freertos/stm32f1xx_hal_timebase_tim.c` | 把 HAL 时基换到 TIM3（`HAL_InitTick` 的覆盖实现） |
| `FreeRTOS/portable/...` | 见上表 |

### 3. 工程配置（`rm-c8t6-rtos.uvprojx`）

```
Define:
  USE_HAL_DRIVER, STM32F103xB, BSP_RTOS, BSP_HAL_TIMEBASE_TIM3, BSP_BRINGUP_NO_LOG=0

IncludePath 追加：
  ../../../FreeRTOS/include
  ../../../FreeRTOS/portable/GCC/ARM_CM3
  ../../freertos                    ← FreeRTOSConfig.h 所在
  ../../../Applications
```

三个宏分别负责什么：

| 宏 | 作用 | 不定义会怎样 |
|---|---|---|
| `BSP_RTOS` | 让 `main()` 走调度器分支、让 `stm32f1xx_it.c` 让出三个内核异常 | 链接报 `SysTick_Handler multiply defined` |
| `BSP_HAL_TIMEBASE_TIM3` | 让 `bsp_hal_callback.c` 认出 TIM3 并调 `HAL_IncTick()` | `HAL_Delay` 立刻返回，`HAL_GetTick` 不涨 |
| `BSP_BRINGUP_NO_LOG=0` | 打开串口日志（要证据） | 只有灯，没有日志 |

### 4. 中断归属：`stm32f1xx_it.c` 里三个函数被宏包起来了

```c
#if !defined(BSP_RTOS)
void SVC_Handler(void)    { }      /* FreeRTOS 目标下由 port.c 提供 */
void PendSV_Handler(void) { }      /* 任务切换 */
void SysTick_Handler(void){ HAL_IncTick(); }
#endif
```

> **为什么用宏而不是直接删**：删掉后切回裸机目标就编不过了。
> 二选一必须是**编译期**的事，不能靠人记得改回来。

---

## 四、RAM 预算（C8T6 只有 20KB，这是算出来的）

| 项 | 算法 | 结果 |
|---|---|---|
| 5 个任务栈 | (512+256+512+128+128) 字 × 4B | **6,144 B** |
| 6 个 TCB（5 任务 + idle） | 约 76 B/个（CM3，含名字与链表项） | ≈ 456 B |
| idle 任务栈 | `configMINIMAL_STACK_SIZE` 128 字 | 512 B |
| timer 任务栈 | `configTIMER_TASK_STACK_DEPTH` 128 字（`configUSE_TIMERS=1`） | 512 B |
| 2 个队列 | 8×16 B + 4×12 B + 队列结构体 | ≈ 336 B |
| 2 个互斥量 | 每个是一个队列结构体 | ≈ 160 B |
| heap_4 块头 | 约 8 B/块 × 13 块 | ≈ 104 B |
| **合计** | | **≈ 8.2 KB** |

`configTOTAL_HEAP_SIZE = 10 KB` → 余量约 **1.8KB**（约 20%）。
**不放大的理由**：R8 之后接 MPU6050（I2C 缓冲）、CAN 队列都会要内存，现在就把余量吃光，后面没得退。

实测（`.map` 文件，2026-12-10）：

```
ucHeap                             0x20000778   Data   10240   heap_4.o(.bss.ucHeap)
Stack_Mem                          0x200031c0   Data    1024   startup_stm32f103xb.o(STACK)
Total RW  Size (RW Data + ZI Data)             13880  (13.55kB)     ← RAM 用了 68%
Total ROM Size (Code + RO Data + RW Data)      30340  (29.63kB)     ← Flash 用了 46%
```

> 余量：RAM 6.7KB / Flash 35KB。所以"后面接电机、IMU 会不会不够"这个问题，现在有数了。

---

## 五、怎么验证（三个层次，从"编过"到"真的在跑"）

### 1. 编译期 —— 数字说了算

```powershell
cd D:\deepseek\rm-2027\rm-framework-2027\Projects\rm-c8t6-keil\MDK-ARM

# 裸机版（必须仍然能编：证明加 RTOS 没破坏原有路线）
UV4.exe -b rm-c8t6.uvprojx      -t rm-c8t6      -j0 -o build-bare.log

# RTOS 版
UV4.exe -b rm-c8t6-rtos.uvprojx -t rm-c8t6-rtos -j0 -o build-rtos.log
```

期望（2026-12-10 实测）：

| 目标 | Code | RO-data | RW-data | ZI-data | RAM 合计 | 结果 |
|---|---|---|---|---|---|---|
| `rm-c8t6`（裸机） | 14,800 | 980 | 16 | 2,128 | 2,144 B | 0 error / 0 warning |
| `rm-c8t6-rtos` | 29,060 | 1,260 | 20 | 13,860 | 13,880 B | 0 error / 0 warning |

> 裸机版数字与加 RTOS 之前基本一致（14,780 → 14,800 / 2,024 → 2,144，+20 B 代码 +120 B RAM 来自新增的 I2C/CAN 句柄占位），说明改动没有意外漏进裸机分支。
> 不一致说明改动漏进了裸机分支 —— 这是回归检查，不是形式主义。

### 2. 运行期 —— 调试器 Watch 窗口（**没有串口也能取证**）

`app_tasks.c` 里特意放了几个 `volatile` 全局变量，加进 Keil 的 Watch 窗口即可实时看：

| 变量 | 含义 | 正常表现 |
|---|---|---|
| `g_wm_comm` / `g_wm_ctrl` / `g_wm_sensor` / `g_wm_led` / `g_wm_beat` | 各任务**历史最小剩余栈**（字） | > 32 健康；0~8 危险 |
| `g_heap_free` | 剩余堆（字节） | 启动后应稳定在 **约 2000**（10KB 减去任务开销） |
| `g_tick_skew_ms` | `bsp_tick_ms() - xTaskGetTickCount()` | 差值应在**固定范围内跳动**，不应持续变大 |

> `g_tick_skew_ms` 持续变大 = 有一路时基预分频算错（TIM3/TIM4/SystemCoreClock 三者之一）。
> 这是"两路 1ms 互相校验"的判据，比单看一个灯可靠得多。

### 3. 串口 —— 有 USB-TTL 时的期望输出

接线：`PA9 → 模块 RX`、`PA10 → 模块 TX`、`GND`，115200 8N1。

```
[I][APP ] boot, board=F103C8
[I][APP ] clock: HSE 72000000 Hz
[I][APP ] init done
[I][APP ] rtos: starting scheduler
[I][TASK] comm_task started
[I][TASK] control_task started
[I][TASK] sensor_task started
[I][TASK] heartbeat started
[W][TASK] can rx cb not registered (can not inited yet)     ← 正常：CAN 还没接
[I][TASK] tasks created, heap free=1xxx B
[I][TASK] alive 1s | stack_free comm=.. ctrl=.. sensor=.. led=.. beat=.. | heap=.. | skew=..ms
[I][TASK] alive 2s | ...
```

**判读**：

| 现象 | 说明 |
|---|---|
| 没有 `tasks created` 那行 | 卡在建任务之前 → 看堆是否够（`configTOTAL_HEAP_SIZE`） |
| `scheduler returned (out of heap?)` + 5 快闪 | 堆不够，`xTaskCreate` 失败 |
| 有 `alive` 但 LED 不闪 | `led_task` 没跑起来 → 查优先级/栈 |
| `skew` 一直变大 | 时基预分频错 |
| 灯定格 + 串口最后一行 `stack overflow: xxx` | 那个任务栈给小了 |

---

## 六、上电验证清单（阿辰照这个做，5 分钟）

- [ ] 1. Keil 打开 `Projects\rm-c8t6-keil\MDK-ARM\rm-c8t6-rtos.uvprojx`，目标选 `rm-c8t6-rtos`，**Rebuild（重建全部，不是 Build）** → 应 0 error
- [ ] 2. 下载（F8）。**期望看到**：上电先慢闪 1 次（HSE 正常）→ 进度闪 4 次 → 自检 5 快闪 → **PC13 以 1Hz 心跳**
- [ ] 3. 进调试（Ctrl+F5），把 `g_heap_free`、`g_tick_skew_ms`、`g_wm_ctrl` 加进 Watch，全速跑
- [ ] 4. 观察 30 秒：`g_heap_free` **不变**（不是慢慢漏）、`g_tick_skew_ms` **不持续变大**、`g_wm_ctrl` **> 32**
- [ ] 5. 截图/录屏：Watch 窗口数值 + 灯在闪（这段直接进演示视频）

> 第 2 步的灯序是**特意保留**的：它证明"框架初始化 → 时基 → RTOS"这条链路每一层都过了。
> 如果卡在某一步，凭闪几下就能定位（闪码表见 `10-bringup-manual.md`）。

---

## 七、常见报错对照

| 报错 / 现象 | 原因 | 改法 |
|---|---|---|
| `L6200E: Symbol SysTick_Handler multiply defined` | `stm32f1xx_it.c` 里也定义了一份 | 用 `BSP_RTOS` 宏把那三个函数包起来（已做） |
| `HAL_Delay` 立刻返回 / 超时乱跳 | HAL 还在用 SysTick | 没定义 `BSP_HAL_TIMEBASE_TIM3`，或 timebase 文件没进工程 |
| 一启动就 HardFault | 中断优先级配置错 | 检查 `configMAX_SYSCALL_INTERRUPT_PRIORITY`（=5），UART/CAN 中断优先级设 6 |
| 触发 `vApplicationMallocFailedHook` | 堆不够 | 加大 `configTOTAL_HEAP_SIZE`，**或先检查是不是栈开大了** |
| 一个任务都不跑 | 没调 `vTaskStartScheduler()` | `app_tasks_start()` 末尾有；检查是否提前 return |
| `free() failed` 之类奇怪断言 | 用了 `heap_1` | 换 `heap_4.c`（本工程已用） |
| 编译报 `'FreeRTOS.h' file not found` | include 路径没加 / 选错目标 | 确认打开的是 `rm-c8t6-rtos.uvprojx` 而不是裸机工程 |

### 一个只有上电才暴露的坑（2026-12-10 实测）

**现象**：一进调试就停在 `stm32f1xx_hal.c:306`（`HAL_GetTick()` 里的 `return uwTick;`），
每次都停在同一行，`HAL_Delay()` 永远不返回，`g_*` 那几个变量一直是 0。

**根因**：工程当时引用的是 `Projects/rm-c8t6-keil/Framework/` 这份**镜像副本**，
而那份 `bsp_hal_callback.c` 是旧版 —— **没有 `BSP_HAL_TIMEBASE_TIM3` 分支**。
TIM3 的中断进来了，回调里却没做任何事 → `HAL_IncTick()` 没人调用 →
`uwTick` 永远是 0 → 所有 `HAL_Delay()` 死等。

**为什么编译期抓不到**：镜像能编译、能链接、体积正常，**0 error / 0 warning**。
只有真正跑起来才会发现"时间不走"。

**修法**：删掉镜像副本，工程直接引用 `BSP/` 与 `Modules/`（见 `Docs/02`）。
**验证**：反汇编 `bsp_hal_callback.o`，确认回调里**同时**有两条分支：

```text
0x0000000e: BEQ.W  bsp_tick_inc      ← TIM4 → 框架时基
0x00000022: B.W    HAL_IncTick       ← TIM3 → HAL 时基（这就是镜像里丢掉的那条）
```

> 这是"自动化检查的边界"的活教材：**8 道检查全绿，仍然挡不住"编的是旧代码"**。
> 检查脚本查的是"文件在不在、函数有没有实现"，查不出"这份文件是不是过期副本"。

> ⚠️ **改过工程文件的源文件路径之后，必须 Rebuild（重建全部），不能只 Build。**
> 因为对象的文件名（`bsp_hal_callback.o`）没变，Keil 会以为"已是最新"而跳过重编，
> 结果还是把旧对象链进去 —— 现象和没改一模一样。

---

## 八、还没做的（不吹）

| 项 | 状态 | 说明 |
|---|---|---|
| 上电跑通 | ⏳ 待阿辰烧录 | 本文所有"期望输出"都还没在真机上验证过 |
| 栈水位实测值回填 | ⏳ | 现在表里是**估算**，跑起来后把 `g_wm_*` 的实测值填进 `Docs/05` |
| CAN 收发实测 | ⏳ | 缺收发器，`comm_task` 现在只会阻塞等帧 |
| 串口硬件确认 | ⏳ | C8T6 蓝板无板载 USB-TTL，日志实际走的是"发进空气" |

> 写清楚"没做"的部分，比假装都做完了有用：
> 评审顺着这份表问下来，答得上来的才是真做过。
