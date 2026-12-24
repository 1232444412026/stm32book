/**
  ******************************************************************************
  * @file    app_main.c
  * @brief   应用层：业务逻辑、状态机与非阻塞调度（裸机方案）
  ******************************************************************************
  * 调度方式：主循环里比较 HAL_GetTick() 的时间戳，到点执行一次，
  * 全程不使用 HAL_Delay 阻塞主循环，因此采集、显示、上传、报警
  * 四个任务互不阻塞（DHT11 采集期间短暂关中断除外）。
  *
  * 任务节拍：
  *   1 s   采集 DHT11 + BH1750，计算报警
  *   500 ms 刷新 OLED
  *   10 s  通过 ESP8266 上传一次
  *   200 ms 报警时 LD2 闪烁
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
#include <stdio.h>

/* 报警阈值：温度 > 30.0 ℃ 或 湿度 > 70 %RH */
#define ALARM_TEMP_X10   300
#define ALARM_HUMI       70

/* 全局上下文 */
AppContext_t g_app;

/* 各任务的“上次执行时刻” */
static uint32_t s_last_sensor = 0;
static uint32_t s_last_oled   = 0;
static uint32_t s_last_wifi   = 0;
static uint32_t s_last_led    = 0;

/* 时间到判定：无符号相减可以正确处理 HAL_GetTick 的回绕 */
static uint8_t IsDue(uint32_t *last, uint32_t period_ms)
{
  uint32_t now = HAL_GetTick();

  if ((now - *last) >= period_ms)
  {
    *last = now;
    return 1;
  }
  return 0;
}

void App_Init(void)
{
  /* 1. 启动 TIM2 的 1 MHz 计数，供 DHT11 微秒延时使用 */
  if (HAL_TIM_Base_Start(&htim2) != HAL_OK)
  {
    Error_Handler();
  }

  /* 2. 全局状态清零 */
  g_app.temp_x10 = 0;
  g_app.humi     = 0;
  g_app.lux      = 0;
  g_app.mode     = APP_MODE_NORMAL;
  g_app.alarm    = 0;
  g_app.dht_ok   = 0;
  g_app.wifi_ok  = 0;

  /* 3. 板级驱动初始化 */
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

  /* 先把主界面画出来，再做耗时的 WiFi 初始化。
     ESP8266_Init() 在没有模块或连不上热点时会各等 1 秒，
     若这期间屏幕全黑，很容易被误判成"没启动"而去按复位键。 */
  OLED_Clear();
  OLED_ShowString(0, 0, "ENV MONITOR");
  OLED_ShowString(0, 2, "WiFi: ..");

  (void)BH1750_Init();

  /* 4. 启动 USART1 的 DMA + IDLE 接收 */
  BSP_UART_ESP_StartRx();

  /* 5. 初始化并连接 WiFi（没有模块时会超时返回，不影响后续运行） */
  printf("\r\n[APP] NUCLEO Env Monitor (bare-metal) start\r\n");
  if (ESP8266_Init())
  {
    g_app.wifi_ok = ESP8266_Connect(ESP8266_SSID, ESP8266_PASS);
  }
  printf("[APP] WiFi: %s\r\n", g_app.wifi_ok ? "connected" : "not connected");

  OLED_Clear();
  OLED_ShowString(0, 0, "ENV MONITOR");
  OLED_ShowString(0, 2, "WiFi:");
  OLED_ShowString(48, 2, g_app.wifi_ok ? "OK" : "--");
}

void App_Loop(void)
{
  /* ---------- 按键：切换显示模式 ---------- */
  if (KEY_GetEvent())
  {
    g_app.mode = (uint8_t)((g_app.mode + 1U) % APP_MODE_MAX);
    printf("[APP] mode -> %u\r\n", (unsigned int)g_app.mode);

    /* 三种模式屏幕都照常显示，只是右下角的 MODE 数字跟着变 */
    OLED_RefreshAll(g_app.temp_x10, g_app.humi,
                    g_app.lux, g_app.mode, g_app.alarm);
  }

  /* ---------- 任务 1：1 s 采集一次 ---------- */
  if (IsDue(&s_last_sensor, 1000))
  {
    float temp = 0.0f;
    float humi = 0.0f;

    g_app.dht_ok = DHT11_Read(&temp, &humi);
    if (!g_app.dht_ok)
    {
      /* 打印失败阶段与原始字节，便于区分是接线问题还是时序问题 */
      printf("[DHT] fail stage=%u raw=%02X %02X %02X %02X %02X\r\n",
             (unsigned int)DHT11_LastStage,
             DHT11_LastRaw[0], DHT11_LastRaw[1], DHT11_LastRaw[2],
             DHT11_LastRaw[3], DHT11_LastRaw[4]);
    }
    if (g_app.dht_ok)
    {
      g_app.temp_x10 = (int16_t)(temp * 10.0f);
      g_app.humi     = (uint16_t)humi;
    }
    g_app.lux = BH1750_ReadLux();

    g_app.alarm = ((g_app.temp_x10 > ALARM_TEMP_X10) || (g_app.humi > ALARM_HUMI)) ? 1U : 0U;

    printf("[DATA] T=%d.%dC H=%u%% Lux=%u Alarm=%u\r\n",
           (int)(g_app.temp_x10 / 10), (int)(g_app.temp_x10 % 10),
           (unsigned int)g_app.humi, (unsigned int)g_app.lux,
           (unsigned int)g_app.alarm);
  }

  /* ---------- 任务 2：500 ms 刷新 OLED ---------- */
  if (IsDue(&s_last_oled, 500))
  {
    OLED_RefreshAll(g_app.temp_x10, g_app.humi, g_app.lux, g_app.mode, g_app.alarm);
  }

  /* ---------- 任务 3：10 s 上传一次 ---------- */
  if (IsDue(&s_last_wifi, 10000))
  {
    if ((g_app.mode != APP_MODE_NO_UPLOAD) && g_app.wifi_ok)
    {
      g_app.wifi_ok = ESP8266_Publish(g_app.temp_x10, g_app.humi, g_app.lux,
                                 g_app.alarm);
    }
  }

  /* ---------- 任务 4：200 ms 报警闪烁 ---------- */
  if (g_app.alarm && (g_app.mode != APP_MODE_ALARM_OFF))
  {
    if (IsDue(&s_last_led, 200))
    {
      LED_Toggle();
    }
  }
  else
  {
    LED_Off();
  }
}
