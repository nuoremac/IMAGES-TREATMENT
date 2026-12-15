/**
 * @file edge_filters.c
 * @brief Implementation of the Prewitt, Sobel and Laplacian edge filters.
 *
 * See edge_filters.h for the public documentation.
 */

#include "edge_filters.h"

#include <math.h>
#include <stddef.h>

/* ------------------------------------------------------------------------ */
/* 3x3 kernels (row-major, top-left to bottom-right)                         */
/* ------------------------------------------------------------------------ */

static const int PREWITT_GX[9] = { -1, 0, 1,
                                   -1, 0, 1,
                                   -1, 0, 1 };
static const int PREWITT_GY[9] = { -1, -1, -1,
                                    0,  0,  0,
                                    1,  1,  1 };

static const int SOBEL_GX[9] = { -1, 0, 1,
                                 -2, 0, 2,
                                 -1, 0, 1 };
static const int SOBEL_GY[9] = { -1, -2, -1,
                                  0,  0,  0,
                                  1,  2,  1 };

static const int LAPLACIAN_4[9] = { 0,  1, 0,
                                    1, -4, 1,
                                    0,  1, 0 };
static const int LAPLACIAN_8[9] = { 1,  1, 1,
                                    1, -8, 1,
                                    1,  1, 1 };

/* ------------------------------------------------------------------------ */
/* Internal helpers                                                          */
/* ------------------------------------------------------------------------ */

/**
 * @brief Check the arguments shared by all the filters.
 * @return EDGE_OK if valid, the matching error code otherwise.
 */
static EdgeStatus check_args(const unsigned char *src, const unsigned char *dst,
                             int width, int height)
{
    if (src == NULL || dst == NULL) {
        return EDGE_ERR_NULL;
    }
    if (width <= 0 || height <= 0) {
        return EDGE_ERR_SIZE;
    }
    if (src == dst) {
        return EDGE_ERR_ALIAS;
    }
    return EDGE_OK;
}

/** @brief Clamp an integer to [lo, hi]. */
static int clamp_int(int v, int lo, int hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

/**
 * @brief Convolve one pixel neighbourhood with a 3x3 kernel.
 *
 * Out-of-image neighbours are replaced by the nearest border pixel.
 * The kernel is applied as a correlation (no flip); for the antisymmetric
 * Prewitt/Sobel kernels this only changes the sign of the gradient, which
 * does not affect the magnitude, and the Laplacian kernels are symmetric.
 *
 * @param src    Source image.
 * @param width  Image width.
 * @param height Image height.
 * @param x      Column of the centre pixel.
 * @param y      Row of the centre pixel.
 * @param kernel 9 coefficients, row-major.
 * @return The (signed) filter response at (x, y).
 */
static int convolve3x3_at(const unsigned char *src, int width, int height,
                          int x, int y, const int kernel[9])
{
    int sum = 0;
    for (int ky = -1; ky <= 1; ++ky) {
        int yy = clamp_int(y + ky, 0, height - 1);
        for (int kx = -1; kx <= 1; ++kx) {
            int xx = clamp_int(x + kx, 0, width - 1);
            sum += kernel[(ky + 1) * 3 + (kx + 1)]
                 * (int)src[(size_t)yy * (size_t)width + (size_t)xx];
        }
    }
    return sum;
}

/** @brief Round a non-negative double and saturate it to [0, 255]. */
static unsigned char saturate_u8(double v)
{
    if (v <= 0.0) {
        return 0;
    }
    if (v >= 255.0) {
        return 255;
    }
    return (unsigned char)(v + 0.5);
}

/**
 * @brief Gradient magnitude from a pair of 3x3 kernels.
 *
 * Shared implementation of prewitt_filter() and sobel_filter().
 */
static void gradient_magnitude(const unsigned char *src, unsigned char *dst,
                               int width, int height,
                               const int kx[9], const int ky[9])
{
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            double gx = (double)convolve3x3_at(src, width, height, x, y, kx);
            double gy = (double)convolve3x3_at(src, width, height, x, y, ky);
            dst[(size_t)y * (size_t)width + (size_t)x] =
                saturate_u8(sqrt(gx * gx + gy * gy));
        }
    }
}

/* ------------------------------------------------------------------------ */
/* Public API                                                                */
/* ------------------------------------------------------------------------ */

EdgeStatus prewitt_filter(const unsigned char *src, unsigned char *dst,
                          int width, int height)
{
    EdgeStatus st = check_args(src, dst, width, height);
    if (st != EDGE_OK) {
        return st;
    }
    gradient_magnitude(src, dst, width, height, PREWITT_GX, PREWITT_GY);
    return EDGE_OK;
}

EdgeStatus sobel_filter(const unsigned char *src, unsigned char *dst,
                        int width, int height)
{
    EdgeStatus st = check_args(src, dst, width, height);
    if (st != EDGE_OK) {
        return st;
    }
    gradient_magnitude(src, dst, width, height, SOBEL_GX, SOBEL_GY);
    return EDGE_OK;
}

EdgeStatus laplacian_filter(const unsigned char *src, unsigned char *dst,
                            int width, int height, int connectivity)
{
    EdgeStatus st = check_args(src, dst, width, height);
    if (st != EDGE_OK) {
        return st;
    }
    if (connectivity != 4 && connectivity != 8) {
        return EDGE_ERR_PARAM;
    }

    const int *kernel = (connectivity == 4) ? LAPLACIAN_4 : LAPLACIAN_8;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            int r = convolve3x3_at(src, width, height, x, y, kernel);
            dst[(size_t)y * (size_t)width + (size_t)x] =
                saturate_u8((double)(r < 0 ? -r : r));
        }
    }
    return EDGE_OK;
}

EdgeStatus edge_threshold(const unsigned char *src, unsigned char *dst,
                          int width, int height, int threshold)
{
    if (src == NULL || dst == NULL) {
        return EDGE_ERR_NULL;
    }
    if (width <= 0 || height <= 0) {
        return EDGE_ERR_SIZE;
    }
    if (threshold < 0 || threshold > 255) {
        return EDGE_ERR_PARAM;
    }

    size_t n = (size_t)width * (size_t)height;
    for (size_t i = 0; i < n; ++i) {
        dst[i] = (src[i] >= threshold) ? 255 : 0;
    }
    return EDGE_OK;
}

const char *edge_status_string(EdgeStatus status)
{
    switch (status) {
    case EDGE_OK:         return "success";
    case EDGE_ERR_NULL:   return "null pointer argument";
    case EDGE_ERR_SIZE:   return "width and height must be strictly positive";
    case EDGE_ERR_ALIAS:  return "source and destination buffers must differ";
    case EDGE_ERR_PARAM:  return "invalid parameter value";
    }
    return "unknown status";
}
