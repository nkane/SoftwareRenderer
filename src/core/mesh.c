/*
 * Program:     Software Renderer
 * File:        mesh.c
 * Description: OBJ parsing and procedural mesh generation.
 */
#include "mesh.h"

#include <ctype.h>
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void mesh_free(Mesh *m)
{
    free(m->verts);
    free(m->faces);
    m->verts = NULL;
    m->faces = NULL;
    m->nverts = m->nfaces = 0;
}

/* ---- growable arrays -------------------------------------------------- */

typedef struct
{
    Mesh mesh;
    int vcap;
    int fcap;
} MeshBuilder;

static int push_vert(MeshBuilder *b, vec3f v)
{
    if (b->mesh.nverts == b->vcap)
    {
        int cap = b->vcap ? b->vcap * 2 : 64;
        vec3f *p = (vec3f *)realloc(b->mesh.verts, (size_t)cap * sizeof(vec3f));
        if (!p)
            return -1;
        b->mesh.verts = p;
        b->vcap = cap;
    }
    b->mesh.verts[b->mesh.nverts++] = v;
    return 0;
}

static int push_face(MeshBuilder *b, int i0, int i1, int i2)
{
    if (b->mesh.nfaces == b->fcap)
    {
        int cap = b->fcap ? b->fcap * 2 : 64;
        int(*p)[3] = (int(*)[3])realloc(b->mesh.faces, (size_t)cap * sizeof(int[3]));
        if (!p)
            return -1;
        b->mesh.faces = p;
        b->fcap = cap;
    }
    b->mesh.faces[b->mesh.nfaces][0] = i0;
    b->mesh.faces[b->mesh.nfaces][1] = i1;
    b->mesh.faces[b->mesh.nfaces][2] = i2;
    b->mesh.nfaces++;
    return 0;
}

/* ---- OBJ -------------------------------------------------------------- */

static void set_err(char *err, int errlen, const char *fmt, ...)
{
    if (!err || errlen <= 0)
        return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(err, (size_t)errlen, fmt, ap);
    va_end(ap);
}

static const char *skip_ws(const char *p)
{
    while (*p == ' ' || *p == '\t' || *p == '\r')
        ++p;
    return p;
}

static int parse_float(const char **pp, float *out)
{
    const char *p = skip_ws(*pp);
    char *end;
    errno = 0;
    double d = strtod(p, &end);
    if (end == p || errno == ERANGE)
        return -1;
    *out = (float)d;
    *pp = end;
    return 0;
}

#define OBJ_MAX_POLY 64

int mesh_parse_obj(Mesh *m, const char *text, char *err, int errlen)
{
    MeshBuilder b;
    memset(&b, 0, sizeof(b));
    memset(m, 0, sizeof(*m));
    int line = 1;
    const char *p = text;

    while (*p)
    {
        const char *eol = p;
        while (*eol && *eol != '\n')
            ++eol;
        const char *s = skip_ws(p);

        if (s[0] == 'v' && (s[1] == ' ' || s[1] == '\t'))
        {
            vec3f v;
            s += 1;
            if (parse_float(&s, &v.x) || parse_float(&s, &v.y) || parse_float(&s, &v.z) || s > eol)
            {
                set_err(err, errlen, "line %d: malformed vertex", line);
                goto fail;
            }
            if (push_vert(&b, v))
                goto oom;
        }
        else if (s[0] == 'f' && (s[1] == ' ' || s[1] == '\t'))
        {
            int idx[OBJ_MAX_POLY];
            int n = 0;
            s += 1;
            for (;;)
            {
                s = skip_ws(s);
                if (s >= eol || *s == '#')
                    break;
                char *end;
                errno = 0;
                long v = strtol(s, &end, 10);
                if (end == s || errno == ERANGE)
                {
                    set_err(err, errlen, "line %d: malformed face index", line);
                    goto fail;
                }
                s = end;
                /* skip optional /vt/vn parts */
                if (*s == '/')
                    while (*s == '/' || isdigit((unsigned char)*s) || *s == '-')
                        ++s;
                if (s < eol && *s != ' ' && *s != '\t' && *s != '\r' && *s != '#')
                {
                    set_err(err, errlen, "line %d: malformed face index", line);
                    goto fail;
                }
                long resolved = v > 0 ? v - 1 : (long)b.mesh.nverts + v;
                if (v == 0 || resolved < 0 || resolved >= b.mesh.nverts)
                {
                    set_err(err, errlen, "line %d: face index %ld out of range (have %d vertices)", line, v,
                            b.mesh.nverts);
                    goto fail;
                }
                if (n == OBJ_MAX_POLY)
                {
                    set_err(err, errlen, "line %d: polygon has more than %d vertices", line, OBJ_MAX_POLY);
                    goto fail;
                }
                idx[n++] = (int)resolved;
            }
            if (n < 3)
            {
                set_err(err, errlen, "line %d: face needs at least 3 vertices", line);
                goto fail;
            }
            for (int i = 1; i + 1 < n; ++i)
                if (push_face(&b, idx[0], idx[i], idx[i + 1]))
                    goto oom;
        }
        /* anything else: ignored */

        p = *eol ? eol + 1 : eol;
        ++line;
    }

    if (b.mesh.nfaces == 0)
    {
        set_err(err, errlen, "no faces found");
        goto fail;
    }
    *m = b.mesh;
    return 0;

oom:
    set_err(err, errlen, "out of memory");
fail:
    mesh_free(&b.mesh);
    return -1;
}

int mesh_load_obj(Mesh *m, const char *path, char *err, int errlen)
{
    memset(m, 0, sizeof(*m));
    FILE *f = fopen(path, "rb");
    if (!f)
    {
        set_err(err, errlen, "cannot open %s", path);
        return -1;
    }
    size_t cap = 1 << 16, len = 0;
    char *buf = (char *)malloc(cap);
    if (!buf)
    {
        fclose(f);
        set_err(err, errlen, "out of memory");
        return -1;
    }
    for (;;)
    {
        if (len + 1 >= cap)
        {
            cap *= 2;
            char *nb = (char *)realloc(buf, cap);
            if (!nb)
            {
                free(buf);
                fclose(f);
                set_err(err, errlen, "out of memory");
                return -1;
            }
            buf = nb;
        }
        size_t got = fread(buf + len, 1, cap - len - 1, f);
        if (got == 0)
            break;
        len += got;
    }
    fclose(f);
    buf[len] = '\0';
    int rc = mesh_parse_obj(m, buf, err, errlen);
    free(buf);
    return rc;
}

int mesh_write_obj(const Mesh *m, const char *path)
{
    FILE *f = fopen(path, "w");
    if (!f)
        return -1;
    int ok = fprintf(f, "# %d vertices, %d faces\n", m->nverts, m->nfaces) > 0;
    for (int i = 0; ok && i < m->nverts; ++i)
        ok = fprintf(f, "v %.6f %.6f %.6f\n", m->verts[i].x, m->verts[i].y, m->verts[i].z) > 0;
    for (int i = 0; ok && i < m->nfaces; ++i)
        ok = fprintf(f, "f %d %d %d\n", m->faces[i][0] + 1, m->faces[i][1] + 1, m->faces[i][2] + 1) > 0;
    if (fclose(f) != 0)
        ok = 0;
    return ok ? 0 : -1;
}

void mesh_normalize(Mesh *m)
{
    if (m->nverts == 0)
        return;
    vec3f lo = m->verts[0], hi = m->verts[0];
    for (int i = 1; i < m->nverts; ++i)
    {
        vec3f v = m->verts[i];
        if (v.x < lo.x) lo.x = v.x;
        if (v.y < lo.y) lo.y = v.y;
        if (v.z < lo.z) lo.z = v.z;
        if (v.x > hi.x) hi.x = v.x;
        if (v.y > hi.y) hi.y = v.y;
        if (v.z > hi.z) hi.z = v.z;
    }
    vec3f c = v3_scale(v3_add(lo, hi), 0.5f);
    vec3f ext = v3_sub(hi, lo);
    float size = ext.x;
    if (ext.y > size) size = ext.y;
    if (ext.z > size) size = ext.z;
    float s = size > 0.0f ? 2.0f / size : 1.0f;
    for (int i = 0; i < m->nverts; ++i)
        m->verts[i] = v3_scale(v3_sub(m->verts[i], c), s);
}

int mesh_append(Mesh *dst, const Mesh *src, vec3f offset)
{
    int nv = dst->nverts + src->nverts, nf = dst->nfaces + src->nfaces;
    vec3f *verts = (vec3f *)realloc(dst->verts, (size_t)(nv ? nv : 1) * sizeof(vec3f));
    if (!verts)
        return -1;
    dst->verts = verts;
    int(*faces)[3] = (int(*)[3])realloc(dst->faces, (size_t)(nf ? nf : 1) * sizeof(int[3]));
    if (!faces)
        return -1;
    dst->faces = faces;
    for (int i = 0; i < src->nverts; ++i)
        dst->verts[dst->nverts + i] = v3_add(src->verts[i], offset);
    for (int i = 0; i < src->nfaces; ++i)
        for (int k = 0; k < 3; ++k)
            dst->faces[dst->nfaces + i][k] = src->faces[i][k] + dst->nverts;
    dst->nverts = nv;
    dst->nfaces = nf;
    return 0;
}

/* ---- procedural shapes ------------------------------------------------ */

/*
 * Triangulate a (rows x cols) vertex grid that wraps around in the column
 * direction (and optionally the row direction). centers[r] is a point inside
 * the surface near row r; each triangle is wound so its normal points away
 * from that point, i.e. counter-clockwise seen from outside.
 */
static int grid_faces(MeshBuilder *b, int base, int rows, int cols, int wrap_rows, const vec3f *centers)
{
    int row_quads = wrap_rows ? rows : rows - 1;
    for (int r = 0; r < row_quads; ++r)
    {
        int r1 = (r + 1) % rows;
        for (int c = 0; c < cols; ++c)
        {
            int c1 = (c + 1) % cols;
            int a = base + r * cols + c, bb = base + r * cols + c1;
            int cc = base + r1 * cols + c1, d = base + r1 * cols + c;
            int tris[2][3] = {{a, bb, cc}, {a, cc, d}};
            for (int t = 0; t < 2; ++t)
            {
                vec3f p0 = b->mesh.verts[tris[t][0]], p1 = b->mesh.verts[tris[t][1]], p2 = b->mesh.verts[tris[t][2]];
                vec3f e1 = v3_sub(p1, p0), e2 = v3_sub(p2, p0);
                vec3f n = v3_cross(e1, e2);
                /* Skip degenerate (e.g. collapsed pole) triangles. The test is relative
                 * because FMA contraction can leave a tiny non-zero cross product. */
                if (v3_length(n) <= 1e-6f * v3_length(e1) * v3_length(e2))
                    continue;
                vec3f centroid = v3_scale(v3_add(v3_add(p0, p1), p2), 1.0f / 3.0f);
                vec3f out = v3_sub(centroid, centers[r]);
                if (v3_dot(n, out) < 0.0f)
                {
                    int tmp = tris[t][1];
                    tris[t][1] = tris[t][2];
                    tris[t][2] = tmp;
                }
                if (push_face(b, tris[t][0], tris[t][1], tris[t][2]))
                    return -1;
            }
        }
    }
    return 0;
}

int mesh_make_uv_sphere(Mesh *m, float radius, int stacks, int slices)
{
    MeshBuilder b;
    memset(&b, 0, sizeof(b));
    memset(m, 0, sizeof(*m));
    if (stacks < 2 || slices < 3)
        return -1;
    int rows = stacks + 1;
    vec3f *centers = (vec3f *)calloc((size_t)rows, sizeof(vec3f));
    if (!centers)
        return -1;
    for (int i = 0; i <= stacks; ++i)
    {
        float phi = SR_PI * (float)i / (float)stacks;
        for (int j = 0; j < slices; ++j)
        {
            float theta = 2.0f * SR_PI * (float)j / (float)slices;
            vec3f v = v3(radius * sinf(phi) * cosf(theta), radius * cosf(phi), radius * sinf(phi) * sinf(theta));
            if (i == 0 || i == stacks) /* exact poles so the collapsed triangles are detected */
                v = v3(0.0f, i == 0 ? radius : -radius, 0.0f);
            if (push_vert(&b, v))
                goto fail;
        }
    }
    if (grid_faces(&b, 0, rows, slices, 0, centers))
        goto fail;
    free(centers);
    *m = b.mesh;
    return 0;
fail:
    free(centers);
    mesh_free(&b.mesh);
    return -1;
}

int mesh_make_torus(Mesh *m, float major_radius, float minor_radius, int rings, int sides)
{
    MeshBuilder b;
    memset(&b, 0, sizeof(b));
    memset(m, 0, sizeof(*m));
    if (rings < 3 || sides < 3)
        return -1;
    vec3f *centers = (vec3f *)calloc((size_t)rings, sizeof(vec3f));
    if (!centers)
        return -1;
    for (int i = 0; i < rings; ++i)
    {
        float u = 2.0f * SR_PI * ((float)i + 0.5f) / (float)rings;
        centers[i] = v3(major_radius * cosf(u), 0.0f, major_radius * sinf(u));
        float ui = 2.0f * SR_PI * (float)i / (float)rings;
        for (int j = 0; j < sides; ++j)
        {
            float v = 2.0f * SR_PI * (float)j / (float)sides;
            float rr = major_radius + minor_radius * cosf(v);
            if (push_vert(&b, v3(rr * cosf(ui), minor_radius * sinf(v), rr * sinf(ui))))
                goto fail;
        }
    }
    if (grid_faces(&b, 0, rings, sides, 1, centers))
        goto fail;
    free(centers);
    *m = b.mesh;
    return 0;
fail:
    free(centers);
    mesh_free(&b.mesh);
    return -1;
}

static vec3f knot_point(int p, int q, float t)
{
    float r = 2.0f + cosf((float)q * t);
    return v3(r * cosf((float)p * t), -sinf((float)q * t), r * sinf((float)p * t));
}

int mesh_make_torus_knot(Mesh *m, int p, int q, float tube_radius, int segments, int sides)
{
    MeshBuilder b;
    memset(&b, 0, sizeof(b));
    memset(m, 0, sizeof(*m));
    if (segments < 3 || sides < 3)
        return -1;
    vec3f *centers = (vec3f *)calloc((size_t)segments, sizeof(vec3f));
    if (!centers)
        return -1;
    float dt = 2.0f * SR_PI / (float)segments;
    for (int i = 0; i < segments; ++i)
    {
        float t = dt * (float)i;
        vec3f c = knot_point(p, q, t);
        vec3f prev = knot_point(p, q, t - dt * 0.5f), next = knot_point(p, q, t + dt * 0.5f);
        vec3f tangent = v3_normalize(v3_sub(next, prev));
        /* Principal normal from the curvature direction (never zero for a torus knot). */
        vec3f n = v3_normalize(v3_sub(v3_add(prev, next), v3_scale(c, 2.0f)));
        vec3f bin = v3_normalize(v3_cross(tangent, n));
        n = v3_cross(bin, tangent);
        centers[i] = knot_point(p, q, t + dt * 0.5f);
        for (int j = 0; j < sides; ++j)
        {
            float a = 2.0f * SR_PI * (float)j / (float)sides;
            vec3f off = v3_add(v3_scale(n, cosf(a) * tube_radius), v3_scale(bin, sinf(a) * tube_radius));
            if (push_vert(&b, v3_add(c, off)))
                goto fail;
        }
    }
    if (grid_faces(&b, 0, segments, sides, 1, centers))
        goto fail;
    free(centers);
    *m = b.mesh;
    return 0;
fail:
    free(centers);
    mesh_free(&b.mesh);
    return -1;
}

int mesh_make_builtin(Mesh *m, const char *name)
{
    memset(m, 0, sizeof(*m));
    if (strcmp(name, "sphere") == 0)
        return mesh_make_uv_sphere(m, 1.0f, 16, 24);
    if (strcmp(name, "torus") == 0)
        return mesh_make_torus(m, 1.0f, 0.4f, 32, 16);
    if (strcmp(name, "knot") == 0)
        return mesh_make_torus_knot(m, 2, 3, 0.45f, 160, 14);
    if (strcmp(name, "scene") == 0)
    {
        /* A trefoil knot pierced by a sphere: interpenetrating geometry that only
         * renders correctly with a depth buffer. */
        Mesh knot, ball;
        if (mesh_make_torus_knot(&knot, 2, 3, 0.45f, 160, 14))
            return -1;
        if (mesh_make_uv_sphere(&ball, 1.35f, 18, 28))
        {
            mesh_free(&knot);
            return -1;
        }
        int rc = mesh_append(&knot, &ball, v3(0.0f, 0.0f, 0.0f));
        mesh_free(&ball);
        if (rc)
        {
            mesh_free(&knot);
            return -1;
        }
        *m = knot;
        return 0;
    }
    return -1;
}
