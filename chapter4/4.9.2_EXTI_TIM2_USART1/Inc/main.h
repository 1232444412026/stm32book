/**
  ******************************************************************************
  * @file    main.h
  * @brief   Header for main.c（CubeMX 风格，引脚标签 + 外设句柄声明）
  ******************************************************************************
  */

#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32f1xx_hal.h"

/* 引脚标签定义（与 CubeMX 中 Pin Label 一致） -------------------------------*/
#define B1_Pin               GPIO_PIN_13
#define B1_GPIO_Port         GPIOC
#define LD2_Pin              GPIO_PIN_5
#define LD2_GPIO_Port        GPIOA

/* 外设句柄声明（定义在 main.c 中） -----------------------------------------*/
extern UART_HandleTypeDef huart1;
extern TIM_HandleTypeDef  htim2;

void Error_Handler(void);

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */

/************************ (C) COPYRIGHT STMicroelectronics *****END OF FILE****/
