/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    i2c.h
  * @brief   I2C1 外设初始化头文件（硬件 I2C，PB8/PB9 重映射）
  ******************************************************************************
  */
/* USER CODE END Header */
#ifndef __I2C_H__
#define __I2C_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

/* I2C1 句柄，供 oled.c 等驱动调用 */
extern I2C_HandleTypeDef hi2c1;

void MX_I2C1_Init(void);

#ifdef __cplusplus
}
#endif

#endif /* __I2C_H__ */
