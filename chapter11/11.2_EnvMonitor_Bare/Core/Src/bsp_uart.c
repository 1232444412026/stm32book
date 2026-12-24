/**
  ******************************************************************************
  * @file    bsp_uart.c
  * @brief   串口驱动：printf 重定向到 USART2 + USART1 的 DMA/IDLE 按帧接收
  ******************************************************************************
  * printf 走 USART2（PA2/PA3，板载 ST-Link 虚拟串口）。Keil 使用 MicroLIB
  * 时，只需实现 fputc 即可完成重定向，无需关闭半主机模式。
  *
  * USART1（PA9/PA10）接 ESP8266，使用 DMA1_Channel5 + IDLE 空闲中断接收
  * AT 指令的应答。半传输中断被关闭，避免半帧数据被误判成完整帧。
  ******************************************************************************
  */
#include "bsp_uart.h"
#include "usart.h"
#include "dma.h"
#include <stdio.h>

/* ESP8266 的 DMA 接收缓冲 */
static uint8_t  s_rx_dma_buf[BSP_UART_RX_BUF_SIZE];

/* 供主循环读取的整帧缓冲区（ISR 写入、主循环读出） */
static uint8_t  s_rx_frame[BSP_UART_RX_BUF_SIZE + 1U];
static volatile uint16_t s_rx_len   = 0;
static volatile uint8_t  s_rx_ready = 0;

/* ---------------- printf 重定向（USART2） ---------------- */
int fputc(int ch, FILE *f)
{
  uint8_t c = (uint8_t)ch;
  (void)f;
  HAL_UART_Transmit(&huart2, &c, 1, HAL_MAX_DELAY);
  return ch;
}

/* ---------------- USART1 DMA + IDLE 接收 ---------------- */
void BSP_UART_ESP_StartRx(void)
{
  if (HAL_UARTEx_ReceiveToIdle_DMA(&huart1, s_rx_dma_buf, BSP_UART_RX_BUF_SIZE) == HAL_OK)
  {
    /* 关闭半传输中断，只在整帧空闲或缓冲满时响应 */
    __HAL_DMA_DISABLE_IT(&hdma_usart1_rx, DMA_IT_HT);
  }
}

/* 长度在“空闲事件”或“缓冲满”时触发 */
void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size)
{
  if (huart->Instance == USART1)
  {
    uint16_t i;

    if (Size > BSP_UART_RX_BUF_SIZE)
    {
      Size = BSP_UART_RX_BUF_SIZE;
    }

    for (i = 0; i < Size; i++)
    {
      s_rx_frame[i] = s_rx_dma_buf[i];
    }
    s_rx_frame[Size] = '\0';
    s_rx_len   = Size;
    s_rx_ready = 1;

    /* 立即重新挂载接收，避免下一帧丢失头部 */
    (void)HAL_UARTEx_ReceiveToIdle_DMA(&huart1, s_rx_dma_buf, BSP_UART_RX_BUF_SIZE);
    __HAL_DMA_DISABLE_IT(&hdma_usart1_rx, DMA_IT_HT);
  }
}

uint16_t BSP_UART_ESP_TakeFrame(char *out, uint16_t max_len)
{
  uint16_t len = 0;

  /* 短临界区，保证读期间 ISR 不会改写缓冲区 */
  __disable_irq();
  if (s_rx_ready)
  {
    len = s_rx_len;
    if (len >= max_len)
    {
      len = max_len - 1U;
    }
    {
      uint16_t i;
      for (i = 0; i < len; i++)
      {
        out[i] = (char)s_rx_frame[i];
      }
      out[len] = '\0';
    }
    s_rx_ready = 0;
  }
  __enable_irq();

  return len;
}

/* 串口出错（溢出/帧错/噪声错）时 HAL 会中止 DMA 接收，
   这里立即重新挂载，保证驱动能自恢复。ESP8266 复位瞬间的
   74880 波特启动信息就会触发这类错误。 */
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART1)
  {
    __HAL_UART_CLEAR_OREFLAG(huart);
    (void)HAL_UARTEx_ReceiveToIdle_DMA(&huart1, s_rx_dma_buf, BSP_UART_RX_BUF_SIZE);
    __HAL_DMA_DISABLE_IT(&hdma_usart1_rx, DMA_IT_HT);
  }
}
