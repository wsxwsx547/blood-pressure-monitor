/**
 * @file    sensor.h
 * @brief   压力传感器驱动接口 (HX710B ADC + MPS20N0040D)
 */

#ifndef __SENSOR_H
#define __SENSOR_H

#include <stdint.h>

/* HX710B 读取模式 */
typedef enum {
    HX710B_MODE_GAIN128 = 0,   /* 128 倍增益, 通道 A */
    HX710B_MODE_GAIN32  = 2,   /* 32 倍增益, 通道 B */
    HX710B_MODE_GAIN64  = 3    /* 64 倍增益, 通道 A */
} HX710B_Mode_t;

/* 传感器数据结构 */
typedef struct {
    int32_t  raw_value;          /* ADC 原始值 (24位有符号) */
    float    pressure_mmhg;     /* 压力值 (mmHg) */
    float    pressure_kpa;      /* 压力值 (kPa) */
    float    temperature;       /* 温度补偿值 (预留) */
    uint8_t  valid;              /* 数据有效标志 */
} SensorData_t;

/**
 * @brief  初始化传感器相关 GPIO
 */
void Sensor_Init(void);

/**
 * @brief  读取 HX710B ADC 原始值
 * @param  mode: 增益模式
 * @return 24位 ADC 原始值 (有符号)
 */
int32_t Sensor_ReadRaw(HX710B_Mode_t mode);

/**
 * @brief  检查 HX710B 数据是否就绪
 * @return 1: 就绪, 0: 未就绪
 */
uint8_t Sensor_IsDataReady(void);

/**
 * @brief  获取完整的传感器数据
 * @param  data: 传感器数据指针
 * @return 0: 成功, 非0: 错误码
 */
uint8_t Sensor_GetData(SensorData_t *data);

/**
 * @brief  传感器零点校准
 * @note   在无压力状态下调用, 记录零点偏移
 */
void Sensor_CalibrateZero(void);

/**
 * @brief  获取当前零点偏移值
 * @return 零点偏移 (ADC counts)
 */
int32_t Sensor_GetZeroOffset(void);

/**
 * @brief  设置校准偏移值
 * @param  offset: 零点偏移值
 */
void Sensor_SetZeroOffset(int32_t offset);

/**
 * @brief  温度补偿 (预留接口)
 * @param  raw: 原始 ADC 值
 * @param  temperature: 温度值 (摄氏度)
 * @return 补偿后的 ADC 值
 */
int32_t Sensor_TemperatureCompensate(int32_t raw, float temperature);

/**
 * @brief  将 ADC 原始值转换为压力 (mmHg)
 * @param  raw: ADC 原始值
 * @return 压力值 (mmHg)
 */
float Sensor_RawToPressure(int32_t raw);

/**
 * @brief  多次读取取平均值, 提高精度
 * @param  samples: 采样次数
 * @return 平均后的 ADC 原始值
 */
int32_t Sensor_ReadAverage(uint8_t samples);

#endif /* __SENSOR_H */
