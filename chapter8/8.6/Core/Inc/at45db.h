/**
  ******************************************************************************
  * @file    at45db.h
  * @brief   AT45DB041E（4 Mbit DataFlash）驱动接口
  ******************************************************************************
  * 器件参数：
  *   容量      : 4 Mbit = 512 KB
  *   页大小    : 264 字节（默认页模式）
  *   页数量    : 2048 页（8 页为一个扇区，共 256 个扇区）
  *   接口      : SPI，模式 0（CPOL=0, CPHA=0），高位先发
  *   地址格式  : 24 位地址中 bit20~bit9 为页地址、bit8~bit0 为页内字节地址，
  *               所以页起始地址 = 页号 << 9（264 字节需要 9 位），
  *               而不是“页号 × 264”。这一点是本器件最容易写错的地方。
  ******************************************************************************
  */
#ifndef __AT45DB_H__
#define __AT45DB_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

/* ---------------- 器件参数 ---------------- */
#define AT45_PAGE_SIZE          264u      /* 默认页大小（字节） */
#define AT45_PAGE_COUNT         2048u     /* 总页数 */
#define AT45_PAGES_PER_SECTOR   8u        /* 每扇区页数 */

/* 页号 -> 24 位地址：页地址占用 bit20~bit9，故左移 9 位 */
#define AT45_PAGE_ADDR(page)    ((uint32_t)(page) << 9)

/* ---------------- 命令码 ---------------- */
#define AT45_CMD_READ_STATUS    0xD7u     /* 读状态寄存器 */
#define AT45_CMD_READ_ID        0x9Fu     /* 读制造商与器件 ID */
#define AT45_CMD_CONT_READ      0x0Bu     /* 连续阵列读 */
#define AT45_CMD_BUF1_WRITE     0x84u     /* 写缓冲 1（注意：0x53 是“主存页复制到缓冲1”，不是写缓冲） */
#define AT45_CMD_BUF1_TO_PAGE   0x83u     /* 缓冲 1 写入主存储页（含自动擦除） */
#define AT45_CMD_PAGE_ERASE     0x81u     /* 页擦除 */
#define AT45_CMD_CHIP_ERASE     0xC7u     /* 整片擦除（后跟 0x94 0x80） */

/* 状态寄存器 bit7：1 = 空闲，0 = 正在编程/擦除 */
#define AT45_STATUS_READY       0x80u

/* ---------------- 接口函数 ---------------- */
uint8_t  AT45_ReadStatus(void);
uint8_t  AT45_WaitReady(uint32_t timeout_ms);
HAL_StatusTypeDef AT45_ReadID(uint8_t *id, uint8_t len);
HAL_StatusTypeDef AT45_Read(uint32_t addr, uint8_t *buf, uint16_t len);
HAL_StatusTypeDef AT45_PageErase(uint16_t page);
HAL_StatusTypeDef AT45_BufferWrite(const uint8_t *data, uint16_t len);
HAL_StatusTypeDef AT45_BufferToPage(uint16_t page);
HAL_StatusTypeDef AT45_ChipErase(void);

#ifdef __cplusplus
}
#endif

#endif /* __AT45DB_H__ */
