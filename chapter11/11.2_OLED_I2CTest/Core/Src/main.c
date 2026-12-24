/**
  ******************************************************************************
  * @file    main.c
  * @brief   第11章 OLED / I2C1 单项测试（NUCLEO-F103RB）
  ******************************************************************************
  * 启动顺序刻意做成"先证明芯片活着，再测屏幕"：
  *   1) HAL_Init 之后立刻让 LD2 快闪 3 次 ?? 看到闪烁说明程序真的跑起来了；
  *   2) 配时钟，HSE 失败自动退回 HSI（64MHz），不会卡在 Error_Handler；
  *   3) 串口打印 + I2C 扫描 + 整屏点亮。
  *
  * LD2 结果含义：
  *   上电闪 3 次后常亮   → 找到屏幕并点亮成功
  *   上电闪 3 次后 200ms 闪 → 程序在跑，但 I2C 上没有应答
  *   完全不闪           → 程序没跑起来（没烧进去 / 复位 / 供电）
  ******************************************************************************
  */
#include "main.h"
#include "gpio.h"
#include "usart.h"
#include "i2c.h"
#include "oled_test.h"
#include <stdio.h>

void SystemClock_Config(void);

int main(void)
{
  uint8_t  ok;
  uint8_t  i;
  uint32_t tick = 0;

  /* ---- 最早期心跳：只依赖 HAL_Init 与 GPIO，先证明固件在跑 ---- */
  HAL_Init();
  MX_GPIO_Init();

  for (i = 0; i < 6U; i++)
  {
    LED_Toggle();
    HAL_Delay(80);
  }

  SystemClock_Config();       /* 失败会内部退回 HSI，不进入死循环 */
  MX_USART2_UART_Init();
  MX_I2C1_Init();

  printf("\r\n\r\n");
  printf("=========================================\r\n");
  printf(" 11.2 OLED / I2C1 Test (NUCLEO-F103RB)\r\n");
  printf(" OLED SCL -> PB8   OLED SDA -> PB9\r\n");
  printf(" Debug   -> PA2/PA3 (USART2 VCP) 115200\r\n");
  printf(" SYSCLK  = %u Hz\r\n", (unsigned int)HAL_RCC_GetHCLKFreq());
  printf("=========================================\r\n");

  ok = OLED_SelfTest();

  if (ok != 0U)
  {
    printf("[TEST] PASS\r\n");
  }
  else
  {
    printf("[TEST] FAIL\r\n");
  }

  while (1)
  {
    if (ok != 0U)
    {
      LED_On();                 /* 成功：LD2 常亮 */
    }
    else
    {
      if ((HAL_GetTick() - tick) >= 200U)
      {
        tick = HAL_GetTick();
        LED_Toggle();           /* 失败：LD2 快闪 */
      }
    }
  }
}

/**
  * @brief 优先 HSE 8MHz × 9 = 72MHz；HSE 起振失败则退回 HSI/2 × 16 = 64MHz
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef osc = {0};
  RCC_ClkInitTypeDef clk = {0};

  osc.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  osc.HSEState       = RCC_HSE_ON;
  osc.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  osc.HSIState       = RCC_HSI_ON;
  osc.PLL.PLLState   = RCC_PLL_ON;
  osc.PLL.PLLSource  = RCC_PLLSOURCE_HSE;
  osc.PLL.PLLMUL     = RCC_PLL_MUL9;

  if (HAL_RCC_OscConfig(&osc) != HAL_OK)
  {
    /* HSE 不可用：退回内部 RC，保证串口和 I2C 仍能以 64MHz 正常工作 */
    osc.OscillatorType = RCC_OSCILLATORTYPE_HSI;
    osc.HSIState       = RCC_HSI_ON;
    osc.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
    osc.PLL.PLLSource  = RCC_PLLSOURCE_HSI_DIV2;
    osc.PLL.PLLMUL     = RCC_PLL_MUL16;
    (void)HAL_RCC_OscConfig(&osc);
  }

  clk.ClockType      = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
                     | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
  clk.SYSCLKSource   = RCC_SYSCLKSOURCE_PLLCLK;
  clk.AHBCLKDivider  = RCC_SYSCLK_DIV1;
  clk.APB1CLKDivider = RCC_HCLK_DIV2;
  clk.APB2CLKDivider = RCC_HCLK_DIV1;
  if (HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

void Error_Handler(void)
{
  /* 不关中断死等：让 LD2 慢闪，便于肉眼判断异常状态 */
  while (1)
  {
    LED_Toggle();
    for (volatile uint32_t i = 0; i < 400000U; i++)
    {
    }
  }
}

#ifdef USE_FULL_ASSERT
void assert_failed(uint8_t *file, uint32_t line)
{
  (void)file;
  (void)line;
}
#endif
