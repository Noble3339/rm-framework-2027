/**
 * @file    FreeRTOSConfig.h
 * @brief   FreeRTOS 配置 —— 针对 **STM32F103（Cortex-M3）+ Keil/ARMCC** 调过的一份。
 *
 * 这份配置是为本项目的四个任务量身写的，每一项后面都写了"为什么是这个值"。
 * 相关设计见 `Docs/05-task-design.md`，集成步骤见 `Docs/11-freertos-integration.md`。
 *
 * ⚠️ 重要提醒（接线顺序错了会 HardFault）：
 *    FreeRTOS 会**接管 SysTick**（xPortSysTickHandler → SysTick_Handler）。
 *    而 HAL 的 HAL_Delay / HAL_GetTick 也依赖 SysTick。
 *    两者抢同一个中断 → 必须把 **HAL 的时基换到 TIM3**（见 stm32f1xx_hal_timebase_tim.c）。
 */
#ifndef FREERTOS_CONFIG_H
#define FREERTOS_CONFIG_H

/*
 * configCPU_CLOCK_HZ 用 SystemCoreClock —— 它由 CMSIS 的 system_stm32f1xx.c 维护，
 * 在 HAL_RCC_ClockConfig() 之后会自动变成 72MHz（或 HSI 兜底的 64MHz）。
 *
 * 为什么不能写死 72000000：
 *   本工程的 SystemClock_Config() 有 HSI 兜底分支（晶振不起振时降到 64MHz）。
 *   写死 72MHz 的话，兜底时 SysTick 重装值偏大 12.5% → 所有节拍慢 12.5%，
 *   而 bsp_tick（TIM4）是按实际时钟现算的 —— 两路时基会持续拉开差距。
 *
 * tasks.c 等内核文件不包含 CMSIS 头，所以这里必须显式extern一次。
 */
extern uint32_t SystemCoreClock;

/* ---------------- 调度器基本行为 ---------------- */

#define configUSE_PREEMPTION                    1   /* 抢占式：控制环不能被别的任务拖住 */
#define configUSE_TIME_SLICING                  1   /* 同优先级轮转（本工程没有同优先级任务，开着无害） */
#define configUSE_PORT_OPTIMISED_TASK_SELECTION 1   /* CM3 有 CLZ 指令，选任务更快 */
#define configUSE_TICKLESS_IDLE                 0   /* 低功耗空闲：本项目不需要，且会增加调试难度 */
#define configCPU_CLOCK_HZ                      (SystemCoreClock)  /* 72MHz（HSI 兜底时是 64MHz，自动跟随） */
#define configTICK_RATE_HZ                      1000u   /* 1ms 一拍，和 bsp_tick 同粒度，便于对照 */
#define configMAX_PRIORITIES                    7       /* 见 Docs/05：0/2/3/4 四档够用，留余量 */
#define configMINIMAL_STACK_SIZE                128u    /* 空闲任务 128 字 = 512 字节 */
#define configMAX_TASK_NAME_LEN                 8
#define configUSE_16_BIT_TICKS                  0       /* 32 位 tick，49 天不溢出 */
#define configIDLE_SHOULD_YIELD                 1

/* ---------------- 同步原语 ---------------- */

#define configUSE_MUTEXES                       1   /* 日志互斥量要用 */
#define configUSE_RECURSIVE_MUTEXES             0
#define configUSE_COUNTING_SEMAPHORES           1
#define configUSE_QUEUE_SETS                    0
#define configQUEUE_REGISTRY_SIZE               8   /* 调试时能在 Keil 里看到队列名 */

/* ---------------- 内存 ---------------- */

#define configSUPPORT_STATIC_ALLOCATION         0
#define configSUPPORT_DYNAMIC_ALLOCATION        1
/*
 * 10KB —— 这个数字是算出来的，不是拍的（明细见 Docs/11 §四）：
 *   5 个任务栈 1152 字 = 4608 B + 5 个 TCB ≈ 460 B
 *   idle 512 B + TCB / timer 512 B + TCB（configUSE_TIMERS = 1）
 *   2 个队列 ≈ 336 B / 2 个互斥量 ≈ 160 B / heap_4 块头 ≈ 100 B
 *   合计 ≈ 6.7KB，留 1.5 倍余量 → 10KB
 *
 * C8T6 只有 20KB：静态区 ≈ 2KB + 本堆 10KB = 12KB，余 8KB 给栈与临时量，够。
 * ZET6（64KB）可放到 24KB，本值不影响移植。
 */
#define configTOTAL_HEAP_SIZE                   (10u * 1024u)

/* ---------------- 钩子（出问题时能告诉你原因） ---------------- */

#define configUSE_IDLE_HOOK                     0
#define configUSE_TICK_HOOK                     0
#define configCHECK_FOR_STACK_OVERFLOW          2   /* 方法 2：查栈尾魔数，能抓绝大多数溢出 */
#define configUSE_MALLOC_FAILED_HOOK            1   /* 堆不够时进钩子，而不是随机 HardFault */

/* ---------------- 运行时统计 ---------------- */

#define configGENERATE_RUN_TIME_STATS           0   /* 需要额外定时器，先不开 */
#define configUSE_TRACE_FACILITY                1
#define configUSE_STATS_FORMATTING_FUNCTIONS    1

/* ---------------- 软件定时器 ---------------- */

#define configUSE_TIMERS                        1
#define configTIMER_TASK_PRIORITY               2       /* 与通信任务同级，低于控制任务 */
#define configTIMER_QUEUE_LENGTH                10
#define configTIMER_TASK_STACK_DEPTH            128u

/* ---------------- 协程（不用） ---------------- */

#define configUSE_CO_ROUTINES                   0

/* ---------------- 中断优先级（F1 是 4 位优先级） ---------------- */

#define configPRIO_BITS                         4
/* 内核中断（SysTick/PendSV）用最低优先级 15 */
#define configKERNEL_INTERRUPT_PRIORITY         (15u << (8u - configPRIO_BITS))
/*
 * 允许调用 FreeRTOS API 的最高中断优先级 = 5
 * 数值越小优先级越高；**优先级高于 5 的中断里绝对不能调 FreeRTOS API**。
 * 我们的 TIM4（时基）优先级设为 2 → 高于 5，所以它里面只能 bsp_tick_inc()，
 * 不能 xQueueSendFromISR —— 发队列的入口在 CAN/UART 回调（优先级设为 6）。
 */
#define configMAX_SYSCALL_INTERRUPT_PRIORITY    (5u << (8u - configPRIO_BITS))
#define configLIBRARY_LOWEST_INTERRUPT_PRIORITY 15
#define configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY 5

/* ---------------- 断言 ---------------- */

#define configASSERT(x) \
    if ((x) == 0) { taskDISABLE_INTERRUPTS(); for (;;) { } }

/* ---------------- 可选 API（用不到就不编进去，省 Flash） ---------------- */

#define INCLUDE_vTaskPrioritySet                1
#define INCLUDE_uxTaskPriorityGet               1
#define INCLUDE_vTaskDelete                     1
#define INCLUDE_vTaskSuspend                    1
#define INCLUDE_vTaskDelayUntil                 1   /* 周期任务必用：避免累积漂移 */
#define INCLUDE_vTaskDelay                      1
#define INCLUDE_xTaskGetSchedulerState          1
#define INCLUDE_xTaskGetCurrentTaskHandle       1
#define INCLUDE_uxTaskGetStackHighWaterMark     1   /* **实测栈水位就靠它** */
#define INCLUDE_eTaskGetState                   1

/* ---------------- 中断向量重定向（Keil startup 里的名字） ---------------- */

#define vPortSVCHandler                         SVC_Handler
#define xPortPendSVHandler                      PendSV_Handler
#define xPortSysTickHandler                     SysTick_Handler

#endif /* FREERTOS_CONFIG_H */
