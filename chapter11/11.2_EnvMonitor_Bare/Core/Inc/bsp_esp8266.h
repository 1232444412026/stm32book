/**
  ******************************************************************************
  * @file    bsp_esp8266.h
  * @brief   ESP8266 WiFi 模块驱动（AT 指令）
  ******************************************************************************
  */
#ifndef __BSP_ESP8266_H
#define __BSP_ESP8266_H

#include "main.h"

/* ====== 使用前请改成自己的热点信息（仅 ASCII） ====== */
#define ESP8266_SSID      "Pura 80"
#define ESP8266_PASS      "987987987"

/* 上位服务器地址（演示用，请改成自己的上位机） */
#define ESP8266_SERVER_IP   "192.168.43.7"
#define ESP8266_SERVER_PORT 9000

/* 发送 AT 指令并等待期望应答
   返回：1 = 收到期望字符串，0 = 超时/失败 */
uint8_t ESP8266_SendCmd(const char *cmd, const char *expect, uint32_t timeout_ms);

/* 复位模块并进入 Station 模式 */
uint8_t ESP8266_Init(void);

/* 连接 WiFi 热点 */
uint8_t ESP8266_Connect(const char *ssid, const char *pass);

/* 上报一组环境数据（AT 指令占位实现，实际可换成 MQTT/HTTP） */
uint8_t ESP8266_Publish(int16_t temp_x10, uint16_t humi, uint16_t lux,
                        uint8_t alarm);

#endif /* __BSP_ESP8266_H */
