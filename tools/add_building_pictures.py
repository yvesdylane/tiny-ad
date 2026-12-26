#!/usr/bin/env python3
"""Put pictures from tools/picture_buildings.gd into assets/ui/buildings.jpg, on the dark ground of the others.

Usage: python3 tools/add_building_pictures.py FOLDER FIRST KIND ...      (from the project folder)

FIRST is the place of the first kind in BUILDING_ORDER in cpp/src/screens/ui_kit.cpp, from 0.
Each kind has three places, one for each level. Needs Python with Pillow and numpy.
"""
import sys
from pathlib import Path

import numpy as np
from PIL import Image

FILE, CELL, COLUMNS = "assets/ui/buildings.jpg", 240, 8

folder, first, kinds = Path(sys.argv[1]), int(sys.argv[2]), sys.argv[3:]
old = Image.open(FILE).convert("RGB")
rows = -(-(first + len(kinds)) * 3 // COLUMNS)
sheet = Image.new("RGB", (old.width, max(old.height, rows * CELL)), (23, 18, 13))
sheet.paste(old)
down = np.linspace(-1, 1, CELL)[:, None]
light = np.clip(1.25 - np.hypot(down, down.T), 0.25, 1)[..., None]  # brighter behind the building
ground = Image.fromarray((np.array([92, 74, 52]) * light).astype(np.uint8))
for row, kind in enumerate(kinds):
    for level in (1, 2, 3):
        file = folder / f"{kind}_{level}.png"
        if file.exists():
            number = (first + row) * 3 + level - 1
            cell, picture = ground.copy(), Image.open(file).convert("RGBA")
            cell.paste(picture, (0, 0), picture)
            sheet.paste(cell, (number % COLUMNS * CELL, number // COLUMNS * CELL))
sheet.save(FILE, quality=92)
