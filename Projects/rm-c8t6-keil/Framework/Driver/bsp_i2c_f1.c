/**
 * @file    bsp_i2c_f1.c
 * @brief   STM32F1 的 I2C 驱动：寄存器读写（阻塞）+ DMA 读 + 总线扫描。
 *
 * 对应考核要求 3：每个外设至少支持两种方式。
 *   I2C 这里提供 **阻塞** 与 **DMA**：
 *   - 阻塞：上电自检、写配置寄存器（几十微秒，可接受）
 *   - DMA ：高频采样（IMU 每 5ms 一帧），不占控制周期
 *
 * 一个实际经验：I2C 卡死几乎都是因为
 *   ① 上拉电阻没接 / 阻值太大   ② 时序里 SCL 被从设备拉低不放（需要总线复位）
 * 所以本驱动所有阻塞调用都带超时，绝不无限等待。
 */
#include "bsp_i2c.h"
#include "bsp_i2c_priv.h"
#include "bsp_port.h"
#include "bsp_log.h"

#define LOG_TAG "I2C "

/* 单次 DMA 读记录：完成回调里要知道是谁的请求 */
typedef struct {
    uint8_t           bus;
    uint8_t           busy;
    bsp_i2c_done_cb_t cb;
} i2c_dma_ctx_t;

static i2c_dma_ctx_t s_dma[BSP_I2C_MAX];

static I2C_HandleTypeDef *handle_of(uint8_t bus)
{
    switch (bus) {
    case BSP_I2C_1: return g_bsp_port.i2c1_hi2c;
    default:        return 0;
    }
}

static int bus_of(I2C_HandleTypeDef *hi2c)
{
    if (hi2c == 0) { return -1; }
    if (hi2c == g_bsp_port.i2c1_hi2c) { return (int)BSP_I2C_1; }
    return -1;
}

bsp_err_e bsp_i2c_init(uint8_t bus, const bsp_i2c_cfg_t *cfg)
{
    I2C_HandleTypeDef *h;

    if (bus >= (uint8_t)BSP_I2C_MAX || cfg == 0) { return BSP_ERR_PARAM; }

    h = handle_of(bus);
    if (h == 0) {
        log_err("bus %u not mapped in port table", (unsigned)bus);
        return BSP_ERR_PARAM;
    }

    /* 实际速率由 CubeMX 配置决定，这里只做一致性提醒 */
    if (h->Init.ClockSpeed != cfg->speed_hz) {
        log_warn("configured %lu != cubemx %lu",
                 (unsigned long)cfg->speed_hz,
                 (unsigned long)h->Init.ClockSpeed);
    }

    s_dma[bus].bus  = bus;
    s_dma[bus].busy = 0u;
    s_dma[bus].cb   = 0;

    log_info("i2c%u ready @%lu", (unsigned)(bus + 1u), (unsigned long)cfg->speed_hz);
    return BSP_OK;
}

bsp_err_e bsp_i2c_deinit(uint8_t bus)
{
    if (bus >= (uint8_t)BSP_I2C_MAX) { return BSP_ERR_PARAM; }
    (void)HAL_I2C_DeInit(handle_of(bus));
    return BSP_OK;
}

/* ------------------------------------------------------------------ */
/* 阻塞读写                                                           */
/* ------------------------------------------------------------------ */

bsp_err_e bsp_i2c_write_reg(uint8_t bus, uint8_t dev_addr,
                            uint8_t reg, const uint8_t *data, uint16_t len,
                            uint32_t to_ms)
{
    I2C_HandleTypeDef *h;
    HAL_StatusTypeDef  st;

    if (bus >= (uint8_t)BSP_I2C_MAX || data == 0 || len == 0u) { return BSP_ERR_PARAM; }

    h = handle_of(bus);
    if (h == 0) { return BSP_ERR_PARAM; }

    st = HAL_I2C_Mem_Write(h, (uint16_t)dev_addr << 1,
                           (uint16_t)reg, I2C_MEMADD_SIZE_8BIT,
                           (uint8_t *)data, len, to_ms);
    if (st == HAL_BUSY)    { return BSP_ERR_BUSY; }
    if (st == HAL_TIMEOUT) { return BSP_ERR_TIMEOUT; }
    if (st != HAL_OK)      { return BSP_ERR_NODEV; }   /* 常见：地址没应答 */
    return BSP_OK;
}

bsp_err_e bsp_i2c_read_reg(uint8_t bus, uint8_t dev_addr,
                           uint8_t reg, uint8_t *buf, uint16_t len,
                           uint32_t to_ms)
{
    I2C_HandleTypeDef *h;
    HAL_StatusTypeDef  st;

    if (bus >= (uint8_t)BSP_I2C_MAX || buf == 0 || len == 0u) { return BSP_ERR_PARAM; }

    h = handle_of(bus);
    if (h == 0) { return BSP_ERR_PARAM; }

    st = HAL_I2C_Mem_Read(h, (uint16_t)dev_addr << 1,
                          (uint16_t)reg, I2C_MEMADD_SIZE_8BIT,
                          buf, len, to_ms);
    if (st == HAL_BUSY)    { return BSP_ERR_BUSY; }
    if (st == HAL_TIMEOUT) { return BSP_ERR_TIMEOUT; }
    if (st != HAL_OK)      { return BSP_ERR_NODEV; }
    return BSP_OK;
}

/* ------------------------------------------------------------------ */
/* DMA 读                                                             */
/* ------------------------------------------------------------------ */

bsp_err_e bsp_i2c_read_reg_dma(uint8_t bus, uint8_t dev_addr,
                               uint8_t reg, uint8_t *buf, uint16_t len,
                               bsp_i2c_done_cb_t cb)
{
    I2C_HandleTypeDef *h;

    if (bus >= (uint8_t)BSP_I2C_MAX || buf == 0 || len == 0u) { return BSP_ERR_PARAM; }

    h = handle_of(bus);
    if (h == 0) { return BSP_ERR_PARAM; }
    if (s_dma[bus].busy) { return BSP_ERR_BUSY; }

    s_dma[bus].busy = 1u;
    s_dma[bus].cb   = cb;

    if (HAL_I2C_Mem_Read_DMA(h, (uint16_t)dev_addr << 1,
                             (uint16_t)reg, I2C_MEMADD_SIZE_8BIT,
                             buf, len) != HAL_OK) {
        s_dma[bus].busy = 0u;
        return BSP_ERR_IO;
    }
    return BSP_OK;
}

/* ------------------------------------------------------------------ */
/* 总线扫描                                                           */
/* ------------------------------------------------------------------ */

bsp_err_e bsp_i2c_scan(uint8_t bus, uint8_t *addrs, uint8_t max,
                       uint8_t *found, uint32_t to_ms)
{
    I2C_HandleTypeDef *h;
    uint8_t  a;
    uint8_t  n = 0u;

    if (bus >= (uint8_t)BSP_I2C_MAX || addrs == 0 || found == 0 || max == 0u) {
        return BSP_ERR_PARAM;
    }

    h = handle_of(bus);
    if (h == 0) { return BSP_ERR_PARAM; }

    *found = 0u;

    /* 7 位地址范围 0x08~0x77（0x00~0x07 与 0x78~0x7F 是保留地址） */
    for (a = 0x08u; a <= 0x77u; a++) {
        if (HAL_I2C_IsDeviceReady(h, (uint16_t)a << 1, 2u, to_ms) == HAL_OK) {
            if (n < max) {
                addrs[n] = a;
                n++;
            }
        }
    }

    *found = n;
    if (n == 0u) {
        log_warn("scan: no device found (check pull-up resistors)");
    } else {
        log_info("scan: %u device(s) found", (unsigned)n);
    }
    return BSP_OK;
}

/* ------------------------------------------------------------------ */
/* 给 bsp_hal_callback.c 用的内部入口                                  */
/* ------------------------------------------------------------------ */

void bsp_i2c_on_dma_done(I2C_HandleTypeDef *hi2c, bsp_err_e result)
{
    int b = bus_of(hi2c);
    bsp_i2c_done_cb_t cb;

    if (b < 0) { return; }

    cb = s_dma[b].cb;
    s_dma[b].busy = 0u;
    s_dma[b].cb   = 0;

    if (cb) { cb((uint8_t)b, result); }
}
