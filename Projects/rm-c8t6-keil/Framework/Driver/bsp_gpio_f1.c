/**
 * @file    bsp_gpio_f1.c
 * @brief   STM32F1 的 GPIO 实现：把逻辑引脚名翻译成 (端口, 引脚号)。
 *
 * 具体映射在 port 表里：g_bsp_pin_map[pin] = { 端口, 引脚, 是否低电平有效 }
 * 所以本文件**不含任何具体引脚号** —— 这是移植能只改一个文件的前提。
 */
#include "bsp_gpio.h"
#include "bsp_port.h"
#include "bsp_log.h"

#define LOG_TAG "GPIO"

static uint8_t s_inited = 0u;

static int pin_valid(bsp_pin_e pin)
{
    return ((int)pin >= 0 && pin < BSP_PIN_MAX);
}

bsp_err_e bsp_gpio_init(void)
{
    int i;
    int mapped = 0;

    /*
     * 引脚的**方向与上下拉由 CubeMX 生成**（MX_GPIO_Init），不在这里重复配置：
     * 两处都配方向时，后跑的会覆盖前跑的，出问题极难查。
     * 这里只做一件事：检查 port 表有没有漏填。
     */
    for (i = 0; i < (int)BSP_PIN_MAX; i++) {
        if (g_bsp_pin_map[i].port == 0) {
            log_warn("pin %d not mapped on %s", i, g_bsp_port.board_name);
        } else {
            mapped++;
        }
    }

    s_inited = 1u;
    log_info("gpio ready: %d/%d pins mapped", mapped, (int)BSP_PIN_MAX);
    return BSP_OK;
}

bsp_err_e bsp_gpio_write(bsp_pin_e pin, int level)
{
    const bsp_pin_map_t *m;
    GPIO_PinState        st;

    if (!pin_valid(pin)) { return BSP_ERR_PARAM; }
    if (!s_inited)       { return BSP_ERR_STATE; }

    m = &g_bsp_pin_map[pin];
    if (m->port == 0)    { return BSP_ERR_PARAM; }

    /* 低电平点亮的 LED：逻辑"亮"要输出低电平 */
    if (m->active_low) { level = !level; }
    st = level ? GPIO_PIN_SET : GPIO_PIN_RESET;

    HAL_GPIO_WritePin(m->port, m->pin, st);
    return BSP_OK;
}

int bsp_gpio_read(bsp_pin_e pin)
{
    const bsp_pin_map_t *m;
    int level;

    if (!pin_valid(pin) || !s_inited) { return 0; }

    m = &g_bsp_pin_map[pin];
    if (m->port == 0) { return 0; }

    level = (HAL_GPIO_ReadPin(m->port, m->pin) == GPIO_PIN_SET) ? 1 : 0;

    /* 按键按下接地：低电平即"有效" */
    if (m->active_low) { level = !level; }
    return level;
}

bsp_err_e bsp_gpio_toggle(bsp_pin_e pin)
{
    const bsp_pin_map_t *m;

    if (!pin_valid(pin)) { return BSP_ERR_PARAM; }
    if (!s_inited)       { return BSP_ERR_STATE; }

    m = &g_bsp_pin_map[pin];
    if (m->port == 0)    { return BSP_ERR_PARAM; }

    HAL_GPIO_TogglePin(m->port, m->pin);
    return BSP_OK;
}
