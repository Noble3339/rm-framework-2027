# Projects · 可直接编译的 Keil 工程

> 这里放**能直接打开、直接编译、直接下载**的工程。
> 目的是让评审不必"照着文档重建工程"，**clone 下来双击就能 Build**。

---

## rm-c8t6-keil · STM32F103C8T6 最小可跑工程

### 打开

```
Projects\rm-c8t6-keil\MDK-ARM\rm-c8t6.uvprojx
```

| 项 | 值 |
|---|---|
| Device | `STM32F103C8` |
| 工程名 | `rm-c8t6` |
| 下载器 | CMSIS-DAP / ST-Link 均可（SWD） |

### 它跑什么

```
TIM4 中断（1ms） → HAL_TIM_PeriodElapsedCallback → bsp_tick_inc()
主循环 → mod_led_tick()（PC13 1Hz 心跳）
        → 每 1000ms：log_info("alive ...") → USART1 115200
```

### 目录

```
rm-c8t6-keil/
├── Core/           CubeMX 生成（main.c 里接入了框架）
├── Framework/      ← 与仓库 BSP/ Modules/ 同源，原样拷入
│   ├── Interface/  bsp_err / bsp_log / bsp_tick / bsp_ringbuf / bsp_can_timing
│   ├── Driver/     bsp_*_f1.c（stm32f1xx 的具体实现）
│   ├── Port/       bsp_port.h + bsp_port_f103c8.c  ← **移植只改这里**
│   └── Modules/    mod_led.c
├── Drivers/        STM32F1 HAL + CMSIS（只保留 C8T6 用得到的器件头）
├── MDK-ARM/        rm-c8t6.uvprojx / .uvoptx / startup
└── rm-c8t6.ioc     CubeMX 工程文件（要改外设时用它重新生成）
```

### 编译结果（2026-12-07 实测）

```
Total RO  Size (Code + RO Data)           16040  ( 15.66kB)
Total RW  Size (RW Data + ZI Data)         2896  (  2.83kB)
Total ROM Size                            16056  ( 15.68kB)
```

`.map` 里可查到 `bsp_tick_inc` / `bsp_uart_init` / `bsp_log_output` /
`mod_led_tick` / `g_bsp_port` / `TIM4_IRQHandler` —— 框架代码确实被链接进了固件。

### 两级时钟（防"晶振坏了就死机"）

```
第一级：HSE 8MHz × 9  = 72MHz
   ↓ 起振失败
第二级：HSI 8MHz/2 ×16 = 64MHz   ← 内部 RC，不依赖晶振
```

TIM4 预分频按实际时钟现算（72MHz→71，64MHz→63），两种情况下 1ms 都准确。
**串口会打印实际用的是哪一档**，可作为晶振好坏的判据。

---

## 与 ZET6 工程的差异（这就是"移植"要证明的东西）

| 项 | ZET6 | C8T6 |
|---|---|---|
| 时基定时器 | TIM6 | **TIM4** |
| 中断向量 | `TIM6_IRQn` | `TIM4_IRQn` |
| 板载 LED | PB5 | **PC13** |
| port 表 | `bsp_port_f103ze.c` | **`bsp_port_f103c8.c`** |

**Interface 层、Modules 层、绝大多数 Driver 一行未改。**

---

## 为什么不把 MDK 编译产物一起提交

`.gitignore` 已排除 `*.hex / *.axf / *.map / *.o / Objects/ / Listings/`。

**编译产物可以由源码重建，提交它们只会让 diff 变成噪音。**

---

## freertos/ · FreeRTOS 集成所需的两个文件

```
Projects/freertos/
├── FreeRTOSConfig.h               四个任务的优先级/栈/堆都调好了
└── stm32f1xx_hal_timebase_tim.c   把 HAL 时基从 SysTick 换到 TIM3
```

**为什么要换**：FreeRTOS 独占 SysTick，HAL 也依赖 SysTick —— 必须分开。
详细步骤见 [../Docs/11-freertos-integration.md](../Docs/11-freertos-integration.md)。
