/**
 * @file    bsp_i2c_priv.h
 * @brief   I2C 驱动内部接口，只给 bsp_hal_callback.c 用。
 */
#ifndef BSP_I2C_PRIV_H
#define BSP_I2C_PRIV_H

#include "main.h"
#include "bsp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/** DMA 读完成（含成功/失败），内部再回调到用户 */
void bsp_i2c_on_dma_done(I2C_HandleTypeDef *hi2c, bsp_err_e result);

#ifdef __cplusplus
}
#endif

#endif /* BSP_I2C_PRIV_H */
