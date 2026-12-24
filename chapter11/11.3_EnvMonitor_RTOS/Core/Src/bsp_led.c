/**
  ******************************************************************************
  * @file    bsp_led.c
  * @brief   PA5（LD2）报警指示灯驱动
  ******************************************************************************
  * NUCLEO-F103RB 板载 LD2 接 PA5，高电平点亮（SET = 亮）。
  * 端口与引脚已由 MX_GPIO_Init() 配置为推挽输出，这里只封装操作接口。
  ******************************************************************************
  */
#include "bsp_led.h"

void LED_Init(void)
{
  LED_Off();
}

void LED_On(void)
{
  HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_SET);
}

void LED_Off(void)
{
  HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_RESET);
}

void LED_Toggle(void)
{
  HAL_GPIO_TogglePin(LD2_GPIO_Port, LD2_Pin);
}
