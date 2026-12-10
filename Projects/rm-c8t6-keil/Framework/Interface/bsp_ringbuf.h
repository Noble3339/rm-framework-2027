/**
 * @file    bsp_ringbuf.h
 * @brief   单生产者 / 单消费者 环形缓冲（免锁，可存满 N 字节）。
 *
 * 典型用法：**中断里写、任务里读**。
 *   - 写指针 head 只由生产者（中断）修改
 *   - 读指针 tail 只由消费者（任务）修改
 *   - 32 位机上对 uint32_t 的读写是原子的，所以不需要关中断
 *
 * 设计取舍（重要）：
 *   常见实现会"留一格"来区分满/空（容量 N 只能存 N-1）。
 *   这里改用 **单调递增的 32 位计数器**：head/tail 一直加不清零，
 *   只用 `& (size-1)` 取下标。于是 `count = head - tail` 天然区分满和空，
 *   **容量完整可用**，且依然免锁。
 *
 * 硬约束：容量必须是 **2 的幂**（用掩码代替取模，省一个除法）。
 *
 * 为什么单独抽出来：
 *   环形缓冲的 off-by-one 和回绕是经典 bug 温床，抽到 Interface 层就能在 PC 上测透。
 */
#ifndef BSP_RINGBUF_H
#define BSP_RINGBUF_H

#include <stdint.h>
#include "bsp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint8_t         *buf;       /**< 外部提供的内存 */
    uint16_t         size;      /**< 容量，必须是 2 的幂 */
    volatile uint32_t head;     /**< 累计写入计数（生产者专用，单调递增） */
    volatile uint32_t tail;     /**< 累计读出计数（消费者专用，单调递增） */
} bsp_ringbuf_t;

/**
 * @brief 初始化。
 * @param mem  外部内存，至少 size 字节
 * @param size 容量，**必须是 2 的幂**（8/16/32/.../1024）
 * @return size 不是 2 的幂或参数为空时返回 BSP_ERR_PARAM
 */
bsp_err_e bsp_ringbuf_init(bsp_ringbuf_t *rb, uint8_t *mem, uint16_t size);

/** @brief 已存字节数 */
uint16_t bsp_ringbuf_count(const bsp_ringbuf_t *rb);

/** @brief 剩余可写字节数 */
uint16_t bsp_ringbuf_free(const bsp_ringbuf_t *rb);

/** @brief 写入，返回**实际写入**的字节数（空间不足时只写一部分） */
uint16_t bsp_ringbuf_put(bsp_ringbuf_t *rb, const uint8_t *data, uint16_t len);

/** @brief 读取，返回**实际读出**的字节数 */
uint16_t bsp_ringbuf_get(bsp_ringbuf_t *rb, uint8_t *data, uint16_t len);

/** @brief 单字节写。返回 1 = 成功，0 = 满 */
int bsp_ringbuf_putc(bsp_ringbuf_t *rb, uint8_t c);

/** @brief 单字节读。返回 1 = 成功，0 = 空 */
int bsp_ringbuf_getc(bsp_ringbuf_t *rb, uint8_t *c);

/** @brief 清空（丢弃全部未读数据） */
void bsp_ringbuf_flush(bsp_ringbuf_t *rb);

#ifdef __cplusplus
}
#endif

#endif /* BSP_RINGBUF_H */
