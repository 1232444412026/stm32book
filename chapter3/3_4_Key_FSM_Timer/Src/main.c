/**
  ******************************************************************************
  * @file    main.c
  * @brief   非阻塞状态机按键消抖（定时器节拍采样版）
  *          硬件连接：
  *            按键 B1 -> PC13，按下接 GND（内部上拉，低电平有效）
  *            指示 LD2 -> PA5，高电平点亮
  *          实现方式：
  *            TIM2 配置为 5ms 周期更新中断，在中断回调
  *            HAL_TIM_PeriodElapsedCallback 中调用一次 Key_Scan()，
  *            即每 5ms 采样一次按键电平。
  *          Key_Scan() 为非阻塞有限状态机（FSM），不使用任何
  *          HAL_Delay / 死循环：按下沿和释放沿都要求电平连续保持
  *          KEY_DEBOUNCE_TICKS 个采样节拍（4 * 5ms = 20ms）才确认，
  *          抖动期间状态自动回退。确认一次按下只产生一个事件，
  *          通过 volatile 全局标志通知主循环，由主循环翻转 LD2。
  *          优点：采样节拍精确，扫描与业务彻底解耦，主循环不被
  *          阻塞，可并行处理其他任务。
  ******************************************************************************
  */

/* 头文件 ------------------------------------------------------------------*/
#include "main.h"

/* 宏定义 ------------------------------------------------------------------*/
/* 按键：PC13，内部上拉，低电平有效 */
#define KEY_GPIO_PORT      GPIOC
#define KEY_GPIO_PIN       GPIO_PIN_13
#define KEY_PRESS_LEVEL    GPIO_PIN_RESET   /* 按下有效电平 */

/* 消抖参数：采样周期 5ms，连续 4 个节拍 = 20ms 才确认 */
#define KEY_SCAN_PERIOD_MS    5             /* TIM2 采样周期，单位 ms */
#define KEY_DEBOUNCE_TICKS    4             /* 消抖确认所需节拍数 */

/* LED：PA5 */
#define LED_GPIO_PORT      GPIOA
#define LED_GPIO_PIN       GPIO_PIN_5

/* 全局变量 ----------------------------------------------------------------*/
TIM_HandleTypeDef htim2;                   /* TIM2 句柄（it.c 中 extern 使用） */

/* 按键事件标志：中断置位、主循环清零。主从两侧都会访问，必须 volatile */
volatile uint8_t g_key_pressed_event = 0;

/* 私有函数声明 ------------------------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_TIM2_Init(void);
static uint8_t Key_Scan(void);

/**
  * @brief  主函数
  * @note   初始化 HAL、时钟、GPIO、TIM2 并启动周期中断；
  *         主循环仅消费按键事件翻转 LD2，其余时间可做别的工作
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

  /* 初始化 GPIO：PA5 推挽输出、PC13 上拉输入 */
  MX_GPIO_Init();

  /* 初始化 TIM2：5ms 周期更新中断 */
  MX_TIM2_Init();

  /* 启动 TIM2 基础定时器更新中断，开始周期性采样按键 */
  HAL_TIM_Base_Start_IT(&htim2);

  /* 主循环：非阻塞，检查到按键事件就翻转 LD2 */
  while (1)
  {
    /* 中断中已确认一次有效按下（含消抖），此处消费事件 */
    if (g_key_pressed_event == 1)
    {
      /* 先清零标志，再处理，避免极端情况下漏事件 */
      g_key_pressed_event = 0;

      /* 翻转 LD2：按一次亮，再按一次灭 */
      HAL_GPIO_TogglePin(LED_GPIO_PORT, LED_GPIO_PIN);
    }

    /* 此处可继续执行其它非阻塞任务，CPU 不会被按键扫描阻塞 */
  }
}

/**
  * @brief  按键扫描：非阻塞有限状态机
  * @note   本函数必须每 5ms 被调用一次（由 TIM2 更新中断驱动）。
  *         状态迁移：
  *           KEY_IDLE（空闲）
  *             读到有效电平 -> KEY_PRESS_CHECK
  *           KEY_PRESS_CHECK（按下消抖确认）
  *             连续 KEY_DEBOUNCE_TICKS 拍保持有效 -> KEY_DOWN，返回事件 1
  *             任一拍电平变回无效（抖动）-> KEY_IDLE
  *           KEY_DOWN（已稳定按下）
  *             读到无效电平 -> KEY_RELEASE_CHECK
  *           KEY_RELEASE_CHECK（释放消抖确认）
  *             连续 4 拍保持无效 -> KEY_IDLE，等待下一次按下
  *             任一拍又变有效（抖动）-> 回到 KEY_DOWN
  * @param  无
  * @retval 1：本次调用确认了一次有效按下；0：无事件
  */
static uint8_t Key_Scan(void)
{
  /* 按键状态机四态 */
  typedef enum
  {
    KEY_IDLE = 0,        /* 空闲：等待按下 */
    KEY_PRESS_CHECK,     /* 按下消抖确认中 */
    KEY_DOWN,            /* 已确认按下，保持中 */
    KEY_RELEASE_CHECK    /* 释放消抖确认中 */
  } KeyState_t;

  static KeyState_t state = KEY_IDLE;   /* 当前状态（跨调用保持） */
  static uint8_t    tick  = 0;          /* 连续有效/无效节拍计数 */
  uint8_t event  = 0;                  /* 本次返回事件 */
  uint8_t active;                      /* 当前电平是否为按下有效 */

  /* 采样引脚电平：低电平视为按下 */
  active = (HAL_GPIO_ReadPin(KEY_GPIO_PORT, KEY_GPIO_PIN) == KEY_PRESS_LEVEL);

  switch (state)
  {
    /* 空闲态：检测到有效电平即进入按下确认，开始计数 */
    case KEY_IDLE:
      tick = 0;
      if (active)
      {
        state = KEY_PRESS_CHECK;
      }
      break;

    /* 按下消抖：电平必须连续保持，抖动则立即退回空闲 */
    case KEY_PRESS_CHECK:
      if (active)
      {
        tick++;
        if (tick >= KEY_DEBOUNCE_TICKS)
        {
          /* 连续 20ms 有效，确认按下，产生一次事件 */
          state = KEY_DOWN;
          event = 1;
        }
      }
      else
      {
        /* 没保持住，说明是抖动/干扰，作废 */
        state = KEY_IDLE;
      }
      break;

    /* 已稳定按下：等待电平变无效（用户开始松开） */
    case KEY_DOWN:
      tick = 0;
      if (!active)
      {
        state = KEY_RELEASE_CHECK;
      }
      break;

    /* 释放消抖：电平必须连续保持无效，抖动则回到按下态 */
    case KEY_RELEASE_CHECK:
      if (!active)
      {
        tick++;
        if (tick >= KEY_DEBOUNCE_TICKS)
        {
          /* 连续 20ms 无效，确认已释放，回空闲 */
          state = KEY_IDLE;
        }
      }
      else
      {
        /* 松开时抖动，电平又弹回有效，仍视为按住 */
        state = KEY_DOWN;
      }
      break;

    default:
      state = KEY_IDLE;
      break;
  }

  return event;
}

/**
  * @brief  TIM2 周期更新中断回调
  * @note   由 HAL_TIM_IRQHandler 在中断中回调，每 5ms 执行一次。
  *         回调内只做"采样 + 置事件标志"，尽量短，不做业务处理。
  * @param  htim: 触发回调的定时器句柄
  * @retval 无
  */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM2)
  {
    /* 每 5ms 扫描一次按键，确认按下则置位事件标志通知主循环 */
    if (Key_Scan() == 1)
    {
      g_key_pressed_event = 1;
    }
  }
}

/**
  * @brief  GPIO 初始化函数
  * @note   PA5：推挽输出驱动 LD2；PC13：内部上拉输入（低电平有效）
  * @param  无
  * @retval 无
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  /* 使能 GPIOA、GPIOC 端口时钟 */
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();

  /* 配置 PA5：推挽输出、无上下拉、高速 */
  GPIO_InitStruct.Pin   = LED_GPIO_PIN;
  GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull  = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(LED_GPIO_PORT, &GPIO_InitStruct);
  HAL_GPIO_WritePin(LED_GPIO_PORT, LED_GPIO_PIN, GPIO_PIN_RESET);

  /* 配置 PC13：普通输入、内部上拉 */
  GPIO_InitStruct.Pin  = KEY_GPIO_PIN;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(KEY_GPIO_PORT, &GPIO_InitStruct);
}

/**
  * @brief  TIM2 初始化：5ms 周期更新中断
  * @note   系统时钟 64MHz，APB1 预分频为 2，定时器输入时钟
  *         经倍频后为 64MHz。
  *         预分频 64-1 -> 计数频率 64MHz/64 = 1MHz（1us 计数一次）
  *         自动重装 5000-1 -> 每计 5000 次溢出 = 5000us = 5ms
  * @param  无
  * @retval 无
  */
static void MX_TIM2_Init(void)
{
  htim2.Instance               = TIM2;
  htim2.Init.Prescaler         = 64 - 1;          /* 计数器时钟 1MHz */
  htim2.Init.CounterMode       = TIM_COUNTERMODE_UP;
  htim2.Init.Period            = 5000 - 1;        /* 5ms 溢出周期 */
  htim2.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
  htim2.Init.RepetitionCounter = 0;               /* F1 通用定时器保留字段 */
  htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
  if (HAL_TIM_Base_Init(&htim2) != HAL_OK)
  {
    /* 定时器初始化失败，死循环停在这里 */
    while (1);
  }
}

/**
  * @brief  TIM2 底层初始化（HAL 弱函数的用户重实现）
  * @note   HAL_TIM_Base_Init 内部会回调本函数：使能 TIM2 时钟、
  *         配置并使能 TIM2 更新中断（NVIC）
  * @param  htim_base: 定时器句柄
  * @retval 无
  */
void HAL_TIM_Base_MspInit(TIM_HandleTypeDef *htim_base)
{
  if (htim_base->Instance == TIM2)
  {
    /* 使能 TIM2 外设时钟（位于 APB1） */
    __HAL_RCC_TIM2_CLK_ENABLE();

    /* 中断优先级设为 1（高于主循环逻辑、低于或按需配置），抢占 1/子 0 */
    HAL_NVIC_SetPriority(TIM2_IRQn, 1, 0);

    /* 在 NVIC 中使能 TIM2 中断通道 */
    HAL_NVIC_EnableIRQ(TIM2_IRQn);
  }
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
    while (1);
  }

  /* 选择 PLL 作为系统时钟，并配置各总线预分频 */
  clkinitstruct.ClockType      = (RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_HCLK |
                                  RCC_CLOCKTYPE_PCLK1  | RCC_CLOCKTYPE_PCLK2);
  clkinitstruct.SYSCLKSource   = RCC_SYSCLKSOURCE_PLLCLK;
  clkinitstruct.AHBCLKDivider  = RCC_SYSCLK_DIV1;
  clkinitstruct.APB2CLKDivider = RCC_HCLK_DIV1;
  clkinitstruct.APB1CLKDivider = RCC_HCLK_DIV2;
  if (HAL_RCC_ClockConfig(&clkinitstruct, FLASH_LATENCY_2) != HAL_OK)
  {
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
  while (1);
}
#endif

/************************ (C) COPYRIGHT STMicroelectronics *****END OF FILE****/
