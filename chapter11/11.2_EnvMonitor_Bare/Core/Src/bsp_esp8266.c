/**
  ******************************************************************************
  * @file    bsp_esp8266.c
  * @brief   ESP8266 WiFi 模块驱动（AT 指令，USART1）
  ******************************************************************************
  * 说明：
  *   1) 模块与 MCU 交叉接线：PA9(TX) -> ESP8266 RX，PA10(RX) <- ESP8266 TX；
  *   2) 模块峰值电流可达 300 mA，建议外接 3.3V 电源并与开发板共地；
  *   3) 首次使用请把下面的 SSID / 密码改成自己的热点信息。没有模块时，
  *      各条指令会超时返回 0，主程序仍可正常运行（只是不做上传）。
  ******************************************************************************
  */
#include "bsp_esp8266.h"
#include "bsp_uart.h"
#include "usart.h"
#include <string.h>
#include <stdio.h>

/* 单条指令应答的最大缓存长度 */
#define ESP_RESP_MAX      192

static char s_resp[ESP_RESP_MAX];

/* 轮询 USART1 收到的帧，直到出现期望字符串或超时 */
static uint8_t ESP8266_WaitFor(const char *expect, uint32_t timeout_ms)
{
  uint32_t start = HAL_GetTick();
  char     frame[ESP_RESP_MAX];

  while ((HAL_GetTick() - start) < timeout_ms)
  {
    if (BSP_UART_ESP_TakeFrame(frame, sizeof(frame)) > 0)
    {
      strncat(s_resp, frame, ESP_RESP_MAX - strlen(s_resp) - 1U);

      if (strstr(s_resp, expect) != NULL)
      {
        return 1;
      }
      if (strstr(s_resp, "ERROR") != NULL || strstr(s_resp, "FAIL") != NULL)
      {
        return 0;
      }
    }
  }
  return 0;
}

uint8_t ESP8266_SendCmd(const char *cmd, const char *expect, uint32_t timeout_ms)
{
  s_resp[0] = '\0';

  HAL_UART_Transmit(&huart1, (uint8_t *)cmd, (uint16_t)strlen(cmd), 100);
  HAL_UART_Transmit(&huart1, (uint8_t *)"\r\n", 2, 100);

  if (!ESP8266_WaitFor(expect, timeout_ms))
  {
    return 0;
  }
  return 1;
}

uint8_t ESP8266_Init(void)
{
  char frame[ESP_RESP_MAX];

  (void)BSP_UART_ESP_TakeFrame(frame, sizeof(frame));   /* 清掉上电残留数据 */

  if (!ESP8266_SendCmd("AT", "OK", 500))
  {
    return 0;
  }
  /* 不再发 AT+RST：模块复位后会先用 74880 波特输出一段启动信息，
     在 115200 下表现为大量帧错与噪声错，并可能触发溢出，
     导致 DMA 接收被 HAL 中止。模块上电即可用，省掉软复位更稳。 */

  /* 已经是 Station 模式时，AT 固件回的是 "no change" 而不是 "OK"，
     这种情况同样算成功。 */
  if (!ESP8266_SendCmd("AT+CWMODE=1", "OK", 500))
  {
    if (strstr(s_resp, "no change") == NULL)
    {
      return 0;
    }
  }
  return 1;
}

uint8_t ESP8266_Connect(const char *ssid, const char *pass)
{
  char cmd[96];

  /* 必须用 snprintf 拼接：“字符串 + 字符串”在 C 里是指针相加 */
  (void)snprintf(cmd, sizeof(cmd), "AT+CWJAP=\"%s\",\"%s\"", ssid, pass);
  return ESP8266_SendCmd(cmd, "OK", 15000);
}

uint8_t ESP8266_Publish(int16_t temp_x10, uint16_t humi, uint16_t lux,
                        uint8_t alarm)
{
  static uint8_t s_tcp_ok = 0;
  char    payload[96];
  char    cmd[96];
  int16_t t_abs = (temp_x10 < 0) ? (int16_t)(-temp_x10) : temp_x10;
  int     len;

  (void)snprintf(payload, sizeof(payload),
                 "{\"t\":%s%d.%d,\"h\":%u,\"lux\":%u,\"alarm\":%u}",
                 (temp_x10 < 0) ? "-" : "",
                 (int)(t_abs / 10), (int)(t_abs % 10),
                 (unsigned int)humi, (unsigned int)lux, (unsigned int)alarm);
  len = (int)strlen(payload);

  /* 建立 TCP 连接后发送数据；真实部署时换成 MQTT 或 HTTP 请求 */
  /* 已经建过 TCP 连接就不再重连；每次上传前先确认链路 */
  if (!s_tcp_ok)
  {
    (void)snprintf(cmd, sizeof(cmd), "AT+CIPSTART=\"TCP\",\"%s\",%d",
                   ESP8266_SERVER_IP, ESP8266_SERVER_PORT);
    s_tcp_ok = ESP8266_SendCmd(cmd, "OK", 5000);
    if (!s_tcp_ok)
    {
      return 0;
    }
  }

  (void)snprintf(cmd, sizeof(cmd), "AT+CIPSEND=%d", len);
  if (!ESP8266_SendCmd(cmd, ">", 2000))
  {
    s_tcp_ok = 0;              /* 发送提示符没来，链路多半已断，下次重建 */
    return 0;
  }

  s_resp[0] = '\0';
  HAL_UART_Transmit(&huart1, (uint8_t *)payload, (uint16_t)len, 200);
  {
    uint8_t ok = ESP8266_WaitFor("SEND OK", 3000);

    if (!ok)
    {
      s_tcp_ok = 0;            /* 发送失败，下次重新建链 */
    }
    return ok;
  }
}
