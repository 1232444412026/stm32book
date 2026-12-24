/**
  ******************************************************************************
  * @file    main.c
  * @brief   NUCLEO-F103RB 板载 PA5 (LD2) 2Hz 闪烁
  *          闪烁频率 2Hz：一个完整亮灭周期为 500ms，
  *          因此每 250ms 翻转一次 GPIO 输出电平
  *          使用 STM32 HAL 库，基于 HAL_Delay 的 GPIO 软件翻转
  ******************************************************************************
  */

/* 头文件 ------------------------------------------------------------------*/
#include "main.h"

/* 私有函数声明 ------------------------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);

/**
  * @brief  主函数
  * @note   初始化 HAL 库、系统时钟、GPIO，然后在主循环中翻转 PA5 实现 2Hz 闪烁
  * @param  无
  * @retval 无
  */
int main(void)
{
  /* STM32F103xB HAL 库初始化：
       - 配置 Flash 预取指
       - SysTick 定时器默认作为时基源，1ms 产生一次中断
       - 配置 NVIC 优先级，组数为 4
       - 调用 HAL_MspInit 进行底层初始化
  */
  HAL_Init();

  /* 配置系统时钟，SYSCLK = 64 MHz */
  SystemClock_Config();

  /* 初始化 GPIO，将 PA5 配置为推挽输出 */
  MX_GPIO_Init();

  /* 主循环：不断翻转 PA5，每 250ms 翻转一次
     亮 250ms + 灭 250ms = 周期 500ms，即闪烁频率为 2Hz */
  while (1)
  {
    /* 翻转 PA5 引脚电平（LD2 亮/灭切换） */
    HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_5);

    /* 延时 250ms（HAL 时基以 1ms 为单位，250 即延时 250ms） */
    HAL_Delay(250);
  }
}

/**
  * @brief  GPIO 初始化函数
  * @note   使能 GPIOA 端口时钟，将 PA5 配置为推挽输出模式。
  *         NUCLEO-F103RB 板载用户
  *         LED (LD2) 连接在 PA5，通过电平翻转实现闪烁
  * @param  无
  * @retval 无
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  /* 使能 GPIOA 端口时钟 */
  __HAL_RCC_GPIOA_CLK_ENABLE();

  /* 配置 PA5：推挽输出、无上下拉、高速翻转 */
  GPIO_InitStruct.Pin   = GPIO_PIN_5;
  GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;    /* 推挽输出模式 */
  GPIO_InitStruct.Pull  = GPIO_NOPULL;             /* 不使用上拉/下拉 */
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;    /* 高速翻转 */
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /* 初始输出低电平（LED 上电默认熄灭） */
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_RESET);
}

/**
  * @brief  系统时钟配置函数
  *         时钟来源 = PLL (HSI/2)
  *         SYSCLK    = 64 MHz
  *         HCLK      = 64 MHz (AHB 预分频系数 = 1)
  *         PCLK1     = 32 MHz (APB1 预分频系数 = 2)
  *         PCLK2     = 64 MHz (APB2 预分频系数 = 1)
  *         PLLMUL    = 16  (PLLCLK = (HSI/2) * 16 = 4 * 16 = 64 MHz)
  *         Flash 等待周期 = 2
  * @param  无
  * @retval 无
  */
void SystemClock_Config(void)
{
  RCC_ClkInitTypeDef clkinitstruct = {0};
  RCC_OscInitTypeDef oscinitstruct = {0};

  /* 配置 PLL，PLLCLK = (HSI / 2) * PLLMUL = (8 / 2) * 16 = 64 MHz */
  oscinitstruct.OscillatorType      = RCC_OSCILLATORTYPE_HSI;
  oscinitstruct.HSEState            = RCC_HSE_OFF;
  oscinitstruct.LSEState            = RCC_LSE_OFF;
  oscinitstruct.HSIState            = RCC_HSI_ON;
  oscinitstruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  oscinitstruct.HSEPredivValue      = RCC_HSE_PREDIV_DIV1;
  oscinitstruct.PLL.PLLState        = RCC_PLL_ON;
  oscinitstruct.PLL.PLLSource       = RCC_PLLSOURCE_HSI_DIV2;
  oscinitstruct.PLL.PLLMUL          = RCC_PLL_MUL16;
  if (HAL_RCC_OscConfig(&oscinitstruct) != HAL_OK)
  {
    /* 振荡器初始化失败，死循环停在这里 */
    while (1);
  }

  /* 选择 PLL 作为系统时钟，并配置 HCLK/PCLK1/PCLK2 预分频系数 */
  clkinitstruct.ClockType      = (RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_HCLK |
                                  RCC_CLOCKTYPE_PCLK1  | RCC_CLOCKTYPE_PCLK2);
  clkinitstruct.SYSCLKSource   = RCC_SYSCLKSOURCE_PLLCLK;
  clkinitstruct.AHBCLKDivider  = RCC_SYSCLK_DIV1;
  clkinitstruct.APB2CLKDivider = RCC_HCLK_DIV1;
  clkinitstruct.APB1CLKDivider = RCC_HCLK_DIV2;
  if (HAL_RCC_ClockConfig(&clkinitstruct, FLASH_LATENCY_2) != HAL_OK)
  {
    /* 系统时钟切换失败，死循环停在这里 */
    while (1);
  }
}

#ifdef  USE_FULL_ASSERT
/**
  * @brief  当 assert_param 宏断言失败时，记录出错的文件名和行号
  * @param  file: 源文件名指针
  * @param  line: 源代码行号
  * @retval 无
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* 用户可在此添加自己的调试信息，例如可以通过 printf 打印文件名和行号 */
  while (1);
}
#endif

/************************ (C) COPYRIGHT STMicroelectronics *****END OF FILE****/
