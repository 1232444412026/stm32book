/**
  ******************************************************************************
  * @file    bsp_key.c
  * @brief   PC13（B1 用户按键）驱动，EXTI 下降沿触发
  ******************************************************************************
  * B1 按键接 PC13，按下为低电平。端口由 MX_GPIO_Init() 配置为
  * 下降沿触发的外部中断（内部上拉）。中断服务函数调用
  * HAL_GPIO_EXTI_IRQHandler()，最终进入下面的 HAL_GPIO_EXTI_Callback()。
  * 中断内不做任何耗时操作，只置位一个事件标志，主循环再处理。
  ******************************************************************************
  */
#include "bsp_key.h"

/* 按键事件标志：1 表示发生了一次按下 */
/* 消抖时间：一次按下产生的抖动通常持续几毫秒到几十毫秒 */
#define KEY_DEBOUNCE_MS   200U

static volatile uint8_t s_key_event = 0;

/* 1 = 允许接受下一次按下。只有检测到按键已松开才重新置 1，
   这样一次物理按下无论抖动多少次都只产生一个事件。 */
static volatile uint8_t s_key_armed = 1;

/* 按键按下钩子：裸机版为空实现；FreeRTOS 版在 app_main.c 中重写，
   用于在中断里释放二值信号量。 */
__weak void KEY_PressHook(void)
{
}

void KEY_Init(void)
{
  s_key_event = 0;
}

uint8_t KEY_GetEvent(void)
{
  uint8_t ev = s_key_event;

  if (ev)
  {
    s_key_event = 0;
  }

  /* 按键已松开（高电平）才重新允许接受下一次按下 */
  if (HAL_GPIO_ReadPin(KEY_GPIO_Port, KEY_Pin) == GPIO_PIN_SET)
  {
    s_key_armed = 1;
  }
  return ev;
}

/**
  * @brief  EXTI 中断回调：所有 GPIO 外部中断都会进入此函数
  * @param  GPIO_Pin: 触发中断的引脚
  * @note   必须用判断引脚的方式区分来源，避免误判其它 EXTI 线。
  */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
  static uint32_t s_last = 0U;

  if (GPIO_Pin == KEY_Pin)
  {
    uint32_t now = HAL_GetTick();

    /* 双重消抖：
       1) 未松开（s_key_armed = 0）时的任何下降沿都丢弃；
       2) 再叠加时间窗，防止松开瞬间的抖动又被当成一次按下。 */
    if (!s_key_armed)
    {
      return;
    }
    if ((s_last != 0U) && ((now - s_last) < KEY_DEBOUNCE_MS))
    {
      return;
    }
    s_last = now;
    s_key_armed = 0;

    s_key_event = 1;
    KEY_PressHook();     /* 供 FreeRTOS 版释放信号量，裸机版为空 */
  }
}
