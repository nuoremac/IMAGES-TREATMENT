/**
 * @file filtering.h
 * @brief Interpolation and spatial filtering — owner: Fomethe Maximilien.
 *
 * Features:
 *   - bilinear interpolation: sub-pixel sampling, resizing, rotation
 *     (nearest-neighbor resizing is provided as a reference for comparison);
 *   - 2D discrete convolution (and correlation) with any odd-sized kernel,
 *     plus a fast path for separable kernels;
 *   - Gaussian filter (separable implementation);
 *   - median filter (sliding-histogram algorithm, Huang 1979).
 *
 * Border handling
 *   Every neighborhood operation takes a BorderMode (see image.h). In this
 *   module BORDER_CONSTANT always means zero padding, except for
 *   gray_rotate_bilinear() which takes an explicit fill value.
 *
 * Kernels
 *   A Kernel has odd dimensions and its anchor is the central coefficient
 *   (width / 2, height / 2). Coefficients are stored row by row:
 *   K(i, j) is data[j * width + i], 0 <= i < width, 0 <= j < height.
 *
 * Memory: as everywhere in the project, functions returning an image or a
 * kernel allocate a new one (NULL on failure or invalid arguments) and never
 * modify their input.
 */
#ifndef FILTERING_H
#define FILTERING_H

#include <stdint.h>

#include "image.h"

/** Convolution kernel (mask). Dimensions are odd; the anchor is the center. */
typedef struct {
    int width, height;
    double *data;
} Kernel;

/**
 * Largest accepted kernel side. It keeps every size computation far from
 * integer overflow; a Gaussian with sigma up to 341 still fits.
 */
#define KERNEL_MAX_SIZE 2049

/* Kernels */

/**
 * Allocates a kernel filled with zeros.
 * Returns NULL if a dimension is even, not positive or above KERNEL_MAX_SIZE.
 */
Kernel *kernel_create(int width, int height);

/**
 * Builds a kernel from width * height coefficients given row by row.
 * Example, a 3x3 Laplacian:
 *     const double lap[] = {0, 1, 0,  1, -4, 1,  0, 1, 0};
 *     Kernel *k = kernel_from_array(3, 3, lap);
 */
Kernel *kernel_from_array(int width, int height, const double *values);

/** Deep copy of a kernel (NULL on failure). */
Kernel *kernel_clone(const Kernel *k);

/** Releases a kernel. Passing NULL is allowed and does nothing. */
void kernel_free(Kernel *k);

/** Coefficient K(i, j), 0 <= i < width, 0 <= j < height. */
static inline double kernel_get(const Kernel *k, int i, int j)
{
    assert(in_bounds(k->width, k->height, i, j));
    return k->data[(size_t)j * k->width + i];
}

/** Sets coefficient K(i, j). */
static inline void kernel_set(Kernel *k, int i, int j, double v)
{
    assert(in_bounds(k->width, k->height, i, j));
    k->data[(size_t)j * k->width + i] = v;
}

/** Sum of all coefficients. */
double kernel_sum(const Kernel *k);

/**
 * Divides every coefficient by the sum of the coefficients, so that the
 * filter preserves the mean gray level of the image.
 * Returns 0 on success, -1 (kernel unchanged) if the sum is zero or almost
 * zero, as for derivative kernels which must not be normalized.
 */
int kernel_normalize(Kernel *k);

/** Kernel rotated by 180 degrees: K'(i, j) = K(width-1-i, height-1-j). */
Kernel *kernel_flip(const Kernel *k);

/** Mean (box) filter of size x size: every coefficient is 1 / size^2. */
Kernel *kernel_box(int size);

/**
 * Radius used when the size of a Gaussian is chosen automatically:
 * ceil(3 * sigma), which keeps more than 99.7 % of the mass of the
 * continuous Gaussian. Returns -1 if sigma is not a strictly positive
 * finite number, or if the kernel would exceed KERNEL_MAX_SIZE.
 */
int gaussian_radius(double sigma);

/**
 * Fills weights[0 .. 2 * radius] with the sampled 1D Gaussian
 *     g(t) = exp(-t^2 / (2 sigma^2)),   t = -radius .. radius,
 * normalized so that the weights sum to 1.
 * Returns 0 on success, -1 if sigma <= 0, radius < 0 or the resulting size
 * exceeds KERNEL_MAX_SIZE.
 */
int gaussian_weights(double sigma, int radius, double *weights);

/**
 * 2D Gaussian kernel of size x size, normalized to a sum of 1. It is the
 * outer product of two 1D Gaussians:
 *     G(u, v) = exp(-(u^2 + v^2) / (2 sigma^2)) / S
 * size = 0 selects 2 * gaussian_radius(sigma) + 1.
 * Returns NULL if sigma <= 0 or size is negative, even or too large.
 */
Kernel *kernel_gaussian(double sigma, int size);

/* Convolution */

/**
 * 2D discrete convolution R = I * K with a kernel centered on its anchor
 * (cx, cy) = (width / 2, height / 2):
 *
 *     R(x, y) = sum_j sum_i K(i, j) * I(x - (i - cx), y - (j - cy))
 *
 * The kernel is therefore applied rotated by 180 degrees, as required by the
 * mathematical definition; this only matters for non-symmetric kernels.
 * Pixels outside the image are obtained according to `border`.
 * The result has the size of the input. Returns NULL on failure.
 */
FloatImage *float_convolve(const FloatImage *img, const Kernel *k, BorderMode border);

/**
 * 2D correlation: like float_convolve() but without rotating the kernel:
 *
 *     R(x, y) = sum_j sum_i K(i, j) * I(x + (i - cx), y + (j - cy))
 *
 * This is the "slide the mask over the image" formulation; it is identical
 * to the convolution for kernels symmetric about their center.
 */
FloatImage *float_correlate(const FloatImage *img, const Kernel *k, BorderMode border);

/**
 * Convolution of a grayscale image. The result is kept as real values
 * (it may be negative or above 255, e.g. with derivative kernels).
 */
FloatImage *gray_convolve(const GrayImage *img, const Kernel *k, BorderMode border);

/**
 * Convolution of a grayscale image followed by rounding and saturation to
 * 0..255. Suitable for smoothing kernels whose coefficients sum to 1.
 */
GrayImage *gray_convolve_saturate(const GrayImage *img, const Kernel *k, BorderMode border);

/**
 * Convolution by a separable kernel K(i, j) = col[j] * row[i], computed as a
 * horizontal 1D convolution by `row` followed by a vertical one by `col`.
 * Cost per pixel: row_len + col_len multiplications instead of
 * row_len * col_len. Both lengths must be odd, positive and at most
 * KERNEL_MAX_SIZE. Returns NULL on failure.
 */
FloatImage *float_convolve_separable(const FloatImage *img,
                                     const double *row, int row_len,
                                     const double *col, int col_len,
                                     BorderMode border);

/* Gaussian filter */

/**
 * Gaussian smoothing of standard deviation sigma (in pixels), computed with
 * two 1D passes of 2 * gaussian_radius(sigma) + 1 coefficients.
 * Returns NULL if sigma <= 0 or on allocation failure.
 */
FloatImage *float_gaussian_blur(const FloatImage *img, double sigma, BorderMode border);

/** Gaussian smoothing of a grayscale image, rounded to the nearest level. */
GrayImage *gray_gaussian_blur(const GrayImage *img, double sigma, BorderMode border);

/* Median filter */

/**
 * Median filter over a size x size square window: each pixel is replaced
 * by the median of the size^2 values of its neighborhood. Non-linear; very
 * effective against impulse ("salt and pepper") noise while keeping edges.
 *
 * Implemented with a sliding histogram (Huang, Yang and Tang, 1979): moving
 * the window by one pixel only updates 2 * size histogram entries, so the
 * cost per pixel grows linearly with size instead of quadratically.
 *
 * size must be odd and positive (size = 1 returns a copy).
 * Returns NULL on invalid size or allocation failure.
 */
GrayImage *gray_median_filter(const GrayImage *img, int size, BorderMode border);

/* Interpolation */

/**
 * Bilinear interpolation of the image at real coordinates (x, y), where
 * integer coordinates are pixel centers. With x0 = floor(x), y0 = floor(y),
 * a = x - x0 and b = y - y0:
 *
 *     f(x, y) = (1-a)(1-b) I(x0, y0)   + a(1-b) I(x0+1, y0)
 *             + (1-a) b    I(x0, y0+1) + a b    I(x0+1, y0+1)
 *
 * The four neighbors that fall outside the image are obtained according to
 * `border` (0 for BORDER_CONSTANT). x and y must be finite.
 */
double float_sample_bilinear(const FloatImage *img, double x, double y, BorderMode border);

/** Same as float_sample_bilinear() on a grayscale image (unrounded result). */
double gray_sample_bilinear(const GrayImage *img, double x, double y, BorderMode border);

/**
 * Resizes an image to width x height with bilinear interpolation.
 * Pixel centers are aligned, i.e. output pixel (u, v) samples the input at
 *
 *     x = (u + 0.5) * in_width / width - 0.5
 *     y = (v + 0.5) * in_height / height - 0.5
 *
 * with replicated borders. This mapping keeps the image centered and
 * gives the identity when the size does not change.
 * When shrinking by a large factor, smooth first (e.g. gray_gaussian_blur)
 * to avoid aliasing: bilinear interpolation only looks at 4 pixels.
 * Returns NULL if width or height is not positive.
 */
GrayImage *gray_resize_bilinear(const GrayImage *img, int width, int height);

/** Bilinear resizing of a real-valued image (same mapping, no rounding). */
FloatImage *float_resize_bilinear(const FloatImage *img, int width, int height);

/**
 * Resizes an image with nearest-neighbor interpolation (pixel copy), using
 * the same center-aligned mapping as gray_resize_bilinear(). Provided as a
 * reference to compare with bilinear interpolation: it produces blocky
 * results when enlarging.
 */
GrayImage *gray_resize_nearest(const GrayImage *img, int width, int height);

/**
 * Rotates an image by `angle_degrees` (counterclockwise as displayed)
 * around its center, keeping its size. Each output pixel is mapped back
 * into the input by the inverse rotation and sampled with bilinear
 * interpolation; pixels coming from outside the input are set to `fill`.
 * Returns NULL on failure.
 */
GrayImage *gray_rotate_bilinear(const GrayImage *img, double angle_degrees, uint8_t fill);

#endif /* FILTERING_H */
