#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
公共工具模块 - 包含所有模型需要的网络定义和工具函数
"""

import paddle
import paddle.nn as nn
import numpy as np
import os


# ============================================================================
# 网络架构定义 (三个模型共用的基础架构)
# ============================================================================

class Generator_CST_FC_v1(nn.Layer):
    """CST参数生成器网络 - 适用于模型0和模型2"""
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


class Generator_CST_Simple(nn.Layer):
    """简化版CST生成器 - 适用于模型1"""
    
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


# ============================================================================
# 归一化和反归一化工具函数
# ============================================================================

def normalize_conditions_model1(mach, lift_drag, lift_coef, aspect, volume):
    """
    归一化条件信号到[0,1] - 适用于模型1
    
    训练数据范围:
    - 马赫数: [5.0, 10.0]
    - 升阻比: [4.0, 15.0] 
    - 升力系数: [20.0, 90.0]
    - 长宽比: [1.5, 2.0]
    - 容积率: [0.03, 0.10]
    """
    mach_norm = (mach - 5.0) / (10.0 - 5.0)
    lift_drag_norm = (lift_drag - 4.0) / (15.0 - 4.0)
    lift_coef_norm = (lift_coef - 20.0) / (90.0 - 20.0)
    aspect_norm = (aspect - 1.5) / (2.0 - 1.5)
    volume_norm = (volume - 0.03) / (0.10 - 0.03)
    
    return mach_norm, lift_drag_norm, lift_coef_norm, aspect_norm, volume_norm


def normalize_conditions_model2(mach, lift_drag, lift_coef, aspect, volume):
    """
    归一化条件信号到[0,1] - 适用于模型2
    
    实际训练时的精确范围:
    - 马赫数: [5.0075, 9.9925]
    - 升阻比: [8.383, 10.276]
    - 升力系数: [34.0, 49.5]
    - 长宽比: [2.16, 3.11]
    - 容积率: [0.068, 0.098]
    """
    norm_ranges = {
        'mach': (5.0075, 9.9925),
        'lift_drag': (8.383, 10.276),
        'lift_coefficient': (34.0, 49.5),
        'aspect_ratio': (2.16, 3.11),
        'volume_ratio': (0.068, 0.098)
    }
    
    conditions = []
    conditions.append((mach - norm_ranges['mach'][0]) / (norm_ranges['mach'][1] - norm_ranges['mach'][0]))
    conditions.append((lift_drag - norm_ranges['lift_drag'][0]) / (norm_ranges['lift_drag'][1] - norm_ranges['lift_drag'][0]))
    conditions.append((lift_coef - norm_ranges['lift_coefficient'][0]) / (norm_ranges['lift_coefficient'][1] - norm_ranges['lift_coefficient'][0]))
    conditions.append((aspect - norm_ranges['aspect_ratio'][0]) / (norm_ranges['aspect_ratio'][1] - norm_ranges['aspect_ratio'][0]))
    conditions.append((volume - norm_ranges['volume_ratio'][0]) / (norm_ranges['volume_ratio'][1] - norm_ranges['volume_ratio'][0]))
    
    # 限制在[0,1]范围内
    conditions = [np.clip(c, 0.0, 1.0) for c in conditions]
    
    return conditions


def denormalize_cst_model1(cst_norm):
    """
    反归一化CST参数从[0,1]到实际值 - 适用于模型1
    """
    cst_1 = cst_norm[0] * (75.0 - 70.0) + 70.0
    cst_2 = 60.0  # 固定值
    cst_3 = cst_norm[2] * (0.40 - 0.10) + 0.10
    
    return cst_1, cst_2, cst_3


def denormalize_cst_model2(cst_params_norm):
    """
    反归一化CST参数从[0,1]到实际值 - 适用于模型2
    """
    cst_ranges = np.array([
        [70.0, 0.0, 0.1],  # min_vals: CST_1, CST_3, CST_4
        [75.0, 0.0, 0.4]   # max_vals: CST_1, CST_3, CST_4
    ])
    
    min_vals = cst_ranges[0].astype(np.float32)
    max_vals = cst_ranges[1].astype(np.float32)
    cst_params = cst_params_norm * (max_vals - min_vals) + min_vals
    
    return cst_params[0], 60.0, cst_params[1], cst_params[2]  # CST_1, CST_2固定60, CST_3, CST_4


# ============================================================================
# 模型加载工具函数
# ============================================================================

def load_paddle_model(model_path, model_class, **kwargs):
    """
    通用的Paddle模型加载函数
    """
    if not os.path.exists(model_path):
        raise FileNotFoundError(f"模型文件不存在: {model_path}")
    
    model = model_class(**kwargs)
    state_dict = paddle.load(model_path)
    model.set_state_dict(state_dict)
    model.eval()
    
    return model