/**
 * @file  test_bsp_tick.c
 * @brief bsp_tick 纯逻辑部分的单元测试（PC 运行）。
 *
 * 重点测 **32 位回绕**：
 *   1ms 计数在 4,294,967,295 之后回到 0，约 49.7 天一次。
 *   如果比较写成 `now >= deadline`，回绕那一刻所有定时逻辑会集体失效。
 *   这种 bug 在板子上要跑 50 天才能遇到，在 PC 上 1 毫秒就能测出来。
 */
#include <stdio.h>

#include "bsp_tick.h"

/* 仅测试用：注入初值（bsp_tick.c 里被 BSP_HOST_TEST 包住） */
void bsp_tick_test_set(uint32_t ms);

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

int main(void)
{
    uint32_t now;
    uint32_t deadline;

    printf("== test_bsp_tick ==\n");

    /* 1. 基本累加 */
    bsp_tick_test_set(0u);
    CHECK(bsp_tick_ms() == 0u, "初始为 0");
    bsp_tick_inc();
    bsp_tick_inc();
    bsp_tick_inc();
    CHECK(bsp_tick_ms() == 3u, "3 次 inc 后为 3");

    /* 2. is_due 的边界：到期那一刻算"到" */
    CHECK(bsp_tick_is_due(3u) == 1, "deadline == now 判为到期");
    CHECK(bsp_tick_is_due(2u) == 1, "deadline 在过去判为到期");
    CHECK(bsp_tick_is_due(4u) == 0, "deadline 在未来判为未到期");

    /* 3. 远未来 / 远过去 */
    CHECK(bsp_tick_is_due(bsp_tick_ms() + 1000u) == 0, "1 秒后未到期");
    CHECK(bsp_tick_is_due(bsp_tick_ms() - 1000u) == 1, "1 秒前已到期");

    /* 4. ★ 回绕：从接近 2^32 处跨过 0 */
    bsp_tick_test_set(0xFFFFFFF0u);          /* 距回绕还有 16 */
    now = bsp_tick_ms();
    deadline = now + 20u;                    /* 会回绕到 0x00000004 */
    printf("    回绕前 now=0x%08lX deadline=0x%08lX\n",
           (unsigned long)now, (unsigned long)deadline);
    CHECK(bsp_tick_is_due(deadline) == 0, "回绕前 20ms：未到期");

    {
        int i;
        for (i = 0; i < 19; i++) { bsp_tick_inc(); }
    }
    CHECK(bsp_tick_is_due(deadline) == 0, "回绕前 1ms：仍未到期");

    bsp_tick_inc();                          /* 第 20 次，正好跨过回绕 */
    printf("    回绕后 now=0x%08lX\n", (unsigned long)bsp_tick_ms());
    CHECK(bsp_tick_ms() == 0x00000004u, "计数已回绕到 4");
    CHECK(bsp_tick_is_due(deadline) == 1, "回绕后：到期判定正确");

    /* 5. 回绕后"过去"的 deadline 依然判为已到期 */
    CHECK(bsp_tick_is_due(0xFFFFFFF0u) == 1, "回绕后：旧 deadline 判为已到期");

    /* 6. 半程边界（这是本实现的有效范围边界，必须写清楚）
     *
     * 判据是 (int32_t)(now - deadline) >= 0，
     * 所以只有当 deadline 落在 now 的 **前后 2^31-1 毫秒（约 ±24.8 天）以内**才可判定。
     * 正好差 2^31 时落入"不可判定区"，实现按"未到期"处理。
     *
     * 结论：定时器的 deadline 不要跨越 24.8 天，
     *       实际使用中最大的 wait 是秒级，远小于这个范围。
     */
    bsp_tick_test_set(0x80000000u);
    CHECK(bsp_tick_is_due(0x00000001u) == 1, "差 2^31-1：判为到期（有效范围内）");
    CHECK(bsp_tick_is_due(0x00000000u) == 0, "正好差 2^31：落入不可判定区，判为未到期");

    printf("== %s（失败 %d 项）==\n", s_fail ? "未通过" : "全部通过", s_fail);
    return (s_fail == 0) ? 0 : 1;
}
