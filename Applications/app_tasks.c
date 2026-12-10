/**
 * @file    app_tasks.c
 * @brief   FreeRTOS 任务实现，对应 Docs/05-task-design.md 的任务表。
 *
 * 任务表（优先级数字越大越高）：
 *   comm_task       4   事件驱动（队列阻塞）   512 字   队列：CAN 帧
 *   control_task    3   2 ms                  256 字   共享体 + 互斥量
 *   sensor_task     2   5 ms                  512 字   队列：姿态数据
 *   led_task        1   10 ms                 128 字   无（只推进指示灯状态机）
 *   heartbeat_task  0   100 ms                128 字   无（栈水位 + 时基对照）
 *
 * 与草案（Docs/05）的两处差异，已记录在文档里：
 *   1. 草案里本来还有一个 debug_task + 日志队列；
 *      实现时发现日志已经走 **DMA 非阻塞**，再加一级队列只会增加延迟，
 *      所以改成 **互斥量保护直接打印** —— 少一个任务、少一份栈、延迟更低。
 *   2. 实现时**新增了 led_task**：灯必须由任务驱动（mod_led_tick 是"传入多少毫秒
 *      就前进多少毫秒"的状态机），塞进 control_task 会让控制周期被 LED 逻辑污染，
 *      塞进 heartbeat_task（100ms）又会让 1Hz 心跳抖成 100ms 的整数倍误差。
 *
 * 现在的定位：可编译、结构完整的骨架（已在 C8T6 上跑通，见 Docs/06 记录 11）。
 * 真正的控制算法（电机 PI、姿态解算）在 W7 接进来，位置已用 TODO 标出。
 */
#include <stdarg.h>

#include "app_tasks.h"

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"

#include "bsp_tick.h"
#include "bsp_uart.h"
#include "bsp_can.h"
#include "bsp_log.h"
#include "bsp_port.h"
#include "mod_led.h"

#define LOG_TAG "TASK"

/* ---- 任务优先级（数字越大越高） ---- */
#define PRIO_COMM      4u
#define PRIO_CONTROL   3u
#define PRIO_SENSOR    2u
#define PRIO_LED       1u
#define PRIO_HEARTBEAT 0u

/* ---- 栈大小（字） ---- */
#define STACK_COMM      512u
#define STACK_CONTROL   256u
#define STACK_SENSOR    512u
#define STACK_LED       128u
#define STACK_HEARTBEAT 128u

/* ---- 周期（ms） ---- */
#define PERIOD_CONTROL   2u
#define PERIOD_SENSOR    5u
#define PERIOD_LED      10u
#define PERIOD_HEARTBEAT 100u

/* ---- 队列长度 ---- */
#define CAN_QUEUE_LEN    8u
#define IMU_QUEUE_LEN    4u

/* 电机反馈（由 comm_task 写、control_task 读，必须互斥） */
typedef struct {
    int32_t  angle_raw;     /* 机械角 0~8191（RM 电机编码器） */
    int32_t  speed_rpm;
    uint32_t stamp_ms;
} motor_fb_t;

/* 姿态数据（sensor_task 写、control_task 读） */
typedef struct {
    float    yaw_deg;
    float    pitch_deg;
    uint32_t stamp_ms;
} imu_data_t;

static QueueHandle_t     s_can_q;        /* CAN 帧 */
static QueueHandle_t     s_imu_q;        /* 姿态 */
static SemaphoreHandle_t s_fb_mutex;     /* 保护 s_motor_fb */
static SemaphoreHandle_t s_log_mutex;    /* 保护 bsp_log（内部静态缓冲，不可重入） */

static TaskHandle_t      s_h_comm;
static TaskHandle_t      s_h_ctrl;
static TaskHandle_t      s_h_sensor;
static TaskHandle_t      s_h_led;
static TaskHandle_t      s_h_beat;

/*
 * 运行期快照 —— 这几个变量的唯一目的是**取证**：
 *   把栈水位 / 剩余堆 / 两路时基的差值放在**全局变量**里，
 *   这样 Keil 调试时直接加进 Watch 窗口就能看到实时数值，不依赖串口。
 *
 * 为什么不用只看串口：C8T6 蓝板没有板载 USB-TTL，买模块要等快递。
 * 调试器是现成的，那就把证据做进调试器能看见的地方。
 */
volatile uint32_t g_wm_comm;        /* comm_task   历史最小剩余栈（字） */
volatile uint32_t g_wm_ctrl;        /* control_task 同上 */
volatile uint32_t g_wm_sensor;
volatile uint32_t g_wm_led;
volatile uint32_t g_wm_beat;
volatile uint32_t g_heap_free;      /* 剩余堆（字节），用来证明 10KB 够不够 */
volatile uint32_t g_tick_skew_ms;   /* bsp_tick_ms() - xTaskGetTickCount()，应稳定 */

static motor_fb_t s_motor_fb;

/* ------------------------------------------------------------------ */
/* 带锁的日志：多任务上下文里打日志必须走这里                            */
/* ------------------------------------------------------------------ */
static void log_locked(const char *fmt, ...)
{
    va_list ap;

    if (s_log_mutex) {
        (void)xSemaphoreTake(s_log_mutex, portMAX_DELAY);
    }

    /* 必须用 v 版本转发：C 语言里 ... 不能原样往上传，
     * 早先这里直接打了一句 "task log"，把调用方的内容丢掉了 —— 是复查时发现的。 */
    va_start(ap, fmt);
    bsp_log_voutput(LOG_LVL_INFO, LOG_TAG, fmt, ap);
    va_end(ap);

    if (s_log_mutex) {
        (void)xSemaphoreGive(s_log_mutex);
    }
}

/* ------------------------------------------------------------------ */
/* CAN 中断 → 队列（由 Driver 的回调调用）                              */
/* ------------------------------------------------------------------ */
static void on_can_frame(uint8_t bus, const bsp_can_msg_t *msg)
{
    BaseType_t woken = pdFALSE;

    (void)bus;
    if (s_can_q == 0) { return; }

    /* ISR 里只能用 FromISR 版本，否则会破坏调度器内部状态 */
    (void)xQueueSendFromISR(s_can_q, msg, &woken);
}

/* ------------------------------------------------------------------ */
/* comm_task：最高优先级，只做"取帧 → 解析 → 更新共享数据"               */
/* ------------------------------------------------------------------ */
static void comm_task(void *arg)
{
    bsp_can_msg_t msg;

    (void)arg;
    log_info("comm_task started");

    for (;;) {
        /* 没帧时阻塞在这里，不烧 CPU —— 这就是用队列而不是全局变量的理由 */
        if (xQueueReceive(s_can_q, &msg, portMAX_DELAY) == pdTRUE) {
            switch (msg.id) {
            case 0x201:     /* 电机 1 反馈（示例 ID，按实际电调协议改） */
                if (s_fb_mutex) { (void)xSemaphoreTake(s_fb_mutex, portMAX_DELAY); }
                s_motor_fb.angle_raw = ((int32_t)msg.data[0] << 8) | (int32_t)msg.data[1];
                s_motor_fb.speed_rpm = (int32_t)((int16_t)(((uint16_t)msg.data[2] << 8) | msg.data[3]));
                s_motor_fb.stamp_ms  = bsp_tick_ms();
                if (s_fb_mutex) { (void)xSemaphoreGive(s_fb_mutex); }
                break;
            default:
                /* TODO(W7)：按实际电机协议表补全拆包 */
                break;
            }
        }
    }
}

/* ------------------------------------------------------------------ */
/* control_task：2ms 定周期，控制环的落脚点                             */
/* ------------------------------------------------------------------ */
static void control_task(void *arg)
{
    TickType_t last_wake = xTaskGetTickCount();
    uint32_t   tick_cnt = 0u;
    motor_fb_t fb;

    (void)arg;
    log_info("control_task started");

    for (;;) {
        /* vTaskDelayUntil 保证**长期平均周期精确**，不受本次执行时间影响 */
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(PERIOD_CONTROL));

        if (s_fb_mutex) { (void)xSemaphoreTake(s_fb_mutex, portMAX_DELAY); }
        fb = s_motor_fb;
        if (s_fb_mutex) { (void)xSemaphoreGive(s_fb_mutex); }

        /* TODO(W7)：用 fb.angle_raw / fb.speed_rpm 做 PI + PWM 输出 */
        (void)fb;

        tick_cnt++;
        if ((tick_cnt % 500u) == 0u) {   /* 500 × 2ms = 1s */
            log_locked("control alive");
        }
    }
}

/* ------------------------------------------------------------------ */
/* sensor_task：5ms 定周期，IMU 采样 + 姿态解算                        */
/* ------------------------------------------------------------------ */
static void sensor_task(void *arg)
{
    TickType_t last_wake = xTaskGetTickCount();
    imu_data_t d;

    (void)arg;
    log_info("sensor_task started");

    for (;;) {
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(PERIOD_SENSOR));

        /* TODO(W7)：bsp_i2c_read_reg_dma 读 MPU6050 → 互补滤波 → 填 d */
        d.yaw_deg   = 0.0f;
        d.pitch_deg = 0.0f;
        d.stamp_ms  = bsp_tick_ms();

        /* 采样比控制慢，队列满了就丢最新一帧也无所谓（控制用不到太旧的姿态） */
        (void)xQueueSend(s_imu_q, &d, 0u);
    }
}

/* ------------------------------------------------------------------ */
/* led_task：10ms，只做一件事——推进指示灯状态机                        */
/* ------------------------------------------------------------------ */
static void led_task(void *arg)
{
    TickType_t last_wake = xTaskGetTickCount();

    (void)arg;

    for (;;) {
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(PERIOD_LED));

        /*
         * 传**标称周期**而不是"两拍之间的实测差值"：
         * mod_led_tick 是累加式状态机，只要每拍都给它 10ms，
         * 即使某一拍被高优先级任务推迟，长期也不会累积误差。
         * 传实测差值反而会把延时抖动也累加进去 —— 越算越歪。
         */
        mod_led_tick(PERIOD_LED);
    }
}

/* ------------------------------------------------------------------ */
/* heartbeat_task：最低优先级，1 秒一次"我还活着 + 各项指标"             */
/* ------------------------------------------------------------------ */
static void heartbeat_task(void *arg)
{
    TickType_t last_wake = xTaskGetTickCount();
    uint32_t   beat = 0u;

    (void)arg;
    log_info("heartbeat started");

    for (;;) {
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(PERIOD_HEARTBEAT));
        beat++;

        /* 每 10 拍 = 1 秒：刷新给调试器看的快照，并打一行汇总 */
        if ((beat % 10u) == 0u) {
            g_wm_comm   = (uint32_t)uxTaskGetStackHighWaterMark(s_h_comm);
            g_wm_ctrl   = (uint32_t)uxTaskGetStackHighWaterMark(s_h_ctrl);
            g_wm_sensor = (uint32_t)uxTaskGetStackHighWaterMark(s_h_sensor);
            g_wm_led    = (uint32_t)uxTaskGetStackHighWaterMark(s_h_led);
            g_wm_beat   = (uint32_t)uxTaskGetStackHighWaterMark(s_h_beat);
            g_heap_free = (uint32_t)xPortGetFreeHeapSize();

            /*
             * 两路时基对照（Docs/11 §五-3 的判据）：
             *   bsp_tick 走 TIM4（1ms），FreeRTOS tick 走 SysTick（1ms）。
             *   两个中断不同源，差几毫秒恒属正常；
             *   **但差值不该持续变大** —— 持续变大说明有一路预分频算错了。
             */
            g_tick_skew_ms = bsp_tick_ms() - (uint32_t)xTaskGetTickCount();

            log_info("alive %lus | stack_free comm=%lu ctrl=%lu sensor=%lu led=%lu beat=%lu | heap=%lu | skew=%lums",
                     (unsigned long)(beat / 10u),
                     (unsigned long)g_wm_comm, (unsigned long)g_wm_ctrl,
                     (unsigned long)g_wm_sensor, (unsigned long)g_wm_led,
                     (unsigned long)g_wm_beat,
                     (unsigned long)g_heap_free,
                     (unsigned long)g_tick_skew_ms);
        }
    }
}

/* ------------------------------------------------------------------ */
/* 创建资源与任务                                                     */
/* ------------------------------------------------------------------ */
bsp_err_e app_tasks_start(void)
{
    s_can_q     = xQueueCreate(CAN_QUEUE_LEN, sizeof(bsp_can_msg_t));
    s_imu_q     = xQueueCreate(IMU_QUEUE_LEN, sizeof(imu_data_t));
    s_fb_mutex  = xSemaphoreCreateMutex();
    s_log_mutex = xSemaphoreCreateMutex();

    if (s_can_q == 0 || s_imu_q == 0 || s_fb_mutex == 0 || s_log_mutex == 0) {
        log_err("rtos object create failed");
        return BSP_ERR_NOMEM;
    }

    /* CAN 帧到达 → 入队。
     * 注意：main() 目前还没初始化 CAN（没接收发器），所以这里**很可能**返回错误。
     * 不吞掉它 —— 打印出来，避免以后"接了 CAN 却收不到帧"时无从下手。 */
    if (bsp_can_register_rx_cb((uint8_t)BSP_CAN_1, on_can_frame) != BSP_OK) {
        log_warn("can rx cb not registered (can not inited yet)");
    }

    /*
     * 建任务。注意第二个参数是**栈深度（字）**，不是字节：
     * STACK_SENSOR = 512 → 512 × 4 = 2048 字节，不是 512 字节。
     * 这一点最容易记错，记错的表现是"任务起来几秒后莫名 HardFault"。
     */
    if (xTaskCreate(comm_task,      "comm",   STACK_COMM,
                    0, PRIO_COMM,      &s_h_comm)   != pdPASS) { return BSP_ERR_NOMEM; }
    if (xTaskCreate(control_task,   "ctrl",   STACK_CONTROL,
                    0, PRIO_CONTROL,   &s_h_ctrl)   != pdPASS) { return BSP_ERR_NOMEM; }
    if (xTaskCreate(sensor_task,    "sensor", STACK_SENSOR,
                    0, PRIO_SENSOR,    &s_h_sensor) != pdPASS) { return BSP_ERR_NOMEM; }
    if (xTaskCreate(led_task,       "led",    STACK_LED,
                    0, PRIO_LED,       &s_h_led)    != pdPASS) { return BSP_ERR_NOMEM; }
    if (xTaskCreate(heartbeat_task, "beat",   STACK_HEARTBEAT,
                    0, PRIO_HEARTBEAT, &s_h_beat)   != pdPASS) { return BSP_ERR_NOMEM; }

    /* 把"还剩多少堆"打出来：这是 10KB 这个数字是否合理的直接证据 */
    log_info("tasks created, heap free=%lu B", (unsigned long)xPortGetFreeHeapSize());

    vTaskStartScheduler();      /* 正常情况下不返回 */

    log_err("scheduler returned (out of heap?)");
    return BSP_ERR_NOMEM;
}

/* ================================================================== */
/* 内核钩子：内核"出事"时唯一能说话的地方                              */
/* ================================================================== */
/*
 * 为什么必须实现这两个：
 *   FreeRTOSConfig.h 里 configCHECK_FOR_STACK_OVERFLOW = 2、
 *   configUSE_MALLOC_FAILED_HOOK = 1。这两个开关一开，内核就会去调
 *   下面两个函数 —— **如果我们不提供，链接阶段直接报 undefined symbol**。
 *
 * 为什么不能只写空函数：
 *   空函数等于"出事了但我装作没看见"，这正是考核要求 4 明令禁止的静默失败。
 *   这里必须留下可辨认的痕迹：串口最后一行 + 灯停住。
 */

void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName)
{
    (void)xTask;

    /*
     * 栈已经溢出了，此时再调 log_info 有风险（它自己也要用栈）。
     * 但 bsp_log 内部用的是**静态缓冲**，不占调用者栈的大头，
     * 留一行遗言的收益远大于风险 —— 没有这行，你只知道"死了"。
     */
    log_err("stack overflow: task=%s", (pcTaskName != 0) ? pcTaskName : "?");

    taskDISABLE_INTERRUPTS();
    for (;;) {
        /* 停在这里：灯会定格，配合串口最后一行定位是哪个任务 */
    }
}

void vApplicationMallocFailedHook(void)
{
    /*
     * 走到这里说明 configTOTAL_HEAP_SIZE 不够。
     * 每个任务的栈都从这 10KB 里分，所以**先看谁把栈开大了**，
     * 再考虑加堆 —— 直接加堆会掩盖"栈开得没道理"这个真问题。
     */
    log_err("malloc failed: heap exhausted");

    taskDISABLE_INTERRUPTS();
    for (;;) {
    }
}
