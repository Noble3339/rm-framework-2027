# Modules · 模块层

**放什么**：一类**设备**的高级抽象。电机、IMU、舵机、云台、遥控接收机……

**判断标准**：换一块**同类型但不同型号**的硬件，只改这一层，不动 Applications。

**不许做什么**：
- ❌ 不许 include `stm32f1xx_hal.h`
- ❌ 不许出现引脚号、定时器编号、寄存器名
- ❌ 不许写"线偏左就左转"这类业务判断

**允许依赖**：`BSP/Interface/` 的头文件。

---

## 现有文件

| 文件 | 用途 | 状态 |
|---|---|---|
| `mod_motor_proto.c` | **大疆电调协议纯编解码**（大端、限幅、13 位角度） | 🟢 27 项断言全过 |
| `mod_motor.c` | 电机：4 路电流下发 + 反馈缓存（走 bsp_can） | 🟢 语法体检通过 |
| `mod_mpu6050.c` | MPU6050：WHO_AM_I 自检、唤醒、14 字节读取与换算 | 🟢 语法体检通过 |
| `mod_imu.c` | 姿态解算（互补滤波） | ⬜ W7 |
| `mod_led.c` | 状态指示 | ⬜ W7（需先加 bsp_gpio 接口） |

### 为什么把 `mod_motor_proto` 单独拆出来

协议拆包是"**字节序 + 位域 + 量纲**"三重易错点，但它本身是纯函数。
抽出来后就能在 PC 上测 —— **不用等电机到货**。

测试覆盖：限幅、大端、负数补码、13 位角度屏蔽、往返一致性、CAN ID → 序号。

---

## 示例：模块如何只认接口

```c
#include "bsp_i2c.h"
#include "mod_imu.h"
#define LOG_TAG "IMU "

static bsp_err_e mpu_read_who_am_i(uint8_t *id)
{
    /* 只认 bsp_i2c_read_reg，不认 HAL_I2C_Mem_Read */
    return bsp_i2c_read_reg(IMU_I2C_PORT, MPU_ADDR, 0x75, id, 1, 50);
}

bsp_err_e mod_imu_init(void)
{
    uint8_t id = 0;
    bsp_err_e ret = mpu_read_who_am_i(&id);
    if (ret != BSP_OK) {
        log_err("read WHO_AM_I failed: %s", bsp_err_str(ret));
        return ret;
    }
    if (id != 0x68) {
        log_err("unexpected id 0x%02X", id);
        return BSP_ERR_NODEV;
    }
    log_info("mpu6050 ok, id=0x%02X", id);
    return BSP_OK;
}
```

---

## 本层的加分点（考核要求 3）

模块内部**同时提供阻塞和中断/DMA 两套路径**，并注释说明什么时候用哪套：

```c
/* 轮询式：低频调试用，会阻塞 <=to_ms */
bsp_err_e mod_imu_read_blocking(float *pitch, uint32_t to_ms);

/* 中断/DMA 式：控制环里用，不阻塞，完成后回调 */
bsp_err_e mod_imu_read_async(mod_imu_done_cb_t cb);
```
