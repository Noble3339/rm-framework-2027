/**
 * @file    bsp_tick.h
 * @brief   1ms 系统时基。整个框架唯一的"时间来源"。
 *
 * 设计要点（对应考核要求 5）：
 *   定时器编号**不在接口里出现**，由 BSP/Driver/port 的引脚表决定。
 *   ZET6 用 TIM6，C8T6 **没有 TIM6**，改用 TIM4 —— 接口层一行都不用改。
 */
#ifndef BSP_TICK_H
#define BSP_TICK_H

#include <stdint.h>
#include "bsp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief 初始化时基（由 port 表决定用哪个定时器）。失败请检查时钟树是否为 72MHz。 */
bsp_err_e bsp_tick_init(void);

/** @brief 当前毫秒数。溢出前有效范围约 49.7 天。 */
uint32_t bsp_tick_ms(void);

/**
 * @brief 由定时器中断调用，累加 1ms。
 * @note  这是**唯一**应该在 ISR 里响应时基的函数；不要在这里做别的事。
 */
void bsp_tick_inc(void);

/**
 * @brief 判断是否到达某个时刻（可安全处理 32 位回绕）。
 * @param deadline 目标时刻（bsp_tick_ms 的历史值）
 * @return 1 = 已到期，0 = 未到期
 *
 * @note **有效范围**：deadline 必须落在 now 前后 2^31−1 毫秒（约 ±24.8 天）以内。
 *       超出这个范围时无法判定先后（正负号会翻转），实现按"未到期"处理。
 *       实际使用中单次等待都是秒级，远小于该范围；但**不要把上一次开机的时间戳
 *       和这次的开机时间做比较**（每次上电计数从 0 开始）。
 */
int bsp_tick_is_due(uint32_t deadline);

/** @brief 阻塞等待 ms 毫秒（调试用，勿在实时任务里调用）。 */
void bsp_tick_delay_ms(uint32_t ms);

#ifdef __cplusplus
}
#endif

#endif /* BSP_TICK_H */
