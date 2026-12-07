/**
 * @file    mod_motor.h
 * @brief   电机模块：把"大疆电调协议 + 总线操作"合成对上层友好的接口。
 *
 * 上层（Applications）只关心"设多少电流、读多少转速"，
 * 不需要知道 CAN ID、大端、限幅这些细节。
 *
 * 分层约定：本文件**不得**出现任何 HAL 或 bsp 实现细节的 include。
 */
#ifndef MOD_MOTOR_H
#define MOD_MOTOR_H

#include <stdint.h>
#include "bsp_err.h"
#include "mod_motor_proto.h"

#ifdef __cplusplus
extern "C" {
#endif

#define MOD_MOTOR_NUM 4u    /**< 本模块管理 1~4 号电机 */

/**
 * @brief 初始化：注册 CAN 接收回调。
 * @param bus bsp_can_bus_e
 */
bsp_err_e mod_motor_init(uint8_t bus);

/**
 * @brief 一次性下发 4 个电机的电流（对应控制帧 0x200）。
 * @param currents 4 个值，单位是协议原值（±16384），非安培
 * @param to_ms    发送超时
 */
bsp_err_e mod_motor_set_currents(const int32_t currents[MOD_MOTOR_NUM], uint32_t to_ms);

/**
 * @brief 取最近一帧反馈（非阻塞）。
 * @param id  1~4
 * @param out 输出
 * @return BSP_ERR_NODEV 表示还没收到过该电机的反馈
 */
bsp_err_e mod_motor_get_feedback(uint8_t id, mod_motor_fb_t *out);

/** @brief 是否已收到过 id 的反馈 */
int mod_motor_online(uint8_t id);

#ifdef __cplusplus
}
#endif

#endif /* MOD_MOTOR_H */
