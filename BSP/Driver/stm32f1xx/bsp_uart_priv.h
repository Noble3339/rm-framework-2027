/**
 * @file    bsp_uart_priv.h
 * @brief   驱动内部接口：只给 bsp_hal_callback.c 用，**不属于公共 API**。
 *
 * 为什么单独一个头文件：
 *   公共头 bsp_uart.h 是给上层（Modules / Applications）看的，
 *   里面不应出现 HAL 类型（UART_HandleTypeDef）。所以内部入口另开一个头。
 */
#ifndef BSP_UART_PRIV_H
#define BSP_UART_PRIV_H

#include "main.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 接收完成（HAL_UART_RxCpltCallback 分发进来） */
void bsp_uart_on_rx_complete(UART_HandleTypeDef *huart);

/** 发送完成（IT / DMA 都走这里） */
void bsp_uart_on_tx_complete(UART_HandleTypeDef *huart);

/** 串口错误（HAL_UART_ErrorCallback 分发进来） */
void bsp_uart_on_error(UART_HandleTypeDef *huart);

#ifdef __cplusplus
}
#endif

#endif /* BSP_UART_PRIV_H */
