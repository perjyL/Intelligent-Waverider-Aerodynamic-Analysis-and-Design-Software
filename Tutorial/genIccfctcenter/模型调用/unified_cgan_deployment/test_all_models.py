#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
测试所有三个模型的示例脚本
"""

import os
from model_dispatcher import ModelDispatcher

# 条件输入参数
mach_number = 7.5        # 马赫数 (范围: 5.0 ~ 10.0)
lift_drag_ratio = 10.0   # 升阻比 (范围: 4.0 ~ 15.0)
lift_coefficient = 60.0  # 升力系数 (范围: 20.0 ~ 90.0)
aspect_ratio = 1.7       # 长宽比 (范围: 1.5 ~ 2.0)
volume_ratio = 0.055     # 容积率 (范围: 0.03 ~ 0.10)

# 初始化调度器
dispatcher = ModelDispatcher()

print("=== 统一CGAN生成器测试 ===")
print(f"输入条件:")
print(f"  马赫数: {mach_number}")
print(f"  升阻比: {lift_drag_ratio}")
print(f"  升力系数: {lift_coefficient}")
print(f"  长宽比: {aspect_ratio}")
print(f"  容积率: {volume_ratio}")
print()

# 测试所有三个模型
for model_type in [0, 1, 2]:
    print(f"--- 模型类型 {model_type} ---")
    
    cst_1, cst_2, cst_3, cst_4 = dispatcher.generate(
        model_type=model_type,
        mach_number=mach_number,
        lift_drag_ratio=lift_drag_ratio,
        lift_coefficient=lift_coefficient,
        aspect_ratio=aspect_ratio,
        volume_ratio=volume_ratio
    )
    
    print(f"CST参数: {cst_1:.6f}, {cst_2:.6f}, {cst_3:.6f}, {cst_4:.6f}")
    print()