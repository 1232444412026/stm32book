/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : 第 11 章 综合项目实战??智能环境监测站（裸机方案）
  ******************************************************************************
  * 主流程：初始化 CubeMX 外设 → 应用层初始化 → 进入非阻塞主循环。
  * 业务逻辑全部在 app_main.c 中，main.c 只负责“搭台子”。
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "dma.h"
#include "i2c.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* USER CODE BEGIN Includes */
#include "app_main.h"
/* USER CODE END Includes */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{
  /* MCU 初始化：复位外设、初始化 Flash 接口与 SysTick（1 ms） */
  HAL_Init();

  /* 配置系统时钟：HSE 8 MHz × 9 = 72 MHz */
  SystemClock_Config();

  /* 初始化所有 CubeMX 配置的外设 */
  MX_GPIO_Init();
  MX_DMA_Init();        /* 必须先于 USART1，否则 USART1_RX 的 DMA 句柄未初始化 */
  MX_I2C1_Init();
  MX_TIM2_Init();
  MX_USART1_UART_Init();   /* ESP8266 通信（PA9/PA10） */
  MX_USART2_UART_Init();   /* printf 调试口（板载 VCP，PA2/PA3） */

  /* USER CODE BEGIN 2 */
  App_Init();           /* 应用层初始化：驱动、显示、WiFi */
  /* USER CODE END 2 */

  /* 主循环 */
  while (1)
  {
    /* USER CODE BEGIN 3 */
    App_Loop();         /* 非阻塞调度采集、显示、上传、报警 */
    /* USER CODE END 3 */
  }
}

/**
  * @brief 系统时钟配置
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState       = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState       = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState   = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource  = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL     = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  RCC_ClkInitStruct.ClockType      = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
                                   | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource   = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider  = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  错误处理：关闭中断后死循环，便于调试器定位
  */
void Error_Handler(void)
{
  __disable_irq();
  while (1)
  {
  }
}

#ifdef  USE_FULL_ASSERT
void assert_failed(uint8_t *file, uint32_t line)
{
  (void)file;
  (void)line;
}
#endif /* USE_FULL_ASSERT */
