/**
 * @file  test_bsp_can_timing.c
 * @brief CAN 位时序计算测试。
 *
 * 为什么测这个：
 *   位时序手填错几个百分点，平时看不出问题，
 *   但总线一长、节点一多就偶发错误帧——那种问题在现场基本查不出来。
 *   所以把"算时序"变成函数 + 测试，把不确定性消掉。
 *
 * 判据：
 *   1. 四个常用波特率都能算出
 *   2. 误差 < 1.5%（CAN 采样点容差的经验上限）
 *   3. 预分频 / 段长都在 bxCAN 允许范围内
 *   4. 采样点落在 75%~90%
 */
#include <stdio.h>

#include "bsp_can_timing.h"

static int s_fail = 0;

#define CHECK(cond, msg)                                    \
    do {                                                    \
        if (cond) {                                         \
            printf("  [ok]   %s\n", (msg));                 \
        } else {                                            \
            printf("  [FAIL] %s\n", (msg));                 \
            s_fail++;                                       \
        }                                                   \
    } while (0)

static int check_one(uint32_t pclk, uint32_t baud, const char *who)
{
    bsp_can_timing_t t;
    bsp_err_e ret;
    int bad = 0;

    ret = bsp_can_calc_timing(pclk, baud, &t);
    if (ret != BSP_OK) {
        printf("  [FAIL] %s: 计算失败\n", who);
        return 1;
    }

    printf("    %-22s psc=%3u bs1=%2u bs2=%u actual=%lu err=%lu ppm sp=%u.%u%%\n",
           who, (unsigned)t.prescaler, (unsigned)t.bs1, (unsigned)t.bs2,
           (unsigned long)t.actual_baud, (unsigned long)t.error_ppm,
           (unsigned)(t.sample_point_permille / 10u),
           (unsigned)(t.sample_point_permille % 10u));

    if (t.prescaler < 1u || t.prescaler > 1024u) { printf("        预分频越界\n"); bad++; }
    if (t.bs1 < 1u || t.bs1 > 16u)               { printf("        BS1 越界\n");      bad++; }
    if (t.bs2 < 1u || t.bs2 > 8u)                { printf("        BS2 越界\n");      bad++; }
    if (t.sjw < 1u || t.sjw > 4u)                { printf("        SJW 越界\n");      bad++; }
    if (t.error_ppm >= 15000u)                   { printf("        误差超 1.5%%\n");  bad++; }
    if (t.sample_point_permille < 750u ||
        t.sample_point_permille > 900u)          { printf("        采样点越界\n");    bad++; }

    return bad;
}

int main(void)
{
    static const uint32_t bauds[] = { 125000u, 250000u, 500000u, 1000000u };
    static const struct { uint32_t pclk; const char *name; } clocks[] = {
        { 36000000u, "F103 APB1 36MHz" },
        { 42000000u, "F407 APB1 42MHz" },
        { 72000000u, "72MHz(不分频)"   }
    };
    unsigned c, b;
    int bad = 0;

    printf("== test_bsp_can_timing ==\n");

    /* 1. 参数校验 */
    {
        bsp_can_timing_t t;
        CHECK(bsp_can_calc_timing(36000000u, 0u, &t) == BSP_ERR_PARAM,      "目标波特率 0 被拒绝");
        CHECK(bsp_can_calc_timing(0u, 1000000u, &t) == BSP_ERR_PARAM,       "总线时钟 0 被拒绝");
        CHECK(bsp_can_calc_timing(36000000u, 1000000u, NULL) == BSP_ERR_PARAM, "空指针被拒绝");
    }

    /* 2. 各种时钟 × 波特率组合 */
    for (c = 0; c < sizeof(clocks) / sizeof(clocks[0]); c++) {
        for (b = 0; b < sizeof(bauds) / sizeof(bauds[0]); b++) {
            char who[64];
            snprintf(who, sizeof(who), "%s @%luk", clocks[c].name,
                     (unsigned long)(bauds[b] / 1000u));
            bad += check_one(clocks[c].pclk, bauds[b], who);
        }
    }

    /* 3. 1Mbps 在 36MHz 下应能精确命中（36 = 4 × 9） */
    {
        bsp_can_timing_t t;
        if (bsp_can_calc_timing(36000000u, 1000000u, &t) == BSP_OK) {
            CHECK(t.actual_baud == 1000000u, "36MHz / 1Mbps 精确命中 0 误差");
            CHECK(t.prescaler == 4u && t.bs1 == 7u && t.bs2 == 1u,
                  "36MHz / 1Mbps 得到 psc=4 bs1=7 bs2=1");
        } else {
            CHECK(0, "36MHz / 1Mbps 计算失败");
        }
    }

    /* 4. 异常波特率：不存在的速率也不许崩，只要求返回合法值或明确报错 */
    {
        bsp_can_timing_t t;
        bsp_err_e ret = bsp_can_calc_timing(36000000u, 333333u, &t);
        printf("    333333 波特率 -> ret=%d actual=%lu err=%lu ppm\n",
               (int)ret, (unsigned long)t.actual_baud, (unsigned long)t.error_ppm);
        CHECK(ret != BSP_OK || t.error_ppm < 15000u, "非整波特率要么算出低误差，要么明确报错");
    }

    if (bad > 0) { s_fail++; printf("  组合检查中发现 %d 处越界\n", bad); }

    printf("== %s（失败 %d 项）==\n", s_fail ? "未通过" : "全部通过", s_fail);
    return (s_fail == 0) ? 0 : 1;
}
