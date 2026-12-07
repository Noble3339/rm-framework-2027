# 04 · 移植步骤（ZET6 ↔ C8T6）

> 对应考核要求 5：框架能在**另一块不同型号的 STM32** 上完成最小移植（至少跑通串口 + 一个定时器）。

---

## 一、两块板的基本差异

| 项 | **STM32F103ZET6**（主） | **STM32F103C8T6**（移植目标） |
|---|---|---|
| 封装 | LQFP144 | LQFP48 |
| Flash / RAM | 512 KB / 64 KB | 64 KB / 20 KB |
| 定时器 | TIM1–TIM8（含 TIM6/TIM7 基本定时器） | **只有 TIM1–TIM4（没有 TIM6）** |
| ADC | ADC1/2/3，21 通道 | ADC1/2，10 通道 |
| USART | USART1–3 + UART4/5 | USART1–3 |
| CAN | CAN1 | CAN1 |
| GPIO | 112 | 37 |
| 串口接线 | `ISP烧录` 口 CH340 → USART1 = PA9/PA10 | 需外接 USB-TTL → PA9/PA10 |

> ⚠️ **最容易翻车的一条**：C8T6 **没有 TIM6**。用 TIM6 做 1ms 时基的代码，搬到 C8T6 必须换成 **TIM4** 或其他空闲定时器。
> 所以 `bsp_tick` 的定时器编号必须**可配置**，不能写死。

---

## 二、移植只改这 3 处

```
BSP/Driver/port/
├── bsp_port_f103ze.c   ← ZET6：引脚表、定时器编号、时钟宏
└── bsp_port_f103c8.c   ← C8T6：同上
```

### ① 引脚与时钟表（`bsp_port_xxx.c`）

```c
const bsp_port_t g_bsp_port = {
    .uart1_tx_pin  = GPIO_PIN_9,     .uart1_tx_port = GPIOA,
    .uart1_rx_pin  = GPIO_PIN_10,    .uart1_rx_port = GPIOA,
    .tick_timer    = TIM6,           /* C8T6 改成 TIM4 */
    .tick_irqn     = TIM6_IRQn,      /* C8T6 改成 TIM4_IRQn */
    .tick_psc      = 71,
    .tick_arr      = 999,            /* 72MHz/(71+1)/(999+1) = 1kHz */
};
```

### ② 中断入口（向量名不同）

| 型号 | 1ms 时基中断函数 |
|---|---|
| ZET6（TIM6） | `void TIM6_IRQHandler(void)` |
| C8T6（TIM4） | `void TIM4_IRQHandler(void)` |
| C8T6（若用 TIM6，**不存在**） | —— |

### ③ 链接/启动文件

| 型号 | Startup 文件 | 器件选择 |
|---|---|---|
| ZET6 | `startup_stm32f103xe.s` | `STM32F103ZE` |
| C8T6 | `startup_stm32f103xb.s` | `STM32F103C8` |

---

## 三、移植检查清单（照这个逐条打勾）

- [ ] CubeMX 里的型号改成目标芯片（别只改 Keil 的 Device）
- [ ] 时钟树仍为 **HCLK = 72 MHz**（HSE 8MHz × 9）
- [ ] `bsp_port_xxx.c` 的引脚表、定时器编号对上
- [ ] 中断向量名对上（`TIM6_IRQHandler` vs `TIM4_IRQHandler`）
- [ ] `Interface/` 目录**一行未改**（改了说明抽象漏了）
- [ ] `Modules/` 目录**一行未改**
- [ ] `Applications/` 只改了"用哪个 port 文件"的编译开关
- [ ] 串口能打印：`[I][BSP ] tick=1000`
- [ ] 定时器准：10 秒内计数 ≈ 10000（偏差 < 1%）

---

## 四、验收标准（写进文档，评审会看）

| 指标 | 标准 | 记录方式 |
|---|---|---|
| 串口打印 | 115200，8N1，输出无乱码 | 录像 + 截图 |
| 1ms 时基精度 | 10 秒 / 10000 tick，误差 < 1% | 串口日志两行时间戳 |
| 移植改动量 | `git diff` 统计：只改 port 文件 + 工程配置 | `git diff --stat` 截图 |

> **"改动量"这条最有说服力**：评审一眼就能看出你的分层是否真的解耦。

---

## 五、待填（W8 完成）

- [ ] 实际移植耗时：____ 小时
- [ ] 遇到的问题与解决：____
- [ ] `git diff --stat` 结果截图存放位置：____

---

## 六、C8T6 工程的 CubeMX 逐项配置清单（照着点）

> 目的：把"移植"从"重配一遍"变成"对着清单勾"。做错一步的表现写在最后一列。

### 1. 新建工程

| 步骤 | 选项 | 做错的后果 |
|---|---|---|
| 器件 | `STM32F103C8Tx`（LQFP48） | 选了 ZE 会导致启动文件与 Flash 大小不符，链接失败 |
| Debug | **Serial Wire**（不是 JTAG） | 占掉 PA13–PA15、PB3、PB4，引脚不够用 |

### 2. 时钟树

| 项 | 值 |
|---|---|
| HSE | Crystal/Ceramic Resonator（8MHz） |
| PLLMul | **×9** |
| AHB / APB1 / APB2 | /1 、 /2 、 /1 |
| 结果 | **HCLK = 72MHz** |

> 检查点：CubeMX 右侧显示的 HCLK 必须是 72。**这一项错了，后面全部换算都偏。**

### 3. 时基定时器（**与 ZET6 唯一的结构性差异**）

| 项 | ZET6 | **C8T6** |
|---|---|---|
| 定时器 | TIM6 | **TIM4** |
| 中断号 | `TIM6_IRQn` | `TIM4_IRQn` |
| 中断函数 | `TIM6_IRQHandler` | `TIM4_IRQHandler` |
| Prescaler | 71 | 71 |
| Counter Period | 999 | 999 |

> ⚠️ **C8T6 没有 TIM6/TIM7**（中容量型号只有 TIM1–TIM4）。
> TIM4 若已用于编码器，就换 TIM2 或 TIM3 —— **但那样就得改 port 表，不能改接口。**

### 4. 外设勾选

| 外设 | 配置 | 备注 |
|---|---|---|
| USART1 | Asynchronous，115200，8N1，PA9/PA10 | 板上无 CH340，需外接 USB-TTL |
| I2C1 | Standard/Fast，400kHz，PB6/PB7 | 与 ZET6 相同 |
| CAN1 | 1Mbps，PA11(RX)/PA12(TX) | **需外接收发器（TJA1050 / SN65HVD230）** |
| GPIO | PC13 输出（LED） | PC13 驱动能力弱（3mA），别接大负载 |

### 5. 代码生成后要改的地方（只有两处）

| # | 改什么 | 位置 |
|---|---|---|
| 1 | 工程里加入 `bsp_port_f103c8.c`，**移除** `bsp_port_f103ze.c` | Keil 的 Group |
| 2 | 引脚映射表核对（`g_bsp_pin_map`） | 已在 `bsp_port_f103c8.c` 里写好 |

**其余代码一行不改** —— 这就是验收时 `git diff --stat` 要证明的东西。

### 6. 移植成功的判定

| 判定项 | 标准 |
|---|---|
| 串口有输出 | `[I][APP ] boot, board=F103C8` |
| 时基准 | 10 秒内 `alive` 涨 10 次（±1） |
| 改动量 | `git diff --stat` 只显示 2 个文件 |
