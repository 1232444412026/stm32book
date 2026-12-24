/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    dma.c
  * @brief   DMA1 初始化：为 USART1_RX 分配 DMA1_Channel5
  ******************************************************************************
  * STM32F1 的 DMA 通道固定映射：USART1_RX 只能使用 DMA1_Channel5。
  * 必须在 MX_USART1_UART_Init() 之前调用本函数，否则 DMA 句柄未初始化，
  * HAL_UARTEx_ReceiveToIdle_DMA() 会返回 HAL_ERROR。
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "dma.h"

/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

DMA_HandleTypeDef hdma_usart1_rx;

void MX_DMA_Init(void)
{
  /* DMA 控制器时钟 */
  __HAL_RCC_DMA1_CLK_ENABLE();

  /* DMA1_Channel5 中断（USART1_RX） */
  HAL_NVIC_SetPriority(DMA1_Channel5_IRQn, 1, 0);
  HAL_NVIC_EnableIRQ(DMA1_Channel5_IRQn);
}

/* USER CODE BEGIN 2 */

/* USER CODE END 2 */
