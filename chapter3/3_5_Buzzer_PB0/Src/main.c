/**
  ******************************************************************************
  * @file    main.c
  * @brief   有源蜂鸣器驱动（外接有源蜂鸣器模块）
  *          硬件连接：
  *            蜂鸣器模块 I/O -> PB0
  *            模块 VCC -> 3.3V 或 5V（按模块标称）
  *            模块 GND -> GND
  *          有源蜂鸣器说明：
  *            "有源"指模块内部已自带振荡电路，只要在信号端加上额定
  *            直流电平就会按固定频率鸣叫，因此直接用 GPIO 推挽输出
  *            控制电平即可，不需要 PWM 或定时器翻转方波（这是与无源
  *            蜂鸣器的根本区别，无源蜂鸣器必须输入一定频率的方波）。
  *            常见模块经三极管驱动，信号端为高电平有效，本程序按
  *            高电平有效（BUZZER_ACTIVE_LEVEL = GPIO_PIN_SET）编写。
  *          功能：蜂鸣器鸣叫 200ms，停止 800ms，周期 1s 循环，
  *          同时板载 LD2(PA5) 与蜂鸣器同步点亮/熄灭作为可视指示。
  *          若你的模块为低电平有效，只需把 BUZZER_ACTIVE_LEVEL
  *          改为 GPIO_PIN_RESET 即可。
  ******************************************************************************
  */

/* 头文件 ------------------------------------------------------------------*/
#include "main.h"

/* 宏定义 ------------------------------------------------------------------*/
/* 蜂鸣器：PB0，高电平有效 */
#define BUZZER_GPIO_PORT       GPIOB
#define BUZZER_GPIO_PIN        GPIO_PIN_0
#define BUZZER_ACTIVE_LEVEL    GPIO_PIN_SET     /* 有效电平：高电平鸣叫 */
#define BUZZER_IDLE_LEVEL      GPIO_PIN_RESET   /* 空闲电平：低电平停止 */

/* 鸣叫 / 停止时长，单位 ms */
#define BUZZER_ON_TIME_MS      200
#define BUZZER_OFF_TIME_MS     800

/* 板载 LD2：PA5，鸣叫时同步点亮作为指示 */
#define LED_GPIO_PORT          GPIOA
#define LED_GPIO_PIN           GPIO_PIN_5

/* 蜂鸣器开/关操作宏（有效电平集中配置，避免到处写死） */
#define BUZZER_ON()   HAL_GPIO_WritePin(BUZZER_GPIO_PORT, BUZZER_GPIO_PIN, BUZZER_ACTIVE_LEVEL)
#define BUZZER_OFF()  HAL_GPIO_WritePin(BUZZER_GPIO_PORT, BUZZER_GPIO_PIN, BUZZER_IDLE_LEVEL)

/* 私有函数声明 ------------------------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);

/**
  * @brief  主函数
  * @note   初始化 HAL 库、系统时钟、GPIO，然后在主循环中周期性
  *         启停蜂鸣器（鸣叫 200ms、停止 800ms）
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

  /* 初始化 GPIO：PB0 推挽输出（蜂鸣器）、PA5 推挽输出（LD2） */
  MX_GPIO_Init();

  /* 主循环：蜂鸣器间歇鸣叫，LD2 同步指示 */
  while (1)
  {
    /* 打开蜂鸣器，同时点亮 LD2 作为"正在鸣叫"的可视指示 */
    BUZZER_ON();
    HAL_GPIO_WritePin(LED_GPIO_PORT, LED_GPIO_PIN, GPIO_PIN_SET);
    HAL_Delay(BUZZER_ON_TIME_MS);     /* 保持鸣叫 200ms */

    /* 关闭蜂鸣器，同时熄灭 LD2 */
    BUZZER_OFF();
    HAL_GPIO_WritePin(LED_GPIO_PORT, LED_GPIO_PIN, GPIO_PIN_RESET);
    HAL_Delay(BUZZER_OFF_TIME_MS);    /* 停止 800ms */
  }
}

/**
  * @brief  GPIO 初始化函数
  * @note   PB0：推挽输出，驱动有源蜂鸣器模块，初始化后立即输出空闲
  *         电平关断，避免上电瞬间误鸣
  *         PA5：推挽输出，驱动 LD2
  *         注意：本函数只做初始化与默认关断，不产生任何鸣叫动作，
  *         发声由主循环显式控制。
  * @param  无
  * @retval 无
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  /* 使能 GPIOA、GPIOB 端口时钟 */
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /* 配置 PB0：推挽输出、无上下拉、高速翻转（有源蜂鸣器） */
  GPIO_InitStruct.Pin   = BUZZER_GPIO_PIN;
  GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;    /* 推挽输出模式 */
  GPIO_InitStruct.Pull  = GPIO_NOPULL;             /* 不使用上拉/下拉 */
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;    /* 高速翻转 */
  HAL_GPIO_Init(BUZZER_GPIO_PORT, &GPIO_InitStruct);

  /* 配置 PA5：推挽输出（LD2 同步指示） */
  GPIO_InitStruct.Pin   = LED_GPIO_PIN;
  HAL_GPIO_Init(LED_GPIO_PORT, &GPIO_InitStruct);

  /* 初始输出空闲电平：蜂鸣器默认不鸣叫、LD2 默认熄灭。
     放在 HAL_GPIO_Init 之后显式写一次，确保上电/复位瞬间不会误鸣 */
  BUZZER_OFF();
  HAL_GPIO_WritePin(LED_GPIO_PORT, LED_GPIO_PIN, GPIO_PIN_RESET);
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
