/**
 * @file    bsp_can_timing.h
 * @brief   CAN 位时序（bit timing）计算 —— 纯算术，可在 PC 上测透。
 *
 * 为什么值得单独算：
 *   CAN 的波特率不是"填个数字"就完事，它由
 *       f_bus
 *   ------------ = baud
 *    prescaler × (1 + BS1 + BS2)
 *   决定。手填一组参数很容易差几个百分点，而 **CAN 的采样点偏差超过约 1.5%
 *   就会在总线长、节点多时偶发错误帧**（现象是"平时好好的，一上量就丢帧"，
 *   极难查）。所以把计算做成函数 + 单元测试。
 *
 * 采样点（sample point）目标：75%~87.5%，RM 的电机总线习惯取 87.5% 左右。
 */
#ifndef BSP_CAN_TIMING_H
#define BSP_CAN_TIMING_H

#include <stdint.h>
#include "bsp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint16_t prescaler;         /**< 1~1024 */
    uint8_t  bs1;               /**< 段 1，单位 tq，1~16 */
    uint8_t  bs2;               /**< 段 2，单位 tq，1~8 */
    uint8_t  sjw;               /**< 重同步跳宽，单位 tq，1~4 */
    uint32_t actual_baud;       /**< 实际波特率 */
    uint32_t error_ppm;         /**< 相对目标值的误差（百万分比） */
    uint16_t sample_point_permille; /**< 采样点位置，如 875 表示 87.5% */
} bsp_can_timing_t;

/**
 * @brief 由总线时钟和目标波特率求最接近的时序参数。
 * @param pclk_hz      CAN 外设时钟（F103：APB1 36MHz；F4：APB1 42MHz）
 * @param target_baud  目标波特率（RM 电机常用 1000000）
 * @param out          输出
 * @return 参数非法返回 BSP_ERR_PARAM；找不到可用组合返回 BSP_ERR_PARAM
 */
bsp_err_e bsp_can_calc_timing(uint32_t pclk_hz, uint32_t target_baud,
                              bsp_can_timing_t *out);

#ifdef __cplusplus
}
#endif

#endif /* BSP_CAN_TIMING_H */
