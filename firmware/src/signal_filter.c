/**
 * @file    signal_filter.c
 * @brief   数字信号滤波器实现
 * @note    包含移动平均、IIR带通/陷波、基线漂移去除、峰值检测
 */

#include "signal_filter.h"
#include "config.h"
#include <math.h>
#include <string.h>

/* 滤波器实例 (内部使用) */
static MovingAvgFilter_t s_ma_filter;
static BiquadFilter_t    s_bp_filter_low;    /* 带通: 低通部分 */
static BiquadFilter_t    s_bp_filter_high;   /* 带通: 高通部分 */
static BiquadFilter_t    s_notch_filter;      /* 50Hz 陷波 */

/* 圆周率 */
#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

/* ============================================================
 *  移动平均滤波器 (Moving Average Filter)
 * ============================================================ */

/**
 * @brief  初始化移动平均滤波器
 */
void MovingAvg_Init(MovingAvgFilter_t *filter)
{
    if (filter == (void *)0) return;

    memset(filter->buffer, 0, sizeof(filter->buffer));
    filter->index = 0;
    filter->count = 0;
    filter->sum = 0.0f;
}

/**
 * @brief  移动平均滤波 - 处理单个采样点
 *         y[n] = (x[n] + x[n-1] + ... + x[n-N+1]) / N
 */
float MovingAvg_Process(MovingAvgFilter_t *filter, float input)
{
    float oldest;
    float output;

    if (filter == (void *)0) return input;

    /* 如果缓冲区已满, 减去最旧的值 */
    if (filter->count >= MA_FILTER_SIZE) {
        oldest = filter->buffer[filter->index];
    } else {
        oldest = 0.0f;
        filter->count++;
    }

    /* 写入新值 */
    filter->sum = filter->sum - oldest + input;
    filter->buffer[filter->index] = input;

    /* 更新索引 (环形缓冲) */
    filter->index++;
    if (filter->index >= MA_FILTER_SIZE) {
        filter->index = 0;
    }

    /* 计算平均值 */
    output = filter->sum / (float)filter->count;

    return output;
}

/* ============================================================
 *  IIR 二阶节 (Biquad) 滤波器
 *  传递函数: H(z) = (b0 + b1*z^-1 + b2*z^-2) / (1 + a1*z^-1 + a2*z^-2)
 * ============================================================ */

/**
 * @brief  初始化 IIR 带通滤波器
 *         使用双二阶 (biquad) 级联实现:
 *         高通 Butterworth (fc = low_freq) + 低通 Butterworth (fc = high_freq)
 *
 * 设计方法: 双线性变换法 (Bilinear Transform)
 */
void BandpassFilter_Init(BiquadFilter_t *filter, float low_freq,
                         float high_freq, float sample_rate)
{
    /* 此函数初始化为直通滤波器 (全通), 实际使用时分别初始化高通和低通 */
    if (filter == (void *)0) return;

    filter->b[0] = 1.0f;
    filter->b[1] = 0.0f;
    filter->b[2] = 0.0f;
    filter->a[0] = 1.0f;
    filter->a[1] = 0.0f;
    filter->a[2] = 0.0f;

    BiquadFilter_Reset(filter);
}

/**
 * @brief  初始化高通 Butterworth 滤波器 (二阶)
 *         截止频率 = low_freq, 用于去除基线漂移 (0.5Hz 以下)
 */
static void HighpassButterworth_Init(BiquadFilter_t *filter, float fc, float fs)
{
    float wc, K, K2, sqrt2_K, denom;

    if (filter == (void *)0) return;

    /* 预畸变角频率 (双线性变换) */
    wc = 2.0f * M_PI * fc / fs;
    K  = 1.0f / tanf(wc / 2.0f);
    K2 = K * K;
    sqrt2_K = 1.414213562f * K;  /* sqrt(2) * K */

    denom = 1.0f + sqrt2_K + K2;

    /* 二阶 Butterworth 高通系数 */
    filter->b[0] = K2 / denom;
    filter->b[1] = -2.0f * K2 / denom;
    filter->b[2] = K2 / denom;
    filter->a[0] = 1.0f;
    filter->a[1] = 2.0f * (1.0f - K2) / denom;
    filter->a[2] = (1.0f - sqrt2_K + K2) / denom;

    BiquadFilter_Reset(filter);
}

/**
 * @brief  初始化低通 Butterworth 滤波器 (二阶)
 *         截止频率 = high_freq, 用于限制脉搏波带宽 (5Hz 以上滤除)
 */
static void LowpassButterworth_Init(BiquadFilter_t *filter, float fc, float fs)
{
    float wc, K, K2, sqrt2_K, denom;

    if (filter == (void *)0) return;

    wc = 2.0f * M_PI * fc / fs;
    K  = 1.0f / tanf(wc / 2.0f);
    K2 = K * K;
    sqrt2_K = 1.414213562f * K;

    denom = 1.0f + sqrt2_K + K2;

    /* 二阶 Butterworth 低通系数 */
    filter->b[0] = 1.0f / denom;
    filter->b[1] = 2.0f / denom;
    filter->b[2] = 1.0f / denom;
    filter->a[0] = 1.0f;
    filter->a[1] = 2.0f * (1.0f - K2) / denom;
    filter->a[2] = (1.0f - sqrt2_K + K2) / denom;

    BiquadFilter_Reset(filter);
}

/**
 * @brief  IIR 滤波器处理单个采样
 *
 * 直接 II 型转置结构 (Direct Form II Transposed):
 *   y[n] = b0*x[n] + b1*x[n-1] + b2*x[n-2] - a1*y[n-1] - a2*y[n-2]
 */
float BiquadFilter_Process(BiquadFilter_t *filter, float input)
{
    float output;

    if (filter == (void *)0) return input;

    /* 移位输入历史 */
    filter->x[2] = filter->x[1];
    filter->x[1] = filter->x[0];
    filter->x[0] = input;

    /* 移位输出历史 */
    filter->y[2] = filter->y[1];
    filter->y[1] = filter->y[0];

    /* 计算输出 */
    output = (filter->b[0] * filter->x[0] +
              filter->b[1] * filter->x[1] +
              filter->b[2] * filter->x[2] -
              filter->a[1] * filter->y[1] -
              filter->a[2] * filter->y[2]) / filter->a[0];

    filter->y[0] = output;

    return output;
}

/**
 * @brief  复位滤波器状态 (清除历史值)
 */
void BiquadFilter_Reset(BiquadFilter_t *filter)
{
    if (filter == (void *)0) return;

    filter->x[0] = filter->x[1] = filter->x[2] = 0.0f;
    filter->y[0] = filter->y[1] = filter->y[2] = 0.0f;
}

/* ============================================================
 *  50Hz 陷波滤波器 (Notch Filter)
 *  用于去除工频电源干扰
 * ============================================================ */

/**
 * @brief  初始化 50Hz IIR 陷波滤波器
 *
 * 传递函数:
 *   H(z) = (1 - 2*cos(w0)*z^-1 + z^-2) / (1 - 2*r*cos(w0)*z^-1 + r^2*z^-2)
 *
 * 其中:
 *   w0 = 2*pi*f0/fs  (归一化角频率)
 *   r = 1 - pi*BW/fs  (极点半径, 控制带宽)
 *   BW = f0/Q          (带宽)
 */
void NotchFilter_Init(BiquadFilter_t *filter, float notch_freq,
                      float Q, float sample_rate)
{
    float w0, r, bw;

    if (filter == (void *)0) return;

    w0 = 2.0f * M_PI * notch_freq / sample_rate;
    bw = notch_freq / Q;
    r  = 1.0f - M_PI * bw / sample_rate;

    /* 限制 r 的范围确保稳定性 */
    if (r > 0.999f) r = 0.999f;
    if (r < 0.9f)   r = 0.9f;

    /* 陷波滤波器系数 */
    filter->b[0] = 1.0f;
    filter->b[1] = -2.0f * cosf(w0);
    filter->b[2] = 1.0f;
    filter->a[0] = 1.0f;
    filter->a[1] = -2.0f * r * cosf(w0);
    filter->a[2] = r * r;

    BiquadFilter_Reset(filter);
}

/* ============================================================
 *  基线漂移去除 (Baseline Wander Removal)
 * ============================================================ */

/**
 * @brief  基线漂移估计和去除
 *         使用滑动窗口中值/均值估计基线, 然后从原信号中减去
 *
 * @param  signal: 输入信号 (就地处理, 输出替换输入)
 * @param  baseline: 基线估计输出 (可以为 NULL, 则不输出基线)
 * @param  length: 数据长度
 * @param  window: 滑动窗口大小 (应远大于脉搏波周期)
 */
void BaselineRemoval(const float *signal, float *baseline,
                     uint16_t length, uint16_t window)
{
    uint16_t i, j;
    int16_t  half_win;
    float    sum;
    uint16_t count;
    float    base_val;

    if (signal == (void *)0 || length == 0) return;
    if (window == 0) window = BASELINE_WINDOW;

    half_win = (int16_t)(window / 2);

    for (i = 0; i < length; i++) {
        /* 计算窗口内的均值作为基线估计 */
        sum = 0.0f;
        count = 0;

        for (j = 0; j < window; j++) {
            int16_t idx = (int16_t)i + j - half_win;
            if (idx >= 0 && idx < (int16_t)length) {
                sum += signal[idx];
                count++;
            }
        }

        base_val = (count > 0) ? (sum / (float)count) : 0.0f;

        /* 保存基线估计 */
        if (baseline != (void *)0) {
            baseline[i] = base_val;
        }
    }
}

/* ============================================================
 *  滤波器初始化 (全部)
 * ============================================================ */

/**
 * @brief  初始化所有数字滤波器
 */
void Filter_Init(void)
{
    float fs = (float)SAMPLE_RATE_HZ;

    /* 移动平均滤波器 */
    MovingAvg_Init(&s_ma_filter);

    /* 带通滤波器: 高通 (0.5Hz) + 低通 (5Hz) */
    HighpassButterworth_Init(&s_bp_filter_high, BP_FILTER_LOW_CUTOFF, fs);
    LowpassButterworth_Init(&s_bp_filter_low, BP_FILTER_HIGH_CUTOFF, fs);

    /* 50Hz 陷波滤波器 */
    NotchFilter_Init(&s_notch_filter, NOTCH_FREQ, NOTCH_Q, fs);
}

/**
 * @brief  完整信号处理链 - 对整段信号执行全部滤波
 *
 * 处理顺序:
 * 1. 移动平均 (去毛刺)
 * 2. 带通滤波 (0.5-5Hz, 提取脉搏波)
 * 3. 50Hz 陷波 (去工频干扰)
 * 4. 基线漂移去除
 */
void Filter_ProcessChain(const float *raw_signal, float *filtered,
                         uint16_t length)
{
    uint16_t i;
    float temp[512];  /* 临时缓冲区 (根据实际最大长度调整) */
    float baseline[512];

    if (raw_signal == (void *)0 || filtered == (void *)0 || length == 0) {
        return;
    }

    /* 限制最大长度 */
    if (length > 512) length = 512;

    /* 重新初始化滤波器 (确保状态干净) */
    Filter_Init();

    /* 第1步: 移动平均滤波 */
    for (i = 0; i < length; i++) {
        temp[i] = MovingAvg_Process(&s_ma_filter, raw_signal[i]);
    }

    /* 第2步: 带通滤波 (先高通去基线, 再低通去高频) */
    for (i = 0; i < length; i++) {
        temp[i] = BiquadFilter_Process(&s_bp_filter_high, temp[i]);
    }
    for (i = 0; i < length; i++) {
        temp[i] = BiquadFilter_Process(&s_bp_filter_low, temp[i]);
    }

    /* 第3步: 50Hz 陷波滤波 */
    for (i = 0; i < length; i++) {
        temp[i] = BiquadFilter_Process(&s_notch_filter, temp[i]);
    }

    /* 第4步: 基线漂移去除 */
    BaselineRemoval(temp, baseline, length, BASELINE_WINDOW);
    for (i = 0; i < length; i++) {
        filtered[i] = temp[i] - baseline[i];
    }
}

/* ============================================================
 *  峰值检测算法 (Peak Detection)
 * ============================================================ */

/**
 * @brief  自适应阈值峰值检测
 *
 * 算法步骤:
 * 1. 计算信号的自适应阈值 (基于移动 RMS)
 * 2. 寻找超过阈值的局部极大值点
 * 3. 施加最小峰值间距约束 (避免重复检测)
 * 4. 记录峰值的位置、幅度和对应的袖带压力
 *
 * @param  signal: 滤波后的脉搏波信号
 * @param  pressures: 对应的袖带压力值
 * @param  length: 数据长度
 * @param  result: 检测结果输出
 * @return 0: 成功, 非0: 错误
 */
uint8_t PeakDetection(const float *signal, const float *pressures,
                      uint16_t length, PeakResult_t *result)
{
    uint16_t i;
    float threshold;
    float max_val, rms_sum;
    uint16_t min_distance;
    uint16_t last_peak_idx;
    float abs_val;

    if (signal == (void *)0 || result == (void *)0 || length < 10) {
        return 1;
    }

    result->peak_count = 0;

    /* 计算信号 RMS 作为自适应阈值基准 */
    rms_sum = 0.0f;
    max_val = 0.0f;
    for (i = 0; i < length; i++) {
        abs_val = (signal[i] >= 0.0f) ? signal[i] : -signal[i];
        rms_sum += signal[i] * signal[i];
        if (abs_val > max_val) {
            max_val = abs_val;
        }
    }
    rms_sum = sqrtf(rms_sum / (float)length);

    /* 自适应阈值: RMS 的 60% (经验值) */
    threshold = rms_sum * 0.6f;

    /* 最小峰值间距: 对应最高心率 200bpm */
    /* 60/200 * SAMPLE_RATE_HZ = 24 个采样点 */
    min_distance = (uint16_t)(60.0f / (float)PULSE_MAX_BPM * (float)SAMPLE_RATE_HZ);
    if (min_distance < 4) min_distance = 4;

    last_peak_idx = 0xFFFF;

    /* 扫描信号寻找峰值 */
    for (i = 2; i < length - 2; i++) {
        /* 局部极大值判定: 当前点大于前后两个相邻点 */
        if (signal[i] > signal[i - 1] &&
            signal[i] > signal[i - 2] &&
            signal[i] > signal[i + 1] &&
            signal[i] > signal[i + 2]) {

            /* 幅度必须超过阈值 */
            if (signal[i] > threshold) {

                /* 检查最小间距约束 */
                if (last_peak_idx != 0xFFFF &&
                    (i - last_peak_idx) < min_distance) {
                    /* 间距太小, 保留较大的峰值 */
                    if (signal[i] > result->peak_values[result->peak_count - 1]) {
                        result->peak_indices[result->peak_count - 1] = i;
                        result->peak_values[result->peak_count - 1] = signal[i];
                        if (pressures != (void *)0) {
                            result->peak_pressures[result->peak_count - 1] = pressures[i];
                        }
                    }
                    continue;
                }

                /* 记录峰值 */
                if (result->peak_count < 64) {
                    result->peak_indices[result->peak_count] = i;
                    result->peak_values[result->peak_count] = signal[i];
                    if (pressures != (void *)0) {
                        result->peak_pressures[result->peak_count] = pressures[i];
                    }
                    result->peak_count++;
                    last_peak_idx = i;
                }
            }
        }
    }

    return (result->peak_count >= 3) ? 0 : 2;  /* 至少需要 3 个有效峰值 */
}

/* ============================================================
 *  脉搏波包络分析 (Pulse Wave Envelope Analysis)
 * ============================================================ */

/**
 * @brief  基于峰值包络线的血压判定
 *
 * 示波法原理:
 * 1. 找出所有脉搏波的幅度, 构成包络线
 * 2. 包络线最大值对应的压力 = MAP (平均动脉压)
 * 3. SBP: 包络线上升沿, 幅度 = max_amp * SBP_RATIO 的压力点
 * 4. DBP: 包络线下降沿, 幅度 = max_amp * DBP_RATIO 的压力点
 * 5. 脉率: 根据相邻峰值的时间间隔计算
 */
uint8_t PulseWaveAnalysis(const PeakResult_t *peaks,
                          PulseAnalysis_t *result)
{
    uint16_t i, max_idx;
    float max_amp;
    float sbp_threshold, dbp_threshold;
    uint16_t sbp_idx, dbp_idx;
    float dt;

    if (peaks == (void *)0 || result == (void *)0) return 1;
    if (peaks->peak_count < 3) return 2;

    memset(result, 0, sizeof(PulseAnalysis_t));
    result->peaks = *peaks;  /* 复制峰值数据 */

    /* 找最大幅度及其对应压力 (MAP) */
    max_amp = 0.0f;
    max_idx = 0;
    for (i = 0; i < peaks->peak_count; i++) {
        if (peaks->peak_values[i] > max_amp) {
            max_amp = peaks->peak_values[i];
            max_idx = i;
        }
    }

    result->max_amplitude = max_amp;
    result->max_amp_pressure = peaks->peak_pressures[max_idx];

    /* 计算 SBP 和 DBP 的幅度阈值 */
    sbp_threshold = max_amp * SBP_RATIO;
    dbp_threshold = max_amp * DBP_RATIO;

    /* 在包络线上升段找 SBP (从低压到高压方向, 找第一个超过阈值的点) */
    sbp_idx = 0;
    for (i = 0; i < max_idx; i++) {
        if (peaks->peak_values[i] >= sbp_threshold) {
            sbp_idx = i;
            break;
        }
    }

    /* 在包络线下降段找 DBP (从 MAP 向低压方向, 找最后一个超过阈值的点) */
    dbp_idx = peaks->peak_count - 1;
    for (i = peaks->peak_count - 1; i > max_idx; i--) {
        if (peaks->peak_values[i] >= dbp_threshold) {
            dbp_idx = i;
            break;
        }
    }

    /* 线性插值获取更精确的压力值 */
    if (sbp_idx > 0 && sbp_idx < peaks->peak_count) {
        float ratio = (sbp_threshold - peaks->peak_values[sbp_idx - 1]) /
                      (peaks->peak_values[sbp_idx] - peaks->peak_values[sbp_idx - 1] + 0.001f);
        result->envelope_sbp = peaks->peak_pressures[sbp_idx - 1] +
            ratio * (peaks->peak_pressures[sbp_idx] - peaks->peak_pressures[sbp_idx - 1]);
    } else {
        result->envelope_sbp = peaks->peak_pressures[sbp_idx];
    }

    if (dbp_idx < peaks->peak_count - 1) {
        float ratio = (dbp_threshold - peaks->peak_values[dbp_idx + 1]) /
                      (peaks->peak_values[dbp_idx] - peaks->peak_values[dbp_idx + 1] + 0.001f);
        result->envelope_dbp = peaks->peak_pressures[dbp_idx + 1] +
            ratio * (peaks->peak_pressures[dbp_idx] - peaks->peak_pressures[dbp_idx + 1]);
    } else {
        result->envelope_dbp = peaks->peak_pressures[dbp_idx];
    }

    /* 计算脉率 (基于峰值间时间间隔) */
    if (peaks->peak_count >= 2) {
        float total_intervals = 0.0f;
        uint16_t interval_count = 0;

        for (i = 1; i < peaks->peak_count; i++) {
            dt = (float)(peaks->peak_indices[i] - peaks->peak_indices[i - 1]) /
                 (float)SAMPLE_RATE_HZ;
            total_intervals += dt;
            interval_count++;
        }

        if (interval_count > 0 && total_intervals > 0.0f) {
            float avg_interval = total_intervals / (float)interval_count;
            result->pulse_rate_bpm = 60.0f / avg_interval;
        }
    }

    /* 验证结果合理性 */
    result->valid = 1;
    if (result->envelope_sbp < BP_MIN_MMHG || result->envelope_sbp > BP_MAX_MMHG) {
        result->valid = 0;
    }
    if (result->envelope_dbp < BP_MIN_MMHG || result->envelope_dbp > BP_MAX_MMHG) {
        result->valid = 0;
    }
    if (result->envelope_dbp >= result->envelope_sbp) {
        result->valid = 0;
    }
    if (result->pulse_rate_bpm < PULSE_MIN_BPM || result->pulse_rate_bpm > PULSE_MAX_BPM) {
        result->valid = 0;
    }

    return result->valid ? 0 : 3;
}
