/**
 * @file  test_bsp_ringbuf.c
 * @brief 环形缓冲的 PC 单元测试。
 *
 * 重点：
 *   1. 满 / 空的区分（经典 off-by-one：容量 N 的环只能存 N-1？本实现能存满 N）
 *   2. 回绕后的读写正确性
 *   3. 空间不足时"少写不覆盖"
 *   4. 容量非 2 的幂必须被拒绝
 */
#include <stdio.h>
#include <string.h>

#include "bsp_ringbuf.h"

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
    uint8_t mem[8];
    uint8_t out[16];
    bsp_ringbuf_t rb;
    uint8_t i;
    uint16_t n;

    printf("== test_bsp_ringbuf ==\n");

    /* 1. 参数校验：容量必须是 2 的幂 */
    memset(&rb, 0, sizeof(rb));
    CHECK(bsp_ringbuf_init(&rb, mem, 6u) == BSP_ERR_PARAM, "容量 6（非 2 的幂）被拒绝");
    CHECK(bsp_ringbuf_init(&rb, mem, 0u) == BSP_ERR_PARAM, "容量 0 被拒绝");
    CHECK(bsp_ringbuf_init(0, mem, 8u) == BSP_ERR_PARAM, "空指针 rb 被拒绝");
    CHECK(bsp_ringbuf_init(&rb, 0, 8u) == BSP_ERR_PARAM, "空指针 mem 被拒绝");

    /* 2. 正常初始化 */
    CHECK(bsp_ringbuf_init(&rb, mem, 8u) == BSP_OK, "容量 8 初始化成功");
    CHECK(bsp_ringbuf_count(&rb) == 0u, "初始 count = 0");
    CHECK(bsp_ringbuf_free(&rb) == 8u, "初始 free = 8（能存满 N，不留一格）");

    /* 3. 写满 */
    {
        const uint8_t src[8] = {1, 2, 3, 4, 5, 6, 7, 8};
        n = bsp_ringbuf_put(&rb, src, 8u);
        CHECK(n == 8u, "写入 8 字节全部接受");
        CHECK(bsp_ringbuf_free(&rb) == 0u, "满了以后 free = 0");
    }

    /* 4. 满时再写：写不进去，且不覆盖旧数据 */
    {
        const uint8_t extra[2] = {9, 10};
        n = bsp_ringbuf_put(&rb, extra, 2u);
        CHECK(n == 0u, "满时写入返回 0");
    }

    /* 5. 读出 3 字节，内容正确 */
    memset(out, 0, sizeof(out));
    n = bsp_ringbuf_get(&rb, out, 3u);
    CHECK(n == 3u, "读出 3 字节");
    CHECK(out[0] == 1u && out[1] == 2u && out[2] == 3u, "读出的内容顺序正确");
    CHECK(bsp_ringbuf_count(&rb) == 5u, "剩 5 字节");

    /* 6. 回绕：此时 head=8(回绕到0)，tail=3，再写 6 字节会跨过边界 */
    {
        const uint8_t src[6] = {11, 12, 13, 14, 15, 16};
        n = bsp_ringbuf_put(&rb, src, 6u);
        printf("    回绕写入：接受 %u 字节（剩余空间 3）\n", (unsigned)n);
        CHECK(n == 3u, "只剩 3 字节空间，只写入 3");
    }

    /* 7. 全部读出，验证回绕后顺序仍然连续 */
    memset(out, 0, sizeof(out));
    n = bsp_ringbuf_get(&rb, out, 16u);
    printf("    读出 %u 字节：%u %u %u %u %u %u %u %u\n",
           (unsigned)n, out[0], out[1], out[2], out[3],
           out[4], out[5], out[6], out[7]);
    CHECK(n == 8u, "读出剩余 8 字节");
    CHECK(out[0] == 4u && out[1] == 5u && out[2] == 6u && out[3] == 7u, "前 4 字节 = 4,5,6,7（回绕后仍连续）");
    CHECK(out[4] == 8u && out[5] == 11u && out[6] == 12u && out[7] == 13u, "后 4 字节 = 8,11,12,13");
    CHECK(bsp_ringbuf_count(&rb) == 0u, "读空后 count = 0");

    /* 8. 空时读 */
    n = bsp_ringbuf_get(&rb, out, 4u);
    CHECK(n == 0u, "空时读出返回 0");

    /* 9. 单字节接口 */
    CHECK(bsp_ringbuf_putc(&rb, 0xAAu) == 1, "putc 成功");
    out[0] = 0;
    CHECK(bsp_ringbuf_getc(&rb, out) == 1 && out[0] == 0xAAu, "getc 取回同一字节");
    CHECK(bsp_ringbuf_getc(&rb, out) == 0, "空时 getc 返回 0");

    /* 10. 批量循环填满再清空，验证 1000 次以后没有漂移 */
    for (i = 0; i < 255u; i++) {
        uint8_t v = i;
        (void)bsp_ringbuf_putc(&rb, v);
        out[0] = 0;
        (void)bsp_ringbuf_getc(&rb, out);
        if (out[0] != v) { break; }
    }
    CHECK(i == 255u && bsp_ringbuf_count(&rb) == 0u, "255 次推入推出后数据一致、计数归零");

    /* 11. flush */
    {
        const uint8_t src[4] = {1, 2, 3, 4};
        (void)bsp_ringbuf_put(&rb, src, 4u);
        bsp_ringbuf_flush(&rb);
        CHECK(bsp_ringbuf_count(&rb) == 0u, "flush 后 count = 0");
        CHECK(bsp_ringbuf_free(&rb) == 8u, "flush 后 free 回到 8");
    }

    printf("== %s（失败 %d 项）==\n", s_fail ? "未通过" : "全部通过", s_fail);
    return (s_fail == 0) ? 0 : 1;
}
