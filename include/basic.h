/**
 * @file basic.h
 * @brief Basic processing — owner: Ossombe Raoul.
 *
 * Features:
 *   - image histogram (plain, normalized, cumulative, and a drawing of it);
 *   - luminance and contrast;
 *   - linear transform without saturation (full-range stretch) and with
 *     saturation (stretch of [smin, smax], values outside are clipped);
 *   - histogram equalization.
 *
 * All functions working on pixel values go through a look-up table (LUT) of
 * 256 entries: out = lut[in]. See apply_lut().
 */
#ifndef BASIC_H
#define BASIC_H

#include <stddef.h>
#include <stdint.h>

#include "image.h"

/** Number of gray levels in a GrayImage (0..255). */
#define GRAY_LEVELS 256

/* ------------------------------------------------------------------------- */
/* Histogram                                                                 */
/* ------------------------------------------------------------------------- */

/** hist[v] = number of pixels whose value is v. */
void histogram(const GrayImage *img, size_t hist[GRAY_LEVELS]);

/** hist[v] = proportion of pixels whose value is v (the values sum to 1). */
void histogram_normalized(const GrayImage *img, double hist[GRAY_LEVELS]);

/** cum[v] = number of pixels whose value is <= v (cum[255] = number of pixels). */
void histogram_cumulative(const GrayImage *img, size_t cum[GRAY_LEVELS]);

/**
 * Draws a histogram as an image: 256 columns (one per gray level) and `height`
 * rows, black bars on a white background, scaled so the tallest bar fills the
 * height. Returns NULL if height <= 0 or on allocation failure.
 */
GrayImage *histogram_image(const size_t hist[GRAY_LEVELS], int height);

/* ------------------------------------------------------------------------- */
/* Luminance and contrast                                                    */
/* ------------------------------------------------------------------------- */

/** Luminance (brightness): mean gray level, 1/N * sum of I(x, y). */
double luminance(const GrayImage *img);

/**
 * Contrast as the standard deviation of the gray levels:
 * sqrt( 1/N * sum of (I(x, y) - luminance)^2 ). 0 for a uniform image.
 */
double contrast(const GrayImage *img);

/**
 * Michelson contrast: (max - min) / (max + min), between 0 and 1.
 * 0 for a uniform image (and for a fully black image).
 */
double contrast_michelson(const GrayImage *img);

/** Smallest and largest gray level of the image. */
void gray_min_max(const GrayImage *img, uint8_t *min, uint8_t *max);

/* ------------------------------------------------------------------------- */
/* Linear transforms                                                         */
/* ------------------------------------------------------------------------- */

/** Applies a look-up table: out(x, y) = lut[in(x, y)]. */
GrayImage *apply_lut(const GrayImage *img, const uint8_t lut[GRAY_LEVELS]);

/**
 * Linear transform WITHOUT saturation: stretches [min, max] of the image to
 * [0, 255]:  out = 255 * (in - min) / (max - min).
 * No value is clipped, since min and max are the image's own extremes.
 * A uniform image is returned unchanged (copy).
 */
GrayImage *linear_stretch(const GrayImage *img);

/**
 * Linear transform WITH saturation: stretches [smin, smax] to [0, 255]:
 *   out = 0                                  if in <= smin
 *   out = 255 * (in - smin) / (smax - smin)  if smin < in < smax
 *   out = 255                                if in >= smax
 * Choosing smin > min or smax < max increases the contrast more, at the cost
 * of clipping the darkest / brightest pixels.
 * Returns NULL if smin >= smax.
 */
GrayImage *linear_stretch_saturated(const GrayImage *img, uint8_t smin, uint8_t smax);

/**
 * Linear transform with saturation where smin and smax are chosen from the
 * histogram so that about `percent` % of the pixels are clipped to black and
 * `percent` % to white (typical values: 1 to 5). percent = 0 gives the same
 * result as linear_stretch(). Returns NULL if percent is not in [0, 50).
 */
GrayImage *linear_stretch_percent(const GrayImage *img, double percent);

/**
 * General linear transform out = a * in + b, with saturation to [0, 255].
 * Example: a = 1, b = 40 brightens; a = 1.5, b = -64 increases contrast;
 * a = -1, b = 255 gives the negative.
 */
GrayImage *linear_transform(const GrayImage *img, double a, double b);

/* ------------------------------------------------------------------------- */
/* Histogram equalization                                                    */
/* ------------------------------------------------------------------------- */

/**
 * Histogram equalization: spreads the gray levels so that the cumulative
 * histogram becomes (nearly) linear.
 *   out = round( 255 * (cum[in] - cum_min) / (N - cum_min) )
 * where cum is the cumulative histogram, N the number of pixels and cum_min
 * the first non-zero value of cum (so the darkest level present maps to 0
 * and the brightest to 255). A uniform image is returned unchanged (copy).
 */
GrayImage *histogram_equalize(const GrayImage *img);

#endif /* BASIC_H */
