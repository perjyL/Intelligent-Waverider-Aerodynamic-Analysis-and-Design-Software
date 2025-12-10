#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
统一CGAN生成器调度器 - 主程序
支持三种不同的生成器模型
"""

import os
from model_dispatcher import ModelDispatcher

# ============================================================================
# 模型类型选择和条件输入
# ============================================================================
model_type = 1               # 模型类型: 0=standalone_deployment0, 1=standalone_deployment1, 2=standalone_deployment2

# 条件输入（五个参数，所有模型共用）
# 数值范围基于原始训练数据集：
# - 马赫数: [5.0, 10.0]
# - 升阻比: [4.0, 15.0] 
# - 升力系数: [20.0, 90.0]
# - 长宽比: [1.5, 2.0]
# - 容积率: [0.03, 0.10]
mach_number = 7.5        # 马赫数 (范围: 5.0 ~ 10.0)
lift_drag_ratio = 10.0   # 升阻比 (范围: 4.0 ~ 15.0)
lift_coefficient = 60.0  # 升力系数 (范围: 20.0 ~ 90.0)
aspect_ratio = 1.7       # 长宽比 (范围: 1.5 ~ 2.0)
volume_ratio = 0.055     # 容积率 (范围: 0.03 ~ 0.10)

# ============================================================================
# 初始化调度器并生成CST参数
# ============================================================================
dispatcher = ModelDispatcher()

cst_1, cst_2, cst_3, cst_4 = dispatcher.generate(
    model_type=model_type,
    mach_number=mach_number,
    lift_drag_ratio=lift_drag_ratio,
    lift_coefficient=lift_coefficient,
    aspect_ratio=aspect_ratio,
    volume_ratio=volume_ratio
)

# ============================================================================
# 输出结果（只打印四个CST参数）
# ============================================================================
print(f"{cst_1:.6f}, {cst_2:.6f}, {cst_3:.6f}, {cst_4:.6f}")