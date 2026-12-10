/**
 * @file    bsp_log_uart.h
 * @brief   把日志接到串口上（Driver 层做的绑定动作）。
 *
 * 为什么放在 Driver 而不是 Interface：
 *   绑定时要知道"用哪个串口"，这是硬件信息。
 *   Interface 层的 bsp_log.h 只认 sink 函数指针，不知道串口存在。
 */
#ifndef BSP_LOG_UART_H
#define BSP_LOG_UART_H

#include <stdint.h>
#include "bsp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 把日志输出接到调试串口（优先 DMA，忙时回退阻塞）。
 * @note  必须先 bsp_uart_init() 成功，否则日志会静默丢弃。
 */
bsp_err_e bsp_log_bind_uart(void);

/**
 * @brief 因串口不可用而丢弃的日志条数。
 * @note  正常运行应为 0；非 0 说明串口没初始化或长期发不出去，
 *        排查时**这比"日志怎么少了"好查得多**。
 */
uint32_t bsp_log_drop_count(void);

#ifdef __cplusplus
}
#endif

#endif /* BSP_LOG_UART_H */
