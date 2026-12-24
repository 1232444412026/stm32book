/**
  ******************************************************************************
  * @file    oled_test.c
  * @brief   OLED / I2C1 单项测试
  ******************************************************************************
  * 测试逻辑：
  *   1) 全总线扫描，把每个有应答的 7 位地址打印出来；
  *   2) 找到 0x3C / 0x3D 就初始化 OLED，整屏点亮 2 秒，再显示一行文字；
  *   3) 结果同时从 LD2 体现：常亮 = 成功，200ms 闪烁 = 失败。
  *
  * 判断依据：
  *   串口有 "found 0x3C" 且屏幕全亮  → 硬件与驱动都正常
  *   串口有 "found 0x3C" 但屏幕不亮  → 初始化命令/控制器型号问题（改 OLED_USE_SH1106）
  *   串口一个地址都没有              → 接线、上拉电阻或供电问题
  ******************************************************************************
  */
#include "oled_test.h"
#include "bsp_oled.h"
#include "i2c.h"
#include <stdio.h>

void I2C_ScanBus(void)
{
  uint8_t addr;
  uint8_t found = 0;

  printf("[I2C] scan 0x08~0x77 on PB8(SCL)/PB9(SDA) ...\r\n");

  for (addr = 0x08; addr < 0x78; addr++)
  {
    if (HAL_I2C_IsDeviceReady(&hi2c1, (uint16_t)(addr << 1), 2U, 10U) == HAL_OK)
    {
      printf("      device found: 0x%02X\r\n", (unsigned int)addr);
      found++;
    }
  }

  if (found == 0U)
  {
    printf("[I2C] no device!\r\n");
    printf("      1. SCL->PB8, SDA->PB9 是否接对、是否接反\r\n");
    printf("      2. PB8/PB9 是否有 4.7k 上拉到 3.3V（NUCLEO 板载没有上拉）\r\n");
    printf("      3. 模块 VCC/GND 是否供电（带 662K 稳压的必须 5V）\r\n");
  }
}

uint8_t OLED_SelfTest(void)
{
  printf("\r\n===== OLED Self Test =====\r\n");

  I2C_ScanBus();

  if (OLED_Init() == 0U)
  {
    printf("[OLED] init FAILED (no ACK on 0x3C/0x3D)\r\n");
    return 0U;
  }

  printf("[OLED] init OK, addr=0x%02X, i2c errors=%u\r\n",
         (unsigned int)OLED_GetAddr(), (unsigned int)OLED_GetErrors());

  /* 整屏点亮 2 秒：这一步能亮，说明升压与显存写入都正常 */
  printf("[OLED] full screen ON for 2s ...\r\n");
  OLED_TestAllOn();
  HAL_Delay(2000U);

  OLED_Clear();
  HAL_Delay(100U);

  OLED_ShowString(0, 0, "OLED  OK");
  OLED_ShowString(0, 2, "PB8=SCL PB9=SDA");
  OLED_ShowString(0, 4, "I2C1 100kHz");
  OLED_ShowString(0, 6, "SSD1306 128x64");

  printf("[OLED] text shown. done.\r\n");
  return 1U;
}
