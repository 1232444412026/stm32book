/**
  ******************************************************************************
  * @file    bsp_dht11.h
  * @brief   DHT11 单总线温湿度驱动
  ******************************************************************************
  */
#ifndef __BSP_DHT11_H
#define __BSP_DHT11_H

#include "main.h"

/* 最近一次读取失败的阶段（0 = 成功）与最后一次读到的原始 5 字节 */
extern uint8_t DHT11_LastStage;
extern uint8_t DHT11_LastRaw[5];

/* 读取一次温湿度
   返回值：1 = 成功，0 = 校验失败或超时
   温度单位 ℃，湿度单位 %RH（DHT11 只有整数分辨率，小数部分为 0） */
uint8_t DHT11_Read(float *temp, float *humi);

#endif /* __BSP_DHT11_H */
