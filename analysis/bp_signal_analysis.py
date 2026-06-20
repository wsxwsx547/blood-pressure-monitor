#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
血压信号分析脚本 (Blood Pressure Signal Analysis)

功能:
  - 读取 CSV 格式的血压测量数据
  - 绘制原始信号、滤波后信号、检测到的峰值
  - 计算并显示血压值 (SBP/DBP/MAP/Pulse Rate)
  - 使用 matplotlib 绘图, 支持中文标签

运行方式:
  python bp_signal_analysis.py
  python bp_signal_analysis.py --input sample_data/sample_bp_data.csv
"""

import os
import sys
import argparse
import numpy as np
import matplotlib
import matplotlib.pyplot as plt
from scipy import signal as scipy_signal

# 配置中文字体
matplotlib.rcParams['font.sans-serif'] = ['SimHei', 'DejaVu Sans']
matplotlib.rcParams['axes.unicode_minus'] = False

# ============================================================
#  常量定义
# ============================================================
SAMPLE_RATE = 80          # 采样率 (Hz)
BP_LOW_CUTOFF = 0.5       # 带通滤波器低截止频率 (Hz)
BP_HIGH_CUTOFF = 5.0      # 带通滤波器高截止频率 (Hz)
NOTCH_FREQ = 50.0         # 陷波频率 (Hz)
NOTCH_Q = 30.0            # 陷波器品质因数
SBP_RATIO = 0.55          # 收缩压振幅比
DBP_RATIO = 0.85          # 舒张压振幅比
MA_WINDOW = 5             # 移动平均窗口


# ============================================================
#  数据读取
# ============================================================
def load_bp_data(filepath):
    """
    读取血压测量 CSV 数据

    CSV 格式:
      列1: 时间戳 (秒)
      列2: 压力值 (mmHg)
      列3 (可选): 阶段标记

    参数:
      filepath: CSV 文件路径

    返回:
      time: 时间数组 (秒)
      pressure: 压力数组 (mmHg)
      phase: 阶段标记 (如果存在)
    """
    if not os.path.exists(filepath):
        print(f"[错误] 文件不存在: {filepath}")
        sys.exit(1)

    data = np.genfromtxt(filepath, delimiter=',', skip_header=1)

    if data.ndim == 1:
        data = data.reshape(1, -1)

    time = data[:, 0]
    pressure = data[:, 1]
    phase = data[:, 2] if data.shape[1] > 2 else None

    print(f"[信息] 加载数据: {len(time)} 个采样点, "
          f"时长 {time[-1]:.2f}s, 采样率 {1/np.mean(np.diff(time)):.1f} Hz")

    return time, pressure, phase


# ============================================================
#  信号处理函数
# ============================================================
def moving_average(data, window_size):
    """移动平均滤波"""
    kernel = np.ones(window_size) / window_size
    return np.convolve(data, kernel, mode='same')


def bandpass_filter(data, low_freq, high_freq, fs, order=2):
    """
    Butterworth 带通滤波器
    用于提取脉搏波分量 (0.5-5Hz)
    """
    nyq = 0.5 * fs
    low = low_freq / nyq
    high = high_freq / nyq

    # 限制频率范围确保稳定
    low = max(low, 0.001)
    high = min(high, 0.999)

    b, a = scipy_signal.butter(order, [low, high], btype='band')
    return scipy_signal.filtfilt(b, a, data)


def notch_filter(data, freq, q, fs):
    """
    50Hz 陷波滤波器
    去除工频电源干扰
    """
    b, a = scipy_signal.iirnotch(freq, q, fs)
    return scipy_signal.filtfilt(b, a, data)


def remove_baseline(data, window_size=50):
    """
    基线漂移去除
    使用大窗口移动平均估计基线, 然后从原信号中减去
    """
    baseline = moving_average(data, window_size)
    return data - baseline


def separate_components(raw_pressure, window_size=40):
    """
    分离袖带压力趋势分量和脉搏振荡分量

    参数:
      raw_pressure: 原始压力信号
      window_size: 趋势估计窗口大小

    返回:
      trend: 袖带压力趋势 (缓慢变化的分量)
      oscillation: 脉搏振荡分量 (快速变化的分量)
    """
    trend = moving_average(raw_pressure, window_size)
    oscillation = raw_pressure - trend
    return trend, oscillation


def filter_pipeline(raw_signal, fs):
    """
    完整的信号处理链

    处理顺序:
    1. 移动平均 (去毛刺)
    2. 带通滤波 (0.5-5Hz 提取脉搏波)
    3. 50Hz 陷波
    4. 基线漂移去除
    """
    # 步骤1: 移动平均
    filtered = moving_average(raw_signal, MA_WINDOW)

    # 步骤2: 带通滤波
    filtered = bandpass_filter(filtered, BP_LOW_CUTOFF, BP_HIGH_CUTOFF, fs)

    # 步骤3: 50Hz 陷波
    filtered = notch_filter(filtered, NOTCH_FREQ, NOTCH_Q, fs)

    # 步骤4: 基线漂移去除
    filtered = remove_baseline(filtered, window_size=50)

    return filtered


# ============================================================
#  峰值检测和血压计算
# ============================================================
def detect_peaks(filtered_signal, pressures, min_distance=None):
    """
    峰值检测算法

    参数:
      filtered_signal: 滤波后的脉搏波信号
      pressures: 对应的袖带压力值
      min_distance: 最小峰间距 (采样点数)

    返回:
      peak_indices: 峰值索引数组
      peak_values: 峰值幅度数组
      peak_pressures: 峰值对应的袖带压力
    """
    if min_distance is None:
        min_distance = int(60.0 / 200.0 * SAMPLE_RATE)  # 最高心率 200bpm

    # 自适应阈值
    rms = np.sqrt(np.mean(filtered_signal ** 2))
    threshold = rms * 0.6

    # 使用 scipy 的 find_peaks
    peaks, properties = scipy_signal.find_peaks(
        filtered_signal,
        height=threshold,
        distance=min_distance,
        prominence=rms * 0.3
    )

    peak_values = filtered_signal[peaks]
    peak_pressures = pressures[peaks]

    return peaks, peak_values, peak_pressures


def calculate_blood_pressure(peaks, peak_values, peak_pressures, time_array):
    """
    基于示波法计算血压

    原理:
    - 脉搏波幅度包络线的最大值对应 MAP
    - SBP: 包络线上升段幅度 = max * 0.55 的压力
    - DBP: 包络线下降段幅度 = max * 0.85 的压力

    参数:
      peaks: 峰值索引
      peak_values: 峰值幅度
      peak_pressures: 峰值对应的袖带压力
      time_array: 时间数组 (用于计算脉率)

    返回:
      dict: 包含 sbp, dbp, map, pulse_rate 的字典
    """
    if len(peaks) < 3:
        return {'sbp': 0, 'dbp': 0, 'map': 0, 'pulse_rate': 0, 'valid': False}

    # 找最大幅度 (MAP)
    max_idx = np.argmax(peak_values)
    max_amp = peak_values[max_idx]
    map_pressure = peak_pressures[max_idx]

    # 计算阈值
    sbp_threshold = max_amp * SBP_RATIO
    dbp_threshold = max_amp * DBP_RATIO

    # 找 SBP (上升段, 压力从高到低排列, SBP 在 MAP 之前)
    sbp_pressure = peak_pressures[0]
    for i in range(max_idx):
        if peak_values[i] >= sbp_threshold:
            # 线性插值
            if i > 0:
                ratio = ((sbp_threshold - peak_values[i-1]) /
                         (peak_values[i] - peak_values[i-1] + 1e-10))
                sbp_pressure = (peak_pressures[i-1] +
                               ratio * (peak_pressures[i] - peak_pressures[i-1]))
            else:
                sbp_pressure = peak_pressures[i]
            break

    # 找 DBP (下降段, 在 MAP 之后)
    dbp_pressure = peak_pressures[-1]
    for i in range(len(peaks) - 1, max_idx, -1):
        if peak_values[i] >= dbp_threshold:
            if i < len(peaks) - 1:
                ratio = ((dbp_threshold - peak_values[i+1]) /
                         (peak_values[i] - peak_values[i+1] + 1e-10))
                dbp_pressure = (peak_pressures[i+1] +
                               ratio * (peak_pressures[i] - peak_pressures[i+1]))
            else:
                dbp_pressure = peak_pressures[i]
            break

    # 计算脉率
    intervals = np.diff(peaks) / SAMPLE_RATE  # 相邻峰值时间间隔 (秒)
    avg_interval = np.mean(intervals)
    pulse_rate = 60.0 / avg_interval if avg_interval > 0 else 0

    # 经验公式计算 MAP
    map_calc = dbp_pressure + (sbp_pressure - dbp_pressure) / 3.0

    result = {
        'sbp': round(sbp_pressure, 1),
        'dbp': round(dbp_pressure, 1),
        'map': round(map_calc, 1),
        'map_envelope': round(map_pressure, 1),
        'pulse_rate': round(pulse_rate, 1),
        'valid': True
    }

    # 结果验证
    if (result['sbp'] < 20 or result['sbp'] > 280 or
        result['dbp'] < 20 or result['dbp'] > 280 or
        result['sbp'] <= result['dbp'] or
        result['pulse_rate'] < 40 or result['pulse_rate'] > 200):
        result['valid'] = False

    return result


# ============================================================
#  绘图函数
# ============================================================
def plot_raw_signal(time, pressure, save_path='raw_signal.png'):
    """绘制原始压力信号"""
    fig, ax = plt.subplots(figsize=(12, 5))
    ax.plot(time, pressure, 'b-', linewidth=0.8, label='原始压力信号')
    ax.set_xlabel('时间 (秒)', fontsize=12)
    ax.set_ylabel('压力 (mmHg)', fontsize=12)
    ax.set_title('原始血压测量信号', fontsize=14)
    ax.legend(fontsize=11)
    ax.grid(True, alpha=0.3)
    ax.set_xlim(time[0], time[-1])
    plt.tight_layout()
    plt.savefig(save_path, dpi=150, bbox_inches='tight')
    print(f"[信息] 原始信号图已保存: {save_path}")
    plt.close()


def plot_filtered_signal(time, raw_osc, filtered, peaks, peak_values,
                         save_path='filtered_signal.png'):
    """绘制滤波后信号和检测到的峰值"""
    fig, axes = plt.subplots(2, 1, figsize=(12, 8), sharex=True)

    # 上图: 原始振荡 vs 滤波后
    axes[0].plot(time, raw_osc, 'gray', alpha=0.5, linewidth=0.5, label='原始振荡分量')
    axes[0].plot(time, filtered, 'b-', linewidth=0.8, label='滤波后脉搏波')
    axes[0].set_ylabel('幅度 (mmHg)', fontsize=12)
    axes[0].set_title('脉搏波信号滤波', fontsize=14)
    axes[0].legend(fontsize=11)
    axes[0].grid(True, alpha=0.3)

    # 下图: 滤波后信号 + 峰值标注
    axes[1].plot(time, filtered, 'b-', linewidth=0.8, label='滤波后信号')
    if len(peaks) > 0:
        axes[1].plot(time[peaks], peak_values, 'rv', markersize=8,
                    label=f'检测到的峰值 ({len(peaks)}个)')
    axes[1].set_xlabel('时间 (秒)', fontsize=12)
    axes[1].set_ylabel('幅度 (mmHg)', fontsize=12)
    axes[1].set_title('峰值检测结果', fontsize=14)
    axes[1].legend(fontsize=11)
    axes[1].grid(True, alpha=0.3)

    plt.tight_layout()
    plt.savefig(save_path, dpi=150, bbox_inches='tight')
    print(f"[信息] 滤波信号图已保存: {save_path}")
    plt.close()


def plot_envelope(peaks, peak_values, peak_pressures, bp_result,
                  save_path='oscillation_envelope.png'):
    """绘制脉搏波包络线和血压判定"""
    fig, ax = plt.subplots(figsize=(12, 6))

    # 按压力值排序 (从高压到低压)
    sort_idx = np.argsort(peak_pressures)[::-1]
    sorted_pressures = peak_pressures[sort_idx]
    sorted_values = peak_values[sort_idx]

    # 绘制包络线
    ax.plot(sorted_pressures, sorted_values, 'bo-', markersize=4,
            linewidth=1.5, label='脉搏波幅度包络')

    # 标注 MAP
    max_idx = np.argmax(sorted_values)
    ax.axvline(x=bp_result['map_envelope'], color='green', linestyle='--',
               linewidth=1.5, label=f'MAP = {bp_result["map_envelope"]:.0f} mmHg')

    # 标注 SBP
    ax.axvline(x=bp_result['sbp'], color='red', linestyle='--',
               linewidth=1.5, label=f'SBP = {bp_result["sbp"]:.0f} mmHg')

    # 标注 DBP
    ax.axvline(x=bp_result['dbp'], color='blue', linestyle='--',
               linewidth=1.5, label=f'DBP = {bp_result["dbp"]:.0f} mmHg')

    # 阈值线
    max_amp = np.max(sorted_values)
    ax.axhline(y=max_amp * SBP_RATIO, color='red', linestyle=':',
               alpha=0.5, label=f'SBP 阈值 ({SBP_RATIO*100:.0f}%)')
    ax.axhline(y=max_amp * DBP_RATIO, color='blue', linestyle=':',
               alpha=0.5, label=f'DBP 阈值 ({DBP_RATIO*100:.0f}%)')

    ax.set_xlabel('袖带压力 (mmHg)', fontsize=12)
    ax.set_ylabel('脉搏波幅度 (mmHg)', fontsize=12)
    ax.set_title('脉搏波包络分析与血压判定', fontsize=14)
    ax.legend(fontsize=10, loc='upper right')
    ax.grid(True, alpha=0.3)
    ax.invert_xaxis()  # 压力从高到低

    plt.tight_layout()
    plt.savefig(save_path, dpi=150, bbox_inches='tight')
    print(f"[信息] 包络线图已保存: {save_path}")
    plt.close()


def plot_summary(time, pressure, filtered, peaks, peak_values, bp_result,
                 save_path='analysis_summary.png'):
    """绘制综合分析总图"""
    fig = plt.figure(figsize=(14, 10))
    fig.suptitle('血压测量综合分析', fontsize=16, fontweight='bold')

    # 子图1: 原始压力信号
    ax1 = plt.subplot(3, 1, 1)
    ax1.plot(time, pressure, 'b-', linewidth=0.8)
    ax1.set_ylabel('压力 (mmHg)')
    ax1.set_title('原始压力信号 (充气-恒压-放气)')
    ax1.grid(True, alpha=0.3)

    # 子图2: 滤波后脉搏波
    ax2 = plt.subplot(3, 1, 2)
    ax2.plot(time, filtered, 'b-', linewidth=0.8)
    if len(peaks) > 0:
        ax2.plot(time[peaks], peak_values, 'rv', markersize=6)
    ax2.set_ylabel('幅度 (mmHg)')
    ax2.set_title('滤波后脉搏波与峰值检测')
    ax2.grid(True, alpha=0.3)

    # 子图3: 血压结果
    ax3 = plt.subplot(3, 1, 3)
    categories = ['收缩压\n(SBP)', '舒张压\n(DBP)', '平均动脉压\n(MAP)']
    values = [bp_result['sbp'], bp_result['dbp'], bp_result['map']]
    colors = ['#e74c3c', '#3498db', '#2ecc71']
    bars = ax3.bar(categories, values, color=colors, width=0.5)
    for bar, val in zip(bars, values):
        ax3.text(bar.get_x() + bar.get_width()/2, bar.get_height() + 2,
                f'{val:.0f} mmHg', ha='center', fontsize=12, fontweight='bold')
    ax3.set_ylabel('mmHg')
    ax3.set_title(f'血压测量结果  |  脉率: {bp_result["pulse_rate"]:.0f} bpm')
    ax3.set_ylim(0, max(values) * 1.3)
    ax3.grid(True, alpha=0.3, axis='y')

    plt.tight_layout()
    plt.savefig(save_path, dpi=150, bbox_inches='tight')
    print(f"[信息] 综合分析图已保存: {save_path}")
    plt.close()


# ============================================================
#  主程序
# ============================================================
def main():
    parser = argparse.ArgumentParser(description='血压信号分析工具')
    parser.add_argument('--input', '-i', default='sample_data/sample_bp_data.csv',
                       help='输入 CSV 文件路径')
    parser.add_argument('--output-dir', '-o', default='.',
                       help='输出图片目录')
    args = parser.parse_args()

    output_dir = args.output_dir
    os.makedirs(output_dir, exist_ok=True)

    print("=" * 60)
    print("  医用血压自测系统 - 信号分析")
    print("  Medical Blood Pressure Signal Analysis")
    print("=" * 60)

    # 加载数据
    print("\n[步骤1] 加载数据...")
    time, pressure, phase = load_bp_data(args.input)

    # 分离趋势和振荡分量
    print("\n[步骤2] 分离压力趋势和脉搏振荡...")
    trend, oscillation = separate_components(pressure)

    # 信号滤波
    print("\n[步骤3] 数字信号滤波...")
    fs = 1.0 / np.mean(np.diff(time))
    filtered_osc = filter_pipeline(oscillation, fs)

    # 峰值检测
    print("\n[步骤4] 峰值检测...")
    peaks, peak_values, peak_pressures = detect_peaks(filtered_osc, trend)
    print(f"  检测到 {len(peaks)} 个脉搏波峰值")

    # 血压计算
    print("\n[步骤5] 血压计算...")
    bp_result = calculate_blood_pressure(peaks, peak_values, peak_pressures, time)

    # 显示结果
    print("\n" + "=" * 40)
    if bp_result['valid']:
        print(f"  测量结果:")
        print(f"    收缩压 (SBP):  {bp_result['sbp']:.1f} mmHg")
        print(f"    舒张压 (DBP):  {bp_result['dbp']:.1f} mmHg")
        print(f"    平均动脉压 (MAP): {bp_result['map']:.1f} mmHg")
        print(f"    脉率 (PR):     {bp_result['pulse_rate']:.1f} bpm")
        print(f"    脉压 (PP):     {bp_result['sbp'] - bp_result['dbp']:.1f} mmHg")
    else:
        print("  [警告] 测量结果无效, 请检查数据质量")
    print("=" * 40)

    # 绘制图表
    print("\n[步骤6] 生成分析图表...")
    plot_raw_signal(time, pressure,
                    os.path.join(output_dir, 'raw_signal.png'))
    plot_filtered_signal(time, oscillation, filtered_osc, peaks, peak_values,
                        os.path.join(output_dir, 'filtered_signal.png'))
    plot_envelope(peaks, peak_values, peak_pressures, bp_result,
                 os.path.join(output_dir, 'oscillation_envelope.png'))
    plot_summary(time, pressure, filtered_osc, peaks, peak_values, bp_result,
                os.path.join(output_dir, 'analysis_summary.png'))

    print("\n[完成] 分析完毕!")


if __name__ == '__main__':
    main()
