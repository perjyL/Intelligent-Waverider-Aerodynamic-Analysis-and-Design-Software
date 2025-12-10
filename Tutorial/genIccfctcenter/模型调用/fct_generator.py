#!/usr/bin/env python3
"""
直接接收三个参数生成fct.dat文件的脚本
基于generator_analyzer.py简化而来

参数说明：
- a_y: 点a的y坐标 (a在y轴上，x=0)
- b_y: 点b的y坐标 (b在单位圆第四象限)  
- t: 点c在线段a->b上的参数位置 (0.1-0.9)
"""

import os
import math
from dataclasses import dataclass
from typing import Tuple


@dataclass
class Point:
    x: float
    y: float


def params_to_points(a_y: float, b_y: float, t: float) -> Tuple[Point, Point, Point]:
    """
    将三个参数转换为abc三个点
    
    Args:
        a_y: 点a的y坐标 (a在y轴上，x=0)
        b_y: 点b的y坐标 (b在单位圆第四象限)  
        t: 点c在线段a->b上的参数位置
    
    Returns:
        (点a, 点c, 点b)
    """
    # 点a：在y轴上 (x=0)
    a = Point(0.0, a_y)
    
    # 点b：在单位圆第四象限，已知b.y，计算b.x
    b_x = math.sqrt(max(0.0, 1.0 - b_y * b_y))  # 第四象限 x>0
    b = Point(b_x, b_y)
    
    # 点c：在线段a->b上，参数为t
    c_x = a.x + (b.x - a.x) * t
    c_y = a.y + (b.y - a.y) * t
    c = Point(c_x, c_y)
    
    return a, c, b


def fit_cubic(a: Point, c: Point, b: Point):
    """拟合三次多项式 y = A*x^3 + B*x^2 + C*x + D
    约束：y(0) = a.y, y'(0) = 0, y(c.x) = c.y, y(b.x) = b.y
    """
    D = a.y
    C = 0.0  # y'(0) = 0
    
    x1, y1 = c.x, c.y
    x2, y2 = b.x, b.y
    
    # 解线性方程组求A,B
    det = x1**3 * x2**2 - x2**3 * x1**2
    if abs(det) < 1e-12:
        # 退化情况
        B = (y2 - D) / (x2**2) if x2 != 0 else 0.0
        A = 0.0
    else:
        A = ((y1 - D) * x2**2 - (y2 - D) * x1**2) / det
        B = ((y2 - D) * x1**3 - (y1 - D) * x2**3) / det
    
    return A, B, C, D


def cubic_eval(coeffs, x):
    """计算三次多项式在x处的值"""
    A, B, C, D = coeffs
    return ((A * x + B) * x + C) * x + D


def sample_curve_uniform(a: Point, b: Point, coeffs, n: int = 50):
    """在三次样条曲线上进行均匀采样"""
    samples = []
    for i in range(n):
        t = i / (n - 1)
        x = a.x + (b.x - a.x) * t
        y = cubic_eval(coeffs, x)
        samples.append((x, y))
    return samples


def write_fct_dat(samples, filepath: str):
    """写入fct.dat格式文件"""
    with open(filepath, 'w') as f:
        f.write("VARIABLES = x,y,z\n")
        for x, y in samples:
            f.write(f"-1.0  {x:15.9E} {y:15.9E}\n")


def generate_fct_dat(a_y: float, b_y: float, t: float, output_path: str = "fct.dat"):
    """
    根据三个参数生成fct.dat文件
    
    Args:
        a_y: 点a的y坐标 (范围: -0.9 到 -0.1)
        b_y: 点b的y坐标 (范围: -0.9 到 -0.1)
        t: 点c的参数位置 (范围: 0.1 到 0.9)
        output_path: 输出文件路径
    
    Returns:
        bool: 成功返回True，失败返回False
    """
    try:
        print(f"输入参数: a_y={a_y:.6f}, b_y={b_y:.6f}, t={t:.6f}")
        
        # 参数验证
        if not (-0.9 <= a_y <= -0.1):
            print(f"⚠️  警告: a_y={a_y:.6f} 超出建议范围 [-0.9, -0.1]")
        if not (-0.9 <= b_y <= -0.1):
            print(f"⚠️  警告: b_y={b_y:.6f} 超出建议范围 [-0.9, -0.1]")
        if not (0.1 <= t <= 0.9):
            print(f"⚠️  警告: t={t:.6f} 超出建议范围 [0.1, 0.9]")
        
        # 1. 根据参数生成三个点
        a, c, b = params_to_points(a_y, b_y, t)
        print(f"生成三点:")
        print(f"  点a: ({a.x:.6f}, {a.y:.6f})")
        print(f"  点c: ({c.x:.6f}, {c.y:.6f})")
        print(f"  点b: ({b.x:.6f}, {b.y:.6f})")
        
        # 2. 拟合三次多项式
        coeffs = fit_cubic(a, c, b)
        print(f"三次多项式: y = {coeffs[0]:.6f}x³ + {coeffs[1]:.6f}x² + {coeffs[2]:.6f}x + {coeffs[3]:.6f}")
        
        # 3. 采样并生成fct.dat
        samples = sample_curve_uniform(a, b, coeffs, 50)
        write_fct_dat(samples, output_path)
        
        print(f"✅ 成功生成fct.dat文件: {output_path}")
        print(f"📊 包含 {len(samples)} 个采样点")
        
        return True
        
    except Exception as e:
        print(f"❌ 生成失败: {str(e)}")
        return False


def main():
    """主函数：在这里填入您的参数"""
    
    print("=== fct.dat生成器 ===")
    print("基于三个参数生成fct.dat文件")
    print()
    
    # ========================================
    # 在这里填入您的参数值
    # ========================================
    
    a_y = -0.263006   # 点a的y坐标 (建议范围: -0.9 到 -0.1)
    b_y = -0.076710   # 点b的y坐标 (建议范围: -0.9 到 -0.1)  
    t = 0.501548      # 点c的参数位置 (建议范围: 0.1 到 0.9)
    
    output_file = "fct.dat"  # 输出文件名
    
    # ========================================
    # 生成fct.dat文件
    # ========================================
    generate_fct_dat(a_y, b_y, t, output_file)
    

if __name__ == "__main__":
    main()