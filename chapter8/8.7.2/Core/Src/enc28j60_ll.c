/**
  ******************************************************************************
  * @file    enc28j60_ll.c
  * @brief   ENC28J60 底层寄存器访问（LL = Low Level）
  ******************************************************************************
  * ENC28J60 的寄存器分 4 个 bank，访问前必须先切 bank：
  *   ECON1 的 BSEL1:BSEL0 决定当前 bank
  *   bank 切换必须是“读 ECON1 -> 改低两位 -> 写回”，不能直接覆盖
  *
  * 所有 SPI 命令格式：
  *   读控制寄存器  : 0x00 | addr(5bit)      -> 继续读 1 字节
  *   写控制寄存器  : 0x40 | addr(5bit)      -> 继续写 1 字节
  *   位置位        : 0x80 | addr(5bit)      -> 继续写 1 字节（bit 为 1 的会被置位）
  *   位清零        : 0xA0 | addr(5bit)      -> 继续写 1 字节（bit 为 1 的会被清零）
  *   读 MAC/MII    : 0x80 | addr(5bit) + 哑字节 -> 继续读
  *   写缓冲        : 0x7A                  -> 继续写
  *   读缓冲        : 0x3A                  -> 继续读
  *   软件复位      : 0xFF                  -> 发 1 字节
  ******************************************************************************
  */

#include "enc28j60.h"
#include "spi.h"

/* SPI 单次操作超时（ms） */
#define ENC_SPI_TIMEOUT_MS   20u

/* ---- SPI 命令码 ---- */
#define ENC_CMD_RCR    0x00u   /* 读控制寄存器 */
#define ENC_CMD_WCR    0x40u   /* 写控制寄存器 */
#define ENC_CMD_BFS    0x80u   /* 位置位 */
#define ENC_CMD_BFC    0xA0u   /* 位清零 */
#define ENC_CMD_RBM    0x3Au   /* 读缓冲内存 */
#define ENC_CMD_WBM    0x7Au   /* 写缓冲内存 */
#define ENC_CMD_SOFTRESET 0xFFu   /* 系统复位 */

/* MAC/MII 寄存器读：命令字节 bit5 必须置 1，随后发一个哑字节 */
#define ENC_CMD_READ_MAC   0x80u

/* ---- 内部 bank 切换 ---- */

/* 为避免递归，读 ECON1 用直接 SPI 实现，不走 bank 切换 */
static uint8_t ReadECON1_Direct(void)
{
  uint8_t cmd = (uint8_t)(ENC_CMD_RCR | (ENC_ECON1 & 0x1Fu));
  uint8_t val;
  ENC_CS_LOW();
  HAL_SPI_Transmit(&hspi2, &cmd, 1, ENC_SPI_TIMEOUT_MS);
  HAL_SPI_Receive(&hspi2, &val, 1, ENC_SPI_TIMEOUT_MS);
  ENC_CS_HIGH();
  return val;
}

static void WriteECON1_Direct(uint8_t val)
{
  uint8_t cmd = (uint8_t)(ENC_CMD_WCR | (ENC_ECON1 & 0x1Fu));
  ENC_CS_LOW();
  HAL_SPI_Transmit(&hspi2, &cmd, 1, ENC_SPI_TIMEOUT_MS);
  HAL_SPI_Transmit(&hspi2, &val, 1, ENC_SPI_TIMEOUT_MS);
  ENC_CS_HIGH();
}

/* 当前 bank，避免重复切换 */
static uint8_t g_CurBank = 0xFFu;

static void ENC_BankSelect(uint8_t bank)
{
  if (g_CurBank == bank)
  {
    return;
  }
  /* ECON1 的 bit0/bit1 是 BSEL0/BSEL1，低两位控制 bank */
  uint8_t econ1 = ReadECON1_Direct();
  econ1 = (uint8_t)((econ1 & 0xFCu) | (bank & 0x03u));
  WriteECON1_Direct(econ1);
  g_CurBank = bank;
}

/* ---- 控制寄存器读写 ---- */

uint8_t ENC_ReadReg(uint8_t addr)
{
  uint8_t cmd = (uint8_t)(ENC_CMD_RCR | (addr & 0x1Fu));
  uint8_t val = 0xFFu;
  ENC_CS_LOW();
  HAL_SPI_Transmit(&hspi2, &cmd, 1, ENC_SPI_TIMEOUT_MS);
  HAL_SPI_Receive(&hspi2, &val, 1, ENC_SPI_TIMEOUT_MS);
  ENC_CS_HIGH();
  return val;
}

void ENC_WriteReg(uint8_t addr, uint8_t val)
{
  uint8_t cmd = (uint8_t)(ENC_CMD_WCR | (addr & 0x1Fu));
  ENC_CS_LOW();
  HAL_SPI_Transmit(&hspi2, &cmd, 1, ENC_SPI_TIMEOUT_MS);
  HAL_SPI_Transmit(&hspi2, &val, 1, ENC_SPI_TIMEOUT_MS);
  ENC_CS_HIGH();
}

void ENC_BitSet(uint8_t addr, uint8_t mask)
{
  uint8_t cmd = (uint8_t)(ENC_CMD_BFS | (addr & 0x1Fu));
  ENC_CS_LOW();
  HAL_SPI_Transmit(&hspi2, &cmd, 1, ENC_SPI_TIMEOUT_MS);
  HAL_SPI_Transmit(&hspi2, &mask, 1, ENC_SPI_TIMEOUT_MS);
  ENC_CS_HIGH();
}

void ENC_BitClear(uint8_t addr, uint8_t mask)
{
  uint8_t cmd = (uint8_t)(ENC_CMD_BFC | (addr & 0x1Fu));
  ENC_CS_LOW();
  HAL_SPI_Transmit(&hspi2, &cmd, 1, ENC_SPI_TIMEOUT_MS);
  HAL_SPI_Transmit(&hspi2, &mask, 1, ENC_SPI_TIMEOUT_MS);
  ENC_CS_HIGH();
}

/* ---- MAC/MII 寄存器读写（ENC28J60 专用变体） ---- */

uint8_t ENC_ReadMAC(uint8_t addr)
{
  /* 命令字节高 3 位 = 110，bit5 置 1 表示 MAC/MII */
  uint8_t cmd = (uint8_t)(0x80u | (addr & 0x1Fu));
  uint8_t val;
  uint8_t dummy = 0x00u;
  ENC_CS_LOW();
  HAL_SPI_Transmit(&hspi2, &cmd, 1, ENC_SPI_TIMEOUT_MS);
  HAL_SPI_Transmit(&hspi2, &dummy, 1, ENC_SPI_TIMEOUT_MS);   /* 哑字节 */
  HAL_SPI_Receive(&hspi2, &val, 1, ENC_SPI_TIMEOUT_MS);
  ENC_CS_HIGH();
  return val;
}

void ENC_WriteMAC(uint8_t addr, uint8_t val)
{
  /* 命令字节高 3 位 = 010 */
  uint8_t cmd = (uint8_t)(0x40u | (addr & 0x1Fu));
  uint8_t dummy = 0x00u;
  ENC_CS_LOW();
  HAL_SPI_Transmit(&hspi2, &cmd, 1, ENC_SPI_TIMEOUT_MS);
  HAL_SPI_Transmit(&hspi2, &dummy, 1, ENC_SPI_TIMEOUT_MS);
  HAL_SPI_Transmit(&hspi2, &val, 1, ENC_SPI_TIMEOUT_MS);
  ENC_CS_HIGH();
}

/* ---- SPI 缓冲读写（ENC28J60 内部 8 KB 接收/发送缓冲） ---- */

void ENC_WriteBuffer(const uint8_t *data, uint16_t len)
{
  uint8_t cmd = ENC_CMD_WBM;
  ENC_CS_LOW();
  HAL_SPI_Transmit(&hspi2, &cmd, 1, ENC_SPI_TIMEOUT_MS);
  HAL_SPI_Transmit(&hspi2, (uint8_t *)data, len, ENC_SPI_TIMEOUT_MS * 2);
  ENC_CS_HIGH();
}

void ENC_ReadBuffer(uint8_t *data, uint16_t len)
{
  uint8_t cmd = ENC_CMD_RBM;
  ENC_CS_LOW();
  HAL_SPI_Transmit(&hspi2, &cmd, 1, ENC_SPI_TIMEOUT_MS);
  HAL_SPI_Receive(&hspi2, data, len, ENC_SPI_TIMEOUT_MS * 2);
  ENC_CS_HIGH();
}

/* ---- PHY 寄存器读写（通过 MIIM 间接访问） ---- */

uint16_t ENC_ReadPhy(uint8_t reg)
{
  /* 先写寄存器地址到 MIR，然后轮询 MIC 的 MIIRD 位直到读完 */
  uint8_t econ1 = ENC_ReadReg(ENC_ECON1);
  econ1 = (uint8_t)(econ1 | 0x02u);   /* 置位 MICLK */
  ENC_WriteReg(ENC_ECON1, econ1);

  ENC_WriteMAC(0x18u, reg);          /* MIR = PHY 寄存器地址 */
  ENC_WriteMAC(0x0Au, 0x03u);        /* MCLI = 11，开始读 */
  while ((ENC_ReadMAC(0x0Au) & 0x08u) != 0u) { /* MIC 的 MIIRD = 1 表示仍在忙 */
  }

  uint16_t v = (uint16_t)(ENC_ReadMAC(0x08u) << 8) | ENC_ReadMAC(0x09u);
  return v;
}

void ENC_WritePhy(uint8_t reg, uint16_t val)
{
  uint8_t econ1 = ENC_ReadReg(ENC_ECON1);
  econ1 = (uint8_t)(econ1 | 0x02u);
  ENC_WriteReg(ENC_ECON1, econ1);

  ENC_WriteMAC(0x18u, reg);
  ENC_WriteMAC(0x08u, (uint8_t)(val >> 8));
  ENC_WriteMAC(0x09u, (uint8_t)(val & 0xFFu));
  ENC_WriteMAC(0x0Au, 0x01u);        /* MCLI = 01，开始写 */
  while ((ENC_ReadMAC(0x0Au) & 0x08u) != 0u) {
  }
}

/* ---- 对外暴露：bank 切换包装，方便器件层按 bank 调用 ---- */

void ENC_Bank0(void) { ENC_BankSelect(ENC_BANK0); }
void ENC_Bank1(void) { ENC_BankSelect(ENC_BANK1); }
void ENC_Bank2(void) { ENC_BankSelect(ENC_BANK2); }
void ENC_Bank3(void) { ENC_BankSelect(ENC_BANK3); }
