/*
 * Program:     Software Renderer
 * File:        render.c
 * Description: Wireframe, flat-shaded and z-buffered render passes.
 */
#include "render.h"

#include <float.h>
#include <stdlib.h>

void render_default_options(RenderOptions *o)
{
    o->lesson = SR_LESSON_ZBUFFER;
    o->yaw = 15.0f * SR_PI / 180.0f;
    o->pitch = 60.0f * SR_PI / 180.0f;
    o->random_colors = 0;
    o->backface_culling = 1;
    o->background = SR_RGB(18, 18, 24);
    o->wire_color = SR_RGB(235, 235, 235);
    o->base_color = SR_RGB(230, 170, 90);
    o->light_dir = v3(-0.4f, 0.6f, 1.0f);
}

static uint32_t hash_color(int i)
{
    uint32_t h = (uint32_t)i * 2654435761u;
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    /* keep colours reasonably bright */
    return SR_RGB(64 + (h & 0xBF), 64 + ((h >> 8) & 0xBF), 64 + ((h >> 16) & 0xBF));
}

static uint32_t shade(uint32_t base, float intensity)
{
    const float ambient = 0.12f;
    float k = ambient + (1.0f - ambient) * intensity;
    if (k > 1.0f)
        k = 1.0f;
    return SR_RGB((uint32_t)((float)SR_R(base) * k), (uint32_t)((float)SR_G(base) * k), (uint32_t)((float)SR_B(base) * k));
}

int render_mesh(Image *img, ZBuffer *zb, const Mesh *mesh, const RenderOptions *o, RenderStats *stats)
{
    RenderStats st = {0, 0, 0};
    if (!img || !img->pixels || !mesh || !o)
        return -1;
    int use_z = o->lesson == SR_LESSON_ZBUFFER;
    if (use_z && (!zb || !zb->depth || zb->width != img->width || zb->height != img->height))
        return -1;
    if (o->lesson < SR_LESSON_WIREFRAME || o->lesson > SR_LESSON_ZBUFFER)
        return -1;

    image_clear(img, o->background);
    if (use_z)
        zbuffer_clear(zb);

    /* Scale by the mesh's bounding radius so rotation never pushes it off-screen. */
    float radius = 0.0f;
    for (int i = 0; i < mesh->nverts; ++i)
    {
        float r = v3_length(mesh->verts[i]);
        if (r > radius)
            radius = r;
    }
    if (radius <= 0.0f)
        radius = 1.0f;
    float half = 0.5f * (float)(img->width < img->height ? img->width : img->height);
    float scale = 0.95f * half / radius;
    float cx = 0.5f * (float)img->width, cy = 0.5f * (float)img->height;
    mat3f rot = m3_yaw_pitch(o->yaw, o->pitch);
    vec3f light = v3_normalize(o->light_dir);

    for (int f = 0; f < mesh->nfaces; ++f)
    {
        vec3f world[3], screen[3];
        for (int k = 0; k < 3; ++k)
        {
            world[k] = m3_apply(rot, mesh->verts[mesh->faces[f][k]]);
            screen[k] = v3(cx + world[k].x * scale, cy + world[k].y * scale, world[k].z);
        }

        if (o->lesson == SR_LESSON_WIREFRAME)
        {
            for (int k = 0; k < 3; ++k)
            {
                vec3f a = screen[k], b = screen[(k + 1) % 3];
                draw_line(img, (int)floorf(a.x), (int)floorf(a.y), (int)floorf(b.x), (int)floorf(b.y), o->wire_color);
            }
            st.faces_drawn++;
            continue;
        }

        /* Faces are wound counter-clockwise seen from outside, so the geometric
         * normal points outwards; with an orthographic camera on +z the face is
         * front-facing exactly when n.z > 0. */
        vec3f n = v3_cross(v3_sub(world[1], world[0]), v3_sub(world[2], world[0]));
        if (o->backface_culling && n.z <= 0.0f)
        {
            st.faces_culled++;
            continue;
        }
        uint32_t color;
        if (o->random_colors)
        {
            color = hash_color(f);
        }
        else
        {
            float intensity = v3_dot(v3_normalize(n), light);
            color = shade(o->base_color, intensity > 0.0f ? intensity : 0.0f);
        }
        st.pixels_written += draw_triangle(img, use_z ? zb : NULL, screen[0], screen[1], screen[2], color);
        st.faces_drawn++;
    }

    if (stats)
        *stats = st;
    return 0;
}

void render_depth_image(const ZBuffer *zb, Image *out)
{
    float lo = FLT_MAX, hi = -FLT_MAX;
    long n = (long)zb->width * zb->height;
    for (long i = 0; i < n; ++i)
    {
        float z = zb->depth[i];
        if (z == -FLT_MAX)
            continue;
        if (z < lo) lo = z;
        if (z > hi) hi = z;
    }
    float range = hi > lo ? hi - lo : 1.0f;
    for (int y = 0; y < zb->height && y < out->height; ++y)
    {
        for (int x = 0; x < zb->width && x < out->width; ++x)
        {
            float z = zb->depth[(long)y * zb->width + x];
            uint32_t g = 0;
            if (z != -FLT_MAX)
                g = (uint32_t)(40.0f + 215.0f * (z - lo) / range);
            image_set(out, x, y, SR_RGB(g, g, g));
        }
    }
}
