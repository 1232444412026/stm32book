/**
  ******************************************************************************
  * @file    pcf8563.h
  * @brief   PCF8563 实时时钟芯片驱动头文件
  ******************************************************************************
  * 接线（NUCLEO-F103RB）：
  *   SCL --- PB6   （I2C1_SCL，默认引脚）
  *   SDA --- PB7   （I2C1_SDA，默认引脚）
  *   VCC --- 3.3V
  *   GND --- GND
  *
  * 说明：
  *   1. 7 位地址 0x51，HAL 库使用 8 位地址时左移一位得到 0xA2 / 0xA3
  *   2. 时间寄存器从 0x02 起连续 7 个，全部是 BCD 码
  *   3. 秒寄存器 bit7 (VL) = 1 表示时钟曾停振，时间不可信
  ******************************************************************************
  */
#ifndef __PCF8563_H__
#define __PCF8563_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

/* 7 位地址 0x51，左移一位得到 HAL 库使用的 8 位地址 */
#define PCF8563_ADDR          0xA2u   /* 写地址，读地址 = 0xA3 */

/* 寄存器地址 */
#define PCF8563_REG_CONTROL1  0x00u   /* 控制寄存器 1，bit5=STOP */
#define PCF8563_REG_SECONDS   0x02u   /* 秒，BCD，bit7=VL */
#define PCF8563_REG_MINUTES   0x03u   /* 分 */
#define PCF8563_REG_HOURS     0x04u   /* 时 */
#define PCF8563_REG_DAYS      0x05u   /* 日 */
#define PCF8563_REG_WEEKDAY   0x06u   /* 星期 */
#define PCF8563_REG_CENT_MON  0x07u   /* 月（bit7=C 世纪位） */
#define PCF8563_REG_YEARS     0x08u   /* 年，BCD 00~99 */

/* 星期常量（按惯例 0=周日，1=周一，...，6=周六） */
#define PCF8563_WEEKDAY_SUN     0u
#define PCF8563_WEEKDAY_MON     1u
#define PCF8563_WEEKDAY_TUE     2u
#define PCF8563_WEEKDAY_WED     3u
#define PCF8563_WEEKDAY_THU     4u
#define PCF8563_WEEKDAY_FRI     5u
#define PCF8563_WEEKDAY_SAT     6u

/* 时间结构体：所有数值都是十进制，不是 BCD */
typedef struct {
  uint8_t year;       /* 00~99，实际年份 = 2000 + year */
  uint8_t month;      /* 01~12 */
  uint8_t day;        /* 01~31 */
  uint8_t weekday;    /* 0~6，见上面的常量 */
  uint8_t hour;       /* 00~23 */
  uint8_t minute;     /* 00~59 */
  uint8_t second;     /* 00~59 */
  uint8_t valid;      /* 1=时间有效（VL=0），0=无效 */
} PCF8563_Time_t;

/* 初始化与自检 */
HAL_StatusTypeDef PCF8563_Init(void);
HAL_StatusTypeDef PCF8563_ReadID(uint8_t reg, uint8_t *val);

/* 时间读写 */
HAL_StatusTypeDef PCF8563_ReadTime(PCF8563_Time_t *t);
HAL_StatusTypeDef PCF8563_WriteTime(const PCF8563_Time_t *t);

/* 底层寄存器读写 */
HAL_StatusTypeDef PCF8563_WriteReg(uint8_t reg, uint8_t val);
HAL_StatusTypeDef PCF8563_ReadReg(uint8_t reg, uint8_t *val);

#ifdef __cplusplus
}
#endif

#endif /* __PCF8563_H__ */
