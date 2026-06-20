/**
 * @file    bp_algorithm.c
 * @brief   血压计算算法实现 (示波法 Oscillometric Method)
 *
 * 示波法原理:
 * - 袖带缓慢放气过程中, 动脉血管壁的搏动会在袖带压力上叠加微小的振荡
 * - 这些振荡的幅度随袖带压力变化形成一个包络线 (钟形曲线)
 * - 包络线最大幅度对应的压力 ≈ 平均动脉压 (MAP)
 * - 收缩压和舒张压通过包络线的特定比例点来确定
 */

#include "bp_algorithm.h"
#include "config.h"
#include <math.h>
#include <string.h>

/* 内部辅助函数 */
static float lowpass_simple(const float *input, float *output,
                            uint16_t length, uint8_t window);

/**
 * @brief  初始化血压算法模块
 */
void BP_Algorithm_Init(void)
{
    /* 初始化信号滤波器 */
    Filter_Init();
}

/**
 * @brief  简单的低通平滑滤波 (用于分离趋势分量)
 *         使用大窗口的移动平均来估计缓慢变化的袖带压力
 */
static float lowpass_simple(const float *input, float *output,
                            uint16_t length, uint8_t window)
{
    uint16_t i, j;
    int16_t  half_w;
    float    sum;
    uint16_t count;

    half_w = (int16_t)(window / 2);

    for (i = 0; i < length; i++) {
        sum = 0.0f;
        count = 0;
        for (j = 0; j < window; j++) {
            int16_t idx = (int16_t)i + j - half_w;
            if (idx >= 0 && idx < (int16_t)length) {
                sum += input[idx];
                count++;
            }
        }
        output[i] = (count > 0) ? (sum / (float)count) : 0.0f;
    }

    return 0.0f;
}

/**
 * @brief  分离原始信号中的趋势分量 (袖带压力) 和振荡分量 (脉搏波)
 *
 * 方法:
 *   trend = lowpass(raw, large_window)     -- 缓慢变化的压力趋势
 *   oscillation = raw - trend              -- 快速的脉搏振荡
 */
void BP_SeparateComponents(const float *raw, float *trend,
                           float *oscillation, uint16_t length)
{
    uint16_t i;
    uint8_t  trend_window;

    if (raw == (void *)0 || trend == (void *)0 || oscillation == (void *)0) {
        return;
    }

    /* 趋势分量: 使用较大的移动平均窗口 */
    /* 窗口大小应该大于一个脉搏周期的采样点数 */
    /* 60bpm -> 1秒/次 -> 80个采样点, 所以窗口取 40 (半个周期) */
    trend_window = 40;
    lowpass_simple(raw, trend, length, trend_window);

    /* 振荡分量 = 原始信号 - 趋势分量 */
    for (i = 0; i < length; i++) {
        oscillation[i] = raw[i] - trend[i];
    }
}

/**
 * @brief  完整的血压计算流程
 *
 * 步骤:
 * 1. 分离压力趋势和脉搏振荡
 * 2. 对振荡信号执行数字滤波
 * 3. 峰值检测
 * 4. 包络分析 → SBP/DBP/MAP
 * 5. 脉率计算
 * 6. 校准偏移和结果验证
 */
uint8_t BP_Calculate(MeasurementBuffer_t *buffer, BPResult_t *result)
{
    uint8_t  ret;
    PeakResult_t peaks;
    PulseAnalysis_t analysis;
    float    filtered_osc[512];
    uint16_t len;

    if (buffer == (void *)0 || result == (void *)0) {
        return 1;
    }

    memset(result, 0, sizeof(BPResult_t));
    len = buffer->sample_count;

    if (len < 50) {
        result->error_code = 1;  /* 数据不足 */
        return 1;
    }

    /* 第1步: 分离趋势分量和振荡分量 */
    BP_SeparateComponents(buffer->raw_pressure,
                          buffer->cuff_pressure,
                          buffer->pulse_wave,
                          len);

    /* 第2步: 对脉搏振荡信号执行完整滤波处理 */
    Filter_ProcessChain(buffer->pulse_wave, filtered_osc, len);

    /* 第3步: 峰值检测 */
    ret = PeakDetection(filtered_osc, buffer->cuff_pressure, len, &peaks);
    if (ret != 0) {
        result->error_code = 2;  /* 峰值检测失败 */
        return 2;
    }

    /* 第4步: 脉搏波包络分析 */
    ret = PulseWaveAnalysis(&peaks, &analysis);
    if (ret != 0) {
        result->error_code = 3;  /* 包络分析失败 */
        return 3;
    }

    /* 第5步: 填充结果 */
    result->systolic   = analysis.envelope_sbp;
    result->diastolic  = analysis.envelope_dbp;
    result->map        = analysis.max_amp_pressure;
    result->pulse_rate = analysis.pulse_rate_bpm;

    /* 第6步: 应用校准偏移 */
    BP_ApplyCalibration(result);

    /* 第7步: 结果验证 */
    result->valid = BP_ValidateResult(result);
    if (!result->valid) {
        result->error_code = 4;
        return 4;
    }

    return 0;
}

/**
 * @brief  应用校准偏移量
 *         校准偏移通过标定实验确定, 存储在 config.h 中
 */
void BP_ApplyCalibration(BPResult_t *result)
{
    if (result == (void *)0) return;

    result->systolic  += (float)CAL_OFFSET_SBP;
    result->diastolic += (float)CAL_OFFSET_DBP;

    /* MAP 使用经验公式重新计算 */
    result->map = BP_CalculateMAP(result->systolic, result->diastolic);
}

/**
 * @brief  结果合理性验证
 *
 * 检查条件:
 * - SBP 在有效范围内 (20-280 mmHg)
 * - DBP 在有效范围内 (20-280 mmHg)
 * - SBP > DBP
 * - 脉压在合理范围 (20-100 mmHg)
 * - 脉率在合理范围 (40-200 bpm)
 */
uint8_t BP_ValidateResult(const BPResult_t *result)
{
    float pp;

    if (result == (void *)0) return 0;

    /* 血压范围检查 */
    if (result->systolic < BP_MIN_MMHG || result->systolic > BP_MAX_MMHG) {
        return 0;
    }
    if (result->diastolic < BP_MIN_MMHG || result->diastolic > BP_MAX_MMHG) {
        return 0;
    }

    /* 收缩压必须大于舒张压 */
    if (result->systolic <= result->diastolic) {
        return 0;
    }

    /* 脉压检查 (SBP - DBP 应在 20-120 mmHg 之间) */
    pp = BP_PulsePressure(result->systolic, result->diastolic);
    if (pp < 20.0f || pp > 120.0f) {
        return 0;
    }

    /* 脉率范围检查 */
    if (result->pulse_rate < PULSE_MIN_BPM || result->pulse_rate > PULSE_MAX_BPM) {
        return 0;
    }

    return 1;
}

/**
 * @brief  计算脉压 = SBP - DBP
 */
float BP_PulsePressure(float sbp, float dbp)
{
    return sbp - dbp;
}

/**
 * @brief  基于 SBP 和 DBP 的经验公式计算 MAP
 *         MAP ≈ DBP + 1/3 * (SBP - DBP)
 */
float BP_CalculateMAP(float sbp, float dbp)
{
    return dbp + (sbp - dbp) / 3.0f;
}
