/**
 * @file    bsp_can_priv.h
 * @brief   CAN 驱动内部接口，只给 bsp_hal_callback.c 用。
 */
#ifndef BSP_CAN_PRIV_H
#define BSP_CAN_PRIV_H

#include "main.h"

#ifdef __cplusplus
extern "C" {
#endif

/** FIFO0 有待处理帧（HAL_CAN_RxFifo0MsgPendingCallback 分发进来） */
void bsp_can_on_rx_pending(CAN_HandleTypeDef *hcan);

#ifdef __cplusplus
}
#endif

#endif /* BSP_CAN_PRIV_H */
