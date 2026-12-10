/**
 * @file    bsp_can.h
 * @brief   CAN 统一接口。阻塞发送 + 中断接收（考核要求 3）。
 *
 * 适用场景：
 *   阻塞发送：单帧指令（电流环下发），帧短、必须可靠
 *   中断接收：电机反馈是**异步**到达的，必须靠中断入队，不能在主循环里等
 *
 * 调试要点：没有收发器时用 **环回模式（loopback）** 验证收发链路，
 *          不需要第二台设备（见 bsp_can_set_loopback）。
 */
#ifndef BSP_CAN_H
#define BSP_CAN_H

#include <stdint.h>
#include "bsp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BSP_CAN_MAX_DLC  8u

typedef enum {
    BSP_CAN_1 = 0,      /**< CAN1 */
    BSP_CAN_2,          /**< CAN2（ZET6 有；C8T6 无） */
    BSP_CAN_MAX
} bsp_can_bus_e;

/** 一帧 CAN 报文 */
typedef struct {
    uint32_t id;                        /**< 11 位或 29 位标识符 */
    uint8_t  ide;                       /**< 0 = 标准帧，1 = 扩展帧 */
    uint8_t  rtr;                       /**< 0 = 数据帧，1 = 远程帧 */
    uint8_t  dlc;                       /**< 数据长度 0~8 */
    uint8_t  data[BSP_CAN_MAX_DLC];
} bsp_can_msg_t;

typedef struct {
    uint32_t baudrate;                  /**< 常用 1000000（RM 电机）/ 500000 */
    /*
     * 滤波规则：收到的 ID 与 filter_id 按 filter_mask 逐位比较。
     *   filter_mask = 0x000  → 全班都放行（"全收"用这个，不是 filter_id = 0）
     *   filter_mask = 0x7FF  → 只收 filter_id 这一帧（精确匹配）
     *   中间值             → 按位分组过滤（例如只收 0x200~0x20F）
     */
    uint32_t filter_id;
    uint32_t filter_mask;
} bsp_can_cfg_t;

/** 收到一帧时回调（在中断上下文，回调里只许入队，不许阻塞） */
typedef void (*bsp_can_rx_cb_t)(uint8_t bus, const bsp_can_msg_t *msg);

bsp_err_e bsp_can_init(uint8_t bus, const bsp_can_cfg_t *cfg);
bsp_err_e bsp_can_deinit(uint8_t bus);

/* ---- 发送：阻塞 / 中断 ---- */
bsp_err_e bsp_can_send   (uint8_t bus, const bsp_can_msg_t *msg, uint32_t to_ms);
bsp_err_e bsp_can_send_it(uint8_t bus, const bsp_can_msg_t *msg);

bsp_err_e bsp_can_register_rx_cb(uint8_t bus, bsp_can_rx_cb_t cb);

/**
 * @brief 环回模式开关。
 *        开启后自己发的帧自己收 —— 没有收发器也能验证整条软件链路。
 * @note  必须重新 init 才生效（改的是硬件模式位）。
 */
bsp_err_e bsp_can_set_loopback(uint8_t bus, int enable);

#ifdef __cplusplus
}
#endif

#endif /* BSP_CAN_H */
