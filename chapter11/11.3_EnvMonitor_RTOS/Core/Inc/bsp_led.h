/**
  ******************************************************************************
  * @file    bsp_led.h
  * @brief   PA5（LD2）报警指示灯驱动
  ******************************************************************************
  */
#ifndef __BSP_LED_H
#define __BSP_LED_H

#include "main.h"

void LED_Init(void);
void LED_On(void);
void LED_Off(void);
void LED_Toggle(void);

#endif /* __BSP_LED_H */
