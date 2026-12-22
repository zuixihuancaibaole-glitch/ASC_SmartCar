"""回放校正后的左中右电平，不会访问串口或电机。

    python tests/replay.py
    python tests/replay.py 010 110 100 000 000 111 101 011 001

需要 Python 3.9+ 和 GCC。在临时目录编译 tracking.c，不修改 Keil 工程。
"""
import ctypes
import itertools
import os
import random
import re
import shutil
import subprocess
import sys
import tempfile
from contextlib import contextmanager
from pathlib import Path


# 临时替代 Motor_Drive，记录实际 tracking.c 请求的格数。
# 状态来自同一份 C 代码，查看内部变量不需要在 51 上再增加串口输出。
BRIDGE = r'''
#include "tracking.c"
static int left, right;

void Motor_Drive(int x, int y) {
    left  = x < 0 ? 0 : (x > 16 ? 16 : x);
    right = y < 0 ? 0 : (y > 16 ? 16 : y);
}

int replay(int v) {
    if (v < 0) {
        Tracking_Reset();
        return 0;
    }
    if (!Tracking_Step((u8)v)) return -1;
    return left * 32 + right;
}

void snapshot(int *out) {
    out[0] = pending;
    out[1] = side;
    out[2] = centered;
    out[3] = edge;
    out[4] = white;
    out[5] = split;
    out[6] = blind;
}
'''


@contextmanager
def compiled(folder, replace=None):
    """选取临时配置，编译成仅供电脑调用的库，退出时清理临时文件。"""
    if not shutil.which("gcc"):
        raise RuntimeError("没有找到 GCC。回放需要 GCC，本机 Keil 编译固件不需要它。")

    with tempfile.TemporaryDirectory(prefix="asc51_") as tmp:
        work = Path(tmp)
        for name in ("tracking.c", "tracking.h", "motor.h", "config.h"):
            text = (folder / name).read_text(encoding="gbk")
            text = re.sub(r"//[^\n]*", "", text)  # 去掉中文行注释，保留程序本身
            if name == "config.h":
                settings = {"LAB": 3, **(replace or {})}
                for key, value in settings.items():
                    text, count = re.subn(
                        r"^#define " + key + r" +\S+",
                        f"#define {key} {value}", text, flags=re.M
                    )
                    if count != 1:
                        raise ValueError("无法识别配置 " + key)
            (work / name).write_text(text, encoding="ascii")
        (work / "bridge.c").write_text(BRIDGE, encoding="ascii")

        libpath = work / ("replay.dll" if os.name == "nt" else "replay.so")
        flags = [] if os.name == "nt" else ["-fPIC"]
        subprocess.run(
            ["gcc", "-std=c99", "-Wall", "-Wextra", "-Werror", "-shared", "-O2",
             *flags, "bridge.c", "-o", libpath.name],
            cwd=work, check=True
        )
        lib = ctypes.CDLL(str(libpath))
        step = lib.replay
        step.argtypes = [ctypes.c_int]
        step.restype = ctypes.c_int
        step.snapshot = lib.snapshot
        step.snapshot.argtypes = [ctypes.POINTER(ctypes.c_int)]
        step.snapshot.restype = None
        try:
            yield step
        finally:
            if os.name == "nt":
                # Windows 正在使用的 DLL 不能直接删除，先释放再退出临时目录。
                import _ctypes
                _ctypes.FreeLibrary(lib._handle)


def run(step, seq):
    """只重放一趟。每一对数字分别表示左右轮的格数，None 表示请求停车。"""
    step(-1)
    result = []
    for sample in seq:
        command = step(sample)
        if command < 0:
            result.append(None)
            break
        result.append(divmod(command, 32))
    return result


def automatic(step):
    """预期值针对交付时的默认参数。调参后可输入自定义序列看实际输出。"""
    def check(seq, expected):
        actual = run(step, seq)
        if actual != expected:
            raise AssertionError(("读数、实际、预期", seq, actual, expected))

    slow = (7, 7)
    check([2, 6, 4, 0, 0, 0, 0, 2, 2],
          [(8, 8), slow] + [(2, 12)] * 4 + [(0, 11), slow, (8, 8)])
    check([7] * 6 + [5, 0, 3, 1], [slow] * 9 + [(12, 2)])
    check([2, 4, 2, 2], [(8, 8), slow, slow, (8, 8)])
    check([4, 4] + [2] * 6 + [0], [slow, (2, 12), slow] + [(8, 8)] * 5 + [slow])
    check([0] * 11, [slow] * 10 + [None])
    check([4, 4] + [0] * 25, [slow] + [(2, 12)] * 4 + [(0, 11)] * 21 + [None])
    check([4] * 202, [slow] + [(2, 12)] * 4 + [(0, 12)] * 196 + [None])
    check([1] * 202, [slow] + [(12, 2)] * 4 + [(12, 0)] * 196 + [None])
    check([4] * 6 + [1, 1], [slow] + [(2, 12)] * 4 + [(0, 12), slow, (12, 2)])
    for pattern, limit in [([5], 16), ([7], 60), ([7, 5, 0], 60), ([7, 2], 60), ([4, 1], 60)]:
        check((pattern * 61)[:limit + 1], [slow] * limit + [None])

    # F 直行，L 左弯，R 右弯，X 十字。每个元素给出一串读数和正确的出口轮速。
    elements = {
        "F": ([2] * 7, (8, 8)),
        "L": ([6, 6, 4, 4, 6, 6], (6, 10)),
        "R": ([3, 3, 1, 1, 3, 3], (10, 6)),
        "X": ([7] * 10 + [5, 0, 2, 2], (8, 8)),
    }
    count = 0
    for route in itertools.product(elements, repeat=5):
        step(-1)  # 只在整条序列开头复位，元素之间不清记忆
        for part in route:
            seq, end = elements[part]
            for sample in seq:
                command = step(sample)
                if command < 0:
                    raise AssertionError(("早停", route, part))
                left, right = divmod(command, 32)
                wrong_left = part == "L" and left > right
                wrong_right = part == "R" and right > left
                wrong_straight = part in "FX" and left != right
                if wrong_left or wrong_right or wrong_straight:
                    raise AssertionError(("方向错误", route, part, sample, left, right))
            if (left, right) != end:
                raise AssertionError(("出口轮速不符", route, part, left, right))
        count += 1

    # TRIM 为 0 时交换左右输入，两侧输出也应相应交换。
    rng = random.Random(5104)
    mirror = [0, 4, 2, 6, 1, 5, 3, 7]
    for j in range(500):
        seq = [rng.randrange(8) for _ in range(120)]
        a = run(step, seq)
        b = run(step, [mirror[v] for v in seq])
        if [x[::-1] if x else x for x in a] != b:
            raise AssertionError(("左右不对称", j))
        if any(not 0 <= k <= 16 for pair in a if pair for k in pair):
            raise AssertionError(("格数超界", j))
    print(f"通过 {count} 组五段组合、500 组镜像随机输入及边界测试。仅验证软件逻辑。")


def show(step, readings):
    """新方向第一拍只观察。对照候选方向、记忆和计数看下一拍为什么转向。"""
    if any(not re.fullmatch("[01]{3}", v) for v in readings):
        sys.exit("每拍写左、中、右三个 0 或 1，以空格分开。例 010 110 100")
    names = {-1: "左", 0: "中", 1: "右", 2: "无"}
    state = (ctypes.c_int * 7)()
    print("假设已按键居中起步。每拍约 5 ms，1 表示已校正为黑。")
    print("拍数  左中右  左/右  候选  记忆  居中  单侧  全白   101  未确认")
    step(-1)
    for i, pattern in enumerate(readings, 1):
        command = step(int(pattern, 2))
        if command < 0:
            print(f"{i:4}   {pattern}    请求制动，停止重放")
            return
        left, right = divmod(command, 32)
        step.snapshot(state)
        pending, side, *counts = state
        memory = names[side] if side else "无"
        print(f"{i:4}   {pattern}   {left:2}/{right:2}   {names[pending]}    {memory}"
              + "".join(f"{n:6}" for n in counts))


if __name__ == "__main__":
    with compiled(Path(__file__).resolve().parents[1]) as action:
        if len(sys.argv) == 1:
            automatic(action)
        else:
            show(action, sys.argv[1:])
