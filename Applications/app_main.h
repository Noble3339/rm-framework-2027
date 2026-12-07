/**
 * @file    app_main.h
 * @brief   业务入口：初始化序列 + 主循环步进。
 *
 * 用法（放进 CubeMX 生成的 main.c）：
 *
 *   int main(void)
 *   {
 *       HAL_Init();
 *       SystemClock_Config();
 *       MX_GPIO_Init();
 *       MX_USART1_UART_Init();
 *       MX_TIM6_Init();          // 或 C8T6 的 MX_TIM4_Init()
 *       MX_I2C1_Init();
 *
 *       // USER CODE BEGIN 2
 *       if (app_init() != BSP_OK) { Error_Handler(); }
 *       // USER CODE END 2
 *
 *       while (1)
 *       {
 *           // USER CODE BEGIN 3
 *           app_loop();
 *           // USER CODE END 3
 *       }
 *   }
 */
#ifndef APP_MAIN_H
#define APP_MAIN_H

#include "bsp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief 应用初始化。顺序：串口 → 日志 → 时基 → I2C → 接收。 */
bsp_err_e app_init(void);

/** @brief 主循环里反复调用（非阻塞）。 */
void app_loop(void);

#ifdef __cplusplus
}
#endif

#endif /* APP_MAIN_H */
