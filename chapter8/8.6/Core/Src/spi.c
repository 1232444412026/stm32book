/**
  ******************************************************************************
  * @file    spi.c
  * @brief   SPI1 主机初始化（模式 0、8 位、4.5 MHz）
  ******************************************************************************
  * 时钟：SPI1 挂在 APB2 上，本工程 APB2 = 72 MHz
  *       72 MHz / 16 = 4.5 MHz，AT45DB041E 最高支持 85 MHz，余量充足
  ******************************************************************************
  * 引脚：PA5 = SCK、PA6 = MISO、PA7 = MOSI、PB6 = 片选
  * 注意：PA5 与板载 LD2 复用，通信时 LED 会闪，属正常现象。
  ******************************************************************************
  */
#include "spi.h"

SPI_HandleTypeDef hspi1;

/**
  * @brief  SPI1 初始化
  * @note   片选采用软件控制（SPI_NSS_SOFT），由 at45db.c 中的宏手动拉低/拉高
  */
void MX_SPI1_Init(void)
{
  hspi1.Instance               = SPI1;
  hspi1.Init.Mode              = SPI_MODE_MASTER;
  hspi1.Init.Direction         = SPI_DIRECTION_2LINES;
  hspi1.Init.DataSize          = SPI_DATASIZE_8BIT;
  hspi1.Init.CLKPolarity       = SPI_POLARITY_LOW;    /* 空闲为低：模式 0 */
  hspi1.Init.CLKPhase          = SPI_PHASE_1EDGE;     /* 第一个边沿采样 */
  hspi1.Init.NSS               = SPI_NSS_SOFT;
  hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_16;
  hspi1.Init.FirstBit          = SPI_FIRSTBIT_MSB;    /* AT45 要求高位先发 */
  hspi1.Init.TIMode            = SPI_TIMODE_DISABLE;
  hspi1.Init.CRCCalculation    = SPI_CRCCALCULATION_DISABLE;
  hspi1.Init.CRCPolynomial     = 10;

  if (HAL_SPI_Init(&hspi1) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief SPI1 MSP 初始化：时钟、GPIO 复用、片选引脚
  */
void HAL_SPI_MspInit(SPI_HandleTypeDef *spiHandle)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  if (spiHandle->Instance == SPI1)
  {
    __HAL_RCC_SPI1_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();

    /* PA5 = SCK, PA6 = MISO, PA7 = MOSI，复用推挽 */
    GPIO_InitStruct.Pin   = GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7;
    GPIO_InitStruct.Mode  = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    /* PB6 = CS，普通推挽输出，上电默认拉高（不选中） */
    GPIO_InitStruct.Pin   = AT45_CS_PIN;
    GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull  = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(AT45_CS_PORT, &GPIO_InitStruct);

    AT45_CS_HIGH();
  }
}

/**
  * @brief SPI1 MSP 反初始化
  */
void HAL_SPI_MspDeInit(SPI_HandleTypeDef *spiHandle)
{
  if (spiHandle->Instance == SPI1)
  {
    __HAL_RCC_SPI1_CLK_DISABLE();
    HAL_GPIO_DeInit(GPIOA, GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7);
    HAL_GPIO_DeInit(GPIOB, AT45_CS_PIN);
  }
}
