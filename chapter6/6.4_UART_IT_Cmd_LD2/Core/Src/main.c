/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "usart.h"
#include "gpio.h"
#include "stdio.h"
/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <string.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
/* 命令行缓冲区长度（含结尾 '\0'）：一条 "LED TOGGLE\r\n" 只占 12 个字符，
   留 32 字节足够覆盖常见的上位机指令 */
#define CMD_BUF_SIZE        32u

/* 半行超时时间（ms）：一条命令收到一半后超过该时间没有新字节，就把缓冲区清空，
   防止上一次的残包和下一次命令拼在一起 */
#define CMD_IDLE_TIMEOUT_MS 500u
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

/* 中断模式下每次只收 1 个字节，这里是那个字节的落脚点（必须在整个接收过程中有效） */
static uint8_t  g_rx_byte;

/* 命令行缓冲区：中断回调里逐字节累加，遇到 '\r' 或 '\n' 认为一行结束 */
static char     g_cmd_buf[CMD_BUF_SIZE];

/* 当前缓冲区里已经累加的字节数（不含结束符） */
static volatile uint16_t g_cmd_len;

/* 整行副本 + 就绪标志：中断写 g_cmd_line，主循环读 g_cmd_line，
   用两份缓冲区避免主循环解析时被新到的字符冲掉 */
static char     g_cmd_line[CMD_BUF_SIZE];
static volatile uint8_t  g_cmd_ready;

/* 超长行丢弃标志：行内一旦溢出，就把本行剩余字符全部丢掉，等 '\r'/'\n' 再恢复 */
static volatile uint8_t  g_line_discard;

/* 最近一次收到字节的时刻，用于半行超时判断 */
static volatile uint32_t g_last_rx_tick;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
static void Uart_SendString(const char *str);
static void Led_Set(uint8_t on);
static void Led_Toggle(void);
static uint8_t Led_IsOn(void);
static void Cmd_PrintHelp(void);
static void Cmd_Execute(char *line);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
/**
 * @brief  printf 重定向：把标准库输出接到 USART2
 * @note   长度必须是 1 字节。6.3.1 的示例里写成 2，会把 int 高位的 0 也发出去，
 *         于是每两个字符之间会多一个 0x00，这里一并修正。
 */
int fputc(int ch, FILE *f)
{
  HAL_UART_Transmit(&huart2, (uint8_t *)&ch, 1, HAL_MAX_DELAY);
  return ch;
}
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_USART2_UART_Init();
  /* USER CODE BEGIN 2 */

  /* 先把 LD2 熄灭，保证上电状态确定 */
  Led_Set(0);

  /* 开机信息走 printf（内部就是 fputc -> USART2） */
  printf("\r\n===== 6.4 UART Interrupt Command Demo =====\r\n");
  printf("USART2: PA2(TX) / PA3(RX), 115200-8-N-1\r\n");

  /* 启动第一次中断接收。之后每收 1 个字节都会进入 HAL_UART_RxCpltCallback，
     回调里再重新挂一次，形成"收 1 字节 -> 回调 -> 再收 1 字节"的循环 */
  HAL_UART_Receive_IT(&huart2, &g_rx_byte, 1);

  Uart_SendString("Type HELP + Enter to list commands.\r\n");
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */

    /* ---------- 1. 解析中断拼好的整行命令 ---------- */
    if (g_cmd_ready)
    {
      g_cmd_ready = 0u;
      Cmd_Execute(g_cmd_line);
    }

    /* ---------- 2. 半行超时保护 ---------- */
    if (g_cmd_len > 0u)
    {
      if ((HAL_GetTick() - g_last_rx_tick) > CMD_IDLE_TIMEOUT_MS)
      {
        /* 清缓冲区时短暂关中断，避免和回调写同一批变量打架 */
        __disable_irq();
        g_cmd_len = 0u;
        g_line_discard = 0u;
        __enable_irq();

        Uart_SendString("ERR: line timeout, buffer cleared\r\n");
      }
    }
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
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

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/**
 * @brief  用阻塞方式发送一个以 '\0' 结尾的字符串
 * @note   只在主循环上下文调用；中断回调里禁止调用（会阻塞中断）
 */
static void Uart_SendString(const char *str)
{
  HAL_UART_Transmit(&huart2, (uint8_t *)str, (uint16_t)strlen(str), HAL_MAX_DELAY);
}

/**
 * @brief  设置 LD2 状态
 * @param  on: 1 = 点亮，0 = 熄灭
 * @note   NUCLEO-F103RB 的 LD2 接在 PA5，高电平有效
 */
static void Led_Set(uint8_t on)
{
  HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, (on != 0u) ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

/**
 * @brief  翻转 LD2 状态
 */
static void Led_Toggle(void)
{
  HAL_GPIO_TogglePin(LD2_GPIO_Port, LD2_Pin);
}

/**
 * @brief  读取 LD2 当前状态
 * @retval 1 = 亮，0 = 灭
 */
static uint8_t Led_IsOn(void)
{
  return (HAL_GPIO_ReadPin(LD2_GPIO_Port, LD2_Pin) == GPIO_PIN_SET) ? 1u : 0u;
}

/**
 * @brief  打印命令列表
 */
static void Cmd_PrintHelp(void)
{
  Uart_SendString("Commands:\r\n"
                  "  LED ON      - turn LD2 on\r\n"
                  "  LED OFF     - turn LD2 off\r\n"
                  "  LED TOGGLE  - toggle LD2\r\n"
                  "  LED STATUS  - report LD2 state\r\n"
                  "  HELP        - show this list\r\n");
}

/**
 * @brief  解析并执行一条命令行
 * @param  line: 以 '\0' 结尾的命令行（已经去掉 '\r' / '\n'）
 * @note   运行在主循环上下文，可以放心使用阻塞发送来回复上位机
 */
static void Cmd_Execute(char *line)
{
  char *p;

  /* 1. 统一转成大写，实现不区分大小写（"led on" 和 "LED ON" 等价） */
  for (p = line; *p != '\0'; p++)
  {
    if ((*p >= 'a') && (*p <= 'z'))
    {
      *p = (char)(*p - 'a' + 'A');
    }
  }

  /* 2. 先回显收到的命令，便于在串口助手里确认收到的是什么 */
  Uart_SendString("> ");
  Uart_SendString(line);
  Uart_SendString("\r\n");

  /* 3. 命令分发：只有完全匹配才执行，避免 "LED ONXYZ" 被误判 */
  if (strcmp(line, "LED ON") == 0)
  {
    Led_Set(1);
    Uart_SendString("OK: LD2 = ON\r\n");
  }
  else if (strcmp(line, "LED OFF") == 0)
  {
    Led_Set(0);
    Uart_SendString("OK: LD2 = OFF\r\n");
  }
  else if (strcmp(line, "LED TOGGLE") == 0)
  {
    Led_Toggle();
    Uart_SendString((Led_IsOn() != 0u) ? "OK: LD2 = ON\r\n" : "OK: LD2 = OFF\r\n");
  }
  else if (strcmp(line, "LED STATUS") == 0)
  {
    Uart_SendString((Led_IsOn() != 0u) ? "LD2 = ON\r\n" : "LD2 = OFF\r\n");
  }
  else if ((strcmp(line, "HELP") == 0) || (strcmp(line, "?") == 0))
  {
    Cmd_PrintHelp();
  }
  else
  {
    Uart_SendString("ERR: unknown command\r\n");
    Uart_SendString("Type HELP to list all commands.\r\n");
  }
}

/**
 * @brief  UART 接收完成回调（中断模式，每收到 1 个字节进一次）
 * @note   运行在中断上下文，只做"搬运 + 置标志"，
 *         绝不要在这里用 HAL_Delay、printf、HAL_UART_Transmit 等阻塞函数
 */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
  uint8_t ch;

  if (huart->Instance != USART2)
  {
    return;
  }

  ch = g_rx_byte;                       /* 取走刚收到的那个字节 */
  g_last_rx_tick = HAL_GetTick();       /* 记录时刻，供半行超时判断 */

  if ((ch == '\r') || (ch == '\n'))
  {
    /* 行结束符：只有缓冲区里确实有内容才提交，
       这样串口助手发 "\r\n" 不会产生两条空命令 */
    if (g_line_discard)
    {
      g_line_discard = 0u;              /* 本行之前已溢出，这里只负责收尾 */
    }
    else if (g_cmd_len > 0u)
    {
      g_cmd_buf[g_cmd_len] = '\0';      /* 补字符串结束符 */
      memcpy(g_cmd_line, g_cmd_buf, (size_t)g_cmd_len + 1u);
      g_cmd_len = 0u;                   /* 缓冲区重新可用 */
      g_cmd_ready = 1u;                 /* 交给主循环解析 */
    }
  }
  else if (g_line_discard)
  {
    /* 正在丢弃溢出的半行，忽略后续字符 */
  }
  else if (g_cmd_len < (CMD_BUF_SIZE - 1u))
  {
    g_cmd_buf[g_cmd_len] = (char)ch;    /* 普通字符：累加到缓冲区 */
    g_cmd_len++;
  }
  else
  {
    /* 超长：整行作废，等下一个行结束符后重新开始 */
    g_line_discard = 1u;
    g_cmd_len = 0u;
  }

  /* 关键一步：每处理完 1 个字节必须重新挂一次，
     否则 HAL 只收第一个字节就不再产生接收中断 */
  HAL_UART_Receive_IT(&huart2, &g_rx_byte, 1);
}

/**
 * @brief  UART 错误回调（溢出、噪声、帧错误等）
 * @note   出错后 HAL 会停止接收，必须清标志并重新挂接收，否则串口就"哑"了
 */
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART2)
  {
    __HAL_UART_CLEAR_OREFLAG(huart);

    g_cmd_len = 0u;
    g_line_discard = 0u;

    HAL_UART_Receive_IT(&huart2, &g_rx_byte, 1);
  }
}
/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}

#ifdef  USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
