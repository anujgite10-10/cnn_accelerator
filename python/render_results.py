#!/usr/bin/env python3
"""Renders data/mri_slice.pgm and the C-simulation outputs side by side
into docs/images/mri_pipeline.png (needs Pillow)."""
import os
from PIL import Image, ImageDraw

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
panels = [("mri_slice.pgm", "Input MRI slice"),
          ("hls_pass1.pgm", "Pass 1: Gaussian denoise"),
          ("hls_pass2.pgm", "Pass 2: Laplacian edges")]
S, PAD, TXT = 256, 12, 26
canvas = Image.new("L", (3 * S + 4 * PAD, S + 2 * PAD + TXT), 255)
d = ImageDraw.Draw(canvas)
for i, (f, title) in enumerate(panels):
    im = Image.open(os.path.join(ROOT, "data", f)).resize((S, S), Image.NEAREST)
    x = PAD + i * (S + PAD)
    canvas.paste(im, (x, PAD + TXT))
    d.text((x, PAD), title, fill=0)
out = os.path.join(ROOT, "docs", "images", "mri_pipeline.png")
canvas.save(out)
print(f"[render] wrote {os.path.relpath(out, ROOT)}")
