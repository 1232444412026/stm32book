/**
  ******************************************************************************
  * @file    spi.h
  * @brief   SPI2 主机初始化与 ENC28J60 片选宏定义
  ******************************************************************************
  * 接线（NUCLEO-F103RB）：
  *   SPI2_SCK  -> PB13
  *   SPI2_MISO -> PB14
  *   SPI2_MOSI -> PB15
  *   CS        -> PA4   （软件片选，低电平有效）
  *
  * 时钟：SPI2 挂在 APB1 上，APB1 = 36 MHz，预分频 8 -> 4.5 MHz
  ******************************************************************************
  */
#ifndef __SPI_H__
#define __SPI_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

/* SPI2 句柄，供 enc28j60.c 使用 */
extern SPI_HandleTypeDef hspi2;

void MX_SPI2_Init(void);

/* ENC28J60 片选：PA4，低电平选中 */
#define ENC_CS_PORT    GPIOA
#define ENC_CS_PIN     GPIO_PIN_4
#define ENC_CS_LOW()   HAL_GPIO_WritePin(ENC_CS_PORT, ENC_CS_PIN, GPIO_PIN_RESET)
#define ENC_CS_HIGH()  HAL_GPIO_WritePin(ENC_CS_PORT, ENC_CS_PIN, GPIO_PIN_SET)

#ifdef __cplusplus
}
#endif

#endif /* __SPI_H__ */
