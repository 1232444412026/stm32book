/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    adc.h
  * @brief   This file contains all the function prototypes for
  *          the adc.c file
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __ADC_H__
#define __ADC_H__

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

extern ADC_HandleTypeDef hadc1;

/* USER CODE BEGIN Private defines */

/* ADC 参考电压：NUCLEO-F103RB 的 VDDA 为 3.3V */
#define BSP_ADC_VREF        3.3f
/* 12 位 ADC 满量程（2^12 = 4096） */
#define BSP_ADC_FULL_SCALE  4096.0f
/* 单次转换轮询超时时间（ms） */
#define BSP_ADC_TIMEOUT     10U

/* USER CODE END Private defines */

void MX_ADC1_Init(void);

/* USER CODE BEGIN Prototypes */

/* 两路 ADC 采样结果（volatile 防止编译器优化，便于调试器在线观察） */
extern volatile uint16_t g_adc_pa0_raw;    /* PA0 / ADC1_IN0 原始码值 0~4095 */
extern volatile uint16_t g_adc_pb0_raw;    /* PB0 / ADC1_IN8 原始码值 0~4095 */
extern volatile float    g_adc_pa0_volt;   /* PA0 换算后的电压值（V） */
extern volatile float    g_adc_pb0_volt;   /* PB0 换算后的电压值（V） */

/* ADC1 驱动初始化（内部完成 ADC 校准） */
void BSP_ADC_Init(void);
/* 阻塞式读取 PA0、PB0 两路，并换算为电压 */
void BSP_ADC_ReadAll(void);

/* USER CODE END Prototypes */

#ifdef __cplusplus
}
#endif

#endif /* __ADC_H__ */

