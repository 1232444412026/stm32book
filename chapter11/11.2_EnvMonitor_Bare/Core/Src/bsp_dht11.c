/**
  ******************************************************************************
  * @file    bsp_dht11.c
  * @brief   DHT11 单总线温湿度驱动（严格时序，纯 GPIO + TIM2 微秒延时）
  ******************************************************************************
  * 总线：PC3，开漏输出 + 外部 4.7kΩ 上拉。
  *
  * 通信时序：
  *   1) 主机拉低总线 ≥ 18 ms，随后释放，等待 20~40 μs；
  *   2) DHT11 回应 80 μs 低电平 + 80 μs 高电平；
  *   3) 连续传输 40 bit：每 bit 以 50 μs 低电平起始，
  *      高电平持续 26~28 μs 表示 0，持续约 70 μs 表示 1；
  *   4) 末位之后 DHT11 再拉低 50 μs 结束。
  *
  * 微秒延时依赖 TIM2：PSC=71，计数频率 1 MHz，1 个计数即 1 μs。
  * 由于时序对中断敏感，读取期间短暂关闭中断，读完后立即恢复。
  ******************************************************************************
  */
#include "bsp_dht11.h"
#include "tim.h"

/* DHT11 一次读取的字节数据：湿度整数、湿度小数、温度整数、温度小数、校验和 */
#define DHT11_BYTES   5

/* 最近一次失败发生在哪一步，供上层打印排查（0 = 成功）
   1 起始后等低电平超时（模块完全没应答，多为接线/上拉/供电）
   2 等应答高电平超时
   3 等应答结束低电平超时
   4 读位超时（时序被打断或延时不准）
   5 校验和不符（读到的数据不可信） */
uint8_t DHT11_LastStage = 0;
uint8_t DHT11_LastRaw[5] = {0};

/* 微秒级延时：基于 TIM2 的 1 MHz 计数（16 位无符号相减自动处理溢出） */
static void DHT11_DelayUs(uint16_t us)
{
  uint16_t start = (uint16_t)__HAL_TIM_GET_COUNTER(&htim2);

  while ((uint16_t)((uint16_t)__HAL_TIM_GET_COUNTER(&htim2) - start) < us)
  {
    /* 忙等，1 个计数 = 1 μs */
  }
}

/* 把总线切为开漏输出（写 0 拉低，写 1 释放给外部上拉拉高） */
static void DHT11_PinOutput(void)
{
  GPIO_InitTypeDef gpio = {0};

  gpio.Pin   = DHT11_Pin;
  gpio.Mode  = GPIO_MODE_OUTPUT_OD;
  gpio.Pull  = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(DHT11_GPIO_Port, &gpio);
}

/* 把总线切为输入，用于读取 DHT11 的应答与数据 */
static void DHT11_PinInput(void)
{
  GPIO_InitTypeDef gpio = {0};

  gpio.Pin  = DHT11_Pin;
  gpio.Mode = GPIO_MODE_INPUT;
  gpio.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(DHT11_GPIO_Port, &gpio);
}

/* 等待总线电平变为指定值，超时返回 0 */
static uint8_t DHT11_WaitLevel(GPIO_PinState level, uint16_t timeout_us)
{
  while (HAL_GPIO_ReadPin(DHT11_GPIO_Port, DHT11_Pin) != level)
  {
    if (timeout_us-- == 0)
    {
      return 0;
    }
    DHT11_DelayUs(1);
  }
  return 1;
}

/* 读取一个字节（8 bit，MSB 在前） */
static uint8_t DHT11_ReadByte(uint8_t *value)
{
  uint8_t i;
  uint8_t byte = 0;

  for (i = 0; i < 8; i++)
  {
    /* 等待本 bit 的 50 μs 低电平结束，即上升沿到来 */
    if (!DHT11_WaitLevel(GPIO_PIN_SET, 100))
    {
      DHT11_LastStage = 4;
      return 0;
    }

    /* 上升沿后 40 μs 处采样：仍为高 = 1，已变低 = 0 */
    DHT11_DelayUs(40);
    byte <<= 1;
    if (HAL_GPIO_ReadPin(DHT11_GPIO_Port, DHT11_Pin) == GPIO_PIN_SET)
    {
      byte |= 0x01;
      /* 高电平约 70 μs，等待其结束（下降沿） */
      if (!DHT11_WaitLevel(GPIO_PIN_RESET, 100))
      {
        DHT11_LastStage = 4;
        return 0;
      }
    }
  }

  *value = byte;
  return 1;
}

uint8_t DHT11_Read(float *temp, float *humi)
{
  uint8_t buf[DHT11_BYTES] = {0};
  uint8_t i;
  uint16_t sum;
  uint8_t ok;

  /* --- 起始信号 --- */
  DHT11_PinOutput();
  HAL_GPIO_WritePin(DHT11_GPIO_Port, DHT11_Pin, GPIO_PIN_RESET);
  HAL_Delay(20);                /* 拉低 ≥ 18 ms；此时中断仍打开，HAL_Delay 依赖 SysTick */
  __disable_irq();              /* 关中断，保证后续微秒级时序不被 SysTick/串口打断 */
  HAL_GPIO_WritePin(DHT11_GPIO_Port, DHT11_Pin, GPIO_PIN_SET);  /* 释放总线 */
  DHT11_DelayUs(30);
  DHT11_PinInput();

  /* --- 等待 DHT11 应答：80 μs 低 + 80 μs 高 --- */
  if (!DHT11_WaitLevel(GPIO_PIN_RESET, 200))
  {
    __enable_irq();
    DHT11_PinOutput();
    DHT11_LastStage = 1;
    return 0;
  }
  if (!DHT11_WaitLevel(GPIO_PIN_SET, 200))
  {
    __enable_irq();
    DHT11_PinOutput();
    DHT11_LastStage = 2;
    return 0;
  }
  if (!DHT11_WaitLevel(GPIO_PIN_RESET, 200))
  {
    __enable_irq();
    DHT11_PinOutput();
    DHT11_LastStage = 3;
    return 0;
  }
  DHT11_LastStage = 0;

  /* --- 连续读取 5 字节 --- */
  ok = 1;
  for (i = 0; i < DHT11_BYTES; i++)
  {
    if (!DHT11_ReadByte(&buf[i]))
    {
      ok = 0;
      break;
    }
  }

  __enable_irq();               /* 恢复中断 */
  DHT11_PinOutput();            /* 总线恢复为空闲输出 */

  /* 留存原始字节，供失败时打印 */
  for (i = 0; i < DHT11_BYTES; i++)
  {
    DHT11_LastRaw[i] = buf[i];
  }

  if (!ok)
  {
    if (DHT11_LastStage == 0U)
    {
      DHT11_LastStage = 4;
    }
    return 0;
  }

  /* --- 校验：前 4 字节之和的低 8 位 == 第 5 字节 --- */
  sum = (uint16_t)buf[0] + buf[1] + buf[2] + buf[3];
  if ((uint8_t)sum != buf[4])
  {
    DHT11_LastStage = 5;
    return 0;
  }

  DHT11_LastStage = 0;

  *humi = (float)buf[0];
  *temp = (float)buf[2];
  return 1;
}
