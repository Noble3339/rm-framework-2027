/**
 * @file  test_bsp_log.c
 * @brief bsp_log 的 PC 端单元测试。
 *
 * 思路：把 sink 换成"往内存里写"，就能在没有任何硬件的情况下验证：
 *       格式对不对、级别过滤对不对、超长消息会不会溢出。
 */
#include <stdio.h>
#include <string.h>

#include "bsp_log.h"

#define LOG_TAG "UART"

static char   s_buf[4096];
static size_t s_len = 0;
static int    s_calls = 0;
static int    s_fail = 0;

#define CHECK(cond, msg)                                    \
    do {                                                    \
        if (cond) {                                         \
            printf("  [ok]   %s\n", (msg));                 \
        } else {                                            \
            printf("  [FAIL] %s\n", (msg));                 \
            s_fail++;                                       \
        }                                                   \
    } while (0)

static void sink_mem(const char *s, uint16_t len)
{
    s_calls++;
    if (len <= (uint16_t)(sizeof(s_buf) - s_len)) {
        memcpy(&s_buf[s_len], s, len);
        s_len += len;
        s_buf[s_len] = '\0';
    }
}

static void reset(void)
{
    memset(s_buf, 0, sizeof(s_buf));
    s_len = 0;
    s_calls = 0;
}

int main(void)
{
    printf("== test_bsp_log ==\n");

    /* 1. 未注册 sink 时静默，不许崩 */
    bsp_log_init(NULL, LOG_LVL_DBG);
    log_info("should vanish");
    CHECK(1, "未注册 sink 时调用不崩溃");

    /* 2. 基本格式 */
    reset();
    bsp_log_init(sink_mem, LOG_LVL_INFO);
    log_info("hello");
    printf("    实际输出：[%s]\n", s_buf);
    CHECK(strcmp(s_buf, "[I][UART] hello\r\n") == 0, "格式 = [级别][模块] 内容\\r\\n");

    /* 3. 模块名宽度 4（短于 4 补空格） */
    reset();
    log_err("x");
    printf("    实际输出：[%s]\n", s_buf);
    CHECK(strncmp(s_buf, "[E][UART] ", 10) == 0, "错误级别字母为 E");

    /* 4. 级别过滤：INFO 级别下 debug 不输出 */
    reset();
    bsp_log_set_level(LOG_LVL_INFO);
    log_dbg("invisible");
    CHECK(s_calls == 0, "INFO 级别过滤掉 DBG");
    log_info("visible");
    CHECK(s_calls == 1, "INFO 级别放过 INFO");

    /* 5. 开 DBG 后能输出 */
    reset();
    bsp_log_set_level(LOG_LVL_DBG);
    log_dbg("now visible");
    CHECK(s_calls == 1 && strstr(s_buf, "now visible") != NULL, "DBG 级别可输出");

    /* 6. 带参数格式化 */
    reset();
    log_err("code=%d name=%s", -5, "io");
    printf("    实际输出：[%s]\n", s_buf);
    CHECK(strstr(s_buf, "code=-5") != NULL && strstr(s_buf, "name=io") != NULL,
          "支持 printf 风格参数");

    /* 7. 超长消息：不许越界，长度必须有上界 */
    reset();
    {
        char big[400];
        memset(big, 'A', sizeof(big) - 1);
        big[sizeof(big) - 1] = '\0';
        log_info("%s", big);
        printf("    超长消息实际长度：%u 字节（上限 %u）\n",
               (unsigned)s_len, (unsigned)BSP_LOG_BUF_SIZE);
        CHECK(s_len > 0 && s_len <= BSP_LOG_BUF_SIZE, "超长消息被截断且不越界");
        CHECK(s_buf[s_len - 1] == '\n', "截断后仍以换行结尾");
    }

    /* 8. 空 tag / 空格式不许崩 */
    reset();
    bsp_log_output(LOG_LVL_INFO, NULL, NULL);
    bsp_log_output(LOG_LVL_INFO, NULL, "tag null");
    CHECK(1, "tag 为空时不崩溃");

    printf("== %s（失败 %d 项）==\n", s_fail ? "未通过" : "全部通过", s_fail);
    return (s_fail == 0) ? 0 : 1;
}
