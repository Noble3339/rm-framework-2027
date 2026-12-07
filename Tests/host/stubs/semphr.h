/**
 * @file  semphr.h （测试用桩）
 */
#ifndef SEMPHR_H_TEST_STUB
#define SEMPHR_H_TEST_STUB

#include "FreeRTOS.h"

SemaphoreHandle_t xSemaphoreCreateMutex(void);
SemaphoreHandle_t xSemaphoreCreateBinary(void);
BaseType_t        xSemaphoreTake(SemaphoreHandle_t s, TickType_t wait);
BaseType_t        xSemaphoreGive(SemaphoreHandle_t s);
BaseType_t        xSemaphoreGiveFromISR(SemaphoreHandle_t s, BaseType_t *woken);

#endif
