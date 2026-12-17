/**
 * @file segmentation.c
 * @brief Segmentation: thresholding, Otsu's method and K-means clustering.
 */
#include "segmentation.h"

#include <stdlib.h>

#include "basic.h"

static size_t pixel_count(int width, int height)
{
    return (size_t)width * (size_t)height;
}

BinaryImage *gray_threshold(const GrayImage *img, uint8_t t)
{
    if (!img)
        return NULL;
    BinaryImage *out = binary_create(img->width, img->height);
    if (!out)
        return NULL;
    size_t n = pixel_count(img->width, img->height);
    for (size_t i = 0; i < n; i++)
        out->data[i] = img->data[i] >= t;
    return out;
}

LabelImage *gray_multi_threshold(const GrayImage *img,
                                 const uint8_t *thresholds, size_t count)
{
    if (!img || !thresholds || count == 0 || count >= SEG_MAX_CLASSES)
        return NULL;
    for (size_t i = 1; i < count; i++)
        if (thresholds[i] <= thresholds[i - 1])
            return NULL;

    LabelImage *out = label_create(img->width, img->height);
    if (!out)
        return NULL;

    /* Look-up table: gray level -> class. */
    uint32_t lut[GRAY_LEVELS];
    size_t c = 0;
    for (int v = 0; v < GRAY_LEVELS; v++) {
        while (c < count && v >= thresholds[c])
            c++;
        lut[v] = (uint32_t)c;
    }

    size_t n = pixel_count(img->width, img->height);
    for (size_t i = 0; i < n; i++)
        out->data[i] = lut[img->data[i]];
    return out;
}

int gray_otsu_value(const GrayImage *img)
{
    if (!img)
        return -1;

    size_t hist[GRAY_LEVELS];
    histogram(img, hist);

    double total = (double)pixel_count(img->width, img->height);
    double sum = 0.0;
    for (int v = 0; v < GRAY_LEVELS; v++)
        sum += (double)v * (double)hist[v];

    /*
     * Total variance = intra-class + inter-class variance, and the total is
     * constant: maximizing the inter-class variance w0*w1*(m0-m1)^2 is the
     * same as minimizing the intra-class variance, and is cheaper.
     */
    double w0 = 0.0, sum0 = 0.0, best = 0.0;
    int best_t = 0;
    for (int t = 1; t < GRAY_LEVELS; t++) {
        w0 += (double)hist[t - 1];
        sum0 += (double)(t - 1) * (double)hist[t - 1];
        double w1 = total - w0;
        if (w0 == 0.0 || w1 == 0.0)
            continue;
        double diff = sum0 / w0 - (sum - sum0) / w1;
        double between = w0 * w1 * diff * diff;
        if (between > best) {
            best = between;
            best_t = t;
        }
    }
    return best_t;
}

BinaryImage *gray_threshold_otsu(const GrayImage *img, uint8_t *t_out)
{
    int t = gray_otsu_value(img);
    if (t < 0)
        return NULL;
    if (t_out)
        *t_out = (uint8_t)t;
    return gray_threshold(img, (uint8_t)t);
}

LabelImage *gray_kmeans(const GrayImage *img, int k, int max_iter,
                        double *centers)
{
    if (!img || k < 1 || k > SEG_MAX_CLASSES || max_iter < 1)
        return NULL;
    LabelImage *out = label_create(img->width, img->height);
    if (!out)
        return NULL;

    /* All pixels of one gray level share a class: work on the histogram. */
    size_t hist[GRAY_LEVELS];
    histogram(img, hist);
    uint8_t lo, hi;
    gray_min_max(img, &lo, &hi);

    double c[SEG_MAX_CLASSES];
    for (int j = 0; j < k; j++)
        c[j] = lo + (j + 0.5) * (hi - lo) / k;

    int assign[GRAY_LEVELS];
    for (int v = 0; v < GRAY_LEVELS; v++)
        assign[v] = -1;

    for (int it = 0; it < max_iter; it++) {
        int changed = 0;
        for (int v = 0; v < GRAY_LEVELS; v++) {
            if (hist[v] == 0)
                continue;
            int best = 0;
            for (int j = 1; j < k; j++) {
                double d = v - c[j], d_best = v - c[best];
                if (d * d < d_best * d_best)
                    best = j;
            }
            if (assign[v] != best) {
                assign[v] = best;
                changed = 1;
            }
        }
        if (!changed)
            break;

        double sum[SEG_MAX_CLASSES] = {0};
        double num[SEG_MAX_CLASSES] = {0};
        for (int v = 0; v < GRAY_LEVELS; v++) {
            if (hist[v] == 0)
                continue;
            sum[assign[v]] += (double)v * (double)hist[v];
            num[assign[v]] += (double)hist[v];
        }
        for (int j = 0; j < k; j++)
            if (num[j] > 0) /* an empty class keeps its center */
                c[j] = sum[j] / num[j];
    }

    size_t n = pixel_count(img->width, img->height);
    for (size_t i = 0; i < n; i++)
        out->data[i] = (uint32_t)assign[img->data[i]];

    if (centers)
        for (int j = 0; j < k; j++)
            centers[j] = c[j];
    return out;
}

/* Cluster center in RGB space. */
typedef struct {
    double r, g, b;
} Center;

static Center to_center(Rgb p)
{
    Center c = {p.r, p.g, p.b};
    return c;
}

static double distance2(Rgb p, Center c)
{
    double dr = p.r - c.r, dg = p.g - c.g, db = p.b - c.b;
    return dr * dr + dg * dg + db * db;
}

/* Farthest-point initialization. Returns 0 on success, -1 on failure. */
static int init_centers(const RgbImage *img, size_t n, int k, Center *c)
{
    double *nearest = malloc(n * sizeof *nearest);
    if (!nearest)
        return -1;

    size_t first = 0;
    for (size_t i = 1; i < n; i++)
        if (rgb_to_luma(img->data[i]) < rgb_to_luma(img->data[first]))
            first = i;
    c[0] = to_center(img->data[first]);

    for (size_t i = 0; i < n; i++)
        nearest[i] = distance2(img->data[i], c[0]);

    for (int j = 1; j < k; j++) {
        size_t far = 0;
        for (size_t i = 1; i < n; i++)
            if (nearest[i] > nearest[far])
                far = i;
        c[j] = to_center(img->data[far]);
        for (size_t i = 0; i < n; i++) {
            double d = distance2(img->data[i], c[j]);
            if (d < nearest[i])
                nearest[i] = d;
        }
    }
    free(nearest);
    return 0;
}

LabelImage *rgb_kmeans(const RgbImage *img, int k, int max_iter, Rgb *centers)
{
    if (!img || k < 1 || k > SEG_MAX_CLASSES || max_iter < 1)
        return NULL;
    LabelImage *out = label_create(img->width, img->height);
    if (!out)
        return NULL;

    size_t n = pixel_count(img->width, img->height);
    Center c[SEG_MAX_CLASSES];
    if (init_centers(img, n, k, c) != 0) {
        label_free(out);
        return NULL;
    }

    for (int it = 0; it < max_iter; it++) {
        Center sum[SEG_MAX_CLASSES] = {{0, 0, 0}};
        size_t num[SEG_MAX_CLASSES] = {0};
        int changed = 0;

        for (size_t i = 0; i < n; i++) {
            Rgb p = img->data[i];
            int best = 0;
            double d_best = distance2(p, c[0]);
            for (int j = 1; j < k; j++) {
                double d = distance2(p, c[j]);
                if (d < d_best) {
                    d_best = d;
                    best = j;
                }
            }
            if (out->data[i] != (uint32_t)best) {
                out->data[i] = (uint32_t)best;
                changed = 1;
            }
            sum[best].r += p.r;
            sum[best].g += p.g;
            sum[best].b += p.b;
            num[best]++;
        }

        for (int j = 0; j < k; j++) {
            if (num[j] == 0) /* an empty class keeps its center */
                continue;
            c[j].r = sum[j].r / (double)num[j];
            c[j].g = sum[j].g / (double)num[j];
            c[j].b = sum[j].b / (double)num[j];
        }
        /* The first pass must always be followed by the center update. */
        if (!changed && it > 0)
            break;
    }

    if (centers) {
        for (int j = 0; j < k; j++) {
            centers[j].r = saturate_u8(c[j].r);
            centers[j].g = saturate_u8(c[j].g);
            centers[j].b = saturate_u8(c[j].b);
        }
    }
    return out;
}

GrayImage *label_classes_to_gray(const LabelImage *classes, int k)
{
    if (!classes || k < 1 || k > SEG_MAX_CLASSES)
        return NULL;
    GrayImage *out = gray_create(classes->width, classes->height);
    if (!out)
        return NULL;
    size_t n = pixel_count(classes->width, classes->height);
    for (size_t i = 0; i < n; i++) {
        uint32_t c = classes->data[i];
        if (c >= (uint32_t)k)
            out->data[i] = 255;
        else if (k > 1)
            out->data[i] = saturate_u8(255.0 * c / (k - 1));
    }
    return out;
}