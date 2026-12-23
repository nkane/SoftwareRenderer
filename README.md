# Software Renderer

[![ci](https://github.com/nkane/SoftwareRenderer/actions/workflows/ci.yml/badge.svg)](https://github.com/nkane/SoftwareRenderer/actions/workflows/ci.yml)

A small CPU rasterizer written in plain C11, built lesson by lesson following
Dmitry Sokolov's [tinyrenderer](https://github.com/ssloy/tinyrenderer/wiki)
course. No GPU, no graphics API, no third-party libraries. The program writes
pixels into a framebuffer and nothing else.

The renderer core doesn't depend on any platform. Two front-ends sit on top of it:

- **`srender`**: a headless command-line tool that renders to PNG or TGA (macOS, Linux, Windows).
- **`srender_win32`**: a Win32 window that shows the same core rendering live, with keyboard controls.

The project began in 2018 as a Win32 "hello window" exercise in the spirit of
Handmade Hero. Those first two steps are kept in [`lessons/`](lessons).

## Lesson progress

| # | tinyrenderer lesson | Status |
|---|---|---|
| 0 | Win32 hello world and window (pre-course setup) | ✅ [`lessons/`](lessons) |
| 1 | Bresenham's line drawing, wireframe rendering | ✅ |
| 2 | Triangle rasterization, flat shading, back-face culling | ✅ |
| 3 | Hidden-surface removal with a z-buffer | ✅ (texture mapping not done, see [#2](https://github.com/nkane/SoftwareRenderer/issues/2)) |
| 4 | Perspective projection | ⏳ [#3](https://github.com/nkane/SoftwareRenderer/issues/3) |
| 5 | Moving the camera (look-at, viewport) | ⏳ [#4](https://github.com/nkane/SoftwareRenderer/issues/4) |
| 6 | Shaders (Gouraud, Phong, normal maps) | ⏳ [#5](https://github.com/nkane/SoftwareRenderer/issues/5) |
| 7 | Shadow mapping | ⏳ [#6](https://github.com/nkane/SoftwareRenderer/issues/6) |
| 8 | Ambient occlusion | ⏳ [#7](https://github.com/nkane/SoftwareRenderer/issues/7) |

### Lesson 1: Bresenham lines and wireframe

`draw_line` is an integer-only Bresenham that handles all eight octants. Both
endpoints are always drawn, and the pixel set doesn't depend on which endpoint
comes first. The wireframe draws every edge of every triangle.

<img src="docs/images/lesson1-wireframe.png" width="320" alt="Wireframe trefoil knot">

### Lesson 2: triangle rasterization and flat shading

`draw_triangle` uses a bounding box and edge functions. A pixel is drawn when
its centre is inside the triangle. Centres that fall exactly on an edge follow
the **top-left fill rule**, so triangles that share an edge never draw the same
pixel twice and never leave a gap between them. Each face gets one colour from
`max(0, n·l)` plus a little ambient light. Faces whose normal points away from
the camera are culled.

Without a depth buffer, faces are drawn in the order they appear in the mesh.
Back-face culling isn't enough on its own. In the knot (left), parts of the
tube that should be hidden show through where it crosses itself. In the scene
(right), the sphere is drawn last, so it covers parts of the knot that should
be in front of it.

<img src="docs/images/lesson2-random.png" width="320" alt="Random-coloured faces showing overdraw artefacts"> <img src="docs/images/lesson2-flat.png" width="320" alt="Flat-shaded scene with incorrect occlusion">

### Lesson 3: z-buffer

Depth is interpolated across each triangle with barycentric weights. A pixel is
written only when it is closer than the value already stored. With the depth
test on, the knot and the sphere that passes through it come out correct. The
right-hand image is the depth buffer itself: near is bright, far is dark.

<img src="docs/images/lesson3-zbuffer.png" width="320" alt="Z-buffered scene"> <img src="docs/images/lesson3-depth.png" width="320" alt="Depth buffer visualization">

### Models

All the meshes are generated in code, so there are no model files with unclear
licences in the repo. The built-in meshes are `sphere`, `torus`, `knot` (a
(2,3) trefoil knot) and `scene` (the knot with a sphere through it). You can
render any triangle or polygon Wavefront OBJ with `--model`, for example the
`african_head.obj` from the tinyrenderer repository. It is free for
educational use, which is why it isn't committed here.

## Building

### macOS / Linux (headless CLI)

You need a C11 compiler and `make`.

```sh
make            # build/srender
make test       # unit tests
make sanitize   # unit tests + renders under AddressSanitizer and UBSan
make renders    # every lesson into build/renders/
```

```sh
./build/srender -l 1 -b knot -o wire.png
./build/srender -l 3 -b scene -o scene.png --depth depth.png
./build/srender -l 3 -m path/to/model.obj -W 1024 -H 1024 --yaw 30 --pitch 10 -o model.tga
./build/srender --help
```

| Option | Meaning |
|---|---|
| `-l, --lesson N` | `1` wireframe, `2` flat shading without depth test, `3` z-buffer (default) |
| `-m, --model FILE` | Wavefront OBJ to render (`v` / `f`; `i`, `i/t`, `i//n`, `i/t/n`, negative indices, polygons) |
| `-b, --builtin NAME` | `sphere`, `torus`, `knot` (default), `scene` |
| `-o, --output FILE` | `.png` or `.tga` (default `out.png`) |
| `-W`, `-H` | image size in pixels (default 800×800) |
| `--yaw`, `--pitch` | view rotation in degrees (default 15, 60) |
| `--random-colors` | colour each face randomly instead of lighting it |
| `--no-cull` | turn off back-face culling |
| `--depth FILE` | lesson 3 only: also save the depth buffer as an image |
| `--export-obj FILE` | write the normalized mesh as OBJ |

The PNG writer has no dependencies, so it stores pixel data uncompressed.
`scripts/compress_png.py` (Python standard library only) shrinks the output,
and `scripts/render_docs.sh` regenerates the images in this README.

### Windows (MSVC)

Open a *Developer Command Prompt for Visual Studio* and run:

```bat
build.bat        :: build\srender_win32.exe, build\srender.exe, build\test_core.exe
build.bat test   :: ...and run the unit tests
build\srender_win32.exe [model.obj]
```

### Windows from macOS / Linux (mingw-w64)

```sh
brew install mingw-w64        # or: apt-get install mingw-w64
make win32                    # build/srender_win32.exe, build/srender.exe, build/test_core.exe
```

### Win32 viewer controls

| Key | Action |
|---|---|
| `1` `2` `3` | switch lesson (wireframe / flat / z-buffer) |
| `M` | cycle built-in mesh |
| `R` | toggle random face colours |
| `C` | toggle back-face culling |
| arrow keys | rotate (stops auto-rotation) |
| `Space` | toggle auto-rotation |
| `Esc` | quit |

## Architecture

```
src/
  core/                 platform-independent renderer (C11, libc + libm only)
    sr_math.h           vec3f / mat3f helpers
    image.{h,c}         framebuffer (0x00RRGGBB, row 0 = bottom), TGA + PNG writers
    draw.{h,c}          Bresenham lines, triangle rasterizer (top-left rule), z-buffer
    mesh.{h,c}          OBJ parser/writer, normalization, procedural meshes
    render.{h,c}        lesson passes: wireframe, flat shading, z-buffered shading
  cli/main.c            headless front-end (srender)
  win32/win32_main.c    Win32 front-end: window, input, StretchDIBits blit
tests/test_core.c       unit tests (no framework)
lessons/                original 2018 Win32 hello-world and window steps
scripts/                docs image generation and PNG recompression
Makefile                macOS / Linux / mingw build
build.bat               MSVC build
```

Some design choices:

- **The framebuffer layout matches a Win32 DIB.** Each pixel is a `uint32_t`
  holding `0x00RRGGBB`. On a little-endian machine those bytes are B, G, R, X
  in memory, which is what a 32-bit bottom-up DIB expects. The Win32 front-end
  hands `Image.pixels` straight to `StretchDIBits` without converting it.
- **Projection is orthographic,** as in the first three tinyrenderer lessons.
  The mesh is normalized to `[-1, 1]³`, rotated by yaw and pitch, and scaled
  by its bounding radius so it stays on screen at any angle. Larger `z` is
  closer to the viewer.
- **The rasterizer is watertight.** Each edge function is evaluated with its
  two vertices in a fixed order, so a shared edge gives exactly opposite values
  in the two triangles. Together with the top-left rule, adjacent triangles
  cover each pixel exactly once. The tests check this with non-integer
  vertices.
- **Each front-end owns its platform code.** The core never allocates a window
  or reads input. Another front-end (SDL, a web canvas) only needs a
  `uint32_t` buffer to display.

## Tests

`make test` runs about 165,000 checks:

- **Lines:** endpoints always drawn; `(a, b)` and `(b, a)` give identical pixels; exactly `max(|dx|, |dy|) + 1` pixels; 8-connected; never more than half a pixel from the ideal line; clipping.
- **Triangles:** exact coverage of a known triangle, including the top-left rule on the hypotenuse; same result for either winding; degenerate triangles draw nothing; two triangles tile a rectangle exactly once; random fans with no overlaps and no gaps; off-screen and huge triangles are clipped.
- **Z-buffer:** the nearer triangle wins in either draw order; interpolated depth; intersecting triangles split per pixel; ties keep the first triangle drawn.
- **OBJ:** every face-index format, negative indices, quad triangulation, CRLF, comments and ignored records; errors report line numbers; random-input fuzzing; write and re-read round trip.
- **Meshes and passes:** procedural meshes have outward-facing normals and fit `[-1, 1]³`; about half of a closed mesh is culled; lesson 3 changes the picture of the interpenetrating scene; PNG and TGA headers are correct.

CI ([`.github/workflows/ci.yml`](.github/workflows/ci.yml)) runs on:

- **Ubuntu (gcc and clang) and macOS:** build, tests, ASan and UBSan, headless renders.
- **Ubuntu with mingw-w64:** cross-compiles the Win32 viewer.
- **Windows with MSVC:** `build.bat test`, a headless render, and a build of the original lesson steps.

## References

- Dmitry V. Sokolov, *tinyrenderer: How OpenGL works, software rendering in 500 lines of code*. [Wiki](https://github.com/ssloy/tinyrenderer/wiki) and [repository](https://github.com/ssloy/tinyrenderer).
- J. E. Bresenham, "Algorithm for computer control of a digital plotter", *IBM Systems Journal* 4(1), 1965.
- Juan Pineda, "A Parallel Algorithm for Polygon Rasterization", *SIGGRAPH* 1988 (edge functions).
- Microsoft Direct3D 11 rasterization rules (top-left fill convention).
- Casey Muratori, *Handmade Hero*: the Win32 platform-layer style used in `lessons/`.
- [PNG specification](https://www.w3.org/TR/png/) and [RFC 1950](https://www.rfc-editor.org/rfc/rfc1950) / [RFC 1951](https://www.rfc-editor.org/rfc/rfc1951) (zlib/deflate stored blocks).

## License

[MIT](LICENSE)
