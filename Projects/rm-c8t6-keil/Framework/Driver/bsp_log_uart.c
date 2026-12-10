/**
 * @file    bsp_log_uart.c
 * @brief   日志 → 串口 的绑定实现。
 *
 * 策略：**优先 DMA，DMA 忙就回退阻塞**。
 *   - DMA：不占 CPU，日志再多也不拖慢控制周期（正常路径）
 *   - 回退：DMA 正在发上一条时，宁可阻塞十几微秒，也不丢日志（异常路径）
 *
 * 为什么不能只写 DMA：
 *   控制周期 1kHz 时日志可能连发；DMA 忙时若直接丢弃，
 *   最关键的"出错了"那条恰好可能丢 —— 而这正是最需要看的一条。
 */
#include "bsp_log.h"
#include "bsp_log_uart.h"
#include "bsp_uart.h"
#include "bsp_tick.h"

#define LOG_OUT_PORT    ((uint8_t)BSP_UART_1)
#define LOG_WAIT_MS     20u     /* 等 DMA 发完上一条的最长时间 */
#define LOG_FALLBACK_MS 20u     /* 回退阻塞的超时，防止卡死 */

/*
 * 之前的写法有个洞：
 *   DMA 忙 → 直接调阻塞发送 → HAL 返回 HAL_BUSY → 日志被**静默丢弃**。
 *   而 DMA 忙恰恰意味着"日志很密集"，也正是最需要看日志的时候。
 *
 * 现在的做法：DMA 忙就**等上一条发完再重试**，最多等 LOG_WAIT_MS；
 * 仍发不出去才丢弃（并留一个计数，便于事后判断"丢了多少行"）。
 */
static uint32_t s_drop_count = 0u;

static void uart_sink(const char *s, uint16_t len)
{
    uint32_t t0;

    if (s == 0 || len == 0u) { return; }

    t0 = bsp_tick_ms();
    for (;;) {
        if (bsp_uart_send_dma(LOG_OUT_PORT, (const uint8_t *)s, len) == BSP_OK) {
            return;
        }
        /* 串口没 init 的情况不该无限重试 */
        if (!bsp_uart_tx_busy(LOG_OUT_PORT)) { break; }
        if (bsp_tick_is_due(t0 + LOG_WAIT_MS)) { break; }
    }

    /* 最后兜底：阻塞发一次（可能是串口未初始化，那就静默丢弃） */
    if (bsp_uart_send(LOG_OUT_PORT, (const uint8_t *)s, len, LOG_FALLBACK_MS) != BSP_OK) {
        s_drop_count++;
    }
}

uint32_t bsp_log_drop_count(void)
{
    return s_drop_count;
}

bsp_err_e bsp_log_bind_uart(void)
{
    bsp_log_init(uart_sink, LOG_LVL_INFO);
    return BSP_OK;
}
