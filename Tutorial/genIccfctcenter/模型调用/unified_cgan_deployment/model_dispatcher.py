#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
模型调度器 - 根据输入类型选择对应的生成器模型
"""

import os
from generator_model0 import Generator0
from generator_model1 import Generator1  
from generator_model2 import Generator2


class ModelDispatcher:
    """统一的模型调度器"""
    
    def __init__(self):
        """初始化三个生成器"""
        self.script_dir = os.path.dirname(os.path.abspath(__file__))
        
        # 初始化三个生成器
        self.generator0 = Generator0(os.path.join(self.script_dir, 'model', 'generator_model0.pdparams'))
        self.generator1 = Generator1(os.path.join(self.script_dir, 'model', 'generator_model1.pdparams'))
        self.generator2 = Generator2(os.path.join(self.script_dir, 'model', 'generator_model2.pdparams'))
    
    def generate(self, model_type, mach_number, lift_drag_ratio, lift_coefficient, aspect_ratio, volume_ratio):
        """
        根据模型类型生成CST参数
        
        Args:
            model_type (int): 模型类型 (0, 1, 2)
            mach_number (float): 马赫数
            lift_drag_ratio (float): 升阻比
            lift_coefficient (float): 升力系数
            aspect_ratio (float): 长宽比
            volume_ratio (float): 容积率
            
        Returns:
            tuple: (CST_1, CST_2, CST_3, CST_4) 四个CST参数
        """
        if model_type == 0:
            return self.generator0.generate(mach_number, lift_drag_ratio, lift_coefficient, aspect_ratio, volume_ratio)
        elif model_type == 1:
            return self.generator1.generate(mach_number, lift_drag_ratio, lift_coefficient, aspect_ratio, volume_ratio)
        elif model_type == 2:
            return self.generator2.generate(mach_number, lift_drag_ratio, lift_coefficient, aspect_ratio, volume_ratio)
        else:
            raise ValueError(f"不支持的模型类型: {model_type}，请选择 0, 1, 或 2")