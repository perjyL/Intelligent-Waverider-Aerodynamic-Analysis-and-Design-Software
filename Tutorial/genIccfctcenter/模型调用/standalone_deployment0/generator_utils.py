#!/usr/bin/env python
# -*- coding: utf-8 -*-
"""
生成器工具模块
包含所有必需的网络定义和函数
"""

import paddle
import paddle.nn as nn
import numpy as np
import os


class Generator_CST_FC_v1(nn.Layer):
    """CST参数生成器网络"""
    def __init__(self, z_dim=12, condition_dim=5, cst_dim=3):
        super(Generator_CST_FC_v1, self).__init__()
        
        input_dim = z_dim + condition_dim  # 12 + 5 = 17
        
        self.fc_network = nn.Sequential(
            nn.Linear(input_dim, 128),
            nn.BatchNorm1D(128),
            nn.ReLU(),
            
            nn.Linear(128, 256),
            nn.BatchNorm1D(256),
            nn.ReLU(),
            
            nn.Linear(256, 128),
            nn.BatchNorm1D(128),
            nn.ReLU(),
            
            nn.Linear(128, 64),
            nn.BatchNorm1D(64),
            nn.ReLU(),
            
            nn.Linear(64, cst_dim),
            nn.Sigmoid()
        )

    def forward(self, noise, conditions):
        x = paddle.concat([noise, conditions], axis=1)
        cst_params = self.fc_network(x)
        return cst_params


def denormalize_cst_params(normalized_params):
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


class StandaloneGenerator:
    """独立生成器类"""
    
    def __init__(self, model_path):
        paddle.set_device('cpu')
        
        self.generator = Generator_CST_FC_v1()
        
        # 加载模型
        state_dict = paddle.load(model_path)
        self.generator.set_state_dict(state_dict)
        self.generator.eval()
    
    def generate(self, conditions):
        """生成CST参数"""
        conditions_tensor = paddle.to_tensor([conditions], dtype='float32')
        noise = paddle.randn([1, 12], dtype='float32')
        
        with paddle.no_grad():
            cst_params = self.generator(noise, conditions_tensor)
        
        cst_params_np = cst_params.numpy()[0]
        result = denormalize_cst_params(cst_params_np)
        
        return result