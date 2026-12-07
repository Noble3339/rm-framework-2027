/**
 * @file    bsp_port_f103ze.c
 * @brief   STM32F103ZET6（蓝色核心板，LQFP144）的型号适配表。
 *
 * 编译开关：工程里加入本文件 且 **不要** 加 bsp_port_f103c8.c
 *
 * 板上实测结论（见 Docs/ai-sessions/2026-12-07-01）：
 *   - 调试串口 = `ISP烧录` 那个 Type-C → CH340G → USART1 = PA9(TX)/PA10(RX)
 *   - LED0 = PB5，LED1 = PE5
 *   - TIM6 存在（大容量型号才有基本定时器）
 */
#include "bsp_port.h"
#include "bsp_gpio.h"

/* CubeMX 生成的句柄（在 tim.c / usart.c 里定义） */
extern TIM_HandleTypeDef  htim6;
extern UART_HandleTypeDef huart1;
extern I2C_HandleTypeDef  hi2c1;
extern CAN_HandleTypeDef  hcan1;

const bsp_port_t g_bsp_port = {
    .tick_htim = &htim6,
    .tick_irqn = TIM6_IRQn,      /* ZET6：TIM6 有独立中断向量 */

    .log_huart = &huart1,
    .i2c1_hi2c = &hi2c1,
    .can1_hcan = &hcan1,

    .led_port  = GPIOB,
    .led_pin   = GPIO_PIN_5,     /* LED0 */

    .board_name = "F103ZE"
};

/*
 * 逻辑引脚 → 物理引脚（据核心板原理图）
 *   LED0 = PB5（低电平点亮）
 *   LED1 = PE5（低电平点亮）
 *   KEY0 = PE4 / KEY1 = PE3（按下接地）
 */
const bsp_pin_map_t g_bsp_pin_map[BSP_PIN_MAX] = {
    [BSP_PIN_LED0] = { GPIOB, GPIO_PIN_5,  1u },
    [BSP_PIN_LED1] = { GPIOE, GPIO_PIN_5,  1u },
    [BSP_PIN_KEY0] = { GPIOE, GPIO_PIN_4,  1u },
    [BSP_PIN_KEY1] = { GPIOE, GPIO_PIN_3,  1u }
};