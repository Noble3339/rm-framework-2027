/**
 * @file    bsp_log.h
 * @brief   统一日志接口。输出格式：[级别][模块] 内容\r\n
 *
 * 设计要点：
 *   1. 输出目标（sink）是**可替换的函数指针** —— 目标板上是串口，PC 上可以是断言缓冲。
 *      这样 bsp_log.c 就能在 PC 上编译并单元测试，不需要任何硬件。
 *   2. 每个 .c 文件顶部 `#define LOG_TAG "UART"`，日志自动带上模块名。
 *   3. 级别可全局过滤，Release 版把 LOG_LVL_DBG 关掉即可省串口带宽。
 */
#ifndef BSP_LOG_H
#define BSP_LOG_H

#include <stdarg.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BSP_LOG_BUF_SIZE 128u   /**< 单条日志最大长度（含前缀与 CRLF） */

typedef enum {
    LOG_LVL_ERR  = 0,           /**< 错误：必须处理 */
    LOG_LVL_WARN = 1,           /**< 警告：可疑但不致命 */
    LOG_LVL_INFO = 2,           /**< 常规信息（默认级别） */
    LOG_LVL_DBG  = 3,           /**< 调试：调参时开 */
    LOG_LVL_NONE = 4            /**< 全部关闭 */
} log_lvl_e;

/** 输出目标：把一段已经是最终格式的字符串送出去 */
typedef void (*bsp_log_sink_t)(const char *s, uint16_t len);

/** @brief 初始化。sink 为 NULL 时静默（不会崩，便于未移植时保护）。 */
void bsp_log_init(bsp_log_sink_t sink, log_lvl_e lvl);

void bsp_log_set_sink(bsp_log_sink_t sink);
void bsp_log_set_level(log_lvl_e lvl);
log_lvl_e bsp_log_get_level(void);

/** @brief 核心输出函数。业务代码请用下面的宏，不要直接调它。 */
void bsp_log_output(log_lvl_e lvl, const char *tag, const char *fmt, ...);

/**
 * @brief 可变参数版本：给"需要转发日志"的包装函数用。
 *
 * 为什么需要它：
 *   如果某个包装函数自己声明了 `...`，它**没法把 ... 原样传给 bsp_log_output**（C 语言限制），
 *   只能靠 v 版本转发。没有这个接口时，包装函数里的消息内容会被悄悄丢掉。
 */
void bsp_log_voutput(log_lvl_e lvl, const char *tag, const char *fmt, va_list ap);

#define log_err(fmt, ...)  bsp_log_output(LOG_LVL_ERR,  LOG_TAG, fmt, ##__VA_ARGS__)
#define log_warn(fmt, ...) bsp_log_output(LOG_LVL_WARN, LOG_TAG, fmt, ##__VA_ARGS__)
#define log_info(fmt, ...) bsp_log_output(LOG_LVL_INFO, LOG_TAG, fmt, ##__VA_ARGS__)
#define log_dbg(fmt, ...)  bsp_log_output(LOG_LVL_DBG,  LOG_TAG, fmt, ##__VA_ARGS__)

#ifdef __cplusplus
}
#endif

#endif /* BSP_LOG_H */
