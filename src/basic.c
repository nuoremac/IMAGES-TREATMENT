/**
 * @file basic.c
 * @brief Basic processing — owner: Ossombe Raoul.
 */
#include "basic.h"

#include <math.h>
#include <string.h>

#define NPIX(img) ((size_t)(img)->width * (size_t)(img)->height)

/* ------------------------------------------------------------------------- */
/* Histogram                                                                 */
/* ------------------------------------------------------------------------- */

void histogram(const GrayImage *img, size_t hist[GRAY_LEVELS])
{
    memset(hist, 0, GRAY_LEVELS * sizeof hist[0]);
    for (size_t i = 0; i < NPIX(img); i++)
        hist[img->data[i]]++;
}

void histogram_normalized(const GrayImage *img, double hist[GRAY_LEVELS])
{
    size_t counts[GRAY_LEVELS];
    histogram(img, counts);
    double n = (double)NPIX(img);
    for (int v = 0; v < GRAY_LEVELS; v++)
        hist[v] = counts[v] / n;
}

void histogram_cumulative(const GrayImage *img, size_t cum[GRAY_LEVELS])
{
    histogram(img, cum);
    for (int v = 1; v < GRAY_LEVELS; v++)
        cum[v] += cum[v - 1];
}

GrayImage *histogram_image(const size_t hist[GRAY_LEVELS], int height)
{
    GrayImage *out = gray_create(GRAY_LEVELS, height);
    if (!out)
        return NULL;
    memset(out->data, 255, NPIX(out)); /* white background */

    size_t max = 0;
    for (int v = 0; v < GRAY_LEVELS; v++)
        if (hist[v] > max)
            max = hist[v];
    if (max == 0)
        return out;

    for (int v = 0; v < GRAY_LEVELS; v++) {
        int bar = (int)((double)hist[v] * height / max + 0.5);
        for (int y = height - bar; y < height; y++) /* bars grow from the bottom */
            gray_set(out, v, y, 0);
    }
    return out;
}

/* ------------------------------------------------------------------------- */
/* Luminance and contrast                                                    */
/* ------------------------------------------------------------------------- */

double luminance(const GrayImage *img)
{
    double sum = 0.0;
    for (size_t i = 0; i < NPIX(img); i++)
        sum += img->data[i];
    return sum / (double)NPIX(img);
}

double contrast(const GrayImage *img)
{
    double mean = luminance(img);
    double sum = 0.0;
    for (size_t i = 0; i < NPIX(img); i++) {
        double d = img->data[i] - mean;
        sum += d * d;
    }
    return sqrt(sum / (double)NPIX(img));
}

void gray_min_max(const GrayImage *img, uint8_t *min, uint8_t *max)
{
    uint8_t lo = 255, hi = 0;
    for (size_t i = 0; i < NPIX(img); i++) {
        uint8_t v = img->data[i];
        if (v < lo) lo = v;
        if (v > hi) hi = v;
    }
    *min = lo;
    *max = hi;
}

double contrast_michelson(const GrayImage *img)
{
    uint8_t min, max;
    gray_min_max(img, &min, &max);
    if (max == 0)
        return 0.0;
    return (double)(max - min) / (double)(max + min);
}

/* ------------------------------------------------------------------------- */
/* Linear transforms                                                         */
/* ------------------------------------------------------------------------- */

GrayImage *apply_lut(const GrayImage *img, const uint8_t lut[GRAY_LEVELS])
{
    GrayImage *out = gray_create(img->width, img->height);
    if (!out)
        return NULL;
    for (size_t i = 0; i < NPIX(img); i++)
        out->data[i] = lut[img->data[i]];
    return out;
}

GrayImage *linear_stretch_saturated(const GrayImage *img, uint8_t smin, uint8_t smax)
{
    if (smin >= smax)
        return NULL;
    uint8_t lut[GRAY_LEVELS];
    /* Multiply before dividing so exact midpoints (e.g. 127.5) round correctly. */
    for (int v = 0; v < GRAY_LEVELS; v++)
        lut[v] = saturate_u8(255.0 * (v - smin) / (smax - smin)); /* < smin -> 0, > smax -> 255 */
    return apply_lut(img, lut);
}

GrayImage *linear_stretch(const GrayImage *img)
{
    uint8_t min, max;
    gray_min_max(img, &min, &max);
    if (min == max) /* uniform image: nothing to stretch */
        return gray_clone(img);
    return linear_stretch_saturated(img, min, max);
}

GrayImage *linear_stretch_percent(const GrayImage *img, double percent)
{
    if (!(percent >= 0.0 && percent < 50.0))
        return NULL;

    size_t hist[GRAY_LEVELS];
    histogram(img, hist);
    size_t cut = (size_t)(percent / 100.0 * (double)NPIX(img));

    /* smin: skip the darkest levels as long as they hold at most `cut` pixels. */
    int smin = 0;
    size_t acc = 0;
    while (smin < GRAY_LEVELS - 1 && acc + hist[smin] <= cut)
        acc += hist[smin++];

    /* smax: same from the brightest levels. */
    int smax = GRAY_LEVELS - 1;
    acc = 0;
    while (smax > 0 && acc + hist[smax] <= cut)
        acc += hist[smax--];

    if (smin >= smax) /* (almost) uniform image */
        return gray_clone(img);
    return linear_stretch_saturated(img, (uint8_t)smin, (uint8_t)smax);
}

GrayImage *linear_transform(const GrayImage *img, double a, double b)
{
    uint8_t lut[GRAY_LEVELS];
    for (int v = 0; v < GRAY_LEVELS; v++)
        lut[v] = saturate_u8(a * v + b);
    return apply_lut(img, lut);
}

/* ------------------------------------------------------------------------- */
/* Histogram equalization                                                    */
/* ------------------------------------------------------------------------- */

GrayImage *histogram_equalize(const GrayImage *img)
{
    size_t cum[GRAY_LEVELS];
    histogram_cumulative(img, cum);

    size_t n = NPIX(img);
    size_t cum_min = 0;
    for (int v = 0; v < GRAY_LEVELS && cum_min == 0; v++)
        cum_min = cum[v];
    if (cum_min == n) /* uniform image */
        return gray_clone(img);

    uint8_t lut[GRAY_LEVELS];
    for (int v = 0; v < GRAY_LEVELS; v++)
        lut[v] = cum[v] < cum_min
                     ? 0
                     : saturate_u8(255.0 * (double)(cum[v] - cum_min) / (double)(n - cum_min));
    return apply_lut(img, lut);
}
