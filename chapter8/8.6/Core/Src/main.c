/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : AT45DB041E DataFlash 读写测试（SPI1）
  ******************************************************************************
  * 硬件连接（NUCLEO-F103RB）：
  *   AT45 SCK  --- PA5  （SPI1_SCK，与板载 LD2 复用，通信时 LED 会闪）
  *   AT45 MISO --- PA6  （SPI1_MISO）
  *   AT45 MOSI --- PA7  （SPI1_MOSI）
  *   AT45 CS   --- PB6  （软件片选，低电平选中）
  *   AT45 VCC  --- 3.3V
  *   AT45 GND  --- GND
  *
  * 测试流程：
  *   1. 读状态寄存器，确认器件空闲（bit7 = 1）
  *   2. 读制造商/器件 ID，期望 1F 24
  *   3. 擦除第 0 页
  *   4. 把 256 字节递增数据写入缓冲 1，再编程到第 0 页
  *   5. 从第 0 页回读并逐字节比较
  *   6. 结果通过串口输出（LD2 已被 SCK 占用，不再用作指示灯）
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
/* 测试用的页号与长度：第 0 页前 256 字节 */
#define TEST_PAGE       0u
#define TEST_LEN        256u
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
UART_HandleTypeDef huart2;

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_USART2_UART_Init(void);
/* USER CODE BEGIN PFP */
static uint8_t FlashSelfTest(void);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* 重定向 printf 到 USART2（NUCLEO-F103RB 板载 ST-Link 虚拟串口） */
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
  MX_SPI1_Init();
  MX_USART2_UART_Init();
  /* USER CODE BEGIN 2 */

  printf("\r\n==============================================\r\n");
  printf(" AT45DB041E DataFlash Test (SPI1)\r\n");
  printf(" SCK=PA5 MISO=PA6 MOSI=PA7 CS=PB6\r\n");
  printf("==============================================\r\n");

  /* 等待 DataFlash 上电稳定 */
  HAL_Delay(100);

  /* 执行完整自检：状态 -> ID -> 擦除 -> 写入 -> 回读校验 */
  if (FlashSelfTest())
  {
    printf("\r\n>>> TEST PASS <<<\r\n");
  }
  else
  {
    printf("\r\n>>> TEST FAIL <<<\r\n");
  }

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* PA5 已作为 SCK 使用，不能再驱动 LD2，结果只通过串口观察 */
    HAL_Delay(1000);

    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief  AT45DB041E 自检
  * @retval 1 = 全部通过，0 = 任一步骤失败
  * @note   每一步都打印到串口，便于在没有逻辑分析仪时定位问题
  */
static uint8_t FlashSelfTest(void)
{
  uint8_t  id[4] = {0};
  uint8_t  wbuf[TEST_LEN];
  uint8_t  rbuf[TEST_LEN];
  uint32_t addr = AT45_PAGE_ADDR(TEST_PAGE);   /* 第 0 页起始地址 */
  uint32_t t0;
  uint16_t i;

  /* ---------- 1. 读状态寄存器 ---------- */
  printf("1. Status register = 0x%02X\r\n", AT45_ReadStatus());

  /* ---------- 2. 读制造商与器件 ID ---------- */
  if (AT45_ReadID(id, 4) != HAL_OK)
  {
    printf("2. Read ID failed (SPI transfer error)\r\n");
    return 0;
  }
  printf("2. ID = %02X %02X %02X %02X\r\n", id[0], id[1], id[2], id[3]);

  if ((id[0] != 0x1F) || (id[1] != 0x24))
  {
    printf("   ID mismatch, expect 1F 24 xx xx\r\n");
    printf("   check wiring: SCK/MISO/MOSI/CS and 3.3V power\r\n");
    return 0;
  }

  /* ---------- 3. 擦除第 0 页 ---------- */
  t0 = HAL_GetTick();
  if (AT45_PageErase(TEST_PAGE) != HAL_OK)
  {
    printf("3. Page erase failed or timeout\r\n");
    return 0;
  }
  printf("3. Page %u erased in %lu ms\r\n",
         (unsigned)TEST_PAGE, (unsigned long)(HAL_GetTick() - t0));

  /* ---------- 4. 写缓冲 1，再编程到第 0 页 ---------- */
  /* 递增图案：第 i 个字节 = i，方便看出错位置 */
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

  /* ---------- 5. 回读并比较 ---------- */
  if (AT45_Read(addr, rbuf, TEST_LEN) != HAL_OK)
  {
    printf("5. Read back failed\r\n");
    return 0;
  }

  printf("5. Read back (first 16 bytes):");
  for (i = 0; i < 16u; i++)
  {
    printf(" %02X", rbuf[i]);
  }
  printf("\r\n");

  if (memcmp(wbuf, rbuf, TEST_LEN) != 0)
  {
    /* 打印第一个不一致的位置，便于分析 */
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
/* USER CODE BEGIN MX_GPIO_Init_1 */
/* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /* PA5/PA6/PA7、PB6 由 HAL_SPI_MspInit() 配置，此处不再重复 */

/* USER CODE BEGIN MX_GPIO_Init_2 */
/* USER CODE END MX_GPIO_Init_2 */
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
