"""
CST-CGAN 生成器网络定义
包含所有必要的模型代码和依赖
"""

import paddle
import paddle.nn as nn


class Generator_CST_FC_v1(nn.Layer):
    """
    CST参数生成器 - 全连接版本
    输入: 噪声向量(12维) + 条件信号(5维) = 17维
    输出: CST参数(3维)
    """
    def __init__(self, z_dim=12, condition_dim=5, cst_dim=3):
        super(Generator_CST_FC_v1, self).__init__()
        
        input_dim = z_dim + condition_dim  # 12 + 5 = 17
        
        # 全连接网络：从17维输入到3维CST参数
        self.fc_network = nn.Sequential(
            # 第一层：输入扩展
            nn.Linear(input_dim, 128),
            nn.BatchNorm1D(128),
            nn.ReLU(),
            
            # 第二层：特征提取
            nn.Linear(128, 256),
            nn.BatchNorm1D(256),
            nn.ReLU(),
            
            # 第三层：进一步处理
            nn.Linear(256, 128),
            nn.BatchNorm1D(128),
            nn.ReLU(),
            
            # 第四层：准备输出
            nn.Linear(128, 64),
            nn.BatchNorm1D(64),
            nn.ReLU(),
            
            # 输出层：生成CST参数
            nn.Linear(64, cst_dim),
            nn.Sigmoid()  # 确保输出在[0,1]范围内
        )

    def forward(self, noise, conditions):
        """
        前向传播
        Args:
            noise: 噪声向量 [batch_size, z_dim]
            conditions: 条件信号 [batch_size, condition_dim] 
        Returns:
            cst_params: CST参数 [batch_size, 3]
        """
        # 拼接噪声和条件
        x = paddle.concat([noise, conditions], axis=1)  # [batch_size, 17]
        
        # 通过全连接网络生成CST参数
        cst_params = self.fc_network(x)
        
        return cst_params  # [batch_size, 3]