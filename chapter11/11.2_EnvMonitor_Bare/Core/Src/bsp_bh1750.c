/**
  ******************************************************************************
  * @file    bsp_bh1750.c
  * @brief   BH1750 数字光照传感器驱动（I2C1，地址 0x23）
  ******************************************************************************
  * BH1750 与 OLED 共用 I2C1，两者地址不同（BH1750 0x23、OLED 0x3C），
  * 可以挂在同一条总线上。
  *
  * 常用命令：
  *   0x01  上电
  *   0x10  连续高精度测量（H-Resolution，1 lx，测量时间约 120 ms）
  * 读取结果：连续读 2 字节，高字节在前，单位 lux = 原始值 / 1.2
  ******************************************************************************
  */
#include "bsp_bh1750.h"
#include "i2c.h"

/* 7 位地址 0x23 左移 1 位，得到 HAL 使用的 8 位地址 */
#define BH1750_ADDR        (0x23 << 1)
#define BH1750_CMD_POWER   0x01
#define BH1750_CMD_CONT_H  0x10
#define BH1750_TIMEOUT     50

static uint8_t BH1750_WriteCmd(uint8_t cmd)
{
  return (HAL_I2C_Master_Transmit(&hi2c1, BH1750_ADDR, &cmd, 1, BH1750_TIMEOUT) == HAL_OK) ? 1 : 0;
}

uint8_t BH1750_Init(void)
{
  if (!BH1750_WriteCmd(BH1750_CMD_POWER))
  {
    return 0;
  }
  if (!BH1750_WriteCmd(BH1750_CMD_CONT_H))
  {
    return 0;
  }
  HAL_Delay(180);      /* 首次高精度测量需要约 120 ms 的积分时间 */
  return 1;
}

uint16_t BH1750_ReadLux(void)
{
  uint8_t  buf[2] = {0};
  uint32_t raw;

  if (HAL_I2C_Master_Receive(&hi2c1, BH1750_ADDR, buf, 2, BH1750_TIMEOUT) != HAL_OK)
  {
    return 0;
  }

  raw = ((uint32_t)buf[0] << 8) | buf[1];
  /* lux = raw / 1.2 = raw * 10 / 12，整数运算避免浮点 */
  return (uint16_t)((raw * 10U) / 12U);
}
