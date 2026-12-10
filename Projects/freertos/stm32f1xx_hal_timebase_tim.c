/**
 * @file    stm32f1xx_hal_timebase_tim.c
 * @brief   把 **HAL 的 1ms 时基从 SysTick 换到 TIM3**。
 *
 * ============================ 为什么必须这么做 ============================
 *
 * FreeRTOS 要独占 SysTick（它靠 SysTick 做调度 tick）。
 * 而 HAL 的 HAL_Delay() / HAL_GetTick() / 各种超时判断**也依赖 SysTick**。
 *
 * 两者抢同一个中断的结果：
 *   - 要么 HAL 的 uwTick 不再增长 → 所有 HAL 超时立刻失效（HAL_BUSY/HAL_TIMEOUT 乱跳）
 *   - 要么 FreeRTOS 调度被打乱 → 任务卡死或 HardFault
 *
 * 官方推荐做法：**HAL 用 TIM3 做时基，SysTick 让给 FreeRTOS。**
 *
 * ============================ 为什么用 TIM3 ============================
 *
 *   TIM1  —— 高级定时器，留给 PWM
 *   TIM2  —— main.c 里已定义 htim2（stm32f1xx_it.c 引用了它），避开
 *   TIM4  —— 框架的 bsp_tick 时基
 *   TIM3  —— **空闲**，正好给 HAL 用
 *
 * ============================ 关于回调 ============================
 *
 * 注意：**本文件不定义 HAL_TIM_PeriodElapsedCallback**。
 * 那个弱函数已经被框架的 `bsp_hal_callback.c` 统一接管了（避免多个驱动各定义一份）。
 * 因此工程必须定义宏 **BSP_HAL_TIMEBASE_TIM3**，让框架在回调里认出 TIM3 并调用 HAL_IncTick()。
 */
#include "main.h"

/* 本文件私有句柄：故意不 extern，避免与 main.c 的 htim2 / 框架的 htim4 撞名 */
static TIM_HandleTypeDef s_hal_tim;

/**
 * @brief 取 APB1 上定时器的实际输入时钟（APB1 分频 ≠ 1 时 ×2）
 *
 * @note 不能直接写 *2：若 APB1 不分频，定时器时钟就等于 PCLK1，乘 2 会算错一倍。
 *       C8T6 工程里 APB1 是 /2（36MHz），所以定时器时钟 = 72MHz；
 *       但 HSI 兜底时 SYSCLK=64MHz，这里也能自动跟上。
 */
static uint32_t tim3_input_clock(void)
{
    uint32_t pclk1 = HAL_RCC_GetPCLK1Freq();

    if ((RCC->CFGR & RCC_CFGR_PPRE1) != RCC_CFGR_PPRE1_DIV1)
    {
        pclk1 *= 2u;
    }
    return pclk1;
}

/**
 * @brief HAL 时基初始化（覆盖 HAL 里的 weak 版本）
 * @param TickPriority HAL 计算出的 tick 中断优先级
 */
HAL_StatusTypeDef HAL_InitTick(uint32_t TickPriority)
{
    __HAL_RCC_TIM3_CLK_ENABLE();

    s_hal_tim.Instance               = TIM3;
    s_hal_tim.Init.Prescaler         = (uint32_t)((tim3_input_clock() / 1000000u) - 1u);  /* → 1MHz */
    s_hal_tim.Init.CounterMode       = TIM_COUNTERMODE_UP;
    s_hal_tim.Init.Period            = 999u;                                              /* 1000 次 = 1ms */
    s_hal_tim.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    s_hal_tim.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;

    if (HAL_TIM_Base_Init(&s_hal_tim) != HAL_OK)
    {
        return HAL_ERROR;
    }

    HAL_NVIC_SetPriority(TIM3_IRQn, TickPriority, 0);
    HAL_NVIC_EnableIRQ(TIM3_IRQn);

    if (HAL_TIM_Base_Start_IT(&s_hal_tim) != HAL_OK)
    {
        return HAL_ERROR;
    }

    uwTickPrio = TickPriority;
    return HAL_OK;
}

/**
 * @brief TIM3 中断入口（stm32f1xx_it.c 里没有它，所以定义在本文件）
 */
void TIM3_IRQHandler(void)
{
    HAL_TIM_IRQHandler(&s_hal_tim);
}

/**
 * @brief 挂起 HAL 时基（进低功耗前调用）
 */
void HAL_SuspendTick(void)
{
    HAL_TIM_Base_Stop_IT(&s_hal_tim);
}

/**
 * @brief 恢复 HAL 时基
 */
void HAL_ResumeTick(void)
{
    HAL_TIM_Base_Start_IT(&s_hal_tim);
}
