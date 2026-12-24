"""简化运动回放。运行 python tests/geometry.py，所用速度和电机惯性均为假设值。

仅在电脑上测试 tracking.c，不含按键、运行时限、真实光学和终点计时器。
依赖同目录的 replay.py、Python 3 和 GCC。没有串口和电机操作。
"""
from itertools import permutations
from math import sin, cos, pi, exp
from pathlib import Path
import random
from replay import compiled

PROJECT = Path(__file__).resolve().parents[1]
DT = 230 / 921600 * 20  # 11.0592 MHz、12T，每 20 次中断做一次控制
TRACK = 219.0          # 新 PETG 数字模型的左右轮中心距，单位为毫米
LEAD = 84.0            # 新 PETG 模型电机座前移 16 后的探头前伸，待实物复核
PITCH = 16.0           # 相邻探头中心距
HALF_WIDTH = 9.0       # 18 毫米黑带的一半

# 24 种不同元素的排列，再加 8 种重复组合。F 直，L 左，R 右，X 十字。
ROUTES = ["".join(seq) for seq in permutations("FLRX")]
ROUTES += ["LRLR", "RLRL", "XXRL", "XXLR", "LXXL", "RXXR", "LXRX", "RXLX"]

# 名字、半径、8 格标称速度、响应时间、死区、右轮快多少、翻转一位的概率、十字前后直段
CASES = [
    ("标准",           180, 260, 0.06, 0.0,  0.00, 0.000, 115),
    ("慢车",           220, 130, 0.09, 0.0, -0.04, 0.000, 115),
    ("十字紧接弯",     180, 320, 0.09, 0.0,  0.05, 0.003,  45),
    ("紧弯",           150, 360, 0.09, 0.0,  0.07, 0.008,  55),
    ("左右轮不一致",   210, 310, 0.12, 1.7, -0.08, 0.006,  80),
    ("窄半径压力测试", 130, 370, 0.13, 0.0,  0.08, 0.014,  45),
]


def make_road(route, radius, clear):
    """用约一毫米的步长画出中心线，弯道是圆滑的 90 度圆弧。"""
    x = y = heading = 0.0
    road, crosses = [], []
    for part in "I" + route + "E":
        if part in "LR":
            count = round(90 * pi / 180 * radius)
            rotation = (1 if part == "L" else -1) * 90 * pi / 180 / count
        else:
            count = {"I": 180, "E": 230, "F": 260, "X": clear * 2}[part]
            rotation = 0
        for j in range(count):
            tangent = (x, y, cos(heading), sin(heading))
            if part == "X" and j == clear:
                crosses.append((len(road), *tangent))
            road.append(tangent)
            x += cos(heading + rotation * 0.5)
            y += sin(heading + rotation * 0.5)
            heading += rotation
    return road, crosses


def project(road, x, y, progress):
    """在最近的局部轨迹附近估计进度和横向距离，不把下一段地图传给控制器。"""
    for _ in range(2):
        index = min(len(road) - 1, max(0, round(progress)))
        u, v, dx, dy = road[index]
        progress = index + (x - u) * dx + (y - v) * dy
    u, v, dx, dy = road[min(len(road) - 1, max(0, round(progress)))]
    return progress, (y - v) * dx - (x - u) * dy


def black(crosses, x, y, progress, error):
    if abs(error) <= HALF_WIDTH:
        return 1
    for center, u, v, dx, dy in crosses:
        if abs(center - progress) >= 100:
            continue
        along = (x - u) * dx + (y - v) * dy
        across = (y - v) * dx - (x - u) * dy
        if abs(along) <= HALF_WIDTH and abs(across) <= 115:
            return 1
    return 0


def simulate(step, route, case, seed):
    """初始状态为车头已经对中并获得发车许可，返回本段是否走完。"""
    _, radius, speed, lag, dead, bias, noise, clear = case
    road, crosses = make_road(route, radius, clear)
    span = len(road) - 1
    response = 1 - exp(-DT / lag)
    rng = random.Random(seed)
    x, y, heading = -LEAD, 0.0, 0.0
    left = right = progress = 0.0
    step(-1)  # 每次新发车清一次记忆，拼接元素时不清
    for _ in range(round(3 * span / speed / DT) + 100):
        dx, dy = cos(heading), sin(heading)
        px, py = x + LEAD * dx, y + LEAD * dy
        progress, error = project(road, px, py, progress)
        lmx, lmy = px - PITCH * dy, py + PITCH * dx
        rmx, rmy = px + PITCH * dy, py - PITCH * dx
        lp, le = project(road, lmx, lmy, progress)
        rp, re = project(road, rmx, rmy, progress)
        l = black(crosses, lmx, lmy, lp, le)
        m = black(crosses, px, py, progress, error)
        r = black(crosses, rmx, rmy, rp, re)
        sample = 4 * l + 2 * m + r
        if noise and rng.random() < noise:
            sample ^= rng.choice([1, 2, 4])

        # 控制器只收到本拍三位读数。它没有访问进度、坐标、车速或路线名字的接口。
        command = step(sample)
        if command < 0 or abs(error) > 70 or progress < -20:
            return False
        if progress >= span - 5:
            return True

        # 电机一阶响应，差速两轮的平均速度控制前进，速度差控制旋转。
        a, b = divmod(command, 32)
        left += response * (speed * max(0, a - dead) / (8 - dead) - left)
        right += response * (speed * max(0, b - dead) / (8 - dead) * (1 + bias) - right)
        rotation = DT * (right - left) / TRACK
        distance = DT * (right + left) * 0.5
        x += distance * cos(heading + rotation * 0.5)
        y += distance * sin(heading + rotation * 0.5)
        heading += rotation
    return False


def main():
    print("仅模拟三路点探头和两轮差速，未用真实电机标定，不代表比赛通过率。")
    for base in [8, 6]:
        with compiled(PROJECT, {"BASE": base}) as step:
            for case in CASES:
                ok = sum(simulate(step, rt, case, i + 51) for i, rt in enumerate(ROUTES))
                print(f"BASE={base}  {case[0]}  {ok}/{len(ROUTES)}")


if __name__ == "__main__":
    main()
