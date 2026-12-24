/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : 9.3.3 ??3??SPI2 + DMA ??? AT45DB041E
  *                   ??? HAL_SPI_TransmitReceive_DMA ???
  *                   ??5 ??????? + 256 ??????????????????
  *                   CPU ??????????????????????
  ******************************************************************************
  * ????????NUCLEO-F103RB????
  *   AT45 SCK  --- PB13 ??SPI2_SCK??
  *   AT45 MISO --- PB14 ??SPI2_MISO??
  *   AT45 MOSI --- PB15 ??SPI2_MOSI??
  *   AT45 CS   --- PB12 ???????????????????
  *   AT45 VCC  --- 3.3V
  *   AT45 GND  --- GND
  *
  * ?????????
  *   1. ?? ID / ???????????????
  *   2. ?????? 0 ??????? 0x00~0xFF ???????
  *   3. ?? DMA ??????? 256 ????????????????
  *   4. ?????????????? DMA ??????????????????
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
#include "spi.h"
#include "at45db.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define TEST_PAGE       0u
#define TEST_LEN        256u
#define DMA_TIMEOUT_MS  50u
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
DMA_HandleTypeDef hdma_spi2_rx;
DMA_HandleTypeDef hdma_spi2_tx;

UART_HandleTypeDef huart2;

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_DMA_Init(void);
static void MX_USART2_UART_Init(void);
/* USER CODE BEGIN PFP */
static uint8_t FlashSelfTest(void);
static uint8_t AT45_WaitDmaDone(uint32_t timeout_ms);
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
  * @brief  ??? DMA ???????
  * @param  timeout_ms: ??????
  * @retval 1 = ?????0 = ?????
  */
static uint8_t AT45_WaitDmaDone(uint32_t timeout_ms)
{
  uint32_t start = HAL_GetTick();

  while (g_at45_dma_result == 0u)
  {
    if ((HAL_GetTick() - start) > timeout_ms)
    {
      return 0u;
    }
  }

  return (g_at45_dma_result == 1u) ? 1u : 0u;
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
  MX_DMA_Init();       /* ??? DMA1 ???????????????? SPI2 */
  MX_SPI2_Init();
  MX_USART2_UART_Init();
  /* USER CODE BEGIN 2 */

  printf("\r\n==============================================\r\n");
  printf(" AT45DB041E DMA Read Test (SPI2)\r\n");
  printf(" SCK=PB13 MISO=PB14 MOSI=PB15 CS=PB12\r\n");
  printf(" DMA1_Ch4=SPI2_RX DMA1_Ch5=SPI2_TX\r\n");
  printf("==============================================\r\n");

  HAL_Delay(100);

  if (FlashSelfTest())
  {
    printf("\r\n>>> SELF TEST PASS <<<\r\n");
  }
  else
  {
    printf("\r\n>>> SELF TEST FAIL <<<\r\n");
    Error_Handler();
  }

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    static uint8_t  rbuf[TEST_LEN];
    static uint8_t  wbuf[TEST_LEN];
    static uint32_t round = 0;
    uint32_t addr = AT45_PAGE_ADDR(TEST_PAGE);
    uint32_t t0, t1;
    uint16_t i;

    /* ??????????????? i ????? = i */
    for (i = 0; i < TEST_LEN; i++)
    {
      wbuf[i] = (uint8_t)i;
    }

    /* ??????? 261 ???? SPI ???? DMA??5 ???????? + 256 ??????? */
    t0 = HAL_GetTick();
    if (AT45_Read_DMA(addr, rbuf, TEST_LEN) == HAL_OK)
    {
      if (AT45_WaitDmaDone(DMA_TIMEOUT_MS))
      {
        t1 = HAL_GetTick();
        round++;
        printf("[DMA #%lu] %s, %lu ms, irq_total=%lu\r\n",
               (unsigned long)round,
               (memcmp(wbuf, rbuf, TEST_LEN) == 0u) ? "OK" : "DATA MISMATCH",
               (unsigned long)(t1 - t0),
               (unsigned long)g_at45_dma_irq_count);
      }
      else
      {
        printf("[DMA] timeout, result=%u\r\n", (unsigned int)g_at45_dma_result);
      }
    }
    else
    {
      printf("[DMA] busy, SPI state=%d\r\n", (int)hspi2.State);
    }

    HAL_GPIO_TogglePin(LD2_GPIO_Port, LD2_Pin);
    HAL_Delay(1000);

    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief  AT45DB041E ???ID????????????DMA ???
  * @retval 1 = ????????0 = ??????????
  */
static uint8_t FlashSelfTest(void)
{
  uint8_t  id[4] = {0};
  uint8_t  wbuf[TEST_LEN];
  uint8_t  rbuf[TEST_LEN];
  uint32_t addr = AT45_PAGE_ADDR(TEST_PAGE);
  uint32_t t0;
  uint16_t i;

  /* ---------- 1. ??????? ---------- */
  printf("1. Status register = 0x%02X\r\n", AT45_ReadStatus());

  /* ---------- 2. ???????????? ID ---------- */
  if (AT45_ReadID(id, 4) != HAL_OK)
  {
    printf("2. Read ID failed (SPI transfer error)\r\n");
    return 0;
  }
  printf("2. ID = %02X %02X %02X %02X\r\n", id[0], id[1], id[2], id[3]);

  if ((id[0] != 0x1F) || (id[1] != 0x24))
  {
    printf("   ID mismatch, expect 1F 24 xx xx\r\n");
    printf("   check wiring: PB13/PB14/PB15/PB12 and 3.3V power\r\n");
    return 0;
  }

  /* ---------- 3. ?????? 0 ? ---------- */
  t0 = HAL_GetTick();
  if (AT45_PageErase(TEST_PAGE) != HAL_OK)
  {
    printf("3. Page erase failed or timeout\r\n");
    return 0;
  }
  printf("3. Page %u erased in %lu ms\r\n",
         (unsigned)TEST_PAGE, (unsigned long)(HAL_GetTick() - t0));

  /* ---------- 4. ???? 0x00~0xFF ??????? ---------- */
  for (i = 0; i < TEST_LEN; i++)
  {
    wbuf[i] = (uint8_t)i;
  }

  t0 = HAL_GetTick();
  if (AT45_BufferWrite(wbuf, TEST_LEN) != HAL_OK)
  {
    printf("4. Buffer write failed\r\n");
    return 0;
  }
  if (AT45_BufferToPage(TEST_PAGE) != HAL_OK)
  {
    printf("4. Buffer to page failed or timeout\r\n");
    return 0;
  }
  printf("4. %u bytes programmed in %lu ms\r\n",
         (unsigned)TEST_LEN, (unsigned long)(HAL_GetTick() - t0));

  /* ---------- 5. DMA ??????? 256 ??? ---------- */
  t0 = HAL_GetTick();
  if (AT45_Read_DMA(addr, rbuf, TEST_LEN) != HAL_OK)
  {
    printf("5. DMA start failed\r\n");
    return 0;
  }
  if (AT45_WaitDmaDone(DMA_TIMEOUT_MS) == 0u)
  {
    printf("5. DMA timeout, result=%u\r\n", (unsigned int)g_at45_dma_result);
    return 0;
  }
  printf("5. DMA read %u bytes done in %lu ms, irq_total=%lu\r\n",
         (unsigned)TEST_LEN,
         (unsigned long)(HAL_GetTick() - t0),
         (unsigned long)g_at45_dma_irq_count);

  printf("   first 16 bytes:");
  for (i = 0; i < 16u; i++)
  {
    printf(" %02X", rbuf[i]);
  }
  printf("\r\n");

  /* ---------- 6. ?????? ---------- */
  if (memcmp(wbuf, rbuf, TEST_LEN) != 0)
  {
    for (i = 0; i < TEST_LEN; i++)
    {
      if (wbuf[i] != rbuf[i])
      {
        printf("   mismatch at offset %u: write %02X, read %02X\r\n",
               (unsigned)i, wbuf[i], rbuf[i]);
        break;
      }
    }
    return 0;
  }

  printf("6. Compare OK (%u bytes)\r\n", (unsigned)TEST_LEN);

  return 1;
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

  /* PB12 ???? HAL_SPI_MspInit ????????????? SPI ?????????? */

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
  /* DMA1_Channel4_IRQn interrupt configuration (SPI2_RX) */
  HAL_NVIC_SetPriority(DMA1_Channel4_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(DMA1_Channel4_IRQn);
  /* DMA1_Channel5??SPI2_TX???????? HAL ??????? DMA ????? */
  HAL_NVIC_SetPriority(DMA1_Channel5_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(DMA1_Channel5_IRQn);

  /* USER CODE BEGIN DMA_Init 1 */

  /* USER CODE END DMA_Init 1 */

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
