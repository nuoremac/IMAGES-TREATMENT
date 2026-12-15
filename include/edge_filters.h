/**
 * @file edge_filters.h
 * @brief First- and second-derivative edge detection filters for 8-bit
 *        grayscale images: Prewitt, Sobel and Laplacian.
 *
 * All functions work on raw row-major buffers (one byte per pixel, pixel
 * (x, y) is stored at index y * width + x), so they can be plugged into any
 * image structure of the project without conversion.
 *
 * Border policy: pixels outside the image are replaced by the nearest border
 * pixel (replicate / clamp-to-edge). A constant image therefore never produces
 * a response, even on its borders.
 *
 * Output policy: the result is an 8-bit "edge strength" image. Values are
 * rounded to the nearest integer and saturated to [0, 255].
 */

#ifndef EDGE_FILTERS_H
#define EDGE_FILTERS_H

#ifdef __cplusplus
extern "C" {
#endif

/** Status codes returned by every filter of this module. */
typedef enum {
    EDGE_OK = 0,            /**< Success. */
    EDGE_ERR_NULL = -1,     /**< A buffer pointer is NULL. */
    EDGE_ERR_SIZE = -2,     /**< width or height is not strictly positive. */
    EDGE_ERR_ALIAS = -3,    /**< src and dst point to the same buffer. */
    EDGE_ERR_PARAM = -4     /**< Invalid parameter value (e.g. connectivity). */
} EdgeStatus;

/**
 * @brief Prewitt gradient magnitude.
 *
 * Convolves the image with the two 3x3 Prewitt kernels
 * @code
 *       Gx                Gy
 *  -1  0 +1          -1 -1 -1
 *  -1  0 +1           0  0  0
 *  -1  0 +1          +1 +1 +1
 * @endcode
 * and stores sqrt(Gx^2 + Gy^2), saturated to 255.
 *
 * @param src    Input grayscale image (width * height bytes).
 * @param dst    Output buffer (width * height bytes), must differ from src.
 * @param width  Image width in pixels (> 0).
 * @param height Image height in pixels (> 0).
 * @return EDGE_OK on success, a negative EdgeStatus otherwise.
 */
EdgeStatus prewitt_filter(const unsigned char *src, unsigned char *dst,
                          int width, int height);

/**
 * @brief Sobel gradient magnitude.
 *
 * Same principle as Prewitt, but the smoothing is weighted (the central
 * row/column has weight 2), which makes the operator less sensitive to noise:
 * @code
 *       Gx                Gy
 *  -1  0 +1          -1 -2 -1
 *  -2  0 +2           0  0  0
 *  -1  0 +1          +1 +2 +1
 * @endcode
 * The output is sqrt(Gx^2 + Gy^2), saturated to 255.
 *
 * @param src    Input grayscale image (width * height bytes).
 * @param dst    Output buffer (width * height bytes), must differ from src.
 * @param width  Image width in pixels (> 0).
 * @param height Image height in pixels (> 0).
 * @return EDGE_OK on success, a negative EdgeStatus otherwise.
 */
EdgeStatus sobel_filter(const unsigned char *src, unsigned char *dst,
                        int width, int height);

/**
 * @brief Laplacian (second derivative) absolute response.
 *
 * Convolves the image with one of the two classic isotropic kernels
 * @code
 *   4-connectivity     8-connectivity
 *    0  1  0            1  1  1
 *    1 -4  1            1 -8  1
 *    0  1  0            1  1  1
 * @endcode
 * and stores |response|, saturated to 255. Because the Laplacian has no
 * preferred direction, it returns a single response instead of (Gx, Gy).
 * It is very sensitive to noise: smooth the image first (e.g. Gaussian
 * blur) to obtain a Laplacian-of-Gaussian detector.
 *
 * @param src          Input grayscale image (width * height bytes).
 * @param dst          Output buffer (width * height bytes), must differ from src.
 * @param width        Image width in pixels (> 0).
 * @param height       Image height in pixels (> 0).
 * @param connectivity 4 or 8: selects the kernel above.
 * @return EDGE_OK on success, a negative EdgeStatus otherwise.
 */
EdgeStatus laplacian_filter(const unsigned char *src, unsigned char *dst,
                            int width, int height, int connectivity);

/**
 * @brief Binary thresholding of an edge-strength image.
 *
 * Writes 255 where src[i] >= threshold and 0 elsewhere. Typically applied
 * to the output of prewitt_filter(), sobel_filter() or laplacian_filter().
 *
 * @param src       Input 8-bit image (width * height bytes).
 * @param dst       Output buffer (width * height bytes); may alias src.
 * @param width     Image width in pixels (> 0).
 * @param height    Image height in pixels (> 0).
 * @param threshold Threshold in [0, 255].
 * @return EDGE_OK on success, a negative EdgeStatus otherwise.
 */
EdgeStatus edge_threshold(const unsigned char *src, unsigned char *dst,
                          int width, int height, int threshold);

/**
 * @brief Human-readable description of a status code.
 * @param status A value returned by one of the filters.
 * @return A constant, never-NULL string.
 */
const char *edge_status_string(EdgeStatus status);

#ifdef __cplusplus
}
#endif

#endif /* EDGE_FILTERS_H */
