/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    i2c.c
  * @brief   I2C1 初始化：PB8=SCL、PB9=SDA（重映射），100 kHz，OLED 与 BH1750 共用
  ******************************************************************************
  * 说明：NUCLEO-F103RB 的 I2C 引脚没有板载上拉电阻，SCL/SDA 必须由
  *       OLED/BH1750 模块自带，或在 PB8、PB9 与 3.3V 之间各接 4.7kΩ。
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "i2c.h"

/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

I2C_HandleTypeDef hi2c1;

void MX_I2C1_Init(void)
{
  hi2c1.Instance             = I2C1;
  hi2c1.Init.ClockSpeed      = 100000;                 /* 100 kHz 标准模式 */
  hi2c1.Init.DutyCycle       = I2C_DUTYCYCLE_2;
  hi2c1.Init.OwnAddress1     = 0;
  hi2c1.Init.AddressingMode  = I2C_ADDRESSINGMODE_7BIT;
  hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c1.Init.OwnAddress2     = 0;
  hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c1.Init.NoStretchMode   = I2C_NOSTRETCH_DISABLE;

  if (HAL_I2C_Init(&hi2c1) != HAL_OK)
  {
    Error_Handler();
  }
}

void HAL_I2C_MspInit(I2C_HandleTypeDef *i2cHandle)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  if (i2cHandle->Instance == I2C1)
  {
    __HAL_RCC_GPIOB_CLK_ENABLE();

    /* PB8 -> I2C1_SCL，PB9 -> I2C1_SDA（重映射引脚），必须复用开漏 */
    GPIO_InitStruct.Pin   = I2C1_SCL_Pin | I2C1_SDA_Pin;
    GPIO_InitStruct.Mode  = GPIO_MODE_AF_OD;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

    /* PB8/PB9 是 I2C1 的“重映射”引脚，默认引脚是 PB6/PB7。
       漏掉这一句，信号仍然停在 PB6/PB7，屏幕必然不亮。
       AFIO 时钟必须先开，否则重映射位写不进去。 */
    __HAL_RCC_AFIO_CLK_ENABLE();
    __HAL_AFIO_REMAP_I2C1_ENABLE();

    __HAL_RCC_I2C1_CLK_ENABLE();
  }
}

void HAL_I2C_MspDeInit(I2C_HandleTypeDef *i2cHandle)
{
  if (i2cHandle->Instance == I2C1)
  {
    __HAL_RCC_I2C1_CLK_DISABLE();
    HAL_GPIO_DeInit(GPIOB, I2C1_SCL_Pin | I2C1_SDA_Pin);
  }
}

/* USER CODE BEGIN 1 */

/* USER CODE END 1 */
