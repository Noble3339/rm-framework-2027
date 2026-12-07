# Applications · 业务层

**放什么**：这台机器要完成的**任务**。换一个比赛任务就要重写的部分。

**不许做什么**：
- ❌ 不许 include `stm32f1xx_hal.h`
- ❌ 不许直接调 `HAL_*` 函数
- ❌ 不许直接操作寄存器

**允许依赖**：`Modules/` 的头文件、`BSP/Interface/` 的头文件。

---

## 现有文件

| 文件 | 用途 | 状态 |
|---|---|---|
| `app_main.c` | 系统入口：初始化 → 建任务 → 启动调度器 | ⬜ W7 |
| `app_chassis.c` | 底盘业务：就位 / 巡线 / 停车 | ⬜ W10 |
| `app_debug.c` | 串口下发参数（在线调参） | ⬜ W9 |

---

## 示例：一个合格的业务函数长这样

```c
#include "mod_motor.h"
#include "bsp_log.h"
#define LOG_TAG "APP "

bsp_err_e app_chassis_init(void)
{
    bsp_err_e ret = mod_motor_init();
    if (ret != BSP_OK) {
        log_err("motor init failed: %s", bsp_err_str(ret));
        return ret;
    }
    log_info("chassis init ok");
    return BSP_OK;
}
```

**注意**：它不知道电机接在哪个引脚、用的是哪个定时器。**这就是分层。**
