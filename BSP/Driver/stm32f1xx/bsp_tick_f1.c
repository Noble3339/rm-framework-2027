/**
 * @file    bsp_tick_f1.c
 * @brief   1ms 时基的**硬件部分**：启动由 CubeMX 配好的定时器。
 *
 * 注意这里**没有出现任何具体定时器编号**：
 *   用哪个定时器由 `g_bsp_port.tick_htim` 决定。
 *   ZET6 → TIM6，C8T6 → TIM4（因为 C8T6 没有 TIM6）。
 *
 * 这样接口和上层代码一行都不用改，就完成了型号切换。
 */
#include "bsp_tick.h"
#include "bsp_port.h"
#include "bsp_log.h"

#define LOG_TAG "TICK"

bsp_err_e bsp_tick_init(void)
{
    if (g_bsp_port.tick_htim == NULL) {
        log_err("port table not ready");
        return BSP_ERR_PARAM;
    }

    /* _IT 结尾才会开更新中断；少了它 tick 永远是 0 */
    if (HAL_TIM_Base_Start_IT(g_bsp_port.tick_htim) != HAL_OK) {
        log_err("timer start failed on %s", g_bsp_port.board_name);
        return BSP_ERR_IO;
    }

    log_info("tick ready, board=%s", g_bsp_port.board_name);
    return BSP_OK;
}

void bsp_tick_delay_ms(uint32_t ms)
{
    uint32_t start = bsp_tick_ms();

    /* 依赖中断在跑：若 tick 不增，这里会死等 —— 调试时表现为"卡住"，先查 NVIC */
    while (!bsp_tick_is_due(start + ms)) {
        /* 空转 */
    }
}
