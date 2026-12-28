#!/usr/bin/env python3
"""Ticket 064: gfx_encode round trip and a hand-computed tile. Test images are generated here (no ROM data)."""
import os
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools'))
import gfx_encode as g  # noqa: E402

# Hand-computed: a tile of index 5 (binary 101) has planes 0 and 2 all set, plane 1 clear.
t = g.encode_tile([[5] * 8 for _ in range(8)])
assert t == bytes([0xFF, 0x00] * 8 + [0xFF] * 8), t.hex()
# One pixel: index 6 at (x 0, y 1) -> plane 1 bit 7 of row 1, plane 2 bit 7 of row 1.
px = [[0] * 8 for _ in range(8)]
px[1][0] = 6
t = g.encode_tile(px)
assert t[3] == 0x80 and t[17] == 0x80 and sum(t) == 0x100, t.hex()

# Round trip through a real PNG file: a 128x16 synthetic pattern (32 tiles) using every index 0-7.
w, h = 128, 16
rows = [bytes(((x * 3 + y * 5 + (x >> 3)) & 7) for x in range(w)) for y in range(h)]
with tempfile.TemporaryDirectory() as d:
    a, b, c = os.path.join(d, 'a.png'), os.path.join(d, 'a.bin'), os.path.join(d, 'b.png')
    g.write_png(a, w, h, rows)
    assert g.main(['x', a, b]) == 0
    data = open(b, 'rb').read()
    assert len(data) == 32 * 24
    assert g.main(['x', '--decode', b, c]) == 0
    assert g.read_png(c) == (w, h, rows)

# Errors: an index above 7, and a size that is not a multiple of 8.
for bad_w, bad_h, bad_rows in ((8, 8, [bytes([8] * 8)] * 8), (12, 8, [bytes(12)] * 8)):
    try:
        g.encode(bad_w, bad_h, bad_rows)
        raise AssertionError('no error for a bad image')
    except ValueError:
        pass
print('ok')
