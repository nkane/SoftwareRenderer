/*
 * Program:     Software Renderer
 * File:        main.c
 * Description: Headless front-end: render a mesh to a PNG or TGA file.
 */
#include "../core/draw.h"
#include "../core/image.h"
#include "../core/mesh.h"
#include "../core/render.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void usage(FILE *f)
{
    fprintf(f,
            "usage: srender [options]\n"
            "\n"
            "  -l, --lesson N        1 = wireframe, 2 = flat shading, 3 = z-buffer (default 3)\n"
            "  -m, --model FILE      Wavefront OBJ file to render\n"
            "  -b, --builtin NAME    built-in mesh: sphere, torus, knot, scene (default knot)\n"
            "  -o, --output FILE     output image, .png or .tga (default out.png)\n"
            "  -W, --width N         image width  (default 800)\n"
            "  -H, --height N        image height (default 800)\n"
            "      --yaw DEG         rotation about the vertical axis (default 15)\n"
            "      --pitch DEG       rotation about the horizontal axis (default 60)\n"
            "      --random-colors   colour faces randomly instead of lighting them\n"
            "      --no-cull         disable back-face culling\n"
            "      --depth FILE      lesson 3: also write the depth buffer as an image\n"
            "      --export-obj FILE write the (normalized) mesh as OBJ and continue\n"
            "  -h, --help            show this help\n");
}

static int parse_int(const char *s, int *out)
{
    char *end;
    long v = strtol(s, &end, 10);
    if (end == s || *end || v < -1000000 || v > 1000000)
        return -1;
    *out = (int)v;
    return 0;
}

static int parse_float(const char *s, float *out)
{
    char *end;
    double v = strtod(s, &end);
    if (end == s || *end)
        return -1;
    *out = (float)v;
    return 0;
}

int main(int argc, char **argv)
{
    RenderOptions opt;
    render_default_options(&opt);
    const char *model = NULL, *builtin = "knot", *output = "out.png", *depth_out = NULL, *export_obj = NULL;
    int width = 800, height = 800;
    float yaw_deg = opt.yaw * 180.0f / SR_PI, pitch_deg = opt.pitch * 180.0f / SR_PI;

    for (int i = 1; i < argc; ++i)
    {
        const char *a = argv[i];
        const char *next = i + 1 < argc ? argv[i + 1] : NULL;
#define NEED_ARG()                                              \
    do                                                          \
    {                                                           \
        if (!next)                                              \
        {                                                       \
            fprintf(stderr, "srender: %s needs an argument\n", a); \
            return 2;                                           \
        }                                                       \
        ++i;                                                    \
    } while (0)
        if (!strcmp(a, "-h") || !strcmp(a, "--help"))
        {
            usage(stdout);
            return 0;
        }
        else if (!strcmp(a, "-l") || !strcmp(a, "--lesson"))
        {
            NEED_ARG();
            if (parse_int(next, &opt.lesson) || opt.lesson < 1 || opt.lesson > 3)
            {
                fprintf(stderr, "srender: lesson must be 1, 2 or 3\n");
                return 2;
            }
        }
        else if (!strcmp(a, "-m") || !strcmp(a, "--model"))
        {
            NEED_ARG();
            model = next;
        }
        else if (!strcmp(a, "-b") || !strcmp(a, "--builtin"))
        {
            NEED_ARG();
            builtin = next;
        }
        else if (!strcmp(a, "-o") || !strcmp(a, "--output"))
        {
            NEED_ARG();
            output = next;
        }
        else if (!strcmp(a, "-W") || !strcmp(a, "--width"))
        {
            NEED_ARG();
            if (parse_int(next, &width) || width < 1 || width > 16384)
            {
                fprintf(stderr, "srender: invalid width\n");
                return 2;
            }
        }
        else if (!strcmp(a, "-H") || !strcmp(a, "--height"))
        {
            NEED_ARG();
            if (parse_int(next, &height) || height < 1 || height > 16384)
            {
                fprintf(stderr, "srender: invalid height\n");
                return 2;
            }
        }
        else if (!strcmp(a, "--yaw"))
        {
            NEED_ARG();
            if (parse_float(next, &yaw_deg))
            {
                fprintf(stderr, "srender: invalid yaw\n");
                return 2;
            }
        }
        else if (!strcmp(a, "--pitch"))
        {
            NEED_ARG();
            if (parse_float(next, &pitch_deg))
            {
                fprintf(stderr, "srender: invalid pitch\n");
                return 2;
            }
        }
        else if (!strcmp(a, "--random-colors"))
            opt.random_colors = 1;
        else if (!strcmp(a, "--no-cull"))
            opt.backface_culling = 0;
        else if (!strcmp(a, "--depth"))
        {
            NEED_ARG();
            depth_out = next;
        }
        else if (!strcmp(a, "--export-obj"))
        {
            NEED_ARG();
            export_obj = next;
        }
        else
        {
            fprintf(stderr, "srender: unknown option %s\n\n", a);
            usage(stderr);
            return 2;
        }
#undef NEED_ARG
    }
    opt.yaw = yaw_deg * SR_PI / 180.0f;
    opt.pitch = pitch_deg * SR_PI / 180.0f;

    Mesh mesh;
    char err[256] = "";
    if (model)
    {
        if (mesh_load_obj(&mesh, model, err, (int)sizeof(err)))
        {
            fprintf(stderr, "srender: %s: %s\n", model, err);
            return 1;
        }
    }
    else if (mesh_make_builtin(&mesh, builtin))
    {
        fprintf(stderr, "srender: unknown built-in mesh '%s'\n", builtin);
        return 2;
    }
    mesh_normalize(&mesh);

    if (export_obj && mesh_write_obj(&mesh, export_obj))
    {
        fprintf(stderr, "srender: cannot write %s\n", export_obj);
        mesh_free(&mesh);
        return 1;
    }

    Image img;
    ZBuffer zb;
    if (image_init(&img, width, height) || zbuffer_init(&zb, width, height))
    {
        fprintf(stderr, "srender: out of memory\n");
        mesh_free(&mesh);
        return 1;
    }

    RenderStats st;
    int rc = 0;
    if (render_mesh(&img, &zb, &mesh, &opt, &st))
    {
        fprintf(stderr, "srender: render failed\n");
        rc = 1;
    }
    else if (image_write(&img, output))
    {
        fprintf(stderr, "srender: cannot write %s (use a .png or .tga extension)\n", output);
        rc = 1;
    }
    else
    {
        if (opt.lesson == SR_LESSON_WIREFRAME)
            printf("lesson 1: %d vertices, %d faces -> %s\n", mesh.nverts, mesh.nfaces, output);
        else
            printf("lesson %d: %d vertices, %d faces (%d drawn, %d culled, %ld pixels) -> %s\n", opt.lesson,
                   mesh.nverts, mesh.nfaces, st.faces_drawn, st.faces_culled, st.pixels_written, output);
        if (depth_out)
        {
            if (opt.lesson != SR_LESSON_ZBUFFER)
            {
                fprintf(stderr, "srender: --depth requires --lesson 3\n");
                rc = 2;
            }
            else
            {
                Image dimg;
                if (image_init(&dimg, width, height) == 0)
                {
                    render_depth_image(&zb, &dimg);
                    if (image_write(&dimg, depth_out))
                    {
                        fprintf(stderr, "srender: cannot write %s\n", depth_out);
                        rc = 1;
                    }
                    image_free(&dimg);
                }
                else
                    rc = 1;
            }
        }
    }

    zbuffer_free(&zb);
    image_free(&img);
    mesh_free(&mesh);
    return rc;
}
