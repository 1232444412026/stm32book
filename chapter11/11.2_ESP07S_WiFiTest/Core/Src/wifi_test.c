/**
  ******************************************************************************
  * @file    wifi_test.c
  * @brief   ESP-07S AT 指令单项测试
  *
  * 串口分配（与第 11 章主工程一致）：
  *   USART2 PA2/PA3 -> 板载 ST-Link 虚拟串口，用于 printf
  *   USART1 PA9/PA10 -> ESP-07S，用于 AT 指令
  *
  * 设计说明：
  *   - USART1 用单字节中断接收，进环形缓冲区，测试工具越简单越可靠；
  *   - 每条指令等待期望字符串或 ERROR/FAIL，超时即判失败；
  *   - 模块返回的每个字节都转发到 USART2，方便直接看到 AT 应答。
  ******************************************************************************
  */
#include "wifi_test.h"
#include "usart.h"
#include <stdio.h>
#include <string.h>

#define RING_SIZE   512U
#define RESP_SIZE   512U

static volatile uint8_t  s_ring[RING_SIZE];
static volatile uint16_t s_head = 0U;
static volatile uint16_t s_tail = 0U;

static uint8_t  s_rx_byte;              /* 单字节中断接收暂存 */
static char     s_resp[RESP_SIZE];      /* 最近一次指令的完整应答 */
static uint16_t s_resp_len = 0U;
static uint8_t  s_fail = 0U;

/* ---------------- 环形缓冲区 ---------------- */

static void Ring_Push(uint8_t b)
{
    uint16_t next = (uint16_t)((s_head + 1U) % RING_SIZE);
    if (next != s_tail)                 /* 满了就丢弃最新字节 */
    {
        s_ring[s_head] = b;
        s_head = next;
    }
}

static uint8_t Ring_Pop(uint8_t *b)
{
    if (s_head == s_tail)
    {
        return 0U;
    }
    *b = s_ring[s_tail];
    s_tail = (uint16_t)((s_tail + 1U) % RING_SIZE);
    return 1U;
}

/* ---------------- 接收中断 ---------------- */

void WIFI_Test_Init(void)
{
    HAL_UART_Receive_IT(&huart1, &s_rx_byte, 1U);
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART1)
    {
        Ring_Push(s_rx_byte);
        HAL_UART_Receive_IT(&huart1, &s_rx_byte, 1U);   /* 必须重新挂载 */
    }
}

/* ---------------- 应答等待 ---------------- */

/* 在 timeout 内等待 expect 出现；收到 ERROR/FAIL 立即返回 0 */
static uint8_t ESP_WaitFor(const char *expect, uint32_t timeout)
{
    uint32_t start = HAL_GetTick();
    uint8_t  b;

    s_resp_len = 0U;
    s_resp[0] = '\0';

    while ((HAL_GetTick() - start) < timeout)
    {
        while (Ring_Pop(&b) != 0U)
        {
            printf("%c", (char)b);                  /* 转发到调试串口 */

            if (s_resp_len < (RESP_SIZE - 1U))
            {
                s_resp[s_resp_len] = (char)b;
                s_resp_len++;
                s_resp[s_resp_len] = '\0';
            }

            if (strstr(s_resp, expect) != NULL)
            {
                return 1U;
            }
            if (strstr(s_resp, "ERROR") != NULL || strstr(s_resp, "FAIL") != NULL)
            {
                return 0U;
            }
        }
    }
    return 0U;
}

/* 发送一条 AT 指令（自动补 \r\n）并等待应答 */
static uint8_t ESP_Cmd(const char *cmd, const char *expect, uint32_t timeout)
{
    printf("\r\n>> %s\r\n", cmd);
    HAL_UART_Transmit(&huart1, (uint8_t *)cmd, (uint16_t)strlen(cmd), 1000U);
    HAL_UART_Transmit(&huart1, (uint8_t *)"\r\n", 2U, 100U);
    return ESP_WaitFor(expect, timeout);
}

static void Print_Result(const char *name, uint8_t ok)
{
    printf("[%s]  %s\r\n", name, (ok != 0U) ? "PASS" : "FAIL");
    if (ok == 0U)
    {
        s_fail++;
    }
}

/* ---------------- 测试主流程 ---------------- */

void WIFI_Test_RunAll(void)
{
    uint8_t ok;
    uint8_t wifi_ok = 0U;

    s_fail = 0U;

    printf("\r\n===== ESP-07S WiFi Test Begin =====\r\n");

    /* 1) 模块在线 */
    ok = ESP_Cmd("AT", "OK", 1000U);
    Print_Result("AT", ok);
    if (ok == 0U)
    {
        printf("\r\n模块无应答，按顺序检查：\r\n");
        printf("  1. 3.3V 供电是否独立（峰值 300mA）\r\n");
        printf("  2. EN 是否接 3.3V，GND 是否共地\r\n");
        printf("  3. PA9(MCU TX)->ESP RX，PA10(MCU RX)<-ESP TX\r\n");
        printf("  4. 模块波特率是否为 115200\r\n");
        return;
    }

    /* 2) 固件版本 */
    ok = ESP_Cmd("AT+GMR", "OK", 2000U);
    Print_Result("AT+GMR", ok);
    printf("---- 模块版本信息 ----\r\n%s\r\n", s_resp);

    /* 3) Station 模式 */
    ok = ESP_Cmd("AT+CWMODE=1", "OK", 2000U);
    Print_Result("AT+CWMODE=1", ok);

    /* 4) 连接热点（耗时最长，超时给 20s） */
    ok = ESP_Cmd("AT+CWJAP=\"" WIFI_SSID "\",\"" WIFI_PASS "\"", "OK", 20000U);
    Print_Result("AT+CWJAP", ok);
    wifi_ok = ok;

    if (wifi_ok == 0U)
    {
        printf("\r\n联网失败，先修改 wifi_test.h 中的：\r\n");
        printf("  #define WIFI_SSID \"你的热点名\"\r\n");
        printf("  #define WIFI_PASS \"你的密码\"\r\n");
        printf("注意模块只支持 2.4GHz 热点。\r\n");
    }

    /* 5) 查看 IP */
    if (wifi_ok != 0U)
    {
        ok = ESP_Cmd("AT+CIFSR", "OK", 2000U);
        Print_Result("AT+CIFSR", ok);
        printf("---- IP 信息 ----\r\n%s\r\n", s_resp);

        /* 6) 外网联通性 */
        ok = ESP_Cmd("AT+PING=\"" WIFI_PING_HOST "\"", "OK", 6000U);
        Print_Result("AT+PING", ok);
    }

    printf("\r\n===== 结果: %s（失败 %u 项）=====\r\n",
           (s_fail == 0U) ? "ALL PASS" : "FAIL", (unsigned)s_fail);

    if (s_fail == 0U)
    {
        printf("LD2 常灭，WiFi 模块工作正常。\r\n");
    }
    else
    {
        printf("LD2 每 200ms 闪烁，表示存在失败项；按 B1 可重测。\r\n");
    }
}

/* 空闲时把模块主动上报的内容转发到调试口 */
void WIFI_Bridge_Poll(void)
{
    uint8_t b;

    while (Ring_Pop(&b) != 0U)
    {
        printf("%c", (char)b);
    }
}

uint8_t WIFI_Test_GetFailCount(void)
{
    return s_fail;
}
