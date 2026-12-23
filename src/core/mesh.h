/*
 * Program:     Software Renderer
 * File:        mesh.h
 * Description: Triangle meshes: Wavefront OBJ loading and procedural shapes.
 */
#ifndef SR_MESH_H
#define SR_MESH_H

#include "sr_math.h"

typedef struct
{
    vec3f *verts;
    int nverts;
    int (*faces)[3]; /* zero-based vertex indices, counter-clockwise when seen from outside */
    int nfaces;
} Mesh;

void mesh_free(Mesh *m);

/*
 * Parse Wavefront OBJ text. Supports `v` and `f` records; face entries may be
 * `i`, `i/t`, `i//n` or `i/t/n`, indices may be negative (relative), and
 * polygons with more than three vertices are fan-triangulated. Everything
 * else (vt, vn, o, g, s, usemtl, comments ...) is ignored.
 *
 * Returns 0 on success. On failure returns -1, leaves *m empty and, when err
 * is non-NULL, writes a message (including the line number) into err.
 */
int mesh_parse_obj(Mesh *m, const char *text, char *err, int errlen);
int mesh_load_obj(Mesh *m, const char *path, char *err, int errlen);
int mesh_write_obj(const Mesh *m, const char *path);

/* Centre the mesh at the origin and scale it to fit in [-1, 1]^3. */
void mesh_normalize(Mesh *m);

/* Append src to dst, translating src by offset. Returns 0 on success. */
int mesh_append(Mesh *dst, const Mesh *src, vec3f offset);

/* Procedural shapes (returns 0 on success). */
int mesh_make_uv_sphere(Mesh *m, float radius, int stacks, int slices);
int mesh_make_torus(Mesh *m, float major_radius, float minor_radius, int rings, int sides);
/* (p, q) torus knot swept by a tube; p=2, q=3 gives the trefoil. */
int mesh_make_torus_knot(Mesh *m, int p, int q, float tube_radius, int segments, int sides);

/* Build a built-in mesh by name: "sphere", "torus", "knot", "scene". */
int mesh_make_builtin(Mesh *m, const char *name);

#endif
