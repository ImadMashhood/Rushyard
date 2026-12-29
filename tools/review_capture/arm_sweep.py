"""Corner charge. Severe occlusion during contact. Use timing only."""
import os
from extract_duo import torch, gem, out, solve, read

rows = [
    [345, 108, 63, 99, 27, 60, 101],
    [347, 111, 60, 100, 47, 60, 102],
    [349, 108, 56, 109, 61, 60, 105],
    [351, 99, 57, 110, 70, 61, 105],
    [353, 93, 59, 105, 72, 61, 102],
    [356, 88, 64, 103, 72, 59, 107],
    [359, 102, 67, 101, 79, 56, 105],
    [362, 121, 65, 103, 86, 53, 105],
    [365, 135, 60, 110, 92, 62, 105],
    [368, 144, 58, 108, 86, 78, 99],
    [371, 150, 62, 113, 73, 88, 77],
    [374, 151, 64, 105, 70, 99, 67],
]
if __name__ == '__main__':
    torch.set_num_threads(3)
    os.chdir(gem)
    solve({'arm_sweep': read('1.gif', rows)}, out, gem, {'arm_sweep': 352}, fps=22.)
