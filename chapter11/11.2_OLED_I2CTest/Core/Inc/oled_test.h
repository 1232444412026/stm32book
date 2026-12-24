#ifndef __OLED_TEST_H
#define __OLED_TEST_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

/* 扫描 I2C1 总线（0x08~0x77），把有应答的地址打印到调试串口 */
void I2C_ScanBus(void);

/* OLED 全流程自检：扫描 → 初始化 → 整屏点亮 → 显示文字
   返回 1 表示全屏点亮成功，0 表示总线无应答 */
uint8_t OLED_SelfTest(void);

#ifdef __cplusplus
}
#endif

#endif
