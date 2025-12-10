import math
import numpy as np
import sys
import argparse

def get_osculating_conic(Ma, la, lp0, lp1, lam1, lam2, beta, num_points, filename):
    beta_rad = math.radians(beta)  # 转换为弧度
    lam1_rad = math.radians(lam1)  # 转换为弧度
    lam2_rad = math.radians(lam2)  # 转换为弧度

    # 计算其他参数
    q = (la * lp0 * math.tan(beta_rad)) / (1/(math.sqrt(1 - (math.tan(lam1_rad) * (math.tan(beta_rad)))**2)) - 1)
    fct = -q
    R = la * math.tan(beta_rad) + q                     # 曲率半径长度
    # print('r:',R)

    w0 = math.sqrt(((q / math.tan(beta_rad) + lp0 * la) * math.tan(beta_rad))**2 - q**2)
    w1 = la * lp1 / math.tan(lam1_rad)                  # 第一个后掠角对应单边机翼宽度
    w2 = la * (1 - lp0 - lp1) / math.tan(lam2_rad)      # 第二个后掠角对应单边机翼宽度
    w = w0 + w1 + w2                                    # 单边机翼宽度

    gamma1 = math.asin(math.tan(lam1_rad) * math.tan(beta_rad))  # 直线段1的倾角
    gamma2 = math.asin(math.tan(lam2_rad) * math.tan(beta_rad))  # 直线段2的倾角

    theta1 = math.pi / 2 - gamma1                       # 角1：gamma1的余角
    theta2 = gamma2                                     # 角2
    theta3 = (math.pi / 2 - theta1 - theta2) / 2        # 角3：直线段1和2边界交对称三角形的上角

    m1 = w1 * math.sin(gamma1) + q / math.cos(gamma1)   # 曲率半径在直线段1和2交点之上的部分边长
    m2 = w2 * math.sin(gamma2)                          # 曲率半径在直线段1和2交点之下的部分边长
    m = m2 / math.cos(theta3)                           # 直线段1和2边界交对称三角形的公共边边长
    x_m = m * math.cos(theta3 + theta1)

    # print(f"直线段1的倾斜角: gamma1 = {gamma1}")
    # print(f"直线段2的倾斜角: gamma2 = {gamma2}")
    # print(f"lp1 = {lp1}")
    # print('w1 w2:::', w1, w2, w1*math.sin(gamma1)+w2*math.sin(gamma2),R)

    # 转折点
    a = R * math.sin(gamma1)
    b = w0 + w1 + x_m
    c = w
    # print('abc:',a,b,c)
    #
    # print('abc:::',a,b,c)

    def get_intersection_points(x, y, gx1, gy1, y0):
        intersection_x = []
        i = 0
        for (x_icc, y_icc), (x_cone, y_cone) in zip(zip(x, y), zip(gx1, gy1)):
            if x_icc == x_cone:  # 避免垂直线的情况
                x_intersect = x_icc
            else:
                # 计算直线方程的斜率和截距
                slope = (y_cone - y_icc) / (x_cone - x_icc)
                # intercept = y_icc - slope * x_icc
                # y = slope*(x-x_icc)+y_icc

                # 计算与y0的交点
                # x_intersect = -intercept / slope
                x_intersect = (y0 - y_cone) / slope + x_cone
            intersection_x.append(x_intersect)
            i+=1
            # print(f"NO.{i}")
            # print("icc:",x_icc,y_icc)
            # print("core:",x_cone,y_cone)
            # print(intersection_x)
        return intersection_x

    # 区间 [0, mu_1]
    x1 = np.linspace(0, a, num_points)
    y1 = -(R ** 2 - x1 ** 2) ** 0.5

    # 区间 [mu_1, c]
    x2 = np.linspace(a, b + m2 * math.cos(theta1) - x_m, num_points)
    y2 = math.tan(gamma1) * (x2 - a) - (R ** 2 - a ** 2) ** 0.5

    # 区间 [c, c]
    x3 = np.linspace(b + m2 * math.sin(gamma2) - x_m, c, num_points)
    y3 = math.tan(gamma2) * (x3 - c) + fct

    # 合并三个区间的数据
    x = np.concatenate((x1, x2, x3))
    y = np.concatenate((y1, y2, y3))

    # 区间 [0, mu_1] 对应的密切锥圆心连线
    x8 = np.linspace(0, 0, num_points)
    y8 = 0 * x8

    # 区间 [mu_1, c] 对应的密切锥圆心连线
    x4 = np.linspace(0, b + m2 * math.cos(theta1) - x_m - a, num_points)
    y4 = math.tan(gamma1) * x4

    # 区间 [c, c] 对应的密切锥圆心连线
    y_theta2 = R * math.cos(gamma2)     # 直线段 2 的 y 轴偏移量
    x_theta2 = R * math.sin(gamma2)     # 直线段 2 的 x 轴偏移量
    x5 = np.linspace(b + m2 * math.sin(gamma2) - x_m - x_theta2, c - x_theta2, num_points)
    y5 = math.tan(gamma2) * (x5 - c + x_theta2) + y_theta2 + fct

    # # 直线 1 延长过渡段
    # x6 = np.linspace(c - mu_1, c - mu_1 + m2 * math.tan(theta3) * math.cos(lam1_rad), num_points)
    # y6 = math.tan(gamma1) * x6
    #
    # # 直线 2 延长过渡段
    # x7 = np.linspace(w1 - m1 * math.sin(gamma2), c - x_theta2, num_points)
    # y7 = math.tan(gamma2) * (x7 - c + x_theta2) + y_theta2

    # 合并三个区间的数据
    gx1 = np.concatenate((x8, x4, x5))
    gy1 = np.concatenate((y8, y4, y5))

    # 计算交点
    x0 = get_intersection_points(x, y, gx1, gy1, fct)
    y0 = [fct] * len(x0)

    # 将区间数据保存到两个不同的ZONE中
    with open(filename, 'w') as f:
        # 写入ICC区域
        f.write(' VARIABLES = X, Y, Z\n')
        f.write(f' ZONE T="icc" I=          {len(x)}  J=2\n')
        for i in range(len(x)):
            f.write(f'  -120.000000000000        {x[i]:.10f}       {y[i]:.10f}\n')
        for i in range(len(x)):
            f.write(f'  -120.000000000000        {x0[i]:.10f}       {y0[i]:.10f}\n')

        # 写入Center区域
        f.write(f' ZONE T="center" I=          {len(gx1)}  J=2\n')
        for i in range(len(x)):
            f.write(f'  -120.000000000000        {x[i]:.10f}       {y[i]:.10f}\n')
        for i in range(len(gx1)):
            f.write(f'  -120.000000000000        {gx1[i]:.10f}       {gy1[i]:.10f}\n')

    # print(f"文件保存为 {filename}")

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description='生成双后掠乘波体 iccfctcenter.dat')
    parser.add_argument('--Ma', type=float, required=True)
    parser.add_argument('--la', type=float, required=True)
    parser.add_argument('--lp0', type=float, required=True)
    parser.add_argument('--lp1', type=float, required=True)
    parser.add_argument('--lam1', type=float, required=True)
    parser.add_argument('--lam2', type=float, required=True)
    parser.add_argument('--beta', type=float, required=True)
    parser.add_argument('--npt', type=int, required=True)
    parser.add_argument('--out', type=str, required=True)
    args = parser.parse_args()

    get_osculating_conic(args.Ma, args.la,
                         args.lp0, args.lp1,
                         args.lam1, args.lam2,
                         args.beta, args.npt, args.out)
