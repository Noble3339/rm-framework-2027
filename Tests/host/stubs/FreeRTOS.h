/**
 * @file  FreeRTOS.h （测试用桩）
 * @brief 给 PC 上的"语法体检"提供最小可编译的 FreeRTOS 类型与函数声明。
 *
 * ⚠️ 只验证语法与类型，**不验证 RTOS 真实行为**。
 *    任务调度、优先级、栈溢出这些只能真机（或 QEMU）验。
 */
#ifndef FREERTOS_H_TEST_STUB
#define FREERTOS_H_TEST_STUB

#include <stddef.h>
#include <stdint.h>

typedef long          BaseType_t;
typedef unsigned long UBaseType_t;
typedef uint32_t      TickType_t;

typedef void *TaskHandle_t;
typedef void *QueueHandle_t;
typedef void *SemaphoreHandle_t;

#define pdTRUE   ((BaseType_t)1)
#define pdFALSE  ((BaseType_t)0)
#define pdPASS   ((BaseType_t)1)
#define pdFAIL   ((BaseType_t)0)

#define configTICK_RATE_HZ 1000u

/* 等待时间 */
#define portMAX_DELAY       0xFFFFFFFFu

/* 毫秒 → tick（假设 1kHz tick，与真实工程一致） */
#define pdMS_TO_TICKS(ms)   ((TickType_t)(ms))

#endif /* FREERTOS_H_TEST_STUB */
/* added 2026-12-10: used by app_tasks.c telemetry (real kernel provides these) */
uint32_t xPortGetFreeHeapSize(void);
#define taskDISABLE_INTERRUPTS() ((void)0)
