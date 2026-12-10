/**
 * @file    bsp_can_f1.c
 * @brief   STM32F1 的 CAN 驱动：阻塞发送 + 中断接收 + 环回模式。
 *
 * 对应考核要求 3：CAN 提供 **阻塞发送** 与 **中断接收** 两种方式，
 * 且在头文件里写清了各自适用场景。
 *
 * 设计要点：
 *   1. **中断只负责取帧入回调**，解析放到任务/上层 —— ISR 里不写业务。
 *   2. 环回模式（Loopback）用来在**没有收发器、没有第二台设备**的情况下
 *      验证整条软件链路：自己发的帧自己收。这是台架调试的核心手段。
 *   3. 发送前用 bsp_can_calc_timing() 复核 CubeMX 里填的位时序，
 *      不一致就打 WARN —— 把"手填错"这种隐性问题变成启动时的一条日志。
 */
#include "bsp_can.h"
#include "bsp_can_priv.h"
#include "bsp_can_timing.h"
#include "bsp_tick.h"
#include "bsp_port.h"
#include "bsp_log.h"

#define LOG_TAG "CAN "

/* 发送时等空闲邮箱的最长等待（毫秒） */
#define CAN_TX_WAIT_MS 2u

static bsp_can_rx_cb_t s_rx_cb[BSP_CAN_MAX];
static uint8_t         s_inited[BSP_CAN_MAX];

static CAN_HandleTypeDef *handle_of(uint8_t bus)
{
    switch (bus) {
    case BSP_CAN_1: return g_bsp_port.can1_hcan;
    default:        return 0;
    }
}

static int bus_of(CAN_HandleTypeDef *hcan)
{
    if (hcan == 0) { return -1; }
    if (hcan == g_bsp_port.can1_hcan) { return (int)BSP_CAN_1; }
    return -1;
}

/* 把 cfg 里的 ID/掩码装进滤波器的 32 位寄存器（标准帧，左对齐） */
static void fill_filter(CAN_FilterTypeDef *f, const bsp_can_cfg_t *cfg)
{
    uint32_t id   = cfg->filter_id & 0x7FFu;
    uint32_t mask = cfg->filter_mask & 0x7FFu;

    f->FilterIdHigh         = (uint16_t)(id << 5);
    f->FilterIdLow          = 0u;
    f->FilterMaskIdHigh     = (uint16_t)(mask << 5);
    f->FilterMaskIdLow      = 0u;
    f->FilterFIFOAssignment = CAN_FILTER_FIFO0;
    f->FilterBank           = 0u;
    f->FilterMode           = CAN_FILTERMODE_IDMASK;
    f->FilterScale          = CAN_FILTERSCALE_32BIT;
    f->FilterActivation     = CAN_FILTER_ENABLE;
    f->SlaveStartFilterBank = 14u;
}

bsp_err_e bsp_can_init(uint8_t bus, const bsp_can_cfg_t *cfg)
{
    CAN_HandleTypeDef *h;
    CAN_FilterTypeDef  f;
    bsp_can_timing_t   calc;

    if (bus >= (uint8_t)BSP_CAN_MAX || cfg == 0) { return BSP_ERR_PARAM; }

    h = handle_of(bus);
    if (h == 0) {
        log_err("bus %u not mapped in port table", (unsigned)bus);
        return BSP_ERR_PARAM;
    }

    /* 用计算值复核 CubeMX 填的位时序，不一致就提醒（不强制改写，避免和 CubeMX 打架） */
    if (bsp_can_calc_timing(36000000u, cfg->baudrate, &calc) == BSP_OK) {
        if ((uint32_t)calc.prescaler != h->Init.Prescaler) {
            log_warn("prescaler: cubemx=%lu calc=%u (actual %lu, err %lu ppm)",
                     (unsigned long)h->Init.Prescaler, (unsigned)calc.prescaler,
                     (unsigned long)calc.actual_baud, (unsigned long)calc.error_ppm);
        }
    }

    fill_filter(&f, cfg);
    if (HAL_CAN_ConfigFilter(h, &f) != HAL_OK) {
        log_err("filter config failed");
        return BSP_ERR_IO;
    }

    if (HAL_CAN_Start(h) != HAL_OK) {
        log_err("start failed (check external transceiver & 120ohm terminator)");
        return BSP_ERR_IO;
    }

    if (HAL_CAN_ActivateNotification(h, CAN_IT_RX_FIFO0_MSG_PENDING) != HAL_OK) {
        log_err("enable rx interrupt failed");
        (void)HAL_CAN_Stop(h);
        return BSP_ERR_IO;
    }

    s_rx_cb[bus]  = 0;
    s_inited[bus] = 1u;

    log_info("can%u ready @%lu (mode=%s)", (unsigned)(bus + 1u),
             (unsigned long)cfg->baudrate,
             (h->Init.Mode == CAN_MODE_LOOPBACK) ? "loopback" : "normal");
    return BSP_OK;
}

bsp_err_e bsp_can_deinit(uint8_t bus)
{
    CAN_HandleTypeDef *h;

    if (bus >= (uint8_t)BSP_CAN_MAX) { return BSP_ERR_PARAM; }
    h = handle_of(bus);
    if (h == 0) { return BSP_ERR_PARAM; }

    (void)HAL_CAN_DeactivateNotification(h, CAN_IT_RX_FIFO0_MSG_PENDING);
    (void)HAL_CAN_Stop(h);
    s_inited[bus] = 0u;
    return BSP_OK;
}

static void msg_to_header(const bsp_can_msg_t *m, CAN_TxHeaderTypeDef *hdr)
{
    if (m->ide) {
        hdr->ExtId = m->id;
        hdr->StdId = 0u;
        hdr->IDE   = CAN_ID_EXT;
    } else {
        hdr->StdId = (uint16_t)(m->id & 0x7FFu);
        hdr->ExtId = 0u;
        hdr->IDE   = CAN_ID_STD;
    }
    hdr->RTR                = m->rtr ? CAN_RTR_REMOTE : CAN_RTR_DATA;
    hdr->DLC                = (m->dlc > BSP_CAN_MAX_DLC) ? BSP_CAN_MAX_DLC : m->dlc;
    hdr->TransmitGlobalTime = DISABLE;
}

/* 发送的公共实现：wait_ms = 0 表示不等待（非阻塞） */
static bsp_err_e can_send_impl(uint8_t bus, const bsp_can_msg_t *msg, uint32_t wait_ms)
{
    CAN_HandleTypeDef  *h;
    CAN_TxHeaderTypeDef hdr;
    uint32_t            mailbox = 0u;
    uint32_t            start_ms;

    if (bus >= (uint8_t)BSP_CAN_MAX || msg == 0) { return BSP_ERR_PARAM; }
    if (!s_inited[bus])                          { return BSP_ERR_STATE; }
    if (msg->dlc > BSP_CAN_MAX_DLC)               { return BSP_ERR_PARAM; }

    h = handle_of(bus);
    msg_to_header(msg, &hdr);

    start_ms = bsp_tick_ms();
    while (HAL_CAN_GetTxMailboxesFreeLevel(h) == 0u) {
        if (wait_ms == 0u)                       { return BSP_ERR_BUSY; }
        if (bsp_tick_is_due(start_ms + wait_ms)) { return BSP_ERR_TIMEOUT; }
    }

    if (HAL_CAN_AddTxMessage(h, &hdr, (uint8_t *)msg->data, &mailbox) != HAL_OK) {
        return BSP_ERR_IO;
    }
    return BSP_OK;
}

bsp_err_e bsp_can_send(uint8_t bus, const bsp_can_msg_t *msg, uint32_t to_ms)
{
    return can_send_impl(bus, msg, (to_ms == 0u) ? CAN_TX_WAIT_MS : to_ms);
}

bsp_err_e bsp_can_send_it(uint8_t bus, const bsp_can_msg_t *msg)
{
    return can_send_impl(bus, msg, 0u);
}

bsp_err_e bsp_can_register_rx_cb(uint8_t bus, bsp_can_rx_cb_t cb)
{
    if (bus >= (uint8_t)BSP_CAN_MAX) { return BSP_ERR_PARAM; }
    s_rx_cb[bus] = cb;
    return BSP_OK;
}

bsp_err_e bsp_can_set_loopback(uint8_t bus, int enable)
{
    CAN_HandleTypeDef *h;

    if (bus >= (uint8_t)BSP_CAN_MAX) { return BSP_ERR_PARAM; }
    h = handle_of(bus);
    if (h == 0) { return BSP_ERR_PARAM; }

    /*
     * 环回/正常模式属于 CAN_InitTypeDef.Mode，
     * 必须在**停止状态下**改，然后重新 Init 才生效。
     */
    (void)HAL_CAN_Stop(h);
    h->Init.Mode = enable ? CAN_MODE_LOOPBACK : CAN_MODE_NORMAL;
    if (HAL_CAN_Init(h) != HAL_OK) {
        log_err("switch mode failed");
        return BSP_ERR_IO;
    }
    if (HAL_CAN_Start(h) != HAL_OK) { return BSP_ERR_IO; }

    log_info("can%u mode -> %s", (unsigned)(bus + 1u),
             enable ? "loopback" : "normal");
    return BSP_OK;
}

/* ------------------------------------------------------------------ */
/* 给 bsp_hal_callback.c 用的内部入口                                  */
/* ------------------------------------------------------------------ */

void bsp_can_on_rx_pending(CAN_HandleTypeDef *hcan)
{
    int        b = bus_of(hcan);
    bsp_can_msg_t msg;
    CAN_RxHeaderTypeDef hdr;

    if (b < 0) { return; }

    /* 把 FIFO 里积压的帧一次取干净：只取一帧会在高负载时丢帧 */
    while (HAL_CAN_GetRxFifoFillLevel(hcan, CAN_RX_FIFO0) > 0u) {
        if (HAL_CAN_GetRxMessage(hcan, CAN_RX_FIFO0, &hdr, msg.data) != HAL_OK) {
            break;
        }

        if (hdr.IDE == CAN_ID_EXT) {
            msg.id = hdr.ExtId;
            msg.ide = 1u;
        } else {
            msg.id = hdr.StdId;
            msg.ide = 0u;
        }
        msg.rtr = (hdr.RTR == CAN_RTR_REMOTE) ? 1u : 0u;
        msg.dlc = (uint8_t)hdr.DLC;

        if (s_rx_cb[b]) {
            s_rx_cb[b]((uint8_t)b, &msg);
        }
    }
}
