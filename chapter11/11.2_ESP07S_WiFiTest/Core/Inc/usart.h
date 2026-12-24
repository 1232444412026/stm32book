#ifndef __USART_H
#define __USART_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

extern UART_HandleTypeDef huart1;   /* ESP-07S£ºUSART1£¬PA9/PA10 */
extern UART_HandleTypeDef huart2;   /* µ÷ÊÔ¿Ú£ºUSART2£¬°åÔØ VCP */

void MX_USART1_UART_Init(void);
void MX_USART2_UART_Init(void);

#ifdef __cplusplus
}
#endif

#endif
