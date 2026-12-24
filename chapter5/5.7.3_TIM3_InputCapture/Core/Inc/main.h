/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  ******************************************************************************
  * 5.7.3 TIM 输入捕获:
  *    PA7 (TIM3_CH2) -> PWM 输出
  *    PA0 (TIM2_CH1) -> 输入捕获 (两定时器独立, 避回绕)
  ******************************************************************************
  */
/* USER CODE END Header */

#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32f1xx_hal.h"

void Error_Handler(void);

/* CubeMX 引脚标签 (与 .ioc 中 GPIO_Label 对应) */
#define IC_IN_Pin            GPIO_PIN_0     /* PA0 = TIM2_CH1 输入捕获, CN10 A0 */
#define IC_IN_GPIO_Port      GPIOA
#define PWM_OUT_Pin          GPIO_PIN_7     /* PA7 = TIM3_CH2 PWM 输出, CN10 D11 */
#define PWM_OUT_GPIO_Port    GPIOA

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
