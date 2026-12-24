/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    i2c.c
  * @brief   I2C1 外设初始化（硬件 I2C，SCL = PB8，SDA = PB9）
  ******************************************************************************
  * 说明：
  *   1. PB8/PB9 是 I2C1 的“重映射”引脚，默认引脚是 PB6/PB7。
  *      重映射位在 HAL_I2C_MspInit() 中用 __HAL_AFIO_REMAP_I2C1_ENABLE() 打开。
  *   2. 硬件 I2C 的 SCL/SDA 是开漏输出，必须有上拉电阻才能拉出高电平。
  *      NUCLEO-F103RB 板上没有 I2C 上拉，本工程的 OLED 模块自带板载上拉，
  *      因此可以直接使用；若换用无上拉的模块，需要在 PB8、PB9 与 3.3V
  *      之间各接一个 4.7 kΩ 电阻。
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
