# STM32F103C8T6 引脚映射表

## 芯片引脚分配

STM32F103C8T6 采用 LQFP-48 封装, 共 48 个引脚。

| 引脚号 | 引脚名 | 功能分配 | 连接目标 | 方向 | 模式 |
|--------|--------|----------|----------|------|------|
| 10 | PA0 | HX710B_DOUT | HX710B 数据输出 | Input | 浮空输入 |
| 11 | PA1 | HX710B_SCK | HX710B 时钟输入 | Output | 推挽输出 |
| 12 | PA2 | PUMP_CTRL | 气泵 MOSFET 栅极 | Output | 推挽输出 |
| 13 | PA3 | VALVE_CTRL | 气阀 MOSFET 栅极 | Output | 推挽输出 |
| 14 | PA4 | (预留) | 备用 ADC 输入 | - | - |
| 15 | PA5 | (预留) | 备用 | - | - |
| 16 | PA6 | (预留) | 备用 | - | - |
| 17 | PA7 | (预留) | 备用 | - | - |
| 29 | PA8 | (预留) | 备用 | - | - |
| 30 | PA9 | USART1_TX | USB 串口模块 RX | Output | 复用推挽 |
| 31 | PA10 | USART1_RX | USB 串口模块 TX | Input | 浮空输入 |
| 32 | PA11 | (预留) | USB DM (预留) | - | - |
| 33 | PA12 | (预留) | USB DP (预留) | - | - |
| 34 | PA13 | SWDIO | ST-Link 调试 | - | - |
| 37 | PA14 | SWCLK | ST-Link 调试 | - | - |

| 18 | PB0 | BTN_START | 测量启动按键 | Input | 上拉输入 |
| 19 | PB1 | LED_STATUS | 状态 LED | Output | 推挽输出 |
| 20 | PB2 | BOOT1 | 启动模式 (GND) | - | - |
| 39 | PB3 | (预留) | 备用 | - | - |
| 40 | PB4 | (预留) | 备用 | - | - |
| 41 | PB5 | (预留) | 备用 | - | - |
| 42 | PB6 | I2C1_SCL | OLED SSD1306 SCL | Output | 复用开漏 |
| 43 | PB7 | I2C1_SDA | OLED SSD1306 SDA | I/O | 复用开漏 |

| 1 | VBATT | - | 电池电压 (备用) | - | - |
| 8 | VSSA | GND | 模拟地 | Power | - |
| 9 | VDDA | 3.3V | 模拟电源 | Power | - |
| 23 | VSS_1 | GND | 数字地 | Power | - |
| 24 | VDD_1 | 3.3V | 数字电源 | Power | - |
| 35 | VSS_2 | GND | 数字地 | Power | - |
| 36 | VDD_2 | 3.3V | 数字电源 | Power | - |
| 47 | VSS_3 | GND | 数字地 | Power | - |
| 48 | VDD_3 | 3.3V | 数字电源 | Power | - |

| 5 | NRST | 复位 | 100nF + 10K 上拉 | - | - |
| 6 | OSC_IN | HSE 晶振 | 8MHz 晶振 | - | - |
| 7 | OSC_OUT | HSE 晶振 | 8MHz 晶振 | - | - |

## 电源引脚汇总

| 电源域 | 电压 | 引脚 | 去耦电容 |
|--------|------|------|----------|
| VDD (数字) | 3.3V | 24, 36, 48 | 100nF x3 + 10uF x1 |
| VDDA (模拟) | 3.3V | 9 | 100nF x1 + 10uF x1 |
| VSS (数字地) | GND | 23, 35, 47 | - |
| VSSA (模拟地) | GND | 8 | - |

## 外设功能分配汇总

| 外设 | 功能 | 引脚 |
|------|------|------|
| GPIO (Input) | HX710B 数据读取 | PA0 |
| GPIO (Output) | HX710B 时钟 | PA1 |
| GPIO (Output) | 气泵控制 | PA2 |
| GPIO (Output) | 气阀控制 | PA3 |
| USART1 | PC 串口通信 | PA9 (TX), PA10 (RX) |
| I2C1 | OLED 显示 | PB6 (SCL), PB7 (SDA) |
| GPIO (Input) | 测量按键 | PB0 |
| GPIO (Output) | LED 指示灯 | PB1 |

## 注意事项

1. I2C 总线需要 4.7kΩ 上拉电阻到 3.3V
2. HX710B 的 DOUT 和 SCK 走线尽量短, 远离高频信号
3. 模拟电源 VDDA 和数字电源 VDD 建议分开供电, 通过磁珠连接
4. BOOT0 引脚接 GND (从 Flash 启动), BOOT1 (PB2) 接 GND
5. 复位引脚 NRST 需要 100nF 电容到 GND 和 10K 电阻到 VDD
