# 02 · 目录说明

> 对应考核提交物：开发文档需含「目录说明」。

---

## 完整目录树

```
rm-framework-2027/
├── Applications/            业务层
│   ├── app_main.c           系统入口：初始化 → 建任务 → 启动调度器
│   ├── app_chassis.c/.h     底盘业务（本次考核主要演示对象）
│   └── app_debug.c/.h       调试命令解析（串口下发参数）
│
├── Modules/                 模块层
│   ├── mod_motor.c/.h       电机：速度环 PI + 正反转 + 限幅
│   ├── mod_imu.c/.h         IMU：原始数据 → 姿态角
│   └── mod_led.c/.h         LED 指示（心跳灯）
│
├── BSP/                     板级层
│   ├── Interface/           硬件无关接口（**本项目核心**）
│   │   ├── bsp_err.h        统一错误码
│   │   ├── bsp_log.h        日志接口
│   │   ├── bsp_uart.h       串口
│   │   ├── bsp_can.h        CAN
│   │   ├── bsp_i2c.h        I2C
│   │   └── bsp_tick.h       1ms 时基
│   ├── Driver/              具体实现
│   │   ├── stm32f1xx/       HAL 相关实现（bsp_uart_f1.c 等）
│   │   └── port/            各型号的引脚/时钟表（移植只改这里）
│   └── README.md
│
├── Docs/                    开发文档
│   ├── README.md            文档索引
│   ├── 01-architecture.md   架构图 + 分层规则
│   ├── 02-directory.md      本文件
│   ├── 03-interfaces.md     接口说明（API / 错误码 / 日志）
│   ├── 04-porting.md        移植步骤（ZET6 ↔ C8T6）
│   ├── 05-task-design.md    FreeRTOS 任务设计（W7）
│   ├── 06-test-report.md    指标与现象记录（W10）
│   ├── ai-sessions/         与 AI Agent 的对话记录（考核要求）
│   └── weekly/              每周复盘（W1…W11）
│
├── .gitignore
└── README.md
```

---

## 命名规范（写代码前先记这四条）

| 层 | 文件前缀 | 函数前缀 | 例 |
|---|---|---|---|
| Applications | `app_` | `app_` | `app_chassis_init()` |
| Modules | `mod_` | `mod_` | `mod_motor_set_speed()` |
| BSP/Interface | `bsp_` | `bsp_` | `bsp_uart_send()` |
| BSP/Driver | `bsp_*_f1.c` | 同上 | `bsp_uart_send()` 的实现 |

**结构体**：`_t` 结尾（`bsp_uart_cfg_t`）　**枚举**：`_e` 结尾（`bsp_err_e`）　**宏**：全大写

---

## 三条纪律

1. **每个 `.c` 配一个同名 `.h`**，不许在 `.c` 里 include 别人的 `.c`。
2. **头文件只放声明**，变量定义一律放 `.c`；头文件里用 `extern` 声明。
3. **每个模块自带 `xxx_init()` 和 `xxx_deinit()`**，初始化和释放成对出现。

---

## 与 Keil 工程的关系

Keil 里按目录建 Group：

```
├── Application   ← Applications/*.c
├── Modules       ← Modules/*.c
├── BSP_Interface ← （只有头文件，不参与编译）
├── BSP_Driver    ← BSP/Driver/**.c
└── STM32_Lib     ← HAL 驱动
```

> ⚠️ `.gitignore` 已经忽略 `Objects/`、`Listings/`、`*.axf`、`*.hex`。**别把这些提交进去**，评审看到一堆编译产物会直接扣印象分。
