/**
  ******************************************************************************
  * @file    spi.c
  * @brief   SPI2 主机初始化（模式 0、8 位、4.5 MHz）
  ******************************************************************************
  * 说明：ENC28J60 支持 SPI 模式 0 和模式 3，本工程用模式 0。
  *      SPI2 无重映射，SCK/MISO/MOSI 固定为 PB13/PB14/PB15。
  ******************************************************************************
  */
#include "spi.h"

SPI_HandleTypeDef hspi2;

/**
  * @brief  SPI2 初始化
  * @note   片选采用软件控制（SPI_NSS_SOFT），由 enc28j60.c 中的宏手动拉低/拉高
  */
void MX_SPI2_Init(void)
{
  hspi2.Instance               = SPI2;
  hspi2.Init.Mode              = SPI_MODE_MASTER;
  hspi2.Init.Direction         = SPI_DIRECTION_2LINES;
  hspi2.Init.DataSize          = SPI_DATASIZE_8BIT;
  hspi2.Init.CLKPolarity       = SPI_POLARITY_LOW;    /* 空闲低：模式 0 */
  hspi2.Init.CLKPhase          = SPI_PHASE_1EDGE;     /* 第一个边沿采样 */
  hspi2.Init.NSS               = SPI_NSS_SOFT;
  hspi2.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_8;
  hspi2.Init.FirstBit          = SPI_FIRSTBIT_MSB;
  hspi2.Init.TIMode            = SPI_TIMODE_DISABLE;
  hspi2.Init.CRCCalculation    = SPI_CRCCALCULATION_DISABLE;
  hspi2.Init.CRCPolynomial     = 10;

  if (HAL_SPI_Init(&hspi2) != HAL_OK)
  {
    Error_Handler();
  }
}

void HAL_SPI_MspInit(SPI_HandleTypeDef *spiHandle)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  if (spiHandle->Instance == SPI2)
  {
    __HAL_RCC_SPI2_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();

    /* PB13 = SCK, PB14 = MISO, PB15 = MOSI，复用推挽 */
    GPIO_InitStruct.Pin   = GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15;
    GPIO_InitStruct.Mode  = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

    /* PA4 = CS，普通推挽输出，上电默认拉高（不选中） */
    GPIO_InitStruct.Pin   = ENC_CS_PIN;
    GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull  = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(ENC_CS_PORT, &GPIO_InitStruct);

    ENC_CS_HIGH();
  }
}

void HAL_SPI_MspDeInit(SPI_HandleTypeDef *spiHandle)
{
  if (spiHandle->Instance == SPI2)
  {
    __HAL_RCC_SPI2_CLK_DISABLE();
    HAL_GPIO_DeInit(GPIOB, GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15);
    HAL_GPIO_DeInit(GPIOA, ENC_CS_PIN);
  }
}
