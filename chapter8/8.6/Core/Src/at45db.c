/**
  ******************************************************************************
  * @file    at45db.c
  * @brief   AT45DB041E 驱动实现（SPI1 + 软件片选 PB6）
  ******************************************************************************
  * 所有操作遵循同一流程：
  *   1. 拉低 CS
  *   2. 发送命令字（部分命令后跟 3 字节地址）
  *   3. 收发数据
  *   4. 拉高 CS，器件开始内部执行（擦除/编程）
  *   5. 轮询状态寄存器 bit7 等待完成
  ******************************************************************************
  */
#include "at45db.h"
#include "spi.h"

#define AT45_TIMEOUT_MS          100u    /* 普通传输超时 */
#define AT45_PAGE_ERASE_MS       500u    /* 页擦除典型 18 ms，留足余量 */
#define AT45_PAGE_PROGRAM_MS     100u    /* 页编程典型 2 ms */
#define AT45_CHIP_ERASE_MS       10000u  /* 整片擦除较慢，给 10 s */

/* 把 24 位线性地址拆成 3 个字节 */
static void AT45_PutAddr(uint8_t *p, uint32_t addr)
{
  p[0] = (uint8_t)(addr >> 16);
  p[1] = (uint8_t)(addr >> 8);
  p[2] = (uint8_t)(addr >> 0);
}

/**
  * @brief  读状态寄存器
  * @retval 状态字节，bit7 为 1 表示空闲
  */
uint8_t AT45_ReadStatus(void)
{
  uint8_t cmd = AT45_CMD_READ_STATUS;
  uint8_t status = 0xFF;

  AT45_CS_LOW();
  HAL_SPI_Transmit(&hspi1, &cmd, 1, AT45_TIMEOUT_MS);
  HAL_SPI_Receive(&hspi1, &status, 1, AT45_TIMEOUT_MS);
  AT45_CS_HIGH();

  return status;
}

/**
  * @brief  轮询等待器件空闲
  * @param  timeout_ms: 超时时间（毫秒）
  * @retval 1 = 空闲，0 = 超时
  * @note   擦除与编程是器件内部动作，必须等 bit7 置 1 才能发下一条命令
  */
uint8_t AT45_WaitReady(uint32_t timeout_ms)
{
  uint32_t start = HAL_GetTick();

  while ((AT45_ReadStatus() & AT45_STATUS_READY) == 0u)
  {
    if ((HAL_GetTick() - start) > timeout_ms)
    {
      return 0u;
    }
  }

  return 1u;
}

/**
  * @brief  读制造商与器件 ID
  * @param  id : 接收缓冲区
  * @param  len: 读取字节数（建议 4）
  * @note   AT45DB041E 返回 1F 24 00 00（0x1F=Atmel，0x24=4 Mbit 型号）
  */
HAL_StatusTypeDef AT45_ReadID(uint8_t *id, uint8_t len)
{
  uint8_t cmd = AT45_CMD_READ_ID;
  HAL_StatusTypeDef ret;

  AT45_CS_LOW();
  ret = HAL_SPI_Transmit(&hspi1, &cmd, 1, AT45_TIMEOUT_MS);
  if (ret == HAL_OK)
  {
    ret = HAL_SPI_Receive(&hspi1, id, len, AT45_TIMEOUT_MS);
  }
  AT45_CS_HIGH();

  return ret;
}

/**
  * @brief  从主存储区连续读取
  * @param  addr: 24 位地址（页起始地址 = 页号 << 9，再加页内偏移）
  * @param  buf : 接收缓冲区
  * @param  len : 读取长度
  */
HAL_StatusTypeDef AT45_Read(uint32_t addr, uint8_t *buf, uint16_t len)
{
  uint8_t hdr[5];
  HAL_StatusTypeDef ret;

  hdr[0] = AT45_CMD_CONT_READ;
  AT45_PutAddr(&hdr[1], addr);
  hdr[4] = 0x00;                       /* 连续读命令后需要 1 个哑字节 */

  AT45_CS_LOW();
  ret = HAL_SPI_Transmit(&hspi1, hdr, 5, AT45_TIMEOUT_MS);
  if (ret == HAL_OK)
  {
    ret = HAL_SPI_Receive(&hspi1, buf, len, AT45_TIMEOUT_MS);
  }
  AT45_CS_HIGH();

  return ret;
}

/**
  * @brief  擦除一页（内容全部变为 0xFF）
  * @param  page: 页号 0~2047
  */
HAL_StatusTypeDef AT45_PageErase(uint16_t page)
{
  uint8_t cmd[4];
  HAL_StatusTypeDef ret;

  if (page >= AT45_PAGE_COUNT)
  {
    return HAL_ERROR;
  }

  cmd[0] = AT45_CMD_PAGE_ERASE;
  AT45_PutAddr(&cmd[1], AT45_PAGE_ADDR(page));

  AT45_CS_LOW();
  ret = HAL_SPI_Transmit(&hspi1, cmd, 4, AT45_TIMEOUT_MS);
  AT45_CS_HIGH();

  if (ret == HAL_OK && AT45_WaitReady(AT45_PAGE_ERASE_MS) == 0u)
  {
    ret = HAL_TIMEOUT;
  }

  return ret;
}

/**
  * @brief  把数据写入缓冲 1（不改变主存储区）
  * @param  data: 数据指针
  * @param  len : 长度，最大 264
  */
HAL_StatusTypeDef AT45_BufferWrite(const uint8_t *data, uint16_t len)
{
  uint8_t hdr[4];
  HAL_StatusTypeDef ret;

  if (len > AT45_PAGE_SIZE)
  {
    return HAL_ERROR;
  }

  hdr[0] = AT45_CMD_BUF1_WRITE;
  AT45_PutAddr(&hdr[1], 0u);           /* 缓冲区地址固定为 0 */

  AT45_CS_LOW();
  ret = HAL_SPI_Transmit(&hspi1, hdr, 4, AT45_TIMEOUT_MS);
  if (ret == HAL_OK)
  {
    ret = HAL_SPI_Transmit(&hspi1, (uint8_t *)data, len, AT45_TIMEOUT_MS);
  }
  AT45_CS_HIGH();

  return ret;
}

/**
  * @brief  把缓冲 1 的内容编程到指定页（带自动擦除）
  * @param  page: 目标页号
  * @note   命令结束后器件内部执行编程，需等待就绪
  */
HAL_StatusTypeDef AT45_BufferToPage(uint16_t page)
{
  uint8_t cmd[4];
  HAL_StatusTypeDef ret;

  if (page >= AT45_PAGE_COUNT)
  {
    return HAL_ERROR;
  }

  cmd[0] = AT45_CMD_BUF1_TO_PAGE;
  AT45_PutAddr(&cmd[1], AT45_PAGE_ADDR(page));

  AT45_CS_LOW();
  ret = HAL_SPI_Transmit(&hspi1, cmd, 4, AT45_TIMEOUT_MS);
  AT45_CS_HIGH();

  if (ret == HAL_OK && AT45_WaitReady(AT45_PAGE_PROGRAM_MS) == 0u)
  {
    ret = HAL_TIMEOUT;
  }

  return ret;
}

/**
  * @brief  整片擦除
  * @note   需要依次发送 0xC7、0x94、0x80 三个字节，耗时约数秒
  */
HAL_StatusTypeDef AT45_ChipErase(void)
{
  uint8_t cmd[3] = {AT45_CMD_CHIP_ERASE, 0x94, 0x80};
  HAL_StatusTypeDef ret;

  AT45_CS_LOW();
  ret = HAL_SPI_Transmit(&hspi1, cmd, 3, AT45_TIMEOUT_MS);
  AT45_CS_HIGH();

  if (ret == HAL_OK && AT45_WaitReady(AT45_CHIP_ERASE_MS) == 0u)
  {
    ret = HAL_TIMEOUT;
  }

  return ret;
}
