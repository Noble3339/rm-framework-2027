/**
 * @file    bsp_uart.h
 * @brief   串口统一接口 —— 阻塞 / 中断 / DMA 三种方式（考核要求 3）。
 *
 * 三套 API 签名一致，只是后缀不同：
 *   无后缀 = 阻塞（有超时参数，会等）
 *   _it    = 中断（立即返回 BSP_ERR_BUSY 或 BSP_OK，完成靠回调）
 *   _dma   = DMA （同上，但数据由硬件搬运，CPU 不参与）
 *
 * 适用场景（写进文档，考核给分点）：
 *   阻塞：初始化自检、低频调试打印 —— 简单，但会占住 CPU，绝不能用在高频控制环里
 *   中断：命令接收 —— 逐字节到达，天然事件驱动
 *   DMA ：大数据块发送（如整帧日志、图像行）—— 不占 CPU，但要注意缓冲生命周期
 */
#ifndef BSP_UART_H
#define BSP_UART_H

#include <stdint.h>
#include "bsp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BSP_UART_1 = 0,     /**< USART1：PA9(TX) / PA10(RX) —— 调试口 */
    BSP_UART_2,         /**< USART2 */
    BSP_UART_3,         /**< USART3 */
    BSP_UART_MAX
} bsp_uart_port_e;

typedef struct {
    uint32_t baudrate;      /**< 常用 115200 */
} bsp_uart_cfg_t;

/** 接收完成回调：data 指向驱动内部缓冲，回调返回后可能被覆盖，需自行拷贝 */
typedef void (*bsp_uart_rx_cb_t)(uint8_t port, const uint8_t *data, uint16_t len);

/** 发送完成回调（IT/DMA 用） */
typedef void (*bsp_uart_tx_cb_t)(uint8_t port);

bsp_err_e bsp_uart_init(uint8_t port, const bsp_uart_cfg_t *cfg);
bsp_err_e bsp_uart_deinit(uint8_t port);

/* ---- 发送：三种方式 ---- */
bsp_err_e bsp_uart_send    (uint8_t port, const uint8_t *buf, uint16_t len, uint32_t to_ms);
bsp_err_e bsp_uart_send_it (uint8_t port, const uint8_t *buf, uint16_t len);
bsp_err_e bsp_uart_send_dma(uint8_t port, const uint8_t *buf, uint16_t len);

/* ---- 接收 ---- */
bsp_err_e bsp_uart_recv    (uint8_t port, uint8_t *buf, uint16_t len, uint32_t to_ms);
bsp_err_e bsp_uart_recv_it (uint8_t port, uint8_t *buf, uint16_t len);

/* ---- 中断接收 + 内部环形缓冲（推荐用于命令解析） ----
 *
 * 这是本框架对"中断接收"的正式形态：
 *   驱动在中断里逐字节存入内部环形缓冲，任务侧用 bsp_uart_rx_read() 非阻塞取。
 *   优点：任何时刻来的字节都不会丢，任务侧永远不会阻塞在串口上。
 */
bsp_err_e bsp_uart_rx_start(uint8_t port);                            /**< 启动逐字节接收 */
uint16_t  bsp_uart_rx_avail(uint8_t port);                            /**< 缓冲中可读字节数 */
uint16_t  bsp_uart_rx_read (uint8_t port, uint8_t *buf, uint16_t len); /**< 非阻塞读，返回实读字节数 */

/* ---- 回调注册（代替全局 HAL_UART_RxCpltCallback，避免多串口抢一个入口） ---- */
bsp_err_e bsp_uart_register_rx_cb(uint8_t port, bsp_uart_rx_cb_t cb);
bsp_err_e bsp_uart_register_tx_cb(uint8_t port, bsp_uart_tx_cb_t cb);

/** @brief 发送是否还在进行（IT/DMA 场景查询用） */
int bsp_uart_tx_busy(uint8_t port);

#ifdef __cplusplus
}
#endif

#endif /* BSP_UART_H */
