/**
 * @file    mod_motor_proto.h
 * @brief   大疆 C610 / C620 电调协议的**纯编解码**（不含任何总线操作）。
 *
 * 为什么单独拆出来：
 *   协议拆包是"字节序 + 位域 + 量纲"三重容易出错的地方，
 *   而它本身是纯函数 —— 抽出来就能在 PC 上单元测试，
 *   **不用等电机到货**。这正是本次考核强调的"能验证就要验证"。
 *
 * 协议速查（标准帧，数据 8 字节）：
 *
 *   下发控制（ID 0x200 控制 1~4 号）：
 *     [0..1] 1 号电机电流   [2..3] 2 号   [4..5] 3 号   [6..7] 4 号
 *     电流范围 -16384 ~ 16384（对应 -20A ~ +20A），**大端**
 *
 *   反馈（ID 0x201 ~ 0x204）：
 *     [0..1] 机械角 0~8191   [2..3] 转速 rpm（有符号）
 *     [4..5] 实际电流（有符号） [6] 温度 ℃
 *
 * @note 大端 = 高字节在前（Motorola），与 STM32 小端内存相反，**必须手工拼**。
 */
#ifndef MOD_MOTOR_PROTO_H
#define MOD_MOTOR_PROTO_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MOTOR_CURRENT_MAX   16384    /**< 协议规定的电流满量程 */
#define MOTOR_CURRENT_MIN   (-16384)

#define MOTOR_CTRL_ID_1_4   0x200u   /**< 控制 1~4 号电机的 CAN ID */
#define MOTOR_CTRL_ID_5_8   0x1FFu   /**< 控制 5~8 号电机的 CAN ID */

#define MOTOR_FB_ID_BASE    0x201u   /**< 1~4 号反馈 ID 起点（0x201~0x204） */
#define MOTOR_FB_ID_BASE_HI 0x205u   /**< 5~8 号反馈 ID 起点（0x205~0x208） */

/** 单个电机的反馈量（已换算成物理量） */
typedef struct {
    uint16_t angle_raw;   /**< 机械角 0~8191（转子机械角，不是输出轴） */
    int16_t  speed_rpm;   /**< 转速 */
    int16_t  current_raw; /**< 实际电流（协议原值） */
    int8_t   temp_c;      /**< 温度 */
} mod_motor_fb_t;

/**
 * @brief 把电流值限幅到协议范围。
 * @return 限幅后的值
 */
int16_t mod_motor_clamp_current(int32_t current);

/**
 * @brief 把电流打进两个字节（大端）。
 * @param current 电流值（内部会先限幅）
 * @param out     输出缓冲，至少 2 字节
 */
void mod_motor_pack_current(int32_t current, uint8_t out[2]);

/**
 * @brief 解析一帧反馈。
 * @param data 8 字节数据
 * @param fb   输出
 * @return BSP 无关：0 = 成功，-1 = 参数非法
 */
int mod_motor_unpack_feedback(const uint8_t data[8], mod_motor_fb_t *fb);

/**
 * @brief 由反馈 ID 反推电机序号（1 起）。
 * @return 1~8；不是反馈 ID 返回 0
 */
uint8_t mod_motor_id_from_can(uint32_t can_id);

#ifdef __cplusplus
}
#endif

#endif /* MOD_MOTOR_PROTO_H */
