/**
 * @file    mod_led.h
 * @brief   指示灯模块：心跳 / 状态码闪烁。只依赖 bsp_gpio，不碰 HAL。
 *
 * 用法：
 *   mod_led_init();
 *   在周期任务里（建议 10ms）调用 mod_led_tick();
 *   需要时调用 mod_led_set_pattern(...) 切换闪烁模式。
 */
#ifndef MOD_LED_H
#define MOD_LED_H

#include <stdint.h>
#include "bsp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 闪烁模式 */
typedef enum {
    MOD_LED_OFF = 0,
    MOD_LED_ON,
    MOD_LED_BLINK_SLOW,     /**< 1 Hz：正常运行 */
    MOD_LED_BLINK_FAST,     /**< 5 Hz：告警 */
    MOD_LED_PATTERN_ERR     /**< 三短一停：故障 */
} mod_led_mode_e;

bsp_err_e mod_led_init(void);

/** @brief 设置模式（立即生效） */
bsp_err_e mod_led_set_mode(mod_led_mode_e mode);

mod_led_mode_e mod_led_get_mode(void);

/**
 * @brief 周期性推进（非阻塞）。
 * @note  必须在固定周期里调用，建议 10ms；内部用传入的 ms 累加，不调延时时基。
 */
void mod_led_tick(uint32_t elapsed_ms);

#ifdef __cplusplus
}
#endif

#endif /* MOD_LED_H */
