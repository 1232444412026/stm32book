/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : 5.7.3 TIM 输入捕获实验 (硬件 PWM 输入模式)
  *
  *  硬件连接（一根杜邦线）：
  *    PA7 (TIM3_CH2, CN10 D11) -----> PA0 (TIM2_CH1, CN10 A0)
  *    PA7 输出 1kHz PWM 作为"被测信号", PA0 用 PWM 输入模式同时测周期和占空比
  *    ST-Link VCP (USART2, PA2/PA3) 115200 打印测量结果
  *
  *  PWM 输入模式 (STM32 单引脚测周期 + 占空比的标准做法):
  *    同一个 TI1(PA0) 输入同时接给 IC1(直连,上升沿) 和 IC2(间接,下降沿)
  *    从模式 = 复位模式, 触发源 TI1FP1: 每个上升沿硬件自动把 CNT 清零
  *    于是:  CCR1 = 周期 (两次上升沿之间的计数)
  *           CCR2 = 高电平时间 (上升沿到下降沿的计数)
  *    两个值都由硬件锁存, 软件只读, 不会因漏边沿而失步
  *
  *  为什么不用"ISR 里翻转 CC1P"的老办法?
  *    漏掉一个边沿后软件状态机就失步了, 会算出 2~4 倍周期和
  *    天文数字的高电平时间 (之前出现 high=4294957477 就是这个原因,
  *    再加上 uint16_t 相减被提升成 int 的符号陷阱)
  *
  *  串口输出格式 (CSV, 供上位机绘图):
  *    IC,period_us,high_us
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "tim.h"
#include "tim2.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
/* USER CODE END Includes */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define DUTY_MIN           50U     /* 扫描下限 CCR = 50  -> 5% */
#define DUTY_MAX           950U    /* 扫描上限 CCR = 950 -> 95% */
#define DUTY_STEP          10U     /* 每步 10 个计数 = 1% */
#define SWEEP_DELAY_MS     30U     /* 每个占空比停留 30ms */
#define PRINT_PERIOD_MS    10U     /* 每 10ms 打印一行 (115200 带宽够, 控制台不刷爆) */
/* USER CODE END PD */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN PV */
/* 捕获结果: ISR 只写、主循环只读 */
static volatile uint32_t g_ic_period_us = 0;
static volatile uint32_t g_ic_high_us   = 0;
static volatile uint8_t  g_ic_updated   = 0;
static volatile uint32_t g_ic_count     = 0;
static volatile uint32_t g_ic_bad       = 0;   /* 不合理捕获(毛刺/未接线)计数 */
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
/* 重定向 printf 到 USART2 (ST-Link VCP) */
#pragma import(__use_no_semihosting)
struct __FILE { int handle; };
FILE __stdout;
void _sys_exit(int x) { (void)x; }
void _ttywrch(int ch) { (void)ch; }
int fputc(int ch, FILE *f)
{
  (void)f;
  HAL_UART_Transmit(&huart2, (uint8_t *)&ch, 1, 10);
  return ch;
}
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{
  HAL_Init();
  SystemClock_Config();

  MX_GPIO_Init();
  MX_TIM3_Init();
  MX_TIM2_Init();
  MX_USART2_UART_Init();
  /* USER CODE BEGIN 2 */
  /* 1) 启动 TIM3_CH2 PWM 输出 (被测信号源) */
  HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_2);
  /* 2) 启动 TIM2_CH1 捕获: 硬件 PWM 输入模式, 每次上升沿产生 CC1 中断 */
  HAL_TIM_IC_Start_IT(&htim2, TIM_CHANNEL_1);
  /* 3) 必须同时启动 IC2: PWM 输入模式下 CCR2 由下降沿锁存, 前提是 CC2E 使能.
        只开 IC1 时 CC2E=0, CCR2 永远是 0 -> 串口 high=0, duty=0% */
  HAL_TIM_IC_Start(&htim2, TIM_CHANNEL_2);

  printf("\r\n5.7.3 PWM input mode demo, PA7(PWM)->PA0(capture), 1kHz\r\n");
  printf("format: IC,period_us,high_us\r\n");
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    static uint32_t ccr  = DUTY_MIN;
    static int32_t  dir  = (int32_t)DUTY_STEP;
    static uint32_t last_print = 0;
    static uint32_t last_hb = 0;
    static uint32_t scanned = 0;

    /* 1) 每 10ms 打印一次最新捕获结果 (硬件连续捕获, 不需要开关) */
    if ((HAL_GetTick() - last_print) >= PRINT_PERIOD_MS)
    {
      last_print = HAL_GetTick();
      if (g_ic_updated)
      {
        g_ic_updated = 0;
        printf("IC,%lu,%lu\r\n",
               (unsigned long)g_ic_period_us,
               (unsigned long)g_ic_high_us);
      }
    }

    /* 2) 占空比扫描: 每 SWEEP_DELAY_MS 变一步, 5% <-> 95% */
    if ((HAL_GetTick() - scanned) >= SWEEP_DELAY_MS)
    {
      scanned = HAL_GetTick();
      __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_2, ccr);
      ccr = (uint32_t)((int32_t)ccr + dir);
      if (ccr >= DUTY_MAX) { ccr = DUTY_MAX; dir = -(int32_t)DUTY_STEP; }
      if (ccr <= DUTY_MIN) { ccr = DUTY_MIN; dir =  (int32_t)DUTY_STEP; }
    }

    /* 3) 1s 一次心跳, 便于确认程序在跑、捕获在进 */
    if ((HAL_GetTick() - last_hb) >= 1000U)
    {
      last_hb = HAL_GetTick();
      /* HB 心跳: ccr=当前占空比计数, 捕获次数, 被丢弃的异常次数 */
      printf("HB,%lu,%lu,%lu\r\n", (unsigned long)ccr,
             (unsigned long)g_ic_count, (unsigned long)g_ic_bad);
    }

    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief  TIM 输入捕获回调 (每次 PWM 上升沿进一次)
  * @note   PWM 输入模式下:
  *           CCR1 由上升沿锁存 = 周期 (复位模式下计数器在上升沿清零)
  *           CCR2 由下降沿锁存 = 高电平时间
  *         两个值都是 uint16_t (0..65535), 转 uint32_t 不会溢出
  */
void HAL_TIM_IC_CaptureCallback(TIM_HandleTypeDef *htim)
{
  if ((htim->Instance == TIM2) &&
      (htim->Channel == HAL_TIM_ACTIVE_CHANNEL_1))
  {
    /* 硬件锁存的周期(us) 和 高电平时间(us) */
    uint32_t p = (uint32_t)HAL_TIM_ReadCapturedValue(htim, TIM_CHANNEL_1);
    uint32_t h = (uint32_t)HAL_TIM_ReadCapturedValue(htim, TIM_CHANNEL_2);

    g_ic_count++;
    /* 合理性检查: 周期至少 100us, 高电平不可能大于周期.
       不合理就丢弃, 避免上位机画出满屏毛刺 */
    if ((p >= 100U) && (h <= p))
    {
      g_ic_period_us = p;
      g_ic_high_us   = h;
      g_ic_updated   = 1;
    }
    else
    {
      g_ic_bad++;
    }
  }
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI_DIV2;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL16;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;   /* APB1=32MHz, TIM2/TIM3 x2=64MHz */
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  Error handler.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}

#ifdef  USE_FULL_ASSERT
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  while (1);
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
