/**
 * @file    mod_motor.c
 * @brief   电机模块实现：协议层（纯函数）+ 总线层（bsp_can）。
 *
 * 分层说明：
 *   mod_motor_proto.c  纯编解码，PC 上测过 27 项断言
 *   mod_motor.c        只负责"打包成 CAN 帧发出去"和"收到帧存起来"
 *
 * 所以本文件几乎不含逻辑，出错面很小 —— 这是有意的。
 */
#include "mod_motor.h"
#include "bsp_can.h"
#include "bsp_log.h"

#define LOG_TAG "MOTOR"

static uint8_t        s_bus = 0xFFu;
static mod_motor_fb_t s_fb[MOD_MOTOR_NUM];
static uint8_t        s_online[MOD_MOTOR_NUM];

/* CAN 回调：中断上下文，只做解包 + 存值 */
static void on_can_rx(uint8_t bus, const bsp_can_msg_t *msg)
{
    uint8_t id;

    (void)bus;
    if (msg == 0) { return; }

    id = mod_motor_id_from_can(msg->id);
    if (id >= 1u && id <= MOD_MOTOR_NUM) {
        if (mod_motor_unpack_feedback(msg->data, &s_fb[id - 1u]) == 0) {
            s_online[id - 1u] = 1u;
        }
    }
}

bsp_err_e mod_motor_init(uint8_t bus)
{
    bsp_err_e ret;

    s_bus = bus;

    ret = bsp_can_register_rx_cb(bus, on_can_rx);
    if (ret != BSP_OK) {
        log_err("register can rx cb failed: %s", bsp_err_str(ret));
        return ret;
    }

    log_info("motor module ready on can%u", (unsigned)(bus + 1u));
    return BSP_OK;
}

bsp_err_e mod_motor_set_currents(const int32_t currents[MOD_MOTOR_NUM], uint32_t to_ms)
{
    bsp_can_msg_t msg;
    uint8_t       i;

    if (currents == 0)            { return BSP_ERR_PARAM; }
    if (s_bus == 0xFFu)           { return BSP_ERR_STATE; }

    msg.id  = MOTOR_CTRL_ID_1_4;
    msg.ide = 0u;
    msg.rtr = 0u;
    msg.dlc = 8u;

    /* 4 个电机挤在一帧里，每个 2 字节大端；没用到的槽填 0 电流 */
    for (i = 0u; i < MOD_MOTOR_NUM; i++) {
        mod_motor_pack_current(currents[i], &msg.data[i * 2u]);
    }

    return bsp_can_send(s_bus, &msg, to_ms);
}

bsp_err_e mod_motor_get_feedback(uint8_t id, mod_motor_fb_t *out)
{
    if (out == 0 || id < 1u || id > MOD_MOTOR_NUM) { return BSP_ERR_PARAM; }
    if (!s_online[id - 1u])                         { return BSP_ERR_NODEV; }

    *out = s_fb[id - 1u];
    return BSP_OK;
}

int mod_motor_online(uint8_t id)
{
    if (id < 1u || id > MOD_MOTOR_NUM) { return 0; }
    return (s_online[id - 1u] != 0u) ? 1 : 0;
}
