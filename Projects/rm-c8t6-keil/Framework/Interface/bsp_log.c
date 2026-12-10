/**
 * @file    bsp_log.c
 * @brief   日志实现：格式化到栈上缓冲，再交给 sink 送出。
 * @note    可在 PC 上编译（只用 stdio/stdarg），便于单元测试。
 *
 * 线程安全说明：
 *   本函数**不是**可重入的（用了共享的静态 sink/level）。
 *   禁止在中断里调用 log_*（见 Docs/03-interfaces.md §3）。
 *   若将来要在多个 FreeRTOS 任务里调用，需要在外层加互斥量（或给 sink 加 DMA 完成等待）。 
 */
#include "bsp_log.h"

#include <stdarg.h>
#include <stdio.h>

static bsp_log_sink_t s_sink = 0;
static log_lvl_e      s_lvl  = LOG_LVL_INFO;

static char level_char(log_lvl_e lvl)
{
    switch (lvl) {
    case LOG_LVL_ERR:  return 'E';
    case LOG_LVL_WARN: return 'W';
    case LOG_LVL_INFO: return 'I';
    case LOG_LVL_DBG:  return 'D';
    default:           return '?';
    }
}

void bsp_log_init(bsp_log_sink_t sink, log_lvl_e lvl)
{
    s_sink = sink;
    s_lvl  = lvl;
}

void bsp_log_set_sink(bsp_log_sink_t sink)   { s_sink = sink; }
void bsp_log_set_level(log_lvl_e lvl)        { s_lvl  = lvl; }
log_lvl_e bsp_log_get_level(void)            { return s_lvl; }

void bsp_log_voutput(log_lvl_e lvl, const char *tag, const char *fmt, va_list ap)
{
    /*
     * 用 static 而不是栈上数组：
     *   日志的 sink 可能走 DMA，而 DMA 是异步的 —— 函数返回后硬件还在读这块内存。
     *   放栈上会被后续调用覆盖，输出就是乱码。放 static 就没有生命周期问题。
     * 代价：本函数不可重入，多任务里并发打日志会串行覆盖（见下方说明）。
     */
    static char buf[BSP_LOG_BUF_SIZE];
    int     n;
    int     m;

    if (s_sink == 0)              { return; }   /* 未注册输出，静默 */
    if (lvl > s_lvl)              { return; }   /* 级别过滤 */
    if (fmt == 0)                 { return; }
    if (tag == 0)                 { tag = "?"; }

    /* 前缀：[级别][模块] */
    n = snprintf(buf, sizeof(buf), "[%c][%-4s] ", level_char(lvl), tag);
    if (n < 0 || n >= (int)sizeof(buf)) { return; }

    /*
     * 正文：预留 2 字节给 CRLF。
     * 早期版本先写满再补 CRLF，被单元测试抓出问题 ——
     * 超长消息下 buf 已无空间，CRLF 被丢掉，串口上两行会粘在一起。
     */
    {
        int limit = (int)sizeof(buf) - n - 2;   /* 正文最多写这么多 */
        if (limit <= 0) { return; }

        m = vsnprintf(buf + n, (size_t)limit + 1u, fmt, ap);   /* 最多 limit 字符 + '\0' */
        if (m < 0) { return; }

        if (m > limit) { m = limit; }           /* vsnprintf 返回"本该写多长"，需截断 */
        n += m;
    }

    /* 补 CRLF（此时一定有空间） */
    buf[n++] = '\r';
    buf[n++] = '\n';

    s_sink(buf, (uint16_t)n);
}

void bsp_log_output(log_lvl_e lvl, const char *tag, const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    bsp_log_voutput(lvl, tag, fmt, ap);
    va_end(ap);
}