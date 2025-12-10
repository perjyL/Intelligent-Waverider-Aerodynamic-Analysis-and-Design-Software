#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
生成器模型1 - 对应 单后掠角乘波体
"""

import os
import numpy as np
import paddle
from common_utils import *


class Generator1:
    """生成器1 - 基于standalone_deployment1的实现"""
    
    def __init__(self, model_path):
        """初始化生成器1"""
        paddle.set_device('cpu')
        
        self.generator = load_paddle_model(
            model_path, 
            Generator_CST_Simple,
            noise_dim=12,
            condition_dim=5,
            output_dim=3
        )
    
    def generate(self, mach_number, lift_drag_ratio, lift_coefficient, aspect_ratio, volume_ratio):
        """
        生成CST参数
        
        Args:
            mach_number (float): 马赫数 (范围: 5.00 ~ 10.00)
            lift_drag_ratio (float): 升阻比 (范围: 8.78 ~ 11.27)
            lift_coefficient (float): 升力系数 (范围: 36.62 ~ 63.99)
            aspect_ratio (float): 长宽比 (范围: 1.54 ~ 2.00)
            volume_ratio (float): 容积率 (范围: 0.037 ~ 0.100)
            
        Returns:
            tuple: (CST_1, CST_2, CST_3, CST_4) 四个CST参数
        """
        # 归一化条件信号
        conditions_norm = normalize_conditions_model1(
            mach_number, lift_drag_ratio, lift_coefficient, aspect_ratio, volume_ratio
        )
        
        # 生成噪声和条件张量
        noise = paddle.randn([1, 12], dtype='float32')
        conditions = paddle.to_tensor(
            np.array(conditions_norm, dtype=np.float32).reshape(1, -1),
            dtype='float32'
        )
        
        # 生成CST参数
        with paddle.no_grad():
            cst_normalized = self.generator(noise, conditions)
        
        # 反归一化
        cst_norm_np = cst_normalized.numpy()[0]
        cst_1, cst_2, cst_3 = denormalize_cst_model1(cst_norm_np)
        
        # CST_4固定为0
        cst_4 = 0.0
        
        return cst_1, cst_2, cst_3, cst_4