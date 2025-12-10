#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
生成器模型2 - 对应锥导乘波体standalone_deployment2
"""

import os
import numpy as np
import paddle
from common_utils import *


class Generator2:
    """生成器2 - 基于standalone_deployment2的实现"""
    
    def __init__(self, model_path):
        """初始化生成器2"""
        paddle.set_device('cpu')
        
        self.generator = load_paddle_model(
            model_path,
            Generator_CST_FC_v1,
            z_dim=12,
            condition_dim=5,
            cst_dim=3
        )
    
    def generate(self, mach_number, lift_drag_ratio, lift_coefficient, aspect_ratio, volume_ratio):
        """
        生成CST参数
        
        Args:
            mach_number (float): 马赫数 (范围: 5.00 ~ 9.99)
            lift_drag_ratio (float): 升阻比 (范围: 4.70 ~ 9.96)
            lift_coefficient (float): 升力系数 (范围: 34.0 ~ 49.5)
            aspect_ratio (float): 长宽比 (范围: 2.16 ~ 3.11)
            volume_ratio (float): 容积率 (范围: 0.068 ~ 0.098)
            
        Returns:
            tuple: (CST_1, CST_2, CST_3, CST_4) 四个CST参数 

            CST_1: a.y (点a的y坐标，a在y轴上，x=0)
            CST_2: 1-t (补充参数)
            CST_3: b.y (点b的y坐标，b在单位圆第四象限)
            CST_4: t (点c在线段a->b上的参数，t∈[0.1,0.9])

        """
        # 基于OPT1数据集的实际归一化范围
        norm_ranges = {
            'mach': (5.003, 9.989),         # 马赫数 (dv.csv第5列实际范围)
            'lift_drag': (4.703, 9.959),    # 升阻比 (fc.csv第1列实际范围)
            'lift_coefficient': (34.0, 49.5),  # 升力系数 (CFD计算结果)
            'aspect_ratio': (2.16, 3.11),      # 展弦比 (CFD计算结果)
            'volume_ratio': (0.068, 0.098)     # 体积比 (CFD计算结果)
        }
        
        # 归一化条件信号
        conditions = []
        conditions.append((mach_number - norm_ranges['mach'][0]) / (norm_ranges['mach'][1] - norm_ranges['mach'][0]))
        conditions.append((lift_drag_ratio - norm_ranges['lift_drag'][0]) / (norm_ranges['lift_drag'][1] - norm_ranges['lift_drag'][0]))
        conditions.append((lift_coefficient - norm_ranges['lift_coefficient'][0]) / (norm_ranges['lift_coefficient'][1] - norm_ranges['lift_coefficient'][0]))
        conditions.append((aspect_ratio - norm_ranges['aspect_ratio'][0]) / (norm_ranges['aspect_ratio'][1] - norm_ranges['aspect_ratio'][0]))
        conditions.append((volume_ratio - norm_ranges['volume_ratio'][0]) / (norm_ranges['volume_ratio'][1] - norm_ranges['volume_ratio'][0]))
        
        # 限制在[0,1]范围内
        conditions = [np.clip(c, 0.0, 1.0) for c in conditions]
        
        conditions_tensor = paddle.to_tensor(
            np.array(conditions, dtype=np.float32).reshape(1, -1),
            dtype='float32'
        )
        
        # 生成噪声
        noise = np.random.normal(0, 1, (1, 12)).astype(np.float32)
        noise_tensor = paddle.to_tensor(noise)
        
        # 模型推理
        with paddle.no_grad():
            cst_params_norm = self.generator(noise_tensor, conditions_tensor)
        
        # CST参数反归一化范围 (基于dv.csv第1、3、4列的实际范围)
        # 注意：模型生成3个参数，对应CST_1、CST_3、CST_4，CST_2通过公式计算
        cst_ranges = np.array([
            [-0.895252, -0.899784, 0.500987],  # min_vals: CST_1, CST_3, CST_4
            [-0.001842, -0.001795, 0.899140]   # max_vals: CST_1, CST_3, CST_4
        ])
        
        # 反归一化CST参数
        cst_params_norm = cst_params_norm.numpy().squeeze()
        min_vals = cst_ranges[0].astype(np.float32)
        max_vals = cst_ranges[1].astype(np.float32)
        cst_params = cst_params_norm * (max_vals - min_vals) + min_vals
        
        # 提取生成的CST参数
        cst_1 = cst_params[0]  # 第1列
        cst_3 = cst_params[1]  # 第3列  
        cst_4 = cst_params[2]  # 第4列
        
        # 计算CST_2 = 1 - CST_4
        cst_2 = 1.0 - cst_4
        
        return cst_1, cst_2, cst_3, cst_4