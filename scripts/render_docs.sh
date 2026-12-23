#!/bin/sh
# Regenerate the README images in docs/images/ (requires make and python3).
set -eu
cd "$(dirname "$0")/.."
make build/srender
out=docs/images
mkdir -p "$out"
r() { ./build/srender -W 400 -H 400 "$@"; }
r -l 1 -b knot  -o "$out/lesson1-wireframe.png"
r -l 2 -b knot  -o "$out/lesson2-random.png" --random-colors
r -l 2 -b scene -o "$out/lesson2-flat.png"
r -l 3 -b scene -o "$out/lesson3-zbuffer.png" --depth "$out/lesson3-depth.png"
python3 scripts/compress_png.py "$out"/*.png
