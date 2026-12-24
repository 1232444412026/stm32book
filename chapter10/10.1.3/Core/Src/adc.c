/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    adc.c
  * @brief   This file provides code for the configuration
  *          of the ADC instances.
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
/* Includes ------------------------------------------------------------------*/
#include "adc.h"

/* USER CODE BEGIN 0 */

/* DMA 搬运缓冲区：buf[0] = Rank1(IN0/PA0)，buf[1] = Rank2(IN8/PB0) */
static volatile uint16_t g_adc_dma_buf[2] = {0U, 0U};

/* 两路 ADC 全局结果变量：volatile 保证每次循环都从内存读写，避免被优化 */
volatile uint16_t g_adc_pa0_raw  = 0U;     /* PA0 / ADC1_IN0 原始码值 */
volatile uint16_t g_adc_pb0_raw  = 0U;     /* PB0 / ADC1_IN8 原始码值 */
volatile float    g_adc_pa0_volt = 0.0f;   /* PA0 电压（V） */
volatile float    g_adc_pb0_volt = 0.0f;   /* PB0 电压（V） */

/* USER CODE END 0 */

ADC_HandleTypeDef hadc1;
DMA_HandleTypeDef hdma_adc1;

/* ADC1 init function */
void MX_ADC1_Init(void)
{

  /* USER CODE BEGIN ADC1_Init 0 */

  /* USER CODE END ADC1_Init 0 */

  ADC_ChannelConfTypeDef sConfig = {0};

  /* USER CODE BEGIN ADC1_Init 1 */

  /* USER CODE END ADC1_Init 1 */

  /** Common config
  */
  hadc1.Instance = ADC1;
  hadc1.Init.ScanConvMode = ADC_SCAN_ENABLE;
  hadc1.Init.ContinuousConvMode = ENABLE;
  hadc1.Init.DiscontinuousConvMode = DISABLE;
  hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc1.Init.NbrOfConversion = 2;
  if (HAL_ADC_Init(&hadc1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Regular Channel
  */
  sConfig.Channel = ADC_CHANNEL_0;
  sConfig.Rank = ADC_REGULAR_RANK_1;
  sConfig.SamplingTime = ADC_SAMPLETIME_1CYCLE_5;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Regular Channel
  */
  sConfig.Channel = ADC_CHANNEL_8;
  sConfig.Rank = ADC_REGULAR_RANK_2;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN ADC1_Init 2 */

  /* USER CODE END ADC1_Init 2 */

}

void HAL_ADC_MspInit(ADC_HandleTypeDef* adcHandle)
{

  GPIO_InitTypeDef GPIO_InitStruct = {0};
  if(adcHandle->Instance==ADC1)
  {
  /* USER CODE BEGIN ADC1_MspInit 0 */

  /* USER CODE END ADC1_MspInit 0 */
    /* ADC1 clock enable */
    __HAL_RCC_ADC1_CLK_ENABLE();

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    /**ADC1 GPIO Configuration
    PA0-WKUP     ------> ADC1_IN0
    PB0     ------> ADC1_IN8
    */
    GPIO_InitStruct.Pin = GPIO_PIN_0;
    GPIO_InitStruct.Mode = GPIO_MODE_ANALOG;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = GPIO_PIN_0;
    GPIO_InitStruct.Mode = GPIO_MODE_ANALOG;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

    /* ADC1 DMA Init */
    /* ADC1 Init */
    hdma_adc1.Instance = DMA1_Channel1;
    hdma_adc1.Init.Direction = DMA_PERIPH_TO_MEMORY;
    hdma_adc1.Init.PeriphInc = DMA_PINC_DISABLE;
    hdma_adc1.Init.MemInc = DMA_MINC_ENABLE;
    hdma_adc1.Init.PeriphDataAlignment = DMA_PDATAALIGN_HALFWORD;
    hdma_adc1.Init.MemDataAlignment = DMA_MDATAALIGN_HALFWORD;
    hdma_adc1.Init.Mode = DMA_CIRCULAR;
    hdma_adc1.Init.Priority = DMA_PRIORITY_MEDIUM;
    if (HAL_DMA_Init(&hdma_adc1) != HAL_OK)
    {
      Error_Handler();
    }

    __HAL_LINKDMA(adcHandle,DMA_Handle,hdma_adc1);

  /* USER CODE BEGIN ADC1_MspInit 1 */

  /* USER CODE END ADC1_MspInit 1 */
  }
}

void HAL_ADC_MspDeInit(ADC_HandleTypeDef* adcHandle)
{

  if(adcHandle->Instance==ADC1)
  {
  /* USER CODE BEGIN ADC1_MspDeInit 0 */

  /* USER CODE END ADC1_MspDeInit 0 */
    /* Peripheral clock disable */
    __HAL_RCC_ADC1_CLK_DISABLE();

    /**ADC1 GPIO Configuration
    PA0-WKUP     ------> ADC1_IN0
    PB0     ------> ADC1_IN8
    */
    HAL_GPIO_DeInit(GPIOA, GPIO_PIN_0);

    HAL_GPIO_DeInit(GPIOB, GPIO_PIN_0);

    /* ADC1 DMA DeInit */
    HAL_DMA_DeInit(adcHandle->DMA_Handle);
  /* USER CODE BEGIN ADC1_MspDeInit 1 */

  /* USER CODE END ADC1_MspDeInit 1 */
  }
}

/* USER CODE BEGIN 1 */

/**
  * @brief  ADC1 两通道驱动初始化
  * @retval 无
  * @note   1) 保留 CubeMX 的扫描模式：Rank1 = IN0(PA0)，Rank2 = IN8(PB0)；
  *         2) 关闭连续转换并把 DMA 改为普通模式，使每次读取只搬运一个完整序列；
  *         3) 调用 HAL_ADCEx_Calibration_Start() 做 ADC 自校准，减小零点误差。
  */
void BSP_ADC_Init(void)
{
  /* 1. 单次序列转换：每次 ReadAll 触发一次 Rank1 → Rank2 的完整扫描 */
  hadc1.Init.ContinuousConvMode = DISABLE;
  if (HAL_ADC_Init(&hadc1) != HAL_OK)
  {
    Error_Handler();
  }

  /* 2. DMA 普通模式：搬完 2 个通道即结束，不会循环覆盖缓冲区 */
  hdma_adc1.Init.Mode = DMA_NORMAL;
  if (HAL_DMA_Init(&hdma_adc1) != HAL_OK)
  {
    Error_Handler();
  }

  /* 3. ADC 自校准（F1 上电后执行一次即可） */
  if (HAL_ADCEx_Calibration_Start(&hadc1) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief  阻塞式读取 PA0(IN0)、PB0(IN8) 两路 ADC，并换算成电压
  * @retval 无
  * @note   一次调用触发一个完整扫描序列：Rank1(IN0) → Rank2(IN8)，
  *         DMA1_Channel1 把两个结果搬到 g_adc_dma_buf 后结束；
  *         电压换算公式：V = raw × 3.3 / 4096
  */
void BSP_ADC_ReadAll(void)
{
  uint32_t tickstart = HAL_GetTick();

  /* 1. 清除上一次的转换完成状态，避免误判 */
  CLEAR_BIT(hadc1.State, HAL_ADC_STATE_REG_EOC);

  /* 2. 启动 ADC1 + DMA，一次搬运 2 个通道的转换结果 */
  if (HAL_ADC_Start_DMA(&hadc1, (uint32_t *)g_adc_dma_buf, 2U) != HAL_OK)
  {
    return;
  }

  /* 3. 阻塞等待 DMA 传输完成（整个扫描序列结束） */
  while (HAL_IS_BIT_CLR(hadc1.State, HAL_ADC_STATE_REG_EOC))
  {
    if ((HAL_GetTick() - tickstart) > BSP_ADC_TIMEOUT)
    {
      break;
    }
  }

  /* 4. 停止本次转换，释放 ADC 与 DMA */
  HAL_ADC_Stop_DMA(&hadc1);

  /* 5. 取缓冲区结果：buf[0] = IN0(PA0)，buf[1] = IN8(PB0) */
  g_adc_pa0_raw = g_adc_dma_buf[0];
  g_adc_pb0_raw = g_adc_dma_buf[1];

  /* 6. 原始码值换算为电压：V = raw × 3.3V / 4096 */
  g_adc_pa0_volt = (float)g_adc_pa0_raw * BSP_ADC_VREF / BSP_ADC_FULL_SCALE;
  g_adc_pb0_volt = (float)g_adc_pb0_raw * BSP_ADC_VREF / BSP_ADC_FULL_SCALE;
}

/* USER CODE END 1 */
