/**
  ******************************************************************************
  * @file    spi.h
  * @brief   SPI1 初始化与 AT45DB041E 片选宏定义
  ******************************************************************************
  * 接线（NUCLEO-F103RB）：
  *   SPI1_SCK  -> PA5
  *   SPI1_MISO -> PA6
  *   SPI1_MOSI -> PA7
  *   AT45_CS   -> PB6（软件片选，低电平有效）
  *
  * 注意：PA5 同时连接板载 LD2，SPI 通信时 LED 会随 SCK 闪烁，
  *       因此本工程不再用 LD2 指示结果，结果通过串口输出。
  ******************************************************************************
  */
#ifndef __SPI_H__
#define __SPI_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

/* SPI1 句柄，供 at45db.c 使用 */
extern SPI_HandleTypeDef hspi1;

void MX_SPI1_Init(void);

/* AT45DB041E 片选：PB6，低电平选中 */
#define AT45_CS_PORT    GPIOB
#define AT45_CS_PIN     GPIO_PIN_6
#define AT45_CS_LOW()   HAL_GPIO_WritePin(AT45_CS_PORT, AT45_CS_PIN, GPIO_PIN_RESET)
#define AT45_CS_HIGH()  HAL_GPIO_WritePin(AT45_CS_PORT, AT45_CS_PIN, GPIO_PIN_SET)

#ifdef __cplusplus
}
#endif

#endif /* __SPI_H__ */
