/**
 * @file    bsp_port.h
 * @brief   型号适配表 —— 移植时**只改这里**。
 *
 * 这是整个框架"能换芯片"的关键：
 *   引脚号、定时器编号、中断号全部集中在 port 表里，
 *   Interface 层和 Modules 层完全不知道用的是哪颗芯片。
 *
 * 对应考核要求 5：另一块不同型号 STM32 的最小移植。
 *
 * @note 本文件属于 Driver 层，允许 include HAL。
 */
#ifndef BSP_PORT_H
#define BSP_PORT_H

#include "main.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    /* ---- 1ms 时基 ---- */
    TIM_HandleTypeDef *tick_htim;   /**< 指向 CubeMX 生成的句柄（ZET6: &htim6） */
    IRQn_Type          tick_irqn;   /**< 对应中断号（ZET6: TIM6_IRQn） */

    /* ---- 调试串口 ---- */
    UART_HandleTypeDef *log_huart;  /**< 日志输出用的串口（USART1） */

    /* ---- I2C ---- */
    I2C_HandleTypeDef  *i2c1_hi2c;  /**< I2C1 句柄（接 IMU / OLED 等） */

    /* ---- CAN ---- */
    CAN_HandleTypeDef  *can1_hcan;  /**< CAN1 句柄（接电机电调） */

    /* ---- 指示灯 ---- */
    GPIO_TypeDef       *led_port;   /**< ZET6: GPIOB，C8T6: GPIOC */
    uint16_t            led_pin;    /**< ZET6: GPIO_PIN_5（LED0），C8T6: GPIO_PIN_13 */

    const char         *board_name; /**< 日志里打印用，例 "F103ZE" */
} bsp_port_t;

/** 逻辑引脚 → 物理引脚的映射表项（由 bsp_gpio.h 的逻辑名索引） */
typedef struct {
    GPIO_TypeDef *port;        /**< NULL 表示该板没有这个引脚 */
    uint16_t      pin;
    uint8_t       active_low;  /**< 1 = 低电平有效（LED 低亮 / 按键按下接地） */
} bsp_pin_map_t;

/** 当前编译的板子对应的 port 表。由 port 目录下的 .c 提供。 */
extern const bsp_port_t g_bsp_port;

/** 逻辑引脚映射表，下标是 bsp_pin_e */
extern const bsp_pin_map_t g_bsp_pin_map[];

#ifdef __cplusplus
}
#endif

#endif /* BSP_PORT_H */
