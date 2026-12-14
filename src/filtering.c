/**
 * @file filtering.c
 * @brief Interpolation and spatial filtering — owner: Fomethe Maximilien.
 *
 * Implementation notes
 *
 * Border handling relies on index tables rather than on a padded copy of the
 * image. For a neighborhood of radius r along an axis of length n, the table
 * has n + 2r entries and entry t holds border_index(t - r, n, border), i.e.
 * the input index to read when the neighborhood reaches position t - r, or -1
 * when the value is the zero padding of BORDER_CONSTANT. The inner loops are
 * then free of any border test other than that -1 check, and the tables cost
 * O(width + height) memory instead of O(width * height).
 */
#include "filtering.h"

#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define GRAY_LEVELS 256

/* Coordinates passed to the bilinear sampler are clamped to this magnitude
 * before being converted to int, which keeps floor() + 1 well defined. Any
 * pixel that far away is a border pixel anyway. */
#define COORD_LIMIT ((double)(INT_MAX / 4))

/* Snapping tolerance used by the rotation: sources that land within this
 * distance of a pixel center are treated as exactly on it, so that rotations
 * by multiples of 90 degrees reproduce the pixels without rounding noise. */
#define SNAP_EPSILON 1e-9

static size_t npix(int width, int height)
{
    return (size_t)width * (size_t)height;
}

static int valid_kernel_side(int n)
{
    return n > 0 && n % 2 == 1 && n <= KERNEL_MAX_SIZE;
}

/*
 * Index table for a neighborhood of radius r along an axis of length n.
 * See the note at the top of the file. Returns NULL on allocation failure.
 */
static int *border_table(int n, int r, BorderMode border)
{
    size_t len = (size_t)n + 2 * (size_t)r;
    int *table = malloc(len * sizeof *table);
    if (!table)
        return NULL;
    for (size_t t = 0; t < len; t++)
        table[t] = border_index((int)t - r, n, border);
    return table;
}

/* Kernels */

Kernel *kernel_create(int width, int height)
{
    if (!valid_kernel_side(width) || !valid_kernel_side(height))
        return NULL;
    Kernel *k = malloc(sizeof *k);
    if (!k)
        return NULL;
    k->data = calloc(npix(width, height), sizeof *k->data);
    if (!k->data) {
        free(k);
        return NULL;
    }
    k->width = width;
    k->height = height;
    return k;
}

Kernel *kernel_from_array(int width, int height, const double *values)
{
    if (!values)
        return NULL;
    Kernel *k = kernel_create(width, height);
    if (k)
        memcpy(k->data, values, npix(width, height) * sizeof *k->data);
    return k;
}

Kernel *kernel_clone(const Kernel *k)
{
    return k ? kernel_from_array(k->width, k->height, k->data) : NULL;
}

void kernel_free(Kernel *k)
{
    if (!k)
        return;
    free(k->data);
    free(k);
}

double kernel_sum(const Kernel *k)
{
    double sum = 0.0;
    for (size_t i = 0; i < npix(k->width, k->height); i++)
        sum += k->data[i];
    return sum;
}

int kernel_normalize(Kernel *k)
{
    size_t n = npix(k->width, k->height);
    double sum = 0.0, magnitude = 0.0;
    for (size_t i = 0; i < n; i++) {
        sum += k->data[i];
        magnitude += fabs(k->data[i]);
    }
    /* A sum that is tiny relative to the coefficients is a rounding residue
     * of a zero-sum kernel: dividing by it would blow the filter up. */
    if (magnitude == 0.0 || fabs(sum) <= 1e-12 * magnitude)
        return -1;
    for (size_t i = 0; i < n; i++)
        k->data[i] /= sum;
    return 0;
}

Kernel *kernel_flip(const Kernel *k)
{
    Kernel *f = kernel_create(k->width, k->height);
    if (!f)
        return NULL;
    size_t n = npix(k->width, k->height);
    for (size_t i = 0; i < n; i++)
        f->data[i] = k->data[n - 1 - i];
    return f;
}

Kernel *kernel_box(int size)
{
    Kernel *k = kernel_create(size, size);
    if (!k)
        return NULL;
    double w = 1.0 / ((double)size * size);
    for (size_t i = 0; i < npix(size, size); i++)
        k->data[i] = w;
    return k;
}

int gaussian_radius(double sigma)
{
    if (!(sigma > 0.0) || !isfinite(sigma))
        return -1;
    double r = ceil(3.0 * sigma);
    if (2.0 * r + 1.0 > KERNEL_MAX_SIZE)
        return -1;
    return (int)r;
}

int gaussian_weights(double sigma, int radius, double *weights)
{
    if (!(sigma > 0.0) || !isfinite(sigma) || radius < 0 || 2 * (long)radius + 1 > KERNEL_MAX_SIZE)
        return -1;

    double denom = 2.0 * sigma * sigma;
    double sum = 0.0;
    for (int t = -radius; t <= radius; t++) {
        double w = exp(-(double)t * t / denom);
        weights[t + radius] = w;
        sum += w;
    }
    /* sum >= 1 since the central weight is exp(0) = 1. */
    for (int i = 0; i <= 2 * radius; i++)
        weights[i] /= sum;
    return 0;
}

Kernel *kernel_gaussian(double sigma, int size)
{
    if (size == 0) {
        int r = gaussian_radius(sigma);
        if (r < 0)
            return NULL;
        size = 2 * r + 1;
    }
    if (!valid_kernel_side(size))
        return NULL;

    int radius = size / 2;
    double *w = malloc((size_t)size * sizeof *w);
    if (!w)
        return NULL;
    Kernel *k = NULL;
    if (gaussian_weights(sigma, radius, w) == 0 && (k = kernel_create(size, size)) != NULL) {
        /* Outer product of two normalized 1D Gaussians: the sum is 1. */
        for (int j = 0; j < size; j++)
            for (int i = 0; i < size; i++)
                kernel_set(k, i, j, w[j] * w[i]);
    }
    free(w);
    return k;
}

/* Convolution */

FloatImage *float_correlate(const FloatImage *img, const Kernel *k, BorderMode border)
{
    if (!img || !k)
        return NULL;

    const int w = img->width, h = img->height;
    const int kw = k->width, kh = k->height;
    int *xt = border_table(w, kw / 2, border);
    int *yt = border_table(h, kh / 2, border);
    FloatImage *out = (xt && yt) ? float_create(w, h) : NULL;
    if (!out)
        goto done;

    /* R(x, y) = sum K(i, j) I(x + i - cx, y + j - cy): with the tables,
     * column x + i - cx is xt[x + i] and row y + j - cy is yt[y + j]. */
    for (int y = 0; y < h; y++) {
        double *dst = out->data + (size_t)y * w;
        for (int x = 0; x < w; x++) {
            double sum = 0.0;
            for (int j = 0; j < kh; j++) {
                int yi = yt[y + j];
                if (yi < 0)
                    continue;
                const double *src = img->data + (size_t)yi * w;
                const double *krow = k->data + (size_t)j * kw;
                for (int i = 0; i < kw; i++) {
                    int xi = xt[x + i];
                    if (xi >= 0)
                        sum += krow[i] * src[xi];
                }
            }
            dst[x] = sum;
        }
    }

done:
    free(xt);
    free(yt);
    return out;
}

FloatImage *float_convolve(const FloatImage *img, const Kernel *k, BorderMode border)
{
    if (!img || !k)
        return NULL;
    /* Convolution is the correlation with the kernel rotated by 180 degrees:
     * substituting i' = width-1-i in the definition gives exactly that. */
    Kernel *flipped = kernel_flip(k);
    FloatImage *out = flipped ? float_correlate(img, flipped, border) : NULL;
    kernel_free(flipped);
    return out;
}

FloatImage *gray_convolve(const GrayImage *img, const Kernel *k, BorderMode border)
{
    if (!img || !k)
        return NULL;
    FloatImage *f = gray_to_float(img);
    FloatImage *out = f ? float_convolve(f, k, border) : NULL;
    float_free(f);
    return out;
}

GrayImage *gray_convolve_saturate(const GrayImage *img, const Kernel *k, BorderMode border)
{
    FloatImage *f = gray_convolve(img, k, border);
    GrayImage *out = f ? float_to_gray_saturate(f) : NULL;
    float_free(f);
    return out;
}

/*
 * One-dimensional correlation of every row of `src` by w[0 .. len-1]
 * (len odd), written into `dst` of the same size.
 */
static int correlate_rows(const FloatImage *src, FloatImage *dst,
                          const double *w, int len, BorderMode border)
{
    const int width = src->width;
    int *xt = border_table(width, len / 2, border);
    if (!xt)
        return -1;

    for (int y = 0; y < src->height; y++) {
        const double *s = src->data + (size_t)y * width;
        double *d = dst->data + (size_t)y * width;
        for (int x = 0; x < width; x++) {
            double sum = 0.0;
            for (int i = 0; i < len; i++) {
                int xi = xt[x + i];
                if (xi >= 0)
                    sum += w[i] * s[xi];
            }
            d[x] = sum;
        }
    }
    free(xt);
    return 0;
}

/*
 * One-dimensional correlation of every column of `src` by w[0 .. len-1].
 * Whole rows are accumulated at once so that memory is read sequentially.
 */
static int correlate_columns(const FloatImage *src, FloatImage *dst,
                             const double *w, int len, BorderMode border)
{
    const int width = src->width;
    int *yt = border_table(src->height, len / 2, border);
    if (!yt)
        return -1;

    for (int y = 0; y < src->height; y++) {
        double *d = dst->data + (size_t)y * width;
        memset(d, 0, (size_t)width * sizeof *d);
        for (int j = 0; j < len; j++) {
            int yi = yt[y + j];
            if (yi < 0)
                continue;
            const double *s = src->data + (size_t)yi * width;
            for (int x = 0; x < width; x++)
                d[x] += w[j] * s[x];
        }
    }
    free(yt);
    return 0;
}

/* Copies w[0 .. len-1] in reverse order: a 1D convolution is a correlation
 * by the reversed weights. Returns NULL on allocation failure. */
static double *reversed(const double *w, int len)
{
    double *r = malloc((size_t)len * sizeof *r);
    if (r)
        for (int i = 0; i < len; i++)
            r[i] = w[len - 1 - i];
    return r;
}

FloatImage *float_convolve_separable(const FloatImage *img,
                                     const double *row, int row_len,
                                     const double *col, int col_len,
                                     BorderMode border)
{
    if (!img || !row || !col || !valid_kernel_side(row_len) || !valid_kernel_side(col_len))
        return NULL;

    double *rrow = reversed(row, row_len);
    double *rcol = reversed(col, col_len);
    FloatImage *tmp = float_create(img->width, img->height);
    FloatImage *out = float_create(img->width, img->height);
    int ok = rrow && rcol && tmp && out
             && correlate_rows(img, tmp, rrow, row_len, border) == 0
             && correlate_columns(tmp, out, rcol, col_len, border) == 0;

    free(rrow);
    free(rcol);
    float_free(tmp);
    if (!ok) {
        float_free(out);
        return NULL;
    }
    return out;
}

/* Gaussian filter */

FloatImage *float_gaussian_blur(const FloatImage *img, double sigma, BorderMode border)
{
    if (!img)
        return NULL;
    int radius = gaussian_radius(sigma);
    if (radius < 0)
        return NULL;

    int len = 2 * radius + 1;
    double *w = malloc((size_t)len * sizeof *w);
    FloatImage *out = NULL;
    if (w && gaussian_weights(sigma, radius, w) == 0)
        out = float_convolve_separable(img, w, len, w, len, border);
    free(w);
    return out;
}

GrayImage *gray_gaussian_blur(const GrayImage *img, double sigma, BorderMode border)
{
    if (!img)
        return NULL;
    FloatImage *f = gray_to_float(img);
    FloatImage *blurred = f ? float_gaussian_blur(f, sigma, border) : NULL;
    GrayImage *out = blurred ? float_to_gray_saturate(blurred) : NULL;
    float_free(f);
    float_free(blurred);
    return out;
}

/* Median filter */

/* Pixel read through the index tables; the zero padding of BORDER_CONSTANT
 * is encoded as -1 in the tables. */
static inline uint8_t tabled_pixel(const GrayImage *img, const int *xt, const int *yt,
                                   int tx, int ty)
{
    int xi = xt[tx], yi = yt[ty];
    return (xi < 0 || yi < 0) ? 0 : img->data[(size_t)yi * img->width + xi];
}

/*
 * Sliding-window median state. `median` is the current median and `below`
 * the number of window values strictly smaller than it. For a window of n
 * values (n odd), the median is the value m such that
 *     below(m) <= n / 2 < below(m) + hist[m].
 */
typedef struct {
    unsigned hist[GRAY_LEVELS];
    unsigned half;      /* n / 2 */
    unsigned below;
    int median;
} MedianWindow;

static inline void window_add(MedianWindow *mw, uint8_t v)
{
    mw->hist[v]++;
    if (v < mw->median)
        mw->below++;
}

static inline void window_remove(MedianWindow *mw, uint8_t v)
{
    mw->hist[v]--;
    if (v < mw->median)
        mw->below--;
}

/* Moves the median until the invariant above holds again. After sliding the
 * window by one pixel it usually moves by a few gray levels at most. */
static inline void window_settle(MedianWindow *mw)
{
    while (mw->below > mw->half) {
        mw->median--;
        mw->below -= mw->hist[mw->median];
    }
    while (mw->below + mw->hist[mw->median] <= mw->half) {
        mw->below += mw->hist[mw->median];
        mw->median++;
    }
}

GrayImage *gray_median_filter(const GrayImage *img, int size, BorderMode border)
{
    if (!img || !valid_kernel_side(size))
        return NULL;
    if (size == 1)
        return gray_clone(img);

    const int w = img->width, h = img->height;
    const int r = size / 2;
    int *xt = border_table(w, r, border);
    int *yt = border_table(h, r, border);
    GrayImage *out = (xt && yt) ? gray_create(w, h) : NULL;
    if (!out)
        goto done;

    MedianWindow mw;
    mw.half = (unsigned)size * (unsigned)size / 2;

    /* Window centered on (x, y) covers table positions x .. x + size - 1
     * and y .. y + size - 1. */
    for (int y = 0; y < h; y++) {
        memset(mw.hist, 0, sizeof mw.hist);
        mw.median = 0;
        mw.below = 0;
        for (int ty = y; ty < y + size; ty++)
            for (int tx = 0; tx < size; tx++)
                window_add(&mw, tabled_pixel(img, xt, yt, tx, ty));
        window_settle(&mw);
        gray_set(out, 0, y, (uint8_t)mw.median);

        for (int x = 1; x < w; x++) {
            /* Slide right: drop the leftmost column, take in a new one. */
            for (int ty = y; ty < y + size; ty++) {
                window_remove(&mw, tabled_pixel(img, xt, yt, x - 1, ty));
                window_add(&mw, tabled_pixel(img, xt, yt, x + size - 1, ty));
            }
            window_settle(&mw);
            gray_set(out, x, y, (uint8_t)mw.median);
        }
    }

done:
    free(xt);
    free(yt);
    return out;
}

/* Interpolation */

/* The four input pixels surrounding a real position and the fractional
 * offsets (a, b) from the top-left one. An index of -1 stands for the
 * constant outside value. */
typedef struct {
    int x0, x1, y0, y1;
    double a, b;
} BilinearTaps;

static BilinearTaps bilinear_taps(int width, int height, double x, double y, BorderMode border)
{
    assert(isfinite(x) && isfinite(y));
    x = fmax(-COORD_LIMIT, fmin(COORD_LIMIT, x));
    y = fmax(-COORD_LIMIT, fmin(COORD_LIMIT, y));

    double fx = floor(x), fy = floor(y);
    int ix = (int)fx, iy = (int)fy;
    BilinearTaps t;
    t.x0 = border_index(ix, width, border);
    t.x1 = border_index(ix + 1, width, border);
    t.y0 = border_index(iy, height, border);
    t.y1 = border_index(iy + 1, height, border);
    t.a = x - fx;
    t.b = y - fy;
    return t;
}

/* Weighted mean of the four neighbors, written as two horizontal linear
 * interpolations followed by a vertical one (same value as the four-term
 * formula, fewer multiplications, exact when a or b is 0). */
static inline double blend(double v00, double v10, double v01, double v11, double a, double b)
{
    double top = v00 + a * (v10 - v00);
    double bottom = v01 + a * (v11 - v01);
    return top + b * (bottom - top);
}

#define TAP(img, xi, yi, fill) \
    (((xi) < 0 || (yi) < 0) ? (double)(fill) : (double)(img)->data[(size_t)(yi) * (img)->width + (xi)])

static double gray_sample_fill(const GrayImage *img, double x, double y,
                               BorderMode border, double fill)
{
    BilinearTaps t = bilinear_taps(img->width, img->height, x, y, border);
    return blend(TAP(img, t.x0, t.y0, fill), TAP(img, t.x1, t.y0, fill),
                 TAP(img, t.x0, t.y1, fill), TAP(img, t.x1, t.y1, fill), t.a, t.b);
}

double gray_sample_bilinear(const GrayImage *img, double x, double y, BorderMode border)
{
    return gray_sample_fill(img, x, y, border, 0.0);
}

double float_sample_bilinear(const FloatImage *img, double x, double y, BorderMode border)
{
    BilinearTaps t = bilinear_taps(img->width, img->height, x, y, border);
    return blend(TAP(img, t.x0, t.y0, 0.0), TAP(img, t.x1, t.y0, 0.0),
                 TAP(img, t.x0, t.y1, 0.0), TAP(img, t.x1, t.y1, 0.0), t.a, t.b);
}

#undef TAP

/* Center-aligned source coordinate of output index u when an axis of
 * length n_in is resampled to n_out samples. */
static inline double source_coord(int u, int n_in, int n_out)
{
    return (u + 0.5) * ((double)n_in / n_out) - 0.5;
}

GrayImage *gray_resize_bilinear(const GrayImage *img, int width, int height)
{
    if (!img)
        return NULL;
    GrayImage *out = gray_create(width, height);
    if (!out)
        return NULL;
    for (int v = 0; v < height; v++) {
        double y = source_coord(v, img->height, height);
        for (int u = 0; u < width; u++) {
            double x = source_coord(u, img->width, width);
            gray_set(out, u, v, saturate_u8(gray_sample_bilinear(img, x, y, BORDER_REPLICATE)));
        }
    }
    return out;
}

FloatImage *float_resize_bilinear(const FloatImage *img, int width, int height)
{
    if (!img)
        return NULL;
    FloatImage *out = float_create(width, height);
    if (!out)
        return NULL;
    for (int v = 0; v < height; v++) {
        double y = source_coord(v, img->height, height);
        for (int u = 0; u < width; u++) {
            double x = source_coord(u, img->width, width);
            float_set(out, u, v, float_sample_bilinear(img, x, y, BORDER_REPLICATE));
        }
    }
    return out;
}

GrayImage *gray_resize_nearest(const GrayImage *img, int width, int height)
{
    if (!img)
        return NULL;
    GrayImage *out = gray_create(width, height);
    if (!out)
        return NULL;

    /* Nearest center: round(source_coord) = floor((u + 0.5) * n_in / n_out),
     * which is never negative, so the cast truncates correctly. */
    double sx = (double)img->width / width;
    double sy = (double)img->height / height;
    for (int v = 0; v < height; v++) {
        int ys = (int)((v + 0.5) * sy);
        if (ys > img->height - 1)
            ys = img->height - 1;
        for (int u = 0; u < width; u++) {
            int xs = (int)((u + 0.5) * sx);
            if (xs > img->width - 1)
                xs = img->width - 1;
            gray_set(out, u, v, gray_get(img, xs, ys));
        }
    }
    return out;
}

static inline double snap(double v)
{
    double r = nearbyint(v);
    return fabs(v - r) < SNAP_EPSILON ? r : v;
}

GrayImage *gray_rotate_bilinear(const GrayImage *img, double angle_degrees, uint8_t fill)
{
    if (!img || !isfinite(angle_degrees))
        return NULL;
    GrayImage *out = gray_create(img->width, img->height);
    if (!out)
        return NULL;

    const double pi = 3.14159265358979323846;
    const double theta = angle_degrees * pi / 180.0;
    const double c = cos(theta), s = sin(theta);
    const double cx = (img->width - 1) / 2.0;
    const double cy = (img->height - 1) / 2.0;

    /* With y pointing down, a counterclockwise rotation by theta maps
     * (dx, dy) to (c dx + s dy, -s dx + c dy). Each output pixel is fetched
     * from the inverse rotation of its offset to the center. */
    for (int v = 0; v < img->height; v++) {
        double dy = v - cy;
        for (int u = 0; u < img->width; u++) {
            double dx = u - cx;
            double x = snap(cx + c * dx - s * dy);
            double y = snap(cy + s * dx + c * dy);
            double value = gray_sample_fill(img, x, y, BORDER_CONSTANT, fill);
            gray_set(out, u, v, saturate_u8(value));
        }
    }
    return out;
}
