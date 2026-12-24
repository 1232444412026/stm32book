/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   智能环境监测站（FreeRTOS 方案）公共引脚定义
  ******************************************************************************
  * 硬件分配（NUCLEO-F103RB）：
  *   PA5  --- LD2，报警指示（高电平点亮）
  *   PC13 --- B1 按键，EXTI13，按下为低电平
  *   PC3  --- DHT11 DATA，单总线（开漏输出 + 外部 4.7k 上拉）
  *   PB8  --- I2C1_SCL（OLED + BH1750 共用，I2C1 重映射引脚）
  *   PB9  --- I2C1_SDA
  *   PA2/PA3   --- USART2，printf 调试输出（板载 ST-Link 虚拟串口）
  *   PA9/PA10  --- USART1，ESP8266 WiFi 模块（交叉接线）
  ******************************************************************************
  */
/* USER CODE END Header */

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32f1xx_hal.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */

/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */

/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */

/* USER CODE END EM */

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define LD2_Pin            GPIO_PIN_5
#define LD2_GPIO_Port      GPIOA
#define KEY_Pin            GPIO_PIN_13
#define KEY_GPIO_Port      GPIOC
#define DHT11_Pin          GPIO_PIN_3
#define DHT11_GPIO_Port    GPIOC
#define ESP_TX_Pin         GPIO_PIN_9
#define ESP_TX_GPIO_Port   GPIOA
#define ESP_RX_Pin         GPIO_PIN_10
#define ESP_RX_GPIO_Port   GPIOA
#define DBG_TX_Pin         GPIO_PIN_2
#define DBG_TX_GPIO_Port   GPIOA
#define DBG_RX_Pin         GPIO_PIN_3
#define DBG_RX_GPIO_Port   GPIOA
#define I2C1_SCL_Pin       GPIO_PIN_8
#define I2C1_SCL_GPIO_Port GPIOB
#define I2C1_SDA_Pin       GPIO_PIN_9
#define I2C1_SDA_GPIO_Port GPIOB

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
