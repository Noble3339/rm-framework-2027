# BSP · 板级支持层

**这是整个框架的核心。** 也是唯一允许出现 `HAL_*` 调用的业务代码层。

---

## 目录结构

```
BSP/
├── Interface/          ← 硬件无关：只定义"能力"，不含任何 HAL 头文件
│   ├── bsp_err.h       统一错误码
│   ├── bsp_log.h       日志接口
│   ├── bsp_uart.h      串口
│   ├── bsp_can.h       CAN
│   ├── bsp_i2c.h       I2C
│   └── bsp_tick.h      1ms 时基
│
└── Driver/             ← 具体芯片：可以有 HAL
    ├── stm32f1xx/      通用 F1 实现（bsp_uart_f1.c / bsp_can_f1.c / bsp_i2c_f1.c）
    └── port/           各型号的引脚与时钟表
        ├── bsp_port_f103ze.c
        └── bsp_port_f103c8.c
```

---

## 硬规矩

| 规则 | 检查方法 |
|---|---|
| **`Interface/*.h` 里不许 `#include "stm32f1xx_hal.h"`** | `grep -r "stm32f1xx_hal" BSP/Interface/` 必须为空 |
| `Interface/` 里不许出现任何引脚号、外设句柄 | 同上 |
| `Driver/` 里不许出现业务判断 | 人工 review |
| 每个 `bsp_xxx_init()` 失败必须返回错误码并打 `log_err` | 见 `Docs/03-interfaces.md` 自查表 |

---

## 为什么这么分（回答考核要求 5）

考核要求"能在另一块不同型号 STM32 上最小移植"。

**如果引脚表写在 `bsp_uart.c` 里**，移植就要改业务代码；
**如果引脚表抽到 `port/` 目录**，移植只改一个文件，`git diff --stat` 一眼就能证明改动很小。

> 这就是 `Docs/04-porting.md` 里"验收标准"那条的由来——**改动量本身就是证据**。

---

## 当前进度

| 模块 | 阻塞 | 中断 | DMA | 状态 |
|---|---|---|---|---|
| `bsp_uart` | ⬜ | ⬜ | ⬜ | W2–W3 |
| `bsp_i2c` | ⬜ | ⬜ | ⬜ | W4 |
| `bsp_can` | ⬜ | ⬜ | — | W5 |
| `bsp_tick` | — | ⬜ | — | W1（TIM6，C8T6 换 TIM4） |
| `bsp_log` | ⬜ | — | — | W2 |
