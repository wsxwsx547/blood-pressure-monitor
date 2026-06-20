/**
 * @file    signal_filter.h
 * @brief   数字信号滤波器接口定义
 * @note    包含移动平均、带通、陷波、基线漂移去除和峰值检测
 */

#ifndef __SIGNAL_FILTER_H
#define __SIGNAL_FILTER_H

#include <stdint.h>

/* ============================================================
 *  滤波器参数结构体
 * ============================================================ */

/* 移动平均滤波器状态 */
typedef struct {
    float buffer[MA_FILTER_SIZE];   /* 数据缓冲区 */
    uint8_t index;                   /* 当前写入位置 */
    uint8_t count;                   /* 已有数据计数 */
    float sum;                       /* 当前累加和 */
} MovingAvgFilter_t;

/* IIR 二阶节 (Biquad) 滤波器状态 */
typedef struct {
    float b[3];       /* 分子系数 b0, b1, b2 */
    float a[3];       /* 分母系数 a0, a1, a2 (a[0] 通常为 1) */
    float x[3];       /* 输入历史值 x[n], x[n-1], x[n-2] */
    float y[3];       /* 输出历史值 y[n], y[n-1], y[n-2] */
} BiquadFilter_t;

/* 峰值检测结果 */
typedef struct {
    uint16_t peak_indices[64];    /* 峰值位置索引数组 */
    float    peak_values[64];     /* 峰值幅度数组 */
    float    peak_pressures[64];  /* 峰值对应的袖带压力 (mmHg) */
    uint16_t peak_count;          /* 检测到的峰值数量 */
} PeakResult_t;

/* 完整的脉搏波分析结果 */
typedef struct {
    PeakResult_t peaks;           /* 峰值检测结果 */
    float    max_amplitude;       /* 最大脉搏波幅度 */
    float    max_amp_pressure;    /* 最大幅度对应的压力 (= MAP) */
    float    envelope_sbp;        /* 包络线判定的收缩压 */
    float    envelope_dbp;        /* 包络线判定的舒张压 */
    float    pulse_rate_bpm;      /* 脉率 (次/分钟) */
    uint8_t  valid;               /* 结果有效标志 */
} PulseAnalysis_t;

/* ============================================================
 *  函数声明
 * ============================================================ */

/**
 * @brief  初始化所有滤波器
 */
void Filter_Init(void);

/**
 * @brief  移动平均滤波 - 初始化
 */
void MovingAvg_Init(MovingAvgFilter_t *filter);

/**
 * @brief  移动平均滤波 - 处理单个采样
 * @param  filter: 滤波器状态指针
 * @param  input: 输入值
 * @return 滤波后的输出值
 */
float MovingAvg_Process(MovingAvgFilter_t *filter, float input);

/**
 * @brief  IIR 带通滤波器 - 初始化
 * @param  filter: 滤波器状态指针
 * @param  low_freq: 低截止频率 (Hz)
 * @param  high_freq: 高截止频率 (Hz)
 * @param  sample_rate: 采样率 (Hz)
 */
void BandpassFilter_Init(BiquadFilter_t *filter, float low_freq,
                         float high_freq, float sample_rate);

/**
 * @brief  IIR 滤波器 - 处理单个采样
 * @param  filter: 滤波器状态指针
 * @param  input: 输入值
 * @return 滤波后的输出值
 */
float BiquadFilter_Process(BiquadFilter_t *filter, float input);

/**
 * @brief  IIR 滤波器 - 复位状态
 */
void BiquadFilter_Reset(BiquadFilter_t *filter);

/**
 * @brief  50Hz 陷波滤波器 - 初始化
 */
void NotchFilter_Init(BiquadFilter_t *filter, float notch_freq,
                      float Q, float sample_rate);

/**
 * @brief  基线漂移去除
 * @param  signal: 信号数组
 * @param  baseline: 基线估计输出
 * @param  length: 数据长度
 * @param  window: 滑动窗口大小
 */
void BaselineRemoval(const float *signal, float *baseline,
                     uint16_t length, uint16_t window);

/**
 * @brief  对信号执行完整的滤波处理链
 * @param  raw_signal: 原始信号数组
 * @param  filtered: 滤波后输出数组
 * @param  length: 数据长度
 */
void Filter_ProcessChain(const float *raw_signal, float *filtered,
                         uint16_t length);

/**
 * @brief  峰值检测算法
 * @param  signal: 滤波后的脉搏波信号
 * @param  pressures: 对应的袖带压力数组
 * @param  length: 数据长度
 * @param  result: 峰值检测结果
 * @return 0: 成功, 非0: 错误
 */
uint8_t PeakDetection(const float *signal, const float *pressures,
                      uint16_t length, PeakResult_t *result);

/**
 * @brief  脉搏波包络分析
 * @param  peaks: 峰值检测结果
 * @param  result: 脉搏波分析结果
 * @return 0: 成功, 非0: 错误
 */
uint8_t PulseWaveAnalysis(const PeakResult_t *peaks,
                          PulseAnalysis_t *result);

#endif /* __SIGNAL_FILTER_H */
