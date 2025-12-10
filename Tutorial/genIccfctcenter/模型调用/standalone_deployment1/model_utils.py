#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
模型工具文件 - 包含生成器网络定义和归一化函数
"""

import os
import paddle
import paddle.nn as nn
import numpy as np


class Generator_CST_Simple(nn.Layer):
    """简化版CST生成器"""
    
    def __init__(self, noise_dim=12, condition_dim=5, output_dim=3):
        super(Generator_CST_Simple, self).__init__()
        
        self.noise_dim = noise_dim
        self.condition_dim = condition_dim
        self.output_dim = output_dim
        input_dim = noise_dim + condition_dim
        
        self.fc_network = nn.Sequential(
            nn.Linear(input_dim, 128),
            nn.BatchNorm1D(128),
            nn.ReLU(),
            nn.Dropout(0.05),
            
            nn.Linear(128, 64),
            nn.BatchNorm1D(64),
            nn.ReLU(),
            nn.Dropout(0.05),
            
            nn.Linear(64, 32),
            nn.BatchNorm1D(32),
            nn.ReLU(),
            
            nn.Linear(32, output_dim),
            nn.Sigmoid()
        )
    
    def forward(self, noise, conditions):
        x = paddle.concat([noise, conditions], axis=1)
        cst_params = self.fc_network(x)
        return cst_params


def normalize_conditions(mach, lift_drag, lift_coef, aspect, volume):
    """
    归一化条件信号到[0,1] - 硬编码训练时的范围
    """
    mach_norm = (mach - 5.0) / (10.0 - 5.0)
    lift_drag_norm = (lift_drag - 4.0) / (15.0 - 4.0)
    lift_coef_norm = (lift_coef - 20.0) / (90.0 - 20.0)
    aspect_norm = (aspect - 1.5) / (2.0 - 1.5)
    volume_norm = (volume - 0.03) / (0.10 - 0.03)
    
    return mach_norm, lift_drag_norm, lift_coef_norm, aspect_norm, volume_norm


def denormalize_cst(cst_norm):
    """
    反归一化CST参数从[0,1]到实际值 - 硬编码训练时的范围
    """
    cst_1 = cst_norm[0] * (75.0 - 70.0) + 70.0
    cst_2 = 60.0  # 固定值
    cst_3 = cst_norm[2] * (0.40 - 0.10) + 0.10
    
    return cst_1, cst_2, cst_3


def load_generator(model_path):
    """
    加载训练好的生成器模型
    """
    generator = Generator_CST_Simple(
        noise_dim=12,
        condition_dim=5,
        output_dim=3
    )
    
    if not os.path.exists(model_path):
        raise FileNotFoundError(f"模型文件不存在: {model_path}")
    
    state_dict = paddle.load(model_path)
    generator.set_state_dict(state_dict)
    generator.eval()
    
    return generator


def generate_cst_parameters(generator, mach, lift_drag, lift_coef, aspect, volume):
    """
    生成CST参数
    
    Returns:
        tuple: (CST_1, CST_2, CST_3, CST_4) 四个CST参数
    """
    # 归一化条件信号
    conditions_norm = normalize_conditions(mach, lift_drag, lift_coef, aspect, volume)
    
    # 生成噪声和条件张量
    noise = paddle.randn([1, 12], dtype='float32')
    conditions = paddle.to_tensor(
        np.array(conditions_norm, dtype=np.float32).reshape(1, -1),
        dtype='float32'
    )
    
    # 生成CST参数
    with paddle.no_grad():
        cst_normalized = generator(noise, conditions)
    
    # 反归一化
    cst_norm_np = cst_normalized.numpy()[0]
    cst_1, cst_2, cst_3 = denormalize_cst(cst_norm_np)
    
    # CST_4固定为0
    cst_4 = 0.0
    
    return cst_1, cst_2, cst_3, cst_4
