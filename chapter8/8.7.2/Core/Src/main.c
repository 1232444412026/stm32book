/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : ENC28J60 以太网控制器 SPI 驱动框架
  ******************************************************************************
  * 硬件连接（NUCLEO-F103RB，按书稿 8.7.2 修正后的正确引脚）：
  *   ENC28J60 SCK  --- PB13  （SPI2_SCK，SPI2 无重映射）
  *   ENC28J60 MISO --- PB14  （SPI2_MISO）
  *   ENC28J60 MOSI --- PB15  （SPI2_MOSI）
  *   ENC28J60 CS   --- PA4   （软件片选，低电平有效）
  *   ENC28J60 VCC  --- 3.3V
  *   ENC28J60 GND  --- GND
  *
  * 注意：用户提示词中的 PB10 不是 SPI2_SCK，本工程按实际手册的 PB13 接线。
  *
  * 运行流程：
  *   1. 读硬件版本号（ERVID）验证 SPI 通路，ENC28J60 通常返回 0x06
  *   2. 初始化（复位、MAC/PHY、使能接收）
  *   3. 设置本地 MAC 地址为 00:04:A3:12:34:56
  *   4. 持续检查是否有收包并打印长度；每隔 5 秒发送一张 ARP 广播测试帧
  *
  * 本文件重点演示驱动框架，TCP/IP 协议栈（如 lwIP）不在本节范围内。
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include "spi.h"
#include "enc28j60.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
UART_HandleTypeDef huart2;

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_USART2_UART_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* 重定向 printf 到 USART2（NUCLEO-F103RB 板载 ST-Link 虚拟串口） */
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
  MX_SPI2_Init();
  MX_USART2_UART_Init();
  /* USER CODE BEGIN 2 */

  printf("\r\n==============================================\r\n");
  printf(" ENC28J60 Test (SPI2)\r\n");
  printf(" SCK=PB13 MISO=PB14 MOSI=PB15 CS=PA4\r\n");
  printf("==============================================\r\n");

  /* 等待 ENC28J60 上电稳定 */
  HAL_Delay(200);

  /* 1. 读硬件版本号，快速验证 SPI 通路 */
  {
    uint8_t rev = ENC_GetVersion();
    printf("Chip revision = 0x%02X  (expect 0x06)\r\n", rev);
    if (rev == 0x00u || rev == 0xFFu)
    {
      printf("ERROR: SPI not communicating! Check wiring (PB13=SCK, PA4=CS, 3.3V/GND).\r\n");
      while (1);
    }
  }

  /* 2. 完整初始化 */
  if (ENC_Init() != HAL_OK)
  {
    printf("ENC_Init failed\r\n");
    while (1);
  }
  printf("ENC_Init OK.\r\n");

  /* 3. 设置本地 MAC 地址 */
  {
    const uint8_t my_mac[6] = { 0x00, 0x04, 0xA3, 0x12, 0x34, 0x56 };
    ENC_SetMAC(my_mac);
    printf("MAC set to 00:04:A3:12:34:56\r\n");
  }

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */

  uint32_t last_tx = 0u;

  while (1)
  {
    /* 轮询收包 */
    static uint8_t rxBuf[1536];
    uint16_t rx_len = ENC_ReceiveFrame(rxBuf, sizeof(rxBuf));
    if (rx_len > 0u)
    {
      /* 打印前 6 字节目标 MAC 与帧长 */
      printf("RX %4u bytes, dst MAC: %02X %02X %02X %02X %02X %02X\r\n",
             rx_len, rxBuf[0], rxBuf[1], rxBuf[2], rxBuf[3], rxBuf[4], rxBuf[5]);
    }

    /* 每 5 秒发一张 ARP 广播测试帧 */
    if ((HAL_GetTick() - last_tx) > 5000u)
    {
      /* ARP 请求：目标 MAC 全 FF，源 MAC=本地，操作码=1 (ARP Request) */
      static uint8_t arp_frame[60] = {
        /* Ethernet Header */
        0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,   /* 目标 MAC */
        0x00, 0x04, 0xA3, 0x12, 0x34, 0x56,   /* 源 MAC */
        0x08, 0x06,                           /* 类型 = ARP */
        /* ARP Payload */
        0x00, 0x01,                           /* Hardware Type = Ethernet */
        0x08, 0x00,                           /* Protocol Type = IPv4 */
        0x06, 0x04,                           /* HW Len=6, Proto Len=4 */
        0x00, 0x01,                           /* Operation = ARP Request */
        0x00, 0x04, 0xA3, 0x12, 0x34, 0x56,   /* Sender MAC */
        0xC0, 0xA8, 0x01, 0xAA,               /* Sender IP = 192.168.1.170 */
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00,   /* Target MAC (unknown) */
        0xC0, 0xA8, 0x01, 0x01,               /* Target IP = 192.168.1.1 */
      };

      HAL_StatusTypeDef ret = ENC_SendFrame(0x1A00, arp_frame, sizeof(arp_frame));
      if (ret == HAL_OK)
      {
        printf("TX OK  (60-byte ARP broadcast)\r\n");
      }
      else
      {
        printf("TX FAIL ret=%d\r\n", (int)ret);
      }
      last_tx = HAL_GetTick();
    }

    HAL_Delay(10);

    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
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

  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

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

/**
  * @brief USART2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART2_UART_Init(void)
{
  huart2.Instance = USART2;
  huart2.Init.BaudRate = 115200;
  huart2.Init.WordLength = UART_WORDLENGTH_8B;
  huart2.Init.StopBits = UART_STOPBITS_1;
  huart2.Init.Parity = UART_PARITY_NONE;
  huart2.Init.Mode = UART_MODE_TX_RX;
  huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart2.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
/* USER CODE BEGIN MX_GPIO_Init_1 */
/* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

/* USER CODE BEGIN MX_GPIO_Init_2 */
/* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  __disable_irq();
  while (1)
  {
  }
}

#ifdef  USE_FULL_ASSERT
void assert_failed(uint8_t *file, uint32_t line)
{
}
#endif /* USE_FULL_ASSERT */
