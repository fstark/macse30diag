#!/usr/bin/env python3
"""MAME's picture of the screen, turned back into text.

  screen.py IMAGE    print the 34 text rows of the screen

IMAGE is a PNG (8 bits a sample: grey, RGB, palette, grey+alpha, RGBA) or a
PBM (P4). It must be 512x342. Text row r, column c is the 8x10 cell at pixel
(8c, 1+10r) (M7); each cell is matched exactly against the glyphs of
tools/font.py, and '?' is written when none matches.
"""

import os
import struct
import sys
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import font  # noqa: E402

WIDTH, HEIGHT = 512, 342
ROWS, COLS, TOP, CELL_H = 34, 64, 1, 10


def paeth(a, b, c):
    p = a + b - c
    pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
    if pa <= pb and pa <= pc:
        return a
    return b if pb <= pc else c


def read_png(data):
    """-> width, height, rows of booleans (True is black)."""
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        sys.exit("not a PNG")
    pos, idat, palette = 8, b"", None
    while pos < len(data):
        length, kind = struct.unpack(">I4s", data[pos:pos + 8])
        body = data[pos + 8:pos + 8 + length]
        pos += 12 + length
        if kind == b"IHDR":
            w, h, depth, ctype, _, _, interlace = struct.unpack(">IIBBBBB", body)
        elif kind == b"PLTE":
            palette = [body[i:i + 3] for i in range(0, len(body), 3)]
        elif kind == b"IDAT":
            idat += body
        elif kind == b"IEND":
            break
    channels = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}.get(ctype)
    if depth != 8 or channels is None or interlace:
        sys.exit(f"PNG of colour type {ctype}, depth {depth}, interlace {interlace}: not read")
    raw = zlib.decompress(idat)
    stride = w * channels
    prev = bytearray(stride)
    out = []
    p = 0
    for _ in range(h):
        filt, line = raw[p], bytearray(raw[p + 1:p + 1 + stride])
        p += 1 + stride
        for i in range(stride):
            a = line[i - channels] if i >= channels else 0
            b = prev[i]
            c = prev[i - channels] if i >= channels else 0
            if filt == 1:
                line[i] = (line[i] + a) & 0xFF
            elif filt == 2:
                line[i] = (line[i] + b) & 0xFF
            elif filt == 3:
                line[i] = (line[i] + ((a + b) >> 1)) & 0xFF
            elif filt == 4:
                line[i] = (line[i] + paeth(a, b, c)) & 0xFF
            elif filt != 0:
                sys.exit(f"PNG filter {filt}")
        prev = line
        row = []
        for x in range(w):
            px = line[x * channels:(x + 1) * channels]
            if ctype == 3:
                px = palette[px[0]]
            grey = px[0] if channels < 3 else (px[0] + px[1] + px[2]) // 3
            row.append(grey < 128)
        out.append(row)
    return w, h, out


def read_pbm(data):
    fields, pos = [], 0
    while len(fields) < 3:
        while data[pos:pos + 1].isspace():
            pos += 1
        if data[pos:pos + 1] == b"#":
            pos = data.index(b"\n", pos)
            continue
        start = pos
        while not data[pos:pos + 1].isspace():
            pos += 1
        fields.append(data[start:pos])
    if fields[0] != b"P4":
        sys.exit("not a P4 PBM")
    w, h = int(fields[1]), int(fields[2])
    pos += 1
    stride = (w + 7) // 8
    out = []
    for y in range(h):
        line = data[pos + y * stride:pos + (y + 1) * stride]
        out.append([bool(line[x >> 3] & (0x80 >> (x & 7))) for x in range(w)])
    return w, h, out


def text(path):
    with open(path, "rb") as f:
        data = f.read()
    w, h, px = read_pbm(data) if data[:2] == b"P4" else read_png(data)
    if (w, h) != (WIDTH, HEIGHT):
        sys.exit(f"{path}: picture is {w}x{h}, expected {WIDTH}x{HEIGHT}")
    lookup = {}
    for code, rows in sorted(font.glyphs().items(), reverse=True):
        lookup[rows] = font.CODES[code]
    lines = []
    for r in range(ROWS):
        chars = []
        for c in range(COLS):
            cell = bytes(
                sum(0x80 >> i for i in range(8) if px[TOP + CELL_H * r + y][8 * c + i])
                for y in range(CELL_H))
            chars.append(lookup.get(cell, "?"))
        lines.append("".join(chars))
    return lines


def main(argv):
    if len(argv) != 2:
        sys.exit(__doc__)
    sys.stdout.write("\n".join(text(argv[1])) + "\n")


if __name__ == "__main__":
    main(sys.argv)
