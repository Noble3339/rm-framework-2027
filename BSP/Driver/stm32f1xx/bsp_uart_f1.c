/**
 * @file    bsp_uart_f1.c
 * @brief   STM32F1 系列串口驱动（USART + 中断接收环形缓冲）�? *
 * 支持三种工作方式（考核要求 3）：
 *   阻塞 `bsp_uart_send`       —�?简单可靠，会占�?CPU
 *   中断 `bsp_uart_send_it`    —�?立即返回，完成靠回调
 *   DMA  `bsp_uart_send_dma`   —�?数据由硬件搬，CPU 不参�? *
 * 接收采用"中断 + 内部环形缓冲"：中断里把每个字节推进缓冲，
 * 任务侧用 bsp_uart_rx_read() 非阻塞取，永远不会阻塞在串口上�? *
 * @note 业务代码不允许直接调用本文件的内部函数，只认 bsp_uart.h�? */
#include "bsp_uart.h"
#include "bsp_uart_priv.h"
#include "bsp_port.h"
#include "bsp_log.h"
#include "bsp_ringbuf.h"

#define LOG_TAG "UART"

#define BSP_UART_RX_BUFSZ 256u      /* 必须�?2 的幂 */

typedef struct {
    UART_HandleTypeDef *huart;
    bsp_uart_rx_cb_t    rx_cb;
    bsp_uart_tx_cb_t    tx_cb;
    volatile uint8_t    tx_busy;
    uint8_t             rx_byte;                    /* 逐字节中断接收的落脚�?*/
    uint8_t             rx_mem[BSP_UART_RX_BUFSZ];
    bsp_ringbuf_t       rx_rb;
    uint8_t             inited;
} uart_ctx_t;

static uart_ctx_t s_ctx[BSP_UART_MAX];

/* 串口端口 �?HAL 句柄。目�?port 表只提供 USART1，其余返�?NULL�?*/
static UART_HandleTypeDef *handle_of(uint8_t port)
{
    switch (port) {
    case BSP_UART_1: return g_bsp_port.log_huart;   /* USART1 = PA9/PA10 */
    default:         return 0;
    }
}

/* HAL 句柄 �?串口序号（中断回调里用） */
static int port_of(UART_HandleTypeDef *huart)
{
    uint8_t i;
    if (huart == 0) { return -1; }
    for (i = 0u; i < (uint8_t)BSP_UART_MAX; i++) {
        if (s_ctx[i].huart == huart) { return (int)i; }
    }
    return -1;
}

bsp_err_e bsp_uart_init(uint8_t port, const bsp_uart_cfg_t *cfg)
{
    uart_ctx_t *c;
    bsp_err_e   ret;

    if (port >= (uint8_t)BSP_UART_MAX || cfg == 0) { return BSP_ERR_PARAM; }

    c = &s_ctx[port];
    if (c->inited) { return BSP_ERR_STATE; }

    c->huart = handle_of(port);
    if (c->huart == 0) {
        log_err("port %u not mapped in port table", (unsigned)port);
        return BSP_ERR_PARAM;
    }

    /* 波特率由 CubeMX 生成时定好；这里只做一致性校验，不重复初始化硬件 */
    if (c->huart->Init.BaudRate != cfg->baudrate) {
        log_warn("configured %lu != cubemx %lu",
                 (unsigned long)cfg->baudrate,
                 (unsigned long)c->huart->Init.BaudRate);
    }

    ret = bsp_ringbuf_init(&c->rx_rb, c->rx_mem, BSP_UART_RX_BUFSZ);
    if (ret != BSP_OK) {
        log_err("ringbuf init failed: %s", bsp_err_str(ret));
        return ret;
    }

    c->rx_cb   = 0;
    c->tx_cb   = 0;
    c->tx_busy = 0u;
    c->inited  = 1u;

    log_info("uart%u ready @%lu", (unsigned)(port + 1u),
             (unsigned long)c->huart->Init.BaudRate);
    return BSP_OK;
}

bsp_err_e bsp_uart_deinit(uint8_t port)
{
    if (port >= (uint8_t)BSP_UART_MAX) { return BSP_ERR_PARAM; }
    if (!s_ctx[port].inited)           { return BSP_ERR_STATE; }

    (void)HAL_UART_Abort(s_ctx[port].huart);
    s_ctx[port].inited  = 0u;
    s_ctx[port].tx_busy = 0u;
    return BSP_OK;
}

/* ------------------------------------------------------------------ */
/* 发送：阻塞 / 中断 / DMA                                            */
/* ------------------------------------------------------------------ */

bsp_err_e bsp_uart_send(uint8_t port, const uint8_t *buf, uint16_t len, uint32_t to_ms)
{
    uart_ctx_t *c;

    if (port >= (uint8_t)BSP_UART_MAX || buf == 0 || len == 0u) { return BSP_ERR_PARAM; }
    c = &s_ctx[port];
    if (!c->inited) { return BSP_ERR_STATE; }

    {
        HAL_StatusTypeDef st = HAL_UART_Transmit(c->huart, (uint8_t *)buf, len, to_ms);
        if (st == HAL_BUSY)    { return BSP_ERR_BUSY; }    /* DMA/IT 正在发，别报成超�?*/
        if (st == HAL_TIMEOUT) { return BSP_ERR_TIMEOUT; }
        if (st != HAL_OK)      { return BSP_ERR_IO; }
    }
    return BSP_OK;
}

bsp_err_e bsp_uart_send_it(uint8_t port, const uint8_t *buf, uint16_t len)
{
    uart_ctx_t *c;

    if (port >= (uint8_t)BSP_UART_MAX || buf == 0 || len == 0u) { return BSP_ERR_PARAM; }
    c = &s_ctx[port];
    if (!c->inited)     { return BSP_ERR_STATE; }
    if (c->tx_busy)     { return BSP_ERR_BUSY; }

    c->tx_busy = 1u;
    if (HAL_UART_Transmit_IT(c->huart, (uint8_t *)buf, len) != HAL_OK) {
        c->tx_busy = 0u;
        return BSP_ERR_IO;
    }
    return BSP_OK;
}

bsp_err_e bsp_uart_send_dma(uint8_t port, const uint8_t *buf, uint16_t len)
{
    uart_ctx_t *c;

    if (port >= (uint8_t)BSP_UART_MAX || buf == 0 || len == 0u) { return BSP_ERR_PARAM; }
    c = &s_ctx[port];
    if (!c->inited)     { return BSP_ERR_STATE; }
    if (c->tx_busy)     { return BSP_ERR_BUSY; }

    /* DMA ͨ��û�� MSP �� LinkDMA ʱ�����Բ��ܽ� HAL_UART_Transmit_DMA��
     * ���ڲ���ֱ��д huart->hdmatx->XferCpltCallback���� hdmatx �� NULL
     * �� д�� 0x000000xx��F1 ����ε�ַ������ Flash���� ���ߴ��� �� HardFault��
     * 2026-12-10 ʵ��ȹ���RTOS Ŀ�����־���ϵ�͹��� HardFault��
     * ���� STATE�����ϲ㣨bsp_log_uart�����˵��������� ���� ��һ�㣬��������� */
    if (c->huart->hdmatx == 0) { return BSP_ERR_STATE; }

    c->tx_busy = 1u;
    if (HAL_UART_Transmit_DMA(c->huart, (uint8_t *)buf, len) != HAL_OK) {
        c->tx_busy = 0u;
        return BSP_ERR_IO;
    }
    return BSP_OK;
}

int bsp_uart_tx_busy(uint8_t port)
{
    if (port >= (uint8_t)BSP_UART_MAX) { return 0; }
    return (s_ctx[port].tx_busy != 0u) ? 1 : 0;
}

/* ------------------------------------------------------------------ */
/* 接收                                                               */
/* ------------------------------------------------------------------ */

bsp_err_e bsp_uart_recv(uint8_t port, uint8_t *buf, uint16_t len, uint32_t to_ms)
{
    uart_ctx_t *c;

    if (port >= (uint8_t)BSP_UART_MAX || buf == 0 || len == 0u) { return BSP_ERR_PARAM; }
    c = &s_ctx[port];
    if (!c->inited) { return BSP_ERR_STATE; }

    if (HAL_UART_Receive(c->huart, buf, len, to_ms) != HAL_OK) {
        return BSP_ERR_TIMEOUT;
    }
    return BSP_OK;
}

bsp_err_e bsp_uart_recv_it(uint8_t port, uint8_t *buf, uint16_t len)
{
    uart_ctx_t *c;

    if (port >= (uint8_t)BSP_UART_MAX || buf == 0 || len == 0u) { return BSP_ERR_PARAM; }
    c = &s_ctx[port];
    if (!c->inited) { return BSP_ERR_STATE; }

    if (HAL_UART_Receive_IT(c->huart, buf, len) != HAL_OK) { return BSP_ERR_IO; }
    return BSP_OK;
}

bsp_err_e bsp_uart_rx_start(uint8_t port)
{
    uart_ctx_t *c;

    if (port >= (uint8_t)BSP_UART_MAX) { return BSP_ERR_PARAM; }
    c = &s_ctx[port];
    if (!c->inited) { return BSP_ERR_STATE; }

    /* 先收 1 个字节，回调里再 arm 下一字节（典�?HAL 用法�?*/
    if (HAL_UART_Receive_IT(c->huart, &c->rx_byte, 1u) != HAL_OK) {
        log_err("rx start failed");
        return BSP_ERR_IO;
    }
    return BSP_OK;
}

uint16_t bsp_uart_rx_avail(uint8_t port)
{
    if (port >= (uint8_t)BSP_UART_MAX) { return 0u; }
    return bsp_ringbuf_count(&s_ctx[port].rx_rb);
}

uint16_t bsp_uart_rx_read(uint8_t port, uint8_t *buf, uint16_t len)
{
    if (port >= (uint8_t)BSP_UART_MAX || buf == 0) { return 0u; }
    return bsp_ringbuf_get(&s_ctx[port].rx_rb, buf, len);
}

/* ------------------------------------------------------------------ */
/* 回调注册                                                           */
/* ------------------------------------------------------------------ */

bsp_err_e bsp_uart_register_rx_cb(uint8_t port, bsp_uart_rx_cb_t cb)
{
    if (port >= (uint8_t)BSP_UART_MAX) { return BSP_ERR_PARAM; }
    s_ctx[port].rx_cb = cb;
    return BSP_OK;
}

bsp_err_e bsp_uart_register_tx_cb(uint8_t port, bsp_uart_tx_cb_t cb)
{
    if (port >= (uint8_t)BSP_UART_MAX) { return BSP_ERR_PARAM; }
    s_ctx[port].tx_cb = cb;
    return BSP_OK;
}

/* ------------------------------------------------------------------ */
/* �?bsp_hal_callback.c 用的内部入口（不在公共头文件暴露�?            */
/* ------------------------------------------------------------------ */

void bsp_uart_on_rx_complete(UART_HandleTypeDef *huart)
{
    int p = port_of(huart);
    uart_ctx_t *c;

    if (p < 0) { return; }
    c = &s_ctx[p];
    if (!c->inited) { return; }

    /* 1. 把刚收到的字节推进环形缓冲（满了就丢，绝不阻塞） */
    (void)bsp_ringbuf_putc(&c->rx_rb, c->rx_byte);

    /* 2. 用户回调（在中断上下文，回调里只许搬数据�?*/
    if (c->rx_cb) {
        c->rx_cb((uint8_t)p, &c->rx_byte, 1u);
    }

    /* 3. 重新 arm 下一字节 */
    (void)HAL_UART_Receive_IT(c->huart, &c->rx_byte, 1u);
}

void bsp_uart_on_tx_complete(UART_HandleTypeDef *huart)
{
    int p = port_of(huart);

    if (p < 0) { return; }
    s_ctx[p].tx_busy = 0u;
    if (s_ctx[p].tx_cb) {
        s_ctx[p].tx_cb((uint8_t)p);
    }
}

void bsp_uart_on_error(UART_HandleTypeDef *huart)
{
    int p = port_of(huart);
    uart_ctx_t *c;

    if (p < 0) { return; }
    c = &s_ctx[p];
    c->tx_busy = 0u;

    /* 出错后必须重�?arm，否则串口从此再也收不到数据（静默失效的经典来源�?*/
    if (c->inited) {
        (void)HAL_UART_Receive_IT(c->huart, &c->rx_byte, 1u);
    }
}
