/**
  ******************************************************************************
  * @file    bsp_lpf.h
  * @brief   一阶低通滤波驱动（定点实现，适用于 ADC 采样值平滑）
  * @note    基于 NUCLEO-F103RB / STM32F103RBT6（Cortex-M3，无 FPU）
  ******************************************************************************
  */
#ifndef __BSP_LPF_H__
#define __BSP_LPF_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/* 系数 k 的取值范围：1~255
 * k=0   输出锁死（α=0，永不跟随输入）
 * k=256 相当于直通（α=1，等于不滤波），故上限取 255
 */
#define LPF_K_MIN    1U
#define LPF_K_MAX    255U

/* 一阶低通滤波器状态：每路 ADC 一个实例，可多路独立滤波 */
typedef struct
{
  int32_t  y;        /* 上一次滤波输出（整数码值） */
  uint16_t k;        /* 滤波系数，k/256 即 α，越小越平滑 */
  uint8_t  inited;   /* 首次调用标志：0=尚未初始化 */
} LPF_TypeDef;

/* 初始化滤波器：k 超出 1~255 时自动限幅，首次采样值作为初值 */
void LPF_Init(LPF_TypeDef *f, uint16_t k);

/* 一阶低通滤波更新：y(n) = y(n-1) + (k/256)·[x(n) - y(n-1)] */
int32_t LPF_Update(LPF_TypeDef *f, int32_t x);

#ifdef __cplusplus
}
#endif

#endif /* __BSP_LPF_H__ */
