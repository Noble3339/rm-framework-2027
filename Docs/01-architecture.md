# 01 · 架构说明

> 对应考核要求 1：分层架构。参考图出自考核题第 2 页（Applications → Modules & high-level algorithms → BSP & hardware level algorithms → STM32 HAL → LL → CMSIS）。

---

## 一、五层结构

```
┌─────────────────────────────────────────────────────────┐
│  Applications        业务：比赛要完成的任务              │
│  （app_chassis.c）   例：就位 → 找线 → 沿线走 → 停车     │
└───────────────────────────┬─────────────────────────────┘
                            │ 只能调 Modules
┌───────────────────────────▼─────────────────────────────┐
│  Modules             设备：一类硬件的高级抽象            │
│  （mod_motor.c）    例：电机（速度环）、IMU（姿态角）     │
│                      mod_ 前缀，只调 BSP 接口，不碰 HAL   │
└───────────────────────────┬─────────────────────────────┘
                            │ 只能调 BSP 接口
┌───────────────────────────▼─────────────────────────────┐
│  BSP & hardware level algorithms   板级：总线与定时器     │
│  （bsp_uart.c / bsp_can.c / bsp_i2c.c / bsp_tick.c）      │
│  bsp_ 前缀，是**唯一**允许出现 HAL 调用的业务代码层        │
└───────────────────────────┬─────────────────────────────┘
                            │
┌───────────────────────────▼─────────────────────────────┐
│  HAL / LL / CMSIS        ST 官方库 + 内核                │
└─────────────────────────────────────────────────────────┘
```

---

## 二、依赖方向（只许单向）

```
Applications  →  Modules  →  BSP/Interface  →  BSP/Driver  →  HAL
```

**绝对禁止的反向依赖：**

| 禁止 | 为什么 |
|---|---|
| Applications 里写 `HAL_GPIO_WritePin` | 换芯片就全废；也违反考核要求 |
| Modules 里写 `huart1.Instance` | 同上，模块应只认 `bsp_uart_send()` |
| BSP 里写业务判断（如"线偏左就左转"） | 业务变了要改驱动，驱动会被污染 |
| 下层 include 上层头文件 | 循环依赖，编译链会崩 |

---

## 三、BSP 内部再分两半（这是本项目的关键设计）

```
BSP/
├── Interface/     ← 硬件无关：只定义"能力"，不含任何 HAL 头文件
│   ├── bsp_uart.h
│   ├── bsp_can.h
│   ├── bsp_i2c.h
│   └── bsp_err.h / bsp_log.h
└── Driver/        ← 具体芯片：ZET6 / C8T6 各一份实现
    ├── stm32f1xx/
    │   ├── bsp_uart_f1.c
    │   ├── bsp_can_f1.c
    │   └── bsp_i2c_f1.c
    └── port/
        └── bsp_port_f103ze.c / bsp_port_f103c8.c   ← 只差这里
```

**好处（直接对应考核要求 5）**：换型号时，`Interface/` 一行不动，`Modules/` 一行不动，只改 `Driver/port/` 里的引脚与时钟表。

---

## 四、一次真实调用链（示例）

```
app_chassis_run()                     ← Applications
  └─ mod_imu_get_angle(&angle)        ← Modules
       └─ bsp_i2c_read_reg(...)       ← BSP/Interface
            └─ HAL_I2C_Mem_Read(...)  ← BSP/Driver → HAL
```

**判断代码放哪一层的三个问题：**

1. 这段代码换个芯片还能用吗？→ 能 → Interface 及以上；不能 → Driver。
2. 这段代码换个设备（电机换成另一种）还成立吗？→ 成立 → Modules 及以上；不成立 → Modules。
3. 这段代码换个比赛任务还有意义吗？→ 没有 → Applications。

---

## 五、待补（W7 填）

- FreeRTOS 任务划分：见 `Docs/05-task-design.md`
  - 任务清单（名称 / 优先级 / 周期 / 栈大小 / 通信方式）
  - **为什么这样划分**（这是考核给分点）
