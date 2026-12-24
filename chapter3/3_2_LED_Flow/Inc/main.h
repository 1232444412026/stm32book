/**
  ******************************************************************************
  * @file    main.h
  * @brief   主程序头文件
  ******************************************************************************
  */

#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/* 包含 HAL 库主头文件 */
#include "stm32f1xx_hal.h"

/* 导出函数声明 */
void SystemClock_Config(void);
void Error_Handler(void);

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */

/************************ (C) COPYRIGHT STMicroelectronics *****END OF FILE****/
