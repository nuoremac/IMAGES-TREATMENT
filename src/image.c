/**
 * @file image.c
 * @brief Implementation of the shared image structures and conversions.
 */
#include "image.h"

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------------------- */
/* Allocation helpers                                                        */
/* ------------------------------------------------------------------------- */

/* Number of pixels of a width x height image, or 0 if the size is invalid or
 * width * height * elem_size would overflow. */
static size_t pixel_count(int width, int height, size_t elem_size)
{
    if (width <= 0 || height <= 0)
        return 0;
    size_t n = (size_t)width * (size_t)height;
    if (n / (size_t)width != (size_t)height || n > SIZE_MAX / elem_size)
        return 0;
    return n;
}

/* Allocates the struct (whose first fields are width, height, data) and a
 * zeroed pixel buffer. Every image struct has the same layout
 * { int width; int height; T *data; }, so the generic code below works for all. */
#define DEFINE_IMAGE_BASICS(prefix, Type, Pixel)                                \
    Type *prefix##_create(int width, int height)                                \
    {                                                                           \
        size_t n = pixel_count(width, height, sizeof(Pixel));                   \
        if (n == 0)                                                             \
            return NULL;                                                        \
        Type *img = malloc(sizeof *img);                                        \
        if (!img)                                                               \
            return NULL;                                                        \
        img->data = calloc(n, sizeof(Pixel));                                   \
        if (!img->data) {                                                       \
            free(img);                                                          \
            return NULL;                                                        \
        }                                                                       \
        img->width = width;                                                     \
        img->height = height;                                                   \
        return img;                                                             \
    }                                                                           \
                                                                                \
    Type *prefix##_clone(const Type *src)                                       \
    {                                                                           \
        Type *img = prefix##_create(src->width, src->height);                   \
        if (img)                                                                \
            memcpy(img->data, src->data,                                        \
                   (size_t)src->width * (size_t)src->height * sizeof(Pixel));   \
        return img;                                                             \
    }                                                                           \
                                                                                \
    void prefix##_free(Type *img)                                               \
    {                                                                           \
        if (img) {                                                              \
            free(img->data);                                                    \
            free(img);                                                          \
        }                                                                       \
    }

DEFINE_IMAGE_BASICS(gray, GrayImage, uint8_t)
DEFINE_IMAGE_BASICS(float, FloatImage, double)
DEFINE_IMAGE_BASICS(rgb, RgbImage, Rgb)
DEFINE_IMAGE_BASICS(binary, BinaryImage, uint8_t)
DEFINE_IMAGE_BASICS(label, LabelImage, uint32_t)

/* ------------------------------------------------------------------------- */
/* Border handling                                                           */
/* ------------------------------------------------------------------------- */

int border_index(int i, int n, BorderMode mode)
{
    assert(n > 0);
    if (i >= 0 && i < n)
        return i;

    switch (mode) {
    case BORDER_CONSTANT:
        return -1;
    case BORDER_REPLICATE:
        return i < 0 ? 0 : n - 1;
    case BORDER_MIRROR: {
        /* Symmetric reflection, period 2n: -1 -> 0, -2 -> 1, n -> n-1, ... */
        int period = 2 * n;
        int r = ((i % period) + period) % period;
        return r < n ? r : period - 1 - r;
    }
    case BORDER_WRAP:
        return ((i % n) + n) % n;
    }
    return -1;
}

uint8_t gray_get_border(const GrayImage *img, int x, int y, BorderMode mode, uint8_t constant)
{
    int xi = border_index(x, img->width, mode);
    int yi = border_index(y, img->height, mode);
    if (xi < 0 || yi < 0)
        return constant;
    return img->data[(size_t)yi * img->width + xi];
}

double float_get_border(const FloatImage *img, int x, int y, BorderMode mode, double constant)
{
    int xi = border_index(x, img->width, mode);
    int yi = border_index(y, img->height, mode);
    if (xi < 0 || yi < 0)
        return constant;
    return img->data[(size_t)yi * img->width + xi];
}

uint8_t binary_get_border(const BinaryImage *img, int x, int y, BorderMode mode, uint8_t constant)
{
    int xi = border_index(x, img->width, mode);
    int yi = border_index(y, img->height, mode);
    if (xi < 0 || yi < 0)
        return constant;
    return img->data[(size_t)yi * img->width + xi];
}

/* ------------------------------------------------------------------------- */
/* Conversions                                                               */
/* ------------------------------------------------------------------------- */

uint8_t saturate_u8(double v)
{
    if (!(v > 0.0)) /* also catches NaN */
        return 0;
    if (v >= 255.0)
        return 255;
    return (uint8_t)(v + 0.5); /* round half up (v is positive here) */
}

uint8_t rgb_to_luma(Rgb p)
{
    return saturate_u8(0.299 * p.r + 0.587 * p.g + 0.114 * p.b);
}

/* Number of pixels of a valid image. */
#define NPIX(img) ((size_t)(img)->width * (size_t)(img)->height)

GrayImage *rgb_to_gray(const RgbImage *img)
{
    GrayImage *out = gray_create(img->width, img->height);
    if (!out)
        return NULL;
    for (size_t i = 0; i < NPIX(img); i++)
        out->data[i] = rgb_to_luma(img->data[i]);
    return out;
}

RgbImage *gray_to_rgb(const GrayImage *img)
{
    RgbImage *out = rgb_create(img->width, img->height);
    if (!out)
        return NULL;
    for (size_t i = 0; i < NPIX(img); i++) {
        uint8_t v = img->data[i];
        out->data[i] = (Rgb){v, v, v};
    }
    return out;
}

FloatImage *gray_to_float(const GrayImage *img)
{
    FloatImage *out = float_create(img->width, img->height);
    if (!out)
        return NULL;
    for (size_t i = 0; i < NPIX(img); i++)
        out->data[i] = img->data[i];
    return out;
}

GrayImage *float_to_gray_saturate(const FloatImage *img)
{
    GrayImage *out = gray_create(img->width, img->height);
    if (!out)
        return NULL;
    for (size_t i = 0; i < NPIX(img); i++)
        out->data[i] = saturate_u8(img->data[i]);
    return out;
}

GrayImage *float_to_gray_normalized(const FloatImage *img)
{
    GrayImage *out = gray_create(img->width, img->height);
    if (!out)
        return NULL;

    double min = INFINITY, max = -INFINITY;
    for (size_t i = 0; i < NPIX(img); i++) {
        double v = img->data[i];
        if (isfinite(v)) {
            if (v < min) min = v;
            if (v > max) max = v;
        }
    }
    if (!(max > min)) /* constant image, or no finite value: stays black */
        return out;

    double scale = 255.0 / (max - min);
    for (size_t i = 0; i < NPIX(img); i++)
        out->data[i] = saturate_u8((img->data[i] - min) * scale);
    return out;
}

GrayImage *binary_to_gray(const BinaryImage *img)
{
    GrayImage *out = gray_create(img->width, img->height);
    if (!out)
        return NULL;
    for (size_t i = 0; i < NPIX(img); i++)
        out->data[i] = img->data[i] ? 255 : 0;
    return out;
}

BinaryImage *gray_to_binary_mask(const GrayImage *img)
{
    BinaryImage *out = binary_create(img->width, img->height);
    if (!out)
        return NULL;
    for (size_t i = 0; i < NPIX(img); i++)
        out->data[i] = img->data[i] >= 128;
    return out;
}
