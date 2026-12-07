/**
 * @file    mod_mpu6050.c
 * @brief   MPU6050 驱动模块。所有总线操作只走 bsp_i2c_*，不碰 HAL。
 *
 * 寄存器速查：
 *   0x75 WHO_AM_I        读回 0x68
 *   0x6B PWR_MGMT_1      写 0x00 唤醒（默认是睡眠态！忘了这步读出来全 0）
 *   0x1C ACCEL_CONFIG    0x00 = ±2g（16384 LSB/g）
 *   0x1B GYRO_CONFIG     0x00 = ±250°/s（131 LSB/°/s）
 *   0x3B ACCEL_XOUT_H    连读 14 字节：ax ay az temp gx gy gz
 */
#include "mod_mpu6050.h"
#include "bsp_i2c.h"
#include "bsp_log.h"

#define LOG_TAG "MPU  "

#define REG_PWR_MGMT_1   0x6Bu
#define REG_GYRO_CONFIG  0x1Bu
#define REG_ACCEL_CONFIG 0x1Cu
#define REG_ACCEL_XOUT_H 0x3Bu

#define I2C_TO_MS 20u

/* 量程换算系数（与上面配置对应） */
#define ACCEL_LSB_PER_G   16384.0f
#define GYRO_LSB_PER_DPS  131.0f

static uint8_t s_bus  = 0xFFu;
static uint8_t s_addr = MPU6050_ADDR;

static bsp_err_e write_reg(uint8_t reg, uint8_t val)
{
    return bsp_i2c_write_reg(s_bus, s_addr, reg, &val, 1u, I2C_TO_MS);
}

static bsp_err_e read_regs(uint8_t reg, uint8_t *buf, uint16_t len)
{
    return bsp_i2c_read_reg(s_bus, s_addr, reg, buf, len, I2C_TO_MS);
}

float mod_mpu6050_accel_to_g(int16_t raw)
{
    return (float)raw / ACCEL_LSB_PER_G;
}

float mod_mpu6050_gyro_to_dps(int16_t raw)
{
    return (float)raw / GYRO_LSB_PER_DPS;
}

float mod_mpu6050_temp_to_c(int16_t raw)
{
    /* 数据手册：Temp = raw/340 + 36.53 */
    return (float)raw / 340.0f + 36.53f;
}

bsp_err_e mod_mpu6050_init(uint8_t bus, uint8_t addr)
{
    uint8_t   id = 0u;
    bsp_err_e ret;

    s_bus  = bus;
    s_addr = addr;

    ret = read_regs(MPU6050_WHO_AM_I, &id, 1u);
    if (ret != BSP_OK) {
        log_err("WHO_AM_I read failed: %s", bsp_err_str(ret));
        return ret;
    }
    if (id != MPU6050_EXPECT_ID) {
        log_err("unexpected WHO_AM_I 0x%02X (expect 0x%02X)", (unsigned)id,
                (unsigned)MPU6050_EXPECT_ID);
        return BSP_ERR_NODEV;
    }

    /* 唤醒：出厂默认处于 sleep，不写这步读出来全是 0 */
    ret = write_reg(REG_PWR_MGMT_1, 0x00u);
    if (ret != BSP_OK) { return ret; }

    /* 量程：±2g / ±250dps */
    ret = write_reg(REG_ACCEL_CONFIG, 0x00u);
    if (ret != BSP_OK) { return ret; }
    ret = write_reg(REG_GYRO_CONFIG, 0x00u);
    if (ret != BSP_OK) { return ret; }

    log_info("mpu6050 ready at 0x%02X", (unsigned)addr);
    return BSP_OK;
}

bsp_err_e mod_mpu6050_read(mpu6050_data_t *out, uint32_t to_ms)
{
    uint8_t   raw[14];
    int16_t   ax, ay, az, t, gx, gy, gz;
    bsp_err_e ret;

    (void)to_ms;
    if (out == 0)         { return BSP_ERR_PARAM; }
    if (s_bus == 0xFFu)   { return BSP_ERR_STATE; }

    ret = read_regs(REG_ACCEL_XOUT_H, raw, 14u);
    if (ret != BSP_OK) { return ret; }

    /* 大端：高字节在前 */
    ax = (int16_t)(((uint16_t)raw[0]  << 8) | raw[1]);
    ay = (int16_t)(((uint16_t)raw[2]  << 8) | raw[3]);
    az = (int16_t)(((uint16_t)raw[4]  << 8) | raw[5]);
    t  = (int16_t)(((uint16_t)raw[6]  << 8) | raw[7]);
    gx = (int16_t)(((uint16_t)raw[8]  << 8) | raw[9]);
    gy = (int16_t)(((uint16_t)raw[10] << 8) | raw[11]);
    gz = (int16_t)(((uint16_t)raw[12] << 8) | raw[13]);

    out->ax_g   = mod_mpu6050_accel_to_g(ax);
    out->ay_g   = mod_mpu6050_accel_to_g(ay);
    out->az_g   = mod_mpu6050_accel_to_g(az);
    out->gx_dps = mod_mpu6050_gyro_to_dps(gx);
    out->gy_dps = mod_mpu6050_gyro_to_dps(gy);
    out->gz_dps = mod_mpu6050_gyro_to_dps(gz);
    out->temp_c = mod_mpu6050_temp_to_c(t);

    return BSP_OK;
}
