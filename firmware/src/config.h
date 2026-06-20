/**
 * @file    config.h
 * @brief   系统配置文件 - 引脚定义、校准常数、滤波器参数
 * @note    所有硬件相关配置集中在此文件中
 */

#ifndef __CONFIG_H
#define __CONFIG_H

/* ============================================================
 *  系统时钟配置 (System Clock Configuration)
 * ============================================================ */
#define SYS_CLOCK_FREQ        72000000U   /* 72MHz 主频 */
#define HSE_FREQ              8000000U    /* 8MHz 外部高速晶振 */
#define PLL_MULTIPLIER        9           /* PLL 倍频系数: 8MHz * 9 = 72MHz */

/* ============================================================
 *  GPIO 引脚定义 (Pin Definitions)
 * ============================================================ */

/* HX710B ADC 接口引脚 */
#define HX710B_DOUT_PIN       0           /* PA0 - 数据输出 */
#define HX710B_DOUT_PORT      GPIOA_BASE
#define HX710B_SCK_PIN        1           /* PA1 - 时钟输入 */
#define HX710B_SCK_PORT       GPIOA_BASE

/* 气泵和气阀控制引脚 */
#define PUMP_CTRL_PIN         2           /* PA2 - 气泵控制 (高电平开启) */
#define PUMP_CTRL_PORT        GPIOA_BASE
#define VALVE_CTRL_PIN        3           /* PA3 - 气阀控制 (高电平放气) */
#define VALVE_CTRL_PORT       GPIOA_BASE

/* UART 通信引脚 */
#define UART_TX_PIN           9           /* PA9 - USART1_TX */
#define UART_TX_PORT          GPIOA_BASE
#define UART_RX_PIN           10          /* PA10 - USART1_RX */
#define UART_RX_PORT          GPIOA_BASE

/* I2C 通信引脚 (OLED 显示) */
#define I2C_SCL_PIN           6           /* PB6 - I2C1_SCL */
#define I2C_SCL_PORT          GPIOB_BASE
#define I2C_SDA_PIN           7           /* PB7 - I2C1_SDA */
#define I2C_SDA_PORT          GPIOB_BASE

/* 按键引脚 */
#define BTN_START_PIN         0           /* PB0 - 测量启动按键 */
#define BTN_START_PORT        GPIOB_BASE

/* LED 指示灯 */
#define LED_STATUS_PIN        1           /* PB1 - 状态指示灯 */
#define LED_STATUS_PORT       GPIOB_BASE

/* ============================================================
 *  压力传感器参数 (Pressure Sensor Parameters)
 * ============================================================ */

/* MPS20N0040D 压力传感器参数 */
#define SENSOR_MAX_PRESSURE   40.0f       /* 最大量程 40kPa */
#define SENSOR_SENSITIVITY    0.125f      /* 灵敏度 mV/kPa (典型值) */
#define SENSOR_OFFSET_VOLTAGE 0.0f        /* 零偏电压 (需校准) */

/* HX710B ADC 参数 */
#define HX710B_GAIN           128         /* PGA 增益 */
#define HX710B_BITS           24          /* ADC 位数 */
#define HX710B_MAX_VALUE      ((1L << 23) - 1)   /* 最大正数值 */
#define HX710B_VREF           4.3f        /* 参考电压 (V) */

/* 压力转换参数 */
/* 将 ADC 原始值转换为 mmHg */
#define PRESSURE_SCALE_FACTOR 0.00294f    /* 校准系数 (mmHg/count) */
#define PRESSURE_OFFSET       0.0f        /* 零点偏移 (需校准) */

/* ============================================================
 *  血压测量参数 (BP Measurement Parameters)
 * ============================================================ */

/* 充气目标压力 (mmHg) */
#define INFLATION_TARGET      180         /* 默认充气目标压力 */
#define INFLATION_MAX         250         /* 最大安全压力 */
#define INFLATION_STEP        5           /* 充气步进压力 */

/* 放气速率 */
#define DEFLATION_RATE        3           /* 放气速率 mmHg/s */

/* 测量超时 (秒) */
#define MEASUREMENT_TIMEOUT   60          /* 单次测量最大时间 */

/* ============================================================
 *  血压计算校准参数 (BP Algorithm Calibration)
 * ============================================================ */

/* 示波法系数 - 这些值需要通过实验校准确定 */
#define SBP_RATIO             0.55f       /* 收缩压振幅比 */
#define DBP_RATIO             0.85f       /* 舒张压振幅比 */
#define MAP_RATIO             1.0f        /* MAP 对应最大振幅 */

/* 校准偏移量 (通过校准流程确定) */
#define CAL_OFFSET_SBP        0           /* 收缩压校准偏移 (mmHg) */
#define CAL_OFFSET_DBP        0           /* 舒张压校准偏移 (mmHg) */

/* 脉搏率范围 */
#define PULSE_MIN_BPM         40          /* 最低心率 */
#define PULSE_MAX_BPM         200         /* 最高心率 */

/* 血压有效范围 */
#define BP_MIN_MMHG           20          /* 最低有效血压 */
#define BP_MAX_MMHG           280         /* 最高有效血压 */

/* ============================================================
 *  数字滤波器参数 (Digital Filter Parameters)
 * ============================================================ */

/* 采样率 */
#define SAMPLE_RATE_HZ        80          /* ADC 采样率 (Hz) */

/* 移动平均滤波器 */
#define MA_FILTER_SIZE        5           /* 移动平均窗口大小 */

/* 带通滤波器参数 (IIR 二阶节) */
/* 通带: 0.5Hz - 5Hz (脉搏波频率范围) */
#define BP_FILTER_LOW_CUTOFF  0.5f        /* 低截止频率 (Hz) */
#define BP_FILTER_HIGH_CUTOFF 5.0f        /* 高截止频率 (Hz) */

/* 50Hz 陷波滤波器 */
#define NOTCH_FREQ            50.0f       /* 陷波频率 (Hz) */
#define NOTCH_Q               30.0f       /* 品质因数 */

/* 基线漂移去除 */
#define BASELINE_WINDOW       50          /* 基线估计窗口大小 */

/* ============================================================
 *  显示参数 (Display Parameters)
 * ============================================================ */

/* SSD1306 OLED 参数 */
#define OLED_I2C_ADDR         0x3C        /* I2C 地址 (7位) */
#define OLED_WIDTH            128         /* 显示宽度 (像素) */
#define OLED_HEIGHT           64          /* 显示高度 (像素) */
#define OLED_PAGES            (OLED_HEIGHT / 8)  /* 页数 */

/* I2C 通信参数 */
#define I2C_CLOCK_SPEED       400000      /* I2C 时钟频率 400kHz */

/* ============================================================
 *  UART 通信参数 (UART Parameters)
 * ============================================================ */

#define UART_BAUDRATE         115200      /* 波特率 */
#define UART_DATA_FORMAT_MSG  "SBP:%d,DBP:%d,MAP:%d,PR:%d\n"

/* ============================================================
 *  定时器参数 (Timer Parameters)
 * ============================================================ */

/* TIM2 用于采样定时 */
#define TIMER_SAMPLE_PERIOD   (SYS_CLOCK_FREQ / SAMPLE_RATE_HZ)

/* ============================================================
 *  系统状态定义 (System State Definitions)
 * ============================================================ */

typedef enum {
    STATE_IDLE = 0,           /* 空闲状态，等待按键 */
    STATE_INFLATING,          /* 充气中 */
    STATE_MEASURING,          /* 测量中 (放气采样) */
    STATE_PROCESSING,         /* 数据处理中 */
    STATE_DISPLAY_RESULT,     /* 显示结果 */
    STATE_ERROR               /* 错误状态 */
} SystemState_t;

/* 错误码定义 */
typedef enum {
    ERR_NONE = 0,
    ERR_SENSOR_TIMEOUT,       /* 传感器读取超时 */
    ERR_SENSOR_NOISE,         /* 传感器噪声过大 */
    ERR_INFLATION_FAIL,       /* 充气失败 */
    ERR_NO_PULSE,             /* 未检测到脉搏 */
    ERR_OVERRANGE,            /* 测量值超范围 */
    ERR_TIMEOUT               /* 测量超时 */
} ErrorCode_t;

#endif /* __CONFIG_H */
