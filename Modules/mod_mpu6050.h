/**
 * @file    mod_mpu6050.h
 * @brief   MPU6050 六轴模块：初始化自检 + 读原始数据 + 换算成物理量。
 *
 * 为什么先做这个：任务 02 要求「MPU6050 上电自校准和零飘抑制」，
 * 而自校准的前提是"能可靠读到原始值"。所以先把读到值这步做扎实。
 *
 * 分层：本文件只依赖 bsp_i2c.h，不出现 HAL。
 */
#ifndef MOD_MPU6050_H
#define MOD_MPU6050_H

#include <stdint.h>
#include "bsp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define MPU6050_ADDR        0x68u   /**< AD0 接地时为 0x68，接高为 0x69 */
#define MPU6050_WHO_AM_I    0x75u
#define MPU6050_EXPECT_ID   0x68u

/** 换算后的物理量 */
typedef struct {
    float ax_g;      /**< 加速度，单位 g */
    float ay_g;
    float az_g;
    float gx_dps;    /**< 角速度，单位 °/s */
    float gy_dps;
    float gz_dps;
    float temp_c;    /**< 芯片温度 */
} mpu6050_data_t;

/**
 * @brief 初始化：读 WHO_AM_I 校验、唤醒、设置量程。
 * @param bus   bsp_i2c_bus_e
 * @param addr  7 位地址（0x68 / 0x69）
 * @return BSP_ERR_NODEV = 没应答或 ID 不对（常见：没接上拉电阻）
 */
bsp_err_e mod_mpu6050_init(uint8_t bus, uint8_t addr);

/**
 * @brief 读一次数据并换算。
 * @note  阻塞读 14 字节，约几百微秒；高频采样请用 DMA 版本
 */
bsp_err_e mod_mpu6050_read(mpu6050_data_t *out, uint32_t to_ms);

/** @brief 换算函数（纯算术，便于单独验证） */
float mod_mpu6050_accel_to_g(int16_t raw);
float mod_mpu6050_gyro_to_dps(int16_t raw);
float mod_mpu6050_temp_to_c(int16_t raw);

#ifdef __cplusplus
}
#endif

#endif /* MOD_MPU6050_H */
