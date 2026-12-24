#include "main.h"

void HAL_MspInit(void)
{
    __HAL_RCC_AFIO_CLK_ENABLE();
    __HAL_RCC_PWR_CLK_ENABLE();

    /* ±£Áô SWD µ÷ÊÔ£¬¹Ø±Õ JTAG */
    __HAL_AFIO_REMAP_SWJ_NOJTAG();
}
