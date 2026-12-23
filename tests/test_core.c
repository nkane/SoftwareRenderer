/*
 * Program:     Software Renderer
 * File:        test_core.c
 * Description: Unit tests for the platform-independent renderer core.
 */
#include "../src/core/draw.h"
#include "../src/core/image.h"
#include "../src/core/mesh.h"
#include "../src/core/render.h"

#include <float.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_checks, g_failures;

#define CHECK(cond)                                                          \
    do                                                                       \
    {                                                                        \
        ++g_checks;                                                          \
        if (!(cond))                                                         \
        {                                                                    \
            ++g_failures;                                                    \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
        }                                                                    \
    } while (0)

#define CHECK_EQ_INT(a, b)                                                   \
    do                                                                       \
    {                                                                        \
        long va_ = (long)(a), vb_ = (long)(b);                               \
        ++g_checks;                                                          \
        if (va_ != vb_)                                                      \
        {                                                                    \
            ++g_failures;                                                    \
            fprintf(stderr, "%s:%d: %s == %s failed (%ld vs %ld)\n", __FILE__, __LINE__, #a, #b, va_, vb_); \
        }                                                                    \
    } while (0)

/* Deterministic PRNG so failures are reproducible on every platform. */
static uint32_t rng_state = 12345u;
static uint32_t rng(void)
{
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return rng_state;
}
static int rng_range(int lo, int hi) { return lo + (int)(rng() % (uint32_t)(hi - lo + 1)); }
static float rng_float(float lo, float hi) { return lo + (hi - lo) * (float)(rng() & 0xFFFFFF) / (float)0xFFFFFF; }

static int count_color(const Image *img, uint32_t c)
{
    int n = 0;
    for (int i = 0; i < img->width * img->height; ++i)
        n += img->pixels[i] == c;
    return n;
}

static int iabs(int v) { return v < 0 ? -v : v; }

/* ---- image ------------------------------------------------------------ */

static void test_image_basics(void)
{
    Image img;
    CHECK(image_init(&img, 0, 10) == -1);
    CHECK(image_init(&img, 4, 3) == 0);
    CHECK_EQ_INT(count_color(&img, 0), 12);
    image_set(&img, -1, 0, 7);
    image_set(&img, 4, 0, 7);
    image_set(&img, 0, 3, 7);
    CHECK_EQ_INT(count_color(&img, 7), 0); /* out-of-bounds writes ignored */
    image_set(&img, 3, 2, SR_RGB(1, 2, 3));
    CHECK(image_get(&img, 3, 2) == SR_RGB(1, 2, 3));
    CHECK(image_get(&img, 99, 99) == 0);
    image_clear(&img, 5);
    CHECK_EQ_INT(count_color(&img, 5), 12);
    image_free(&img);
}

static void test_image_writers(void)
{
    Image img;
    CHECK(image_init(&img, 3, 2) == 0);
    image_set(&img, 0, 0, SR_RGB(255, 0, 0)); /* bottom-left */
    const char *png = "build/test_out.png", *tga = "build/test_out.tga";
    CHECK(image_write(&img, png) == 0);
    CHECK(image_write(&img, tga) == 0);
    CHECK(image_write(&img, "build/test_out.bmp") == -1);

    unsigned char buf[64];
    FILE *f = fopen(png, "rb");
    CHECK(f != NULL);
    if (f)
    {
        size_t n = fread(buf, 1, sizeof(buf), f);
        fclose(f);
        CHECK(n >= 33);
        CHECK(memcmp(buf, "\x89PNG\r\n\x1a\n", 8) == 0);
        CHECK(memcmp(buf + 12, "IHDR", 4) == 0);
        CHECK_EQ_INT(buf[19], 3); /* width (big-endian low byte) */
        CHECK_EQ_INT(buf[23], 2); /* height */
    }
    f = fopen(tga, "rb");
    CHECK(f != NULL);
    if (f)
    {
        size_t n = fread(buf, 1, sizeof(buf), f);
        fclose(f);
        CHECK_EQ_INT(n, 18 + 3 * 2 * 3);
        CHECK_EQ_INT(buf[2], 2);
        CHECK_EQ_INT(buf[12], 3);
        CHECK_EQ_INT(buf[14], 2);
        /* first pixel stored is bottom-left, BGR order */
        CHECK(buf[18] == 0 && buf[19] == 0 && buf[20] == 255);
    }
    image_free(&img);
}

/* ---- lines ------------------------------------------------------------ */

static void test_line_simple(void)
{
    Image img;
    image_init(&img, 16, 16);
    const uint32_t W = 0xFFFFFF;

    draw_line(&img, 5, 5, 5, 5, W);
    CHECK_EQ_INT(count_color(&img, W), 1);
    CHECK(image_get(&img, 5, 5) == W);

    image_clear(&img, 0);
    draw_line(&img, 2, 3, 12, 3, W); /* horizontal */
    CHECK_EQ_INT(count_color(&img, W), 11);
    for (int x = 2; x <= 12; ++x)
        CHECK(image_get(&img, x, 3) == W);

    image_clear(&img, 0);
    draw_line(&img, 7, 14, 7, 1, W); /* vertical, drawn downwards */
    CHECK_EQ_INT(count_color(&img, W), 14);

    image_clear(&img, 0);
    draw_line(&img, 0, 0, 15, 15, W); /* 45 degrees */
    CHECK_EQ_INT(count_color(&img, W), 16);
    for (int i = 0; i < 16; ++i)
        CHECK(image_get(&img, i, i) == W);

    image_clear(&img, 0);
    draw_line(&img, 0, 15, 15, 0, W); /* anti-diagonal */
    for (int i = 0; i < 16; ++i)
        CHECK(image_get(&img, i, 15 - i) == W);
    image_free(&img);
}

static void test_line_properties(void)
{
    Image a, b;
    image_init(&a, 64, 64);
    image_init(&b, 64, 64);
    const uint32_t W = 0xFFFFFF;

    for (int iter = 0; iter < 2000; ++iter)
    {
        int x0 = rng_range(0, 63), y0 = rng_range(0, 63), x1 = rng_range(0, 63), y1 = rng_range(0, 63);
        image_clear(&a, 0);
        image_clear(&b, 0);
        draw_line(&a, x0, y0, x1, y1, W);
        draw_line(&b, x1, y1, x0, y0, W);

        /* endpoints are always drawn */
        CHECK(image_get(&a, x0, y0) == W);
        CHECK(image_get(&a, x1, y1) == W);
        /* symmetric: same pixels regardless of direction */
        CHECK(memcmp(a.pixels, b.pixels, sizeof(uint32_t) * 64 * 64) == 0);
        /* exactly one pixel per step along the major axis */
        int dx = iabs(x1 - x0), dy = iabs(y1 - y0);
        CHECK_EQ_INT(count_color(&a, W), (dx > dy ? dx : dy) + 1);

        /* 8-connected and never further than half a pixel from the ideal line */
        int major_x = dx >= dy;
        int len = major_x ? dx : dy;
        for (int t = 0; t <= len; ++t)
        {
            int found = 0;
            for (int s = 0; s < 64 && !found; ++s)
            {
                int px = major_x ? (x0 < x1 ? x0 + t : x0 - t) : s;
                int py = major_x ? s : (y0 < y1 ? y0 + t : y0 - t);
                if (image_get(&a, px, py) == W)
                {
                    found = 1;
                    if (len > 0)
                    {
                        float ideal = major_x ? (float)y0 + (float)(y1 - y0) * (float)t / (float)len
                                              : (float)x0 + (float)(x1 - x0) * (float)t / (float)len;
                        float got = (float)(major_x ? py : px);
                        CHECK(got - ideal <= 0.5001f && ideal - got <= 0.5001f);
                    }
                }
            }
            CHECK(found);
        }
    }
    image_free(&a);
    image_free(&b);
}

static void test_line_clipping(void)
{
    Image img;
    image_init(&img, 32, 32);
    const uint32_t W = 0xFFFFFF;
    draw_line(&img, -50, -50, 100, 100, W);
    CHECK_EQ_INT(count_color(&img, W), 32);
    for (int i = 0; i < 32; ++i)
        CHECK(image_get(&img, i, i) == W);
    image_clear(&img, 0);
    draw_line(&img, -10, 40, 50, 40, W); /* entirely outside */
    CHECK_EQ_INT(count_color(&img, W), 0);
    image_free(&img);
}

/* ---- triangles -------------------------------------------------------- */

static void test_triangle_exact_coverage(void)
{
    Image img;
    image_init(&img, 8, 8);
    const uint32_t W = 0xFFFFFF;
    /* Right triangle with legs of 4: centres strictly inside satisfy x + y <= 2
     * (6 pixels). Centres on the hypotenuse (x + y == 3) lie on a right edge
     * and are excluded by the top-left rule. */
    int n = draw_triangle(&img, NULL, v3(0, 0, 0), v3(4, 0, 0), v3(0, 4, 0), W);
    CHECK_EQ_INT(n, 6);
    CHECK_EQ_INT(count_color(&img, W), 6);
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x)
            CHECK((image_get(&img, x, y) == W) == (x + y <= 2));

    /* winding does not matter */
    image_clear(&img, 0);
    CHECK_EQ_INT(draw_triangle(&img, NULL, v3(0, 0, 0), v3(0, 4, 0), v3(4, 0, 0), W), 6);

    /* degenerate triangles draw nothing */
    image_clear(&img, 0);
    CHECK_EQ_INT(draw_triangle(&img, NULL, v3(1, 1, 0), v3(3, 3, 0), v3(5, 5, 0), W), 0);
    CHECK_EQ_INT(draw_triangle(&img, NULL, v3(2, 2, 0), v3(2, 2, 0), v3(2, 2, 0), W), 0);
    CHECK_EQ_INT(count_color(&img, W), 0);
    image_free(&img);
}

static void test_triangle_quad_tiles_exactly(void)
{
    /* Two triangles forming the whole image cover every pixel exactly once. */
    Image img;
    image_init(&img, 37, 23);
    int n = draw_triangle(&img, NULL, v3(0, 0, 0), v3(37, 0, 0), v3(37, 23, 0), 1);
    n += draw_triangle(&img, NULL, v3(0, 0, 0), v3(37, 23, 0), v3(0, 23, 0), 2);
    CHECK_EQ_INT(n, 37 * 23);
    CHECK_EQ_INT(count_color(&img, 0), 0);
    image_free(&img);
}

static void test_triangle_shared_edges_watertight(void)
{
    /* A fan of random-ish triangles around a centre: no pixel drawn twice, no
     * pixel inside the (convex) polygon missed, using non-integer vertices. */
    Image img;
    image_init(&img, 128, 128);
    for (int iter = 0; iter < 50; ++iter)
    {
        image_clear(&img, 0);
        vec3f c = v3(rng_float(50, 78), rng_float(50, 78), 0);
        enum { N = 9 };
        vec3f ring[N];
        for (int i = 0; i < N; ++i)
        {
            float ang = 2.0f * SR_PI * ((float)i + rng_float(0.0f, 0.6f)) / (float)N;
            float r = rng_float(30.0f, 45.0f);
            ring[i] = v3(64.0f + r * cosf(ang), 64.0f + r * sinf(ang), 0);
        }
        long total = 0;
        for (int i = 0; i < N; ++i)
            total += draw_triangle(&img, NULL, c, ring[i], ring[(i + 1) % N], (uint32_t)(i + 1));
        long distinct = 128 * 128 - count_color(&img, 0);
        CHECK_EQ_INT(total, distinct); /* no overlaps */

        /* no gaps: every pixel centre strictly inside the star polygon is lit */
        int gaps = 0;
        for (int y = 0; y < 128; ++y)
            for (int x = 0; x < 128; ++x)
            {
                float px = (float)x + 0.5f, py = (float)y + 0.5f;
                for (int i = 0; i < N; ++i)
                {
                    vec3f a = c, b = ring[i], d = ring[(i + 1) % N];
                    float e0 = (b.x - a.x) * (py - a.y) - (b.y - a.y) * (px - a.x);
                    float e1 = (d.x - b.x) * (py - b.y) - (d.y - b.y) * (px - b.x);
                    float e2 = (a.x - d.x) * (py - d.y) - (a.y - d.y) * (px - d.x);
                    float eps = 1e-3f;
                    int inside = (e0 > eps && e1 > eps && e2 > eps) || (e0 < -eps && e1 < -eps && e2 < -eps);
                    if (inside && image_get(&img, x, y) == 0)
                        ++gaps;
                }
            }
        CHECK_EQ_INT(gaps, 0);
    }
    image_free(&img);
}

static void test_triangle_clipping(void)
{
    Image img;
    image_init(&img, 16, 16);
    /* Huge triangle covering the whole screen: no out-of-bounds writes (ASan
     * would catch them) and every pixel is lit. */
    int n = draw_triangle(&img, NULL, v3(-1000, -1000, 0), v3(3000, -1000, 0), v3(-1000, 3000, 0), 9);
    CHECK_EQ_INT(n, 256);
    image_clear(&img, 0);
    CHECK_EQ_INT(draw_triangle(&img, NULL, v3(-30, -30, 0), v3(-20, -30, 0), v3(-20, -20, 0), 9), 0);
    CHECK_EQ_INT(draw_triangle(&img, NULL, v3(100, 100, 0), v3(120, 100, 0), v3(120, 120, 0), 9), 0);
    image_free(&img);
}

/* ---- z-buffer --------------------------------------------------------- */

static void test_zbuffer_ordering(void)
{
    Image img;
    ZBuffer zb;
    image_init(&img, 32, 32);
    zbuffer_init(&zb, 32, 32);
    const uint32_t NEAR = 0x0000FF, FAR = 0xFF0000;

    for (int order = 0; order < 2; ++order)
    {
        image_clear(&img, 0);
        zbuffer_clear(&zb);
        vec3f a0 = v3(0, 0, -1), a1 = v3(32, 0, -1), a2 = v3(16, 32, -1);   /* far, z = -1 */
        vec3f b0 = v3(0, 32, 0.5f), b1 = v3(16, 0, 0.5f), b2 = v3(32, 32, 0.5f); /* near, z = 0.5 */
        if (order == 0)
        {
            draw_triangle(&img, &zb, a0, a1, a2, FAR);
            draw_triangle(&img, &zb, b0, b1, b2, NEAR);
        }
        else
        {
            draw_triangle(&img, &zb, b0, b1, b2, NEAR);
            draw_triangle(&img, &zb, a0, a1, a2, FAR);
        }
        CHECK(image_get(&img, 16, 16) == NEAR); /* overlap: near wins in both orders */
        CHECK(image_get(&img, 2, 1) == FAR);    /* only the far triangle covers this */
        CHECK(image_get(&img, 16, 30) == NEAR);
        float z = zb.depth[16 * 32 + 16];
        CHECK(z > 0.49f && z < 0.51f);
    }

    /* Intersecting triangles: depth interpolation decides per pixel. */
    image_clear(&img, 0);
    zbuffer_clear(&zb);
    draw_triangle(&img, &zb, v3(0, 0, -1), v3(32, 0, 1), v3(0, 32, -1), FAR);   /* z rises with x */
    draw_triangle(&img, &zb, v3(32, 0, -1), v3(32, 32, -1), v3(0, 0, 1), NEAR); /* z falls with x */
    CHECK(image_get(&img, 24, 4) == FAR);
    CHECK(image_get(&img, 6, 4) == NEAR);

    /* Equal depth: the first triangle drawn keeps the pixel (strict test). */
    image_clear(&img, 0);
    zbuffer_clear(&zb);
    draw_triangle(&img, &zb, v3(0, 0, 0), v3(32, 0, 0), v3(0, 32, 0), FAR);
    draw_triangle(&img, &zb, v3(0, 0, 0), v3(32, 0, 0), v3(0, 32, 0), NEAR);
    CHECK(image_get(&img, 4, 4) == FAR);

    zbuffer_free(&zb);
    image_free(&img);
}

/* ---- OBJ -------------------------------------------------------------- */

static void test_obj_parse(void)
{
    Mesh m;
    char err[128];
    const char *src = "# a quad and a triangle\n"
                      "o thing\n"
                      "v 0 0 0\n"
                      "v 1 0 0\r\n"
                      "v 1 1 0\n"
                      "v 0 1 0   # trailing comment\n"
                      "vt 0 0\n"
                      "vn 0 0 1\n"
                      "s off\n"
                      "f 1/1/1 2/1/1 3/1/1 4/1/1\n"
                      "f -4//1 -3//1 -1//1\n"
                      "f 2/1 3/1 4/1\n";
    CHECK(mesh_parse_obj(&m, src, err, (int)sizeof(err)) == 0);
    CHECK_EQ_INT(m.nverts, 4);
    CHECK_EQ_INT(m.nfaces, 4); /* quad -> 2 triangles, + 2 triangles */
    if (m.nfaces == 4)
    {
        CHECK(m.faces[0][0] == 0 && m.faces[0][1] == 1 && m.faces[0][2] == 2);
        CHECK(m.faces[1][0] == 0 && m.faces[1][1] == 2 && m.faces[1][2] == 3);
        CHECK(m.faces[2][0] == 0 && m.faces[2][1] == 1 && m.faces[2][2] == 3);
        CHECK(m.faces[3][0] == 1 && m.faces[3][1] == 2 && m.faces[3][2] == 3);
        CHECK(m.verts[2].x == 1.0f && m.verts[2].y == 1.0f && m.verts[2].z == 0.0f);
    }
    mesh_free(&m);
}

static void test_obj_errors(void)
{
    Mesh m;
    char err[128];
    CHECK(mesh_parse_obj(&m, "v 0 0 0\nv 1 0 0\nf 1 2 3\n", err, (int)sizeof(err)) == -1);
    CHECK(strstr(err, "line 3") != NULL);
    CHECK(m.verts == NULL && m.faces == NULL);
    CHECK(mesh_parse_obj(&m, "v 0 0\nv 1 0 0\n", err, (int)sizeof(err)) == -1);
    CHECK(strstr(err, "line 1") != NULL);
    CHECK(mesh_parse_obj(&m, "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2\n", err, (int)sizeof(err)) == -1);
    CHECK(mesh_parse_obj(&m, "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 x\n", err, (int)sizeof(err)) == -1);
    CHECK(mesh_parse_obj(&m, "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 0 1 2\n", err, (int)sizeof(err)) == -1);
    CHECK(mesh_parse_obj(&m, "v 0 0 0\n", err, (int)sizeof(err)) == -1);
    CHECK(strstr(err, "no faces") != NULL);
    CHECK(mesh_parse_obj(&m, "", NULL, 0) == -1);
    CHECK(mesh_load_obj(&m, "build/does-not-exist.obj", err, (int)sizeof(err)) == -1);
}

static void test_obj_fuzz(void)
{
    /* Random OBJ-ish text must never crash or read out of bounds (run under ASan). */
    static const char alphabet[] = "vf vf 0123456789 -/.\n\n#e+\t\r";
    char buf[512];
    int parsed = 0;
    for (int iter = 0; iter < 20000; ++iter)
    {
        int len = rng_range(0, (int)sizeof(buf) - 1);
        for (int i = 0; i < len; ++i)
            buf[i] = alphabet[rng() % (sizeof(alphabet) - 1)];
        buf[len] = '\0';
        Mesh m;
        if (mesh_parse_obj(&m, buf, NULL, 0) == 0)
        {
            ++parsed;
            for (int f = 0; f < m.nfaces; ++f)
                for (int k = 0; k < 3; ++k)
                    CHECK(m.faces[f][k] >= 0 && m.faces[f][k] < m.nverts);
            mesh_free(&m);
        }
    }
    CHECK(parsed >= 0);
}

/* ---- meshes ----------------------------------------------------------- */

static int faces_point_away_from_origin(const Mesh *m)
{
    for (int i = 0; i < m->nfaces; ++i)
    {
        vec3f a = m->verts[m->faces[i][0]], b = m->verts[m->faces[i][1]], c = m->verts[m->faces[i][2]];
        vec3f n = v3_cross(v3_sub(b, a), v3_sub(c, a));
        vec3f centroid = v3_scale(v3_add(v3_add(a, b), c), 1.0f / 3.0f);
        if (v3_dot(n, centroid) <= 0.0f)
            return 0;
    }
    return 1;
}

static void test_meshes(void)
{
    Mesh m;
    CHECK(mesh_make_uv_sphere(&m, 1.0f, 8, 12) == 0);
    CHECK_EQ_INT(m.nverts, 9 * 12);
    CHECK_EQ_INT(m.nfaces, 2 * 12 * 8 - 2 * 12); /* pole triangles collapse */
    CHECK(faces_point_away_from_origin(&m));
    mesh_free(&m);

    CHECK(mesh_make_torus(&m, 1.0f, 0.3f, 12, 8) == 0);
    CHECK_EQ_INT(m.nfaces, 2 * 12 * 8);
    /* outward = away from the nearest point of the core circle */
    int ok = 1;
    for (int i = 0; i < m.nfaces; ++i)
    {
        vec3f a = m.verts[m.faces[i][0]], b = m.verts[m.faces[i][1]], c = m.verts[m.faces[i][2]];
        vec3f n = v3_cross(v3_sub(b, a), v3_sub(c, a));
        vec3f cen = v3_scale(v3_add(v3_add(a, b), c), 1.0f / 3.0f);
        vec3f core = v3_scale(v3_normalize(v3(cen.x, 0, cen.z)), 1.0f);
        if (v3_dot(n, v3_sub(cen, core)) <= 0.0f)
            ok = 0;
    }
    CHECK(ok);
    mesh_free(&m);

    const char *names[] = {"sphere", "torus", "knot", "scene"};
    for (int i = 0; i < 4; ++i)
    {
        CHECK(mesh_make_builtin(&m, names[i]) == 0);
        CHECK(m.nfaces > 0);
        for (int f = 0; f < m.nfaces; ++f)
            for (int k = 0; k < 3; ++k)
                CHECK(m.faces[f][k] >= 0 && m.faces[f][k] < m.nverts);
        mesh_normalize(&m);
        float lo = FLT_MAX, hi = -FLT_MAX;
        for (int v = 0; v < m.nverts; ++v)
        {
            float c[3] = {m.verts[v].x, m.verts[v].y, m.verts[v].z};
            for (int k = 0; k < 3; ++k)
            {
                if (c[k] < lo) lo = c[k];
                if (c[k] > hi) hi = c[k];
            }
        }
        CHECK(lo >= -1.0001f && hi <= 1.0001f);
        CHECK(lo < -0.999f || hi > 0.999f);
        mesh_free(&m);
    }
    CHECK(mesh_make_builtin(&m, "teapot") == -1);
}

static void test_obj_roundtrip(void)
{
    Mesh a, b;
    char err[128];
    CHECK(mesh_make_builtin(&a, "torus") == 0);
    CHECK(mesh_write_obj(&a, "build/test_torus.obj") == 0);
    CHECK(mesh_load_obj(&b, "build/test_torus.obj", err, (int)sizeof(err)) == 0);
    CHECK_EQ_INT(a.nverts, b.nverts);
    CHECK_EQ_INT(a.nfaces, b.nfaces);
    if (a.nfaces == b.nfaces)
        CHECK(memcmp(a.faces, b.faces, sizeof(int[3]) * (size_t)a.nfaces) == 0);
    mesh_free(&a);
    mesh_free(&b);
}

/* ---- render passes ---------------------------------------------------- */

static void test_render_passes(void)
{
    Image img;
    ZBuffer zb;
    Mesh m;
    RenderOptions o;
    RenderStats st;
    image_init(&img, 128, 128);
    zbuffer_init(&zb, 128, 128);
    mesh_make_builtin(&m, "sphere");
    render_default_options(&o);

    o.lesson = SR_LESSON_WIREFRAME;
    CHECK(render_mesh(&img, NULL, &m, &o, &st) == 0);
    CHECK_EQ_INT(st.faces_drawn, m.nfaces);
    CHECK(count_color(&img, o.wire_color) > 500);
    CHECK(image_get(&img, 0, 0) == o.background);

    o.lesson = SR_LESSON_FLAT;
    CHECK(render_mesh(&img, NULL, &m, &o, &st) == 0);
    /* a closed convex mesh: about half its faces face away */
    CHECK(st.faces_culled > m.nfaces / 3 && st.faces_culled < 2 * m.nfaces / 3);
    CHECK(image_get(&img, 64, 64) != o.background);
    long lit = 128 * 128 - count_color(&img, o.background);
    /* sphere of radius 0.95 * 64 px covers ~ pi r^2 pixels */
    CHECK(lit > 10000 && lit < 12500);

    o.lesson = SR_LESSON_ZBUFFER;
    CHECK(render_mesh(&img, NULL, &m, &o, &st) == -1); /* needs a z-buffer */
    CHECK(render_mesh(&img, &zb, &m, &o, &st) == 0);
    CHECK(zb.depth[64 * 128 + 64] > 0.9f); /* front of the unit sphere */

    o.lesson = 7;
    CHECK(render_mesh(&img, &zb, &m, &o, &st) == -1);
    mesh_free(&m);

    /* Interpenetrating scene: the z-buffer changes the picture. */
    Image img2;
    image_init(&img2, 128, 128);
    mesh_make_builtin(&m, "scene");
    mesh_normalize(&m);
    o.lesson = SR_LESSON_FLAT;
    render_mesh(&img, NULL, &m, &o, NULL);
    o.lesson = SR_LESSON_ZBUFFER;
    render_mesh(&img2, &zb, &m, &o, NULL);
    int diff = 0;
    for (int i = 0; i < 128 * 128; ++i)
        diff += img.pixels[i] != img2.pixels[i];
    CHECK(diff > 500);

    Image depth;
    image_init(&depth, 128, 128);
    render_depth_image(&zb, &depth);
    CHECK(image_get(&depth, 0, 0) == 0);
    CHECK(SR_R(image_get(&depth, 64, 64)) >= 40);
    image_free(&depth);
    image_free(&img2);

    mesh_free(&m);
    zbuffer_free(&zb);
    image_free(&img);
}

int main(void)
{
    test_image_basics();
    test_image_writers();
    test_line_simple();
    test_line_properties();
    test_line_clipping();
    test_triangle_exact_coverage();
    test_triangle_quad_tiles_exactly();
    test_triangle_shared_edges_watertight();
    test_triangle_clipping();
    test_zbuffer_ordering();
    test_obj_parse();
    test_obj_errors();
    test_obj_fuzz();
    test_meshes();
    test_obj_roundtrip();
    test_render_passes();

    if (g_failures)
    {
        fprintf(stderr, "FAILED: %d of %d checks\n", g_failures, g_checks);
        return 1;
    }
    printf("OK: %d checks passed\n", g_checks);
    return 0;
}
