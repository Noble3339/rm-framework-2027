# 02 · 目录说明

> 对应考核提交物：开发文档需含「目录说明」。

---

## 完整目录树

```
rm-framework-2027/
├── Applications/                业务层
│   ├── app_main.c/.h            系统初始化编排（顺序有讲究，失败用闪码报错）
│   └── app_tasks.c/.h           FreeRTOS 五个任务 + 队列/互斥量 + 内核钩子
│
├── Modules/                     模块层（依赖 Interface，不碰 HAL）
│   ├── mod_led.c/.h             心跳灯 / 状态码闪烁（累加式状态机）
│   ├── mod_motor.c/.h           电机：速度环 PI + 限幅
│   ├── mod_motor_proto.c/.h     电机协议拆包/组包（纯逻辑，可在 PC 上跑）
│   └── mod_mpu6050.c/.h         IMU 读数与姿态
│
├── BSP/                         板级层
│   ├── Interface/               硬件无关接口（**本项目核心：14 个文件零硬件依赖**）
│   │   ├── bsp_err.h/.c         统一错误码
│   │   ├── bsp_log.h/.c         日志（分级 + sink 可换）
│   │   ├── bsp_uart.h           UART
│   │   ├── bsp_can.h            CAN
│   │   ├── bsp_i2c.h            I2C
│   │   ├── bsp_gpio.h           GPIO
│   │   ├── bsp_tick.h/.c        1ms 时基
│   │   ├── bsp_ringbuf.h/.c     环形缓冲
│   │   └── bsp_can_timing.h/.c  CAN 位时序计算（纯逻辑）
│   ├── Driver/                  具体实现
│   │   ├── stm32f1xx/           HAL 相关（bsp_uart_f1.c 等）+ HAL 回调统一入口
│   │   └── port/                各型号引脚/时钟表（移植只改这里）
│   │       ├── bsp_port_f103c8.c   ← C8T6
│   │       └── bsp_port_f103ze.c   ← ZET6
│   └── README.md
│
├── FreeRTOS/                    FreeRTOS 内核 V10.5.1（第三方，裁剪入库，见其 README）
│   ├── tasks.c queue.c list.c timers.c
│   ├── include/*.h
│   └── portable/GCC/ARM_CM3/    Cortex-M3 移植层（ARMCLANG 用 GCC 版）
│
├── Projects/
│   ├── rm-c8t6-keil/            Keil 工程（C8T6）
│   │   ├── MDK-ARM/
│   │   │   ├── rm-c8t6.uvprojx       裸机目标（最短启动路径）
│   │   │   └── rm-c8t6-rtos.uvprojx  RTOS 目标（五个任务）
│   │   ├── Core/                main.c / it.c / msp.c
│   │   └── Framework/           与 BSP、Modules 同名的镜像（Keil 相对路径用）
│   └── freertos/                FreeRTOSConfig.h + TIM3 时基实现
│
├── Tests/host/                  PC 端验证（8 套单测 + 8 道检查脚本）
│   ├── build.ps1                编译并运行全部单元测试
│   ├── check_*.ps1              各道检查
│   └── stubs/                   HAL / FreeRTOS 的最小桩（只验证语法与类型）
│
├── Docs/                        开发文档
│   ├── README.md                文档索引
│   ├── 01-architecture.md       架构图 + 分层规则
│   ├── 02-directory.md          本文件
│   ├── 03-interfaces.md         接口说明（API / 错误码 / 日志）
│   ├── 04-porting.md            移植步骤（ZET6 ↔ C8T6）
│   ├── 05-task-design.md        FreeRTOS 任务设计与取舍理由
│   ├── 06-test-report.md        指标与现象记录
│   ├── 07-demo-script.md        演示视频分镜
│   ├── 08-verification-summary.md  验收汇总
│   ├── 09-submission-checklist.md  提交清单
│   ├── 10-bringup-manual.md     上机手册（含"灯不闪四步定位"）
│   ├── 11-freertos-integration.md  FreeRTOS 集成与验证
│   ├── ai-sessions/             与 AI Agent 的对话记录（考核要求）
│   └── weekly/                  每周复盘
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

**两个工程文件，一个文件一个目标**（原因见 `Docs/11` §二：同一工程多目标时，命令行 `-b -t` 会串味）：

| 工程文件 | 目标 | 布局 |
|---|---|---|
| `rm-c8t6.uvprojx` | `rm-c8t6` | 裸机：Core / Drivers / Framework |
| `rm-c8t6-rtos.uvprojx` | `rm-c8t6-rtos` | 上面那些 + Application/RTOS、FreeRTOS/Kernel、FreeRTOS/Port |

Group 与目录的对应：

```
├── Application/MDK-ARM   ← startup_stm32f103xb.s
├── Application/User/Core ← Core/Src/*.c（main.c / it.c / msp.c）
├── Application/RTOS      ← Applications/app_tasks.c + Projects/freertos/*.c（仅 RTOS 目标）
├── Drivers/...           ← HAL
├── Framework             ← Projects/rm-c8t6-keil/Framework/**.c
├── FreeRTOS/Kernel       ← FreeRTOS/tasks.c 等（仅 RTOS 目标）
└── FreeRTOS/Port         ← FreeRTOS/portable/...（仅 RTOS 目标）
```

> ⚠️ `Projects/rm-c8t6-keil/Framework/` 是 `BSP/` 与 `Modules/` 的**镜像副本**（Keil 用相对路径引用它）。
> 改了 `BSP/` 里的文件，**必须同步这份镜像**，否则 Keil 编译的还是旧代码：
>
> ```powershell
> cd D:\deepseek\rm-2027\rm-framework-2027
> robocopy BSP\Interface Projects\rm-c8t6-keil\Framework\Interface /MIR
> robocopy BSP\Driver    Projects\rm-c8t6-keil\Framework\Driver    /MIR
> robocopy Modules       Projects\rm-c8t6-keil\Framework\Modules   /MIR
> ```
>
> 这是已知的重复，属于"Keil 相对路径 + 镜像副本"的妥协；能接受它，是因为镜像只需要读、不需要维护逻辑。

> ⚠️ `.gitignore` 已经忽略 `Objects/`、`Listings/`、`*.axf`、`*.hex`。**别把这些提交进去**，评审看到一堆编译产物会直接扣印象分。
