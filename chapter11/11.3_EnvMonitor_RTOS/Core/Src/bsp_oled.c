/**
  ******************************************************************************
  * @file    bsp_oled.c
  * @brief   SSD1306 / SH1106 OLED 驱动，硬件 I2C1（PB8=SCL、PB9=SDA，重映射）
  ******************************************************************************
  * 显存按“页”组织：8 页 x 128 列，每列 1 字节，bit0 在上、bit7 在下。
  * 每个 I2C 事务第一个字节是控制字节：0x00 = 命令，0x40 = 显示数据。
  *
  * 控制器差异（这是“屏幕不亮”的第一大来源，务必确认自己的模块是哪种）：
  *   SSD1306  0.96 寸，128 列，靠 0x8D 0x14 打开电荷泵；
  *            绝不能用 0xAD 0x8B（那是 SSD1306 的 IREF 设置命令，
  *            会把基准切到外部，多数模块表现就是彻底黑屏）。
  *   SH1106   1.3 寸，显存 132 列，可见区从第 2 列开始，需要列偏移 2；
  *            靠 0xAD 0x8B 打开内部 DC-DC，不认 0x8D。
  * 用 OLED_USE_SH1106 选择，二者命令互不通用，不要混发。
  ******************************************************************************
  */
#include "bsp_oled.h"
#include "bsp_oledfont.h"
#include "i2c.h"
#include <stdio.h>

/* ---- 可调配置 ---- */
#define OLED_ADDR_PRIMARY    0x3C   /* 常见 7 位地址 */
#define OLED_ADDR_ALT        0x3D   /* 少数模块为 0x3D，初始化时会自动轮询 */
#define OLED_USE_SH1106      0      /* 1 = 1.3 寸 SH1106；0 = 0.96 寸 SSD1306 */

#if (OLED_USE_SH1106 == 1)
  #define OLED_X_OFFSET      2      /* SH1106 显存 132 列，可见区从第 2 列开始 */
#else
  #define OLED_X_OFFSET      0      /* SSD1306 从第 0 列开始 */
#endif

#define OLED_I2C_TIMEOUT     20
#define OLED_TX_MAX          17     /* 1 字节控制字 + 16 字节数据 */

static uint8_t  s_txbuf[OLED_TX_MAX];
static uint16_t s_addr8 = (uint16_t)(OLED_ADDR_PRIMARY << 1);  /* 8 位写地址 */
static uint8_t  s_addr7 = OLED_ADDR_PRIMARY;
static uint32_t s_err   = 0;                                  /* 累计失败次数 */

/* I2C 发送包装：统一记录失败次数，便于判断是硬件无应答还是显示逻辑问题 */
static void OLED_Tx(const uint8_t *buf, uint16_t len)
{
  if (HAL_I2C_Master_Transmit(&hi2c1, s_addr8, (uint8_t *)buf, len, OLED_I2C_TIMEOUT) != HAL_OK)
  {
    s_err++;
  }
}

/* 写一条命令 */
static void OLED_WriteCmd(uint8_t cmd)
{
  uint8_t buf[2];

  buf[0] = 0x00;
  buf[1] = cmd;
  OLED_Tx(buf, 2);
}

/* 连续写显存数据，单次最多 16 字节 */
static void OLED_WriteData(const uint8_t *dat, uint16_t len)
{
  uint16_t i;

  if (len > (OLED_TX_MAX - 1U))
  {
    len = OLED_TX_MAX - 1U;
  }

  s_txbuf[0] = 0x40;
  for (i = 0; i < len; i++)
  {
    s_txbuf[i + 1U] = dat[i];
  }
  OLED_Tx(s_txbuf, len + 1U);
}

/* 设置写入位置：页地址 + 列地址 */
static void OLED_SetCursor(uint8_t page, uint8_t col)
{
  uint16_t c = (uint16_t)col + OLED_X_OFFSET;

  if (c > 131U)
  {
    c = 131U;
  }

  OLED_WriteCmd(0xB0 | (page & 0x07));      /* 页地址 */
  OLED_WriteCmd(0x00 | (c & 0x0F));         /* 列地址低 4 位 */
  OLED_WriteCmd(0x10 | ((c >> 4) & 0x0F));  /* 列地址高 4 位 */
}

/* 初始化命令表：只发当前控制器认的命令 */
static const uint8_t s_init_cmds[] =
{
  0xFD, 0x12,         /* SSD1309 命令解锁：1.5/2.42 寸屏上电后命令全锁，
                         少这条就永远黑屏；SSD1306/SH1106 会忽略该命令 */
  0xAE,               /* 关显示 */
  0xD5, 0x80,         /* 时钟分频 */
  0xA8, 0x3F,         /* 多路复用率 64 */
  0xD3, 0x00,         /* 显示偏移 0 */
  0x40,               /* 起始行 0 */
#if (OLED_USE_SH1106 == 1)
  0xAD, 0x8B,         /* SH1106：内部 DC-DC 开（SSD1306 上这条会黑屏） */
#else
  0x8D, 0x14,         /* SSD1306：电荷泵开（漏这条必然黑屏） */
  0x20, 0x02,         /* SSD1306：页寻址模式 */
#endif
  0xA1,               /* 段重映射 */
  0xC8,               /* COM 反向扫描 */
  0xDA, 0x12,         /* COM 硬件配置 */
  0x81, 0xFF,         /* 对比度最大，排除亮度设置过低 */
  0xD9, 0xF1,         /* 预充电周期 */
  0xDB, 0x30,         /* VCOMH = 0.83×VCC；0x40 超出手册范围，部分屏偏暗 */
  0xA4,               /* 显示跟随显存 */
  0xA6,               /* 正常显示 */
  0xAF,               /* 开显示 */
};

/**
  * @brief 扫描 I2C 总线上的 OLED（0x3C / 0x3D）
  * @retval 1 = 找到，0 = 没有任何应答
  */
uint8_t OLED_Scan(void)
{
  static const uint8_t cand[2] = {OLED_ADDR_PRIMARY, OLED_ADDR_ALT};
  uint8_t i;

  for (i = 0; i < 2U; i++)
  {
    if (HAL_I2C_IsDeviceReady(&hi2c1, (uint16_t)(cand[i] << 1), 3U, 20U) == HAL_OK)
    {
      s_addr7 = cand[i];
      s_addr8 = (uint16_t)(cand[i] << 1);
      return 1U;
    }
  }
  return 0U;
}

/**
  * @brief  初始化 OLED
  * @retval 1 = 成功；0 = 总线上没有应答（先查接线/上拉/供电）
  */
uint8_t OLED_Init(void)
{
  uint8_t i;

  s_err = 0U;

  HAL_Delay(300);                      /* 等模块上电稳定：SSD1306 电荷泵冷启动
                                          需要几百毫秒，100 ms 常不够，表现为 I2C 有应答但屏不亮 */

  if (OLED_Scan() == 0U)
  {
    return 0U;                         /* 关键：无应答直接返回，交给上层打印排查提示 */
  }

  for (i = 0; i < (uint8_t)sizeof(s_init_cmds); i++)
  {
    OLED_WriteCmd(s_init_cmds[i]);
  }

  HAL_Delay(100);                      /* 等升压稳定再写显存 */
  OLED_WriteCmd(0xAF);                 /* 再发一次开显示，防止冷启动时该命令丢失 */
  OLED_Clear();

  return (s_err == 0U) ? 1U : 0U;
}

/* 整屏点亮：硬件自检，能亮说明供电、升压、I2C 全部正常 */
void OLED_TestAllOn(void)
{
  uint8_t ones[16];
  uint8_t page;
  uint8_t col;
  uint8_t i;

  for (i = 0; i < 16U; i++)
  {
    ones[i] = 0xFFU;
  }

  for (page = 0; page < OLED_PAGES; page++)
  {
    OLED_SetCursor(page, 0);
    for (col = 0; col < OLED_WIDTH; col += 16U)
    {
      OLED_WriteData(ones, 16);
    }
  }
}

void OLED_Clear(void)
{
  uint8_t zero[16] = {0};
  uint8_t page;
  uint8_t col;

  for (page = 0; page < OLED_PAGES; page++)
  {
    OLED_SetCursor(page, 0);
    for (col = 0; col < OLED_WIDTH; col += 16U)
    {
      OLED_WriteData(zero, 16);
    }
  }
}

/* 清除一整页 */
static void OLED_ClearLine(uint8_t page)
{
  uint8_t zero[16] = {0};
  uint8_t col;

  if (page >= OLED_PAGES)
  {
    return;
  }

  OLED_SetCursor(page, 0);
  for (col = 0; col < OLED_WIDTH; col += 16U)
  {
    OLED_WriteData(zero, 16);
  }
}

void OLED_ShowChar(uint8_t x, uint8_t page, char ch)
{
  uint16_t idx;   /* 字库偏移最大 94*16=1504，必须用 16 位 */

  if ((x + OLED_CHAR_WIDTH > OLED_WIDTH) || (page + OLED_CHAR_PAGES > OLED_PAGES))
  {
    return;
  }
  if ((ch < ' ') || (ch > '~'))
  {
    ch = ' ';
  }

  idx = (uint16_t)(ch - ' ') * 16U;

  OLED_SetCursor(page, x);
  OLED_WriteData(&F8X16[idx], 8);
  OLED_SetCursor(page + 1U, x);
  OLED_WriteData(&F8X16[idx + 8U], 8);
}

void OLED_ShowString(uint8_t x, uint8_t page, const char *str)
{
  while ((*str != '\0') && (x + OLED_CHAR_WIDTH <= OLED_WIDTH))
  {
    OLED_ShowChar(x, page, *str);
    x = (uint8_t)(x + OLED_CHAR_WIDTH);
    str++;
  }
}

/* 把无符号整数转成字符串（避免依赖库函数的浮点/格式化开销） */
static uint8_t UIntToStr(uint32_t v, char *out)
{
  uint8_t  n = 0;
  char     tmp[10];
  uint8_t  i;

  if (v == 0)
  {
    out[0] = '0';
    out[1] = '\0';
    return 1;
  }

  while ((v > 0) && (n < 10U))
  {
    tmp[n++] = (char)('0' + (v % 10U));
    v /= 10U;
  }

  for (i = 0; i < n; i++)
  {
    out[i] = tmp[n - 1U - i];
  }
  out[n] = '\0';
  return n;
}

/* 按行刷新整屏：4 行、每行 8x16 字体 */
void OLED_RefreshAll(int16_t temp_x10, uint16_t humi, uint16_t lux, uint8_t mode, uint8_t alarm)
{
  char line[24];
  uint32_t t;
  uint8_t  n;

  /* 第 1 行：标题 */
  OLED_ClearLine(0);
  OLED_ClearLine(1);     /* 8x16 字模占 2 页，两页都要清 */
  OLED_ShowString(0, 0, "ENV MONITOR");

  /* 第 2 行：温度与湿度，温度带一位小数 */
  OLED_ClearLine(2);
  OLED_ClearLine(3);     /* 8x16 字模占 2 页，两页都要清 */
  t = (temp_x10 < 0) ? (uint32_t)(-temp_x10) : (uint32_t)temp_x10;

  /* 先拼成 "27.0C" 这样一整串再输出：小数点要紧跟整数部分，
     不能按固定列坐标画点，否则整数只有两位时会多出一个空格。 */
  n = 0;
  if (temp_x10 < 0)
  {
    line[n++] = '-';
  }
  n += UIntToStr(t / 10U, &line[n]);
  line[n++] = '.';
  n += UIntToStr(t % 10U, &line[n]);
  line[n++] = 'C';
  line[n] = '\0';

  OLED_ShowString(0, 2, "T:");
  OLED_ShowString(16, 2, line);
  UIntToStr(humi, line);
  OLED_ShowString(72, 2, "H:");
  OLED_ShowString(88, 2, line);
  OLED_ShowString(112, 2, "%");

  /* 第 3 行：光照强度 */
  OLED_ClearLine(4);
  OLED_ClearLine(5);     /* 8x16 字模占 2 页，两页都要清 */
  UIntToStr(lux, line);
  OLED_ShowString(0, 4, "LUX:");
  OLED_ShowString(32, 4, line);

  /* 第 4 行：显示模式与报警状态 */
  OLED_ClearLine(6);
  OLED_ClearLine(7);     /* 8x16 字模占 2 页，两页都要清 */
  UIntToStr(mode, line);
  OLED_ShowString(0, 6, "MODE:");
  OLED_ShowString(40, 6, line);
  OLED_ShowString(72, 6, alarm ? "ALARM!" : "NORMAL");
}

/* 供上层打印用：实际命中的 7 位地址与累计 I2C 失败次数 */
uint8_t  OLED_GetAddr(void)  { return s_addr7; }
uint32_t OLED_GetErrors(void){ return s_err; }
