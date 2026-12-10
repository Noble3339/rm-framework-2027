/**
 * @file    main.c
 * @brief   RM 框架 · C8T6 最小可跑工程
 *
 * 目标：让框架在 STM32F103C8T6 上**真的跑起来**，产出第一份真机证据：
 *   1. TIM4 提供 1ms 时基（C8T6 没有 TIM6，这是与 ZET6 的结构性差异）
 *   2. PC13 LED 以 1Hz 心跳闪烁（mod_led 模块驱动，不用裸 GPIO）
 *   3. 每 1 秒通过 USART1 输出一行 alive 日志（走 bsp_log → bsp_uart）
 *
 * 【2026-12-07 夜·加固】现象：下载成功但 LED 不闪。
 *   最可能的原因之一是 **HSE 8MHz 晶振不起振**（蓝色最小板常见），
 *   此时 HAL_RCC_OscConfig 返回错误 → Error_Handler() → while(1) → 灯永远不闪。
 *
 *   所以本次改为两级时钟：
 *     先试 HSE 72MHz；起振失败则**自动降级到 HSI 64MHz**，让程序照常跑。
 *   同时 TIM4 的预分频**按实际时钟现算**，两种时钟下 1ms 都准确。
 *
 *   这样"灯不闪"这个信息就变成了诊断依据：
 *     - 灯闪 → 板子好，时钟起来了（若是 HSI 说明晶振坏了，但程序能跑）
 *     - 灯不闪 → 不是时钟问题，去查 BOOT0 / 复位 / 板子
 */
#include "main.h"

#define LOG_TAG "APP"

/*
 * 排障开关：置 1 时不初始化串口与日志。
 *
 * 为什么需要它：板子没有 USB-TTL 时，日志只是"发进空气"，
 * 却可能在 HAL_UART_Transmit 里引入额外等待 —— 排障时先把它排除，
 * 只留"时钟 → GPIO → 时基 → 心跳"这条最短路径。
 * 定位完成后改回 0，日志就回来了。
 *
 * 现在加了 #ifndef：允许**按 Keil 目标**覆盖，不用改这个文件。
 *   rm-c8t6       目标：不定义 → 默认 1（排障模式，最短路径）
 *   rm-c8t6-rtos  目标：Define 里加 BSP_BRINGUP_NO_LOG=0（要日志做 RTOS 证据）
 * 为什么这样做：两个目标共用同一个 main.c，改宏不该靠"手工改源码再改回来"——
 * 那种操作一定会忘，而忘了的表现是"视频里没有日志"。
 */
#ifndef BSP_BRINGUP_NO_LOG
#define BSP_BRINGUP_NO_LOG   1
#endif

#include "bsp_err.h"
#include "bsp_log.h"
#include "bsp_log_uart.h"
#include "bsp_tick.h"
#include "bsp_gpio.h"
#include "bsp_uart.h"
#include "mod_led.h"

#if defined(BSP_RTOS)
#include "app_tasks.h"      /* 只有 RTOS 目标才链接任务层 */
#endif

/* ---------------- 句柄 ---------------- */
TIM_HandleTypeDef htim4;    /* 1ms 时基（C8T6 的 port 表指向它） */
UART_HandleTypeDef huart1;  /* 调试串口 PA9/PA10 */

/*
 * I2C1 / CAN1 句柄：**现在只定义 + 填 Instance，不做完整初始化**。
 *
 * 为什么必须定义：型号适配表 `BSP/Driver/port/bsp_port_f103c8.c` 里
 *   `.i2c1_hi2c = &hi2c1` / `.can1_hcan = &hcan1`
 * 不定义这两行，链接直接报 L6218E: Undefined symbol（2026-12-10 实测踩过）。
 *
 * 为什么不顺手初始化：完整初始化要配 GPIO（PB6/PB7、CAN 引脚）、外设时钟、
 * 位时序与滤波器 —— 属于"要接实物"的活，本板目前既没有 I2C 器件也没有 CAN 收发器。
 * **先填 Instance 而不是留着空指针**：这样"没 init 就调用"会变成 HAL 超时 →
 * 返回 BSP_ERR_IO，而不是解引用空指针直接 HardFault。
 * 真正的初始化放在 W5（接 MPU6050 / 电机时），届时补 HAL_I2C_MspInit / HAL_CAN_MspInit。
 */
I2C_HandleTypeDef hi2c1;
CAN_HandleTypeDef hcan1;

/*
 * 这个句柄本工程**不再使用**（时基从 TIM2 改成了 TIM4）。
 * 但 stm32f1xx_it.c 里保留着 CubeMX 生成的 TIM2_IRQHandler，
 * 它引用了 htim2 —— 不定义就会在链接阶段报 undefined symbol。
 * 所以保留这一行，并在此说明原因（比删掉中断入口更保守）。
 */
TIM_HandleTypeDef htim2;

/* 1 = 晶振没起来，正在用内部 HSI 跑 */
static uint8_t s_clk_fallback = 0u;

static void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_USART1_UART_Init(void);
static void MX_TIM4_Init(void);
void Error_Handler(void);

/**
 * @brief 启动自检闪灯（**不依赖任何中断、不依赖框架**）
 *
 * 为什么单独写这个：
 *   "灯不闪"这个现象太笼统了——可能是没进 main、可能是时钟没起来、
 *   可能是 TIM4 中断没进、也可能是 GPIO 配错。光看一颗不亮的灯，谁都没法判断。
 *
 *   所以在上电后立刻用**阻塞延时**闪几次，把 LED 变成一个"能说话的信号灯"：
 *     闪 1 次慢的（约 0.5 秒）：HSE 晶振正常，跑在 72MHz
 *     闪 2 次快的（约 0.25 秒）：HSE 没起来，已自动降级到 HSI 64MHz
 *     完全不闪：程序根本没跑到 main（复位/供电/启动文件问题）
 *     闪一下就停：程序卡在 HAL_Delay 里（SysTick 没工作）
 *
 * @note 用的是 HAL_Delay（SysTick 阻塞延时），所以它同时也验证了 SysTick 是否正常。
 * @param count  闪几次
 * @param on_ms  亮的时间
 * @param off_ms 灭的时间
 */
static void boot_beacon(uint8_t count, uint16_t on_ms, uint16_t off_ms)
{
    uint8_t i;

    for (i = 0u; i < count; i++)
    {
        HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_RESET);   /* 低电平点亮 */
        HAL_Delay(on_ms);
        HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET);
        HAL_Delay(off_ms);
    }
}

/**
 * @brief 故障闪码：闪 n 次 → 停 1 秒 → 无限重复
 *
 * 比"静默 while(1)"强得多：板子没有串口时，**灯就是唯一的报错通道**。
 * 只要看到它在有规律地重复，就说明程序活着、卡在某个已知的初始化步骤上。
 *
 * @param code 闪几下（对应 main() 里各步骤的错误编号）
 */
/**
 * @brief 进度闪码：把"程序走到第几步"直接闪出来
 *
 * 闪法：快速闪 N 次（每次 60ms，间隔 400ms），然后停 0.8 秒。
 * N 就是步骤编号，方便人用眼睛数。
 */
static void progress(uint8_t step)
{
    boot_beacon(step, 50u, 250u);
}

static void fail_beacon(uint8_t code)
{
    for (;;)
    {
        boot_beacon(code, 120u, 200u);
        HAL_Delay(1000u);
    }
}

/**
 * @brief TIM4 中断入口。
 * @note  这里只转给 HAL，HAL 再回调 HAL_TIM_PeriodElapsedCallback，
 *        由 bsp_hal_callback.c 转成 bsp_tick_inc()。
 */
void TIM4_IRQHandler(void)
{
    HAL_TIM_IRQHandler(&htim4);
}

int main(void)
{
    bsp_uart_cfg_t uart_cfg;
    uint32_t       last_tick;
    uint32_t       last_log;

    /* ---- CubeMX 生成的初始化 ---- */
    HAL_Init();
    SystemClock_Config();
    MX_GPIO_Init();
    MX_USART1_UART_Init();
    MX_TIM4_Init();

    /*
     * 句柄占位：只填 Instance，不做完整初始化（原因见文件开头 hi2c1 / hcan1 的注释）。
     * 现在填的好处：万一有代码在 bsp_i2c_init / bsp_can_init 之前就调用了驱动，
     * 结果是 HAL 超时 → 返回错误码；而不是解引用空指针 → HardFault。
     */
    hi2c1.Instance = I2C1;
    hcan1.Instance = CAN1;

    /* ---- 启动自检：先把"我活到这一步了"用灯说出来 ---- */
    if (s_clk_fallback) {
        boot_beacon(2u, 120u, 200u);   /* 两快闪：HSI 兜底 */
    } else {
        boot_beacon(1u, 400u, 300u);   /* 一慢闪：HSE 正常 */
    }

    /* ---- 框架初始化（顺序有讲究） ---- */
    /*
     * ⚠️ 这一行不能漏（2026-12-07 真机踩过）：
     *    bsp_gpio_write() 内部有"未初始化就拒绝执行"的保护，
     *    漏了 init 会导致之后所有写引脚都返回 BSP_ERR_STATE，
     *    表现就是 **灯死活不闪、但没有任何报错**。
     *
     * 下面每一步失败都用 fail_beacon(编号) 报出来，而不是静默卡死：
     *   1 闪 = GPIO 层初始化失败
     *   2 闪 = 串口初始化失败
     *   3 闪 = 日志绑定失败
     *   4 闪 = 时基（TIM4）启动失败
     */
    progress(1u);   /* 到达第 1 步：GPIO 初始化 */
    if (bsp_gpio_init() != BSP_OK) {
        fail_beacon(1u);
    }

    uart_cfg.baudrate = 115200u;

#if (BSP_BRINGUP_NO_LOG == 0)
    progress(2u);   /* 到达第 2 步：串口初始化 */
    if (bsp_uart_init((uint8_t)BSP_UART_1, &uart_cfg) != BSP_OK) {
        fail_beacon(2u);
    }
    progress(3u);   /* 到达第 3 步：日志绑定 */
    if (bsp_log_bind_uart() != BSP_OK) {
        fail_beacon(3u);
    }

    log_info("boot, board=%s", "F103C8");
    if (s_clk_fallback) {
        log_warn("HSE failed, fallback to HSI %lu Hz",
                 (unsigned long)HAL_RCC_GetHCLKFreq());
    } else {
        log_info("clock: HSE %lu Hz", (unsigned long)HAL_RCC_GetHCLKFreq());
    }
#else
    (void)uart_cfg;          /* 排障模式下不碰串口与日志 */
#endif

    progress(4u);   /* 到达第 4 步：时基启动 */
    if (bsp_tick_init() != BSP_OK) {                       /* 启动 TIM4，开始走时 */
        fail_beacon(4u);
    }

    /* ---- 第二级自检：等 1 秒，看 1ms 时基到底走没走 ----
     *   3 快闪 = TIM4 中断正常（tick 已涨到 ~1000）
     *   4 快闪 = TIM4 没进来（tick 仍是 0）→ 后面退化成原始心跳
     */
    HAL_Delay(500u);
    {
        /*
         * 时基自检（寄存器级）：
         *   不只看 tick，还要看 TIM4 的寄存器，把"不动"分成四层：
         *     5 = 一切正常
         *     7 = TIM4 根本没使能（CEN=0）→ HAL 启动失败
         *     8 = 使能了但没开更新中断（UIE=0）→ Start_IT 没生效
         *     6 = 在跑、中断也开着，但计数器不动（CNT 不变）→ 定时器时钟没进来
         *     9 = 计数器在动、中断开着，但 tick 不涨 → 中断没进 / 回调没被调用
         */
        uint32_t t1  = bsp_tick_ms();
        uint32_t c1  = TIM4->CNT;
        uint32_t cen = (TIM4->CR1  & TIM_CR1_CEN)  ? 1u : 0u;
        uint32_t uie = (TIM4->DIER & TIM_DIER_UIE) ? 1u : 0u;
        uint32_t c2;

        HAL_Delay(50u);
        c2 = TIM4->CNT;

        log_info("tick=%lu cen=%lu uie=%lu cnt=%lu->%lu",
                 (unsigned long)t1, (unsigned long)cen, (unsigned long)uie,
                 (unsigned long)c1, (unsigned long)c2);

        if (t1 >= 250u)    { boot_beacon(5u, 180u, 250u); }   /* 全好 */
        else if (!cen)     { boot_beacon(7u, 180u, 250u); }   /* 定时器没使能 */
        else if (!uie)     { boot_beacon(8u, 180u, 250u); }   /* 更新中断没开 */
        else if (c1 == c2) { boot_beacon(6u, 180u, 250u); }   /* 计数不动 */
        else               { boot_beacon(9u, 180u, 250u); }   /* 中断没进 */

        /*
         * 无论哪一档，后面都继续往"原始心跳"退化一次，
         * 保证板子上电后一定能看到灯在动 —— 否则没串口时无从判断死活。
         */
        if (t1 < 250u)
        {
            for (;;)
            {
                uint32_t last_raw = HAL_GetTick();
                while ((HAL_GetTick() - last_raw) < 500u) { }
                HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);
            }
        }
    }

    if (mod_led_init() != BSP_OK) {
        boot_beacon(6u, 100u, 150u);   /* 六快闪 = 指示灯初始化失败（多半是 GPIO 没 init） */
    }
    (void)mod_led_set_mode(MOD_LED_BLINK_SLOW);            /* 1Hz 心跳 */
    log_info("init done");

#if defined(BSP_RTOS)
    /*
     * ---------------- RTOS 路线 ----------------
     * 初始化已经全部在调度器启动之前做完（这是 FreeRTOS 的硬要求：
     * vTaskStartScheduler() 一旦调用就不返回，之后再想初始化外设就晚了）。
     *
     * app_tasks_start() 内部：建队列/互斥量 → 建 5 个任务 → vTaskStartScheduler()。
     * 正常情况**永远不返回**；一旦返回，只可能是堆不够（xTaskCreate 失败）。
     * 所以这里用 5 快闪兜底报错，而不是静默死掉。
     */
    (void)last_tick;
    (void)last_log;

    log_info("rtos: starting scheduler");
    (void)app_tasks_start();

    log_err("rtos: scheduler returned (heap too small?)");
    fail_beacon(5u);
#else
    /* ---- 主循环：不用 RTOS，先验证"框架能跑" ---- */
    last_tick = bsp_tick_ms();
    last_log  = bsp_tick_ms();

    while (1)
    {
        uint32_t now = bsp_tick_ms();

        mod_led_tick(now - last_tick);                     /* 推进指示灯状态机 */
        last_tick = now;

        if (bsp_tick_is_due(last_log + 1000u))             /* 每秒一行 */
        {
            last_log = now;
            log_info("alive %lu ms", (unsigned long)now);
        }

        HAL_Delay(10);
    }
#endif
}

/**
 * @brief 系统时钟：**两级方案**
 *
 *   第一级：HSE 8MHz × 9 = 72MHz（正常情况）
 *   第二级：HSE 起振失败 → HSI 8MHz/2 × 16 = 64MHz（晶振坏了也能跑）
 *
 * @note 为什么不用 Error_Handler：晶振虚焊/损坏在廉价最小板上很常见，
 *       一旦进死循环就再也看不到任何现象，排查成本极高。
 */
static void SystemClock_Config(void)
{
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
    HAL_StatusTypeDef  st;

    /* ---------- 第一级：HSE ---------- */
    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    RCC_OscInitStruct.HSEState       = RCC_HSE_ON;
    RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
    RCC_OscInitStruct.HSIState       = RCC_HSI_ON;
    RCC_OscInitStruct.PLL.PLLState   = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource  = RCC_PLLSOURCE_HSE;
    RCC_OscInitStruct.PLL.PLLMUL     = RCC_PLL_MUL9;       /* 8 × 9 = 72MHz */
    st = HAL_RCC_OscConfig(&RCC_OscInitStruct);

    if (st != HAL_OK)
    {
        /* ---------- 第二级：HSI 兜底 ---------- */
        s_clk_fallback = 1u;

        RCC_OscInitStruct.PLL.PLLState = RCC_PLL_OFF;      /* 先关 PLL 才能换源 */
        (void)HAL_RCC_OscConfig(&RCC_OscInitStruct);

        RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
        RCC_OscInitStruct.HSIState       = RCC_HSI_ON;
        RCC_OscInitStruct.PLL.PLLState   = RCC_PLL_ON;
        RCC_OscInitStruct.PLL.PLLSource  = RCC_PLLSOURCE_HSI_DIV2;
        RCC_OscInitStruct.PLL.PLLMUL     = RCC_PLL_MUL16;  /* 4 × 16 = 64MHz */
        if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
        {
            Error_Handler();      /* 连内部时钟都起不来，只能停 */
        }
    }

    RCC_ClkInitStruct.ClockType      = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
                                     | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    RCC_ClkInitStruct.SYSCLKSource   = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider  = RCC_SYSCLK_DIV1;
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;      /* APB1 分频，定时器时钟 ×2 */
    RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

    /* 72MHz 与 64MHz 都需要 2 个等待周期 */
    if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
    {
        Error_Handler();
    }
}

/**
 * @brief TIM4：1ms 时基
 *
 * @note 预分频**按实际时钟现算**，而不是写死 71。
 *       72MHz → 71；64MHz（HSI 兜底）→ 63。
 *       写死 71 的话，兜底时 1ms 会变成 1.125ms，心跳就慢 12%。
 */
static void MX_TIM4_Init(void)
{
    TIM_ClockConfigTypeDef  sClockSourceConfig = {0};
    TIM_MasterConfigTypeDef sMasterConfig      = {0};
    uint32_t                tim_hz;

    __HAL_RCC_TIM4_CLK_ENABLE();

    /* 定时器时钟 = PCLK1 × (APB1 分频是否为 1 ? 1 : 2) */
    tim_hz = HAL_RCC_GetPCLK1Freq();
    if ((RCC->CFGR & RCC_CFGR_PPRE1) != RCC_CFGR_PPRE1_DIV1)
    {
        tim_hz *= 2u;
    }

    htim4.Instance               = TIM4;
    htim4.Init.Prescaler         = (uint16_t)((tim_hz / 1000000u) - 1u);   /* → 1MHz */
    htim4.Init.CounterMode       = TIM_COUNTERMODE_UP;
    htim4.Init.Period            = 999;                                    /* 1000 次 = 1ms */
    htim4.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    htim4.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
    if (HAL_TIM_Base_Init(&htim4) != HAL_OK)
    {
        Error_Handler();
    }

    sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
    if (HAL_TIM_ConfigClockSource(&htim4, &sClockSourceConfig) != HAL_OK)
    {
        Error_Handler();
    }

    sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
    sMasterConfig.MasterSlaveMode     = TIM_MASTERSLAVEMODE_DISABLE;
    if (HAL_TIMEx_MasterConfigSynchronization(&htim4, &sMasterConfig) != HAL_OK)
    {
        Error_Handler();
    }

    HAL_NVIC_SetPriority(TIM4_IRQn, 2, 0);
    HAL_NVIC_EnableIRQ(TIM4_IRQn);
}

/**
 * @brief USART1：115200 8N1，PA9=TX / PA10=RX
 */
static void MX_USART1_UART_Init(void)
{
    huart1.Instance          = USART1;
    huart1.Init.BaudRate     = 115200;
    huart1.Init.WordLength   = UART_WORDLENGTH_8B;
    huart1.Init.StopBits     = UART_STOPBITS_1;
    huart1.Init.Parity       = UART_PARITY_NONE;
    huart1.Init.Mode         = UART_MODE_TX_RX;
    huart1.Init.HwFlowCtl    = UART_HWCONTROL_NONE;
    huart1.Init.OverSampling = UART_OVERSAMPLING_16;
    if (HAL_UART_Init(&huart1) != HAL_OK)
    {
        Error_Handler();
    }
}

/**
 * @brief GPIO：PC13 = 板载 LED（低电平点亮）
 */
static void MX_GPIO_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();

    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET);   /* 先熄灭 */

    GPIO_InitStruct.Pin   = GPIO_PIN_13;
    GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull  = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);
}

void Error_Handler(void)
{
    /*
     * 不再静默 while(1)：用 9 次闪码报"某个 HAL 初始化直接失败了"。
     * （板子没有串口时，灯是唯一的报错通道。）
     */
    __disable_irq();
    for (;;)
    {
        uint8_t i;
        for (i = 0u; i < 9u; i++)
        {
            HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_RESET);
            HAL_Delay(80u);
            HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET);
            HAL_Delay(120u);
        }
        HAL_Delay(1200u);
    }
}
