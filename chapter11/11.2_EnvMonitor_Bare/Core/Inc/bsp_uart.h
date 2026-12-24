/**
  ******************************************************************************
  * @file    bsp_uart.h
  * @brief   串口驱动：USART2 调试输出（printf）、USART1 的 DMA + IDLE 按帧接收
  ******************************************************************************
  */
#ifndef __BSP_UART_H
#define __BSP_UART_H

#include "main.h"

#define BSP_UART_RX_BUF_SIZE   128U

/* 启动 USART1 的 DMA + IDLE 接收（ESP8266 的应答按帧缓存在内部缓冲区） */
void BSP_UART_ESP_StartRx(void);

/* 取出一帧 USART1 接收数据（主循环调用）
   返回值：帧长度，0 表示当前没有新帧
   注意：缓冲区由调用者提供，长度至少 BSP_UART_RX_BUF_SIZE + 1 */
uint16_t BSP_UART_ESP_TakeFrame(char *out, uint16_t max_len);

#endif /* __BSP_UART_H */
