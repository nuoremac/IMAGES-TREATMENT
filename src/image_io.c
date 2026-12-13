/**
 * @file image_io.c
 * @brief File loading/saving. The stb libraries are used ONLY to decode/encode
 *        file formats; all processing is implemented by hand in this project.
 */
#include "image_io.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_BMP
#define STBI_ONLY_PNM
#include "stb_image.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

/* RgbImage data is passed to stb as a packed array of R, G, B bytes. */
_Static_assert(sizeof(Rgb) == 3, "Rgb must be exactly 3 bytes");

#define JPEG_QUALITY 95

static char last_error[512] = "no error";

const char *image_last_error(void)
{
    return last_error;
}

static void set_error(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    vsnprintf(last_error, sizeof last_error, fmt, args);
    va_end(args);
}

/* ------------------------------------------------------------------------- */
/* Loading                                                                   */
/* ------------------------------------------------------------------------- */

RgbImage *rgb_load(const char *path)
{
    int w, h, channels_in_file;
    unsigned char *pixels = stbi_load(path, &w, &h, &channels_in_file, 3);
    if (!pixels) {
        set_error("cannot load '%s': %s", path, stbi_failure_reason());
        return NULL;
    }

    RgbImage *img = rgb_create(w, h);
    if (!img) {
        set_error("cannot load '%s': out of memory", path);
        stbi_image_free(pixels);
        return NULL;
    }
    memcpy(img->data, pixels, (size_t)w * (size_t)h * 3);
    stbi_image_free(pixels);
    return img;
}

GrayImage *gray_load(const char *path)
{
    RgbImage *rgb = rgb_load(path);
    if (!rgb)
        return NULL;
    GrayImage *gray = rgb_to_gray(rgb);
    rgb_free(rgb);
    if (!gray)
        set_error("cannot load '%s': out of memory", path);
    return gray;
}

/* ------------------------------------------------------------------------- */
/* Saving                                                                    */
/* ------------------------------------------------------------------------- */

typedef enum { FMT_UNKNOWN, FMT_PNG, FMT_BMP, FMT_JPEG, FMT_PNM } FileFormat;

/* Case-insensitive string equality. */
static int equals_ignore_case(const char *a, const char *b)
{
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b))
            return 0;
        a++;
        b++;
    }
    return *a == *b;
}

static FileFormat format_from_path(const char *path)
{
    const char *dot = strrchr(path, '.');
    if (!dot)
        return FMT_UNKNOWN;
    const char *ext = dot + 1;
    if (equals_ignore_case(ext, "png"))
        return FMT_PNG;
    if (equals_ignore_case(ext, "bmp"))
        return FMT_BMP;
    if (equals_ignore_case(ext, "jpg") || equals_ignore_case(ext, "jpeg"))
        return FMT_JPEG;
    if (equals_ignore_case(ext, "pgm") || equals_ignore_case(ext, "ppm") ||
        equals_ignore_case(ext, "pnm"))
        return FMT_PNM;
    return FMT_UNKNOWN;
}

/* Writes a binary PGM (P5, channels = 1) or PPM (P6, channels = 3).
 * stb_image_write does not support these formats. */
static int write_pnm(const char *path, int w, int h, int channels, const void *data)
{
    FILE *f = fopen(path, "wb");
    if (!f)
        return 0;
    size_t size = (size_t)w * (size_t)h * (size_t)channels;
    int ok = fprintf(f, "P%c\n%d %d\n255\n", channels == 1 ? '5' : '6', w, h) > 0 &&
             fwrite(data, 1, size, f) == size;
    if (fclose(f) != 0)
        ok = 0;
    return ok;
}

/* Common save routine: `channels` is 1 (gray) or 3 (RGB). */
static int save_pixels(const char *path, int w, int h, int channels, const void *data)
{
    int ok;
    switch (format_from_path(path)) {
    case FMT_PNG:
        ok = stbi_write_png(path, w, h, channels, data, w * channels);
        break;
    case FMT_BMP:
        ok = stbi_write_bmp(path, w, h, channels, data);
        break;
    case FMT_JPEG:
        ok = stbi_write_jpg(path, w, h, channels, data, JPEG_QUALITY);
        break;
    case FMT_PNM:
        ok = write_pnm(path, w, h, channels, data);
        break;
    default:
        set_error("cannot save '%s': unknown extension (use .png, .bmp, .jpg, .pgm or .ppm)",
                  path);
        return -1;
    }
    if (!ok) {
        set_error("cannot save '%s': write failed (does the folder exist?)", path);
        return -1;
    }
    return 0;
}

int gray_save(const GrayImage *img, const char *path)
{
    return save_pixels(path, img->width, img->height, 1, img->data);
}

int rgb_save(const RgbImage *img, const char *path)
{
    return save_pixels(path, img->width, img->height, 3, img->data);
}

int binary_save(const BinaryImage *img, const char *path)
{
    GrayImage *gray = binary_to_gray(img);
    if (!gray) {
        set_error("cannot save '%s': out of memory", path);
        return -1;
    }
    int result = gray_save(gray, path);
    gray_free(gray);
    return result;
}
