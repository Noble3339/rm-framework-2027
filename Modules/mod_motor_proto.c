/**
 * @file    mod_motor_proto.c
 * @brief   大疆电调协议的纯编解码实现。可在 PC 上单元测试。
 *
 * 全部手工拼字节，不依赖任何结构体布局 ——
 * **结构体对齐与字节序是移植时最隐蔽的坑**，协议层绝不能赌编译器行为。
 */
#include "mod_motor_proto.h"

int16_t mod_motor_clamp_current(int32_t current)
{
    if (current > MOTOR_CURRENT_MAX) { return (int16_t)MOTOR_CURRENT_MAX; }
    if (current < MOTOR_CURRENT_MIN) { return (int16_t)MOTOR_CURRENT_MIN; }
    return (int16_t)current;
}

void mod_motor_pack_current(int32_t current, uint8_t out[2])
{
    int16_t v;

    if (out == 0) { return; }

    v = mod_motor_clamp_current(current);

    /* 大端：高字节在前。先转 uint16 再移位，避免负数右移的实现定义行为 */
    out[0] = (uint8_t)(((uint16_t)v >> 8) & 0xFFu);
    out[1] = (uint8_t)((uint16_t)v & 0xFFu);
}

static uint16_t be16(const uint8_t *p)
{
    return (uint16_t)(((uint16_t)p[0] << 8) | (uint16_t)p[1]);
}

int mod_motor_unpack_feedback(const uint8_t data[8], mod_motor_fb_t *fb)
{
    if (data == 0 || fb == 0) { return -1; }

    fb->angle_raw   = (uint16_t)(be16(&data[0]) & 0x1FFFu);  /* 机械角只有 13 位有效 */
    fb->speed_rpm   = (int16_t)be16(&data[2]);
    fb->current_raw = (int16_t)be16(&data[4]);
    fb->temp_c      = (int8_t)data[6];

    return 0;
}

uint8_t mod_motor_id_from_can(uint32_t can_id)
{
    if (can_id >= MOTOR_FB_ID_BASE    && can_id <= MOTOR_FB_ID_BASE    + 3u) {
        return (uint8_t)(can_id - MOTOR_FB_ID_BASE + 1u);      /* 1~4 */
    }
    if (can_id >= MOTOR_FB_ID_BASE_HI && can_id <= MOTOR_FB_ID_BASE_HI + 3u) {
        return (uint8_t)(can_id - MOTOR_FB_ID_BASE_HI + 5u);   /* 5~8 */
    }
    return 0u;
}
