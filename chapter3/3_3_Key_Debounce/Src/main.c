/**
  ******************************************************************************
  * @file    main.c
  * @brief   软件延时消抖按键（NUCLEO-F103RB 板载用户按键 B1）
  *          硬件连接：
  *            按键 B1 -> PC13，按下时引脚接到 GND
  *            指示 LED LD2 -> PA5，高电平点亮
  *          GPIO 配置：
  *            PC13 配置为内部上拉输入：未按下时为高电平，按下时为低电平
  *            （即低电平有效，按下时读到 GPIO_PIN_RESET）
  *          消抖原理：
  *            机械按键在闭合/断开瞬间触点会产生数 ms~十几 ms 的电平抖动，
  *            若直接判断会造成一次按下被误识别成多次。本程序采用软件延时
  *            消抖：检测到电平变化后延时 20ms 再读一次，电平仍有效才确认；
  *            按键释放时同样延时 20ms，保证一次按下只产生一次触发事件。
  *          功能：每完整按下并松开一次 B1，LD2 的亮灭状态翻转一次。
  ******************************************************************************
  */

/* 头文件 ------------------------------------------------------------------*/
#include "main.h"

/* 宏定义 ------------------------------------------------------------------*/
#define KEY_GPIO_PORT     GPIOC
#define KEY_GPIO_PIN      GPIO_PIN_13
#define KEY_PRESS_LEVEL   GPIO_PIN_RESET   /* 按下时的有效电平：低电平 */
#define KEY_DEBOUNCE_MS   20               /* 软件消抖延时，单位 ms */

#define LED_GPIO_PORT     GPIOA
#define LED_GPIO_PIN      GPIO_PIN_5

/* 私有函数声明 ------------------------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static uint8_t Key_Scan(void);

/**
  * @brief  主函数
  * @note   初始化 HAL 库、系统时钟、GPIO，然后在主循环中轮询按键，
  *         每确认一次有效按键就翻转 LD2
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

  /* 初始化 GPIO：PA5 推挽输出（LED）、PC13 上拉输入（按键） */
  MX_GPIO_Init();

  /* 主循环：不断扫描按键，有按键事件时翻转 LD2 */
  while (1)
  {
    /* Key_Scan 返回 1 表示检测到一次完整的按下消抖确认 */
    if (Key_Scan() == 1)
    {
      /* 翻转 LD2：按一次亮，再按一次灭 */
      HAL_GPIO_TogglePin(LED_GPIO_PORT, LED_GPIO_PIN);
    }
  }
}

/**
  * @brief  按键扫描函数（软件延时消抖，单次触发）
  * @note   执行流程：
  *           1. 读到有效电平（疑似按下）
  *           2. 延时 20ms 滤除前沿抖动
  *           3. 再次读取，仍为有效电平才确认按键按下
  *           4. 等待按键释放（电平恢复为无效）
  *           5. 再延时 20ms 滤除释放时的后沿抖动
  *         这样一次完整的"按下-松开"只返回一次 1。
  *         注意：本函数在等待释放期间会阻塞 CPU，属于最简单可靠的
  *         教学式写法；实际工程可改用非阻塞状态机。
  * @param  无
  * @retval 1：确认一次有效按键；0：无按键事件
  */
static uint8_t Key_Scan(void)
{
  /* 第 1 步：检测按键引脚是否为按下的有效电平 */
  if (HAL_GPIO_ReadPin(KEY_GPIO_PORT, KEY_GPIO_PIN) == KEY_PRESS_LEVEL)
  {
    /* 第 2 步：软件延时 20ms，跳过机械触点的前沿抖动 */
    HAL_Delay(KEY_DEBOUNCE_MS);

    /* 第 3 步：延时后再次读取，电平仍有效则确认是真按下而非抖动 */
    if (HAL_GPIO_ReadPin(KEY_GPIO_PORT, KEY_GPIO_PIN) == KEY_PRESS_LEVEL)
    {
      /* 第 4 步：等待用户松开按键（死等电平恢复为无效电平） */
      while (HAL_GPIO_ReadPin(KEY_GPIO_PORT, KEY_GPIO_PIN) == KEY_PRESS_LEVEL)
      {
        ;  /* 按键仍按住，原地等待，不重复触发 */
      }

      /* 第 5 步：松开瞬间同样存在抖动，再延时 20ms 滤除后沿抖动 */
      HAL_Delay(KEY_DEBOUNCE_MS);

      /* 一次有效按键完成，返回 1 */
      return 1;
    }
  }

  /* 无按键事件 */
  return 0;
}

/**
  * @brief  GPIO 初始化函数
  * @note   PA5：推挽输出，驱动 LD2（默认熄灭）
  *         PC13：内部上拉输入，按键按下时引脚被外部接到 GND
  * @param  无
  * @retval 无
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  /* 使能 GPIOA、GPIOC 端口时钟 */
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();

  /* 配置 PA5：推挽输出、无上下拉、高速翻转（LD2 指示） */
  GPIO_InitStruct.Pin   = LED_GPIO_PIN;
  GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;    /* 推挽输出模式 */
  GPIO_InitStruct.Pull  = GPIO_NOPULL;             /* 不使用上拉/下拉 */
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;    /* 高速翻转 */
  HAL_GPIO_Init(LED_GPIO_PORT, &GPIO_InitStruct);

  /* 初始输出低电平，LD2 默认熄灭 */
  HAL_GPIO_WritePin(LED_GPIO_PORT, LED_GPIO_PIN, GPIO_PIN_RESET);

  /* 配置 PC13：普通输入、内部上拉（按键 B1，低电平有效） */
  GPIO_InitStruct.Pin  = KEY_GPIO_PIN;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;          /* 普通输入模式 */
  GPIO_InitStruct.Pull = GPIO_PULLUP;              /* 内部上拉，未按下时稳定为高 */
  HAL_GPIO_Init(KEY_GPIO_PORT, &GPIO_InitStruct);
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
