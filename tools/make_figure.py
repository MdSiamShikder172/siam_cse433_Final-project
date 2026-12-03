#!/usr/bin/env python3
"""Build a 2x2 figure: input image + the three filtered outputs (1024x1024).

Usage: python3 tools/make_figure.py
Output: pipeline.png  (upload this to Overleaf as Fig. 1)
"""
from pathlib import Path

from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parent.parent
ITEMS = [
    ("demo.png",                    "(a) Input image (demo.pgm)"),
    ("out_point_op_1024x1024.png",  "(b) Brightness/contrast (point_op)"),
    ("out_box_blur_1024x1024.png",  "(c) 3x3 box blur"),
    ("out_sobel_1024x1024.png",     "(d) Sobel edge detection"),
]

CELL_W, CELL_H = 440, 460
out = Image.new("L", (2 * CELL_W, 2 * CELL_H), 255)

for i, (name, label) in enumerate(ITEMS):
    im = Image.open(ROOT / name).convert("L")
    im.thumbnail((420, 420))
    cell = Image.new("L", (CELL_W, CELL_H), 255)
    cell.paste(im, ((CELL_W - im.width) // 2, 5))
    ImageDraw.Draw(cell).text((10, CELL_H - 25), label, fill=0)
    out.paste(cell, ((i % 2) * CELL_W, (i // 2) * CELL_H))

out.save(ROOT / "pipeline.png", dpi=(150, 150))
print("wrote pipeline.png")
