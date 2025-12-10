#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
生成器模型0 - 对应 双后掠角乘波体
"""

import os
import numpy as np
import paddle
from common_utils import *


class Generator0:
    """生成器0 - 基于standalone_deployment0的实现"""
    
    def __init__(self, model_path):
        """初始化生成器0"""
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
            mach_number (float): 马赫数 (范围: 5.01 ~ 9.99)
            lift_drag_ratio (float): 升阻比 (范围: 8.38 ~ 10.28)
            lift_coefficient (float): 升力系数 (范围: 34.04 ~ 49.44)
            aspect_ratio (float): 长宽比 (范围: 2.16 ~ 3.10)
            volume_ratio (float): 容积率 (范围: 0.068 ~ 0.098)
            
        Returns:
            tuple: (CST_1, CST_2, CST_3, CST_4) 四个CST参数  
        """
        # 使用输入条件（根据原始代码，可能需要某种形式的归一化或转换）
        # 注意：模型0的原始实现使用固定条件值 [0.5, 0.3, 0.8, 0.2, 0.9]
        # 这里尝试将输入参数映射到[0,1]范围，但可能需要根据实际训练情况调整
        # 
        # 参考范围（可能需要验证）:
        # - 马赫数: [5.0, 10.0] -> 归一化除以5.0
        # - 升阻比: [4.0, 15.0] -> 归一化除以11.0  
        # - 升力系数: [20.0, 90.0] -> 归一化除以70.0
        # - 长宽比: [1.5, 2.0] -> 归一化除以0.5
        # - 容积率: [0.03, 0.10] -> 归一化除以0.07
        conditions = [
            (mach_number - 5.0) / 5.0,          # 简单归一化
            (lift_drag_ratio - 4.0) / 11.0,
            (lift_coefficient - 20.0) / 70.0,
            (aspect_ratio - 1.5) / 0.5,
            (volume_ratio - 0.03) / 0.07
        ]
        
        conditions_tensor = paddle.to_tensor([conditions], dtype='float32')
        noise = paddle.randn([1, 12], dtype='float32')
        
        with paddle.no_grad():
            cst_params = self.generator(noise, conditions_tensor)
        
        cst_params_np = cst_params.numpy()[0]
        result = self._denormalize_cst_params(cst_params_np)
        
        return result['CST_1'], result['CST_2'], result['CST_3'], result['CST_4']
    
    def _denormalize_cst_params(self, normalized_params):
        """将归一化参数转换为物理参数"""
        physical_min = np.array([70.0, 0.10, 0.50])  # CST_1, CST_3, CST_4
        physical_max = np.array([75.0, 0.20, 0.80])  # CST_1, CST_3, CST_4
        
        cst_1_physical = float(normalized_params[0]) * (physical_max[0] - physical_min[0]) + physical_min[0]
        cst_3_physical = float(normalized_params[1]) * (physical_max[1] - physical_min[1]) + physical_min[1]
        cst_4_physical = float(normalized_params[2]) * (physical_max[2] - physical_min[2]) + physical_min[2]
        
        return {
            'CST_1': cst_1_physical,
            'CST_2': 60.0,  # 固定值
            'CST_3': cst_3_physical,
            'CST_4': cst_4_physical
        }