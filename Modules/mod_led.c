/**
 * @file    mod_led.c
 * @brief   指示灯模块实现：纯状态机 + bsp_gpio 输出，可单步推理。
 *
 * 设计取舍：
 *   不用 vTaskDelay 做闪烁 —— 那会占住任务。
 *   这里用"累计时间 + 比较"的方式，每 10ms 推进一次，**永不阻塞**。
 */
#include "mod_led.h"
#include "bsp_gpio.h"

/* 各模式的半周期（毫秒）：亮 N 表示 10ms 亮 + 10ms 灭 之类 */
#define T_SLOW     500u
#define T_FAST     100u
#define T_ERR_ON    80u
#define T_ERR_GAP  400u

static mod_led_mode_e s_mode   = MOD_LED_OFF;
static uint32_t       s_accum  = 0u;   /* 累计毫秒 */
static uint8_t        s_level  = 0u;   /* 当前输出电平 */
static uint8_t        s_err_step = 0u; /* 故障模式：0..3 */

/*
 * 返回值必须往上传。
 * 教训（2026-12-07 真机）：main() 忘了调 bsp_gpio_init()，
 * bsp_gpio_write() 一律返回 BSP_ERR_STATE，而这里 (void) 掉了 ——
 * 结果灯死活不闪，却没有任何地方报错。**"不许静默失败"要落到实处。**
 */
static bsp_err_e apply(uint8_t on)
{
    s_level = on ? 1u : 0u;
    return bsp_gpio_write(BSP_PIN_LED0, (int)s_level);
}

bsp_err_e mod_led_init(void)
{
    s_mode  = MOD_LED_OFF;
    s_accum = 0u;
    s_err_step = 0u;
    return apply(0u);      /* 引脚没初始化会在这里返回 BSP_ERR_STATE */
}

bsp_err_e mod_led_set_mode(mod_led_mode_e mode)
{
    if ((int)mode < 0 || (int)mode > (int)MOD_LED_PATTERN_ERR) { return BSP_ERR_PARAM; }

    if (s_mode != mode) {
        s_accum    = 0u;
        s_err_step = 0u;
        s_mode     = mode;

        /*
         * 进入任何模式都先给一个**确定的初始电平**：
         *   OFF/闪烁 → 灭；ON → 亮。
         * 早先闪烁模式会沿用上一次的电平，导致"第一次闪烁从亮还是从灭开始"取决于历史，
         * 现场看灯的人根本没法判断状态 —— 这是单元测试暴露的。
         */
        return apply((mode == MOD_LED_ON) ? 1u : 0u);
    }
    return BSP_OK;
}

mod_led_mode_e mod_led_get_mode(void)
{
    return s_mode;
}

void mod_led_tick(uint32_t elapsed_ms)
{
    if ((s_mode == MOD_LED_OFF) || (s_mode == MOD_LED_ON)) { return; }

    s_accum += elapsed_ms;

    switch (s_mode) {
    case MOD_LED_BLINK_SLOW:
        if (s_accum >= T_SLOW) {
            s_accum = 0u;
            apply((uint8_t)!s_level);
        }
        break;

    case MOD_LED_BLINK_FAST:
        if (s_accum >= T_FAST) {
            s_accum = 0u;
            apply((uint8_t)!s_level);
        }
        break;

    case MOD_LED_PATTERN_ERR:
        /* 亮 80ms → 灭，重复 3 次 → 停 400ms，然后重来 */
        if (s_level == 0u && s_err_step < 3u && s_accum >= T_ERR_GAP) {
            s_accum = 0u;
            s_err_step++;
            apply(1u);
        } else if (s_level == 1u && s_accum >= T_ERR_ON) {
            s_accum = 0u;
            apply(0u);
        } else if (s_level == 0u && s_err_step >= 3u && s_accum >= T_ERR_GAP) {
            s_accum = 0u;
            s_err_step = 0u;
            apply(1u);
        }
        break;

    default:
        break;
    }
}
