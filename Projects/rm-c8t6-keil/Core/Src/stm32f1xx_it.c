/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    stm32f1xx_it.c
  * @brief   Interrupt Service Routines.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "stm32f1xx_it.h"
/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN TD */

/* USER CODE END TD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/* External variables --------------------------------------------------------*/
extern TIM_HandleTypeDef htim2;
/* USER CODE BEGIN EV */

/* USER CODE END EV */

/******************************************************************************/
/*           Cortex-M3 Processor Interruption and Exception Handlers          */
/******************************************************************************/
/**
  * @brief This function handles Non maskable interrupt.
  */
void NMI_Handler(void)
{
  /* USER CODE BEGIN NonMaskableInt_IRQn 0 */

  /* USER CODE END NonMaskableInt_IRQn 0 */
  /* USER CODE BEGIN NonMaskableInt_IRQn 1 */
   while (1)
  {
  }
  /* USER CODE END NonMaskableInt_IRQn 1 */
}

/**
  * @brief This function handles Hard fault interrupt.
  */
/*
 * ================== 硬故障取证（2026-12-10 加） ==================
 *
 * 为什么不再用 while(1) 空转：
 *   以前一 HardFault，能看到的只有"停在这一行"，然后全靠猜。
 *   现在把出错时的 PC / LR / CFSR 存进全局变量 —— 进调试后
 *   在 Watch 里看 g_fault_pc，就能反查是哪条指令炸的（至少能定位到函数）。
 *
 * 异常压栈顺序（Cortex-M3）：
 *   frame[0]=R0 [1]=R1 [2]=R2 [3]=R3 [4]=R12 [5]=LR [6]=PC [7]=xPSR
 * 帧在哪个栈上由 EXC_RETURN（LR 的 bit2）决定：
 *   bit2=0 -> 主栈 MSP；bit2=1 -> 任务栈 PSP。
 *
 * 所以必须用 naked 函数：普通 C 函数一进函数体就先压栈，
 * 那时 MSP 已经变了，读到的帧就是错的。
 */
volatile uint32_t g_fault_pc;
volatile uint32_t g_fault_lr;
volatile uint32_t g_fault_cfsr;

__attribute__((naked)) void HardFault_Handler(void)
{
  __asm volatile (
      "tst   lr, #4        \n"
      "ite eq              \n"
      "mrseq r0, msp       \n"
      "mrsne r0, psp       \n"
      "b     hard_fault_c  \n"
  );
}

void hard_fault_c(uint32_t *frame)
{
  g_fault_lr   = frame[5];
  g_fault_pc   = frame[6];
  g_fault_cfsr = SCB->CFSR;

  __disable_irq();
  for (;;)
  {
    /* 停在这里：Watch 里读 g_fault_pc / g_fault_lr / g_fault_cfsr */
  }
}

/**
  * @brief This function handles Memory management fault.
  */
void MemManage_Handler(void)
{
  /* USER CODE BEGIN MemoryManagement_IRQn 0 */

  /* USER CODE END MemoryManagement_IRQn 0 */
  while (1)
  {
    /* USER CODE BEGIN W1_MemoryManagement_IRQn 0 */
    /* USER CODE END W1_MemoryManagement_IRQn 0 */
  }
}

/**
  * @brief This function handles Prefetch fault, memory access fault.
  */
void BusFault_Handler(void)
{
  /* USER CODE BEGIN BusFault_IRQn 0 */

  /* USER CODE END BusFault_IRQn 0 */
  while (1)
  {
    /* USER CODE BEGIN W1_BusFault_IRQn 0 */
    /* USER CODE END W1_BusFault_IRQn 0 */
  }
}

/**
  * @brief This function handles Undefined instruction or illegal state.
  */
void UsageFault_Handler(void)
{
  /* USER CODE BEGIN UsageFault_IRQn 0 */

  /* USER CODE END UsageFault_IRQn 0 */
  while (1)
  {
    /* USER CODE BEGIN W1_UsageFault_IRQn 0 */
    /* USER CODE END W1_UsageFault_IRQn 0 */
  }
}

/*
 * ================== 三个内核异常：裸机 / RTOS 二选一 ==================
 *
 * 下面这段用 BSP_RTOS 宏包起来，因为：
 *   裸机时，SysTick 由 HAL 用（HAL_IncTick），SVC/PendSV 空着即可；
 *   FreeRTOS 时，这三个向量由 port.c 提供（通过 FreeRTOSConfig.h 里的
 *   vPortSVCHandler / xPortPendSVHandler / xPortSysTickHandler 宏重定向）。
 *
 * 如果两边都定义 → 链接直接报 L6200E: Symbol SysTick_Handler multiply defined。
 * 这不是"可能"，是必然。所以必须二选一，而"二选一"要用宏做，不能靠手删 ——
 * 手删的话，切回裸机目标就编不过了。
 *
 * 注意：SVC_Handler 名字看起来只是"空函数"，但 FreeRTOS 启动第一个任务
 * 就是靠 SVC 异常切过去的；PendSV 负责任务切换；SysTick 负责节拍。
 * 三个一个都不能留给我们自己。
 */
#if !defined(BSP_RTOS)

/**
  * @brief This function handles System service call via SWI instruction.
  */
void SVC_Handler(void)
{
  /* USER CODE BEGIN SVCall_IRQn 0 */

  /* USER CODE END SVCall_IRQn 0 */
  /* USER CODE BEGIN SVCall_IRQn 1 */

  /* USER CODE END SVCall_IRQn 1 */
}

/**
  * @brief This function handles Debug monitor.
  */
void DebugMon_Handler(void)
{
  /* USER CODE BEGIN DebugMonitor_IRQn 0 */

  /* USER CODE END DebugMonitor_IRQn 0 */
  /* USER CODE BEGIN DebugMonitor_IRQn 1 */

  /* USER CODE END DebugMonitor_IRQn 1 */
}

/**
  * @brief This function handles Pendable request for system service.
  */
void PendSV_Handler(void)
{
  /* USER CODE BEGIN PendSV_IRQn 0 */

  /* USER CODE END PendSV_IRQn 0 */
  /* USER CODE BEGIN PendSV_IRQn 1 */

  /* USER CODE END PendSV_IRQn 1 */
}

/**
  * @brief This function handles System tick timer.
  */
void SysTick_Handler(void)
{
  /* USER CODE BEGIN SysTick_IRQn 0 */

  /* USER CODE END SysTick_IRQn 0 */
  HAL_IncTick();
  /* USER CODE BEGIN SysTick_IRQn 1 */

  /* USER CODE END SysTick_IRQn 1 */
}

#endif /* !BSP_RTOS —— RTOS 目标下这三个由 FreeRTOS port.c 提供 */

/******************************************************************************/
/* STM32F1xx Peripheral Interrupt Handlers                                    */
/* Add here the Interrupt Handlers for the used peripherals.                  */
/* For the available peripheral interrupt handler names,                      */
/* please refer to the startup file (startup_stm32f1xx.s).                    */
/******************************************************************************/

/**
  * @brief This function handles TIM2 global interrupt.
  */
void TIM2_IRQHandler(void)
{
  /* USER CODE BEGIN TIM2_IRQn 0 */

  /* USER CODE END TIM2_IRQn 0 */
  HAL_TIM_IRQHandler(&htim2);
  /* USER CODE BEGIN TIM2_IRQn 1 */

  /* USER CODE END TIM2_IRQn 1 */
}

/* USER CODE BEGIN 1 */

/* USER CODE END 1 */
