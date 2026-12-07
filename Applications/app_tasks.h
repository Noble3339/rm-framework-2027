/**
 * @file    app_tasks.h
 * @brief   FreeRTOS 任务层：按 Docs/05-task-design.md 的任务表创建任务与通信对象。
 *
 * 与 app_main 的分工：
 *   app_main  = 外设初始化（串口/时基/I2C/CAN），跑完就完事
 *   app_tasks = 把业务切成任务，交给调度器；调用后**不返回**（调度器接管）
 */
#ifndef APP_TASKS_H
#define APP_TASKS_H

#include "bsp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 创建队列/信号量/任务，然后启动调度器。
 * @note  本函数**不会返回**（vTaskStartScheduler 接管 CPU）。
 * @return 只有创建失败时才会返回错误码。
 */
bsp_err_e app_tasks_start(void);

#ifdef __cplusplus
}
#endif

#endif /* APP_TASKS_H */
