/**
 * @file    bsp_can_timing.c
 * @brief   CAN 位时序计算。纯算术，无硬件依赖，可在 PC 上单元测试。
 *
 * 约束（来自 bxCAN 参考手册）：
 *   总 tq 数 = 1 + BS1 + BS2，BS1 ∈ [1,16]，BS2 ∈ [1,8]  →  总 tq ∈ [3, 25]
 *   预分频 ∈ [1, 1024]
 *
 * 策略：
 *   1. 穷举总 tq（8~25），对每个 tq 取整预分频，算实际波特率误差
 *   2. 同一 tq 下穷举 BS2，挑**采样点最接近 87.5%** 的切分
 *   3. 选优顺序：先比波特率误差，误差相同再比采样点偏差
 *
 * 为什么第 3 步必须存在：
 *   多个 tq 能同时做到"0 误差"，但采样点可能跑到 92% 以上。
 *   采样点偏离 87.5% 太多，总线一长就会偶发错误帧 —— 这是 CAN 调不通的常见根因。
 */
#include "bsp_can_timing.h"

#define CAN_TQ_MIN      8u
#define CAN_TQ_MAX      25u
#define CAN_PSC_MIN     1u
#define CAN_PSC_MAX     1024u
#define CAN_SP_TARGET   875u     /* 目标采样点 87.5%，单位千分比 */

/**
 * @brief 在给定总 tq 下，求 BS1/BS2 的最佳切分（采样点最接近 875‰）。
 * @return 1 = 找到合法切分，0 = 无解
 */
static int best_split(uint8_t tq, uint8_t *bs1, uint8_t *bs2, uint16_t *sp_permille)
{
    int lo;
    int hi;
    int b;
    int best_b = -1;
    int best_dev = 100000;

    if (tq < 3u) { return 0; }

    /* BS1 ∈ [1,16] → bs2 = tq-1-bs1 ∈ [tq-17, tq-2] */
    lo = (int)tq - 17;
    if (lo < 1) { lo = 1; }
    hi = (int)tq - 2;
    if (hi > 8) { hi = 8; }
    if (hi < lo) { return 0; }

    for (b = lo; b <= hi; b++) {
        int bs1v = (int)tq - 1 - b;
        int spv;
        int dev;

        if (bs1v < 1 || bs1v > 16) { continue; }

        spv = ((1 + bs1v) * 1000) / (int)tq;
        dev = (spv > (int)CAN_SP_TARGET) ? (spv - (int)CAN_SP_TARGET)
                                          : ((int)CAN_SP_TARGET - spv);
        if (dev < best_dev) {
            best_dev = dev;
            best_b   = b;
        }
    }

    if (best_b < 0) { return 0; }

    *bs2 = (uint8_t)best_b;
    *bs1 = (uint8_t)((int)tq - 1 - best_b);
    *sp_permille = (uint16_t)(((1 + (int)*bs1) * 1000) / (int)tq);
    return 1;
}

bsp_err_e bsp_can_calc_timing(uint32_t pclk_hz, uint32_t target_baud,
                              bsp_can_timing_t *out)
{
    uint8_t  tq;
    uint8_t  bs1, bs2;
    uint16_t sp;
    uint8_t  found = 0u;

    uint32_t best_err = 0xFFFFFFFFu;
    uint32_t best_dev = 0xFFFFFFFFu;
    uint32_t best_actual = 0u;
    uint16_t best_psc = 0u;
    uint8_t  best_tq = 0u;
    uint8_t  best_bs1 = 0u;
    uint8_t  best_bs2 = 0u;
    uint16_t best_sp = 0u;

    if (out == 0 || pclk_hz == 0u || target_baud == 0u) { return BSP_ERR_PARAM; }

    for (tq = CAN_TQ_MIN; tq <= CAN_TQ_MAX; tq++) {
        uint32_t psc0 = pclk_hz / (target_baud * (uint32_t)tq);
        uint32_t cand[2];
        uint8_t  cnt = 0u;
        uint8_t  k;

        if (!best_split(tq, &bs1, &bs2, &sp)) { continue; }

        if (psc0 >= CAN_PSC_MIN && psc0 <= CAN_PSC_MAX) { cand[cnt++] = psc0; }
        if (psc0 + 1u >= CAN_PSC_MIN && psc0 + 1u <= CAN_PSC_MAX) { cand[cnt++] = psc0 + 1u; }

        for (k = 0u; k < cnt; k++) {
            uint32_t psc = cand[k];
            uint32_t actual;
            uint32_t err;
            uint32_t dev;

            if (psc == 0u) { continue; }

            actual = pclk_hz / (psc * (uint32_t)tq);
            if (actual == 0u) { continue; }

            err = (actual > target_baud) ? (actual - target_baud)
                                          : (target_baud - actual);
            dev = (sp > CAN_SP_TARGET) ? (uint32_t)(sp - CAN_SP_TARGET)
                                        : (uint32_t)(CAN_SP_TARGET - sp);

            /* 先比误差，误差相同再比采样点偏差 */
            if (err < best_err || (err == best_err && dev < best_dev)) {
                best_err    = err;
                best_dev    = dev;
                best_actual = actual;
                best_psc    = (uint16_t)psc;
                best_tq     = tq;
                best_bs1    = bs1;
                best_bs2    = bs2;
                best_sp     = sp;
                found       = 1u;
            }
        }
    }

    if (!found) { return BSP_ERR_PARAM; }
    (void)best_tq;

    out->prescaler           = best_psc;
    out->bs1                 = best_bs1;
    out->bs2                 = best_bs2;
    out->sjw                 = 1u;
    out->actual_baud         = best_actual;
    out->error_ppm           = (uint32_t)(((uint64_t)best_err * 1000000ull) / target_baud);
    out->sample_point_permille = best_sp;

    return BSP_OK;
}
