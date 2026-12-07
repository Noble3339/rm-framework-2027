/**
 * @file    app_main.c
 * @brief   最小可运行示例：初始化 → 心跳打印 → 串口回显。
 *
 * 这个文件是"框架跑起来"的证据：
 *   - 串口能出声（日志 sink 打通）
 *   - 时基在走（心跳每秒一次，且能看出准不准）
 *   - 中断接收在用（收到什么回什么）
 *
 * 注意：**业务层不出现任何 HAL 调用**，只认 bsp_* 接口。
 */
#include "app_main.h"

#include "bsp_tick.h"
#include "bsp_uart.h"
#include "bsp_i2c.h"
#include "bsp_log.h"
#include "bsp_port.h"
#include "bsp_log_uart.h"

#define LOG_TAG "APP "

#define HEARTBEAT_MS 1000u

bsp_err_e app_init(void)
{
    bsp_uart_cfg_t uart_cfg = { .baudrate = 115200u };
    bsp_i2c_cfg_t  i2c_cfg  = { .speed_hz = 400000u };
    bsp_err_e ret;

    /* 1. 串口必须先起来，否则后面所有日志都看不见 */
    ret = bsp_uart_init((uint8_t)BSP_UART_1, &uart_cfg);
    if (ret != BSP_OK) { return ret; }

    (void)bsp_log_bind_uart();

    /*
     * 注意：bsp_uart_init() 内部那条 "uart1 ready" 是**看不到**的 ——
     * 它发生在日志还没绑定串口之前。所以在绑定之后补一条，把关键信息补回来。
     * （这一点写进了 Docs/10 的上机手册，免得调试时以为串口没起来。）
     */
    log_info("boot, board=%s, uart=%lu", g_bsp_port.board_name,
             (unsigned long)g_bsp_port.log_huart->Init.BaudRate);

    /* 2. 时基：所有周期任务的前提 */
    ret = bsp_tick_init();
    if (ret != BSP_OK) {
        log_err("tick init failed: %s", bsp_err_str(ret));
        return ret;
    }

    /* 3. I2C 失败不致命（没接设备时扫描不到是正常的） */
    ret = bsp_i2c_init((uint8_t)BSP_I2C_1, &i2c_cfg);
    if (ret != BSP_OK) {
        log_warn("i2c init failed: %s", bsp_err_str(ret));
    }

    /* 4. 开中断接收：之后任务侧用 bsp_uart_rx_read 非阻塞取 */
    ret = bsp_uart_rx_start((uint8_t)BSP_UART_1);
    if (ret != BSP_OK) {
        log_warn("uart rx start failed: %s", bsp_err_str(ret));
    }

    log_info("init done");
    return BSP_OK;
}

void app_loop(void)
{
    static uint32_t next_hb = 0u;
    static uint32_t beat    = 0u;
    uint8_t  buf[32];
    uint16_t n;

    /* --- 心跳：每秒一条，顺便验证时基准不准 --- */
    if (bsp_tick_is_due(next_hb)) {
        next_hb = bsp_tick_ms() + HEARTBEAT_MS;
        beat++;
        log_info("alive %lu s, rx=%u", (unsigned long)beat,
                 (unsigned)bsp_uart_rx_avail((uint8_t)BSP_UART_1));
    }

    /* --- 串口回显：验证中断接收链路 --- */
    n = bsp_uart_rx_read((uint8_t)BSP_UART_1, buf, (uint16_t)sizeof(buf));
    if (n > 0u) {
        (void)bsp_uart_send((uint8_t)BSP_UART_1, buf, n, 20u);
    }
}
