/**
 * @file    bsp_gpio.h
 * @brief   GPIO 抽象：**用"逻辑引脚名"而不是端口号**。
 *
 * 为什么要这层：
 *   如果业务代码里直接写 `HAL_GPIO_WritePin(GPIOB, GPIO_PIN_5, ...)`，
 *   换个板子（LED 从 PB5 挪到 PC13）就要改业务代码 —— 分层就白分了。
 *
 *   这里用 `BSP_PIN_LED0` 这种**逻辑名**，具体对应哪个端口由
 *   `BSP/Driver/port/` 目录下的引脚表决定。移植时只改表。
 *
 * @note 本头文件不含任何 HAL 类型。
 */
#ifndef BSP_GPIO_H
#define BSP_GPIO_H

#include <stdint.h>
#include "bsp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 逻辑引脚表。新增引脚只在这里加，然后去 port 表里填映射。 */
typedef enum {
    BSP_PIN_LED0 = 0,   /**< ZET6: PB5（低电平点亮）   C8T6: PC13 */
    BSP_PIN_LED1,       /**< ZET6: PE5 */
    BSP_PIN_KEY0,       /**< ZET6: PE4（按下为低） */
    BSP_PIN_KEY1,       /**< ZET6: PE3 */
    BSP_PIN_MAX
} bsp_pin_e;

/** @brief 初始化所有逻辑引脚（方向、上下拉由 port 表规定）。 */
bsp_err_e bsp_gpio_init(void);

/** @brief 写电平。level 非 0 视为"有效"（自动处理低电平点亮的 LED）。 */
bsp_err_e bsp_gpio_write(bsp_pin_e pin, int level);

/** @brief 读电平。返回 1 = 有效（按键按下 / LED 亮）。 */
int bsp_gpio_read(bsp_pin_e pin);

/** @brief 翻转。 */
bsp_err_e bsp_gpio_toggle(bsp_pin_e pin);

#ifdef __cplusplus
}
#endif

#endif /* BSP_GPIO_H */
