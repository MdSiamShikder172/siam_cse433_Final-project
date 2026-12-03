
"""Convert PGM files to PNG so they can be viewed/inserted in the report.

Usage: python3 tools/pgm2png.py out_sobel_1024x1024.pgm ...
Requires: pip install pillow
"""
import sys
from pathlib import Path

if len(sys.argv) < 2:
    sys.exit("usage: python3 tools/pgm2png.py <image.pgm> ...")

try:
    from PIL import Image
except ImportError:
    sys.exit("Pillow is not installed. Run:  pip install pillow")

for path in sys.argv[1:]:
    out = Path(path).with_suffix(".png")
    with Image.open(path) as img:
        img.save(out)
    print("saved", out)
