/**
  ******************************************************************************
  * @file    main.h
  * @brief   第11章 ESP-07S WiFi 单项测试：引脚与串口定义
  ******************************************************************************
  * 接线：
  *   ESP-07S VCC   -> 独立 3.3V（峰值 300mA，勿用 ST-Link 3.3V）
  *   ESP-07S GND   -> 开发板 GND（必须共地）
  *   ESP-07S EN    -> 3.3V
  *   ESP-07S RX    <- PA9  (USART1_TX)
  *   ESP-07S TX    -> PA10 (USART1_RX)
  *   调试打印       -> PA2/PA3 (USART2)，即板载 ST-Link 虚拟串口
  ******************************************************************************
  */
#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32f1xx_hal.h"

/* 板载 LED：PA5，高电平点亮 */
#define LED_Pin           GPIO_PIN_5
#define LED_GPIO_Port     GPIOA

/* 用户按键：PC13，按下为低电平 */
#define KEY_Pin           GPIO_PIN_13
#define KEY_GPIO_Port     GPIOC

void Error_Handler(void);

#ifdef __cplusplus
}
#endif

#endif
