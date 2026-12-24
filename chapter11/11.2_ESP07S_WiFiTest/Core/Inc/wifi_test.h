#ifndef __WIFI_TEST_H
#define __WIFI_TEST_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

/* ===== 使用前修改这两项：2.4GHz 热点的名称与密码 ===== */
#define WIFI_SSID        "Pura 80"
#define WIFI_PASS        "987987987"

/* 联通性测试目标，可改为 "www.baidu.com" */
#define WIFI_PING_HOST   "www.baidu.com"

void    WIFI_Test_Init(void);        /* 启动 USART2 单字节中断接收 */
void    WIFI_Test_RunAll(void);      /* 依次执行 AT / 版本 / 联网 / IP / PING */
void    WIFI_Bridge_Poll(void);      /* 空闲时把模块输出转发到调试串口 */
uint8_t WIFI_Test_GetFailCount(void);

#ifdef __cplusplus
}
#endif

#endif
