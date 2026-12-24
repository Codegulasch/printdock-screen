# Wandelt die Simulator-Bilder (PPM) in PNG um: python3 scripts/ppm2png.py <quelle> <ziel>
import os, sys
from PIL import Image
src, dst = sys.argv[1], sys.argv[2]
os.makedirs(dst, exist_ok=True)
for f in sorted(os.listdir(src)):
    if f.endswith('.ppm'):
        Image.open(os.path.join(src, f)).save(os.path.join(dst, f[:-4] + '.png'))
        print(f[:-4] + '.png')
