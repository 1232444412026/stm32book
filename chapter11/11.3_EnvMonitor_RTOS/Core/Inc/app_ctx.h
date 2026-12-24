/**
  ******************************************************************************
  * @file    app_ctx.h
  * @brief   应用层全局上下文，集中存放跨模块共享的运行状态
  ******************************************************************************
  * 为什么要集中定义：采集、显示、WiFi、报警四个任务都要读写同一批数据，
  * 如果各自定义全局变量，很容易出现“显示用的是旧值、上传用的是新值”。
  * 统一放进 AppContext_t，谁写谁读一目了然，也方便整体清零与调试观察。
  ******************************************************************************
  */
#ifndef __APP_CTX_H
#define __APP_CTX_H

#include "main.h"

/* 运行模式：0 正常，1 暂停 WiFi 上传（屏幕照常显示 MODE:1），2 关闭 OLED */
#define APP_MODE_NORMAL     0
#define APP_MODE_NO_UPLOAD  1
#define APP_MODE_ALARM_OFF  2
#define APP_MODE_MAX        3

typedef struct
{
  int16_t  temp_x10;    /* 温度 ×10（保留一位小数），如 253 表示 25.3 ℃ */
  uint16_t humi;        /* 湿度，整数 %RH */
  uint16_t lux;         /* 光照，lx */
  uint8_t  mode;        /* 显示/运行模式，见 APP_MODE_xxx */
  uint8_t  alarm;       /* 1 = 温度或湿度超阈值 */
  uint8_t  dht_ok;      /* 上一次 DHT11 采集是否成功 */
  uint8_t  wifi_ok;     /* WiFi 是否已连接 */
} AppContext_t;

extern AppContext_t g_app;

#endif /* __APP_CTX_H */
