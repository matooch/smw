# Builds coop_characters.dat: Toad and Toadette for players 3 and 4 of simultaneous co-op.
#
# Source art: "Expanded SMW Sprites for Mario, Luigi, Toad and Toadette (Part 1: SMW Power-Ups)" by GlacialSiren484
# and contributors (The Spriters Resource), free to use with credit.
#
# The game draws a player from 16x16 tiles of GFX32 chosen per pose. Every pose in coop_characters_poses.txt (dumped
# from the game: each pose's head and body tiles and where they sit) is drawn as Mario, matched to the Mario frame on
# the sheet, and the Toad or Toadette frame in the same place on the sheet supplies that pose's tiles. Only those tiles
# and their palettes (colors 6-15, normal and fire) are written; the game puts them over its own GFX32 at startup.
#
#   python assets/coop_characters.py <sheet.png> [smw_assets.dat] [coop_characters.dat]
import json, struct, sys, os
from collections import Counter, defaultdict
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sheet_path = sys.argv[1]
assets_path = sys.argv[2] if len(sys.argv) > 2 else 'smw_assets.dat'
out_path = sys.argv[3] if len(sys.argv) > 3 else 'coop_characters.dat'

im = Image.open(sheet_path).convert('RGB')
W, H = im.size
px = im.load()

def load_gfx32(path):
  data = open(path, 'rb').read()
  count, = struct.unpack_from('<I', data, 80)
  offset = 88 + count * 4 + struct.unpack_from('<I', data, 84)[0]
  for i in range(count):
    size, = struct.unpack_from('<I', data, 88 + i * 4)
    offset = (offset + 3) & ~3
    if i == 1:  # kGfx32
      return data[offset:offset + size]
    offset += size
gfx32 = load_gfx32(assets_path)

# Sheet layout: the rows just under each section's title, to its end.
NAVY, CELL_BG = (44, 59, 109), {(132, 157, 189), (58, 111, 51)}
BG = CELL_BG | {NAVY}
SECTIONS = {
  'small_mario': (120, 430), 'small_toad': (807, 1117), 'small_toadette': (1128, 1438),
  'super_mario': (1450, 1760), 'super_toad': (2139, 2449), 'super_toadette': (2462, 2827),
  'fire_toad': (3524, 3834), 'fire_toadette': (3845, 4210),
}
# Where a character's frame usually sits relative to Mario's, and its fire frames relative to its super frames.
DELTA = {('small', 'toad'): 687, ('super', 'toad'): 689, ('small', 'toadette'): 1008, ('super', 'toadette'): 1012}
FIRE_DELTA = {'toad': 1385, 'toadette': 1383}

def find_cells(y0, y1):
  seen, out = set(), []
  for y in range(y0, y1):
    for x in range(W):
      if (x, y) in seen or px[x, y] not in CELL_BG:
        continue
      stack, box = [(x, y)], [x, y, x, y]
      seen.add((x, y))
      while stack:
        cx, cy = stack.pop()
        box = [min(box[0], cx), min(box[1], cy), max(box[2], cx), max(box[3], cy)]
        for n in ((cx + 1, cy), (cx - 1, cy), (cx, cy + 1), (cx, cy - 1)):
          if 0 <= n[0] < W and y0 <= n[1] < y1 and n not in seen and px[n] != NAVY:
            seen.add(n)
            stack.append(n)
      if box[2] - box[0] >= 20 and box[3] - box[1] >= 20:
        out.append((box[0], box[1], box[2] + 1, box[3] + 1))
  return out
cells = {name: find_cells(*rows) for name, rows in SECTIONS.items()}

def cell_mask(b):
  return {(x - b[0], y - b[1]) for y in range(b[1], b[3]) for x in range(b[0], b[2]) if px[x, y] not in BG}

def tile_inks(ram):
  off, inks = ram - 0x2000, {}
  for y in range(16):
    for x in range(16):
      o = off + (y >> 3) * 0x200 + (x >> 3) * 32 + (y & 7) * 2
      s = 7 - (x & 7)
      inks[x, y] = ((gfx32[o] >> s) & 1) | ((gfx32[o + 1] >> s) & 1) << 1 | \
                   ((gfx32[o + 16] >> s) & 1) << 2 | ((gfx32[o + 17] >> s) & 1) << 3
  return inks

# Poses: power, pose, cape image | on-screen x, y | dynamic tile pointers | pieces x,y,chr,flags,large.
poses = []
for line in open(os.path.join(HERE, 'coop_characters_poses.txt')):
  a, b, c, d = line.split('|')
  power, pose, cape = map(int, a.split())
  if cape:
    continue  # The cape is the same for everyone.
  osx, osy = map(int, b.split())
  ptr = list(map(int, c.split()))
  pieces = []
  for t in d.split():
    x, y, chr_, flags, large = map(int, t.split(','))
    if large and chr_ in (0, 2):  # Head and body tiles from GFX32.
      pieces.append((x - osx, y - osy, ptr[chr_ >> 1], bool(flags & 0x40)))
  poses.append((power, pose, pieces))

def render(pieces):
  pts = set()
  for x0, y0, ram, flip in pieces:
    for (x, y), ink in tile_inks(ram).items():
      if ink:
        pts.add((x0 + (15 - x if flip else x), y0 + y))
  return pts

def best_cell(points, section):
  best = (0, None, None)
  minx, miny = min(x for x, _ in points), min(y for _, y in points)
  for b in cells[section]:
    m = cell_mask(b)
    if not m:
      continue
    mx, my = min(x for x, _ in m), min(y for _, y in m)
    for dx in range(-3, 4):
      for dy in range(-3, 4):
        ox, oy = mx - minx + dx, my - miny + dy
        s = {(x + ox, y + oy) for x, y in points}
        iou = len(s & m) / len(s | m)
        if iou > best[0]:
          best = (iou, b, (ox, oy))
  return best

def char_cell(mario_cell, size, char):
  # The frame in the same place, or failing that the most alike frame of the same size.
  mm, best = cell_mask(mario_cell), (-1, None)
  for b in cells[size + '_' + char]:
    if (b[2] - b[0], b[3] - b[1]) != (mario_cell[2] - mario_cell[0], mario_cell[3] - mario_cell[1]):
      continue
    m = cell_mask(b)
    score = len(mm & m) / max(1, len(mm | m)) + 0.15 * (b[0] == mario_cell[0]) + \
            0.5 * (b[0] == mario_cell[0] and b[1] - mario_cell[1] == DELTA[size, char])
    if score > best[0]:
      best = (score, b)
  return best[1]

matches = []
for power, pose, pieces in poses:
  size, points = 'small' if power == 0 else 'super', render(pieces)
  if not points:
    continue
  iou, cell, off = best_cell(points, size + '_mario')
  if iou >= 0.6:
    matches.append((iou, power, pose, pieces, size, cell, off))
matches.sort(key=lambda m: -m[0])  # The closest matches pick the art of shared tiles.

def fire_colors(char):
  votes = defaultdict(Counter)
  fire, d = set(cells['fire_' + char]), FIRE_DELTA[char]
  for b in cells['super_' + char]:
    if (b[0], b[1] + d, b[2], b[3] + d) in fire:
      for y in range(b[1], b[3]):
        for x in range(b[0], b[2]):
          if px[x, y] not in BG and px[x, y + d] not in BG:
            votes[px[x, y]][px[x, y + d]] += 1
  return {c: v.most_common(1)[0][0] for c, v in votes.items()}

# The fixed player colors 1-5 of the game's sprite palette 8.
FIXED_COLORS = [(248, 248, 248), (0, 0, 0), (136, 88, 24), (216, 160, 56), (248, 216, 112)]

def bgr555(c):
  return (c[0] >> 3) | (c[1] >> 3) << 5 | (c[2] >> 3) << 10

out = bytearray(b'SMWCOOPC' + struct.pack('<II', 2, 2))
for char in ('toad', 'toadette'):
  # Each pixel is its normal color and its color in the fire frame, so that parts sharing a normal color but not a fire
  # one (white cap and white trousers) get inks of their own.
  fire_cells, fd, fire = set(cells['fire_' + char]), FIRE_DELTA[char], fire_colors(char)
  pixels, colors = {}, Counter()
  for iou, power, pose, pieces, size, cell, (ox, oy) in matches:
    frame = char_cell(cell, size, char)
    has_fire = size == 'super' and (frame[0], frame[1] + fd, frame[2], frame[3] + fd) in fire_cells
    for x0, y0, ram, flip in pieces:
      if any(k[0] == ram for k in pixels):
        continue
      for y in range(16):
        for x in range(16):
          sx, sy = frame[0] + x0 + (15 - x if flip else x) + ox, frame[1] + y0 + y + oy
          c = px[sx, sy] if frame[0] <= sx < frame[2] and frame[1] <= sy < frame[3] else None
          if c is None or c in BG:
            pixels[ram, x, y] = None
            continue
          f = px[sx, sy + fd] if has_fire else None
          pixels[ram, x, y] = (c, fire.get(c, c) if f is None or f in BG else f)
          colors[pixels[ram, x, y]] += 1
  # The game's player palette: colors 1-5 are fixed (white, black, brown, tan, yellow) and 6-15 are the player's own,
  # swapped for fire. Pixels that stay one of the fixed colors in both palettes use them; the ten most common other
  # color pairs take 6-15, and the rest go to the closest.
  fixed = [(c, c) for c in FIXED_COLORS]
  def near(a, b):
    return sum((p - q) ** 2 for p, q in zip(a, b))
  own = [c for c, _ in colors.most_common() if not (c[0] == c[1] and min(near(c[0], f) for f in FIXED_COLORS) < 300)][:10]
  palette = fixed + own
  def ink(c):
    if c is None:
      return 0
    return 1 + min(range(len(palette)), key=lambda i: near(palette[i][0] + palette[i][1], c[0] + c[1]))
  for pal in ([c[0] for c in own], [c[1] for c in own]):
    words = [bgr555(c) for c in pal]
    out += struct.pack('<10H', *(words + [0] * (10 - len(words))))
  rams = sorted({k[0] for k in pixels})
  out += struct.pack('<I', len(rams))
  for ram in rams:
    tile = bytearray(128)  # Top 8 rows (64 bytes), then bottom 8 rows, in GFX32's 4bpp layout.
    for y in range(16):
      for x in range(16):
        k = ink(pixels[ram, x, y])
        o = (y >> 3) * 64 + (x >> 3) * 32 + (y & 7) * 2
        bit = 1 << (7 - (x & 7))
        for plane, at in ((0, o), (1, o + 1), (2, o + 16), (3, o + 17)):
          if k >> plane & 1:
            tile[at] |= bit
    out += struct.pack('<H', ram - 0x2000) + tile
  print(char, len(rams), 'tiles,', len(colors), 'colors')
open(out_path, 'wb').write(out)
print('wrote', out_path, len(out), 'bytes,', len(matches), 'poses matched')
