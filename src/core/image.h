/*
 * Program:     Software Renderer
 * File:        image.h
 * Description: 32-bit framebuffer plus TGA / PNG writers.
 *
 * Pixels are stored as 0x00RRGGBB in a uint32_t. On little-endian machines
 * this is B,G,R,X in memory, which is exactly the layout a 32-bit Win32 DIB
 * expects, so a front-end can blit the buffer without conversion.
 *
 * Row 0 is the *bottom* row (y grows upwards), matching the math convention
 * used by the rasterizer and a bottom-up DIB / TGA. The PNG writer flips.
 */
#ifndef SR_IMAGE_H
#define SR_IMAGE_H

#include <stdint.h>

typedef struct
{
    int width;
    int height;
    uint32_t *pixels; /* width * height, row 0 = bottom */
} Image;

#define SR_RGB(r, g, b) ((uint32_t)(((uint32_t)(r) << 16) | ((uint32_t)(g) << 8) | (uint32_t)(b)))
#define SR_R(c) (((c) >> 16) & 0xFFu)
#define SR_G(c) (((c) >> 8) & 0xFFu)
#define SR_B(c) ((c) & 0xFFu)

/* Returns 0 on success, -1 on allocation failure or invalid size. */
int image_init(Image *img, int width, int height);
void image_free(Image *img);
void image_clear(Image *img, uint32_t color);

/* Bounds-checked: writes outside the image are ignored. */
static inline void image_set(Image *img, int x, int y, uint32_t color)
{
    if (x >= 0 && y >= 0 && x < img->width && y < img->height)
        img->pixels[(long)y * img->width + x] = color;
}

/* Bounds-checked: returns 0 outside the image. */
static inline uint32_t image_get(const Image *img, int x, int y)
{
    if (x >= 0 && y >= 0 && x < img->width && y < img->height)
        return img->pixels[(long)y * img->width + x];
    return 0;
}

/* Uncompressed 24-bit TGA. Returns 0 on success. */
int image_write_tga(const Image *img, const char *path);
/* 24-bit RGB PNG (stored/uncompressed deflate, no external deps). Returns 0 on success. */
int image_write_png(const Image *img, const char *path);
/* Picks the format from the extension (.png or .tga). Returns 0 on success. */
int image_write(const Image *img, const char *path);

#endif
