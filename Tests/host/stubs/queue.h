/**
 * @file  queue.h （测试用桩）
 */
#ifndef QUEUE_H_TEST_STUB
#define QUEUE_H_TEST_STUB

#include "FreeRTOS.h"

QueueHandle_t xQueueCreate(UBaseType_t len, UBaseType_t item_size);
BaseType_t    xQueueSend   (QueueHandle_t q, const void *item, TickType_t wait);
BaseType_t    xQueueSendFromISR(QueueHandle_t q, const void *item, BaseType_t *woken);
BaseType_t    xQueueReceive(QueueHandle_t q, void *item, TickType_t wait);
UBaseType_t   uxQueueMessagesWaiting(QueueHandle_t q);

#endif
