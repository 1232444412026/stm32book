/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : PCF8563 实时时钟实验（I2C1，PB6/PB7）
  ******************************************************************************
  * 硬件连接（NUCLEO-F103RB）：
  *   PCF8563 SCL --- PB6   （I2C1_SCL，默认引脚）
  *   PCF8563 SDA --- PB7   （I2C1_SDA，默认引脚）
  *   PCF8563 VCC --- 3.3V
  *   PCF8563 GND --- GND
  *
  * 串口输出（115200 8N1）：
  *   每秒输出一行“20YY-MM-DD WX hh:mm:ss”
  *   如果 VL 位为 1（时钟曾停振），会先用编译时刻（即烧录时的当前时间）
  *   初始化芯片，再开始显示
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include "i2c.h"
#include "pcf8563.h"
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
static void GetBuildTime(PCF8563_Time_t *t);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* 重定向 printf 到 USART2（NUCLEO-F103RB 板载 ST-Link 虚拟串口） */
int fputc(int ch, FILE *f)
{
    HAL_UART_Transmit(&huart2, (uint8_t *)&ch, 1, HAL_MAX_DELAY);
    return ch;
}

/**
  * @brief  用编译时刻（__DATE__ / __TIME__）生成当前时间
  * @note   __DATE__ 形如 "Nov 20 2026"，__TIME__ 形如 "14:23:45"；
  *         编译、下载后立即运行，因此可近似当作“当前时间”
  * @param  t: 输出时间结构体
  */
static void GetBuildTime(PCF8563_Time_t *t)
{
  static const char month_name[12][4] =
  {
    "Jan", "Feb", "Mar", "Apr", "May", "Jun",
    "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
  };
  const char *d  = __DATE__;
  const char *tm = __TIME__;
  uint8_t i, month, day, year, hour, minute, second;
  int zy, zm, h;

  /* 1. 解析月份缩写 */
  for (i = 0; i < 12u; i++)
  {
    if (d[0] == month_name[i][0] &&
        d[1] == month_name[i][1] &&
        d[2] == month_name[i][2])
    {
      break;
    }
  }
  month = (uint8_t)(i + 1u);

  /* 2. 解析日：单位数时 __DATE__ 的第 4 个字符是空格，如 "Nov  5 2026" */
  day = (uint8_t)(((d[4] == ' ') ? 0u : (uint8_t)(d[4] - '0')) * 10u
                  + (uint8_t)(d[5] - '0'));

  /* 3. 解析年份后两位：__DATE__ 的 d[9]、d[10] 是 "26" */
  year = (uint8_t)((uint8_t)(d[9] - '0') * 10u + (uint8_t)(d[10] - '0'));

  /* 4. 解析时分秒 */
  hour   = (uint8_t)((uint8_t)(tm[0] - '0') * 10u + (uint8_t)(tm[1] - '0'));
  minute = (uint8_t)((uint8_t)(tm[3] - '0') * 10u + (uint8_t)(tm[4] - '0'));
  second = (uint8_t)((uint8_t)(tm[6] - '0') * 10u + (uint8_t)(tm[7] - '0'));

  /* 5. 蔡勒公式求星期：结果 h 的 0=周六、1=周日、……、6=周五 */
  zy = 2000 + (int)year;
  zm = (int)month;
  if (zm < 3)
  {
    zm += 12;      /* 1、2 月按上一年的 13、14 月计算 */
    zy -= 1;
  }
  h = ((int)day + (13 * (zm + 1)) / 5 + (zy % 100) + (zy % 100) / 4
       + (zy / 100) / 4 + 5 * (zy / 100)) % 7;

  t->year    = year;
  t->month   = month;
  t->day     = day;
  t->weekday = (uint8_t)((h + 6) % 7);   /* 转成本工程的 0=周日 … 6=周六 */
  t->hour    = hour;
  t->minute  = minute;
  t->second  = second;
  t->valid   = 1u;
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
  MX_I2C1_Init();
  MX_USART2_UART_Init();
  /* USER CODE BEGIN 2 */

  printf("\r\n==============================================\r\n");
  printf(" PCF8563 RTC Test (I2C1 PB6=SCL PB7=SDA)\r\n");
  printf("==============================================\r\n");

  /* 等待 PCF8563 上电稳定 */
  HAL_Delay(100);

  /* 1. 读一个寄存器快速验证 I2C 通信：控制寄存器 1 上电后通常为 0x08 或 0x00 */
  {
    uint8_t reg = 0xFF;
    if (PCF8563_ReadID(PCF8563_REG_CONTROL1, &reg) != HAL_OK)
    {
      printf("I2C error: cannot read control register, check wiring & pull-up\r\n");
      while (1);     /* 卡死，提示用户排查 */
    }
    printf("Control1 = 0x%02X  (expect 0x00 or 0x08)\r\n", reg);
  }

  /* 2. 初始化芯片（清 STOP 位，开始走时） */
  if (PCF8563_Init() != HAL_OK)
  {
    printf("PCF8563 init failed\r\n");
    while (1);
  }

  /* 3. 读时间，若 VL=1 说明时钟曾停振，用编译时刻（约等于当前时间）初始化 */
  {
    PCF8563_Time_t now;
    if (PCF8563_ReadTime(&now) == HAL_OK && now.valid == 0u)
    {
      GetBuildTime(&now);
      printf("VL=1: oscillator was stopped, init to 20%02u-%02u-%02u %02u:%02u:%02u\r\n",
             now.year, now.month, now.day,
             now.hour, now.minute, now.second);
      PCF8563_WriteTime(&now);
    }
  }

  printf("RTC ready.\r\n");

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    PCF8563_Time_t now;

    if (PCF8563_ReadTime(&now) == HAL_OK)
    {
      if (now.valid)
      {
        /* 星期名查表 */
        static const char *weekday_name[] = {
          "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"
        };
        printf("20%02u-%02u-%02u %3s %02u:%02u:%02u\r\n",
               now.year, now.month, now.day,
               weekday_name[now.weekday < 7 ? now.weekday : 0],
               now.hour, now.minute, now.second);
      }
      else
      {
        printf("VL=1, time invalid!\r\n");
      }
    }
    else
    {
      printf("I2C read error\r\n");
    }

    HAL_Delay(1000);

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

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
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

/**
  * @brief USART2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART2_UART_Init(void)
{

  /* USER CODE BEGIN USART2_Init 0 */

  /* USER CODE END USART2_Init 0 */

  /* USER CODE BEGIN USART2_Init 1 */

  /* USER CODE END USART2_Init 1 */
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
  /* USER CODE BEGIN USART2_Init 2 */

  /* USER CODE END USART2_Init 2 */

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
