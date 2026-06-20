# 医用血压自测系统 / Medical Blood Pressure Monitoring System

基于 STM32F103C8T6 微控制器的医用级电子血压计设计与实现。

A microcontroller-based oscillometric blood pressure monitor designed for medical-grade accuracy (±3 mmHg).

---

## 项目概述 / Project Overview

本项目实现了一套完整的电子血压测量系统，采用**示波法（Oscillometric Method）**进行无创血压测量。系统以 STM32F103C8T6 为核心控制器，配合高精度压力传感器和 24 位 ADC，实现对人体收缩压（SBP）、舒张压（DBP）和脉率（PR）的准确测量。

**核心特性：**
- 24 位高精度 ADC（HX710B）采集压力信号
- 多级数字信号处理：移动平均、带通滤波、基线漂移去除、50Hz 陷波
- 示波法血压计算算法，精度目标 ±3 mmHg
- OLED 显示屏实时显示测量结果和波形
- UART/USB 数据导出，支持 PC 端 Python 分析
- 双电源供电：USB 5V / 3.7V 锂电池

---

## System Architecture

```
┌─────────────────────────────────────────────────────────────────┐
│                     医用血压自测系统                              │
│              Medical Blood Pressure Monitor                      │
├─────────────────────────────────────────────────────────────────┤
│                                                                  │
│  ┌──────────┐    ┌──────────┐    ┌──────────┐    ┌──────────┐  │
│  │ 气泵/气阀 │───▶│ 袖带压力  │───▶│ MPS20N00 │───▶│  HX710B  │  │
│  │ Pump/Valve│    │  Cuff    │    │ 压力传感器│    │ 24bit ADC│  │
│  └──────────┘    └──────────┘    └──────────┘    └────┬─────┘  │
│                                                        │         │
│                                                        ▼         │
│  ┌──────────┐    ┌──────────┐    ┌──────────────────────────┐   │
│  │ SSD1306  │◀───│ STM32F103│◀───│   信号处理 Signal Chain   │   │
│  │ OLED I2C │    │  C8T6    │    │  HW Filter → ADC →       │   │
│  │ Display  │    │  MCU     │    │  Digital Filter → BP Alg │   │
│  └──────────┘    └────┬─────┘    └──────────────────────────┘   │
│                       │                                          │
│              ┌────────┴────────┐                                 │
│              │                 │                                 │
│              ▼                 ▼                                 │
│       ┌──────────┐     ┌──────────┐                             │
│       │ UART/USB │     │ 电源管理  │                             │
│       │ PC通信   │     │ Power Mgmt│                             │
│       └──────────┘     │ USB/LiBat│                             │
│                        └──────────┘                             │
└─────────────────────────────────────────────────────────────────┘
```

---

## Hardware Block Diagram

```
                    ┌─────────────────────┐
                    │    Power Supply      │
  USB 5V ──────────▶│  AMS1117-3.3        │──▶ 3.3V MCU/Display
                    │  TP4056 (Li-Bat)    │
  Li-Bat ──────────▶│  Boost Converter    │──▶ 5V Pump
                    └─────────────────────┘

                    ┌─────────────────────┐
  Cuff Pressure ───▶│  MPS20N0040D        │
                    │  (Pressure Sensor)  │
                    │        │             │
                    │        ▼             │
                    │  RC Low-Pass Filter  │
                    │  (fc ≈ 10Hz)        │
                    │        │             │
                    │        ▼             │
                    │  HX710B (24-bit ADC)│──▶ PA0 (DOUT)
                    │                     │    PA1 (SCK)
                    └─────────────────────┘

                    ┌─────────────────────┐
                    │  STM32F103C8T6      │
                    │                     │
                    │  PA0  ◀── HX710B DOUT
                    │  PA1  ──▶ HX710B SCK
                    │  PA2  ──▶ Pump MOSFET
                    │  PA3  ──▶ Valve MOSFET
                    │  PA9  ──▶ UART TX
                    │  PA10 ◀── UART RX
                    │  PB6  ──▶ I2C1 SCL
                    │  PB7  ◀─▶ I2C1 SDA
                    │  PB0  ◀── Button (Start)
                    └─────────────────────┘

                    ┌─────────────────────┐
                    │  SSD1306 OLED       │
                    │  0.96" 128x64 I2C   │
                    │  SCL ◀── PB6        │
                    │  SDA ◀─▶ PB7        │
                    │  Address: 0x3C      │
                    └─────────────────────┘
```

---

## Signal Processing Pipeline / 信号处理流程

血压测量的信号处理是系统精度的关键。完整的处理链路如下：

```
原始信号 (Raw Signal)
    │
    ▼
┌─────────────────────┐
│ 1. 硬件 RC 低通滤波  │  截止频率 ~10Hz，去除高频噪声
│    HW Low-Pass Filter│
└─────────┬───────────┘
          │
          ▼
┌─────────────────────┐
│ 2. 24-bit ADC 采样   │  HX710B，采样率 80Hz
│    24-bit Sampling   │
└─────────┬───────────┘
          │
          ▼
┌─────────────────────┐
│ 3. 移动平均滤波       │  窗口大小 5，平滑毛刺
│    Moving Average    │
└─────────┬───────────┘
          │
          ▼
┌─────────────────────┐
│ 4. 带通滤波 (IIR)    │  0.5Hz - 5Hz，提取脉搏波
│    Bandpass Filter   │
└─────────┬───────────┘
          │
          ▼
┌─────────────────────┐
│ 5. 50Hz 陷波滤波     │  去除工频干扰
│    50Hz Notch Filter │
└─────────┬───────────┘
          │
          ▼
┌─────────────────────┐
│ 6. 基线漂移去除       │  多项式拟合减除
│    Baseline Removal  │
└─────────┬───────────┘
          │
          ▼
┌─────────────────────┐
│ 7. 峰值检测           │  自适应阈值，检测脉搏脉冲
│    Peak Detection    │
└─────────┬───────────┘
          │
          ▼
┌─────────────────────┐
│ 8. 示波法计算         │  包络分析 → SBP/DBP/MAP
│    Oscillometric Alg │
└─────────────────────┘
```

---

## Build Instructions / 编译说明

### 固件编译 (Firmware)

**方式一：Keil5 (推荐)**
1. 使用 Keil uVision5 打开 `firmware/bp_monitor.uvprojx`
2. 选择目标芯片 STM32F103C8T6
3. 编译 (F7) 并下载 (F8) 到开发板

**方式二：ARM GCC Makefile**
```bash
cd firmware
make clean
make all
# 使用 ST-Link 烧录
make flash
```

### Python 数据分析
```bash
cd analysis
pip install -r requirements.txt
python bp_signal_analysis.py
python data_processing.py
```

### 硬件测试
```bash
cd test
pip install -r requirements.txt
python test_hardware.py --port COM3
```

---

## Usage / 使用说明

1. **开机**：连接 USB 电源或安装锂电池，按下电源键
2. **佩戴袖带**：将袖带绑在上臂，确保传感器位置正确
3. **开始测量**：按下测量按键（PB0），系统自动充气
4. **等待结果**：约 30-45 秒后，OLED 显示收缩压/舒张压/脉率
5. **数据导出**：通过 USB 连接 PC，使用 Python 脚本分析历史数据

**测量注意事项：**
- 测量前静坐 5 分钟
- 袖带与心脏保持同一水平
- 测量过程中保持安静，不要移动手臂
- 连续测量间隔至少 1-2 分钟

---

## Sample Data Analysis / 示例数据分析

`analysis/sample_data/sample_bp_data.csv` 包含一组模拟的完整血压测量数据（约 500 个采样点），覆盖以下阶段：

| 阶段 | 描述 | 压力范围 |
|------|------|----------|
| 充气期 (Inflation) | 气泵充气，压力线性上升 | 0 → 180 mmHg |
| 恒压期 (Hold) | 维持高压，阻断血流 | ~180 mmHg |
| 放气期 (Deflation) | 缓慢放气，采集脉搏波 | 180 → 0 mmHg |

**典型分析结果：**
- 收缩压 (SBP): ~120 mmHg
- 舒张压 (DBP): ~80 mmHg
- 平均动脉压 (MAP): ~93 mmHg
- 脉率 (PR): ~72 bpm

运行 `bp_signal_analysis.py` 将生成：
- `raw_signal.png` - 原始压力信号
- `filtered_signal.png` - 滤波后信号与峰值标注
- `oscillation_envelope.png` - 脉搏波包络与血压判定

---

## Project Structure / 项目结构

```
blood-pressure-monitor/
├── firmware/                  # 固件源码
│   ├── src/
│   │   ├── main.c            # 主程序
│   │   ├── config.h          # 引脚和参数配置
│   │   ├── stm32f10x_conf.h  # STM32 寄存器定义
│   │   ├── sensor.c/h        # 压力传感器驱动
│   │   ├── signal_filter.c/h # 数字信号处理
│   │   ├── bp_algorithm.c/h  # 血压计算算法
│   │   └── display.c/h       # OLED 显示驱动
│   └── Makefile              # ARM GCC 编译脚本
├── analysis/                  # Python 数据分析
│   ├── bp_signal_analysis.py  # 血压信号分析主脚本
│   ├── data_processing.py     # 数据处理工具
│   ├── sample_data/           # 示例数据
│   └── requirements.txt
├── test/                      # 测试脚本
│   ├── test_hardware.py       # 硬件测试
│   └── requirements.txt
├── hardware/                  # 硬件文档
│   ├── bom.csv                # 物料清单
│   ├── pin_mapping.md         # 引脚映射
│   └── schematic_notes.md     # 电路说明
├── docs/                      # 设计文档
│   └── design_doc.md          # 设计说明书
├── README.md
└── .gitignore
```

---

## License / 许可证

本项目采用 MIT 许可证。详见 [LICENSE](LICENSE) 文件。

```
MIT License

Copyright (c) 2024 Blood Pressure Monitor Project

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

---

## 免责声明 / Disclaimer

> **本项目仅供学习和研究目的。** 作为医疗设备使用前，必须经过专业医疗器械认证（如 NMPA/FDA/CE）和临床验证。请勿将未经认证的设备用于临床诊断。
>
> **This project is for educational and research purposes only.** Before use as a medical device, professional medical device certification (NMPA/FDA/CE) and clinical validation are required. Do not use uncertified devices for clinical diagnosis.
