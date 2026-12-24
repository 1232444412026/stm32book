/**
  ******************************************************************************
  * @file    main.c
  * @brief   5.5.1 TIM2 ������ʱ�ж����� LD2
  *          ����ʱ�� + ��ֵ�жϷ�������ʱ
  *          ================================================================
  *          Ӳ�����ӣ�
  *            LD2 -> PA5������������ߵ�ƽ���������أ�
  *          ����˼�루��� HAL_Delay �ı�׼��������
  *            �� TIM2 �����̶� 1ms �����жϣ����жϻص���ֻ��һ����
  *            -- ����һ�� 32 λ�޷��� volatile ��������� g_uwMsTick��
  *            ��ѭ�����á���ֵ�жϡ�ʵ�ַ�������ʱ��
  *              uint32_t last = g_uwMsTick;
  *              while (1) {
  *                  if ((g_uwMsTick - last) >= 500) {
  *                      HAL_GPIO_TogglePin(PA5);
  *                      last = g_uwMsTick;
  *                  }
  *              }
  *          ��ֵ�ж�Ϊʲô����Ҫ���������
  *            uint32_t ���޷��Ų��룬������ CPU ����Ȼ�� 2^32 ȡģ��
  *            ���� g_uwMsTick �� 0xFFFFFFFF ���Ƶ� 0��
  *            (now - last) �Ľ����Ȼ����ʵ�����ĺ�������
  *          ISR Ϊʲôֻ��������
  *            �жϷ������Ҫ�����̡��ص���ֻдһ�� g_uwMsTick++��
  *            ҵ���߼�����ת LED�����ڷ��͡�״̬���ƽ���ȫ��������ѭ����
  *            ���� ISR ������������ʹ�����Դʱ������̬��������ֻ��
  *            ��ѭ������ISR д��volatile ���Ա�֤�ɼ��ԣ���
  ******************************************************************************
  */

/* ͷ�ļ� ------------------------------------------------------------------*/
#include "main.h"

/* �궨�� ------------------------------------------------------------------*/
/* LED��PA5������ LD2 */
#define LED_GPIO_PORT        GPIOA
#define LED_GPIO_PIN         GPIO_PIN_5

/* ��������ʱĿ�꣨ms����ÿ 500ms ��תһ�� LD2 -> 1Hz ��˸ */
#define LED_TOGGLE_INTERVAL_MS   500

/* ȫ�ֱ��� ----------------------------------------------------------------*/
TIM_HandleTypeDef htim2;                   /* TIM2 �����it.c �� extern ʹ�ã� */

/**
  * @brief  �����������ISR ��������ѭ������
  * @note   - volatile�����ѱ�����ÿ�ζ����´��ڴ�ȡ����Ҫ���浽�Ĵ���
  *         - uint32_t��4 �ֽڣ����ֵ 0xFFFFFFFF Լ���� 49.7 �첻���ƣ�
  *           �㹻һ��Ƕ��ʽ����������ʱ��ֵ�ж��Զ���ȷ
  *         - ��д���ģʽ��ֻ�� ISR д��ֻ����ѭ����������ԭ�Ӽ���
  */
volatile uint32_t g_uwMsTick = 0;

/* ˽�к������� ------------------------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_TIM2_Init(void);

/**
  * @brief  ������
  * @note   ��ʼ�� HAL / ʱ�� / GPIO / TIM2 �������жϣ�
  *         ��ѭ���ò�ֵ�жϷ�������ת LD2����ʹ�� HAL_Delay
  * @param  ��
  * @retval ��
  */
int main(void)
{
  /* STM32F103xB HAL ���ʼ����
       - ���� Flash Ԥȡָ
       - SysTick ��Ϊ HAL_Delay ��ʱ����1ms һ���жϣ�
       - ���� NVIC ���ȼ�����Ϊ Group 4��4 λ��ռ��0 λ�����ȼ���
       - ���� HAL_MspInit ���еײ��ʼ��
  */
  HAL_Init();

  /* ����ϵͳʱ�ӣ�SYSCLK = 64 MHz��HSI + PLL��HCLK 64MHz��APB1 32MHz�� */
  SystemClock_Config();

  /* ��ʼ�� GPIO��PA5 ����������� LD2 */
  MX_GPIO_Init();

  /* ��ʼ�� TIM2��1ms ���ڸ����жϣ�64MHz ����ʱ�ӣ� */
  MX_TIM2_Init();

  /* ���� TIM2 ������ʱ + �����жϣ��жϻص���ʼÿ 1ms ���� g_uwMsTick */
  HAL_TIM_Base_Start_IT(&htim2);

  /* ��¼��һ�� LED ��תʱ�̣�����ʱ��ȡһ�ο��գ� */
  uint32_t last_toggle_ms = g_uwMsTick;

  /* ��ѭ������ȫ����������ֵ�ж϶�ʱ���� */
  while (1)
  {
    /* ��ֵ�жϣ��� last_toggle_ms �������Ƿ��Ѿ����� 500ms��
       �޷��ż�����Ȼ�������ƣ�����Ҫ�����ж� now < last�� */
    if ((g_uwMsTick - last_toggle_ms) >= LED_TOGGLE_INTERVAL_MS)
    {
      HAL_GPIO_TogglePin(LED_GPIO_PORT, LED_GPIO_PIN);
      last_toggle_ms = g_uwMsTick;   /* �����´��жϵĻ�׼�� */
    }

    /* �˴��ɼ���ִ���������������� ------ ���ᱻ HAL_Delay ���� */
  }
}

/**
  * @brief  TIM2 �����жϻص�
  * @note   �� HAL_TIM_IRQHandler ���ж������Ļص���ÿ 1ms ִ��һ�Ρ�
  *         ISR ��ֻ��һ���£����������������ҵ���߼�ȫ��������ѭ����
  * @param  htim: �����ص��Ķ�ʱ�����
  * @retval ��
  */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM2)
  {
    g_uwMsTick++;   /* ��������� +1������һ�� */
  }
}

/**
  * @brief  GPIO ��ʼ������
  * @note   PA5������������������������ٷ�ת���������� LD2
  * @param  ��
  * @retval ��
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  /* ʹ�� GPIOA �˿�ʱ�� */
  __HAL_RCC_GPIOA_CLK_ENABLE();

  /* ���� PA5��������������� LD2 */
  GPIO_InitStruct.Pin   = LED_GPIO_PIN;
  GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;    /* ������� */
  GPIO_InitStruct.Pull  = GPIO_NOPULL;             /* �������� */
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;    /* ���ٷ�ת����ƹ��ã� */
  HAL_GPIO_Init(LED_GPIO_PORT, &GPIO_InitStruct);

  /* ��ʼϨ�� LD2���ϵ�/��λ˲����������� */
  HAL_GPIO_WritePin(LED_GPIO_PORT, LED_GPIO_PIN, GPIO_PIN_RESET);
}

/**
  * @brief  TIM2 ��ʼ����1ms ���ڸ����ж�
  * @note   ʱ����·��
  *         HSI 8MHz -> PLL -> SYSCLK 64MHz -> AHBCLK 64MHz -> APB1CLK 32MHz
  *         TIM2 ������ APB1���� APB1 Ԥ��Ƶ������ 1 ʱ����ʱ������ʱ��
  *         �Զ���Ƶ�� APBxCLK x 2 = 32MHz x 2 = 64MHz��
  *         Ԥ��Ƶ PSC = 64 - 1������Ƶ�� = 64MHz / 64 = 1 MHz = 1 us/��
  *         �Զ���װ ARR = 1000 - 1��������� = 1000 x 1us = 1 ms
  * @param  ��
  * @retval ��
  */
static void MX_TIM2_Init(void)
{
  htim2.Instance               = TIM2;
  htim2.Init.Prescaler         = 64 - 1;          /* ����ʱ�� 1MHz��1us/�Σ� */
  htim2.Init.CounterMode       = TIM_COUNTERMODE_UP;
  htim2.Init.Period            = 1000 - 1;        /* ������� 1ms��=1kHz �жϣ� */
  htim2.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
  htim2.Init.RepetitionCounter = 0;               /* F1 ͨ�ö�ʱ�������ֶ� */
  htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
  if (HAL_TIM_Base_Init(&htim2) != HAL_OK)
  {
    /* ��ʱ����ʼ��ʧ�ܣ���ѭ��ͣ������ */
    while (1);
  }
}

/**
  * @brief  TIM2 �ײ��ʼ����HAL ���������û���ʵ�֣�
  * @note   HAL_TIM_Base_Init �ڲ���ص���������
  *         - ʹ�� TIM2 ����ʱ�ӣ�APB1 ���ߣ�
  *         - ���ò�ʹ�� TIM2 �����жϣ�NVIC����ռ 1 / �� 0��
  * @param  htim_base: ��ʱ�����
  * @retval ��
  */
void HAL_TIM_Base_MspInit(TIM_HandleTypeDef *htim_base)
{
  if (htim_base->Instance == TIM2)
  {
    /* ʹ�� TIM2 ����ʱ�ӣ�APB1 ���ߣ� */
    __HAL_RCC_TIM2_CLK_ENABLE();

    /* ���� NVIC �ж����ȼ�����ռ 1��0 ��ߣ����� 0
       HAL_Init ���� NVIC_PRIORITYGROUP_4��4 λ��ռ��0 λ�ǣ� */
    HAL_NVIC_SetPriority(TIM2_IRQn, 1, 0);

    /* �� NVIC ��ʹ�� TIM2 �ж�ͨ�� */
    HAL_NVIC_EnableIRQ(TIM2_IRQn);
  }
}

/**
  * @brief  ϵͳʱ�����ú���
  *         ʱ����Դ = PLL (HSI/2)
  *         SYSCLK    = 64 MHz
  *         HCLK      = 64 MHz (AHB Ԥ��Ƶϵ�� = 1)
  *         PCLK1     = 32 MHz (APB1 Ԥ��Ƶϵ�� = 2��TIM2 �����ڴˣ���Ƶ�� 64MHz)
  *         PCLK2     = 64 MHz (APB2 Ԥ��Ƶϵ�� = 1)
  *         PLLMUL    = 16  (PLLCLK = (HSI/2) * 16 = 4 * 16 = 64 MHz)
  *         Flash �ȴ����� = 2
  * @param  ��
  * @retval ��
  */
void SystemClock_Config(void)
{
  RCC_ClkInitTypeDef clkinitstruct = {0};
  RCC_OscInitTypeDef oscinitstruct = {0};

  /* ���� PLL��PLLCLK = (HSI / 2) * PLLMUL = (8 / 2) * 16 = 64 MHz */
  oscinitstruct.OscillatorType      = RCC_OSCILLATORTYPE_HSI;
  oscinitstruct.HSEState            = RCC_HSE_OFF;
  oscinitstruct.LSEState            = RCC_LSE_OFF;
  oscinitstruct.HSIState            = RCC_HSI_ON;
  oscinitstruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  oscinitstruct.HSEPredivValue      = RCC_HSE_PREDIV_DIV1;
  oscinitstruct.PLL.PLLState        = RCC_PLL_ON;
  oscinitstruct.PLL.PLLSource       = RCC_PLLSOURCE_HSI_DIV2;
  oscinitstruct.PLL.PLLMUL          = RCC_PLL_MUL16;
  if (HAL_RCC_OscConfig(&oscinitstruct) != HAL_OK)
  {
    while (1);
  }

  /* ѡ�� PLL ��Ϊϵͳʱ�ӣ������� HCLK/PCLK1/PCLK2 Ԥ��Ƶϵ�� */
  clkinitstruct.ClockType      = (RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_HCLK |
                                  RCC_CLOCKTYPE_PCLK1  | RCC_CLOCKTYPE_PCLK2);
  clkinitstruct.SYSCLKSource   = RCC_SYSCLKSOURCE_PLLCLK;
  clkinitstruct.AHBCLKDivider  = RCC_SYSCLK_DIV1;
  clkinitstruct.APB2CLKDivider = RCC_HCLK_DIV1;
  clkinitstruct.APB1CLKDivider = RCC_HCLK_DIV2;   /* APB1 = 32MHz -> TIM2 ���� = 64MHz */
  if (HAL_RCC_ClockConfig(&clkinitstruct, FLASH_LATENCY_2) != HAL_OK)
  {
    while (1);
  }
}

#ifdef  USE_FULL_ASSERT
/**
  * @brief  �� assert_param �����ʧ��ʱ����¼�������ļ������к�
  * @param  file: Դ�ļ���ָ��
  * @param  line: Դ�����к�
  * @retval ��
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  while (1);
}
#endif

/************************ (C) COPYRIGHT STMicroelectronics *****END OF FILE****/
