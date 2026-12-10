/**
 * @file    bsp_hal_callback.c
 * @brief   **HAL 弱回调的统一入口**。
 *
 * 为什么要这个文件：
 *   HAL 的回调函数（HAL_TIM_PeriodElapsedCallback 等）是全局唯一的弱函数。
 *   如果让每个驱动各自定义一份，链接时只会保留一个，其余静默失效 ——
 *   这个 bug 极难查（"我明明写了回调，怎么不执行"）。
 *
 *   所以约定：**HAL 弱回调只在这里定义一次**，内部再按句柄分发到各驱动。
 */
#include "main.h"
#include "bsp_tick.h"
#include "bsp_port.h"
#include "bsp_uart_priv.h"
#include "bsp_i2c_priv.h"
#include "bsp_can_priv.h"

/* ---------------- 定时器 ---------------- */

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if (htim == g_bsp_port.tick_htim) {
        bsp_tick_inc();
        return;
    }

#if defined(BSP_HAL_TIMEBASE_TIM3)
    /*
     * FreeRTOS 会独占 SysTick，所以 HAL 的 1ms 时基被挪到了 TIM3
     * （见 Projects/freertos/stm32f1xx_hal_timebase_tim.c）。
     * 那个文件不定义本回调（避免重复定义），改由这里转一次 HAL_IncTick()。
     *
     * 也就是说：**"HAL 的毫秒计数" 这件事也统一走这一个入口**，
     * 谁都不会漏掉。工程里定义 BSP_HAL_TIMEBASE_TIM3 才会编进来。
     */
    if (htim->Instance == TIM3) {
        HAL_IncTick();
        return;
    }
#endif

    /* TODO(W3)：PWM / 编码器 / 电机换相的回调在这里分发 */
}

/* ---------------- 串口 ---------------- */

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    bsp_uart_on_rx_complete(huart);
}

void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart)
{
    bsp_uart_on_tx_complete(huart);
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    bsp_uart_on_error(huart);
}

/* ---------------- I2C ---------------- */

void HAL_I2C_MemRxCpltCallback(I2C_HandleTypeDef *hi2c)
{
    bsp_i2c_on_dma_done(hi2c, BSP_OK);
}

void HAL_I2C_ErrorCallback(I2C_HandleTypeDef *hi2c)
{
    bsp_i2c_on_dma_done(hi2c, BSP_ERR_IO);
}

/* ---------------- CAN ---------------- */

void HAL_CAN_RxFifo0MsgPendingCallback(CAN_HandleTypeDef *hcan)
{
    bsp_can_on_rx_pending(hcan);
}
