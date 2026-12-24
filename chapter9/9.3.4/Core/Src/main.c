/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : 9.3.4 ??4??DMA ?????????????
  *                   ?? DMA1_Channel1 ?? Memory-to-Memory ?????????
  *                   ????????????CPU ????????????????????
  *                   ???? DWT ??????????????? CPU memcpy ??????
  ******************************************************************************
  * ?????
  *   1. ??????????????????????????????????????
  *   2. DWT->CYCCNT ?? HCLK??72 MHz????????1 ??????? 13.9 ns
  *   3. ??????????????????? DMA ?????????????????
  *      ???????????????????????? CPU ??????????????????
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
#define BUF_WORDS    512u          /* ??????? 512 ???? = 2 KB */
#define BENCH_ROUNDS 20u           /* ?????????????? */
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
DMA_HandleTypeDef hdma_memtomem_dma1_channel1;

UART_HandleTypeDef huart2;

/* USER CODE BEGIN PV */
/* ??????????????Y?????4 ????????DMA ????? Word ??????? */
static uint32_t g_src[BUF_WORDS] __attribute__((aligned(4)));
static uint32_t g_dst[BUF_WORDS] __attribute__((aligned(4)));

static volatile uint8_t  g_dma_done = 0;        /* 1 = ?????????? */
static volatile uint32_t g_dma_cplt_count = 0;  /* ??????????? */
static volatile uint8_t  g_dma_error = 0;       /* 1 = ??????????? */
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_DMA_Init(void);
static void MX_USART2_UART_Init(void);
/* USER CODE BEGIN PFP */
static void DWT_Init(void);
static uint8_t DMA_Copy(const uint32_t *src, uint32_t *dst, uint16_t words);
static void DMA_M2M_CpltCallback(DMA_HandleTypeDef *hdma);
static void DMA_M2M_ErrorCallback(DMA_HandleTypeDef *hdma);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
/* ????? printf ?? USART2??NUCLEO-F103RB ???? ST-Link ??????? */
int fputc(int ch, FILE *f)
{
    HAL_UART_Transmit(&huart2, (uint8_t *)&ch, 1, HAL_MAX_DELAY);
    return ch;
}

/**
  * @brief  ??? DWT ???????????Cortex-M3 ?????????????????????h
  * @note   CYCCNT ??? HCLK ????? 1??72 MHz ?? 1 ??????? 13.9 ns
  */
static void DWT_Init(void)
{
  CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
  DWT->CYCCNT = 0;
  DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

/**
  * @brief  ??????????????? DMA ????
  * @param  src  : ????
  * @param  dst  : ?????
  * @param  words: ???????????????????? Word ??????????????
  * @retval 1 = ?????????0 = DMA ??????????
  */
static uint8_t DMA_Copy(const uint32_t *src, uint32_t *dst, uint16_t words)
{
  if (HAL_DMA_GetState(&hdma_memtomem_dma1_channel1) != HAL_DMA_STATE_READY)
  {
    return 0;
  }

  g_dma_done = 0;
  g_dma_error = 0;

  /* ?????????????????????????????????? */
  hdma_memtomem_dma1_channel1.XferCpltCallback  = DMA_M2M_CpltCallback;
  hdma_memtomem_dma1_channel1.XferErrorCallback = DMA_M2M_ErrorCallback;

  return (HAL_DMA_Start_IT(&hdma_memtomem_dma1_channel1,
                           (uint32_t)src, (uint32_t)dst, words) == HAL_OK) ? 1u : 0u;
}

/**
  * @brief  DMA ?????????
  */
static void DMA_M2M_CpltCallback(DMA_HandleTypeDef *hdma)
{
  (void)hdma;
  g_dma_cplt_count++;
  g_dma_done = 1;
}

/**
  * @brief  DMA ??????????????????????????????????
  */
static void DMA_M2M_ErrorCallback(DMA_HandleTypeDef *hdma)
{
  (void)hdma;
  g_dma_error = 1;
  g_dma_done = 1;
}

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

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
  MX_DMA_Init();          /* ???????? DMA ????????????? */
  MX_USART2_UART_Init();
  /* USER CODE BEGIN 2 */

  printf("\r\n==============================================\r\n");
  printf(" DMA Memory-to-Memory Copy Test\r\n");
  printf(" DMA1_Channel1, Word x %u, %u rounds\r\n",
         (unsigned)BUF_WORDS, (unsigned)BENCH_ROUNDS);
  printf("==============================================\r\n");

  DWT_Init();

  /* ???????????? 16 ??????????? 16 ?????????????????? */
  {
    uint16_t i;
    for (i = 0; i < BUF_WORDS; i++)
    {
      g_src[i] = 0xA5A50000u | (uint32_t)i;
    }
  }

  /* ---------- ?????????DMA ????????????? 8 ???? ---------- */
  memset(g_dst, 0, sizeof(g_dst));
  if (DMA_Copy(g_src, g_dst, BUF_WORDS) == 0u)
  {
    printf("DMA start failed\r\n");
    Error_Handler();
  }
  while (g_dma_done == 0u)
  {
  }

  printf("single DMA copy: %s\r\n",
         (memcmp(g_src, g_dst, sizeof(g_dst)) == 0) ? "OK" : "MISMATCH");
  printf("first 8 words:");
  {
    uint8_t i;
    for (i = 0; i < 8u; i++)
    {
      printf(" %08lX", (unsigned long)g_dst[i]);
    }
  }
  printf("\r\n\r\n");

  /* ---------- ????????DMA ?? memcpy ???? 20 ?? ---------- */
  {
    uint32_t dma_cycles = 0;
    uint32_t mem_cycles = 0;
    uint32_t dma_spin   = 0;
    uint8_t  all_ok     = 1;
    uint8_t  r;

    for (r = 0; r < BENCH_ROUNDS; r++)
    {
      uint32_t t0;
      uint32_t t1;
      uint32_t spin = 0;

      /* ---- DMA ???? ---- */
      memset(g_dst, 0, sizeof(g_dst));
      t0 = DWT->CYCCNT;
      if (DMA_Copy(g_src, g_dst, BUF_WORDS) == 0u)
      {
        printf("DMA busy at round %u\r\n", (unsigned)r);
        Error_Handler();
      }
      while (g_dma_done == 0u)
      {
        spin++;                 /* CPU ????????????????????????? */
      }
      t1 = DWT->CYCCNT;

      dma_cycles += (t1 - t0);
      dma_spin   += spin;

      if ((g_dma_error != 0u) || (memcmp(g_src, g_dst, sizeof(g_dst)) != 0))
      {
        all_ok = 0;
      }

      /* ---- CPU memcpy ---- */
      memset(g_dst, 0, sizeof(g_dst));
      t0 = DWT->CYCCNT;
      memcpy(g_dst, g_src, sizeof(g_src));
      t1 = DWT->CYCCNT;

      mem_cycles += (t1 - t0);

      if (memcmp(g_src, g_dst, sizeof(g_dst)) != 0)
      {
        all_ok = 0;
      }
    }

    printf("verify: %s\r\n", (all_ok != 0u) ? "PASS" : "FAIL");
    printf("DMA   : avg %lu cycles = %lu us, spin=%lu\r\n",
           (unsigned long)(dma_cycles / BENCH_ROUNDS),
           (unsigned long)(dma_cycles / BENCH_ROUNDS / 72u),
           (unsigned long)(dma_spin / BENCH_ROUNDS));
    printf("memcpy: avg %lu cycles = %lu us\r\n",
           (unsigned long)(mem_cycles / BENCH_ROUNDS),
           (unsigned long)(mem_cycles / BENCH_ROUNDS / 72u));
    printf("ratio : DMA is %lu%% of memcpy time\r\n",
           (unsigned long)((dma_cycles * 100u) / mem_cycles));
    printf("irq_total = %lu (expect %u)\r\n",
           (unsigned long)g_dma_cplt_count, (unsigned)(BENCH_ROUNDS + 1u));
    printf("\r\nNote: %u-byte copy - DMA vs memcpy depends on compiler optimization;\r\n",
           (unsigned)(BUF_WORDS * 4u));
    printf("      DMA wins when the CPU must keep working during the transfer.\r\n");
  }

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    HAL_GPIO_TogglePin(LD2_GPIO_Port, LD2_Pin);
    HAL_Delay(500);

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

/**
  * @brief DMA Initialization Function
  * @param None
  * @retval None
  */
static void MX_DMA_Init(void)
{

  /* USER CODE BEGIN DMA_Init 0 */

  /* USER CODE END DMA_Init 0 */

  /* DMA controller clock enable */
  __HAL_RCC_DMA1_CLK_ENABLE();

  /* DMA interrupt init */
  /* DMA1_Channel1_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA1_Channel1_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(DMA1_Channel1_IRQn);

  /* USER CODE BEGIN DMA_Init 1 */

  /* USER CODE END DMA_Init 1 */

  /* ???????????????????????? MX_DMA_Init ?????? */
  hdma_memtomem_dma1_channel1.Instance = DMA1_Channel1;
  hdma_memtomem_dma1_channel1.Init.Direction = DMA_MEMORY_TO_MEMORY;
  hdma_memtomem_dma1_channel1.Init.PeriphInc = DMA_PINC_ENABLE;
  hdma_memtomem_dma1_channel1.Init.MemInc = DMA_MINC_ENABLE;
  hdma_memtomem_dma1_channel1.Init.PeriphDataAlignment = DMA_PDATAALIGN_WORD;
  hdma_memtomem_dma1_channel1.Init.MemDataAlignment = DMA_MDATAALIGN_WORD;
  hdma_memtomem_dma1_channel1.Init.Mode = DMA_NORMAL;
  hdma_memtomem_dma1_channel1.Init.Priority = DMA_PRIORITY_VERY_HIGH;
  if (HAL_DMA_Init(&hdma_memtomem_dma1_channel1) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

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
  * @param  line: assert_param error source line number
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
