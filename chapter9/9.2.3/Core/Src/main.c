/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : 9.3.1 ??1??ADC ????? DMA ???
  *                   ADC1 ??? PA0(IN0) + PB0(IN8)??TIM3 TRGO ?? 1 kHz ??????
  *                   DMA1_Channel1 ????????????????? 200 ?????? CPU ?????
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
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include <string.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define ADC_CH_NUM          2U                              /* ??????????IN0 + IN8 */
#define ADC_SAMPLES_PER_CH  100U                            /* ???????????????? */
#define ADC_BUF_SIZE        (ADC_CH_NUM * ADC_SAMPLES_PER_CH) /* 200 ?????? = 100 ms ???? */
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
ADC_HandleTypeDef hadc1;
DMA_HandleTypeDef hdma_adc1;

TIM_HandleTypeDef htim3;

UART_HandleTypeDef huart2;

/* USER CODE BEGIN PV */
/* DMA ?????????????????????????? PA0?????????? PB0 */
static uint16_t g_adc_dma_buf[ADC_BUF_SIZE];
/* ?????????????????????????????????????? DMA ???????????? */
static uint16_t g_adc_proc_buf[ADC_BUF_SIZE];
/* ?????????DMA ??????????? 1??????????????? 0 */
static volatile uint8_t g_adc_block_ready = 0;
static volatile uint32_t g_adc_irq_count = 0;   /* DMA 完成中断累计次数 */
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_DMA_Init(void);
static void MX_USART2_UART_Init(void);
static void MX_ADC1_Init(void);
static void MX_TIM3_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
/* ????? printf ?? USART2??NUCLEO-F103RB ???? ST-Link ??????? */
int fputc(int ch, FILE *f)
{
    HAL_UART_Transmit(&huart2, (uint8_t *)&ch, 1, HAL_MAX_DELAY);
    return ch;
}
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */
  HAL_StatusTypeDef ret;
  uint32_t block_cnt = 0;
  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_USART2_UART_Init();
  MX_ADC1_Init();
  MX_TIM3_Init();
  /* USER CODE BEGIN 2 */

  printf("\r\n==============================================\r\n");
  printf(" 9.2.3 DMA and peripheral binding demo (ADC1)\r\n");
  printf(" ADC1 IN0(PA0)+IN8(PB0), DMA1_Channel1 circular\r\n");
  printf("==============================================\r\n");

  /* 1. 检查 __HAL_LINKDMA 建立的双向关联：
   *    外设句柄顺着 DMA_Handle 找到通道，DMA 句柄顺着 Parent 找回外设 */
  printf("1. __HAL_LINKDMA binding:\r\n");
  printf("   &hadc1           = 0x%08lX\r\n", (unsigned long)&hadc1);
  printf("   &hdma_adc1       = 0x%08lX\r\n", (unsigned long)&hdma_adc1);
  printf("   hadc1.DMA_Handle = 0x%08lX\r\n", (unsigned long)hadc1.DMA_Handle);
  printf("   hdma_adc1.Parent = 0x%08lX\r\n", (unsigned long)hdma_adc1.Parent);
  printf("   two-way link: %s\r\n",
         ((hadc1.DMA_Handle == &hdma_adc1) && (hdma_adc1.Parent == &hadc1)) ? "OK" : "FAIL");

  /* 2. Instance 由 CubeMX 指定，DmaBaseAddress / ChannelIndex 由 HAL_DMA_Init 反算 */
  printf("2. Channel fields after HAL_DMA_Init:\r\n");
  printf("   Instance       = 0x%08lX (DMA1_Channel1 = 0x%08lX)\r\n",
         (unsigned long)hdma_adc1.Instance, (unsigned long)DMA1_Channel1);
  printf("   DmaBaseAddress = 0x%08lX (DMA1          = 0x%08lX)\r\n",
         (unsigned long)hdma_adc1.DmaBaseAddress, (unsigned long)DMA1);
  printf("   ChannelIndex   = %lu, State = %d (1 = READY)\r\n",
         (unsigned long)hdma_adc1.ChannelIndex, (int)hdma_adc1.State);

  /* F1 的 ADC 上电后先自校准，否则采样值带固定偏差 */
  HAL_ADCEx_Calibration_Start(&hadc1);

  /* 3. 启动只调外设侧函数：它内部依次完成 挂 DMA 回调 -> HAL_DMA_Start_IT -> 打开 ADC 的 DMA 请求位 */
  ret = HAL_ADC_Start_DMA(&hadc1, (uint32_t *)g_adc_dma_buf, ADC_BUF_SIZE);
  printf("3. HAL_ADC_Start_DMA ret = %d, DMA State = %d (2 = BUSY)\r\n",
         (int)ret, (int)hdma_adc1.State);

  /* TIM3 TRGO 1 kHz 触发 ADC，转换结果由 DMA 自动搬走 */
  HAL_TIM_Base_Start(&htim3);
  HAL_Delay(300);

  /* 4. 通道正在搬运时不要再自己启动 DMA：HAL_DMA_Start_IT 直接返回 HAL_BUSY */
  ret = HAL_DMA_Start_IT(&hdma_adc1, (uint32_t)&ADC1->DR,
                         (uint32_t)g_adc_dma_buf, ADC_BUF_SIZE);
  printf("4. manual HAL_DMA_Start_IT while running: ret = %d (2 = HAL_BUSY)\r\n", (int)ret);

  /* 5. 停止也走外设侧函数：它同时关闭 ADC 的 DMA 请求位并回收通道 */
  HAL_TIM_Base_Stop(&htim3);
  ret = HAL_ADC_Stop_DMA(&hadc1);
  printf("5. HAL_ADC_Stop_DMA ret = %d, DMA State = %d (1 = READY)\r\n",
         (int)ret, (int)hdma_adc1.State);

  /* 6. 通道回到 READY 后即可重新启动，随后进入持续采集 */
  ret = HAL_ADC_Start_DMA(&hadc1, (uint32_t *)g_adc_dma_buf, ADC_BUF_SIZE);
  HAL_TIM_Base_Start(&htim3);
  printf("6. restart ret = %d, DMA State = %d\r\n", (int)ret, (int)hdma_adc1.State);
  printf(">>> binding demo done, printing one line per second <<<\r\n");

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* CPU 只在 DMA 搬满一块后被唤醒，搬运期间可以做别的事 */
    if (g_adc_block_ready)
    {
      uint32_t sum0 = 0, sum1 = 0;
      uint32_t i;

      g_adc_block_ready = 0;

      for (i = 0; i < ADC_SAMPLES_PER_CH; i++)
      {
        sum0 += g_adc_proc_buf[2 * i];       /* PA0 / IN0 */
        sum1 += g_adc_proc_buf[2 * i + 1];   /* PB0 / IN8 */
      }

      block_cnt++;
      HAL_GPIO_TogglePin(LD2_GPIO_Port, LD2_Pin);

      /* 每 10 块（约 1 s）打印一次两通道均值与累计中断次数 */
      if ((block_cnt % 10U) == 0U)
      {
        uint32_t avg0 = sum0 / ADC_SAMPLES_PER_CH;
        uint32_t avg1 = sum1 / ADC_SAMPLES_PER_CH;

        printf("[%6lu ms] irq=%4lu PA0 avg=%4lu (%4lu mV) | PB0 avg=%4lu (%4lu mV)\r\n",
               (unsigned long)HAL_GetTick(), (unsigned long)g_adc_irq_count,
               (unsigned long)avg0, (unsigned long)(avg0 * 3300UL / 4096UL),
               (unsigned long)avg1, (unsigned long)(avg1 * 3300UL / 4096UL));
      }
    }

    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
  PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_ADC;
  PeriphClkInit.AdcClockSelection = RCC_ADCPCLK2_DIV6;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief ADC1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_ADC1_Init(void)
{

  /* USER CODE BEGIN ADC1_Init 0 */

  /* USER CODE END ADC1_Init 0 */

  ADC_ChannelConfTypeDef sConfig = {0};

  /* USER CODE BEGIN ADC1_Init 1 */

  /* USER CODE END ADC1_Init 1 */

  /** Common config
  */
  hadc1.Instance = ADC1;
  hadc1.Init.ScanConvMode = ADC_SCAN_DISABLE;
  hadc1.Init.ContinuousConvMode = ENABLE;
  hadc1.Init.DiscontinuousConvMode = DISABLE;
  hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc1.Init.NbrOfConversion = 1;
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
  /* USER CODE BEGIN ADC1_Init 2 */

  /* USER CODE END ADC1_Init 2 */

}

static void MX_TIM3_Init(void)
{

  /* USER CODE BEGIN TIM3_Init 0 */

  /* USER CODE END TIM3_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM3_Init 1 */

  /* USER CODE END TIM3_Init 1 */
  htim3.Instance = TIM3;
  htim3.Init.Prescaler = 71;                              /* 72 MHz / 72 = 1 MHz */
  htim3.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim3.Init.Period = 999;                                /* 1 MHz / 1000 = 1 kHz */
  htim3.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim3.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim3) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim3, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_UPDATE;    /* ?????????? TRGO */
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim3, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM3_Init 2 */

  /* USER CODE END TIM3_Init 2 */

}

/**
  * @brief USART2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART2_UART_Init(void)
{

  /* USER CODE BEGIN USART2_Init 0 */

  /* USER CODE END USART2_Init 0 */

  /* USER CODE BEGIN USART2_Init 1 */

  /* USER CODE END USART2_Init 1 */
  huart2.Instance = USART2;
  huart2.Init.BaudRate = 115200;
  huart2.Init.WordLength = UART_WORDLENGTH_8B;
  huart2.Init.StopBits = UART_STOPBITS_1;
  huart2.Init.Parity = UART_PARITY_NONE;
  huart2.Init.Mode = UART_MODE_TX_RX;
  huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart2.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART2_Init 2 */

  /* USER CODE END USART2_Init 2 */

}

/**
  * Enable DMA controller clock
  */
static void MX_DMA_Init(void)
{

  /* DMA controller clock enable */
  __HAL_RCC_DMA1_CLK_ENABLE();

  /* DMA interrupt init */
  /* DMA1_Channel1_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA1_Channel1_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(DMA1_Channel1_IRQn);

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
/* USER CODE BEGIN MX_GPIO_Init_1 */
/* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin : LD2_Pin */
  GPIO_InitStruct.Pin = LD2_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(LD2_GPIO_Port, &GPIO_InitStruct);

/* USER CODE BEGIN MX_GPIO_Init_2 */
/* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */
/**
  * @brief  ADC ?????? DMA ???????????????? ADC_BUF_SIZE ????????????
  * @param  hadc: ADC ???
  * @retval None
  * @note   ??????? DMA ????????????????????? + ????????
  *         ????????????????????????????????
  */
void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *hadc)
{
  if (hadc->Instance == ADC1)
  {
    /* DMA 每搬满一块才进一次回调：搬出数据、计数、置标志，三件事都在这完成 */
    memcpy(g_adc_proc_buf, g_adc_dma_buf, sizeof(g_adc_dma_buf));
    g_adc_irq_count++;
    g_adc_block_ready = 1;
  }
}

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}

#ifdef  USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
