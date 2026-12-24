/**
  ******************************************************************************
  * @file    main.c
  * @brief   4.9.2 中断优先级配置方案：EXTI15_10(B1按键) + TIM2(软件消抖) + USART1(收发)
  *
  *  中断优先级分组：NVIC_PRIORITYGROUP_2（2 位抢占 + 2 位响应）
  *  ┌─────────────┬──────────┬──────────┬────────────────────────────┐
  *  │ 中断源       │ 抢占      │ 响应      │ 说明                        │
  *  ├─────────────┼──────────┼──────────┼────────────────────────────┤
  *  │ USART1      │ 0 (最高)  │ 0        │ 收发数据不能丢，ISR 要短      │
  *  │ TIM2        │ 1        │ 0        │ 消抖采样时基，周期需均匀      │
  *  │ EXTI15_10   │ 2 (最低)  │ 0        │ 人工按键事件，可容忍延迟      │
  *  │ SysTick     │ 3        │ 3        │ HAL 时基，由 HAL 自动设为最低 │
  *  └─────────────┴──────────┴──────────┴────────────────────────────┘
  *
  *  协作流程：
  *    B1 按下（下降沿）→ EXTI13 中断：仅置"边沿到达"标志（极短）
  *      → TIM2 每 10ms 采样一次键值，连续 3 次为低电平才确认按下
  *        → 置"按键事件"标志，等待主循环处理
  *          → 主循环翻转 LD2 并通过 USART1 打印状态
  *  这样把"耗时动作"全部移出中断，避免高优先级 ISR 被长时间占用。
  ******************************************************************************
  */

/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include <string.h>

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

/* 外设句柄定义 -------------------------------------------------------------*/
UART_HandleTypeDef huart1;
TIM_HandleTypeDef  htim2;

/* 软件消抖相关变量 ---------------------------------------------------------*/
#define DEBOUNCE_SAMPLES   3U        /* 连续采样次数：3 × 10ms = 30ms 消抖窗口 */
#define RX_BUF_SIZE        64U       /* 串口接收环形缓冲区大小 */

static volatile uint8_t  key_edge_flag = 0;   /* EXTI 置位：捕获到下降沿 */
static volatile uint8_t  key_event     = 0;   /* 消抖确认后置位：按键事件（待主循环处理） */

static uint8_t           rx_byte;            /* HAL_UART_Receive_IT 的单字节暂存 */
static uint8_t           rx_buf[RX_BUF_SIZE];
static volatile uint16_t rx_head = 0;        /* 写指针（中断上下文） */
static volatile uint16_t rx_tail = 0;        /* 读指针（主循环上下文） */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_TIM2_Init(void);
static void MX_USART1_UART_Init(void);
static void MX_NVIC_Init(void);

/* USER CODE BEGIN PFP */
static void uart_send_string(const char *str);
/* USER CODE END PFP */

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

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */
  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_TIM2_Init();
  MX_USART1_UART_Init();

  /* 统一配置中断优先级分组与各中断优先级（必须在各外设初始化之后调用） */
  MX_NVIC_Init();

  /* USER CODE BEGIN 2 */
  /* 上电点亮 LD2 作为工作指示 */
  HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_SET);

  /* 启动 TIM2 更新中断：每 10ms 触发一次，作为软件消抖采样节拍 */
  HAL_TIM_Base_Start_IT(&htim2);

  /* 启动 USART1 接收中断：每收到 1 字节进入回调 */
  HAL_UART_Receive_IT(&huart1, &rx_byte, 1);

  uart_send_string("4.9.2 EXTI+TIM2 debounce+USART1 ready.\r\n");
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* --- 1. 处理按键事件（消抖已在 TIM2 中断中完成） --- */
    if (key_event)
    {
      key_event = 0;
      /* 耗时动作放在这里执行，中断只负责"通知" */
      HAL_GPIO_TogglePin(LD2_GPIO_Port, LD2_Pin);
      uart_send_string("B1 pressed -> LD2 toggled\r\n");
    }

    /* --- 2. 回显串口收到的数据（ISR 只入缓冲区，回显在主循环完成） --- */
    while (rx_tail != rx_head)
    {
      uint8_t ch = rx_buf[rx_tail];
      rx_tail = (uint16_t)((rx_tail + 1U) % RX_BUF_SIZE);
      HAL_UART_Transmit(&huart1, &ch, 1U, 100U);
    }

    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief  GPIO 初始化函数
  * @note   PA5 = LD2，推挽输出；PC13 = B1，下降沿中断 + 内部上拉
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  /* 使能 GPIOA / GPIOC 端口时钟 */
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();

  /* 初始电平：PA5 输出低（LD2 灭），点亮在 USER CODE 2 中完成 */
  HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_RESET);

  /* 配置 B1（PC13）：下降沿外部中断 + 内部上拉（按下接 GND） */
  GPIO_InitStruct.Pin  = B1_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_FALLING;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(B1_GPIO_Port, &GPIO_InitStruct);

  /* 配置 LD2（PA5）：推挽输出 */
  GPIO_InitStruct.Pin   = LD2_Pin;
  GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull  = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(LD2_GPIO_Port, &GPIO_InitStruct);
}

/**
  * @brief  TIM2 初始化：10ms 周期中断，作为软件消抖采样节拍
  * @note   TIM2 时钟 = 64MHz（APB1 预分频 2 时定时器时钟倍频）
  *         预分频 6400 → 10kHz 计数，自动重装 100 → 更新周期 10ms
  * @retval None
  */
static void MX_TIM2_Init(void)
{
  TIM_ClockConfigTypeDef  sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig      = {0};

  htim2.Instance               = TIM2;
  htim2.Init.Prescaler         = 6400U - 1U;          /* 64MHz / 6400 = 10kHz */
  htim2.Init.CounterMode       = TIM_COUNTERMODE_UP;
  htim2.Init.Period            = 100U - 1U;           /* 10kHz / 100 = 100Hz → 10ms */
  htim2.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
  htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim2) != HAL_OK)
  {
    Error_Handler();
  }

  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim2, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }

  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode     = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief  USART1 初始化：9600bps，8 数据位，无校验，1 停止位
  * @retval None
  */
static void MX_USART1_UART_Init(void)
{
  huart1.Instance          = USART1;
  huart1.Init.BaudRate     = 9600U;
  huart1.Init.WordLength   = UART_WORDLENGTH_8B;
  huart1.Init.StopBits     = UART_STOPBITS_1;
  huart1.Init.Parity       = UART_PARITY_NONE;
  huart1.Init.Mode         = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl    = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief  中断优先级配置（本场景核心）
  * @note   1) 先设定分组为 NVIC_PRIORITYGROUP_2（2 位抢占 + 2 位响应）。
  *            HAL_Init() 内部默认设为 NVIC_PRIORITYGROUP_4，
  *            必须在其之后重新调用本函数覆盖，否则抢占/响应位含义不同步。
  *         2) 抢占数值越小优先级越高；三个中断抢占级别互不相同，
  *            因此响应优先级统一填 0 即可（此时响应位不起作用）。
  * @retval None
  */
static void MX_NVIC_Init(void)
{
  /* 分组 2：2 位抢占优先级（0~3）+ 2 位响应优先级（0~3） */
  HAL_NVIC_SetPriorityGrouping(NVIC_PRIORITYGROUP_2);

  /* USART1：抢占 0（最高）—— 收发数据不能丢，且 ISR 处理时间极短 */
  HAL_NVIC_SetPriority(USART1_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(USART1_IRQn);

  /* TIM2：抢占 1 —— 消抖采样时基，被长时间阻塞会导致消抖窗口不均匀 */
  HAL_NVIC_SetPriority(TIM2_IRQn, 1, 0);
  HAL_NVIC_EnableIRQ(TIM2_IRQn);

  /* EXTI15_10（PC13 按键）：抢占 2（最低）—— 人工输入，可容忍延迟 */
  HAL_NVIC_SetPriority(EXTI15_10_IRQn, 2, 0);
  HAL_NVIC_EnableIRQ(EXTI15_10_IRQn);
}

/* USER CODE BEGIN 4 */
/**
  * @brief  串口发送字符串（阻塞方式，仅可在主循环等非中断上下文使用）
  * @param  str: 待发送的以 '\0' 结尾的字符串
  * @retval None
  */
static void uart_send_string(const char *str)
{
  HAL_UART_Transmit(&huart1, (uint8_t *)str, (uint16_t)strlen(str), 100U);
}

/**
  * @brief  GPIO 外部中断回调函数（HAL 库统一入口）
  * @note   抢占优先级最低（2），此处只做一件事：置"边沿到达"标志。
  *         真正的消抖与后续动作分别交给 TIM2 中断和主循环，
  *         保证最低优先级 ISR 也能在最短时间内退出。
  * @param  GPIO_Pin: 触发中断的引脚号
  * @retval None
  */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
  if (GPIO_Pin == B1_Pin)
  {
    key_edge_flag = 1;      /* 仅记录"捕获到下降沿"，不做消抖 */
  }
}

/**
  * @brief  TIM 周期中断回调（TIM2 每 10ms 一次：软件消抖状态机）
  * @note   抢占优先级 1。逻辑：
  *           - 若 EXTI 报告有下降沿，则清零计时，重新开始计数；
  *           - 之后每次采样键值，连续 DEBOUNCE_SAMPLES 次为低电平
  *             才确认"按下"，置 key_event 通知主循环；
  *           - 中途采样到高电平（抖动）则计数清零，重新等待。
  *         整个过程无阻塞、无延时，天然适合放在定时中断里。
  * @param  htim: TIM 句柄指针
  * @retval None
  */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  static uint8_t stable_cnt = 0;

  if (htim->Instance != TIM2)
  {
    return;
  }

  /* 出现新的下降沿：消抖重新计时 */
  if (key_edge_flag)
  {
    key_edge_flag = 0;
    stable_cnt    = 0;
  }

  /* 未确认按下时，持续采样键值 */
  if (stable_cnt < DEBOUNCE_SAMPLES)
  {
    if (HAL_GPIO_ReadPin(B1_GPIO_Port, B1_Pin) == GPIO_PIN_RESET)
    {
      stable_cnt++;
      if (stable_cnt >= DEBOUNCE_SAMPLES)
      {
        key_event = 1;      /* 连续 3 次采样稳定为按下 → 确认一次按键 */
      }
    }
    else
    {
      stable_cnt = 0;       /* 采样到高电平：抖动，计数清零 */
    }
  }
}

/**
  * @brief  UART 接收完成回调（每收到 1 字节触发）
  * @note   抢占优先级最高（0），因此此处必须极短：
  *         只把字节写入环形缓冲区并重新武装接收，回显交给主循环。
  * @param  huart: UART 句柄指针
  * @retval None
  */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART1)
  {
    uint16_t next = (uint16_t)((rx_head + 1U) % RX_BUF_SIZE);
    if (next != rx_tail)          /* 缓冲区未满才写入，满了直接丢弃 */
    {
      rx_buf[rx_head] = rx_byte;
      rx_head = next;
    }
    HAL_UART_Receive_IT(&huart1, &rx_byte, 1U);   /* 重新启动下一次接收 */
  }
}
/* USER CODE END 4 */

/**
  * @brief  系统时钟配置函数
  *         SYSCLK = 64 MHz, HCLK = 64 MHz, PCLK1 = 32 MHz, PCLK2 = 64 MHz
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_ClkInitTypeDef clkinitstruct = {0};
  RCC_OscInitTypeDef oscinitstruct = {0};

  /* 配置 PLL：PLLCLK = (HSI / 2) * PLLMUL = (8 / 2) * 16 = 64 MHz */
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
    Error_Handler();
  }

  /* 选择 PLL 作为系统时钟，并配置 HCLK/PCLK1/PCLK2 分频系数 */
  clkinitstruct.ClockType      = (RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_HCLK |
                                  RCC_CLOCKTYPE_PCLK1  | RCC_CLOCKTYPE_PCLK2);
  clkinitstruct.SYSCLKSource   = RCC_SYSCLKSOURCE_PLLCLK;
  clkinitstruct.AHBCLKDivider  = RCC_SYSCLK_DIV1;
  clkinitstruct.APB2CLKDivider = RCC_HCLK_DIV1;
  clkinitstruct.APB1CLKDivider = RCC_HCLK_DIV2;
  if (HAL_RCC_ClockConfig(&clkinitstruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief  错误处理函数
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* 错误停机，可在此断点观察 */
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}

#ifdef  USE_FULL_ASSERT
/**
  * @brief  报告 assert_param 断言失败时的文件名与代码行号
  * @param  file: 源文件名指针
  * @param  line: 源代码行号
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  while (1);
  /* USER CODE END 6 */
}
#endif

/************************ (C) COPYRIGHT STMicroelectronics *****END OF FILE****/
