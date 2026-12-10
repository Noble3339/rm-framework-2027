/**
 * @file    bsp_tick.c
 * @brief   1ms 时基的**纯逻辑部分**（不含任何硬件）。
 *
 * 为什么单独成文件：
 *   时基只有三个动作 —— 加一、读、比。这三件事与芯片无关，
 *   放在 Interface 层就能用 gcc 在 PC 上做单元测试，
 *   **尤其是 32 位回绕**这种"49.7 天才触发一次"的坑，只能靠测试发现。
 *
 * 硬件相关部分（启动定时器、阻塞延时）在 Driver 层：bsp_tick_f1.c
 */
#include "bsp_tick.h"

static volatile uint32_t s_ms = 0u;

void bsp_tick_inc(void)
{
    s_ms++;
}

uint32_t bsp_tick_ms(void)
{
    return s_ms;
}

int bsp_tick_is_due(uint32_t deadline)
{
    /*
     * 无符号减法在 32 位回绕时依然正确，再转成有符号判断"是否已经过了"。
     * 例：now = 0xFFFFFFF5，deadline = 0x00000010（已经回绕两次）
     *     now - deadline = 0xFFFFFFE5 → 有符号 = -27 → 未到期 ✔
     */
    return ((int32_t)(s_ms - deadline) >= 0) ? 1 : 0;
}

#ifdef BSP_HOST_TEST
/* 仅供 PC 端单元测试注入初值，量产固件不编译这段 */
void bsp_tick_test_set(uint32_t ms)
{
    s_ms = ms;
}
#endif
