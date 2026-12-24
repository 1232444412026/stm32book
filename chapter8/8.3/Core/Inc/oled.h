/**
  ******************************************************************************
  * @file    oled.h
  * @brief   SSD1306 0.96 寸 OLED（128x64）驱动头文件，硬件 I2C1 通信
  ******************************************************************************
  * 硬件连接（NUCLEO-F103RB）：
  *   OLED SCL --- PB8   （I2C1_SCL，重映射，开漏输出）
  *   OLED SDA --- PB9   （I2C1_SDA，重映射，开漏输出）
  *   OLED VCC --- 3.3V 或 5V（本模块两种电压实测都正常；部分模块板载
  *                     662K 稳压芯片，接 3.3V 时芯片只有约 2.3V，会出现
  *                     I2C 能应答但屏幕不亮，这类模块必须接 5V）
  *   OLED GND --- GND
  *   注意：开漏输出必须有上拉电阻才能拉出高电平。本模块自带板载上拉，
  *        可直接使用硬件 I2C；若换用无上拉的模块，需在 PB8、PB9 与
  *        3.3V 之间各接一个 4.7 kΩ 电阻。
  ******************************************************************************
  */

#ifndef __OLED_H
#define __OLED_H

#include "main.h"

/* SSD1306 的 I2C 从机地址：7 位地址 0x3C，左移一位后得到 HAL 库使用的 8 位地址 0x78 */
#define OLED_I2C_ADDR      0x78
/* 部分模块（含不少双色屏）的 7 位地址是 0x3D，对应 8 位地址 0x7A。
   OLED_Probe() 会依次尝试这两个地址。 */
#define OLED_I2C_ADDR_ALT  0x7A

/* 实际使用的从机地址和通信错误计数，定义在 oled.c 中 */
extern uint8_t  OLED_Addr;
extern uint16_t OLED_ErrCount;

/* 屏幕分辨率 */
#define OLED_WIDTH         128
#define OLED_HEIGHT        64
/* 一页 8 行像素，共 8 页 */
#define OLED_PAGES         (OLED_HEIGHT / 8)
/* 8x16 字体一个字符占 8 列像素、2 页 */
#define OLED_CHAR_WIDTH    8
#define OLED_CHAR_PAGES    2
/* 每行最多显示 16 个字符（128 / 8） */
#define OLED_COLS          (OLED_WIDTH / OLED_CHAR_WIDTH)

/* 列偏移：SH1106 的显存是 132 列，可见区从第 2 列开始（填 2）；
   SSD1306 是 128 列，填 0。 */
/* 控制器型号选择：
   0 = SSD1306（大多数 0.96 寸，包括黄蓝双色屏）
   1 = SH1106（大多数 1.3 寸）
   两者初始化命令不同，尤其 0xAD 0x8B 在 SSD1306 上是“内部参考电流”设置，
   误发会让屏幕只剩很暗的影像。 */
#define OLED_CTRL_SSD1306   0
#define OLED_CTRL_SH1106    1
#define OLED_CTRL_SEL       OLED_CTRL_SSD1306

#if (OLED_CTRL_SEL == OLED_CTRL_SH1106)
#define OLED_X_OFFSET      2
#else
#define OLED_X_OFFSET      0
#endif

void OLED_Init(void);
void OLED_Clear(void);
/* 整屏填充：0x00 = 全灭，0xFF = 全亮。用于判断“面板升压是否正常” */
void OLED_Fill(uint8_t dat);
void OLED_ClearLine(uint8_t page);
void OLED_ShowChar(uint8_t x, uint8_t page, char ch);
void OLED_ShowString(uint8_t x, uint8_t page, const char *str);

/* 探测 OLED 的 I2C 地址：依次试 0x78、0x7A，找到后写入 OLED_Addr。
   返回找到的 8 位地址；返回 0 表示总线上没有应答的 OLED。 */
uint8_t OLED_Probe(void);

/* 诊断用：轮流尝试 SSD1306/SSD1309、SH1106、SSD1327 三种初始化，
   每种整屏点亮 4 秒。不会返回（内部死循环）。 */
void OLED_TestAll(void);

#endif /* __OLED_H */
