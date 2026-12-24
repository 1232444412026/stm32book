/**
  ******************************************************************************
  * @file    enc28j60.c
  * @brief   ENC28J60 以太网控制器驱动（器件层）
  ******************************************************************************
  * 本文件建立在 enc28j60_ll.c 之上，对外暴露 Init / SetMAC / ReceiveFrame / SendFrame
  * 四个核心接口。应用层只需调这四个函数。
  ******************************************************************************
  */

#include "enc28j60.h"
#include "spi.h"
#include <string.h>

/* ---- 底层声明（来自 enc28j60_ll.c） ---- */
extern uint8_t  ENC_ReadReg(uint8_t addr);
extern void     ENC_WriteReg(uint8_t addr, uint8_t val);
extern void     ENC_BitSet(uint8_t addr, uint8_t mask);
extern void     ENC_BitClear(uint8_t addr, uint8_t mask);
extern void     ENC_WriteBuffer(const uint8_t *data, uint16_t len);
extern void     ENC_ReadBuffer(uint8_t *data, uint16_t len);
extern uint16_t ENC_ReadPhy(uint8_t reg);
extern void     ENC_WritePhy(uint8_t reg, uint16_t val);
extern void     ENC_Bank0(void);
extern void     ENC_Bank1(void);
extern void     ENC_Bank2(void);
extern void     ENC_Bank3(void);

/* SPI 超时 */
#define ENC_SOFTRESET_WAIT_MS   1u
#define ENC_STABLE_WAIT_MS      10u

/* ---- 软件复位 ---- */

static void ENC_SoftReset(void)
{
  uint8_t cmd = 0xFFu;
  ENC_CS_LOW();
  HAL_SPI_Transmit(&hspi2, &cmd, 1, 20);
  ENC_CS_HIGH();

  /* 复位后内部需要一些时间稳定，状态寄存器 ESTAT.RDY 应该会置 1 */
  HAL_Delay(ENC_STABLE_WAIT_MS);
}

/* ---- 读硬件版本号 ---- */

uint8_t ENC_GetVersion(void)
{
  ENC_Bank3();
  return ENC_ReadReg(ENC_EREVID);
}

/* ---- MAC 地址设置 ---- */

HAL_StatusTypeDef ENC_SetMAC(const uint8_t *mac)
{
  if (mac == 0)
  {
    return HAL_ERROR;
  }
  ENC_Bank2();
  /* MADR6 ~ MADR1 共 6 个寄存器 */
  for (uint8_t i = 0; i < 6; i++)
  {
    ENC_WriteReg((uint8_t)(ENC_MADR + i), mac[i]);
  }
  return HAL_OK;
}

/* ---- 初始化 ---- */

HAL_StatusTypeDef ENC_Init(void)
{
  /* 0. 先拉高 CS，确保复位时不会误操作 */
  ENC_CS_HIGH();

  /* 1. 软件复位 */
  ENC_SoftReset();

  /* 2. bank 0：配置接收缓冲边界，起始 0x0000，结束 0x19FF（8 KB 中的前 6 KB 用于接收） */
  ENC_Bank0();
  ENC_WriteReg(ENC_ERXSTH, 0x00u);
  ENC_WriteReg(ENC_ERXSTL, 0x00u);
  ENC_WriteReg(ENC_ERXNDH, 0x19u);
  ENC_WriteReg(ENC_ERXNDL, 0xFFu);
  /* 收包读指针初始等于写指针 */
  ENC_WriteReg(ENC_ERXRDPTH, 0x00u);
  ENC_WriteReg(ENC_ERXRDPTL, 0x00u);

  /* 发送缓冲放在接收缓冲之后，0x1A00 ~ 0x1FFF（约 1.5 KB） */
  ENC_WriteReg(ENC_ETXSTH, 0x1Au);
  ENC_WriteReg(ENC_ETXSTL, 0x00u);

  /* 3. bank 1：配置 RX 过滤器，默认全部接收（ERXFUNCONTROL） */
  ENC_Bank1();
  ENC_WriteReg(0x04u, 0x11u);   /* EPKTCNTM = 1, ERXFUNCTRL = 1：接收所有 */
  ENC_WriteReg(0x02u, 0x00u);   /* RXFCFG：关闭所有过滤规则 */

  /* 4. bank 2：配置 MAC 控制器，允许收发、全双工 */
  ENC_Bank2();
  ENC_WriteReg(ENC_MACON1, 0x41u);   /* RXPAUSEN=1, MARXEN=1 */
  ENC_WriteReg(ENC_MACON3, 0x42u);   /* PADEN=1, TXCRCEN=1, FULDPX=1 */
  ENC_WriteReg(ENC_MACON4, 0x00u);

  /* 5. 配置 PHY */
  ENC_WritePhy(ENC_PHCON1, 0x00u);   /* 退出掉电、复位自协商 */
  ENC_WritePhy(ENC_PHID1, 0x3400u);  /* 读 PHY ID1（写入触发一次读回） */
  (void)ENC_ReadPhy(ENC_PHID1);
  (void)ENC_ReadPhy(ENC_PHID2);

  /* 6. 使能接收（ECON1.RXEN） */
  ENC_Bank0();   /* 回到 bank 0，ECON1 跨 bank 但先设好 curBank 减少后续切换 */
  ENC_BitSet(ENC_ECON1, ECON1_RXEN);

  return HAL_OK;
}

/* ---- 收帧 ---- */

uint16_t ENC_ReceiveFrame(uint8_t *buf, uint16_t max_len)
{
  uint8_t hdr[6];
  uint16_t len;

  /* 检查接收包计数 */
  ENC_Bank0();
  if ((ENC_ReadReg(ENC_EFPKTCNT) & 0xFFu) == 0u)
  {
    return 0u;
  }

  /* 读 6 字节状态头：下一包指针(2) | 帧长(2) | 状态字(2) */
  ENC_ReadBuffer(hdr, 6);

  len = (uint16_t)(hdr[2] | ((uint16_t)hdr[3] << 8));

  if (len == 0u)
  {
    ENC_BitSet(ENC_ECON2, ECON2_PKTDEC);
    return 0u;
  }

  if (len > max_len)
  {
    len = max_len;
  }
  ENC_ReadBuffer(buf, len);

  /* 释放当前包，接收指针自动推进 */
  ENC_BitSet(ENC_ECON2, ECON2_PKTDEC);

  return len;
}

/* ---- 发帧 ---- */

HAL_StatusTypeDef ENC_SendFrame(uint16_t txstart, const uint8_t *frame, uint16_t len)
{
  if (frame == 0 || len == 0)
  {
    return HAL_ERROR;
  }
  /* 发送缓冲不能重叠接收缓冲（接收缓冲上限是 0x19FF） */
  if (txstart < 0x1A00u)
  {
    return HAL_ERROR;
  }

  /* 1. 设置写指针到发送缓冲起始地址 */
  ENC_Bank0();
  ENC_WriteReg(ENC_EWRPTH, (uint8_t)(txstart >> 8));
  ENC_WriteReg(ENC_EWRPTL, (uint8_t)(txstart & 0xFFu));

  /* 2. 写 1 字节控制字（ENC28J60 要求：bit5=0=普通发送） */
  uint8_t ctr = 0x00u;
  ENC_WriteBuffer(&ctr, 1);

  /* 3. 写帧数据 */
  ENC_WriteBuffer(frame, len);

  /* 4. 计算 END 地址：起始 + 控制字 + 数据 */
  uint16_t end = (uint16_t)(txstart + 1u + len - 1u);
  ENC_WriteReg(ENC_ETXNDH, (uint8_t)(end >> 8));
  ENC_WriteReg(ENC_ETXNDL, (uint8_t)(end & 0xFFu));

  /* 5. 启动发送 */
  ENC_BitSet(ENC_ECON1, ECON1_TXRTS);

  /* 等待 TXRTS 自动清 0，超时给 100 ms */
  uint32_t start = HAL_GetTick();
  while ((ENC_ReadReg(ENC_ECON1) & ECON1_TXRTS) != 0u)
  {
    if ((HAL_GetTick() - start) > 100u)
    {
      return HAL_TIMEOUT;
    }
  }

  return HAL_OK;
}
