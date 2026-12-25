#!/usr/bin/env python3
"""Give the pictures in assets/ui/buildings.jpg the dark ground that 0 A.D.'s icons have.

Usage: python3 tools/darken_buildings.py      (from the project folder, once after the pictures were made)

Needs Python with Pillow and numpy.
"""
import numpy as np
from PIL import Image, ImageFilter

FILE, CELL = "assets/ui/buildings.jpg", 240

sheet = np.asarray(Image.open(FILE).convert("RGB"), np.int16)
result = sheet.astype(np.uint8)
down = np.linspace(-1, 1, CELL)[:, None]
light = np.clip(1.25 - np.hypot(down, down.T), 0.25, 1)[..., None]  # brighter behind the building
ground = (np.array([92, 74, 52]) * light).astype(np.float32)
for y in range(0, sheet.shape[0], CELL):
    for x in range(0, sheet.shape[1], CELL):
        cell = sheet[y:y + CELL, x:x + CELL]
        away = np.abs(cell - np.median(cell[:, [1, 2, -3, -2]], axis=1)[:, None]).max(axis=2)  # the old ground is the same along each row
        part = Image.fromarray((np.clip((away - 9) / 10, 0, 1) * 255).astype(np.uint8)).filter(ImageFilter.MedianFilter(3))
        part = np.asarray(part, np.float32)[..., None] / 255
        result[y:y + CELL, x:x + CELL] = np.clip(cell * 1.3, 0, 255) * part + ground * (1 - part)
Image.fromarray(result).save(FILE, quality=92)
