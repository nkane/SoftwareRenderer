/*
 * Program:     Software Renderer
 * File:        image.c
 * Description: Framebuffer allocation and dependency-free TGA / PNG output.
 */
#include "image.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int image_init(Image *img, int width, int height)
{
    img->width = 0;
    img->height = 0;
    img->pixels = NULL;
    if (width <= 0 || height <= 0 || width > 16384 || height > 16384)
        return -1;
    img->pixels = (uint32_t *)calloc((size_t)width * (size_t)height, sizeof(uint32_t));
    if (!img->pixels)
        return -1;
    img->width = width;
    img->height = height;
    return 0;
}

void image_free(Image *img)
{
    free(img->pixels);
    img->pixels = NULL;
    img->width = img->height = 0;
}

void image_clear(Image *img, uint32_t color)
{
    size_t n = (size_t)img->width * (size_t)img->height;
    for (size_t i = 0; i < n; ++i)
        img->pixels[i] = color;
}

int image_write_tga(const Image *img, const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f)
        return -1;
    uint8_t header[18];
    memset(header, 0, sizeof(header));
    header[2] = 2; /* uncompressed true-color */
    header[12] = (uint8_t)(img->width & 0xFF);
    header[13] = (uint8_t)(img->width >> 8);
    header[14] = (uint8_t)(img->height & 0xFF);
    header[15] = (uint8_t)(img->height >> 8);
    header[16] = 24; /* bits per pixel */
    header[17] = 0;  /* origin bottom-left: matches our row order */
    int ok = fwrite(header, 1, sizeof(header), f) == sizeof(header);
    for (int y = 0; ok && y < img->height; ++y)
    {
        for (int x = 0; ok && x < img->width; ++x)
        {
            uint32_t c = img->pixels[(long)y * img->width + x];
            uint8_t bgr[3] = {(uint8_t)SR_B(c), (uint8_t)SR_G(c), (uint8_t)SR_R(c)};
            ok = fwrite(bgr, 1, 3, f) == 3;
        }
    }
    if (fclose(f) != 0)
        ok = 0;
    return ok ? 0 : -1;
}

/* ---- PNG -------------------------------------------------------------- */

static uint32_t crc_table[256];
static int crc_table_ready;

static void crc_init(void)
{
    for (uint32_t n = 0; n < 256; ++n)
    {
        uint32_t c = n;
        for (int k = 0; k < 8; ++k)
            c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
        crc_table[n] = c;
    }
    crc_table_ready = 1;
}

static uint32_t crc_update(uint32_t crc, const uint8_t *buf, size_t len)
{
    for (size_t i = 0; i < len; ++i)
        crc = crc_table[(crc ^ buf[i]) & 0xFF] ^ (crc >> 8);
    return crc;
}

static void put_be32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

static int write_chunk(FILE *f, const char *type, const uint8_t *data, uint32_t len)
{
    uint8_t hdr[8];
    put_be32(hdr, len);
    memcpy(hdr + 4, type, 4);
    uint32_t crc = crc_update(0xFFFFFFFFu, hdr + 4, 4);
    if (len)
        crc = crc_update(crc, data, len);
    uint8_t tail[4];
    put_be32(tail, crc ^ 0xFFFFFFFFu);
    if (fwrite(hdr, 1, 8, f) != 8)
        return -1;
    if (len && fwrite(data, 1, len, f) != len)
        return -1;
    return fwrite(tail, 1, 4, f) == 4 ? 0 : -1;
}

int image_write_png(const Image *img, const char *path)
{
    if (!crc_table_ready)
        crc_init();

    /* Raw scanlines: filter byte 0 + RGB, top row first. */
    size_t row_len = 1 + (size_t)img->width * 3;
    size_t raw_len = row_len * (size_t)img->height;
    uint8_t *raw = (uint8_t *)malloc(raw_len);
    if (!raw)
        return -1;
    for (int y = 0; y < img->height; ++y)
    {
        uint8_t *row = raw + (size_t)y * row_len;
        const uint32_t *src = img->pixels + (long)(img->height - 1 - y) * img->width;
        row[0] = 0;
        for (int x = 0; x < img->width; ++x)
        {
            row[1 + x * 3 + 0] = (uint8_t)SR_R(src[x]);
            row[1 + x * 3 + 1] = (uint8_t)SR_G(src[x]);
            row[1 + x * 3 + 2] = (uint8_t)SR_B(src[x]);
        }
    }

    /* zlib stream made of stored (uncompressed) deflate blocks. */
    size_t nblocks = raw_len / 65535 + 1;
    size_t z_len = 2 + raw_len + nblocks * 5 + 4;
    uint8_t *z = (uint8_t *)malloc(z_len);
    if (!z)
    {
        free(raw);
        return -1;
    }
    size_t zp = 0;
    z[zp++] = 0x78;
    z[zp++] = 0x01;
    size_t pos = 0;
    uint32_t a = 1, b = 0;
    do
    {
        size_t n = raw_len - pos;
        if (n > 65535)
            n = 65535;
        int last = (pos + n == raw_len);
        z[zp++] = (uint8_t)(last ? 1 : 0);
        z[zp++] = (uint8_t)(n & 0xFF);
        z[zp++] = (uint8_t)(n >> 8);
        z[zp++] = (uint8_t)(~n & 0xFF);
        z[zp++] = (uint8_t)((~n >> 8) & 0xFF);
        memcpy(z + zp, raw + pos, n);
        for (size_t i = 0; i < n; ++i)
        {
            a = (a + raw[pos + i]) % 65521u;
            b = (b + a) % 65521u;
        }
        zp += n;
        pos += n;
    } while (pos < raw_len);
    put_be32(z + zp, (b << 16) | a);
    zp += 4;
    free(raw);

    FILE *f = fopen(path, "wb");
    if (!f)
    {
        free(z);
        return -1;
    }
    static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    uint8_t ihdr[13];
    put_be32(ihdr, (uint32_t)img->width);
    put_be32(ihdr + 4, (uint32_t)img->height);
    ihdr[8] = 8;  /* bit depth */
    ihdr[9] = 2;  /* color type: RGB */
    ihdr[10] = 0; /* compression */
    ihdr[11] = 0; /* filter */
    ihdr[12] = 0; /* interlace */
    int ok = fwrite(sig, 1, 8, f) == 8 && write_chunk(f, "IHDR", ihdr, 13) == 0 &&
             write_chunk(f, "IDAT", z, (uint32_t)zp) == 0 && write_chunk(f, "IEND", NULL, 0) == 0;
    free(z);
    if (fclose(f) != 0)
        ok = 0;
    return ok ? 0 : -1;
}

static int ends_with(const char *s, const char *suffix)
{
    size_t ls = strlen(s), lx = strlen(suffix);
    if (lx > ls)
        return 0;
    for (size_t i = 0; i < lx; ++i)
    {
        char c = s[ls - lx + i];
        if (c >= 'A' && c <= 'Z')
            c = (char)(c - 'A' + 'a');
        if (c != suffix[i])
            return 0;
    }
    return 1;
}

int image_write(const Image *img, const char *path)
{
    if (ends_with(path, ".tga"))
        return image_write_tga(img, path);
    if (ends_with(path, ".png"))
        return image_write_png(img, path);
    return -1;
}
