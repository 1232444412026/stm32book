/**
  ******************************************************************************
  * @file    app_main.c
  * @brief   应用层：FreeRTOS 多任务实现（CMSIS-RTOS v2 接口）
  ******************************************************************************
  * 任务划分：
  *   Task_Sensor  1 s 采集 DHT11 + BH1750，结果送入队列
  *   Task_Display 收到数据后刷新 OLED（I2C1 与 BH1750 共用，需加互斥锁）
  *   Task_WiFi    10 s 上传一次（AT 指令阻塞，不影响其他任务）
  *   Task_Alarm   200 ms 检查报警并闪烁 LD2
  *   Task_Handler 等待按键二值信号量，切换显示模式
  *
  * 任务间通信：
  *   队列      采集任务 → 显示任务
  *   二值信号量 B1 按键 EXTI → 处理任务
  *   互斥锁    OLED 与 BH1750 共享 I2C1
  ******************************************************************************
  */
#include "app_main.h"
#include "app_ctx.h"
#include "bsp_dht11.h"
#include "bsp_bh1750.h"
#include "bsp_oled.h"
#include "bsp_esp8266.h"
#include "bsp_led.h"
#include "bsp_key.h"
#include "bsp_uart.h"
#include "tim.h"
#include "cmsis_os2.h"
#include <stdio.h>

/* 报警阈值 */
#define ALARM_TEMP_X10   300
#define ALARM_HUMI       70

/* 队列中传递的采集结果 */
typedef struct
{
  int16_t  temp_x10;
  uint16_t humi;
  uint16_t lux;
  uint8_t  alarm;
} SensorData_t;

/* 全局上下文 */
AppContext_t g_app;

/* 内核对象句柄 */
static osThreadId_t      s_tid_sensor;
static osThreadId_t      s_tid_display;
static osThreadId_t      s_tid_wifi;
static osThreadId_t      s_tid_alarm;
static osThreadId_t      s_tid_handler;
static osMessageQueueId_t s_queue_sensor;
static osSemaphoreId_t   s_sem_key;
static osMutexId_t       s_mtx_i2c;

/* ---------------- 任务函数 ---------------- */

/* 采集任务：1 s 一次 */
static void Task_Sensor(void *argument)
{
  SensorData_t data;

  (void)argument;

  for (;;)
  {
    float temp = 0.0f;
    float humi = 0.0f;

    g_app.dht_ok = DHT11_Read(&temp, &humi);   /* 内部短暂关中断，不占用 I2C */

    data.temp_x10 = g_app.dht_ok ? (int16_t)(temp * 10.0f) : g_app.temp_x10;
    data.humi     = g_app.dht_ok ? (uint16_t)humi : g_app.humi;

    /* BH1750 与 OLED 共用 I2C1，读之前加锁 */
    if (osMutexAcquire(s_mtx_i2c, osWaitForever) == osOK)
    {
      data.lux = BH1750_ReadLux();
      (void)osMutexRelease(s_mtx_i2c);
    }
    else
    {
      data.lux = g_app.lux;
    }

    data.alarm = ((data.temp_x10 > ALARM_TEMP_X10) || (data.humi > ALARM_HUMI)) ? 1U : 0U;

    g_app.temp_x10 = data.temp_x10;
    g_app.humi     = data.humi;
    g_app.lux      = data.lux;
    g_app.alarm    = data.alarm;

    printf("[SENSOR] T=%d.%dC H=%u%% Lux=%u Alarm=%u\r\n",
           (int)(data.temp_x10 / 10), (int)(data.temp_x10 % 10),
           (unsigned int)data.humi, (unsigned int)data.lux,
           (unsigned int)data.alarm);

    (void)osMessageQueuePut(s_queue_sensor, &data, 0U, 0U);
    osDelay(1000);
  }
}

/* 显示任务：等队列数据，500 ms 超时也刷新一次 */
static void Task_Display(void *argument)
{
  SensorData_t data;

  (void)argument;

  for (;;)
  {
    if (osMessageQueueGet(s_queue_sensor, &data, NULL, 500U) != osOK)
    {
      /* 超时：用上下文里的最新值 */
      data.temp_x10 = g_app.temp_x10;
      data.humi     = g_app.humi;
      data.lux      = g_app.lux;
      data.alarm    = g_app.alarm;
    }

    /* 三种模式屏幕都照常显示，只是右下角的 MODE 数字跟着变 */
    if (osMutexAcquire(s_mtx_i2c, osWaitForever) == osOK)
    {
      OLED_RefreshAll(data.temp_x10, data.humi, data.lux, g_app.mode, data.alarm);
      (void)osMutexRelease(s_mtx_i2c);
    }
  }
}

/* WiFi 任务：10 s 上传一次 */
static void Task_WiFi(void *argument)
{
  (void)argument;

  for (;;)
  {
    if ((g_app.mode != APP_MODE_NO_UPLOAD) && g_app.wifi_ok)
    {
      g_app.wifi_ok = ESP8266_Publish(g_app.temp_x10, g_app.humi, g_app.lux,
                                 g_app.alarm);
    }
    osDelay(10000);
  }
}

/* 报警任务：200 ms 检查一次 */
static void Task_Alarm(void *argument)
{
  (void)argument;

  for (;;)
  {
    if (g_app.alarm && (g_app.mode != APP_MODE_ALARM_OFF))
    {
      LED_Toggle();
    }
    else
    {
      LED_Off();
    }
    osDelay(200);
  }
}

/* 按键处理任务：等待二值信号量 */
static void Task_Handler(void *argument)
{
  (void)argument;

  for (;;)
  {
    /* 信号量只负责把任务尽快唤醒；按键事件统一由 KEY_GetEvent() 消费。
       KEY_GetEvent() 在读到引脚为高（已松开）时才会把 s_key_armed 置 1，
       若这里只等信号量、不调用它，第一次按下之后按键会被永久锁死，
       表现为“再按没反应、模式退不出来”。20 ms 的超时同时充当轮询周期。 */
    (void)osSemaphoreAcquire(s_sem_key, 20U);

    if (!KEY_GetEvent())
    {
      continue;
    }

    {
      g_app.mode = (uint8_t)((g_app.mode + 1U) % APP_MODE_MAX);
      printf("[KEY] mode -> %u\r\n", (unsigned int)g_app.mode);

      /* 模式变化后立刻重画一帧，右下角的 MODE 数字立即跟上 */
      if (osMutexAcquire(s_mtx_i2c, osWaitForever) == osOK)
      {
        OLED_RefreshAll(g_app.temp_x10, g_app.humi, g_app.lux,
                        g_app.mode, g_app.alarm);
        (void)osMutexRelease(s_mtx_i2c);
      }
    }
  }
}

/* 按键中断钩子：在 EXTI 中断里释放信号量（必须用 FromISR 版本） */
void KEY_PressHook(void)
{
  (void)osSemaphoreRelease(s_sem_key);
}

/* ---------------- 应用层初始化 ---------------- */

void App_Init(void)
{
  osThreadAttr_t attr;

  /* 1. 全局状态清零 */
  g_app.temp_x10 = 0;
  g_app.humi     = 0;
  g_app.lux      = 0;
  g_app.mode     = APP_MODE_NORMAL;
  g_app.alarm    = 0;
  g_app.dht_ok   = 0;
  g_app.wifi_ok  = 0;

  /* 2. 启动 TIM2（DHT11 微秒延时） */
  if (HAL_TIM_Base_Start(&htim2) != HAL_OK)
  {
    Error_Handler();
  }

  /* 3. 板级驱动初始化（此时调度器还没启动，HAL_Delay 可用） */
  LED_Init();
  KEY_Init();
  /* OLED 自检：先整屏点亮 300 ms 再清屏，屏幕能全亮说明供电/升压/I2C 都正常。
     不亮时串口（板载 VCP）会打印命中地址与排查提示，先区分硬件与显示逻辑。 */
  if (OLED_Init() != 0U)
  {
    printf("[OLED] found at 0x%02X, errors=%u\r\n",
           (unsigned int)OLED_GetAddr(), (unsigned int)OLED_GetErrors());
    OLED_TestAllOn();
    HAL_Delay(300);
    OLED_Clear();
  }
  else
  {
    printf("[OLED] no ACK on 0x3C / 0x3D\r\n");
    printf("  1. 供电：带 662K 稳压的 4 针模块必须接 5V，3.3V 模块接 3.3V\r\n");
    printf("  2. 上拉：PB6/PB7 各接 4.7k 到 3.3V（NUCLEO 板载没有上拉）\r\n");
    printf("  3. 接线：SCL->PB6，SDA->PB7，不要接反\r\n");
    printf("  4. 控制器：1.3 寸多为 SH1106，把 bsp_oled.c 的 OLED_USE_SH1106 改为 1\r\n");
  }

  (void)BH1750_Init();
  BSP_UART_ESP_StartRx();

  printf("\r\n[APP] NUCLEO Env Monitor (FreeRTOS) start\r\n");

  /* 先把主界面画出来，再做耗时的 WiFi 初始化：
     连接热点最长要等 15 s，这段时间屏幕全黑会被误判成没启动 */
  OLED_Clear();
  OLED_ShowString(0, 0, "ENV MONITOR");
  OLED_ShowString(0, 2, "WiFi: ..");

  /* 4. 创建内核对象 */
  s_queue_sensor = osMessageQueueNew(4U, sizeof(SensorData_t), NULL);
  s_sem_key      = osSemaphoreNew(1U, 0U, NULL);
  s_mtx_i2c      = osMutexNew(NULL);

  if ((s_queue_sensor == NULL) || (s_sem_key == NULL) || (s_mtx_i2c == NULL))
  {
    Error_Handler();
  }

  /* 5. 创建任务
     注意：osThreadAttr_t 的 stack_size 单位是字节，不是字。
     栈太小会让 printf / snprintf 内部溢出，这里按实测留足余量。 */
  attr = (osThreadAttr_t){0};
  attr.name = "Sensor";  attr.stack_size = 768; attr.priority = osPriorityNormal;
  s_tid_sensor = osThreadNew(Task_Sensor, NULL, &attr);

  attr = (osThreadAttr_t){0};
  attr.name = "Display"; attr.stack_size = 768; attr.priority = osPriorityNormal;
  s_tid_display = osThreadNew(Task_Display, NULL, &attr);

  attr = (osThreadAttr_t){0};
  attr.name = "WiFi";    attr.stack_size = 768; attr.priority = osPriorityBelowNormal;
  s_tid_wifi = osThreadNew(Task_WiFi, NULL, &attr);

  attr = (osThreadAttr_t){0};
  attr.name = "Alarm";   attr.stack_size = 256; attr.priority = osPriorityAboveNormal;
  s_tid_alarm = osThreadNew(Task_Alarm, NULL, &attr);

  attr = (osThreadAttr_t){0};
  attr.name = "Handler"; attr.stack_size = 384; attr.priority = osPriorityHigh;
  s_tid_handler = osThreadNew(Task_Handler, NULL, &attr);

  if ((s_tid_sensor == NULL) || (s_tid_display == NULL) || (s_tid_wifi == NULL) ||
      (s_tid_alarm == NULL) || (s_tid_handler == NULL))
  {
    Error_Handler();
  }

  /* 6. WiFi 连接放在调度器启动前完成，避免占用任务时间片 */
  if (ESP8266_Init())
  {
    g_app.wifi_ok = ESP8266_Connect(ESP8266_SSID, ESP8266_PASS);
  }
  printf("[APP] WiFi: %s\r\n", g_app.wifi_ok ? "connected" : "not connected");
}

/* RTOS 版不执行主循环函数，保留空实现以兼容头文件声明 */
void App_Loop(void)
{
}
