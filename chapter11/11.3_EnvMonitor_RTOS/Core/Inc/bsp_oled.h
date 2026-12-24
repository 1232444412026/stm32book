/**
  ******************************************************************************
  * @file    bsp_oled.h
  * @brief   SSD1306 / SH1106 OLED 驱动（128x64），硬件 I2C1
  ******************************************************************************
  */
#ifndef __BSP_OLED_H
#define __BSP_OLED_H

#include "main.h"

#define OLED_WIDTH       128
#define OLED_HEIGHT      64
#define OLED_PAGES       (OLED_HEIGHT / 8)   /* 8 页 */
#define OLED_CHAR_WIDTH  8                   /* 8x16 字体：每个字符 8 列 */
#define OLED_CHAR_PAGES  2                   /* 每个字符占 2 页 */

/* 初始化 OLED（内部先扫描 0x3C/0x3D，无应答返回 0） */
uint8_t OLED_Init(void);

/* 扫描 I2C 总线上的 OLED，返回 1 表示有应答（地址由 OLED_GetAddr 读取） */
uint8_t OLED_Scan(void);

/* 实际命中的 7 位从机地址 */
uint8_t OLED_GetAddr(void);

/* 累计 I2C 传输失败次数 */
uint32_t OLED_GetErrors(void);

/* 整屏点亮 / 清屏：前者用于硬件自检，能亮说明供电、升压、I2C 都正常 */
void OLED_TestAllOn(void);
void OLED_Clear(void);

/* 在指定位置显示一个 8x16 字符（x 为像素列，page 为起始页 0/2/4/6） */
void OLED_ShowChar(uint8_t x, uint8_t page, char ch);

/* 在指定位置显示字符串 */
void OLED_ShowString(uint8_t x, uint8_t page, const char *str);

/* 刷新整屏显示：温度、湿度、光照、模式与报警状态 */
void OLED_RefreshAll(int16_t temp_x10, uint16_t humi, uint16_t lux, uint8_t mode, uint8_t alarm);

#endif /* __BSP_OLED_H */
