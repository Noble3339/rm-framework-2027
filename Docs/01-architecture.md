# 01 · 架构说明

> 对应考核要求 1：分层架构。参考图出自考核题第 2 页
> （Applications → Modules & high-level algorithms → BSP & hardware level algorithms → STM32 HAL → LL → CMSIS）。
>
> 🖼 **一页纸架构图**：[`img/architecture.png`](img/architecture.png)（本文件末尾也嵌了，可直接发给别人看）

---

## 一、六层结构（自顶向下）

```
┌──────────────────────────────────────────────────────────────┐
│ Applications   业务层                                         │
│   app_main.c   初始化编排：时钟 → GPIO → 串口 → 时基 → 任务    │
│                任何一步失败用「闪码」报出来，不静默死循环      │
│   app_tasks.c  FreeRTOS 五个任务 + 2 队列 + 2 互斥量 + 钩子    │
└──────────────────────────┬───────────────────────────────────┘
                           │ 只许调 Modules
┌──────────────────────────▼───────────────────────────────────┐
│ Modules        设备层（一类硬件的高级抽象）                    │
│   mod_led          指示灯状态机（心跳 / 故障闪码）             │
│   mod_motor        电机速度环 PI + 限幅                        │
│   mod_motor_proto  电机协议拆包组包（纯逻辑，PC 上可测）       │
│   mod_mpu6050      IMU 读数与姿态                              │
└──────────────────────────┬───────────────────────────────────┘
                           │ 只许调 BSP 接口
┌──────────────────────────▼───────────────────────────────────┐
│ BSP · Interface   硬件无关接口（14 文件，**零 HAL 依赖**）      │
│   bsp_uart / bsp_can / bsp_i2c / bsp_gpio / bsp_tick          │
│   bsp_err（统一错误码） bsp_log（分级日志）                    │
│   bsp_ringbuf（环形缓冲） bsp_can_timing（位时序计算）         │
└──────────────────────────┬───────────────────────────────────┘
                           │ 只由 Driver 实现
┌──────────────────────────▼───────────────────────────────────┐
│ BSP · Driver      具体芯片实现（**唯一允许出现 HAL 的地方**）  │
│   bsp_uart_f1.c / bsp_can_f1.c / bsp_i2c_f1.c / bsp_gpio_f1.c │
│   bsp_tick_f1.c / bsp_hal_callback.c（HAL 弱回调唯一入口）     │
└──────────────────────────┬───────────────────────────────────┘
                           │ 靠 port 表拿引脚与时钟
┌──────────────────────────▼───────────────────────────────────┐
│ Port 表           型号适配（换芯片只改这里）                   │
│   bsp_port_f103c8.c（TIM4 时基 / PC13）                       │
│   bsp_port_f103ze.c（TIM6 时基 / PB5）                        │
└──────────────────────────┬───────────────────────────────────┘
                           │
┌──────────────────────────▼───────────────────────────────────┐
│ STM32 HAL / LL / CMSIS                                        │
└──────────────────────────────────────────────────────────────┘
```

---

## 二、依赖方向（只许单向）

```
Applications  →  Modules  →  BSP/Interface  →  BSP/Driver  →  HAL
```

**绝对禁止的反向依赖**（`check_layering.ps1` 会扫，写了就红）：

| 禁止 | 为什么 |
|---|---|
| Applications 里写 `HAL_GPIO_WritePin` | 换芯片就全废，也直接违反考核要求 1 |
| Modules 里写 `huart1.Instance` | 模块只该认 `bsp_uart_send()`，不认句柄 |
| BSP/Interface 里 include 任何 HAL 头 | 接口层一旦沾硬件，测试与移植性同时失效 |
| BSP 里写业务判断（"线偏左就左转"） | 业务变了要改驱动，驱动会被污染 |
| 下层 include 上层头文件 | 循环依赖，编译链会崩 |

---

## 三、BSP 内部为什么还要分两半（本项目的关键设计）

```
BSP/
├── Interface/   只定义"能力"，一个 HAL 头都不 include
└── Driver/
    ├── stm32f1xx/   具体实现（可用 HAL）
    └── port/        引脚与时钟表：ZET6 / C8T6 各一份
```

**这条设计直接兑成考核要求 5**：换型号时 `Interface/` 一行不动、`Modules/` 一行不动、
`Applications/` 一行不动，只改 `port/` 里的那张表 ——
`bsp_port_f103ze.c` 与 `bsp_port_f103c8.c` 的差异只有三处：

| 项 | ZET6 | C8T6 | 说明 |
|---|---|---|---|
| 1ms 时基 | TIM6 | **TIM4** | C8T6 没有 TIM6/TIM7 |
| 中断向量 | `TIM6_IRQHandler` | `TIM4_IRQHandler` | 跟着定时器走 |
| 板载 LED | PB5 | **PC13** | 低电平点亮 |

---

## 四、一次真实调用链

```
app_tasks.c control_task()            ← Applications（2ms 周期任务）
  └─ mod_motor_set_speed()            ← Modules
       └─ bsp_pwm_set(...)            ← BSP/Interface
            └─ HAL_TIM_PWM_Start()    ← BSP/Driver → HAL
```

**判断一段代码该放哪一层，问三个问题**：

1. 换个芯片还能用吗？→ 能 → Interface 及以上；不能 → Driver。
2. 换个设备（电机换型号）还成立吗？→ 成立 → Modules 及以上；不成立 → Modules。
3. 换成本次比赛以外的任务还有意义吗？→ 没有 → Applications。

---

## 五、FreeRTOS 落在哪一层

**在 Applications 内部**，不新增一层：

- `app_main.c` 负责"调度器启动之前"的一切（时钟、外设、日志绑定、时基）
- `app_tasks.c` 负责"调度器启动之后"的一切（任务、队列、互斥量、内核钩子）
- **为什么不让 Modules 里直接建任务**：任务划分属于"业务怎么切"，属于 Applications；
  Modules 保持"纯设备抽象"，这样它才能在裸机工程里被复用（本仓库两个目标共用同一份 Modules）

任务表与"为什么这样划分"见 [`05-task-design.md`](05-task-design.md)；
真机实测数据（栈水位 / 堆余量 / 两路时基对照）见 [`08-verification-summary.md`](08-verification-summary.md) §三。

---

## 六、图

![分层架构](img/architecture.png)
