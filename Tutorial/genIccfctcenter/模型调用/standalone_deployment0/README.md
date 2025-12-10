# 简化翼型生成器

## 文件说明
- `main_generator.py` - 主调用文件，修改条件参数并运行
- `generator_utils.py` - 生成器工具模块，包含所有必需函数
- `generator_model.pdparams` - 预训练模型文件

## 使用方法
1. 编辑 `main_generator.py` 中的 `conditions` 变量（第12行）
2. 运行: `python main_generator.py`
3. 输出四个CST参数值

## 输出格式
```
CST_1值
CST_2值 (固定为60.0)
CST_3值  
CST_4值
```