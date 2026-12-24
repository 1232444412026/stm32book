/**
  ******************************************************************************
  * @file    stm32f1xx_hal_msp.c
  * @brief   HAL MSP 全局初始化（外设相关 MSP 在各自 .c 文件中）
  ******************************************************************************
  */

/* Includes ------------------------------------------------------------------*/
#include "main.h"

/**
  * @brief  全局 MSP 初始化
  * @retval None
  */
void HAL_MspInit(void)
{
  __HAL_RCC_AFIO_CLK_ENABLE();
  __HAL_RCC_PWR_CLK_ENABLE();

  /* 关闭 JTAG、只保留 SWD（NUCLEO 下载/调试走 SWD） */
  __HAL_AFIO_REMAP_SWJ_NOJTAG();
}

/************************ (C) COPYRIGHT STMicroelectronics *****END OF FILE****/
