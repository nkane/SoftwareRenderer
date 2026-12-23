/*
 * Program:     Software Renderer
 * File:        draw.h
 * Description: Rasterization primitives: Bresenham lines, triangles, z-buffer.
 */
#ifndef SR_DRAW_H
#define SR_DRAW_H

#include "image.h"
#include "sr_math.h"

/* Depth buffer: one float per pixel, larger z = closer to the viewer. */
typedef struct
{
    int width;
    int height;
    float *depth;
} ZBuffer;

int zbuffer_init(ZBuffer *zb, int width, int height);
void zbuffer_free(ZBuffer *zb);
void zbuffer_clear(ZBuffer *zb);

/*
 * Lesson 1: Bresenham line, integer-only, all octants.
 * Both endpoints are drawn. draw_line(a, b) and draw_line(b, a) produce the
 * same pixel set. Pixels outside the image are clipped.
 */
void draw_line(Image *img, int x0, int y0, int x1, int y1, uint32_t color);

/*
 * Lesson 2/3: fill a triangle given in screen space (x, y in pixels, z depth).
 *
 * A pixel is covered when its centre (x + 0.5, y + 0.5) is inside the
 * triangle; pixels whose centre lies exactly on an edge follow the top-left
 * fill rule, so two triangles sharing an edge never draw the same pixel twice
 * and never leave a gap. Winding does not matter (culling is the caller's job).
 *
 * If zb is non-NULL, depth is interpolated with barycentric coordinates and a
 * pixel is written only when it is closer (greater z) than the stored value.
 *
 * Returns the number of pixels written.
 */
int draw_triangle(Image *img, ZBuffer *zb, vec3f v0, vec3f v1, vec3f v2, uint32_t color);

#endif
