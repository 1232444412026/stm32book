/**
  ******************************************************************************
  * @file    oled.c
  * @brief   SSD1306 0.96 寸 OLED（128x64）驱动，使用硬件 I2C1 通信
  ******************************************************************************
  * 硬件连接（NUCLEO-F103RB）：
  *   OLED SCL --- PB8   （I2C1_SCL，重映射，开漏输出）
  *   OLED SDA --- PB9   （I2C1_SDA，重映射，开漏输出）
  *   OLED VCC --- 3.3V 或 5V（本模块两种电压都能正常显示；若模块板载
  *                     662K 稳压芯片，接 3.3V 时芯片只有约 2.3V，会出现
  *                     I2C 能应答但屏幕不亮，这类模块必须接 5V）
  *   OLED GND --- GND
  *
  * 注意：硬件 I2C 的 SCL/SDA 是开漏输出，必须有上拉电阻才能输出高电平。
  *       本模块自带板载上拉，可直接使用；若换用无上拉的模块，需要在
  *       PB8、PB9 与 3.3V 之间各接一个 4.7 kΩ 电阻。
  *
  * 显存按“页”组织：8 页 x 128 列，每列 1 字节，bit0 在上、bit7 在下。
  * 每个 I2C 事务第一个字节是控制字节：0x00 = 命令，0x40 = 显示数据。
  ******************************************************************************
  */

#include "oled.h"
#include "oledfont.h"
#include "i2c.h"
#include <stdio.h>

/* 实际使用的从机地址（7 位地址 0x3C 左移一位） */
uint8_t OLED_Addr = OLED_I2C_ADDR;

/* I2C 通信失败次数，便于调试 */
uint16_t OLED_ErrCount = 0;

/* 单次 I2C 传输的超时时间（毫秒） */
#define OLED_I2C_TIMEOUT   20

/* 写显存时“控制字节 + 数据”的缓冲长度：控制字节 1 个 + 最多 16 字节数据 */
#define OLED_TX_MAX        17

/* 写显存用的发送缓冲区（静态分配，避免大数组占用栈空间） */
static uint8_t OLED_TxBuf[OLED_TX_MAX];

/* --------------------------- 硬件 I2C1 底层 ------------------------------ */

/**
  * @brief  探测 OLED 的 I2C 地址
  * @note   常见 SSD1306 模块的 7 位地址是 0x3C（8 位 0x78），
  *         少数模块是 0x3D（8 位 0x7A）。双色屏换厂家后地址可能不同，
  *         因此上电时两个地址都试一次。
  * @retval 找到的 8 位地址；0 表示没有器件应答
  */
uint8_t OLED_Probe(void)
{
  static const uint8_t cand[2] = { OLED_I2C_ADDR, OLED_I2C_ADDR_ALT };
  uint8_t i;

  for (i = 0u; i < 2u; i++)
  {
    if (HAL_I2C_IsDeviceReady(&hi2c1, cand[i], 3u, 20u) == HAL_OK)
    {
      OLED_Addr = cand[i];
      return cand[i];
    }
  }

  return 0u;
}

/**
  * @brief  向 OLED 写一条命令
  * @param  cmd: 命令字节
  * @note   一次传输两个字节：0x00 表示“后面是命令”，cmd 为命令本身
  */
static void OLED_WriteCmd(uint8_t cmd)
{
  uint8_t buf[2];

  buf[0] = 0x00;    /* 控制字节：命令 */
  buf[1] = cmd;

  if (HAL_I2C_Master_Transmit(&hi2c1, OLED_Addr, buf, 2, OLED_I2C_TIMEOUT) != HAL_OK)
  {
    OLED_ErrCount++;
  }
}

/**
  * @brief  向 OLED 连续写显示数据
  * @param  dat: 数据缓冲区
  * @param  len: 数据长度（字节），最大 16
  * @note   第一个字节 0x40 表示“后面是显示数据”，随后是点阵数据
  */
static void OLED_WriteData(const uint8_t *dat, uint16_t len)
{
  uint16_t i;

  if (len > (OLED_TX_MAX - 1))
  {
    len = OLED_TX_MAX - 1;
  }

  OLED_TxBuf[0] = 0x40;    /* 控制字节：显示数据 */
  for (i = 0; i < len; i++)
  {
    OLED_TxBuf[i + 1] = dat[i];
  }

  if (HAL_I2C_Master_Transmit(&hi2c1, OLED_Addr, OLED_TxBuf, len + 1, OLED_I2C_TIMEOUT) != HAL_OK)
  {
    OLED_ErrCount++;
  }
}

/* ---------------------------- OLED 显示功能 ------------------------------- */

/* SSD1306 上电初始化命令表
   带参数的命令（如 0xD5 0x80）在表里连续排列即可。 */
static const uint8_t SSD1306_InitCmd[] =
{
  0xFD, 0x12,         /* SSD1309 命令解锁。SSD1309（常见于 1.5/2.42 寸 128x64）
                         上电后所有命令都被锁住，必须先发这条；SSD1306/SH1106
                         不认识该命令，会自动忽略，因此可以无条件下发。 */
  0xAE,               /* 关闭显示                                    */
  0xD5, 0x80,         /* 设置时钟分频 / 振荡频率                      */
  0xA8, 0x3F,         /* 设置多路复用率 = 64（对应 64 行）            */
  0xD3, 0x00,         /* 设置显示偏移 = 0                             */
  0x40,               /* 设置显示起始行 = 0                           */
#if (OLED_CTRL_SEL == OLED_CTRL_SSD1306)
  0x8D, 0x14,         /* SSD1306：开启电荷泵。SH1106 没有这条命令，
                         按型号隔离，避免多余的字节被当成未知命令 */
#endif
#if (OLED_CTRL_SEL == OLED_CTRL_SH1106)
  0xAD, 0x8B,         /* SH1106：开启内部 DC-DC。
                         注意：这条命令只在 SH1106 上有效；在 SSD1306 上
                         0xAD 是“内部参考电流”设置，0x8B 会把电流调到很小，
                         表现为“有暗影、几乎不亮”。所以按型号用宏隔开。 */
  0x32,               /* SH1106：升压 8.0 V。0x30 = 6.4 V 会明显偏暗 */
#endif
#if (OLED_CTRL_SEL == OLED_CTRL_SSD1306)
  0x20, 0x02,         /* 页寻址模式（仅 SSD1306 需要；SH1106 默认就是页寻址） */
#endif
  0xA1,               /* 段重映射：列 127 映射到 SEG0（左右方向）     */
  0xC8,               /* COM 反向扫描（上下方向）                     */
  0xDA, 0x12,         /* 设置 COM 引脚硬件配置                        */
  0x81, 0xFF,         /* 设置对比度（亮度）最大，排除亮度设置过低     */
  0xD9, 0xF1,         /* 设置预充电周期                               */
  0xDB, 0x30,         /* 设置 VCOMH 电压：0x30 = 0.83×VCC，亮度最高且合法
                         （0x40 超出数据手册范围，部分屏会偏暗） */
  0xA4,               /* 显示内容跟随显存（非全亮）                   */
  0xA6,               /* 正常显示（非反色）                           */
  0xAF,               /* 开启显示                                     */
};

/**
  * @brief  设置显存写入位置（页地址 + 列地址）
  * @param  page: 页号 0~7
  * @param  col:  列号 0~127
  */
static void OLED_SetCursor(uint8_t page, uint8_t col)
{
  uint16_t c = (uint16_t)col + OLED_X_OFFSET;   /* SH1106 显存 132 列，可见区从第 2 列开始 */

  if (c > 131)
  {
    c = 131;
  }

  OLED_WriteCmd(0xB0 | (page & 0x07));          /* 页地址：0xB0 + 页号          */
  OLED_WriteCmd(0x00 | (c & 0x0F));             /* 列地址低 4 位                 */
  OLED_WriteCmd(0x10 | ((c >> 4) & 0x0F));      /* 列地址高 4 位                 */
}

/**
  * @brief  OLED 初始化
  */
void OLED_Init(void)
{
  uint8_t i;

  HAL_Delay(100);   /* 等待 OLED 上电稳定 */

  for (i = 0; i < (uint8_t)sizeof(SSD1306_InitCmd); i++)
  {
    OLED_WriteCmd(SSD1306_InitCmd[i]);
  }

  OLED_Clear();
}

/**
  * @brief  清屏（整屏写 0）
  */
void OLED_Clear(void)
{
  uint8_t zero[16] = {0};
  uint8_t page, col;

  for (page = 0; page < OLED_PAGES; page++)
  {
    OLED_SetCursor(page, 0);
    for (col = 0; col < OLED_WIDTH; col += 16)
    {
      OLED_WriteData(zero, 16);
    }
  }
}

/**
  * @brief  整屏填充
  * @param  dat: 0x00 = 全灭，0xFF = 全亮
  * @note   全亮时若屏幕仍然只有暗影，说明面板升压/供电有问题，
  *         与显示内容、字库、坐标都无关
  */
void OLED_Fill(uint8_t dat)
{
  uint8_t buf[16];
  uint8_t page, col, i;

  for (i = 0; i < 16u; i++)
  {
    buf[i] = dat;
  }

  for (page = 0; page < OLED_PAGES; page++)
  {
    OLED_SetCursor(page, 0);
    for (col = 0; col < OLED_WIDTH; col += 16)
    {
      OLED_WriteData(buf, 16);
    }
  }
}

/**
  * @brief  清除一整页
  * @param  page: 页号 0~7
  */
void OLED_ClearLine(uint8_t page)
{
  uint8_t zero[16] = {0};
  uint8_t col;

  if (page >= OLED_PAGES)
  {
    return;
  }

  OLED_SetCursor(page, 0);
  for (col = 0; col < OLED_WIDTH; col += 16)
  {
    OLED_WriteData(zero, 16);
  }
}

/**
  * @brief  显示一个 8x16 的 ASCII 字符
  * @param  x:    起始列（像素），应为 8 的整数倍
  * @param  page: 起始页（0、2、4、6），字符占用 page 和 page+1 两页
  * @param  ch:   要显示的字符（0x20~0x7E）
  */
void OLED_ShowChar(uint8_t x, uint8_t page, char ch)
{
  uint16_t idx;   /* 不能写成 uint8_t：字库偏移最大 94*16=1504，会溢出 */

  if ((x + OLED_CHAR_WIDTH > OLED_WIDTH) || (page + OLED_CHAR_PAGES > OLED_PAGES))
  {
    return;
  }
  if ((ch < ' ') || (ch > '~'))
  {
    ch = ' ';
  }

  idx = (uint16_t)(ch - ' ') * 16;   /* 字库中每个字符占 16 字节 */

  /* 上半页 8 字节 */
  OLED_SetCursor(page, x);
  OLED_WriteData(&F8X16[idx], 8);

  /* 下半页 8 字节 */
  OLED_SetCursor(page + 1, x);
  OLED_WriteData(&F8X16[idx + 8], 8);
}

/**
  * @brief  显示一个字符串
  * @param  x:    起始列（像素）
  * @param  page: 起始页（0、2、4、6）
  * @param  str:  以 '\0' 结尾的字符串
  */
void OLED_ShowString(uint8_t x, uint8_t page, const char *str)
{
  while ((*str != '\0') && (x + OLED_CHAR_WIDTH <= OLED_WIDTH))
  {
    OLED_ShowChar(x, page, *str);
    x += OLED_CHAR_WIDTH;
    str++;
  }
}

/* ================= 诊断：多控制器轮流点亮测试 ================= */

/* 依次发送一串命令（每条单独一个 I2C 事务） */
static void OLED_SendCmds(const uint8_t *cmd, uint16_t len)
{
  uint16_t i;

  for (i = 0; i < len; i++)
  {
    OLED_WriteCmd(cmd[i]);
  }
}

/* 连续写同一字节，用于整屏点亮（bytes 最大 8192） */
static void OLED_FillRaw(uint8_t val, uint32_t bytes)
{
  uint8_t buf[65];
  uint16_t n, i;

  buf[0] = 0x40;                 /* 控制字节：显示数据 */
  while (bytes > 0u)
  {
    n = (bytes > 64u) ? 64u : (uint16_t)bytes;
    for (i = 0; i < n; i++)
    {
      buf[i + 1] = val;
    }
    (void)HAL_I2C_Master_Transmit(&hi2c1, OLED_Addr, buf, (uint16_t)(n + 1u), 50);
    bytes -= n;
  }
}

/* SSD1306 / SSD1309（128x64） */
static const uint8_t SSD1306_Test[] =
{
  0xFD, 0x12, 0xAE,
  0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40,
  0x8D, 0x14, 0x20, 0x02, 0xA1, 0xC8,
  0xDA, 0x12, 0x81, 0xFF, 0xD9, 0xF1, 0xDB, 0x30,
  0xA4, 0xA6, 0xAF
};

/* SH1106（128x64，显存 132 列） */
static const uint8_t SH1106_Test[] =
{
  0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40,
  0xAD, 0x8B, 0x32, 0xA1, 0xC8,
  0xDA, 0x12, 0x81, 0xFF, 0xD9, 0xF1, 0xDB, 0x30,
  0xA4, 0xA6, 0xAF
};

/* SSD1327（128x128，16 级灰度） */
static const uint8_t SSD1327_Test[] =
{
  0xFD, 0x12, 0xAE,
  0x15, 0x00, 0x7F,        /* 列窗口 0~127 */
  0x75, 0x00, 0x7F,        /* 行窗口 0~127 */
  0x81, 0x7F, 0xA0, 0x51, 0xA1, 0x00, 0xA2, 0x00, 0xA4,
  0xA8, 0x7F, 0xB1, 0x74, 0xB3, 0x00, 0xAB, 0x01,
  0xB6, 0x0F, 0xBE, 0x0F, 0xBC, 0x08, 0xD5, 0x62, 0xAF
};

/**
  * @brief  轮流用三种控制器的初始化序列整屏点亮，每种 4 秒
  * @note   哪一段亮了，就说明屏幕是哪种控制器；全程不亮则是硬件问题
  */
void OLED_TestAll(void)
{
  uint8_t page;

  for (;;)
  {
    /* 1. SSD1306 / SSD1309 */
    printf("--> try SSD1306/SSD1309\r\n");
    OLED_SendCmds(SSD1306_Test, (uint16_t)sizeof(SSD1306_Test));
    for (page = 0; page < 8u; page++)
    {
      OLED_WriteCmd((uint8_t)(0xB0u | page));
      OLED_WriteCmd(0x00u);
      OLED_WriteCmd(0x10u);
      OLED_FillRaw(0xFFu, 128u);
    }
    HAL_Delay(4000);

    /* 2. SH1106 */
    printf("--> try SH1106\r\n");
    OLED_SendCmds(SH1106_Test, (uint16_t)sizeof(SH1106_Test));
    for (page = 0; page < 8u; page++)
    {
      OLED_WriteCmd((uint8_t)(0xB0u | page));
      OLED_WriteCmd(0x02u);      /* SH1106 列偏移 2 */
      OLED_WriteCmd(0x10u);
      OLED_FillRaw(0xFFu, 128u);
    }
    HAL_Delay(4000);

    /* 3. SSD1327 128x128 */
    printf("--> try SSD1327 128x128\r\n");
    OLED_SendCmds(SSD1327_Test, (uint16_t)sizeof(SSD1327_Test));
    OLED_FillRaw(0xFFu, 128u * 128u / 2u);
    HAL_Delay(4000);
  }
}
