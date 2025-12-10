import numpy as np
from scipy.interpolate import CubicSpline
import plotly.graph_objects as go
import plotly.express as px
import os, sys, numpy as np

def read_3d_data(file_path, num_lines, points_per_line, delimiter=None, skip_header=2):
    data = np.loadtxt(file_path, delimiter=delimiter, skiprows=skip_header, usecols=(0, 1, 2))
    streamline_id = np.zeros(data.shape[0], dtype=int)
    for i in range(num_lines):
        start_idx = i * points_per_line
        end_idx   = start_idx + points_per_line
        streamline_id[start_idx:end_idx] = i + 1
    return np.column_stack((data, streamline_id))

def read_3d_data2(file_path, delimiter=None, skip_header=2):
    """
    读取后六列数据
    :param file_path: 文件路径
    :param delimiter: 分隔符，默认制表符
    :param skip_header: 跳过的行数
    :return: numpy数组，包含后六列数据
    """
    try:
        # 读取后六列数据
        data = np.loadtxt(
            file_path,
            delimiter=delimiter,
            skiprows=skip_header,
            usecols=(3, 4, 5, 6, 7, 8)  # 读取后六列
        )
        return data
    except Exception as e:
        print(f"Error reading file: {e}")
        return None

def process_data(data, num_lines, points_per_line):
    """
    处理数据，生成三次样条插值函数
    :param data: 原始数据
    :param num_lines: 线条数量
    :param points_per_line: 每条线的点数
    :return: 插值函数列表
    """
    cubic_splines_y = []
    cubic_splines_z = []
    idx = []

    for i in range(num_lines):
        start_idx = i * points_per_line
        end_idx = start_idx + points_per_line
        line_data = data[start_idx:end_idx]

        x = line_data[:, 0]
        y = line_data[:, 1]
        z = line_data[:, 2]
        line_idx = line_data[:, 3]

        # 确保x是严格递增的
        if not np.all(np.diff(x) > 0):
            sorted_idx = np.argsort(x)
            x = x[sorted_idx]
            y = y[sorted_idx]
            z = z[sorted_idx]
            line_idx = line_idx[sorted_idx]
            # print(line_idx)

        # 检查x是否有重复值
        if np.any(np.diff(x) == 0):
            unique_x = np.unique(x)
            unique_y = np.zeros_like(unique_x)
            unique_z = np.zeros_like(unique_x)
            unique_line_idx = np.zeros_like(unique_x)
            for k in range(len(unique_x)):
                mask = x == unique_x[k]
                unique_y[k] = y[mask][0]
                unique_z[k] = z[mask][0]
                unique_line_idx[k] = line_idx[mask][0]
            x = unique_x
            y = unique_y
            z = unique_z
            line_idx = unique_line_idx

        # 创建三次样条插值函数（Y关于X）
        try:
            cs_y = CubicSpline(x, y)
        except ValueError:
            cs_y = None

        # 创建三次样条插值函数（Z关于X）
        try:
            cs_z = CubicSpline(x, z)
        except ValueError:
            cs_z = None

        cubic_splines_y.append(cs_y)
        cubic_splines_z.append(cs_z)
        idx.append(line_idx)

    return cubic_splines_y, cubic_splines_z, idx


def interpolate_data(data, cubic_splines_y, cubic_splines_z, line_idx,
                     num_points, num_lines, points_per_line):
    """
    插值数据并过滤无效点
    :param data: 原始数据
    :param cubic_splines_y: Y方向插值函数列表
    :param cubic_splines_z: Z方向插值函数列表
    :param num_lines: 线条数量
    :param points_per_line: 每条线的点数
    :return: 过滤后的数据
    """
    ref_line_idx = int(num_lines * 2 / 3)  # 第二后掠的第一条流线（索引从0开始）
    ref_line_data = data[ref_line_idx * points_per_line: (ref_line_idx + 1) * points_per_line]

    # 对第41条曲线进行三次样条插值
    x_ref = ref_line_data[:, 0]
    y_ref = ref_line_data[:, 1]
    z_ref = ref_line_data[:, 2]

    # 确保x是严格递增的
    if not np.all(np.diff(x_ref) > 0):
        sorted_idx = np.argsort(x_ref)
        x_ref = x_ref[sorted_idx]
        y_ref = y_ref[sorted_idx]
        z_ref = z_ref[sorted_idx]

    # 创建三次样条插值函数
    cs_y_ref = CubicSpline(x_ref, y_ref)
    cs_z_ref = CubicSpline(x_ref, z_ref)

    # 在插值后的曲线上均匀取500个点
    x_min_ref = x_ref.min()
    x_max_ref = x_ref.max()
    ref_x = np.linspace(x_min_ref, x_max_ref, num_points)
    ref_y = cs_y_ref(ref_x)
    ref_z = cs_z_ref(ref_x)

    # 初始化结果矩阵
    results = np.zeros((num_points, num_lines, 4))
    results.fill(100)  # 初始化为无效值

    # 遍历每个参考点
    for i in range(num_points):
        x_val = ref_x[i]
        for j in range(num_lines):
            if cubic_splines_y[j] is None or cubic_splines_z[j] is None:
                line_data = data[j * points_per_line: (j + 1) * points_per_line]
                x_min = np.min(line_data[:, 0])
                x_max = np.max(line_data[:, 0])

                if x_val < x_min or x_val > x_max:
                    continue

                y = line_data[:, 1]
                z = line_data[:, 2]
                idx = line_data[:, 3]

                if np.isclose(x_val, x_val):  # 检查是否是有效的数值
                    results[i, j] = [x_val, y[0], z[0], idx[0]]
                else:
                    continue
            else:
                line_data = data[j * points_per_line: (j + 1) * points_per_line]
                x_min = np.min(line_data[:, 0])
                x_max = np.max(line_data[:, 0])

                if x_val < x_min or x_val > x_max:
                    continue

                try:
                    y_val = cubic_splines_y[j](x_val)
                    z_val = cubic_splines_z[j](x_val)
                    idx_val = line_idx[j][0]
                    results[i, j] = [x_val, y_val, z_val, idx_val]
                except:
                    pass

    # 将结果转换为列表
    plot_data = []
    for i in range(num_points):
        for j in range(num_lines):
            x, y, z, idx = results[i, j]
            if not (np.isclose(x, 100) and np.isclose(y, 100) and np.isclose(z, 100)):
                plot_data.append((x, y, z, idx))

    return plot_data


def lateral_interpolation(plot_data, num_lines, points_per_line):
    """
    横向插值
    :param plot_data: 过滤后的数据
    :return: 插值后的数据
    """

    sep = int(num_lines * 2 / 3)

    x_groups = {}
    for x, y, z, idx in plot_data:
        if x not in x_groups:
            x_groups[x] = []
        x_groups[x].append((y, z, idx))

    lateral_splines = []
    for x_val in x_groups:
        y_vals = [point[0] for point in x_groups[x_val]]
        z_vals = [point[1] for point in x_groups[x_val]]
        idx_vals = [point[2] for point in x_groups[x_val]]

        if len(y_vals) < 2:
            continue

        group1 = x_groups[x_val][:sep]
        group2 = x_groups[x_val][sep:]

        sorted_group1 = sorted(group1, key=lambda p: p[0])
        sorted_group2 = sorted(group2, key=lambda p: p[0])

        if len(sorted_group1) >= 2:
            y_vals_group1 = [p[0] for p in sorted_group1]
            z_vals_group1 = [p[1] for p in sorted_group1]
            idx_vals_group1 = [p[2] for p in sorted_group1]

            unique_y_group1, unique_indices_group1 = np.unique(y_vals_group1, return_index=True)
            y_vals_group1 = np.array(y_vals_group1)[unique_indices_group1]
            z_vals_group1 = np.array(z_vals_group1)[unique_indices_group1]
            idx_vals_group1 = np.array(idx_vals_group1)[unique_indices_group1]

            if np.all(np.diff(y_vals_group1) > 0):
                try:
                    cs_group1 = CubicSpline(y_vals_group1, z_vals_group1)
                    lateral_splines.append((x_val, cs_group1, 'blue'))
                except ValueError:
                    pass

        if len(sorted_group2) >= 2:
            y_vals_group2 = [p[0] for p in sorted_group2]
            z_vals_group2 = [p[1] for p in sorted_group2]
            idx_vals_group2 = [p[2] for p in sorted_group2]

            unique_y_group2, unique_indices_group2 = np.unique(y_vals_group2, return_index=True)
            y_vals_group2 = np.array(y_vals_group2)[unique_indices_group2]
            z_vals_group2 = np.array(z_vals_group2)[unique_indices_group2]
            idx_vals_group2 = np.array(idx_vals_group2)[unique_indices_group2]
            # print(idx_vals_group2)


            if np.all(np.diff(y_vals_group2) > 0):
                try:
                    cs_group2 = CubicSpline(y_vals_group2, z_vals_group2)
                    lateral_splines.append((x_val, cs_group2, 'red'))
                except ValueError:
                    pass
        else:
            # 如果sorted_group2长度小于2，直接保存为一个点
            y_val = sorted_group2[0][0]
            z_val = sorted_group2[0][1]
            # print(y_val, z_val)

            # 使用lambda函数创建一个简单的插值函数，返回固定值
            constant_spline = lambda y, z=z_val: np.full_like(y, z)

            lateral_splines.append((x_val, constant_spline, 'red'))

    updated_plot_data = []
    for x_val, cs, color in lateral_splines:
        if color == 'blue':
            y_vals_group = [point[0] for point in x_groups[x_val][:sep]]
            idx_vals_group = [point[2] for point in x_groups[x_val][:sep]]
            idx_vals_group2 = [point[2] for point in x_groups[x_val][sep:]]

            y_vals = y_vals_group
            z_vals = cs(y_vals)
            idx_vals = idx_vals_group
            idx_vals2 = idx_vals_group2

            red_cs = None
            for spline in lateral_splines:
                if spline[0] == x_val and spline[2] == 'red':
                    red_cs = spline[1]
                    break

            if red_cs is not None:
                z_new_vals = red_cs(y_vals)
                # data2 = []
                # 保存满足条件的点
                data3 = []
                for y, z, z_new, idx in zip(y_vals, z_vals, z_new_vals, idx_vals):
                    # data2.append((y, z, idx))
                    if z >= z_new:
                        data3.append((y, z, z_new, idx))

                # 按 idx 从小到大排序
                data3.sort(key=lambda x: x[3])
                # print(data3)

                # 找到第一个满足条件的 idx
                if data3:
                    first_idx = data3[0][3]  + 1#- 1
                    # print('first_idx:', first_idx)

                    selected_points = []

                    for point in x_groups[x_val]:
                        # print(point)
                        # 获取 idx-1 和 idx-2 的点
                        if point[2] == first_idx - 2: #or point[2] == first_idx - 2:
                            selected_points.append(point)
                            # print('data3:', point)
                        # 添加 idx=41 和 idx=42 的点
                        if point[2] == sep+1 or point[2] == sep+2 or point[2] == sep+3:
                            selected_points.append(point)
                            # print('idx4142:', point)

                    # print('selected_points：', selected_points)

                    # 确保有点用于插值
                    if len(selected_points) >= 3:
                        # 提取 y 和 z 值
                        y_vals_selected = [p[0] for p in selected_points]
                        z_vals_selected = [p[1] for p in selected_points]

                        # 计算导数值 d 在 idx=41 处
                        d_right = 0.0  # 初始化 d 为默认值
                        d_left = 0.0
                        # print(idx_vals)
                        if sep+1 in idx_vals2:
                            d_right = cs_group1.derivative()(selected_points[idx_vals2.index(41)][0])
                            # print('d1：', d_right)

                        if first_idx - 2 in idx_vals:
                            d_left = cs_group2.derivative()(x_groups[x_val][idx_vals.index(first_idx - 2)][0])
                            # print('d2：', d_left)

                        # 创建三次样条插值函数，确保在 idx=41 处导数值为 d
                        # print(y_vals_selected)
                        # print(z_vals_selected)
                        cs_new = CubicSpline(y_vals_selected, z_vals_selected,
                                             bc_type=((1, d_left), 'natural')) #, bc_type=((1, d2), (1, d1)))

                        # 将 data3 中的点投影到新的插值曲线上
                        for point in data3:
                            y = point[0]
                            z_new_new = cs_new(y)
                            # print(z_new_new)
                            updated_plot_data.append((x_val, y, z_new_new, point[3]))
                    else:
                        # 如果不足三个点，直接使用原始 z_new
                        for y, z, z_new, idx in data3:
                            updated_plot_data.append((x_val, y, z_new, idx))
            else:
                for y, z, idx in zip(y_vals, z_vals, idx_vals):
                    updated_plot_data.append((x_val, y, z, idx))

    return updated_plot_data, lateral_splines


def generate_dat_file(updated_plot_data, data, data2, num_lines, points_per_line):
    """
    生成 DAT 文件
    :param streamline_points: 按流线 idx 归类的点
    :param data: 原始数据（前三列）
    :param data2: 原始数据（后六列）
    """

    # 将 updated_plot_data 转换为 NumPy 数组以便处理
    updated_plot_data_array = np.array(updated_plot_data, dtype=object)

    # 提取 updated_plot_data 中的 idx 及其对应的最大 x 值
    updated_idx_max_x = {}
    for point in updated_plot_data:
        idx = point[3]
        x = point[0]
        if idx not in updated_idx_max_x or x > updated_idx_max_x[idx]:
            updated_idx_max_x[idx] = x

    # 准备存储最终的流线点
    streamline_points = {}

    # 遍历每条流线
    for idx in range(1, num_lines + 1):  # 假设有60条流线
        # 获取原始数据中对应 idx 的点
        original_points = data[data[:, 3] == idx]

        # 如果该 idx 在 updated_plot_data 中被更新
        if idx in updated_idx_max_x:
            max_x_updated = updated_idx_max_x[idx]

            # 获取原始数据中 x 大于 max_x_updated 的点
            mask = original_points[:, 0] > max_x_updated
            original_points_filtered = original_points[mask]

            # 获取 updated_plot_data 中对应 idx 的点
            updated_points = [point for point in updated_plot_data if point[3] == idx]
            updated_points_array = np.array(updated_points, dtype=object)

            # 合并原始数据中 x 大于 max_x_updated 的点和 updated_plot_data 中的点
            merged_points = np.vstack((original_points_filtered[:, :3], updated_points_array[:, :3]))

            # 对合并后的点按 x 值排序
            merged_points_sorted = merged_points[np.argsort(merged_points[:, 0])]

            # 进行纵向插值
            x = merged_points_sorted[:, 0]
            y = merged_points_sorted[:, 1]
            z = merged_points_sorted[:, 2]

            # 确保 x 是严格递增的
            if not np.all(np.diff(x) > 0):
                sorted_idx = np.argsort(x)
                x = x[sorted_idx]
                y = y[sorted_idx]
                z = z[sorted_idx]

            # 创建纵向插值函数
            try:
                cs_y = CubicSpline(x, y)
                cs_z = CubicSpline(x, z)

                # 生成新的流线点，均匀取100个点
                x_new = np.linspace(x[0], x[-1], points_per_line)
                y_new = cs_y(x_new)
                z_new = cs_z(x_new)

                # 将新的流线点存储
                streamline_points[idx] = np.column_stack((x_new, y_new, z_new))
            except ValueError:
                print('ERROR')
                # 如果插值失败，使用原始点
                streamline_points[idx] = original_points[:points_per_line, :3]
        else:
            # 如果该 idx 未被更新，直接使用原始数据
            streamline_points[idx] = original_points[:points_per_line, :3]


    # 打开文件进行写入
    with open('lower2.dat', 'w') as f:
        # 写入前两行
        f.write("VARIABLES = X,Y,Z,U,V,W,RHO,P,T\n")
        f.write(f"ZONE I={points_per_line:4d} J={num_lines:4d}\n")
        j = 0

        # 遍历每条流线
        for idx in range(1, num_lines + 1):
            points = streamline_points[idx]
            # print('points:', points)
            # 按 x 值排序（降序）
            sorted_points = points[np.argsort(-points[:, 0])]
            # 如果点数不足 100，重复最后一个点以补充到 100 个
            if len(sorted_points) < points_per_line:
                last_point = sorted_points[-1]
                padding = np.tile(last_point, (points_per_line - len(sorted_points), 1))
                sorted_points = np.vstack((sorted_points, padding))
            # 只取前 100 个点
            sorted_points = sorted_points[:points_per_line]

            # 写入每条流线的 100 个点
            for point in sorted_points:
                # 前三列是 XYZ 坐标
                x, y, z = point[0], point[1], point[2]
                # 后六列直接从原始数据中获取
                # 找到对应 idx 的原始数据点
                original_points = data[data[:, 3] == idx]
                original_points2 = data2[j]
                # 如果没有找到对应 idx 的点，使用默认值
                if len(original_points) == 0 or len(original_points2) == 0:
                    u, v, w, rho, p, t = 0.0, 0.0, 0.0, 0.0, 0.0, 0.0
                else:
                    # 这里假设原始数据中每个 idx 只有一个点，如果有多个点，可以选择第一个
                    u, v, w, rho, p, t = original_points2[0], original_points2[1], original_points2[2], original_points2[3], original_points2[4], original_points2[5]
                # 写入行
                f.write(f"{x:.12f} {y:.12f} {z:.12f} {u:.12f} {v:.12f} {w:.12f} {rho:.12f} {p:.12f} {t:.12f}\n")
                j = j + 1

    print(f'数据已写入到{'lower2.dat'}')



def main():
    if len(sys.argv) != 3:
        print("Usage: lowerProcessor.exe <num_lines> <points_per_line>")
        sys.exit(1)

    num_lines       = int(sys.argv[1])
    points_per_line = int(sys.argv[2])

    file_path = 'lower.dat'
    if not os.path.isfile(file_path):
        print(f"[Error] {file_path} not found")
        sys.exit(2)

    data  = read_3d_data(file_path, num_lines, points_per_line)
    data2 = read_3d_data2(file_path)

    # === 2025-06 调试：先看尺寸 ===
    print(f'[DEBUG] data shape={data.shape}, data2 shape={data2.shape}')
    if data2.shape[0] < num_lines * points_per_line:
        print('[ERROR] data2 行数不足，退出')
        sys.exit(1)

    # 原处理流程
    cubic_splines_y, cubic_splines_z, line_idx = process_data(data, num_lines, points_per_line)
    plot_data = interpolate_data(data, cubic_splines_y, cubic_splines_z, line_idx, 5000,
                                 num_lines=num_lines, points_per_line=points_per_line)
    updated_plot_data, _ = lateral_interpolation(plot_data, num_lines, points_per_line)
    # 生成 lower2.dat
    generate_dat_file(updated_plot_data, data, data2, num_lines, points_per_line)

    # 替换文件
    os.remove(file_path)
    os.rename('lower2.dat', file_path)
    # print(f"[OK] lower.dat processed & replaced.")

if __name__ == "__main__":
    main()