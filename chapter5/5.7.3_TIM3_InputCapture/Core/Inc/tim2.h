/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    tim2.h
  * @brief   TIM2 输入捕获 —— 硬件 PWM 输入模式 (PWM Input Mode)
  *
  *  只用一根线 PA0 (TIM2_CH1 / TI1) 就能同时测出周期和高电平时间:
  *    IC1 (TI1 直连, 上升沿)  -> CCR1 = 周期
  *    IC2 (TI1 间接, 下降沿)  -> CCR2 = 高电平时间
  *    从模式: 复位模式 (每个上升沿把计数器清零)
  *
  *  为什么不用软件翻转极性?
  *    软件在 ISR 里改 CC1P 会在边沿抖动/漏边沿时状态机失步,
  *    导致周期偶尔算成 2~4 倍、高电平时间算出天文数字
  *    硬件 PWM 输入模式由定时器自己锁存两个值, 无失步问题
  *
  *  时钟: APB1=/2 -> TIM2 时钟 x2 = 64MHz, PSC=63 -> 1MHz 计数 (1us/计数)
  ******************************************************************************
  */
/* USER CODE END Header */
#ifndef __TIM2_H__
#define __TIM2_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

extern TIM_HandleTypeDef htim2;

void MX_TIM2_Init(void);

#ifdef __cplusplus
}
#endif

#endif /* __TIM2_H__ */
