/**
 * @file    sensor.c
 * @brief   压力传感器驱动实现 (HX710B ADC + MPS20N0040D)
 * @note    通过 GPIO 位操作模拟 HX710B 的串行通信协议
 */

#include "sensor.h"
#include "config.h"
#include "stm32f10x_conf.h"

/* 内部变量 */
static int32_t s_zero_offset = 0;   /* 零点偏移校准值 */

/**
 * @brief  初始化传感器 GPIO 引脚
 *         PA0 = HX710B DOUT (输入, 上拉)
 *         PA1 = HX710B SCK  (推挽输出)
 */
void Sensor_Init(void)
{
    /* 配置 PA0 为浮空输入 (HX710B DOUT) */
    /* CRL[3:0] = MODE=00, CNF=01 (浮空输入) */
    GPIOA->CRL &= ~(0x0FUL << (HX710B_DOUT_PIN * 4));
    GPIOA->CRL |=  ((GPIO_CNF_FLOATING << 2) | GPIO_MODE_INPUT) << (HX710B_DOUT_PIN * 4);

    /* 配置 PA1 为推挽输出 50MHz (HX710B SCK) */
    GPIOA->CRL &= ~(0x0FUL << (HX710B_SCK_PIN * 4));
    GPIOA->CRL |=  ((GPIO_CNF_PP << 2) | GPIO_MODE_OUT_50MHZ) << (HX710B_SCK_PIN * 4);

    /* SCK 默认低电平 */
    GPIO_PIN_CLR(GPIOA, HX710B_SCK_PIN);

    /* 等待 HX710B 上电稳定 (最少 100ms) */
    delay_ms(100);

    /* 执行一次零点校准 */
    Sensor_CalibrateZero();
}

/**
 * @brief  检查 HX710B 数据就绪信号
 *         DOUT 线低电平表示数据就绪
 */
uint8_t Sensor_IsDataReady(void)
{
    /* DOUT 低电平 = 数据就绪 */
    return (GPIO_PIN_READ(GPIOA, HX710B_DOUT_PIN) == 0) ? 1 : 0;
}

/**
 * @brief  从 HX710B 读取 24 位 ADC 数据
 * @param  mode: 增益/通道选择模式
 * @return 24 位有符号 ADC 原始值
 *
 * HX710B 读取时序:
 * 1. 等待 DOUT 变低 (数据就绪)
 * 2. 发送 24 个 SCK 脉冲读取数据 (MSB first)
 * 3. 额外发送 mode 个脉冲选择下次转换模式
 * 4. DOUT 变高表示转换中
 */
int32_t Sensor_ReadRaw(HX710B_Mode_t mode)
{
    int32_t value = 0;
    uint32_t timeout;
    uint8_t i;
    uint8_t pulses;

    /* 等待数据就绪 (DOUT 变低), 超时 200ms */
    timeout = 200000;  /* 粗略延时计数 */
    while (!Sensor_IsDataReady()) {
        if (--timeout == 0) {
            return 0;  /* 超时返回 0 */
        }
        delay_us(1);
    }

    /* 读取 24 位数据 (MSB first) */
    for (i = 0; i < 24; i++) {
        /* SCK 上升沿 */
        GPIO_PIN_SET(GPIOA, HX710B_SCK_PIN);
        delay_us(1);

        /* 在 SCK 高电平期间读取 DOUT */
        value <<= 1;
        if (GPIO_PIN_READ(GPIOA, HX710B_DOUT_PIN)) {
            value |= 1;
        }

        /* SCK 下降沿 */
        GPIO_PIN_CLR(GPIOA, HX710B_SCK_PIN);
        delay_us(1);
    }

    /* 额外脉冲选择下次转换模式 */
    /* mode=0: 1个脉冲 (128x gain), mode=2: 2个脉冲 (32x), mode=3: 3个脉冲 (64x) */
    pulses = (uint8_t)mode + 1;
    for (i = 0; i < pulses; i++) {
        GPIO_PIN_SET(GPIOA, HX710B_SCK_PIN);
        delay_us(1);
        GPIO_PIN_CLR(GPIOA, HX710B_SCK_PIN);
        delay_us(1);
    }

    /* 24 位有符号数扩展为 32 位 */
    if (value & 0x800000) {
        value |= (int32_t)0xFF000000;  /* 符号扩展 */
    }

    return value;
}

/**
 * @brief  获取完整传感器数据 (原始值 + 压力转换)
 */
uint8_t Sensor_GetData(SensorData_t *data)
{
    if (data == (void *)0) {
        return 1;  /* 空指针错误 */
    }

    /* 读取 ADC 原始值 */
    data->raw_value = Sensor_ReadRaw(HX710B_MODE_GAIN128);

    /* 转换为压力值 */
    data->pressure_mmhg = Sensor_RawToPressure(data->raw_value);

    /* mmHg 转 kPa (1 mmHg = 0.133322 kPa) */
    data->pressure_kpa = data->pressure_mmhg * 0.133322f;

    /* 温度值暂设为默认 (后续加入温度传感器) */
    data->temperature = 25.0f;

    /* 判断数据有效性 */
    data->valid = (data->pressure_mmhg >= 0.0f &&
                   data->pressure_mmhg <= (float)INFLATION_MAX) ? 1 : 0;

    return 0;
}

/**
 * @brief  零点校准 - 在无压力状态下多次读取取平均
 */
void Sensor_CalibrateZero(void)
{
    int32_t sum = 0;
    uint8_t i;
    const uint8_t cal_samples = 10;

    /* 等待传感器稳定 */
    delay_ms(200);

    /* 多次读取取平均 */
    for (i = 0; i < cal_samples; i++) {
        sum += Sensor_ReadRaw(HX710B_MODE_GAIN128);
        delay_ms(50);  /* HX710B 80Hz 输出率, 12.5ms/次, 50ms 保证有新数据 */
    }

    s_zero_offset = sum / cal_samples;
}

/**
 * @brief  获取零点偏移值
 */
int32_t Sensor_GetZeroOffset(void)
{
    return s_zero_offset;
}

/**
 * @brief  设置零点偏移值 (用于从 EEPROM 恢复校准值)
 */
void Sensor_SetZeroOffset(int32_t offset)
{
    s_zero_offset = offset;
}

/**
 * @brief  ADC 原始值转压力 (mmHg)
 *
 * 转换公式:
 *   pressure = (raw - offset) * scale_factor
 *
 * 其中 scale_factor 通过已知压力标定点计算:
 *   已知 MPS20N0040D 量程 40kPa = 300mmHg
 *   HX710B 24位 ADC, Vref = 4.3V, Gain = 128
 *   传感器灵敏度 ≈ 0.125 mV/kPa
 */
float Sensor_RawToPressure(int32_t raw)
{
    int32_t compensated;
    float pressure;

    /* 减去零点偏移 */
    compensated = raw - s_zero_offset;

    /* 应用缩放因子转换为 mmHg */
    pressure = (float)compensated * PRESSURE_SCALE_FACTOR + PRESSURE_OFFSET;

    /* 限制有效范围 */
    if (pressure < 0.0f) {
        pressure = 0.0f;
    }
    if (pressure > (float)INFLATION_MAX) {
        pressure = (float)INFLATION_MAX;
    }

    return pressure;
}

/**
 * @brief  温度补偿 (预留实现)
 * @note   实际应用中需要根据温度传感器数据建立补偿模型
 *         当前为简单的线性补偿占位实现
 */
int32_t Sensor_TemperatureCompensate(int32_t raw, float temperature)
{
    /*
     * 温度补偿模型 (待标定):
     * compensated = raw - K * (temperature - T_ref)
     *
     * K: 温度系数 (counts/°C), 需要通过实验确定
     * T_ref: 参考温度, 通常为 25°C
     */
    const float K_comp = 0.0f;      /* 温度系数 (待标定, 暂为 0) */
    const float T_ref  = 25.0f;     /* 参考温度 */

    float compensation = K_comp * (temperature - T_ref);
    return raw - (int32_t)compensation;
}

/**
 * @brief  多次读取取平均, 提高测量稳定性
 */
int32_t Sensor_ReadAverage(uint8_t samples)
{
    int32_t sum = 0;
    uint8_t i;

    if (samples == 0) samples = 1;

    for (i = 0; i < samples; i++) {
        sum += Sensor_ReadRaw(HX710B_MODE_GAIN128);
        delay_ms(15);  /* 等待新的转换结果 */
    }

    return sum / samples;
}
