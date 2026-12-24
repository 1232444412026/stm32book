/**
  ******************************************************************************
  * @file    stm32f1xx_hal_timebase_tim.c
  * @brief   用 TIM4 替代 SysTick 作为 HAL 的 1 ms 时基
  ******************************************************************************
  * FreeRTOS 的内核节拍占用了 SysTick，因此 HAL 的 1 ms 时基必须换到别的
  * 定时器上，否则 HAL_Delay / HAL_GetTick 会与内核争用 SysTick 导致时基混乱。
  * 本工程选用 TIM4：APB1 分频为 2 时定时器时钟自动 ×2 = 72 MHz，
  * PSC = 72-1 → 1 MHz，ARR = 1000-1 → 每 1 ms 更新一次中断。
  ******************************************************************************
  */
#include "main.h"

TIM_HandleTypeDef htim4;

HAL_StatusTypeDef HAL_InitTick(uint32_t TickPriority)
{
  RCC_ClkInitTypeDef clkconfig;
  uint32_t           uwTimclock;
  uint32_t           uwPrescalerValue;
  uint32_t           pFLatency;
  HAL_StatusTypeDef  status;

  __HAL_RCC_TIM4_CLK_ENABLE();

  HAL_RCC_GetClockConfig(&clkconfig, &pFLatency);

  uwTimclock = 2UL * HAL_RCC_GetPCLK1Freq();   /* APB1 分频为 2 时定时器时钟 ×2 */
  uwPrescalerValue = (uint32_t)((uwTimclock / 1000000U) - 1U);

  htim4.Instance               = TIM4;
  htim4.Init.Period            = (1000000U / 1000U) - 1U;   /* 1 kHz */
  htim4.Init.Prescaler         = uwPrescalerValue;
  htim4.Init.ClockDivision     = 0;
  htim4.Init.CounterMode       = TIM_COUNTERMODE_UP;
  htim4.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;

  status = HAL_TIM_Base_Init(&htim4);
  if (status != HAL_OK)
  {
    return status;
  }

  status = HAL_TIM_Base_Start_IT(&htim4);
  if (status != HAL_OK)
  {
    __HAL_RCC_TIM4_CLK_DISABLE();
    return status;
  }

  if (TickPriority < (1UL << __NVIC_PRIO_BITS))
  {
    HAL_NVIC_SetPriority(TIM4_IRQn, TickPriority, 0U);
    uwTickPrio = TickPriority;
  }
  else
  {
    status = HAL_ERROR;
  }

  HAL_NVIC_EnableIRQ(TIM4_IRQn);
  return status;
}

/* 关闭 TIM4 时基 */
void HAL_SuspendTick(void)
{
  __HAL_TIM_DISABLE_IT(&htim4, TIM_IT_UPDATE);
}

/* 恢复 TIM4 时基 */
void HAL_ResumeTick(void)
{
  __HAL_TIM_ENABLE_IT(&htim4, TIM_IT_UPDATE);
}

/* TIM4 更新中断回调：累加 HAL 毫秒计数 */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM4)
  {
    HAL_IncTick();
  }
}
