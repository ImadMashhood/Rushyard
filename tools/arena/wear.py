"""Tileable earth clumps, fine fabric flecks and a clean runtime mask."""
from pathlib import Path
import numpy as np
from scipy.ndimage import gaussian_filter
from PIL import Image

dst = Path(__file__).resolve().parents[2] / 'art/Arena'
rng = np.random.default_rng(2468)

def octave(scale):
    a = gaussian_filter(rng.normal(size=(512,512)), scale, mode='wrap')
    return a / a.std()

dirt = octave(27)*.43 + octave(9)*.36 + octave(3)*.30 + octave(.8)*.29
speck = octave(.5)
layers = np.stack([.48+dirt*.24, .48+speck*.2, .46+octave(2)*.19], axis=-1)
Image.fromarray((np.clip(layers,0,1)*255).astype('uint8')).save(dst/'Soil.png')
Image.new('RGB', (8,8)).save(dst/'Clean.png')
