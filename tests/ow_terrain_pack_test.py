#!/usr/bin/env python3
"""Ticket 068: reads assets/ow_terrain.dat with an independent parser; if smw-work exists, checks that every frame's
words decode to the same pixels as that pack's terrain.png. Skips the pixel check without smw-work (no ROM needed)."""
import os
import struct
import sys

here = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(here, '..', 'tools'))
import gfx_encode as g  # noqa: E402

d = open(os.path.join(here, '..', 'assets', 'ow_terrain.dat'), 'rb').read()
assert d[:8] == b'OWTERRPK' and struct.unpack('<II', d[8:16]) == (1, 35)
pos, packs = 272, {}
for _ in range(35):
    name, rid, n = struct.unpack('<24sHH', d[pos:pos + 28])
    tiles = d[pos + 28:pos + 28 + 24 * n]
    pal = struct.unpack('<7H', d[pos + 28 + 24 * n:pos + 42 + 24 * n])
    frames = struct.unpack('<564H', d[pos + 42 + 24 * n:pos + 42 + 24 * n + 1128])
    pos += 42 + 24 * n + 1128
    packs[name.rstrip(b'\0').decode()] = (tiles, pal, frames)
assert pos == len(d) and len(packs) == 35

root = os.path.expanduser('~/Github/smw-work/out/graphics-atlas/terrain')
checked = 0
for name, folder in (('grassland', 'grassland'), ('stone', 'resources/stone'), ('bedrock', 'resources/bedrock')):
    png = os.path.join(root, folder, 'terrain.png')
    if not os.path.exists(png):
        continue
    w, h, rows = g.read_png(png)
    tiles, pal, frames = packs[name]
    for f in range(141):
        for q, word in enumerate(frames[f * 4:f * 4 + 4]):  # TL, BL, TR, BR
            px = g.decode_tile(tiles[(word & 0x3FFF) * 24:][:24])
            if word & 0x4000:
                px = [r[::-1] for r in px]
            if word & 0x8000:
                px = px[::-1]
            x0, y0 = (f % 16) * 16 + (q // 2) * 8, (f // 16) * 16 + (q % 2) * 8
            for y in range(8):
                assert bytes(px[y]) == rows[y0 + y][x0:x0 + 8], (name, f, q, y)
    checked += 1
print('ok (%s)' % ('%d packs matched terrain.png' % checked if checked else 'pixel check skipped: no smw-work'))
