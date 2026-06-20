#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
血压数据处理工具 (Blood Pressure Data Processing Utilities)

功能:
  - CSV 数据读写
  - 信号质量评估
  - 统计分析
  - 校准辅助工具
  - 测量记录管理

运行方式:
  python data_processing.py
  python data_processing.py --mode stats --input sample_data/sample_bp_data.csv
  python data_processing.py --mode quality --input sample_data/sample_bp_data.csv
"""

import os
import sys
import csv
import argparse
import json
from datetime import datetime
from collections import defaultdict

import numpy as np


# ============================================================
#  CSV 数据读写
# ============================================================

class BPDataReader:
    """血压数据文件读取器"""

    def __init__(self, filepath):
        self.filepath = filepath
        self.data = None
        self.metadata = {}

    def read(self):
        """
        读取 CSV 数据文件

        返回:
          dict: {
            'time': ndarray,        # 时间戳 (秒)
            'pressure': ndarray,    # 压力值 (mmHg)
            'phase': ndarray|None,  # 阶段标记
            'sample_count': int,    # 采样点数
            'sample_rate': float,   # 采样率 (Hz)
            'duration': float       # 总时长 (秒)
          }
        """
        if not os.path.exists(self.filepath):
            raise FileNotFoundError(f"文件不存在: {self.filepath}")

        data = np.genfromtxt(self.filepath, delimiter=',', skip_header=1)

        if data.ndim == 1:
            data = data.reshape(1, -1)

        result = {
            'time': data[:, 0],
            'pressure': data[:, 1],
            'phase': data[:, 2] if data.shape[1] > 2 else None,
            'sample_count': len(data),
        }

        # 计算采样率和时长
        if len(result['time']) > 1:
            dt = np.diff(result['time'])
            result['sample_rate'] = 1.0 / np.mean(dt)
            result['duration'] = result['time'][-1] - result['time'][0]
        else:
            result['sample_rate'] = 0
            result['duration'] = 0

        self.data = result
        return result

    def read_multiple(self, filepaths):
        """批量读取多个数据文件"""
        datasets = []
        for fp in filepaths:
            try:
                reader = BPDataReader(fp)
                datasets.append(reader.read())
            except Exception as e:
                print(f"[警告] 读取失败 {fp}: {e}")
        return datasets


class BPDataWriter:
    """血压数据文件写入器"""

    @staticmethod
    def write_csv(filepath, time, pressure, phase=None, metadata=None):
        """
        将数据写入 CSV 文件

        参数:
          filepath: 输出文件路径
          time: 时间数组
          pressure: 压力数组
          phase: 阶段标记数组 (可选)
          metadata: 元数据字典 (可选, 写入文件头注释)
        """
        os.makedirs(os.path.dirname(filepath) if os.path.dirname(filepath) else '.', exist_ok=True)

        with open(filepath, 'w', newline='', encoding='utf-8') as f:
            # 写入元数据注释
            if metadata:
                for key, val in metadata.items():
                    f.write(f"# {key}: {val}\n")

            # 写入表头
            if phase is not None:
                f.write("time_s,pressure_mmhg,phase\n")
                for t, p, ph in zip(time, pressure, phase):
                    f.write(f"{t:.4f},{p:.4f},{int(ph)}\n")
            else:
                f.write("time_s,pressure_mmhg\n")
                for t, p in zip(time, pressure):
                    f.write(f"{t:.4f},{p:.4f}\n")

        print(f"[信息] 数据已保存: {filepath} ({len(time)} 个采样点)")

    @staticmethod
    def write_results_json(filepath, results):
        """
        将测量结果保存为 JSON 格式

        参数:
          filepath: 输出文件路径
          results: 结果列表, 每项包含 sbp, dbp, map, pulse_rate 等
        """
        output = {
            'timestamp': datetime.now().isoformat(),
            'version': '1.0',
            'measurements': results
        }

        with open(filepath, 'w', encoding='utf-8') as f:
            json.dump(output, f, ensure_ascii=False, indent=2)

        print(f"[信息] 结果已保存: {filepath}")


# ============================================================
#  信号质量评估
# ============================================================

class SignalQualityAssessor:
    """
    信号质量评估器

    评估指标:
    - 信噪比 (SNR)
    - 基线稳定性
    - 脉搏波规则性
    - 总体质量评分
    """

    def __init__(self, sample_rate=80):
        self.sample_rate = sample_rate

    def assess(self, raw_signal, filtered_signal=None):
        """
        综合信号质量评估

        参数:
          raw_signal: 原始信号
          filtered_signal: 滤波后信号 (可选)

        返回:
          dict: 各项质量指标
        """
        result = {}

        # 1. 信号幅度范围
        sig_range = np.max(raw_signal) - np.min(raw_signal)
        result['signal_range'] = sig_range

        # 2. 信号标准差
        result['signal_std'] = np.std(raw_signal)

        # 3. 信噪比估计 (如果有滤波后信号)
        if filtered_signal is not None:
            noise = raw_signal - filtered_signal
            signal_power = np.mean(filtered_signal ** 2)
            noise_power = np.mean(noise ** 2)
            if noise_power > 0:
                result['snr_db'] = 10 * np.log10(signal_power / noise_power)
            else:
                result['snr_db'] = float('inf')
        else:
            result['snr_db'] = None

        # 4. 基线稳定性 (信号均值的变化率)
        window = self.sample_rate * 5  # 5秒窗口
        if len(raw_signal) > window:
            means = [np.mean(raw_signal[i:i+window])
                    for i in range(0, len(raw_signal) - window, window)]
            baseline_drift = np.std(means) if len(means) > 1 else 0
            result['baseline_stability'] = max(0, 1 - baseline_drift / (sig_range + 1e-10))
        else:
            result['baseline_stability'] = None

        # 5. 信号饱和检测
        max_val = np.max(np.abs(raw_signal))
        result['saturation'] = max_val > 250  # 超过 250mmHg 视为饱和

        # 6. 总体质量评分 (0-100)
        score = 100
        if result['snr_db'] is not None:
            if result['snr_db'] < 10:
                score -= 30
            elif result['snr_db'] < 20:
                score -= 15
        if result['baseline_stability'] is not None:
            score -= int((1 - result['baseline_stability']) * 20)
        if result['saturation']:
            score -= 50
        if sig_range < 10:
            score -= 30  # 信号幅度过小

        result['overall_score'] = max(0, min(100, score))

        # 质量等级
        if result['overall_score'] >= 80:
            result['grade'] = '优 (Excellent)'
        elif result['overall_score'] >= 60:
            result['grade'] = '良 (Good)'
        elif result['overall_score'] >= 40:
            result['grade'] = '中 (Fair)'
        else:
            result['grade'] = '差 (Poor)'

        return result

    def print_report(self, assessment):
        """打印质量评估报告"""
        print("\n" + "=" * 50)
        print("  信号质量评估报告")
        print("=" * 50)
        print(f"  信号幅度范围:   {assessment['signal_range']:.2f} mmHg")
        print(f"  信号标准差:     {assessment['signal_std']:.2f} mmHg")
        if assessment['snr_db'] is not None:
            print(f"  信噪比 (SNR):   {assessment['snr_db']:.1f} dB")
        if assessment['baseline_stability'] is not None:
            print(f"  基线稳定性:     {assessment['baseline_stability']:.2%}")
        print(f"  信号饱和:       {'是' if assessment['saturation'] else '否'}")
        print(f"  总体评分:       {assessment['overall_score']}/100")
        print(f"  质量等级:       {assessment['grade']}")
        print("=" * 50)


# ============================================================
#  统计分析
# ============================================================

class BPStatistics:
    """血压测量统计分析"""

    @staticmethod
    def compute_stats(measurements):
        """
        计算一组血压测量的统计指标

        参数:
          measurements: 列表, 每项包含 sbp, dbp, map, pulse_rate

        返回:
          dict: 统计结果
        """
        if not measurements:
            return {}

        sbp = [m['sbp'] for m in measurements if m.get('valid', True)]
        dbp = [m['dbp'] for m in measurements if m.get('valid', True)]
        pr  = [m['pulse_rate'] for m in measurements if m.get('valid', True)]

        stats = {}

        for name, values in [('sbp', sbp), ('dbp', dbp), ('pulse_rate', pr)]:
            if values:
                arr = np.array(values)
                stats[name] = {
                    'mean': float(np.mean(arr)),
                    'std': float(np.std(arr)),
                    'min': float(np.min(arr)),
                    'max': float(np.max(arr)),
                    'median': float(np.median(arr)),
                    'q25': float(np.percentile(arr, 25)),
                    'q75': float(np.percentile(arr, 75)),
                    'count': len(values)
                }

        # 血压分类统计 (根据中国高血压防治指南)
        if sbp and dbp:
            categories = defaultdict(int)
            for s, d in zip(sbp, dbp):
                if s >= 180 or d >= 110:
                    categories['3级高血压 (Grade 3)'] += 1
                elif s >= 160 or d >= 100:
                    categories['2级高血压 (Grade 2)'] += 1
                elif s >= 140 or d >= 90:
                    categories['1级高血压 (Grade 1)'] += 1
                elif s >= 120 or d >= 80:
                    categories['正常高值 (High-Normal)'] += 1
                else:
                    categories['正常 (Normal)'] += 1
            stats['bp_category'] = dict(categories)

        return stats

    @staticmethod
    def print_stats(stats):
        """打印统计报告"""
        print("\n" + "=" * 55)
        print("  血压测量统计分析报告")
        print("=" * 55)

        for param, label in [('sbp', '收缩压 (SBP)'),
                              ('dbp', '舒张压 (DBP)'),
                              ('pulse_rate', '脉率 (PR)')]:
            if param in stats:
                s = stats[param]
                unit = 'mmHg' if param != 'pulse_rate' else 'bpm'
                print(f"\n  {label}:")
                print(f"    样本数:  {s['count']}")
                print(f"    均值:    {s['mean']:.1f} {unit}")
                print(f"    标准差:  {s['std']:.1f} {unit}")
                print(f"    中位数:  {s['median']:.1f} {unit}")
                print(f"    范围:    {s['min']:.1f} ~ {s['max']:.1f} {unit}")
                print(f"    四分位:  [{s['q25']:.1f}, {s['q75']:.1f}] {unit}")

        if 'bp_category' in stats:
            print(f"\n  血压分类分布:")
            for cat, count in sorted(stats['bp_category'].items()):
                print(f"    {cat}: {count} 次")

        print("=" * 55)


# ============================================================
#  校准辅助工具
# ============================================================

class CalibrationHelper:
    """
    血压计校准辅助工具

    校准方法:
    1. 使用标准压力计提供参考压力
    2. 在不同压力点采集数据
    3. 计算校正系数 (线性拟合)
    """

    @staticmethod
    def compute_calibration(measured_pressures, reference_pressures):
        """
        计算校准系数 (最小二乘线性拟合)

        模型: reference = scale * measured + offset

        参数:
          measured_pressures: 传感器测量值数组
          reference_pressures: 标准参考值数组

        返回:
          dict: {scale, offset, r_squared, max_error}
        """
        measured = np.array(measured_pressures)
        reference = np.array(reference_pressures)

        if len(measured) != len(reference) or len(measured) < 2:
            raise ValueError("数据不匹配或数据点不足")

        # 最小二乘拟合: y = a*x + b
        A = np.vstack([measured, np.ones(len(measured))]).T
        result = np.linalg.lstsq(A, reference, rcond=None)
        scale, offset = result[0]

        # 计算拟合误差
        predicted = scale * measured + offset
        residuals = reference - predicted
        max_error = np.max(np.abs(residuals))
        rmse = np.sqrt(np.mean(residuals ** 2))

        # R² 决定系数
        ss_res = np.sum(residuals ** 2)
        ss_tot = np.sum((reference - np.mean(reference)) ** 2)
        r_squared = 1 - (ss_res / ss_tot) if ss_tot > 0 else 0

        return {
            'scale': float(scale),
            'offset': float(offset),
            'r_squared': float(r_squared),
            'max_error': float(max_error),
            'rmse': float(rmse),
            'residuals': residuals.tolist()
        }

    @staticmethod
    def print_calibration(cal):
        """打印校准结果"""
        print("\n" + "=" * 50)
        print("  校准结果")
        print("=" * 50)
        print(f"  缩放系数 (scale):  {cal['scale']:.6f}")
        print(f"  零点偏移 (offset): {cal['offset']:.4f} mmHg")
        print(f"  决定系数 (R²):     {cal['r_squared']:.6f}")
        print(f"  最大误差:          {cal['max_error']:.2f} mmHg")
        print(f"  均方根误差 (RMSE): {cal['rmse']:.2f} mmHg")

        # 判断是否满足医用精度要求 (±3 mmHg)
        if cal['max_error'] <= 3.0:
            print(f"\n  [通过] 最大误差 ≤ 3 mmHg, 满足医用精度要求")
        else:
            print(f"\n  [未通过] 最大误差 > 3 mmHg, 需要进一步校准")
        print("=" * 50)

    @staticmethod
    def generate_calibration_data(target_pressures=None):
        """
        生成校准指导信息

        参数:
          target_pressures: 校准目标压力点列表

        返回:
          list: 校准步骤说明
        """
        if target_pressures is None:
            target_pressures = [0, 40, 80, 120, 160, 200, 240]

        steps = []
        steps.append("校准步骤:")
        steps.append("1. 将血压计袖带连接到标准压力计")
        steps.append("2. 依次在以下压力点采集数据 (每个点稳定后记录 10 个读数):")
        for p in target_pressures:
            steps.append(f"   - {p} mmHg")
        steps.append("3. 将测量数据和参考数据输入计算校准系数")
        steps.append("4. 验证校准后误差 ≤ ±3 mmHg")
        return steps


# ============================================================
#  主程序
# ============================================================

def main():
    parser = argparse.ArgumentParser(description='血压数据处理工具')
    parser.add_argument('--mode', '-m', default='all',
                       choices=['all', 'stats', 'quality', 'calibrate'],
                       help='运行模式')
    parser.add_argument('--input', '-i', default='sample_data/sample_bp_data.csv',
                       help='输入 CSV 文件路径')
    args = parser.parse_args()

    print("=" * 60)
    print("  医用血压自测系统 - 数据处理工具")
    print("  Blood Pressure Data Processing Utilities")
    print("=" * 60)

    # 读取数据
    print("\n[1] 读取数据...")
    reader = BPDataReader(args.input)
    try:
        data = reader.read()
    except FileNotFoundError as e:
        print(f"  [错误] {e}")
        sys.exit(1)

    print(f"  采样点数: {data['sample_count']}")
    print(f"  采样率:   {data['sample_rate']:.1f} Hz")
    print(f"  时长:     {data['duration']:.2f} 秒")
    print(f"  压力范围: {np.min(data['pressure']):.1f} ~ {np.max(data['pressure']):.1f} mmHg")

    # 信号质量评估
    if args.mode in ('all', 'quality'):
        print("\n[2] 信号质量评估...")
        assessor = SignalQualityAssessor(sample_rate=data['sample_rate'])
        assessment = assessor.assess(data['pressure'])
        assessor.print_report(assessment)

    # 统计分析 (使用模拟测量结果)
    if args.mode in ('all', 'stats'):
        print("\n[3] 统计分析...")
        # 模拟多次测量结果
        mock_measurements = [
            {'sbp': 118, 'dbp': 76, 'map': 90, 'pulse_rate': 72, 'valid': True},
            {'sbp': 122, 'dbp': 79, 'map': 93, 'pulse_rate': 74, 'valid': True},
            {'sbp': 119, 'dbp': 77, 'map': 91, 'pulse_rate': 71, 'valid': True},
            {'sbp': 125, 'dbp': 82, 'map': 96, 'pulse_rate': 76, 'valid': True},
            {'sbp': 120, 'dbp': 78, 'map': 92, 'pulse_rate': 73, 'valid': True},
        ]
        stats = BPStatistics.compute_stats(mock_measurements)
        BPStatistics.print_stats(stats)

    # 校准辅助
    if args.mode in ('all', 'calibrate'):
        print("\n[4] 校准辅助...")
        cal = CalibrationHelper()

        # 模拟校准数据
        measured = [0, 38, 78, 118, 158, 198, 238]
        reference = [0, 40, 80, 120, 160, 200, 240]
        result = cal.compute_calibration(measured, reference)
        cal.print_calibration(result)

        # 输出校准步骤
        steps = cal.generate_calibration_data()
        print("\n校准操作指南:")
        for step in steps:
            print(f"  {step}")

    print("\n[完成] 数据处理完毕!")


if __name__ == '__main__':
    main()
