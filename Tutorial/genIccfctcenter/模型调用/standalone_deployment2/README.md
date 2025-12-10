# CST-CGAN 精简部署

## 文件结构
```
standalone_deployment/
├── cst_inference.py         # 主推理脚本
├── cst_generator.py         # 生成器网络定义
└── model/
    └── generator_model.pdparams  # 训练好的模型参数
```

## 使用方法

1. 打开 `cst_inference.py` 文件
2. 修改输入参数（第11-15行）：
   ```python
   mach = 7.5          # 马赫数 (范围 5.0-10.0)
   lift_drag = 9.0     # 升阻比 (范围 6.0-11.0)
   lift_coeff = 40.0   # 升力系数 (范围 30.0-50.0)
   aspect_ratio = 2.6  # 长宽比 (范围 2.0-3.5)
   volume_ratio = 0.08 # 容积率 (范围 0.06-0.10)
   ```
3. 运行：`python cst_inference.py`
4. 查看输出的4个CST参数

## 输出示例
```
CST_1: 73.313065
CST_2: 60.000000
CST_3: 0.000000
CST_4: 0.326832
```

## 环境要求
```bash
pip install paddlepaddle numpy
```