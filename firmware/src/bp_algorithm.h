/**
 * @file    bp_algorithm.h
 * @brief   血压计算算法接口 (示波法)
 */

#ifndef __BP_ALGORITHM_H
#define __BP_ALGORITHM_H

#include <stdint.h>
#include "signal_filter.h"

/* 血压测量结果结构体 */
typedef struct {
    float systolic;          /* 收缩压 (mmHg) */
    float diastolic;         /* 舒张压 (mmHg) */
    float map;               /* 平均动脉压 (mmHg) */
    float pulse_rate;        /* 脉率 (bpm) */
    uint8_t valid;           /* 结果有效标志 */
    uint8_t error_code;      /* 错误码 */
} BPResult_t;

/* 测量过程中的采样数据缓冲区 */
typedef struct {
    float    raw_pressure[512];   /* 原始压力数据 */
    float    cuff_pressure[512];  /* 袖带压力 (趋势分量) */
    float    pulse_wave[512];     /* 脉搏波 (振荡分量) */
    uint16_t sample_count;        /* 已采样点数 */
    uint8_t  complete;            /* 采集完成标志 */
} MeasurementBuffer_t;

/**
 * @brief  初始化血压算法模块
 */
void BP_Algorithm_Init(void);

/**
 * @brief  执行完整的血压计算
 * @param  buffer: 测量数据缓冲区
 * @param  result: 计算结果输出
 * @return 0: 成功, 非0: 错误码
 */
uint8_t BP_Calculate(MeasurementBuffer_t *buffer, BPResult_t *result);

/**
 * @brief  分离袖带压力趋势分量和脉搏振荡分量
 * @param  raw: 原始压力信号
 * @param  trend: 输出的趋势分量 (袖带压力)
 * @param  oscillation: 输出的振荡分量 (脉搏波)
 * @param  length: 数据长度
 */
void BP_SeparateComponents(const float *raw, float *trend,
                           float *oscillation, uint16_t length);

/**
 * @brief  应用校准偏移
 * @param  result: 血压结果 (就地修改)
 */
void BP_ApplyCalibration(BPResult_t *result);

/**
 * @brief  结果合理性检查
 * @param  result: 血压结果
 * @return 1: 合理, 0: 不合理
 */
uint8_t BP_ValidateResult(const BPResult_t *result);

/**
 * @brief  计算脉压 (Pulse Pressure)
 * @param  sbp: 收缩压
 * @param  dbp: 舒张压
 * @return 脉压值
 */
float BP_PulsePressure(float sbp, float dbp);

/**
 * @brief  计算 MAP (基于 SBP 和 DBP 的经验公式)
 * @param  sbp: 收缩压
 * @param  dbp: 舒张压
 * @return MAP 值
 */
float BP_CalculateMAP(float sbp, float dbp);

#endif /* __BP_ALGORITHM_H */
