/**
  ******************************************************************************
  * @file    pcf8563.c
  * @brief   PCF8563 实时时钟驱动实现（硬件 I2C1，PB6/PB7）
  ******************************************************************************
  */

#include "pcf8563.h"
#include "i2c.h"

/* I2C 操作超时 */
#define PCF8563_I2C_TIMEOUT_MS   100u

/* ========== 小工具：BCD <-> 十进制 ========== */

static uint8_t BCD2DEC(uint8_t bcd)
{
  return (uint8_t)((bcd >> 4) * 10u + (bcd & 0x0Fu));
}

static uint8_t DEC2BCD(uint8_t dec)
{
  return (uint8_t)(((dec / 10u) << 4) | (dec % 10u));
}

/* ========== 底层寄存器读写 ========== */

HAL_StatusTypeDef PCF8563_WriteReg(uint8_t reg, uint8_t val)
{
  return HAL_I2C_Mem_Write(&hi2c1, PCF8563_ADDR, reg,
                            I2C_MEMADD_SIZE_8BIT, &val, 1,
                            PCF8563_I2C_TIMEOUT_MS);
}

HAL_StatusTypeDef PCF8563_ReadReg(uint8_t reg, uint8_t *val)
{
  return HAL_I2C_Mem_Read(&hi2c1, PCF8563_ADDR, reg,
                           I2C_MEMADD_SIZE_8BIT, val, 1,
                           PCF8563_I2C_TIMEOUT_MS);
}

/* ========== 初始化 ========== */

/**
  * @brief  初始化 PCF8563
  * @note   把控制寄存器 1 的 STOP 位清零，开始走时
  */
HAL_StatusTypeDef PCF8563_Init(void)
{
  HAL_StatusTypeDef ret;
  uint8_t ctrl1;

  /* 先读回控制寄存器 1 */
  ret = PCF8563_ReadReg(PCF8563_REG_CONTROL1, &ctrl1);
  if (ret != HAL_OK)
  {
    return ret;
  }

  /* STOP 位在 bit5，清零即可启动走时；其他位保持原值 */
  ctrl1 = (uint8_t)(ctrl1 & ~0x20u);
  return PCF8563_WriteReg(PCF8563_REG_CONTROL1, ctrl1);
}

/**
  * @brief  读一个寄存器，用于快速验证 I2C 通信是否正常
  */
HAL_StatusTypeDef PCF8563_ReadID(uint8_t reg, uint8_t *val)
{
  return PCF8563_ReadReg(reg, val);
}

/* ========== 时间读写 ========== */

/**
  * @brief  从 PCF8563 连续读 7 个时间寄存器
  *         这样避免了跨秒时读到“秒是旧值但分已经变了”的撕裂数据
  */
HAL_StatusTypeDef PCF8563_ReadTime(PCF8563_Time_t *t)
{
  uint8_t buf[7];
  HAL_StatusTypeDef ret;

  if (t == 0)
  {
    return HAL_ERROR;
  }

  /* 从 0x02 起连续读 7 字节：秒、分、时、日、星期、月、年 */
  ret = HAL_I2C_Mem_Read(&hi2c1, PCF8563_ADDR, PCF8563_REG_SECONDS,
                          I2C_MEMADD_SIZE_8BIT, buf, sizeof(buf),
                          PCF8563_I2C_TIMEOUT_MS);
  if (ret != HAL_OK)
  {
    return ret;
  }

  /* VL 位在秒寄存器 bit7，1 表示时间无效 */
  t->valid = (buf[0] & 0x80u) ? 0u : 1u;

  /* 每个寄存器除最高位或两位外都是 BCD */
  t->second  = BCD2DEC(buf[0] & 0x7Fu);   /* 秒：bit7=VL */
  t->minute  = BCD2DEC(buf[1] & 0x7Fu);   /* 分：bit7 不用 */
  t->hour    = BCD2DEC(buf[2] & 0x3Fu);   /* 时：24 小时制 */
  t->day     = BCD2DEC(buf[3] & 0x3Fu);   /* 日 */
  t->weekday = BCD2DEC(buf[4] & 0x07u);   /* 星期：只有低 3 位 */
  t->month   = BCD2DEC(buf[5] & 0x1Fu);   /* 月：bit7=C 世纪位 */
  t->year    = BCD2DEC(buf[6]);            /* 年：00~99 */

  return HAL_OK;
}

/**
  * @brief  把时间结构体写入 PCF8563
  */
HAL_StatusTypeDef PCF8563_WriteTime(const PCF8563_Time_t *t)
{
  uint8_t buf[7];

  if (t == 0)
  {
    return HAL_ERROR;
  }

  /* 写入前先停振，避免写入过程中秒寄存器变化 */
  (void)PCF8563_WriteReg(PCF8563_REG_CONTROL1, 0x20u);   /* STOP=1 */

  buf[0] = DEC2BCD(t->second) & 0x7Fu;                  /* VL 位置 0，表示有效 */
  buf[1] = DEC2BCD(t->minute);
  buf[2] = DEC2BCD(t->hour);
  buf[3] = DEC2BCD(t->day);
  buf[4] = DEC2BCD(t->weekday) & 0x07u;
  buf[5] = DEC2BCD(t->month) & 0x1Fu;                   /* C 位置 0，表示 20xx */
  buf[6] = DEC2BCD(t->year);

  (void)HAL_I2C_Mem_Write(&hi2c1, PCF8563_ADDR, PCF8563_REG_SECONDS,
                          I2C_MEMADD_SIZE_8BIT, buf, sizeof(buf),
                          PCF8563_I2C_TIMEOUT_MS);

  /* 清 STOP 位重新开始走时 */
  return PCF8563_WriteReg(PCF8563_REG_CONTROL1, 0x00u);
}
