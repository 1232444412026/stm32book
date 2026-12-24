/**
  ******************************************************************************
  * @file    main.c
  * @brief   4 路外接 LED 流水灯
  *          硬件连接（从左到右排列）：
  *            LED1 -> PA5
  *            LED2 -> PA6
  *            LED3 -> PA7
  *            LED4 -> PA8
  *          LED 采用共阴极接法（引脚输出高电平时点亮），各 LED 串联
  *          限流电阻（约 470Ω~1kΩ）后接到 GPIO 引脚。
  *          功能：任一时刻仅点亮一颗 LED，按 PA5 -> PA6 -> PA7 -> PA8
  *          的顺序（从左到右）循环移动，形成流水灯效果。
  *          若实际电路为低电平点亮，只需将下面点亮/熄灭电平互换即可。
  ******************************************************************************
  */

/* 头文件 ------------------------------------------------------------------*/
#include "main.h"

/* 宏定义 ------------------------------------------------------------------*/
#define LED_NUM          4      /* LED 总数量 */
#define LED_FLOW_DELAY   300    /* 每颗 LED 点亮停留时间，单位 ms */

/* 4 颗 LED 对应的引脚表：数组下标 0~3 对应从左到右的 LED1~LED4 */
static const uint16_t LED_PINS[LED_NUM] =
{
  GPIO_PIN_5,    /* LED1（最左）*/
  GPIO_PIN_6,    /* LED2 */
  GPIO_PIN_7,    /* LED3 */
  GPIO_PIN_8     /* LED4（最右）*/
};

/* 全部 LED 引脚，便于一次性熄灭 */
#define LED_ALL_PINS   (GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7 | GPIO_PIN_8)

/* 点亮 / 熄灭操作（高电平点亮） */
#define LED_ON(pin)    HAL_GPIO_WritePin(GPIOA, (pin), GPIO_PIN_SET)
#define LED_OFF(pin)   HAL_GPIO_WritePin(GPIOA, (pin), GPIO_PIN_RESET)

/* 私有函数声明 ------------------------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);

/**
  * @brief  主函数
  * @note   初始化 HAL 库、系统时钟、GPIO，然后在主循环中
  *         依次点亮 PA5 -> PA6 -> PA7 -> PA8，实现从左到右的流水灯
  * @param  无
  * @retval 无
  */
int main(void)
{
  uint8_t i;    /* 当前点亮 LED 的序号（0~3） */

  /* STM32F103xB HAL 库初始化：
       - 配置 Flash 预取指
       - SysTick 定时器默认作为时基源，1ms 产生一次中断
       - 配置 NVIC 优先级，组数为 4
       - 调用 HAL_MspInit 进行底层初始化
  */
  HAL_Init();

  /* 配置系统时钟，SYSCLK = 64 MHz */
  SystemClock_Config();

  /* 初始化 GPIO，将 PA5~PA8 配置为推挽输出 */
  MX_GPIO_Init();

  /* 主循环：从左到右依次点亮，每颗停留 300ms，循环往复 */
  while (1)
  {
    for (i = 0; i < LED_NUM; i++)
    {
      /* 先熄灭全部 LED，保证任一时刻只有一颗点亮 */
      LED_OFF(LED_ALL_PINS);

      /* 点亮当前位置的 LED */
      LED_ON(LED_PINS[i]);

      /* 保持点亮 300ms，产生肉眼可见的流水节奏 */
      HAL_Delay(LED_FLOW_DELAY);
    }
  }
}

/**
  * @brief  GPIO 初始化函数
  * @note   使能 GPIOA 端口时钟，将 PA5、PA6、PA7、PA8 统一配置为
  *         推挽输出模式、无上下拉、高速翻转
  * @param  无
  * @retval 无
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  /* 使能 GPIOA 端口时钟 */
  __HAL_RCC_GPIOA_CLK_ENABLE();

  /* 同时配置 PA5、PA6、PA7、PA8 四个引脚 */
  GPIO_InitStruct.Pin   = LED_ALL_PINS;
  GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;    /* 推挽输出模式 */
  GPIO_InitStruct.Pull  = GPIO_NOPULL;             /* 不使用上拉/下拉 */
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;    /* 高速翻转 */
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /* 初始全部输出低电平，4 颗 LED 上电默认熄灭 */
  LED_OFF(LED_ALL_PINS);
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
