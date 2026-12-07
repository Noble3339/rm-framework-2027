/**
 * @file  task.h （测试用桩）
 */
#ifndef TASK_H_TEST_STUB
#define TASK_H_TEST_STUB

#include "FreeRTOS.h"

BaseType_t xTaskCreate(void (*fn)(void *), const char *name,
                       uint16_t stack_words, void *arg,
                       UBaseType_t prio, TaskHandle_t *handle);
void       vTaskDelayUntil(TickType_t *prev, TickType_t period);
void       vTaskDelay(TickType_t ticks);
void       vTaskStartScheduler(void);
TickType_t xTaskGetTickCount(void);
UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t handle);

#endif
