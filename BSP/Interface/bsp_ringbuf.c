/**
 * @file    bsp_ringbuf.c
 * @brief   环形缓冲实现。纯逻辑，无硬件依赖，可在 PC 上单元测试。
 *
 * 实现要点：head / tail 是**单调递增的 32 位累计计数**，不清零。
 *   索引 = 计数 & (size-1)
 *   已存 = head - tail        （无符号减法，天然处理回绕）
 *   可写 = size - 已存
 * 这样"满"和"空"不会被混淆，容量也不浪费一格。
 */
#include "bsp_ringbuf.h"

static int is_pow2(uint16_t v)
{
    return (v != 0u) && ((uint16_t)(v & (uint16_t)(v - 1u)) == 0u);
}

bsp_err_e bsp_ringbuf_init(bsp_ringbuf_t *rb, uint8_t *mem, uint16_t size)
{
    if (rb == 0 || mem == 0)   { return BSP_ERR_PARAM; }
    if (!is_pow2(size))        { return BSP_ERR_PARAM; }

    rb->buf  = mem;
    rb->size = size;
    rb->head = 0u;
    rb->tail = 0u;
    return BSP_OK;
}

uint16_t bsp_ringbuf_count(const bsp_ringbuf_t *rb)
{
    uint32_t h;
    uint32_t t;

    if (rb == 0 || rb->buf == 0) { return 0u; }

    /* 先取 tail 再取 head？两者各只有一个写者，这里取快照即可：
     * 最坏情况是把一个"刚写入"的字节算成已存或未存，但**绝不会**越界。 */
    h = rb->head;
    t = rb->tail;
    return (uint16_t)(h - t);
}

uint16_t bsp_ringbuf_free(const bsp_ringbuf_t *rb)
{
    if (rb == 0 || rb->buf == 0) { return 0u; }
    return (uint16_t)(rb->size - bsp_ringbuf_count(rb));
}

uint16_t bsp_ringbuf_put(bsp_ringbuf_t *rb, const uint8_t *data, uint16_t len)
{
    uint16_t space;
    uint16_t n = 0u;
    uint32_t h;
    uint16_t mask;

    if (rb == 0 || rb->buf == 0 || data == 0 || len == 0u) { return 0u; }

    space = bsp_ringbuf_free(rb);
    if (len > space) { len = space; }        /* 空间不足就少写，绝不覆盖未读数据 */

    h    = rb->head;
    mask = (uint16_t)(rb->size - 1u);
    while (n < len) {
        rb->buf[h & mask] = data[n];
        h++;
        n++;
    }
    rb->head = h;                            /* 最后一次性发布写计数 */
    return n;
}

uint16_t bsp_ringbuf_get(bsp_ringbuf_t *rb, uint8_t *data, uint16_t len)
{
    uint16_t avail;
    uint16_t n = 0u;
    uint32_t t;
    uint16_t mask;

    if (rb == 0 || rb->buf == 0 || data == 0 || len == 0u) { return 0u; }

    avail = bsp_ringbuf_count(rb);
    if (len > avail) { len = avail; }

    t    = rb->tail;
    mask = (uint16_t)(rb->size - 1u);
    while (n < len) {
        data[n] = rb->buf[t & mask];
        t++;
        n++;
    }
    rb->tail = t;                            /* 最后一次性发布读计数 */
    return n;
}

int bsp_ringbuf_putc(bsp_ringbuf_t *rb, uint8_t c)
{
    return (bsp_ringbuf_put(rb, &c, 1u) == 1u) ? 1 : 0;
}

int bsp_ringbuf_getc(bsp_ringbuf_t *rb, uint8_t *c)
{
    return (bsp_ringbuf_get(rb, c, 1u) == 1u) ? 1 : 0;
}

void bsp_ringbuf_flush(bsp_ringbuf_t *rb)
{
    if (rb == 0) { return; }
    rb->tail = rb->head;      /* 消费者丢弃未读数据：把读计数追到写计数 */
}
