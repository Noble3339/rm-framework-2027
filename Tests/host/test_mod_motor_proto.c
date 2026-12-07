/**
 * @file  test_mod_motor_proto.c
 * @brief 大疆电调协议的编解码测试（PC 运行，不需要电机）。
 *
 * 重点：
 *   1. **大端** —— 高低字节反了，电机就会反着转或超速
 *   2. **限幅** —— 超出 ±16384 必须夹住，否则电调按溢出值理解
 *   3. **负数** —— 补码右移在 C 里是实现定义行为，必须转 uint 再移
 *   4. 反馈解包：机械角 13 位有效、转速有符号、温度有符号
 */
#include <stdio.h>
#include <string.h>

#include "mod_motor_proto.h"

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
    uint8_t      b[2];
    uint8_t      frame[8];
    mod_motor_fb_t fb;

    printf("== test_mod_motor_proto ==\n");

    /* ---------- 限幅 ---------- */
    CHECK(mod_motor_clamp_current(0) == 0, "0 不变");
    CHECK(mod_motor_clamp_current(16384) == 16384, "上界保留");
    CHECK(mod_motor_clamp_current(20000) == 16384, "上界溢出被夹住");
    CHECK(mod_motor_clamp_current(-16384) == -16384, "下界保留");
    CHECK(mod_motor_clamp_current(-20000) == -16384, "下界溢出被夹住");

    /* ---------- 打包：大端 ---------- */
    mod_motor_pack_current(0x1234, b);
    printf("    0x1234 -> %02X %02X\n", b[0], b[1]);
    CHECK(b[0] == 0x12 && b[1] == 0x34, "大端：高字节在前");

    mod_motor_pack_current(0, b);
    CHECK(b[0] == 0x00 && b[1] == 0x00, "0 -> 00 00");

    mod_motor_pack_current(-1, b);
    printf("    -1 -> %02X %02X\n", b[0], b[1]);
    CHECK(b[0] == 0xFF && b[1] == 0xFF, "-1 补码为 FF FF");

    mod_motor_pack_current(16384, b);
    printf("    16384 -> %02X %02X\n", b[0], b[1]);
    CHECK(b[0] == 0x40 && b[1] == 0x00, "满量程 16384 = 0x4000");

    mod_motor_pack_current(99999, b);
    CHECK(b[0] == 0x40 && b[1] == 0x00, "超量程值被打包成 0x4000（已限幅）");

    /* ---------- 解包 ---------- */
    /* 机械角 0x1FFF = 8191，转速 -100，电流 500，温度 42 */
    frame[0] = 0x1F; frame[1] = 0xFF;
    frame[2] = 0xFF; frame[3] = 0x9C;      /* -100 */
    frame[4] = 0x01; frame[5] = 0xF4;      /* 500 */
    frame[6] = 0x2A; frame[7] = 0x00;
    memset(&fb, 0, sizeof(fb));

    CHECK(mod_motor_unpack_feedback(frame, &fb) == 0, "解包返回成功");
    printf("    解包：angle=%u speed=%d current=%d temp=%d\n",
           (unsigned)fb.angle_raw, (int)fb.speed_rpm,
           (int)fb.current_raw, (int)fb.temp_c);
    CHECK(fb.angle_raw == 8191u,   "机械角 0x1FFF = 8191");
    CHECK(fb.speed_rpm == -100,    "转速 -100（有符号）");
    CHECK(fb.current_raw == 500,   "电流 500");
    CHECK(fb.temp_c == 42,         "温度 42");

    /* 机械角只有 13 位有效，高 3 位必须被屏蔽 */
    frame[0] = 0xFF; frame[1] = 0xFF;
    (void)mod_motor_unpack_feedback(frame, &fb);
    CHECK(fb.angle_raw == 0x1FFFu, "机械角屏蔽高 3 位，结果为 8191");

    /* 负温度 */
    frame[6] = 0xF6;   /* -10 */
    (void)mod_motor_unpack_feedback(frame, &fb);
    CHECK(fb.temp_c == -10, "负温度 -10");

    /* 非法参数 */
    CHECK(mod_motor_unpack_feedback(0, &fb) == -1, "空数据指针被拒绝");
    CHECK(mod_motor_unpack_feedback(frame, 0) == -1, "空输出指针被拒绝");

    /* ---------- 往返一致性 ---------- */
    {
        int32_t vals[] = { 0, 1, -1, 100, -100, 8192, -8192, 16384, -16384 };
        unsigned i;
        int round_ok = 1;
        for (i = 0; i < sizeof(vals) / sizeof(vals[0]); i++) {
            int16_t back;
            mod_motor_pack_current(vals[i], b);
            back = (int16_t)(((uint16_t)b[0] << 8) | b[1]);
            if (back != (int16_t)vals[i]) {
                printf("    往返失败：%ld -> %d\n", (long)vals[i], (int)back);
                round_ok = 0;
            }
        }
        CHECK(round_ok, "9 个值打包再解析，全部一致");
    }

    /* ---------- CAN ID → 序号 ---------- */
    CHECK(mod_motor_id_from_can(0x201) == 1, "0x201 -> 1 号电机");
    CHECK(mod_motor_id_from_can(0x204) == 4, "0x204 -> 4 号电机");
    CHECK(mod_motor_id_from_can(0x205) == 5, "0x205 -> 5 号电机");
    CHECK(mod_motor_id_from_can(0x208) == 8, "0x208 -> 8 号电机");
    CHECK(mod_motor_id_from_can(0x200) == 0, "控制 ID 不算反馈");
    CHECK(mod_motor_id_from_can(0x300) == 0, "无关 ID 返回 0");

    printf("== %s（失败 %d 项）==\n", s_fail ? "未通过" : "全部通过", s_fail);
    return (s_fail == 0) ? 0 : 1;
}
