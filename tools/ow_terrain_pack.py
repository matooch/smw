#!/usr/bin/env python3
"""Ticket 068: pack the original generated terrain art into one committed file, assets/ow_terrain.dat.

  ow_terrain_pack.py <.../out/graphics-atlas/terrain> [out.dat]    (default out: assets/ow_terrain.dat)

Inputs are the 16 biome packs (<terrain>/<biome>/) and 19 material packs (<terrain>/resources/<folder>/ named by
resources/registry.json). They are original art drawn by code (QUESTIONS G12). The path must be inside
out/graphics-atlas/terrain/: the rest of the atlas is ROM-derived and is never read. Python standard library only.

File layout, all little-endian:
  header   8 bytes magic "OWTERRPK", u32 version (1), u32 pack count
  u8       mask_to_frame[256]   neighbour mask (N,E,S,W,NE,SE,SW,NW = bits 0-7) -> frame 0..46; same for every pack
  per pack:
    char   name[24]             NUL padded: biome folder ("grassland") or material folder ("grass")
    u16    registry_id          OwMat/OwItem id from registry.json, or 0xFFFF for a biome theme
    u16    used_tiles           n
    u8     tiles[n][24]         SNES 3bpp, pack-local tile 0..n-1 (the pack's tile 0x100 + i becomes i)
    u16    palette[7]           colours for pixel indices 1-7 as BGR555 (index 0 is transparent)
    u16    frames[141][4]       frame = 47 * variant + configuration; words in TL, BL, TR, BR order, each
                                local tile | h flip << 14 | v flip << 15 (no palette row: the loader picks it)
"""
import json
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gfx_encode as g  # noqa: E402

FRAMES, THEME = 141, 0xFFFF


def check_root(root):
    root = os.path.realpath(root)
    if root.split(os.sep)[-3:] != ['out', 'graphics-atlas', 'terrain']:
        raise ValueError('refusing %s: only out/graphics-atlas/terrain/ is original art' % root)
    return root


def bgr555(rgb):
    if any(c % 8 for c in rgb):
        raise ValueError('colour %r is not a multiple of 8 per channel' % (rgb,))
    return rgb[0] >> 3 | rgb[1] >> 3 << 5 | rgb[2] >> 3 << 10


def read_pack(folder, name, rid):
    m = json.load(open(os.path.join(folder, 'map16.json')))
    n = m['used_tiles']
    tiles = open(os.path.join(folder, 'FG3.3bpp'), 'rb').read()
    w, h, rows = g.read_png(os.path.join(folder, 'FG3.png'))  # rejects non-indexed; encode rejects values > 7
    if g.encode(w, h, rows) != tiles:
        raise ValueError('%s: FG3.png does not encode to FG3.3bpp' % name)
    if m['palette_row'] != 4 or m['variant_stride'] != 47 or m['block_base'] != 0x100 or len(m['palette_patch']) != 7:
        raise ValueError('%s: unexpected map16.json fields' % name)
    words = []
    for f in range(FRAMES):
        for t in m['blocks']['%X' % (0x100 + f)]:
            local = int(t['tile'], 16) - 0x100
            if not 0 <= local < n or t['pal'] != 4:
                raise ValueError('%s frame %d: bad tile %s pal %s' % (name, f, t['tile'], t['pal']))
            words.append(local | t['h'] << 14 | t['v'] << 15)
    used = sorted({w & 0x3FFF for w in words})
    if used != list(range(n)):
        raise ValueError('%s: tiles are not exactly 0..%d' % (name, n - 1))
    pack = struct.pack('<24sHH', name.encode(), rid, n) + tiles[:24 * n]
    pack += struct.pack('<7H', *map(bgr555, m['palette_patch'])) + struct.pack('<%dH' % len(words), *words)
    return bytes(m['mask_to_frame']), pack


def build(root):
    root = check_root(root)
    res = os.path.join(root, 'resources')
    reg = json.load(open(os.path.join(res, 'registry.json')))
    jobs = [(os.path.join(root, d), d, THEME) for d in sorted(os.listdir(root)) if os.path.isfile(os.path.join(root, d, 'map16.json'))]
    jobs += [(os.path.join(res, v['folder']), v['folder'], int(k)) for k, v in sorted(reg.items(), key=lambda kv: int(kv[0])) if v.get('folder')]
    masks, packs = set(), []
    for folder, name, rid in jobs:
        mask, pack = read_pack(folder, name, rid)
        masks.add(mask)
        packs.append(pack)
    assert len(masks) == 1, 'mask_to_frame differs between packs'
    return b'OWTERRPK' + struct.pack('<II', 1, len(packs)) + masks.pop() + b''.join(packs)


if __name__ == '__main__':
    if len(sys.argv) not in (2, 3):
        print(__doc__.strip(), file=sys.stderr)
        sys.exit(2)
    out = sys.argv[2] if len(sys.argv) == 3 else os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'assets', 'ow_terrain.dat')
    try:
        data = build(sys.argv[1])
    except (ValueError, KeyError, OSError) as e:
        print('ow_terrain_pack: %s' % e, file=sys.stderr)
        sys.exit(1)
    open(out, 'wb').write(data)
    print('%s: %d bytes' % (out, len(data)))
