/**
 * @file    bsp_port_f103c8.c
 * @brief   STM32F103C8T6（旧车那块，LQFP48）的型号适配表。
 *
 * 编译开关：工程里加入本文件 且 **不要** 加 bsp_port_f103ze.c
 *
 * ⚠️ 关键差异（移植时最容易翻车的一条）：
 *   **C8T6 没有 TIM6 / TIM7**（中容量型号只有 TIM1~TIM4）。
 *   所以 1ms 时基必须改用 TIM4，中断向量也随之变成 TIM4_IRQn / TIM4_IRQHandler。
 *   接口层（bsp_tick.h）完全不知道这件事 —— 这就是分层的价值。
 *
 * 其它差异：
 *   - 板载 LED 在 PC13（低电平点亮），不是 PB5
 *   - 调试串口仍为 USART1 = PA9/PA10，需外接 USB-TTL（板上无 CH340）
 */
#include "bsp_port.h"
#include "bsp_gpio.h"

extern TIM_HandleTypeDef  htim4;      /* 注意：C8T6 用 TIM4 当时基 */
extern UART_HandleTypeDef huart1;
extern I2C_HandleTypeDef  hi2c1;
extern CAN_HandleTypeDef  hcan1;

const bsp_port_t g_bsp_port = {
    .tick_htim = &htim4,
    .tick_irqn = TIM4_IRQn,

    .log_huart = &huart1,
    .i2c1_hi2c = 0,          /* 本最小工程未启用 I2C1（启用时改回 &hi2c1） */
    .can1_hcan = 0,          /* 本最小工程未启用 CAN1（启用时改回 &hcan1） */

    .led_port  = GPIOC,
    .led_pin   = GPIO_PIN_13,

    .board_name = "F103C8"
};

/*
 * C8T6 只有板载 LED（PC13，低电平点亮），没有独立按键。
 * 没映射的引脚填 NULL，bsp_gpio_init() 会打 WARN —— 这是有意为之：
 * "板子上没有" 和 "忘了填" 必须能区分。
 */
const bsp_pin_map_t g_bsp_pin_map[BSP_PIN_MAX] = {
    [BSP_PIN_LED0] = { GPIOC, GPIO_PIN_13, 1u },
    [BSP_PIN_LED1] = { 0, 0u, 0u },
    [BSP_PIN_KEY0] = { 0, 0u, 0u },
    [BSP_PIN_KEY1] = { 0, 0u, 0u }
};