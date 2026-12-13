/**
 * @file image.h
 * @brief Shared image structures, pixel access, border handling and conversions.
 *
 * Conventions (every module must follow them):
 *   - x is the column (0 <= x < width), y is the row (0 <= y < height);
 *   - the origin (0, 0) is the top-left corner;
 *   - pixels are stored row by row: pixel (x, y) is data[y * width + x].
 *
 * Image types:
 *   | Type        | Pixel    | Use                                                    |
 *   |-------------|----------|--------------------------------------------------------|
 *   | GrayImage   | uint8_t  | grayscale 0..255 (loading/saving, histograms)          |
 *   | FloatImage  | double   | intermediate computations (convolution, gradients, FFT)|
 *   | RgbImage    | Rgb      | color                                                  |
 *   | BinaryImage | uint8_t  | masks: 1 = object, 0 = background                      |
 *   | LabelImage  | uint32_t | connected-component labels: 0 = background             |
 *
 * Memory: every *_create / conversion / load function returns a new heap-allocated
 * image (or NULL on failure) that the caller must release with the matching *_free.
 * Functions never modify their input image.
 */
#ifndef IMAGE_H
#define IMAGE_H

#include <assert.h>
#include <stddef.h>
#include <stdint.h>

/* ------------------------------------------------------------------------- */
/* Types                                                                     */
/* ------------------------------------------------------------------------- */

/** Color pixel, 8 bits per channel. */
typedef struct {
    uint8_t r, g, b;
} Rgb;

/** Grayscale image, 8 bits per pixel. */
typedef struct {
    int width, height;
    uint8_t *data;
} GrayImage;

/** Grayscale image with real values (may be negative or above 255). */
typedef struct {
    int width, height;
    double *data;
} FloatImage;

/** Color image. */
typedef struct {
    int width, height;
    Rgb *data;
} RgbImage;

/** Binary image: each pixel is 0 (background) or 1 (object). */
typedef struct {
    int width, height;
    uint8_t *data;
} BinaryImage;

/** Label image: 0 = background, 1.. = component number. */
typedef struct {
    int width, height;
    uint32_t *data;
} LabelImage;

/**
 * What to return for a pixel outside the image.
 *
 * Example with a row  a b c d :
 *   index:             ... -2 -1 | 0 1 2 3 | 4 5 ...
 *   BORDER_CONSTANT        k  k  | a b c d | k k     (k chosen by the caller)
 *   BORDER_REPLICATE       a  a  | a b c d | d d
 *   BORDER_MIRROR          b  a  | a b c d | d c
 *   BORDER_WRAP            c  d  | a b c d | a b
 */
typedef enum {
    BORDER_CONSTANT,
    BORDER_REPLICATE,
    BORDER_MIRROR,
    BORDER_WRAP
} BorderMode;

/* ------------------------------------------------------------------------- */
/* Creation / destruction                                                    */
/* ------------------------------------------------------------------------- */

/* Each create function returns an image filled with zeros, or NULL if
 * width <= 0, height <= 0 or memory allocation fails. */
GrayImage   *gray_create(int width, int height);
FloatImage  *float_create(int width, int height);
RgbImage    *rgb_create(int width, int height);
BinaryImage *binary_create(int width, int height);
LabelImage  *label_create(int width, int height);

/* Deep copies (NULL on failure). */
GrayImage   *gray_clone(const GrayImage *img);
FloatImage  *float_clone(const FloatImage *img);
RgbImage    *rgb_clone(const RgbImage *img);
BinaryImage *binary_clone(const BinaryImage *img);
LabelImage  *label_clone(const LabelImage *img);

/* Release an image. Passing NULL is allowed and does nothing. */
void gray_free(GrayImage *img);
void float_free(FloatImage *img);
void rgb_free(RgbImage *img);
void binary_free(BinaryImage *img);
void label_free(LabelImage *img);

/* ------------------------------------------------------------------------- */
/* Pixel access                                                              */
/* ------------------------------------------------------------------------- */

/** 1 if (x, y) lies inside a width x height image, 0 otherwise. */
static inline int in_bounds(int width, int height, int x, int y)
{
    return x >= 0 && y >= 0 && x < width && y < height;
}

/**
 * Maps a coordinate i (possibly outside 0..n-1) to a valid index according to
 * `mode`. Returns -1 for BORDER_CONSTANT when i is outside (use the constant).
 * Useful to write neighborhood loops for any image type.
 */
int border_index(int i, int n, BorderMode mode);

/* get / set: direct access. Out-of-bounds coordinates trigger an assert
 * (compile with -DNDEBUG to remove the check in release builds). */

static inline uint8_t gray_get(const GrayImage *img, int x, int y)
{
    assert(in_bounds(img->width, img->height, x, y));
    return img->data[(size_t)y * img->width + x];
}
static inline void gray_set(GrayImage *img, int x, int y, uint8_t v)
{
    assert(in_bounds(img->width, img->height, x, y));
    img->data[(size_t)y * img->width + x] = v;
}

static inline double float_get(const FloatImage *img, int x, int y)
{
    assert(in_bounds(img->width, img->height, x, y));
    return img->data[(size_t)y * img->width + x];
}
static inline void float_set(FloatImage *img, int x, int y, double v)
{
    assert(in_bounds(img->width, img->height, x, y));
    img->data[(size_t)y * img->width + x] = v;
}

static inline Rgb rgb_get(const RgbImage *img, int x, int y)
{
    assert(in_bounds(img->width, img->height, x, y));
    return img->data[(size_t)y * img->width + x];
}
static inline void rgb_set(RgbImage *img, int x, int y, Rgb v)
{
    assert(in_bounds(img->width, img->height, x, y));
    img->data[(size_t)y * img->width + x] = v;
}

static inline uint8_t binary_get(const BinaryImage *img, int x, int y)
{
    assert(in_bounds(img->width, img->height, x, y));
    return img->data[(size_t)y * img->width + x];
}
/** Stores 1 if v != 0, else 0. */
static inline void binary_set(BinaryImage *img, int x, int y, int v)
{
    assert(in_bounds(img->width, img->height, x, y));
    img->data[(size_t)y * img->width + x] = (uint8_t)(v != 0);
}

static inline uint32_t label_get(const LabelImage *img, int x, int y)
{
    assert(in_bounds(img->width, img->height, x, y));
    return img->data[(size_t)y * img->width + x];
}
static inline void label_set(LabelImage *img, int x, int y, uint32_t v)
{
    assert(in_bounds(img->width, img->height, x, y));
    img->data[(size_t)y * img->width + x] = v;
}

/* get_border: pixel (x, y) where (x, y) may be outside the image; `mode`
 * decides the value returned outside (`constant` is used only with
 * BORDER_CONSTANT). Use these for neighborhoods (convolution, median,
 * morphology...). */
uint8_t gray_get_border(const GrayImage *img, int x, int y, BorderMode mode, uint8_t constant);
double  float_get_border(const FloatImage *img, int x, int y, BorderMode mode, double constant);
uint8_t binary_get_border(const BinaryImage *img, int x, int y, BorderMode mode, uint8_t constant);

/* ------------------------------------------------------------------------- */
/* Conversions (each returns a new image, NULL on failure)                   */
/* ------------------------------------------------------------------------- */

/** Rounds v and clamps it to 0..255 (saturation). NaN gives 0. */
uint8_t saturate_u8(double v);

/** Gray level of a color pixel, ITU-R BT.601: Y = 0.299 R + 0.587 G + 0.114 B. */
uint8_t rgb_to_luma(Rgb p);

/** Color -> grayscale (BT.601 luminance). */
GrayImage *rgb_to_gray(const RgbImage *img);

/** Grayscale -> color (R = G = B). */
RgbImage *gray_to_rgb(const GrayImage *img);

/** Grayscale -> real values (same values, 0.0..255.0). */
FloatImage *gray_to_float(const GrayImage *img);

/** Real -> grayscale by rounding and saturation (< 0 gives 0, > 255 gives 255). */
GrayImage *float_to_gray_saturate(const FloatImage *img);

/**
 * Real -> grayscale by min-max normalization: min becomes 0, max becomes 255.
 * Use it to display gradients, Laplacians, spectra... A constant image gives
 * a black image. Non-finite values are ignored when computing min/max.
 */
GrayImage *float_to_gray_normalized(const FloatImage *img);

/** Binary -> grayscale: 1 gives 255 (white), 0 gives 0 (black). */
GrayImage *binary_to_gray(const BinaryImage *img);

/**
 * Grayscale -> binary with pixel >= 128 giving 1. Meant to re-read masks saved
 * as images; this is NOT a segmentation algorithm (see segmentation.h).
 */
BinaryImage *gray_to_binary_mask(const GrayImage *img);

#endif /* IMAGE_H */
