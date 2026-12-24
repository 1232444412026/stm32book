/**
  ******************************************************************************
  * @file    main.h
  * @brief   第11章 OLED / I2C 单项测试：引脚定义
  ******************************************************************************
  * 接线（与第8章 8.3 工程一致）：
  *   OLED SCL --- PB8   (I2C1_SCL，重映射，开漏)
  *   OLED SDA --- PB9   (I2C1_SDA，重映射，开漏)
  *   OLED VCC --- 3.3V（带 662K 稳压的模块必须接 5V）
  *   OLED GND --- GND
  *   调试打印 --- PA2/PA3 (USART2，板载 ST-Link 虚拟串口)
  *   结果指示 --- LD2 (PA5)：找到并点亮则常亮，找不到则 200ms 闪烁
  ******************************************************************************
  */
#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32f1xx_hal.h"

#define LED_Pin            GPIO_PIN_5
#define LED_GPIO_Port      GPIOA

#define I2C1_SCL_Pin       GPIO_PIN_8
#define I2C1_SCL_GPIO_Port GPIOB
#define I2C1_SDA_Pin       GPIO_PIN_9
#define I2C1_SDA_GPIO_Port GPIOB

void Error_Handler(void);

#ifdef __cplusplus
}
#endif

#endif
