/*
 * Program:     Software Renderer
 * File:        render.h
 * Description: Lesson-level render passes shared by every front-end.
 *
 * Projection is orthographic (as in the first tinyrenderer lessons): the mesh
 * is rotated by yaw/pitch, x/y are scaled to fit the image and z is kept as
 * depth, with the viewer looking down -z (larger z = closer).
 */
#ifndef SR_RENDER_H
#define SR_RENDER_H

#include "draw.h"
#include "image.h"
#include "mesh.h"

typedef enum
{
    SR_LESSON_WIREFRAME = 1, /* Bresenham lines over every triangle edge */
    SR_LESSON_FLAT = 2,      /* filled triangles, flat shading, back-face culling, no depth test */
    SR_LESSON_ZBUFFER = 3    /* lesson 2 + per-pixel depth test */
} SrLesson;

typedef struct
{
    int lesson;            /* SrLesson */
    float yaw, pitch;      /* radians */
    int random_colors;     /* lessons 2/3: colour faces randomly instead of lighting them */
    int backface_culling;  /* lessons 2/3: skip faces pointing away from the viewer */
    uint32_t background;
    uint32_t wire_color;
    uint32_t base_color;   /* surface colour for flat shading */
    vec3f light_dir;       /* direction *towards* the light, need not be normalized */
} RenderOptions;

void render_default_options(RenderOptions *o);

/* Statistics returned by render_mesh, handy for tests and the CLI. */
typedef struct
{
    int faces_drawn;
    int faces_culled;
    long pixels_written;
} RenderStats;

/*
 * Clears img (and zb) then renders mesh according to o->lesson. zb is required
 * for SR_LESSON_ZBUFFER and must have the same dimensions as img; it is
 * ignored otherwise. Returns 0 on success, -1 on invalid arguments.
 */
int render_mesh(Image *img, ZBuffer *zb, const Mesh *mesh, const RenderOptions *o, RenderStats *stats);

/* Visualize a depth buffer as greyscale (near = white, far = dark, empty = black). */
void render_depth_image(const ZBuffer *zb, Image *out);

#endif
