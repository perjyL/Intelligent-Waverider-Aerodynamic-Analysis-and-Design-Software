#!/usr/bin/env python
# -*- coding: utf-8 -*-
"""
简洁的翼型生成器 - 主调用文件
功能：输入条件 → 生成CST参数 → 输出结果
"""

import os
from generator_utils import StandaloneGenerator

# 模型文件相对路径
MODEL_PATH = os.path.join(os.path.dirname(__file__), "generator_model.pdparams")

# 条件输入（5个参数）
conditions = [0.5, 0.3, 0.8, 0.2, 0.9]

# 初始化生成器并生成结果
generator = StandaloneGenerator(MODEL_PATH)
result = generator.generate(conditions)

# 输出四个CST参数
print(result['CST_1'])
print(result['CST_2']) 
print(result['CST_3'])
print(result['CST_4'])