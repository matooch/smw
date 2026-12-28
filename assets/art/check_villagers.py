"""Check rendered 8x8 cells against a private atlas directory (requires Pillow)."""
import sys
from pathlib import Path
from PIL import Image
from villagers import pose


def pattern(rows):
    # First occurrence numbering preserves regions regardless of palette order.
    labels = {}
    return bytes(labels.setdefault(c, len(labels)) for row in rows for c in row)


def check(directory, frames=None):
    originals = set()
    files = sorted((directory / 'gfx').glob('GFX*.png'))
    assert len(files) >= 52, 'Expected the complete graphics atlas'
    count = 0
    for path in files:
        sheet = Image.open(path).convert('RGB')
        # Sample the centres of the 3x pixels, avoiding the grid and labels.
        for y in range(31, sheet.height - 21, 24):
            for x in range(35, sheet.width - 21, 24):
                tile = [[sheet.getpixel((x + i*3, y + j*3)) for i in range(8)] for j in range(8)]
                for order in (tile, tile[::-1]):
                    originals.add(pattern(order))
                    originals.add(pattern([r[::-1] for r in order]))
                count += 1
    matches = plain = cells = 0
    if frames is None:
        frames = ((d, f, pose(d // 6, d % 6, f)) for d in range(24) for f in range(16))
    for design, frame, rows in frames:
        for y in range(0, len(rows), 8):
            for x in (0, 8):
                key = pattern([r[x:x+8] for r in rows[y:y+8]])
                cells += 1
                if key in originals:
                    if max(key) == 0:
                        plain += 1
                    else:
                        print('match', design, frame, x, y)
                        matches += 1
    print(f'{cells} cells vs {count} atlas tiles, including flips, {plain} fills, {matches} non-fill matches')
    return bool(matches)


if __name__ == '__main__':
    sys.exit(check(Path(sys.argv[1])))
