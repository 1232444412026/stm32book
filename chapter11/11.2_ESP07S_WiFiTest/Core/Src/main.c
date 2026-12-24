/**
  ******************************************************************************
  * @file    main.c
  * @brief   第11章 ESP-07S WiFi 单项测试
  *
  * 串口分配：
  *   USART2 PA2/PA3 -> 板载 ST-Link 虚拟串口（printf），插一根 USB 即可
  *   USART1 PA9/PA10 -> ESP-07S（AT 指令）
  *
  * 测试流程：
  *   1) AT            模块是否在线
  *   2) AT+GMR        读取固件版本
  *   3) AT+CWMODE=1   Station 模式
  *   4) AT+CWJAP      连接热点
  *   5) AT+CIFSR      查看获取到的 IP
  *   6) AT+PING       外网联通性
  *
  * 结果：全部通过 LD2 常灭，有失败则 LD2 200ms 闪烁
  *      按 B1（PC13）可重新跑一遍
  ******************************************************************************
  */
#include "main.h"
#include "gpio.h"
#include "usart.h"
#include "wifi_test.h"
#include <stdio.h>

void SystemClock_Config(void);

int main(void)
{
    uint32_t blink_tick = 0;

    HAL_Init();
    SystemClock_Config();

    MX_GPIO_Init();
    MX_USART1_UART_Init();      /* ESP-07S -> PA9/PA10 */
    MX_USART2_UART_Init();      /* printf   -> PA2/PA3（VCP） */

    printf("\r\n\r\n");
    printf("=====================================\r\n");
    printf(" 11.2 ESP-07S WiFi Test (NUCLEO-F103RB)\r\n");
    printf(" ESP RX <- PA9(TX)   ESP TX -> PA10(RX)\r\n");
    printf(" Debug   -> PA2/PA3 (USART2 VCP) 115200 8N1\r\n");
    printf("=====================================\r\n");

    WIFI_Test_Init();

    LED_On();
    WIFI_Test_RunAll();
    LED_Off();

    while (1)
    {
        /* 按键重测 */
        if (KEY_GetEvent())
        {
            LED_On();
            WIFI_Test_RunAll();
            LED_Off();
        }

        /* 空闲时把模块主动上报的信息（如断开连接）转发出来 */
        WIFI_Bridge_Poll();

        /* 有失败项则闪烁提示 */
        if (WIFI_Test_GetFailCount() != 0U)
        {
            if ((HAL_GetTick() - blink_tick) >= 200U)
            {
                blink_tick = HAL_GetTick();
                LED_Toggle();
            }
        }
        else
        {
            LED_Off();
        }
    }
}

/**
  * @brief 72MHz：HSE 8MHz × 9
  */
void SystemClock_Config(void)
{
    RCC_OscInitTypeDef osc = {0};
    RCC_ClkInitTypeDef clk = {0};

    osc.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    osc.HSEState = RCC_HSE_ON;
    osc.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
    osc.PLL.PLLState = RCC_PLL_ON;
    osc.PLL.PLLSource = RCC_PLLSOURCE_HSE;
    osc.PLL.PLLMUL = RCC_PLL_MUL9;
    if (HAL_RCC_OscConfig(&osc) != HAL_OK)
    {
        Error_Handler();
    }

    clk.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
                  | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    clk.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    clk.AHBCLKDivider = RCC_SYSCLK_DIV1;
    clk.APB1CLKDivider = RCC_HCLK_DIV2;
    clk.APB2CLKDivider = RCC_HCLK_DIV1;
    if (HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_2) != HAL_OK)
    {
        Error_Handler();
    }
}

void Error_Handler(void)
{
    __disable_irq();
    while (1)
    {
    }
}

#ifdef USE_FULL_ASSERT
void assert_failed(uint8_t *file, uint32_t line)
{
    (void)file;
    (void)line;
}
#endif
