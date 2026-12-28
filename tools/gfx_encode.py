#!/usr/bin/env python3
"""Original-art encoder (ticket 064): indexed PNG <-> SNES 3bpp tiles, for new open-world tiles.

  gfx_encode.py in.png out.bin            encode: 8x8 tiles row by row, 24 bytes each
  gfx_encode.py --decode in.bin out.png   decode (round trips; a 16-tile-wide sheet with a grey palette)

The input is an 8-bit indexed (or 8-bit greyscale) PNG whose width and height are multiples of 8, with pixel values
0-7. A 3bpp tile is 24 bytes: for each row y, byte 2y is bit plane 0 and byte 2y+1 is plane 1; then byte 16+y is plane
2. The leftmost pixel is bit 7. Python standard library only. Use it for original art only, never for ROM pixels.
"""
import struct
import sys
import zlib

PNG_SIG = b'\x89PNG\r\n\x1a\n'


def read_png(path):
    """Returns (width, height, rows): rows is a list of bytes, one value per pixel."""
    data = open(path, 'rb').read()
    if data[:8] != PNG_SIG:
        raise ValueError('not a PNG')
    pos, idat, hdr = 8, b'', None
    while pos < len(data):
        n, kind = struct.unpack('>I4s', data[pos:pos + 8])
        body = data[pos + 8:pos + 8 + n]
        pos += 12 + n
        if kind == b'IHDR':
            hdr = struct.unpack('>IIBBBBB', body)
        elif kind == b'IDAT':
            idat += body
        elif kind == b'IEND':
            break
    w, h, depth, ctype, _, _, interlace = hdr
    if depth not in (1, 2, 4, 8) or ctype not in (0, 3) or interlace:
        raise ValueError('need an indexed or greyscale PNG of 1-8 bits, not interlaced')
    rb = (w * depth + 7) // 8  # bytes per row; the filter byte distance is 1 for depth <= 8
    raw, rows, prev = zlib.decompress(idat), [], bytearray(rb)
    for y in range(h):
        f, line = raw[y * (rb + 1)], bytearray(raw[y * (rb + 1) + 1:(y + 1) * (rb + 1)])
        for x in range(rb):  # Undo the row filter (1 byte per pixel).
            a = line[x - 1] if x else 0
            b, c = prev[x], prev[x - 1] if x else 0
            if f == 1:
                line[x] = (line[x] + a) & 255
            elif f == 2:
                line[x] = (line[x] + b) & 255
            elif f == 3:
                line[x] = (line[x] + (a + b) // 2) & 255
            elif f == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                line[x] = (line[x] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
            elif f != 0:
                raise ValueError('bad PNG filter %d' % f)
        # Unpack sub-byte pixels, leftmost in the high bits (greyscale below 8 bits is not rescaled).
        rows.append(bytes(line) if depth == 8 else bytes((line[x * depth // 8] >> (8 - depth - x * depth % 8)) & ((1 << depth) - 1) for x in range(w)))
        prev = line
    return w, h, rows


def write_png(path, w, h, rows):
    """An 8-bit indexed PNG with an 8-entry grey palette."""
    def chunk(kind, body):
        return struct.pack('>I', len(body)) + kind + body + struct.pack('>I', zlib.crc32(kind + body))
    pal = b''.join(bytes([v * 36] * 3) for v in range(8))
    raw = b''.join(b'\0' + r for r in rows)
    with open(path, 'wb') as f:
        f.write(PNG_SIG + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 3, 0, 0, 0)) + chunk(b'PLTE', pal) +
                chunk(b'IDAT', zlib.compress(raw)) + chunk(b'IEND', b''))


def encode_tile(px):
    """px: 8 rows of 8 values 0-7 -> 24 bytes."""
    out = bytearray(24)
    for y in range(8):
        for x in range(8):
            v, bit = px[y][x], 0x80 >> x
            if v & 1:
                out[2 * y] |= bit
            if v & 2:
                out[2 * y + 1] |= bit
            if v & 4:
                out[16 + y] |= bit
    return bytes(out)


def decode_tile(d):
    return [[((d[2 * y] >> (7 - x)) & 1) | ((d[2 * y + 1] >> (7 - x)) & 1) << 1 | ((d[16 + y] >> (7 - x)) & 1) << 2
             for x in range(8)] for y in range(8)]


def encode(w, h, rows):
    if w % 8 or h % 8:
        raise ValueError('width and height must be multiples of 8 (got %dx%d)' % (w, h))
    for y, r in enumerate(rows):
        for x, v in enumerate(r):
            if v > 7:
                raise ValueError('pixel (%d, %d) has index %d; 3bpp allows 0-7' % (x, y, v))
    return b''.join(encode_tile([rows[ty * 8 + y][tx * 8:tx * 8 + 8] for y in range(8)])
                    for ty in range(h // 8) for tx in range(w // 8))


def decode(data, cols=16):
    if len(data) % 24:
        raise ValueError('3bpp data must be a multiple of 24 bytes')
    n = len(data) // 24
    tr = (n + cols - 1) // cols
    rows = [bytearray(cols * 8) for _ in range(tr * 8)]
    for i in range(n):
        px = decode_tile(data[i * 24:i * 24 + 24])
        for y in range(8):
            rows[(i // cols) * 8 + y][(i % cols) * 8:(i % cols) * 8 + 8] = bytes(px[y])
    return cols * 8, tr * 8, [bytes(r) for r in rows]


def main(argv):
    if len(argv) == 4 and argv[1] == '--decode':
        w, h, rows = decode(open(argv[2], 'rb').read())
        write_png(argv[3], w, h, rows)
    elif len(argv) == 3:
        open(argv[2], 'wb').write(encode(*read_png(argv[1])))
    else:
        print(__doc__.strip(), file=sys.stderr)
        return 2
    return 0


if __name__ == '__main__':
    try:
        sys.exit(main(sys.argv))
    except ValueError as e:
        print('gfx_encode: %s' % e, file=sys.stderr)
        sys.exit(1)
