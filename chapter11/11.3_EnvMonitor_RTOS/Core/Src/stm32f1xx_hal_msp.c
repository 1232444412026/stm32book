
/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    stm32f1xx_hal_msp.c
  * @brief   HAL 全局 MSP 初始化
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "main.h"

void HAL_MspInit(void)
{
  __HAL_RCC_AFIO_CLK_ENABLE();
  __HAL_RCC_PWR_CLK_ENABLE();

  /* 关闭 JTAG，保留 SWD，释放 PA13/PA14 之外的调试引脚 */
  __HAL_AFIO_REMAP_SWJ_NOJTAG();
}

/* USER CODE BEGIN 1 */

/* USER CODE END 1 */
