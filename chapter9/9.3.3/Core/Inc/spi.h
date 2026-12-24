/**
  ******************************************************************************
  * @file    spi.h
  * @brief   SPI2 ??????? AT45DB041E ??????
  ******************************************************************************
  * ?????NUCLEO-F103RB????
  *   SPI2_SCK  -> PB13
  *   SPI2_MISO -> PB14
  *   SPI2_MOSI -> PB15
  *   AT45_CS   -> PB12????????????????ùù??
  *
  * ?? 8.6 ??? SPI1 ????????SPI2 ????? PA5????? LD2 ??????????????????
  ******************************************************************************
  */
#ifndef __SPI_H__
#define __SPI_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

/* SPI2 ??????? at45db.c ??? */
extern SPI_HandleTypeDef hspi2;

void MX_SPI2_Init(void);

/* AT45DB041E ????PB12????????? */
#define AT45_CS_PORT    GPIOB
#define AT45_CS_PIN     GPIO_PIN_12
#define AT45_CS_LOW()   HAL_GPIO_WritePin(AT45_CS_PORT, AT45_CS_PIN, GPIO_PIN_RESET)
#define AT45_CS_HIGH()  HAL_GPIO_WritePin(AT45_CS_PORT, AT45_CS_PIN, GPIO_PIN_SET)

#ifdef __cplusplus
}
#endif

#endif /* __SPI_H__ */
