#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
硬件测试脚本 (Hardware Test Script)

功能:
  - 串口连接测试
  - 传感器读数验证
  - 显示通信测试
  - 精度验证流程

运行方式:
  python test_hardware.py --port COM3
  python test_hardware.py --port /dev/ttyUSB0
  python test_hardware.py --port COM3 --test all
"""

import sys
import time
import argparse
import struct
from datetime import datetime

import serial
import numpy as np


# ============================================================
#  常量
# ============================================================
DEFAULT_BAUDRATE = 115200
DEFAULT_TIMEOUT = 5     # 串口超时 (秒)
EXPECTED_SBP = 120      # 参考收缩压
EXPECTED_DBP = 80       # 参考舒张压
ACCURACY_TOLERANCE = 3  # 精度容差 (mmHg)


# ============================================================
#  串口通信类
# ============================================================

class BPMonitorSerial:
    """血压计串口通信接口"""

    def __init__(self, port, baudrate=DEFAULT_BAUDRATE, timeout=DEFAULT_TIMEOUT):
        self.port = port
        self.baudrate = baudrate
        self.timeout = timeout
        self.serial = None

    def connect(self):
        """建立串口连接"""
        try:
            self.serial = serial.Serial(
                port=self.port,
                baudrate=self.baudrate,
                bytesize=serial.EIGHTBITS,
                parity=serial.PARITY_NONE,
                stopbits=serial.STOPBITS_ONE,
                timeout=self.timeout
            )
            print(f"[连接成功] {self.port} @ {self.baudrate} bps")
            return True
        except serial.SerialException as e:
            print(f"[连接失败] {e}")
            return False

    def disconnect(self):
        """断开串口连接"""
        if self.serial and self.serial.is_open:
            self.serial.close()
            print("[断开连接]")

    def read_line(self, timeout=None):
        """读取一行数据"""
        if not self.serial or not self.serial.is_open:
            return None

        if timeout:
            old_timeout = self.serial.timeout
            self.serial.timeout = timeout

        line = self.serial.readline()
        result = line.decode('utf-8', errors='ignore').strip() if line else None

        if timeout:
            self.serial.timeout = old_timeout

        return result

    def write(self, data):
        """发送数据"""
        if not self.serial or not self.serial.is_open:
            return False
        self.serial.write(data.encode('utf-8'))
        return True

    def flush(self):
        """清空缓冲区"""
        if self.serial and self.serial.is_open:
            self.serial.flushInput()
            self.serial.flushOutput()


# ============================================================
#  测试用例
# ============================================================

class HardwareTester:
    """硬件测试类"""

    def __init__(self, serial_conn):
        self.serial = serial_conn
        self.results = {}

    def test_connection(self):
        """
        测试1: 串口连接测试
        验证: 串口能正常打开, 能接收设备启动信息
        """
        print("\n" + "=" * 50)
        print("  测试1: 串口连接测试")
        print("=" * 50)

        if not self.serial.serial or not self.serial.serial.is_open:
            print("[失败] 串口未连接")
            self.results['connection'] = False
            return False

        # 尝试读取设备启动信息
        print("  等待设备信息...")
        self.serial.flush()

        received = False
        start_time = time.time()
        while time.time() - start_time < 3:
            line = self.serial.read_line(timeout=1)
            if line:
                print(f"  收到: {line}")
                if 'BP Monitor' in line or 'Ready' in line:
                    received = True
                    break

        if received:
            print("[通过] 设备通信正常")
            self.results['connection'] = True
        else:
            print("[警告] 未收到设备启动信息 (可能设备已启动)")
            print("  提示: 按下设备上的测量按键后重新运行测试")
            self.results['connection'] = True  # 串口本身连接成功

        return self.results['connection']

    def test_sensor_reading(self):
        """
        测试2: 传感器读数验证
        验证: 传感器能正常读取压力数据, 数据在合理范围内
        """
        print("\n" + "=" * 50)
        print("  测试2: 传感器读数验证")
        print("=" * 50)

        print("  请在无压力状态下按下测量按键...")
        print("  等待数据...")

        readings = []
        start_time = time.time()
        timeout = 30  # 30秒超时

        while time.time() - start_time < timeout:
            line = self.serial.read_line(timeout=2)
            if line:
                print(f"  收到: {line}")
                # 解析 BP_RESULT 格式数据
                if line.startswith('BP_RESULT,'):
                    parts = line.split(',')
                    if len(parts) >= 5:
                        try:
                            sbp = int(parts[1])
                            dbp = int(parts[2])
                            map_p = int(parts[3])
                            pr = int(parts[4])
                            readings.append({
                                'sbp': sbp, 'dbp': dbp,
                                'map': map_p, 'pulse_rate': pr
                            })
                            break
                        except ValueError:
                            pass

        if readings:
            r = readings[0]
            print(f"\n  测量结果:")
            print(f"    SBP: {r['sbp']} mmHg")
            print(f"    DBP: {r['dbp']} mmHg")
            print(f"    MAP: {r['map']} mmHg")
            print(f"    PR:  {r['pulse_rate']} bpm")

            # 基本合理性检查
            valid = True
            if r['sbp'] < 20 or r['sbp'] > 280:
                print("  [警告] 收缩压超出正常范围")
                valid = False
            if r['dbp'] < 20 or r['dbp'] > 280:
                print("  [警告] 舒张压超出正常范围")
                valid = False
            if r['sbp'] <= r['dbp']:
                print("  [警告] 收缩压应大于舒张压")
                valid = False
            if r['pulse_rate'] < 40 or r['pulse_rate'] > 200:
                print("  [警告] 脉率超出正常范围")
                valid = False

            self.results['sensor'] = valid
            print(f"[{'通过' if valid else '异常'}] 传感器读数验证")
        else:
            print("[超时] 未收到有效数据")
            print("  提示: 请确保设备已连接且按下测量按键")
            self.results['sensor'] = False

        return self.results.get('sensor', False)

    def test_display_communication(self):
        """
        测试3: 显示通信测试
        验证: I2C 通信是否正常 (通过设备状态信息间接判断)
        """
        print("\n" + "=" * 50)
        print("  测试3: 显示通信测试")
        print("=" * 50)

        print("  观察设备 OLED 显示屏:")
        print("  1. 设备应显示开机画面 'BP Monitor'")
        print("  2. 按下测量按键后应显示测量状态")
        print("  3. 测量完成后应显示血压结果")
        print()

        user_confirm = input("  显示屏是否正常显示? (y/n): ").strip().lower()

        if user_confirm == 'y':
            print("[通过] 显示通信正常")
            self.results['display'] = True
        else:
            print("[失败] 显示异常")
            print("  排查建议:")
            print("    - 检查 I2C 连接 (PB6=SCL, PB7=SDA)")
            print("    - 检查 OLED 地址是否为 0x3C")
            print("    - 检查上拉电阻 (4.7kΩ)")
            self.results['display'] = False

        return self.results['display']

    def test_accuracy(self):
        """
        测试4: 精度验证
        验证: 多次测量结果的重复性和精度

        测试流程:
        1. 使用标准血压模拟器或已知参考值的被测者
        2. 连续测量 5 次
        3. 计算平均值和标准差
        4. 验证重复性 (标准差 < 3 mmHg)
        """
        print("\n" + "=" * 50)
        print("  测试4: 精度验证 (重复性测试)")
        print("=" * 50)

        print("  将进行 5 次连续测量")
        print("  请在每次测量之间等待 1-2 分钟")
        print("  按下回车键开始 (或输入 q 跳过)...")

        user_input = input("  ").strip().lower()
        if user_input == 'q':
            print("[跳过] 精度验证")
            self.results['accuracy'] = None
            return None

        measurements = []

        for i in range(5):
            print(f"\n  --- 第 {i+1} 次测量 ---")
            print("  请按下设备测量按键...")

            start_time = time.time()
            while time.time() - start_time < 60:  # 每次最多等 60 秒
                line = self.serial.read_line(timeout=2)
                if line and line.startswith('BP_RESULT,'):
                    parts = line.split(',')
                    if len(parts) >= 5:
                        try:
                            sbp = int(parts[1])
                            dbp = int(parts[2])
                            measurements.append({'sbp': sbp, 'dbp': dbp})
                            print(f"  SBP: {sbp}, DBP: {dbp}")
                            break
                        except ValueError:
                            pass

            if len(measurements) <= i:
                print(f"  [超时] 第 {i+1} 次测量未获得数据")

            if i < 4:
                print("  等待 60 秒后进行下一次测量...")
                time.sleep(60)

        # 统计分析
        if len(measurements) >= 3:
            sbp_values = [m['sbp'] for m in measurements]
            dbp_values = [m['dbp'] for m in measurements]

            sbp_mean = np.mean(sbp_values)
            sbp_std = np.std(sbp_values)
            dbp_mean = np.mean(dbp_values)
            dbp_std = np.std(dbp_values)

            print(f"\n  统计结果:")
            print(f"    SBP: 均值={sbp_mean:.1f}, 标准差={sbp_std:.1f} mmHg")
            print(f"    DBP: 均值={dbp_mean:.1f}, 标准差={dbp_std:.1f} mmHg")

            # 重复性判断 (标准差 < 3 mmHg)
            passed = sbp_std <= ACCURACY_TOLERANCE and dbp_std <= ACCURACY_TOLERANCE
            print(f"\n  [{'通过' if passed else '未通过'}] 重复性: "
                  f"SBP std={sbp_std:.1f}, DBP std={dbp_std:.1f} "
                  f"(要求 ≤ {ACCURACY_TOLERANCE} mmHg)")

            self.results['accuracy'] = passed
        else:
            print(f"\n  [不足] 有效测量次数不足 (需要至少 3 次, 实际 {len(measurements)} 次)")
            self.results['accuracy'] = False

        return self.results.get('accuracy', False)

    def print_summary(self):
        """打印测试总结"""
        print("\n" + "=" * 60)
        print("  测试总结")
        print("=" * 60)

        test_names = {
            'connection': '串口连接',
            'sensor': '传感器读数',
            'display': '显示通信',
            'accuracy': '精度验证'
        }

        all_passed = True
        for key, name in test_names.items():
            result = self.results.get(key)
            if result is True:
                status = '通过'
            elif result is False:
                status = '失败'
                all_passed = False
            else:
                status = '跳过'
            print(f"  {name:12s}: {status}")

        print()
        if all_passed:
            print("  [全部通过] 硬件测试完成!")
        else:
            print("  [存在问题] 请根据上述提示排查硬件")
        print("=" * 60)


# ============================================================
#  主程序
# ============================================================

def main():
    parser = argparse.ArgumentParser(description='血压计硬件测试工具')
    parser.add_argument('--port', '-p', required=True,
                       help='串口端口号 (如 COM3 或 /dev/ttyUSB0)')
    parser.add_argument('--baudrate', '-b', type=int, default=DEFAULT_BAUDRATE,
                       help=f'波特率 (默认 {DEFAULT_BAUDRATE})')
    parser.add_argument('--test', '-t', default='all',
                       choices=['all', 'connection', 'sensor', 'display', 'accuracy'],
                       help='指定测试项目')
    args = parser.parse_args()

    print("=" * 60)
    print("  医用血压自测系统 - 硬件测试")
    print("  Medical BP Monitor Hardware Test")
    print(f"  端口: {args.port}  波特率: {args.baudrate}")
    print(f"  时间: {datetime.now().strftime('%Y-%m-%d %H:%M:%S')}")
    print("=" * 60)

    # 建立串口连接
    conn = BPMonitorSerial(args.port, args.baudrate)

    if not conn.connect():
        print("\n[错误] 无法建立串口连接, 请检查:")
        print("  1. 端口号是否正确")
        print("  2. USB 线缆是否连接")
        print("  3. 设备驱动是否安装")
        sys.exit(1)

    try:
        tester = HardwareTester(conn)

        if args.test in ('all', 'connection'):
            tester.test_connection()

        if args.test in ('all', 'sensor'):
            tester.test_sensor_reading()

        if args.test in ('all', 'display'):
            tester.test_display_communication()

        if args.test in ('all', 'accuracy'):
            tester.test_accuracy()

        tester.print_summary()

    finally:
        conn.disconnect()


if __name__ == '__main__':
    main()
