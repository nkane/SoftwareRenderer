/*
 * Program:     Software Renderer
 * File:        draw.c
 * Description: Bresenham lines and barycentric triangle rasterization.
 */
#include "draw.h"

#include <float.h>
#include <stdlib.h>

int zbuffer_init(ZBuffer *zb, int width, int height)
{
    zb->width = 0;
    zb->height = 0;
    zb->depth = NULL;
    if (width <= 0 || height <= 0)
        return -1;
    zb->depth = (float *)malloc((size_t)width * (size_t)height * sizeof(float));
    if (!zb->depth)
        return -1;
    zb->width = width;
    zb->height = height;
    zbuffer_clear(zb);
    return 0;
}

void zbuffer_free(ZBuffer *zb)
{
    free(zb->depth);
    zb->depth = NULL;
    zb->width = zb->height = 0;
}

void zbuffer_clear(ZBuffer *zb)
{
    size_t n = (size_t)zb->width * (size_t)zb->height;
    for (size_t i = 0; i < n; ++i)
        zb->depth[i] = -FLT_MAX;
}

static void swap_int(int *a, int *b)
{
    int t = *a;
    *a = *b;
    *b = t;
}

void draw_line(Image *img, int x0, int y0, int x1, int y1, uint32_t color)
{
    /* Walk along the major axis; transpose steep lines so |slope| <= 1. */
    int steep = abs(y1 - y0) > abs(x1 - x0);
    if (steep)
    {
        swap_int(&x0, &y0);
        swap_int(&x1, &y1);
    }
    /* Always walk left-to-right. This canonical ordering is what makes the
     * line symmetric: (a, b) and (b, a) take exactly the same path. */
    if (x0 > x1)
    {
        swap_int(&x0, &x1);
        swap_int(&y0, &y1);
    }

    int dx = x1 - x0;
    int dy = abs(y1 - y0);
    int ystep = (y1 > y0) ? 1 : -1;
    long error2 = 0; /* scaled by 2 * dx to stay in integers */
    int y = y0;

    for (int x = x0; x <= x1; ++x)
    {
        if (steep)
            image_set(img, y, x, color);
        else
            image_set(img, x, y, color);
        error2 += 2L * dy;
        if (error2 > dx)
        {
            y += ystep;
            error2 -= 2L * dx;
        }
    }
}

/*
 * Signed edge function: > 0 when p is to the left of a->b (counter-clockwise
 * with y up). Evaluated in a canonical vertex order so that the shared edge of
 * two adjacent triangles yields bit-for-bit opposite values (watertightness).
 */
static float edge_fn(vec3f a, vec3f b, float px, float py)
{
    int flip = (a.x > b.x) || (a.x == b.x && a.y > b.y);
    if (flip)
    {
        vec3f t = a;
        a = b;
        b = t;
    }
    float e = (b.x - a.x) * (py - a.y) - (b.y - a.y) * (px - a.x);
    return flip ? -e : e;
}

/* Top-left rule for a CCW triangle in y-up coordinates. */
static int is_top_left(vec3f a, vec3f b)
{
    float dx = b.x - a.x, dy = b.y - a.y;
    return (dy == 0.0f && dx < 0.0f) || dy < 0.0f;
}

static int covers(float w, int top_left) { return w > 0.0f || (w == 0.0f && top_left); }

static float minf3(float a, float b, float c)
{
    float m = a < b ? a : b;
    return m < c ? m : c;
}

static float maxf3(float a, float b, float c)
{
    float m = a > b ? a : b;
    return m > c ? m : c;
}

int draw_triangle(Image *img, ZBuffer *zb, vec3f v0, vec3f v1, vec3f v2, uint32_t color)
{
    float area = edge_fn(v0, v1, v2.x, v2.y);
    if (area == 0.0f || area != area) /* degenerate or NaN */
        return 0;
    if (area < 0.0f)
    {
        vec3f t = v1; /* make the winding CCW */
        v1 = v2;
        v2 = t;
        area = -area;
    }

    /* Bounding box of candidate pixel centres, clipped to the image. */
    float fminx = minf3(v0.x, v1.x, v2.x), fmaxx = maxf3(v0.x, v1.x, v2.x);
    float fminy = minf3(v0.y, v1.y, v2.y), fmaxy = maxf3(v0.y, v1.y, v2.y);
    if (fmaxx < 0.0f || fmaxy < 0.0f || fminx > (float)img->width || fminy > (float)img->height)
        return 0;
    int minx = fminx < 0.0f ? 0 : (int)floorf(fminx);
    int miny = fminy < 0.0f ? 0 : (int)floorf(fminy);
    int maxx = fmaxx > (float)(img->width - 1) ? img->width - 1 : (int)ceilf(fmaxx);
    int maxy = fmaxy > (float)(img->height - 1) ? img->height - 1 : (int)ceilf(fmaxy);

    int tl0 = is_top_left(v1, v2), tl1 = is_top_left(v2, v0), tl2 = is_top_left(v0, v1);
    float inv_area = 1.0f / area;
    int written = 0;

    for (int y = miny; y <= maxy; ++y)
    {
        float py = (float)y + 0.5f;
        for (int x = minx; x <= maxx; ++x)
        {
            float px = (float)x + 0.5f;
            float w0 = edge_fn(v1, v2, px, py); /* weight of v0 */
            float w1 = edge_fn(v2, v0, px, py); /* weight of v1 */
            float w2 = edge_fn(v0, v1, px, py); /* weight of v2 */
            if (!covers(w0, tl0) || !covers(w1, tl1) || !covers(w2, tl2))
                continue;
            if (zb)
            {
                float z = (w0 * v0.z + w1 * v1.z + w2 * v2.z) * inv_area;
                float *dst = &zb->depth[(long)y * zb->width + x];
                if (z <= *dst)
                    continue;
                *dst = z;
            }
            img->pixels[(long)y * img->width + x] = color;
            ++written;
        }
    }
    return written;
}
