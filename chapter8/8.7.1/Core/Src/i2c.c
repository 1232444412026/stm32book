/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    i2c.c
  * @brief   I2C1 外设初始化（硬件 I2C，SCL = PB6，SDA = PB7，默认引脚）
  ******************************************************************************
  * 说明：
  *   1. PB6/PB7 是 I2C1 的默认引脚，不需要重映射。
  *   2. 硬件 I2C 的 SCL/SDA 是开漏输出，必须有上拉电阻才能拉出高电平。
  *      NUCLEO-F103RB 板上没有 I2C 上拉，需要外接 4.7 kΩ 电阻，
  *      或者 PCF8563 模块板载上拉。
  ******************************************************************************
  */
/* USER CODE END Header */

#include "i2c.h"

I2C_HandleTypeDef hi2c1;

/**
  * @brief  I2C1 初始化：100 kHz 标准模式，7 位地址
  */
void MX_I2C1_Init(void)
{
  /* USER CODE BEGIN I2C1_Init 0 */

  /* USER CODE END I2C1_Init 0 */

  /* USER CODE BEGIN I2C1_Init 1 */

  /* USER CODE END I2C1_Init 1 */

  hi2c1.Instance             = I2C1;
  hi2c1.Init.ClockSpeed      = 100000;                    /* 100 kHz */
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

  /* USER CODE BEGIN I2C1_Init 2 */

  /* USER CODE END I2C1_Init 2 */
}
