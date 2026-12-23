#!/usr/bin/env python3
"""Recompress PNGs written by srender (stored deflate) with zlib level 9.

srender has no dependencies, so its PNG writer emits uncompressed deflate
blocks. This script (stdlib only) rewrites such files in place with the Up
filter and maximum compression so they are small enough to commit.

usage: compress_png.py FILE.png [FILE.png ...]
"""
import struct
import sys
import zlib


def chunks(data):
    pos = 8
    while pos < len(data):
        (length,) = struct.unpack(">I", data[pos:pos + 4])
        ctype = data[pos + 4:pos + 8]
        yield ctype, data[pos + 8:pos + 8 + length]
        pos += 12 + length


def chunk(ctype, payload):
    crc = zlib.crc32(ctype + payload) & 0xFFFFFFFF
    return struct.pack(">I", len(payload)) + ctype + payload + struct.pack(">I", crc)


def recompress(path):
    data = open(path, "rb").read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise SystemExit(f"{path}: not a PNG")
    ihdr, idat = None, b""
    for ctype, payload in chunks(data):
        if ctype == b"IHDR":
            ihdr = payload
        elif ctype == b"IDAT":
            idat += payload
    width, height, depth, color = struct.unpack(">IIBB", ihdr[:10])
    if depth != 8 or color != 2:
        raise SystemExit(f"{path}: expected 8-bit RGB")
    raw = zlib.decompress(idat)
    stride = width * 3
    out = bytearray()
    prev = bytes(stride)
    for y in range(height):
        row = raw[y * (stride + 1):(y + 1) * (stride + 1)]
        if row[0] != 0:
            raise SystemExit(f"{path}: already filtered")
        line = row[1:]
        out.append(2)  # Up filter
        out.extend((line[i] - prev[i]) & 0xFF for i in range(stride))
        prev = line
    png = data[:8] + chunk(b"IHDR", ihdr) + chunk(b"IDAT", zlib.compress(bytes(out), 9)) + chunk(b"IEND", b"")
    open(path, "wb").write(png)
    print(f"{path}: {len(data)} -> {len(png)} bytes")


if __name__ == "__main__":
    for p in sys.argv[1:]:
        recompress(p)
