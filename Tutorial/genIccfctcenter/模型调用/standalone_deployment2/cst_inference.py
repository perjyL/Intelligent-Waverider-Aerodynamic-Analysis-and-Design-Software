#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
CST-CGAN 推理脚本 - 精简版
输入5个条件参数，输出4个CST参数
"""

import numpy as np
from pathlib import Path
import paddle
from cst_generator import Generator_CST_FC_v1


def main():
    """主函数"""
    # =====================================================
    # 用户输入参数（直接在代码中修改这里的数值）
    # =====================================================
    mach = 7.5          # 马赫数 (范围 5.0-10.0)
    lift_drag = 9.0     # 升阻比 (范围 6.0-11.0)
    lift_coeff = 40.0   # 升力系数 (范围 30.0-50.0)
    aspect_ratio = 2.6  # 长宽比 (范围 2.0-3.5)
    volume_ratio = 0.08 # 容积率 (范围 0.06-0.10)
    # =====================================================
    
    # 硬编码的训练时归一化范围
    norm_ranges = {
        'mach': (5.0075, 9.9925),
        'lift_drag': (8.383, 10.276),
        'lift_coefficient': (34.0, 49.5),
        'aspect_ratio': (2.16, 3.11),
        'volume_ratio': (0.068, 0.098)
    }
    
    # CST参数反归一化范围
    cst_ranges = np.array([
        [70.0, 0.0, 0.1],  # min_vals: CST_1, CST_3, CST_4
        [75.0, 0.0, 0.4]   # max_vals: CST_1, CST_3, CST_4
    ])
    
    # 加载模型
    model_path = Path(__file__).parent / "model" / "generator_model.pdparams"
    generator = Generator_CST_FC_v1(z_dim=12, condition_dim=5, cst_dim=3)
    state_dict = paddle.load(str(model_path))
    generator.set_state_dict(state_dict)
    generator.eval()
    
    # 归一化条件信号
    conditions = []
    conditions.append((mach - norm_ranges['mach'][0]) / (norm_ranges['mach'][1] - norm_ranges['mach'][0]))
    conditions.append((lift_drag - norm_ranges['lift_drag'][0]) / (norm_ranges['lift_drag'][1] - norm_ranges['lift_drag'][0]))
    conditions.append((lift_coeff - norm_ranges['lift_coefficient'][0]) / (norm_ranges['lift_coefficient'][1] - norm_ranges['lift_coefficient'][0]))
    conditions.append((aspect_ratio - norm_ranges['aspect_ratio'][0]) / (norm_ranges['aspect_ratio'][1] - norm_ranges['aspect_ratio'][0]))
    conditions.append((volume_ratio - norm_ranges['volume_ratio'][0]) / (norm_ranges['volume_ratio'][1] - norm_ranges['volume_ratio'][0]))
    
    # 限制在[0,1]范围内
    conditions = [np.clip(c, 0.0, 1.0) for c in conditions]
    conditions_tensor = paddle.to_tensor(np.array(conditions, dtype=np.float32).reshape(1, -1))
    
    # 生成噪声
    noise = np.random.normal(0, 1, (1, 12)).astype(np.float32)
    noise_tensor = paddle.to_tensor(noise)
    
    # 模型推理
    with paddle.no_grad():
        cst_params_norm = generator(noise_tensor, conditions_tensor)
    
    # 反归一化CST参数
    cst_params_norm = cst_params_norm.numpy().squeeze()
    min_vals = cst_ranges[0].astype(np.float32)
    max_vals = cst_ranges[1].astype(np.float32)
    cst_params = cst_params_norm * (max_vals - min_vals) + min_vals
    
    # 输出完整的4个CST参数
    print(f"CST_1: {cst_params[0]:.6f}")
    print(f"CST_2: 60.000000")  # 固定值
    print(f"CST_3: {cst_params[1]:.6f}")
    print(f"CST_4: {cst_params[2]:.6f}")


if __name__ == "__main__":
    main()