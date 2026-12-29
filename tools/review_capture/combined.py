"""DVIDS 629070. Low then high contact around a lead blocker."""
import os
from extract_duo import torch, gem, out, solve, read

# 256 x 144 sheet, carrier then incoming low player then high player.
rows = [
    [5329, 88, 87, 86, 235, 94, 107, 159, 89, 105],
    [5332, 100, 85, 84, 230, 90, 104, 165, 86, 96],
    [5335, 112, 85, 81, 212, 86, 101, 173, 84, 93],
    [5338, 121, 85, 79, 193, 86, 100, 175, 82, 89],
    [5341, 130, 84, 82, 182, 87, 93, 179, 82, 95],
    [5344, 133, 83, 77, 166, 92, 85, 177, 79, 99],
    [5347, 135, 86, 69, 156, 95, 76, 179, 77, 103],
    [5350, 129, 88, 77, 143, 99, 72, 166, 80, 91],
    [5353, 127, 90, 78, 139, 101, 71, 161, 82, 88],
    [5356, 118, 93, 80, 130, 101, 66, 151, 84, 87],
    [5360, 109, 96, 79, 131, 97, 79, 150, 87, 83],
]

if __name__ == '__main__':
    torch.set_num_threads(3)
    os.chdir(gem)
    sample = read('/tmp/rymotion/football/629070.mp4', rows, width=256)
    solve({'combined': sample}, out, gem, {'combined': 5345}, fps=30000 / 1001)
