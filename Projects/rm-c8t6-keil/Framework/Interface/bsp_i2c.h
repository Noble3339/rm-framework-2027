/**
 * @file    bsp_i2c.h
 * @brief   I2C 统一接口。提供 阻塞 与 DMA 两种方式（考核要求 3）。
 *
 * 适用场景：
 *   阻塞：上电自检、读 WHO_AM_I、低频配置寄存器 —— 几十微秒，可接受
 *   DMA ：高频采样（如 IMU 每 5ms 一帧）—— 不能占住控制周期
 */
#ifndef BSP_I2C_H
#define BSP_I2C_H

#include <stdint.h>
#include "bsp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BSP_I2C_1 = 0,      /**< I2C1：PB6(SCL) / PB7(SDA) 默认引脚 */
    BSP_I2C_2,          /**< I2C2 */
    BSP_I2C_MAX
} bsp_i2c_bus_e;

typedef struct {
    uint32_t speed_hz;      /**< 100000 / 400000 */
} bsp_i2c_cfg_t;

/** DMA 读完成回调 */
typedef void (*bsp_i2c_done_cb_t)(uint8_t bus, bsp_err_e result);

bsp_err_e bsp_i2c_init(uint8_t bus, const bsp_i2c_cfg_t *cfg);
bsp_err_e bsp_i2c_deinit(uint8_t bus);

/* ---- 寄存器读写（阻塞） ---- */
bsp_err_e bsp_i2c_write_reg(uint8_t bus, uint8_t dev_addr,
                            uint8_t reg, const uint8_t *data, uint16_t len,
                            uint32_t to_ms);
bsp_err_e bsp_i2c_read_reg (uint8_t bus, uint8_t dev_addr,
                            uint8_t reg, uint8_t *buf, uint16_t len,
                            uint32_t to_ms);

/* ---- 寄存器读（DMA，完成回调通知） ---- */
bsp_err_e bsp_i2c_read_reg_dma(uint8_t bus, uint8_t dev_addr,
                               uint8_t reg, uint8_t *buf, uint16_t len,
                               bsp_i2c_done_cb_t cb);

/**
 * @brief 总线扫描：往 0x08~0x77 逐个发地址，收集应答的设备。
 * @param addrs   输出缓冲（至少 max 个字节）
 * @param found   实际找到的个数
 * @return BSP_OK 即使一个都没找到（found = 0）；参数错才返回错误
 */
bsp_err_e bsp_i2c_scan(uint8_t bus, uint8_t *addrs, uint8_t max,
                       uint8_t *found, uint32_t to_ms);

#ifdef __cplusplus
}
#endif

#endif /* BSP_I2C_H */
