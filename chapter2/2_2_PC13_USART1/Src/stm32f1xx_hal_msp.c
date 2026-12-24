/**
  ******************************************************************************
  * @file    stm32f1xx_hal_msp.c
  * @brief   HAL MSP 模块：USART1 底层引脚与时钟初始化
  ******************************************************************************
  */

/* Includes ------------------------------------------------------------------*/
#include "main.h"

/**
  * @brief  全局 MSP 初始化
  * @param  无
  * @retval 无
  */
void HAL_MspInit(void)
{
}

/**
  * @brief  全局 MSP 反初始化
  * @param  无
  * @retval 无
  */
void HAL_MspDeInit(void)
{
}

/**
  * @brief  UART MSP 初始化：使能 USART1 和 GPIOA 时钟，配置 PA9/PA10
  * @param  huart: UART 句柄指针
  * @retval 无
  */
void HAL_UART_MspInit(UART_HandleTypeDef *huart)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  if (huart->Instance == USART1)
  {
    /* 使能 USART1 时钟 */
    __HAL_RCC_USART1_CLK_ENABLE();
    /* 使能 GPIOA 时钟 */
    __HAL_RCC_GPIOA_CLK_ENABLE();

    /* PA9  = USART1_TX，复用推挽输出 */
    GPIO_InitStruct.Pin   = GPIO_PIN_9;
    GPIO_InitStruct.Mode  = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    /* PA10 = USART1_RX，浮空输入 */
    GPIO_InitStruct.Pin  = GPIO_PIN_10;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);
  }
}

/**
  * @brief  UART MSP 反初始化
  * @param  huart: UART 句柄指针
  * @retval 无
  */
void HAL_UART_MspDeInit(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART1)
  {
    /* 关闭 USART1 时钟 */
    __HAL_RCC_USART1_CLK_DISABLE();
    /* 复位 PA9、PA10 为模拟输入 */
    HAL_GPIO_DeInit(GPIOA, GPIO_PIN_9 | GPIO_PIN_10);
  }
}

/************************ (C) COPYRIGHT STMicroelectronics *****END OF FILE****/
