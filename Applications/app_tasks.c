/**
 * @file    app_tasks.c
 * @brief   FreeRTOS 任务实现，对应 Docs/05-task-design.md 的任务表。
 *
 * 任务表（优先级数字越大越高）：
 *   comm_task       4   事件驱动（队列阻塞）   512 字   队列：CAN 帧
 *   control_task    3   2 ms                  256 字   共享体 + 互斥量
 *   sensor_task     2   5 ms                  512 字   队列：姿态数据
 *   heartbeat_task  0   100 ms                128 字   无
 *
 * 与草案（Docs/05）的一处差异，已记录在文档里：
 *   草案里本来还有一个 debug_task + 日志队列；
 *   实现时发现日志已经走 **DMA 非阻塞**，再加一级队列只会增加延迟，
 *   所以改成 **互斥量保护直接打印** —— 少一个任务、少一份栈、延迟更低。
 *
 * 现在的定位：可编译、结构完整的骨架。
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

#define LOG_TAG "TASK"

/* ---- 任务优先级（数字越大越高） ---- */
#define PRIO_COMM      4u
#define PRIO_CONTROL   3u
#define PRIO_SENSOR    2u
#define PRIO_HEARTBEAT 0u

/* ---- 栈大小（字） ---- */
#define STACK_COMM      512u
#define STACK_CONTROL   256u
#define STACK_SENSOR    512u
#define STACK_HEARTBEAT 128u

/* ---- 周期（ms） ---- */
#define PERIOD_CONTROL   2u
#define PERIOD_SENSOR    5u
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
/* heartbeat_task：最低优先级，证明系统没死                              */
/* ------------------------------------------------------------------ */
static void heartbeat_task(void *arg)
{
    TickType_t last_wake = xTaskGetTickCount();
    uint32_t   beat = 0u;

    (void)arg;

    for (;;) {
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(PERIOD_HEARTBEAT));
        beat++;
        if ((beat % 10u) == 0u) {   /* 10 × 100ms = 1s */
            log_info("alive %lu s", (unsigned long)(beat / 10u));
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

    /* CAN 帧到达 → 入队 */
    (void)bsp_can_register_rx_cb((uint8_t)BSP_CAN_1, on_can_frame);

    if (xTaskCreate(comm_task,      "comm", STACK_COMM,      0, PRIO_COMM,      0) != pdPASS) { return BSP_ERR_NOMEM; }
    if (xTaskCreate(control_task,   "ctrl", STACK_CONTROL,   0, PRIO_CONTROL,   0) != pdPASS) { return BSP_ERR_NOMEM; }
    if (xTaskCreate(sensor_task,    "sensor", STACK_SENSOR,  0, PRIO_SENSOR,    0) != pdPASS) { return BSP_ERR_NOMEM; }
    if (xTaskCreate(heartbeat_task, "beat", STACK_HEARTBEAT, 0, PRIO_HEARTBEAT, 0) != pdPASS) { return BSP_ERR_NOMEM; }

    log_info("tasks created, starting scheduler");

    vTaskStartScheduler();      /* 正常情况下不返回 */

    log_err("scheduler returned (out of heap?)");
    return BSP_ERR_NOMEM;
}
