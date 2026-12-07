/**
 * @file  main.h  （测试用桩，不是真的 CubeMX 头文件）
 * @brief 给 PC 上的"语法体检"用：提供最小可编译的 HAL 类型与函数声明。
 *
 * ⚠️ 用途边界：
 *    这个桩**只验证语法与类型**，不验证 HAL 的真实行为。
 *    真机编译（Keil + STM32F1 HAL）不能省，两者互补：
 *      - 桩体检：秒级，能抓拼写错误、参数类型错、漏 include
 *      - 真机编译：能抓 HAL 版本差异、外设名不存在、链接问题
 */
#ifndef MAIN_H_TEST_STUB
#define MAIN_H_TEST_STUB

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    HAL_OK      = 0x00,
    HAL_ERROR   = 0x01,
    HAL_BUSY    = 0x02,
    HAL_TIMEOUT = 0x03
} HAL_StatusTypeDef;

typedef struct { uint32_t reg; } GPIO_TypeDef;
typedef struct { uint32_t reg; } TIM_TypeDef;

#define GPIOA ((GPIO_TypeDef *)0x40010800u)
#define GPIOB ((GPIO_TypeDef *)0x40010C00u)
#define GPIOC ((GPIO_TypeDef *)0x40011000u)
#define GPIOD ((GPIO_TypeDef *)0x40011400u)
#define GPIOE ((GPIO_TypeDef *)0x40011800u)

typedef enum { GPIO_PIN_RESET = 0, GPIO_PIN_SET = 1 } GPIO_PinState;

#define GPIO_PIN_0  ((uint16_t)0x0001)
#define GPIO_PIN_3  ((uint16_t)0x0008)
#define GPIO_PIN_4  ((uint16_t)0x0010)
#define GPIO_PIN_5  ((uint16_t)0x0020)
#define GPIO_PIN_9  ((uint16_t)0x0200)
#define GPIO_PIN_10 ((uint16_t)0x0400)
#define GPIO_PIN_13 ((uint16_t)0x2000)

typedef enum {
    TIM6_IRQn = 54,
    TIM4_IRQn = 30,
    TIM3_IRQn = 29
} IRQn_Type;

typedef struct {
    uint32_t Prescaler;
    uint32_t Period;
} TIM_Base_InitTypeDef;

typedef struct {
    TIM_TypeDef        *Instance;
    TIM_Base_InitTypeDef Init;
    uint32_t            State;
} TIM_HandleTypeDef;

typedef struct {
    uint32_t BaudRate;
    uint32_t WordLength;
    uint32_t StopBits;
    uint32_t Parity;
    uint32_t Mode;
    uint32_t HwFlowCtl;
    uint32_t OverSampling;
} UART_InitTypeDef;

typedef struct {
    void           *Instance;
    UART_InitTypeDef Init;
} UART_HandleTypeDef;

/* ---- I2C ---- */
typedef struct {
    uint32_t ClockSpeed;
    uint32_t DutyCycle;
    uint32_t OwnAddress1;
    uint32_t AddressingMode;
} I2C_InitTypeDef;

typedef struct {
    void           *Instance;
    I2C_InitTypeDef Init;
    uint32_t        State;
} I2C_HandleTypeDef;

#define I2C_MEMADD_SIZE_8BIT  ((uint16_t)0x00000001u)
#define I2C_MEMADD_SIZE_16BIT ((uint16_t)0x00000010u)

/* ---- 通用 ---- */
typedef enum { DISABLE = 0, ENABLE = 1 } FunctionalState;

/* ---- GPIO ---- */
void          HAL_GPIO_WritePin(GPIO_TypeDef *port, uint16_t pin, GPIO_PinState state);
GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *port, uint16_t pin);
void          HAL_GPIO_TogglePin(GPIO_TypeDef *port, uint16_t pin);

/* ---- CAN ---- */
typedef struct {
    uint32_t Prescaler;
    uint32_t Mode;
    uint32_t SJW;
    uint32_t BS1;
    uint32_t BS2;
    uint32_t TTCM;
    uint32_t ABOM;
    uint32_t AWUM;
    uint32_t NART;
    uint32_t RFLM;
    uint32_t TXFP;
} CAN_InitTypeDef;

typedef struct {
    void           *Instance;
    CAN_InitTypeDef Init;
    uint32_t        State;
} CAN_HandleTypeDef;

typedef struct {
    uint32_t StdId;
    uint32_t ExtId;
    uint32_t IDE;
    uint32_t RTR;
    uint32_t DLC;
    FunctionalState TransmitGlobalTime;
} CAN_TxHeaderTypeDef;

typedef struct {
    uint32_t StdId;
    uint32_t ExtId;
    uint32_t IDE;
    uint32_t RTR;
    uint32_t DLC;
    uint32_t Timestamp;
} CAN_RxHeaderTypeDef;

typedef struct {
    uint32_t FilterIdHigh;
    uint32_t FilterIdLow;
    uint32_t FilterMaskIdHigh;
    uint32_t FilterMaskIdLow;
    uint32_t FilterFIFOAssignment;
    uint32_t FilterBank;
    uint32_t FilterMode;
    uint32_t FilterScale;
    uint32_t FilterActivation;
    uint32_t SlaveStartFilterBank;
} CAN_FilterTypeDef;

#define CAN_MODE_NORMAL       0u
#define CAN_MODE_LOOPBACK     1u
#define CAN_ID_STD            0u
#define CAN_ID_EXT            4u
#define CAN_RTR_DATA          0u
#define CAN_RTR_REMOTE        2u
#define CAN_FILTER_FIFO0      0u
#define CAN_FILTERMODE_IDMASK 0u
#define CAN_FILTERSCALE_32BIT 1u
#define CAN_FILTER_ENABLE     1u
#define CAN_IT_RX_FIFO0_MSG_PENDING 0x00000002u
#define CAN_RX_FIFO0          0u

/* ---- 定时器 ---- */
HAL_StatusTypeDef HAL_TIM_Base_Start_IT(TIM_HandleTypeDef *htim);

/* ---- 串口 ---- */
HAL_StatusTypeDef HAL_UART_Transmit    (UART_HandleTypeDef *huart, uint8_t *pData, uint16_t Size, uint32_t Timeout);
HAL_StatusTypeDef HAL_UART_Transmit_IT (UART_HandleTypeDef *huart, uint8_t *pData, uint16_t Size);
HAL_StatusTypeDef HAL_UART_Transmit_DMA(UART_HandleTypeDef *huart, uint8_t *pData, uint16_t Size);
HAL_StatusTypeDef HAL_UART_Receive     (UART_HandleTypeDef *huart, uint8_t *pData, uint16_t Size, uint32_t Timeout);
HAL_StatusTypeDef HAL_UART_Receive_IT  (UART_HandleTypeDef *huart, uint8_t *pData, uint16_t Size);
HAL_StatusTypeDef HAL_UART_Abort       (UART_HandleTypeDef *huart);

/* ---- I2C ---- */
HAL_StatusTypeDef HAL_I2C_Init(I2C_HandleTypeDef *hi2c);
HAL_StatusTypeDef HAL_I2C_DeInit(I2C_HandleTypeDef *hi2c);
HAL_StatusTypeDef HAL_I2C_Mem_Write   (I2C_HandleTypeDef *hi2c, uint16_t DevAddress, uint16_t MemAddress,
                                       uint16_t MemAddSize, uint8_t *pData, uint16_t Size, uint32_t Timeout);
HAL_StatusTypeDef HAL_I2C_Mem_Read    (I2C_HandleTypeDef *hi2c, uint16_t DevAddress, uint16_t MemAddress,
                                       uint16_t MemAddSize, uint8_t *pData, uint16_t Size, uint32_t Timeout);
HAL_StatusTypeDef HAL_I2C_Mem_Read_DMA(I2C_HandleTypeDef *hi2c, uint16_t DevAddress, uint16_t MemAddress,
                                       uint16_t MemAddSize, uint8_t *pData, uint16_t Size);
HAL_StatusTypeDef HAL_I2C_IsDeviceReady(I2C_HandleTypeDef *hi2c, uint16_t DevAddress,
                                        uint32_t Trials, uint32_t Timeout);

/* ---- GPIO ---- */
void          HAL_GPIO_WritePin(GPIO_TypeDef *port, uint16_t pin, GPIO_PinState state);
GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *port, uint16_t pin);
void          HAL_GPIO_TogglePin(GPIO_TypeDef *port, uint16_t pin);

/* ---- CAN ---- */
HAL_StatusTypeDef HAL_CAN_Init(CAN_HandleTypeDef *hcan);
HAL_StatusTypeDef HAL_CAN_DeInit(CAN_HandleTypeDef *hcan);
HAL_StatusTypeDef HAL_CAN_Start(CAN_HandleTypeDef *hcan);
HAL_StatusTypeDef HAL_CAN_Stop(CAN_HandleTypeDef *hcan);
HAL_StatusTypeDef HAL_CAN_ConfigFilter(CAN_HandleTypeDef *hcan, CAN_FilterTypeDef *sFilterConfig);
HAL_StatusTypeDef HAL_CAN_ActivateNotification(CAN_HandleTypeDef *hcan, uint32_t ActiveITs);
HAL_StatusTypeDef HAL_CAN_DeactivateNotification(CAN_HandleTypeDef *hcan, uint32_t InactiveITs);
HAL_StatusTypeDef HAL_CAN_AddTxMessage(CAN_HandleTypeDef *hcan, CAN_TxHeaderTypeDef *pHeader,
                                       uint8_t aData[], uint32_t *pTxMailbox);
uint32_t          HAL_CAN_GetTxMailboxesFreeLevel(CAN_HandleTypeDef *hcan);
HAL_StatusTypeDef HAL_CAN_GetRxMessage(CAN_HandleTypeDef *hcan, uint32_t RxFifo,
                                       CAN_RxHeaderTypeDef *pHeader, uint8_t aData[]);
uint32_t          HAL_CAN_GetRxFifoFillLevel(CAN_HandleTypeDef *hcan, uint32_t RxFifo);

#ifdef __cplusplus
}
#endif

#endif /* MAIN_H_TEST_STUB */
