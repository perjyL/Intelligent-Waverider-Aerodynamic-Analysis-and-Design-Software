# 统一CGAN生成器部署

这个文件夹包含了三个不同的CGAN生成器模型的统一实现，可以通过一个简单的参数选择使用不同的模型。

## 文件结构

```
unified_cgan_deployment/
├── main.py                    # 主程序入口
├── model_dispatcher.py       # 模型调度器
├── generator_model0.py       # 生成器模型0 (对应standalone_deployment0)
├── generator_model1.py       # 生成器模型1 (对应standalone_deployment1)
├── generator_model2.py       # 生成器模型2 (对应standalone_deployment2)
├── common_utils.py           # 公共工具函数和网络定义
├── README.md                 # 说明文档
└── model/                    # 模型文件夹
    ├── generator_model0.pdparams  # 模型0的参数文件
    ├── generator_model1.pdparams  # 模型1的参数文件
    └── generator_model2.pdparams  # 模型2的参数文件
```

## 使用方法

### 1. 编辑main.py中的参数

```python
# 选择模型类型
model_type = 1  # 0=standalone_deployment0, 1=standalone_deployment1, 2=standalone_deployment2

# 设置五个条件参数
mach_number = 7.5        # 马赫数 (范围: 5.0 ~ 10.0)
lift_drag_ratio = 10.0   # 升阻比 (范围: 4.0 ~ 15.0)
lift_coefficient = 60.0  # 升力系数 (范围: 20.0 ~ 90.0)
aspect_ratio = 1.7       # 长宽比 (范围: 1.5 ~ 2.0)
volume_ratio = 0.055     # 容积率 (范围: 0.03 ~ 0.10)
```

### 2. 运行程序

```bash
python main.py
```

### 3. 输出结果

程序将输出四个CST参数，格式如下：
```
72.345678, 60.000000, 0.234567, 0.345678
```

## 模型说明

- **模型0 (model_type=0)**: 对应原始的standalone_deployment0，使用Generator_CST_FC_v1网络
  - 条件参数建议范围: 马赫数 [5.0~10.0], 升阻比 [4.0~15.0], 升力系数 [20.0~90.0], 长宽比 [1.5~2.0], 容积率 [0.03~0.10]
  - 注意：此模型的原始实现使用固定条件值，当前版本尝试映射输入参数

- **模型1 (model_type=1)**: 对应原始的standalone_deployment1，使用Generator_CST_Simple网络
  - 条件参数训练范围: 马赫数 [5.0~10.0], 升阻比 [4.0~15.0], 升力系数 [20.0~90.0], 长宽比 [1.5~2.0], 容积率 [0.03~0.10]

- **模型2 (model_type=2)**: 对应原始的standalone_deployment2，使用Generator_CST_FC_v1网络
  - 条件参数精确训练范围: 
    - 马赫数: [5.0075~9.9925] (建议: [5.0~10.0])
    - 升阻比: [8.383~10.276] (建议: [6.0~11.0])  
    - 升力系数: [34.0~49.5] (建议: [30.0~50.0])
    - 长宽比: [2.16~3.11] (建议: [2.0~3.5])
    - 容积率: [0.068~0.098] (建议: [0.06~0.10])

每个模型都有自己的归一化方式和输出范围，但统一通过相同的接口提供四个CST参数的输出。

## 依赖

- PaddlePaddle
- NumPy

## 注意事项

- 所有模型的输入条件参数都是相同的五个物理量
- 输出始终是四个CST参数
- 不同模型的内部归一化方式可能不同，但接口统一
- 确保对应的模型参数文件存在于model/目录下