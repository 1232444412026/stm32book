# Arm Cortex-M3 嵌入式系统 · AI辅助编程实践（HAL库版）配套代码

《Arm Cortex-M3嵌入式系统：AI辅助编程实践（HAL库版）》第 2～11 章配套工程源码，
基于 **NUCLEO-F103RB**（STM32F103RBT6，Arm Cortex-M3，72 MHz）。

在线实验平台（可仿真、可连真机一键烧录）：https://37lge4fi48mq8n8nu7k.traesite.cn

## 目录结构

```
chapter2/   开发环境搭建与第一个工程
chapter3/   GPIO（LED、按键消抖、状态机、蜂鸣器）
chapter4/   中断与 EXTI（外部中断、优先级嵌套）
chapter5/   定时器与 PWM（定时中断、呼吸灯、输入捕获）
chapter6/   串行通信（printf 重定向、串口命令控制）
chapter7/   ADC（电位器采样、内部温度传感器）
chapter8/   I2C / SPI（SSD1306 OLED、AT45DB041E Flash）
chapter9/   DMA（ADC 扫描、UART 空闲中断、SPI、内存搬运）
chapter10/  TRAE AI 全流程开发示例
chapter11/  综合项目：智能环境监测站（裸机 + FreeRTOS）
```

每个工程都是完整的 STM32CubeMX 工程，克隆后无需补文件即可直接编译：

```
<工程目录>/
├── Src/, Inc/               用户代码（main.c、外设初始化、自定义驱动）
├── Drivers/                 CMSIS 与 STM32F1xx_HAL_Driver 完整源码
├── MDK-ARM/*.uvprojx        Keil MDK 工程文件
├── *.ioc                    STM32CubeMX 工程配置
└── MDK-ARM/<target>/*.hex   已编译固件（部分工程）
```

> 为控制仓库体积，仅排除了三类非源码内容：编译中间产物（`Objects/`、`Listings/`、
> `RTE/`、`DebugConfig/`）、CMSIS DSP 预编译库（`*.lib` / `*.a`，本教材未使用）、
> 以及配图/视频/CHM 文档。**所有 `.c` / `.h` / `.s` 源码与工程配置均已入库。**

## 快速开始

### 1. 编译

用 **Keil MDK-Arm 5.x**（需安装 STM32F1 Device Pack）打开
`MDK-ARM/*.uvprojx`，按 `F7` 编译。

如需重新生成工程，也可用 STM32CubeMX 打开 `.ioc` 后点击 `Project → Generate Code`。

> 使用 `printf` 的工程请在 `Options → Target` 勾选 **Use MicroLIB**，否则程序会卡在半主机。

### 2. 烧录

- **网页一键烧录**：打开上面的在线实验平台 → 进入对应实验 → 「上机烧录」→ 选择
  `NODE_F103RB` 磁盘，浏览器会把固件直接写入开发板。
- **拖拽**：把 `MDK-ARM/<target>/*.hex`（或转换后的 `.bin`）拖到 `NODE_F103RB` 磁盘。
- **STM32CubeProgrammer**：连接 ST-Link，打开 HEX，点击 Download。
- **Keil**：配置 ST-Link Debugger 后按 `F8`。

## 工程清单

| 章节 | 工程 | 说明 |
|---|---|---|
| 2 | `2_1_PA5_Blink` | 第一个程序：LD2 闪烁 |
| 2 | `2_2_PC13_USART1` | 按键 + 串口打印 |
| 3 | `3_1_LD2_Blink_2Hz` | 定时节拍 2Hz 闪烁 |
| 3 | `3_2_LED_Flow` | 四路流水灯 |
| 3 | `3_3_Key_Debounce` | 按键软件消抖 |
| 3 | `3_4_Key_FSM_Timer` | 长按/短按状态机 |
| 3 | `3_5_Buzzer_PB0` | 蜂鸣器驱动 |
| 4 | `4.6_EXTI_CubeMX` | CubeMX 配置外部中断 |
| 4 | `4.9.1_EXTI_LED_Toggle` | B1 外部中断翻转 LD2 |
| 4 | `4.9.2_EXTI_TIM2_USART1` | TIM2 与 EXTI 优先级嵌套 |
| 5 | `5_5_1_TIM2_MS_Tick_LD2` | TIM2 定时中断 |
| 5 | `5.6_Breath_LED` | TIM3 PWM 呼吸灯 |
| 5 | `5.7.3_TIM3_InputCapture` | 输入捕获测频 |
| 6 | `631/usart` | printf 重定向 |
| 6 | `6.4_UART_IT_Cmd_LD2` | 串口命令控制 LED |
| 7 | `7.5` | ADC 采集电位器电压 |
| 7 | `7.6` | 内部温度传感器 |
| 8 | `8.3` | I2C SSD1306 OLED |
| 8 | `8.6` | SPI AT45DB041E Flash |
| 8 | `8.7.1` / `8.7.2` | AI 辅助生成 I2C / SPI 驱动 |
| 9 | `9.3.1` | ADC 多通道 DMA |
| 9 | `9.3.2` | UART DMA + IDLE 不定长 |
| 9 | `9.3.3` | SPI DMA 读取 Flash |
| 9 | `9.3.4` | 内存到内存 DMA |
| 10 | `10.1.2` ~ `10.1.4` | AI 辅助开发示例 |
| 11 | `11.2_EnvMonitor_Bare` | 环境监测站（裸机） |
| 11 | `11.3_EnvMonitor_RTOS` | 环境监测站（FreeRTOS） |
| 11 | `11.2_ESP07S_WiFiTest` / `11.2_OLED_I2CTest` | 分模块测试 |

## 硬件资源（NUCLEO-F103RB）

| 功能 | 引脚 |
|---|---|
| LD2 用户 LED | PA5 |
| B1 用户按键 | PC13（低有效） |
| 虚拟串口 VCP | USART1：PA9 / PA10 |
| TIM3_CH1 PWM | PA6 |
| I2C1 | PB8 / PB9 |
| SPI1 | PA5 / PA6 / PA7，CS = PA4 |
| ADC | PA0 ~ PA3（ADC1_IN0~IN3） |

## 说明

- 代码为教材配套教学示例，默认按 NUCLEO-F103RB 的引脚与时钟（HSE 8 MHz → PLL 72 MHz）配置。
- 若使用其他 F103 板卡，请先在 CubeMX 中重新配置时钟与引脚。
- 仓库中不含编译中间文件与个人 IDE 配置（见 `.gitignore`）。

## 许可

仅供教学与学习使用。转载或用于商业用途请联系作者。
