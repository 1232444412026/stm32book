/**
  ******************************************************************************
  * @file    enc28j60.h
  * @brief   ENC28J60 以太网控制器驱动头文件（器件层接口）
  ******************************************************************************
  * 本模块提供从应用层可直接调用的完整以太网收发框架：
  *   ENC_Init()        — 复位 + MAC/PHY 初始化 + 使能接收
  *   ENC_GetVersion()  — 读硬件版本号，快速验证 SPI 通路
  *   ENC_SetMAC()      — 写 MAC 地址
  *   ENC_ReceiveFrame()— 从内部缓冲读一帧
  *   ENC_SendFrame()   — 往内部缓冲写一帧并启动发送
  *
  * 底层寄存器操作在 enc28j60_ll.c 中，由 ENC28J60_BANK_* 和寄存器宏暴露。
  ******************************************************************************
  */
#ifndef __ENC28J60_H__
#define __ENC28J60_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

/* ---- 常用寄存器在 4 个 bank 的位置（bit7..5 为 bank，bit4..0 为寄存器号） ---- */

/* ---------- bank 0 ---------- */
#define ENC_BANK0   0u
#define ENC_ERDPTL  0x00u
#define ENC_ERDPTH  0x01u
#define ENC_ERXSTL  0x02u
#define ENC_ERXSTH  0x03u
#define ENC_ERXRDPTL 0x04u
#define ENC_ERXRDPTH 0x05u
#define ENC_EWRPTL  0x06u
#define ENC_EWRPTH  0x07u
#define ENC_ETXSTL  0x08u
#define ENC_ETXSTH  0x09u
#define ENC_ETXNDL  0x0Au
#define ENC_ETXNDH  0x0Bu
#define ENC_ERXNDL  0x0Cu   /* 接收结束地址低字节 */
#define ENC_ERXNDH  0x0Du   /* 接收结束地址高字节 */
#define ENC_EPAD    0x10u
#define ENC_EFPKTCNT 0x13u

/* ---------- bank 1 ---------- */
#define ENC_BANK1   1u
#define ENC_RXFCFG  0x02u

/* ---------- bank 2 ---------- */
#define ENC_BANK2   2u
#define ENC_MACON1  0x00u
#define ENC_MACON2  0x01u
#define ENC_MACON3  0x02u
#define ENC_MACON4  0x03u
#define ENC_MABBIPG 0x04u
#define ENC_MIPGL   0x06u
#define ENC_MIPGH   0x07u
#define ENC_MACLCON 0x08u
#define ENC_MCLI    0x0Au
#define ENC_MCHUA   0x02u   /* 注：MCHU/MCHL 是 MAC 哈希寄存器 */
#define ENC_MCHUB   0x03u

/* ---------- bank 3 ---------- */
#define ENC_BANK3   3u
#define ENC_EREVID  0x12u   /* 硬件版本号寄存器 */
#define ENC_EISTAT  0x11u

/* MAC 地址寄存器组（bank 2，偏移 0x0A 起）：MADR6~MADR1 */
#define ENC_MADR    0x0Au

/* ECON1/ECON2 是跨 bank 寄存器，地址固定 */
#define ENC_ECON1   0x1Fu
#define ENC_ECON2   0x1Eu

/* ESTAT 寄存器（跨 bank） */
#define ENC_ESTAT   0x1Du

/* PHY 寄存器组（ENC28J60 内部 MII 访问） */
#define ENC_PHCON1  0x00u
#define ENC_PHCON2  0x10u
#define ENC_PHID1   0x02u
#define ENC_PHID2   0x03u
#define ENC_PHSTAT1 0x01u
#define ENC_PHSTAT2 0x11u

/* ECON1 位定义 */
#define ECON1_RXEN    0x04u   /* RX Enable */
#define ECON1_TXRTS   0x08u   /* Transmit Request To Send */
#define ECON1_DMAST   0x01u   /* DMA Start and Busy */
#define ECON1_STATRX  0x20u
#define ECON1_RXDOM   0x40u
#define ECON1_TXRST   0x80u

/* ECON2 位定义 */
#define ECON2_AUTOINC 0x80u   /* TX 缓冲自动地址递增 */
#define ECON2_PKTDEC  0x40u   /* 收包指针递减（释放一个包） */

/* ---- 对外接口 ---- */

/* 初始化：系统复位 -> 配置 MAC/PHY -> 使能接收 */
HAL_StatusTypeDef ENC_Init(void);

/* 读硬件版本号，快速验证 SPI 通路；ENC28J60 版本通常是 0x06 */
uint8_t ENC_GetVersion(void);

/* 设置 MAC 地址（6 字节） */
HAL_StatusTypeDef ENC_SetMAC(const uint8_t *mac);

/* 收帧：读取一帧完整以太网帧到 buf，返回帧长；若无包返回 0
   内部自动处理 6 字节状态头和 PKTDEC 指针释放 */
uint16_t ENC_ReceiveFrame(uint8_t *buf, uint16_t max_len);

/* 发帧：写入控制字 + 帧数据，并启动发送
   txstart 是发送缓冲起始地址（ENC28J60 推荐 0x1A00） */
HAL_StatusTypeDef ENC_SendFrame(uint16_t txstart, const uint8_t *frame, uint16_t len);

#ifdef __cplusplus
}
#endif

#endif /* __ENC28J60_H__ */
