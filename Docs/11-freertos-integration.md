# 11 · FreeRTOS 集成指南（C8T6 工程）

> 目标：把 `Applications/app_tasks.c` 里的四个任务**真正跑起来**。
> 这份文档解决的是"一开 FreeRTOS 就 HardFault / HAL 超时全乱"这类最常见的问题。
>
> ⚠️ **本文件的内容尚未在真机 + Keil 上编译验证**（编写时硬件不可用）。
> 已做的是：`FreeRTOSConfig.h`、`stm32f1xx_hal_timebase_tim.c`、
> `bsp_hal_callback.c` 的改动**全部用 gcc + 真实 HAL 头做过语法检查（0 error / 0 warning）**。
> 第一次 Build 若报错，按本文末尾的"常见报错对照"查。

---

## 一、最容易踩的坑：SysTick 被两个人抢

```
FreeRTOS 要 SysTick  →  做任务调度 tick
HAL      要 SysTick  →  做 HAL_Delay / HAL_GetTick / 各外设超时
```

**抢同一个中断的后果**：

| 谁赢 | 现象 |
|---|---|
| FreeRTOS 赢 | `HAL_GetTick()` 不涨 → 所有 HAL 超时立刻失效，串口发送报 `HAL_TIMEOUT` |
| HAL 赢 | 调度 tick 不准 → 任务延迟错乱、甚至卡死 |

**解法（官方推荐）**：把 HAL 的时基挪到 **TIM3**，SysTick 让给 FreeRTOS。

本仓库已经准备好两个文件：

```
Projects/freertos/FreeRTOSConfig.h                 ← 配置
Projects/freertos/stm32f1xx_hal_timebase_tim.c     ← HAL 时基换到 TIM3
```

并且 `bsp_hal_callback.c` 里加了：

```c
#if defined(BSP_HAL_TIMEBASE_TIM3)
    if (htim->Instance == TIM3) { HAL_IncTick(); return; }
#endif
```

👉 **所以工程里必须定义宏 `BSP_HAL_TIMEBASE_TIM3`**（C/C++ 选项卡 → Define）。

---

## 二、加到工程里的文件

### 1. FreeRTOS 源码（从官网 / CubeMX 的 Middlewares 里拿）

| 文件 | 位置 | 说明 |
|---|---|---|
| `tasks.c` `queue.c` `list.c` `timers.c` | `FreeRTOS/Source/` | 核心 |
| `heap_4.c` | `FreeRTOS/Source/portable/MemMang/` | 带碎片合并的堆，**别用 heap_1** |
| `port.c` | `FreeRTOS/Source/portable/RVDS/ARM_CM3/` | **Keil(ARMCC) 用 RVDS 目录**；GCC 用 `GCC/ARM_CM3` |
| `event_groups.c` | `FreeRTOS/Source/` | 本工程不用，可不加 |

### 2. 头文件路径（Include Paths 追加）

```
..\FreeRTOS\Source\include
..\FreeRTOS\Source\portable\RVDS\ARM_CM3
..\Projects\freertos            ← FreeRTOSConfig.h 所在
```

### 3. 本项目的文件

```
..\Framework\Driver\bsp_hal_callback.c    ← 已经在工程里（已支持 TIM3 时基）
..\Projects\freertos\stm32f1xx_hal_timebase_tim.c   ← 新增
..\Applications\app_tasks.c               ← 四个任务
```

> `app_tasks.c` 依赖 `FreeRTOS.h` / `task.h` / `queue.h` / `semphr.h`，
> 这些都在上面配的 include 路径里。

---

## 三、优先级怎么排（与 `Docs/05` 一致）

| 任务 | 优先级 | 周期 | 栈（字） | 说明 |
|---|---|---|---|---|
| `control_task` | **4** | 1ms | 128 | 控制环，绝不能被拖 |
| `comm_task` | 3 | 事件 | 128 | 串口命令 + CAN 收发 |
| `log_task` | 2 | 事件 | 192 | 异步日志落盘/输出 |
| `idle` | 0 | — | 128 | 内核自带 |

### 中断优先级必须低于这里的门槛

```c
#define configMAX_SYSCALL_INTERRUPT_PRIORITY  (5u << (8u - 4))
```

| 中断 | 优先级 | 能不能调 FreeRTOS API |
|---|---|---|
| TIM4（框架 1ms 时基） | 2 | **不能**（只能 `bsp_tick_inc()`） |
| UART / CAN 收发中断 | **6** | 能（`xQueueSendFromISR`） |

> **这是本工程最容易写错的一条**：`TIM4` 优先级 2 高于阈值 5，
> 如果在里面调用 `xQueueSendFromISR` → 直接 `configASSERT` 死循环。

---

## 四、RAM 预算（C8T6 只有 20KB，必须算）

| 项 | 大小 | 依据 |
|---|---|---|
| FreeRTOS 堆（`configTOTAL_HEAP_SIZE`） | **6 KB** | 放下 4 个任务栈 + 2 个队列 + 1 个互斥量还有余量 |
| 任务栈合计 | ~2.4 KB | 128+128+192+128 = 576 字 × 4B |
| 队列 + 互斥量 | ~0.3 KB | 2 个队列（16B×8）+ 互斥量 |
| HAL + 框架静态数据 | ~3 KB | 见 `.map` 的 RW/ZI |
| 全局/中间变量 | ~2 KB | — |
| **合计** | **≈ 14 KB / 20 KB** | 余量 6KB，够 |

> **不够时的表现**：`configUSE_MALLOC_FAILED_HOOK` 被调用 →
> 停在 `vApplicationMallocFailedHook()` 里。看到它就知道该调 `configTOTAL_HEAP_SIZE`。

ZET6 有 64KB，同样的配置可以放大到 16KB 堆。

---

## 五、怎么验证它真的在跑（三个层次）

### 1. 编译期：栈溢出保护

```c
#define configCHECK_FOR_STACK_OVERFLOW 2
```

需要你实现：

```c
void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName)
{
    log_err("stack overflow: %s", pcTaskName);   /* 或直接点灯 */
    for (;;) { }
}
```

### 2. 运行期：实测栈水位（**考核要求的"实测"就靠这个**）

```c
/* 放在一个低优先级任务里，每 5 秒打一次 */
static void dump_stacks(void)
{
    log_info("ctrl free=%u, comm free=%u, log free=%u",
             (unsigned)uxTaskGetStackHighWaterMark(xControlTask),
             (unsigned)uxTaskGetStackHighWaterMark(xCommTask),
             (unsigned)uxTaskGetStackHighWaterMark(xLogTask));
}
```

**判读标准**：返回值是"历史最小剩余量（字）"。

| 值 | 含义 |
|---|---|
| > 32 | 健康 |
| 8 ~ 32 | 偏紧，留意 |
| **0 ~ 8** | 危险，随时溢出 → 加大栈 |

### 3. 时间基准对照

任务里同时打 `xTaskGetTickCount()` 和 `bsp_tick_ms()`：

```
tick=1000    bsp=1003      ← 差 3ms 属正常（两个中断不同源）
tick=10000   bsp=10004     ← 差值应保持稳定，不应持续拉大
```

**若差值持续变大** → 说明有一路时基不准（通常是 TIM3/TIM4 预分频算错）。

---

## 六、常见报错对照

| 报错 / 现象 | 原因 | 改法 |
|---|---|---|
| `L6200E: Symbol SysTick_Handler multiply defined` | `stm32f1xx_it.c` 里也有一个 | 把 it.c 里的 `SysTick_Handler`、`PendSV_Handler`、`SVC_Handler` **整段删掉**（FreeRTOS 的 port.c 提供） |
| `HAL_Delay` 立刻返回 / 超时乱跳 | HAL 还在用 SysTick | 没定义 `BSP_HAL_TIMEBASE_TIM3`，或没把 timebase 文件加进工程 |
| 一启动就 HardFault | 中断优先级配置错 | 检查 `configMAX_SYSCALL_INTERRUPT_PRIORITY`，并把 UART/CAN 中断优先级改成 6 |
| `vApplicationMallocFailedHook` 触发 | 堆不够 | 加大 `configTOTAL_HEAP_SIZE`，或减任务栈 |
| 任务一个都不跑 | `vTaskStartScheduler()` 没调用 | `app_tasks_start()` 里检查返回值 |

---

## 七、最小改动清单（照着打勾）

- [ ] 拷入 FreeRTOS 源码（tasks/queue/list/timers/heap_4/port）
- [ ] 加 3 条 include 路径
- [ ] 工程 Define 加 `BSP_HAL_TIMEBASE_TIM3`
- [ ] 加入 `stm32f1xx_hal_timebase_tim.c` 和 `app_tasks.c`
- [ ] 删掉 `stm32f1xx_it.c` 里的 3 个内核中断函数
- [ ] `main()` 里把主循环换成 `app_tasks_start()`（它会启动调度器，不返回）
- [ ] 实现 `vApplicationStackOverflowHook` / `vApplicationMallocFailedHook`
- [ ] 上电看日志：四个任务的启动行 + 每秒心跳
