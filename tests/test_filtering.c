/**
 * @file test_filtering.c
 * @brief Tests for kernels, convolution, Gaussian and median filters, and
 *        bilinear interpolation.
 */
#include "filtering.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>

/* Builds a w x h grayscale image from values given row by row. */
static GrayImage *make_gray(int w, int h, const uint8_t *values)
{
    GrayImage *img = gray_create(w, h);
    memcpy(img->data, values, (size_t)w * h);
    return img;
}

/* Builds a w x h real image from values given row by row. */
static FloatImage *make_float(int w, int h, const double *values)
{
    FloatImage *img = float_create(w, h);
    memcpy(img->data, values, (size_t)w * h * sizeof *values);
    return img;
}

/* Deterministic pseudo-random image (linear congruential generator), so that
 * a failing test always fails the same way. */
static GrayImage *random_gray(int w, int h, unsigned seed)
{
    GrayImage *img = gray_create(w, h);
    for (int i = 0; i < w * h; i++) {
        seed = seed * 1103515245u + 12345u;
        img->data[i] = (uint8_t)(seed >> 16);
    }
    return img;
}

static int same_gray(const GrayImage *a, const GrayImage *b)
{
    return a->width == b->width && a->height == b->height
           && memcmp(a->data, b->data, (size_t)a->width * a->height) == 0;
}

static double max_abs_diff(const FloatImage *a, const FloatImage *b)
{
    double m = 0.0;
    for (int i = 0; i < a->width * a->height; i++) {
        double d = fabs(a->data[i] - b->data[i]);
        if (d > m)
            m = d;
    }
    return m;
}

/* Kernels */

static void test_kernel_create_rejects_invalid_sizes(void)
{
    CHECK(kernel_create(2, 3) == NULL);
    CHECK(kernel_create(3, 4) == NULL);
    CHECK(kernel_create(0, 1) == NULL);
    CHECK(kernel_create(-3, 3) == NULL);
    CHECK(kernel_create(KERNEL_MAX_SIZE + 2, 1) == NULL);

    Kernel *k = kernel_create(5, 3);
    CHECK(k != NULL);
    CHECK_EQ_INT(k->width, 5);
    CHECK_EQ_INT(k->height, 3);
    CHECK_NEAR(kernel_sum(k), 0.0, 0.0);
    kernel_free(k);
    kernel_free(NULL);
}

static void test_kernel_normalize(void)
{
    const double v[] = {1, 2, 1, 2, 4, 2, 1, 2, 1};
    Kernel *k = kernel_from_array(3, 3, v);
    CHECK_EQ_INT(kernel_normalize(k), 0);
    CHECK_NEAR(kernel_sum(k), 1.0, 1e-12);
    CHECK_NEAR(kernel_get(k, 1, 1), 4.0 / 16.0, 1e-12);

    /* A derivative kernel sums to zero and must be left untouched. */
    const double d[] = {-1, 0, 1};
    Kernel *deriv = kernel_from_array(3, 1, d);
    CHECK_EQ_INT(kernel_normalize(deriv), -1);
    CHECK_NEAR(kernel_get(deriv, 2, 0), 1.0, 0.0);

    kernel_free(k);
    kernel_free(deriv);
}

static void test_kernel_flip(void)
{
    const double v[] = {1, 2, 3, 4, 5, 6};
    Kernel *k = kernel_from_array(3, 1, v);
    Kernel *f = kernel_flip(k);
    CHECK_NEAR(kernel_get(f, 0, 0), 3.0, 0.0);
    CHECK_NEAR(kernel_get(f, 2, 0), 1.0, 0.0);
    kernel_free(k);
    kernel_free(f);
}

static void test_kernel_box(void)
{
    Kernel *k = kernel_box(5);
    CHECK_EQ_INT(k->width, 5);
    CHECK_NEAR(kernel_get(k, 0, 4), 1.0 / 25.0, 1e-15);
    CHECK_NEAR(kernel_sum(k), 1.0, 1e-12);
    CHECK(kernel_box(4) == NULL);
    kernel_free(k);
}

static void test_gaussian_kernel_properties(void)
{
    CHECK_EQ_INT(gaussian_radius(1.0), 3);
    CHECK_EQ_INT(gaussian_radius(1.2), 4);
    CHECK_EQ_INT(gaussian_radius(0.0), -1);
    CHECK_EQ_INT(gaussian_radius(-1.0), -1);
    CHECK_EQ_INT(gaussian_radius(1e6), -1);

    Kernel *k = kernel_gaussian(1.5, 0);
    CHECK(k != NULL);
    CHECK_EQ_INT(k->width, 2 * 5 + 1);
    CHECK_NEAR(kernel_sum(k), 1.0, 1e-12);

    /* Peak at the center, symmetric, decreasing away from the center. */
    int c = k->width / 2;
    for (int j = 0; j < k->height; j++)
        for (int i = 0; i < k->width; i++) {
            CHECK(kernel_get(k, i, j) <= kernel_get(k, c, c));
            CHECK_NEAR(kernel_get(k, i, j), kernel_get(k, k->width - 1 - i, j), 1e-15);
            CHECK_NEAR(kernel_get(k, i, j), kernel_get(k, j, i), 1e-15);
        }
    CHECK(kernel_get(k, c + 1, c) < kernel_get(k, c, c));

    /* Ratio between neighbors follows exp(-t^2 / 2 sigma^2). */
    CHECK_NEAR(kernel_get(k, c + 1, c) / kernel_get(k, c, c), exp(-1.0 / (2 * 1.5 * 1.5)), 1e-12);

    CHECK(kernel_gaussian(1.0, 4) == NULL);
    CHECK(kernel_gaussian(0.0, 3) == NULL);
    kernel_free(k);
}

static void test_gaussian_weights_sum_to_one(void)
{
    double w[7];
    CHECK_EQ_INT(gaussian_weights(1.0, 3, w), 0);
    double sum = 0.0;
    for (int i = 0; i < 7; i++)
        sum += w[i];
    CHECK_NEAR(sum, 1.0, 1e-12);
    CHECK_NEAR(w[0], w[6], 1e-15);
    CHECK_EQ_INT(gaussian_weights(1.0, -1, w), -1);
}

/* Convolution */

static void test_convolve_identity_kernel(void)
{
    GrayImage *img = random_gray(7, 5, 1);
    Kernel *k = kernel_create(3, 3);
    kernel_set(k, 1, 1, 1.0);
    for (BorderMode m = BORDER_CONSTANT; m <= BORDER_WRAP; m++) {
        GrayImage *out = gray_convolve_saturate(img, k, m);
        CHECK(same_gray(img, out));
        gray_free(out);
    }
    kernel_free(k);
    gray_free(img);
}

/* Convolution rotates the kernel, correlation does not: with a single 1 on
 * the right of the center, correlation reads the right neighbor while
 * convolution reads the left one. */
static void test_convolve_vs_correlate_orientation(void)
{
    const double row[] = {10, 20, 30, 40, 50};
    FloatImage *img = make_float(5, 1, row);
    const double kv[] = {0, 0, 1};
    Kernel *k = kernel_from_array(3, 1, kv);

    FloatImage *conv = float_convolve(img, k, BORDER_REPLICATE);
    FloatImage *corr = float_correlate(img, k, BORDER_REPLICATE);
    CHECK_NEAR(float_get(conv, 2, 0), 20.0, 0.0);
    CHECK_NEAR(float_get(corr, 2, 0), 40.0, 0.0);
    CHECK_NEAR(float_get(conv, 0, 0), 10.0, 0.0);  /* replicated left border */
    CHECK_NEAR(float_get(corr, 4, 0), 50.0, 0.0);  /* replicated right border */

    float_free(conv);
    float_free(corr);
    float_free(img);
    kernel_free(k);
}

/* Hand-computed 3x3 example: the mean of the neighborhood of the center is
 * (30+10+20+10+250+20+25+10+30) / 9 = 405 / 9 = 45. */
static void test_mean_filter_reference_value(void)
{
    const uint8_t v[] = {30, 10, 20, 10, 250, 20, 25, 10, 30};
    GrayImage *img = make_gray(3, 3, v);
    Kernel *box = kernel_box(3);
    FloatImage *out = gray_convolve(img, box, BORDER_REPLICATE);
    CHECK_NEAR(float_get(out, 1, 1), 45.0, 1e-12);
    float_free(out);
    kernel_free(box);
    gray_free(img);
}

/* Zero padding at a corner: only the 4 pixels inside contribute to the 3x3
 * sum around (0, 0). */
static void test_convolve_zero_padding(void)
{
    const double v[] = {1, 2, 3, 4, 5, 6, 7, 8, 9};
    FloatImage *img = make_float(3, 3, v);
    Kernel *ones = kernel_create(3, 3);
    for (int i = 0; i < 9; i++)
        ones->data[i] = 1.0;

    FloatImage *zero = float_convolve(img, ones, BORDER_CONSTANT);
    CHECK_NEAR(float_get(zero, 0, 0), 1 + 2 + 4 + 5, 0.0);
    CHECK_NEAR(float_get(zero, 1, 1), 45.0, 0.0);
    CHECK_NEAR(float_get(zero, 2, 2), 5 + 6 + 8 + 9, 0.0);

    /* Mirror: column -1 is column 0 and row -1 is row 0. */
    FloatImage *mirror = float_convolve(img, ones, BORDER_MIRROR);
    CHECK_NEAR(float_get(mirror, 0, 0), 1 + 1 + 2 + 1 + 1 + 2 + 4 + 4 + 5, 0.0);

    float_free(zero);
    float_free(mirror);
    float_free(img);
    kernel_free(ones);
}

/* The Laplacian of an affine image is zero: tests negative coefficients and
 * a result kept in real values. */
static void test_convolve_laplacian_of_ramp(void)
{
    FloatImage *img = float_create(6, 5);
    for (int y = 0; y < 5; y++)
        for (int x = 0; x < 6; x++)
            float_set(img, x, y, 3.0 * x - 2.0 * y + 7.0);
    const double lap[] = {0, 1, 0, 1, -4, 1, 0, 1, 0};
    Kernel *k = kernel_from_array(3, 3, lap);
    FloatImage *out = float_convolve(img, k, BORDER_CONSTANT);
    for (int y = 1; y < 4; y++)
        for (int x = 1; x < 5; x++)
            CHECK_NEAR(float_get(out, x, y), 0.0, 1e-12);
    float_free(out);
    float_free(img);
    kernel_free(k);
}

static void test_convolve_kernel_larger_than_image(void)
{
    FloatImage *img = float_create(2, 2);
    for (int i = 0; i < 4; i++)
        img->data[i] = 8.0;
    Kernel *box = kernel_box(7);
    FloatImage *out = float_convolve(img, box, BORDER_WRAP);
    for (int i = 0; i < 4; i++)
        CHECK_NEAR(out->data[i], 8.0, 1e-12);
    float_free(out);
    float_free(img);
    kernel_free(box);
}

/* Separable convolution must match the full 2D convolution by the outer
 * product, for a non-symmetric kernel and every border mode. */
static void test_separable_matches_full_convolution(void)
{
    GrayImage *g = random_gray(13, 9, 42);
    FloatImage *img = gray_to_float(g);
    const double row[] = {1, -2, 5};
    const double col[] = {0.5, 3, -1, 2, 0.25};
    Kernel *k = kernel_create(3, 5);
    for (int j = 0; j < 5; j++)
        for (int i = 0; i < 3; i++)
            kernel_set(k, i, j, col[j] * row[i]);

    for (BorderMode m = BORDER_CONSTANT; m <= BORDER_WRAP; m++) {
        FloatImage *full = float_convolve(img, k, m);
        FloatImage *sep = float_convolve_separable(img, row, 3, col, 5, m);
        CHECK(full && sep);
        CHECK_NEAR(max_abs_diff(full, sep), 0.0, 1e-9);
        float_free(full);
        float_free(sep);
    }
    CHECK(float_convolve_separable(img, row, 2, col, 5, BORDER_REPLICATE) == NULL);

    kernel_free(k);
    float_free(img);
    gray_free(g);
}

/* Gaussian filter */

static void test_gaussian_blur_preserves_constant_image(void)
{
    GrayImage *img = gray_create(9, 7);
    memset(img->data, 137, 9 * 7);
    for (BorderMode m = BORDER_REPLICATE; m <= BORDER_WRAP; m++) {
        GrayImage *out = gray_gaussian_blur(img, 2.0, m);
        CHECK(same_gray(img, out));
        gray_free(out);
    }
    CHECK(gray_gaussian_blur(img, 0.0, BORDER_REPLICATE) == NULL);
    gray_free(img);
}

/* The response to a unit impulse is the kernel itself. */
static void test_gaussian_impulse_response(void)
{
    const double sigma = 1.3;
    FloatImage *img = float_create(21, 21);
    float_set(img, 10, 10, 1.0);
    FloatImage *out = float_gaussian_blur(img, sigma, BORDER_CONSTANT);
    Kernel *k = kernel_gaussian(sigma, 0);
    int c = k->width / 2;
    for (int j = 0; j < k->height; j++)
        for (int i = 0; i < k->width; i++)
            CHECK_NEAR(float_get(out, 10 + i - c, 10 + j - c), kernel_get(k, i, j), 1e-14);
    CHECK_NEAR(float_get(out, 0, 0), 0.0, 0.0);

    double total = 0.0;
    for (int i = 0; i < 21 * 21; i++)
        total += out->data[i];
    CHECK_NEAR(total, 1.0, 1e-12);

    kernel_free(k);
    float_free(out);
    float_free(img);
}

static void test_gaussian_blur_reduces_variance(void)
{
    GrayImage *img = random_gray(32, 32, 7);
    GrayImage *out = gray_gaussian_blur(img, 1.5, BORDER_MIRROR);
    double m_in = 0, m_out = 0, v_in = 0, v_out = 0;
    for (int i = 0; i < 32 * 32; i++) {
        m_in += img->data[i];
        m_out += out->data[i];
    }
    m_in /= 1024;
    m_out /= 1024;
    for (int i = 0; i < 32 * 32; i++) {
        v_in += (img->data[i] - m_in) * (img->data[i] - m_in);
        v_out += (out->data[i] - m_out) * (out->data[i] - m_out);
    }
    CHECK(v_out < v_in / 4);
    CHECK_NEAR(m_out, m_in, 2.0);
    gray_free(out);
    gray_free(img);
}

/* Median filter */

/* Reference median by sorting each window (counting sort over 0..255). */
static GrayImage *median_brute_force(const GrayImage *img, int size, BorderMode m)
{
    GrayImage *out = gray_create(img->width, img->height);
    int r = size / 2;
    for (int y = 0; y < img->height; y++)
        for (int x = 0; x < img->width; x++) {
            int count[256] = {0};
            for (int dy = -r; dy <= r; dy++)
                for (int dx = -r; dx <= r; dx++)
                    count[gray_get_border(img, x + dx, y + dy, m, 0)]++;
            int rank = size * size / 2, v = 0;
            while (rank >= count[v]) {
                rank -= count[v];
                v++;
            }
            gray_set(out, x, y, (uint8_t)v);
        }
    return out;
}

/* Hand-computed example: sorted neighborhood
 * 10 10 10 20 20 25 30 30 250 -> median 20 (the outlier 250 disappears). */
static void test_median_reference_value(void)
{
    const uint8_t v[] = {30, 10, 20, 10, 250, 20, 25, 10, 30};
    GrayImage *img = make_gray(3, 3, v);
    GrayImage *out = gray_median_filter(img, 3, BORDER_REPLICATE);
    CHECK_EQ_INT(gray_get(out, 1, 1), 20);
    gray_free(out);
    gray_free(img);
}

static void test_median_removes_impulse_noise(void)
{
    GrayImage *img = gray_create(8, 8);
    memset(img->data, 100, 64);
    gray_set(img, 3, 3, 255);
    gray_set(img, 6, 1, 0);
    gray_set(img, 0, 0, 255);
    GrayImage *out = gray_median_filter(img, 3, BORDER_REPLICATE);
    for (int i = 0; i < 64; i++)
        CHECK_EQ_INT(out->data[i], 100);
    gray_free(out);
    gray_free(img);
}

/* A median keeps a sharp step edge exactly where a mean would blur it. */
static void test_median_preserves_step_edge(void)
{
    GrayImage *img = gray_create(10, 6);
    for (int y = 0; y < 6; y++)
        for (int x = 0; x < 10; x++)
            gray_set(img, x, y, x < 5 ? 20 : 220);
    GrayImage *out = gray_median_filter(img, 5, BORDER_REPLICATE);
    CHECK(same_gray(img, out));
    gray_free(out);
    gray_free(img);
}

static void test_median_matches_brute_force(void)
{
    GrayImage *img = random_gray(23, 17, 2026);
    const int sizes[] = {3, 5, 7, 9};
    for (int s = 0; s < 4; s++)
        for (BorderMode m = BORDER_CONSTANT; m <= BORDER_WRAP; m++) {
            GrayImage *fast = gray_median_filter(img, sizes[s], m);
            GrayImage *ref = median_brute_force(img, sizes[s], m);
            CHECK(same_gray(fast, ref));
            gray_free(fast);
            gray_free(ref);
        }
    gray_free(img);
}

static void test_median_invalid_and_trivial_sizes(void)
{
    GrayImage *img = random_gray(5, 4, 3);
    CHECK(gray_median_filter(img, 4, BORDER_REPLICATE) == NULL);
    CHECK(gray_median_filter(img, 0, BORDER_REPLICATE) == NULL);
    GrayImage *same = gray_median_filter(img, 1, BORDER_REPLICATE);
    CHECK(same_gray(img, same));
    gray_free(same);
    gray_free(img);
}

/* Interpolation */

static void test_bilinear_exact_on_pixel_centers(void)
{
    GrayImage *img = random_gray(6, 4, 11);
    for (int y = 0; y < 4; y++)
        for (int x = 0; x < 6; x++)
            CHECK_NEAR(gray_sample_bilinear(img, x, y, BORDER_REPLICATE), gray_get(img, x, y), 0.0);
    gray_free(img);
}

static void test_bilinear_between_pixels(void)
{
    const uint8_t v[] = {10, 30, 50, 90};
    GrayImage *img = make_gray(2, 2, v);
    CHECK_NEAR(gray_sample_bilinear(img, 0.5, 0.0, BORDER_REPLICATE), 20.0, 1e-12);
    CHECK_NEAR(gray_sample_bilinear(img, 0.0, 0.5, BORDER_REPLICATE), 30.0, 1e-12);
    CHECK_NEAR(gray_sample_bilinear(img, 0.5, 0.5, BORDER_REPLICATE), 45.0, 1e-12);
    /* a = 0.25, b = 0.75: 0.1875*10 + 0.0625*30 + 0.5625*50 + 0.1875*90 */
    CHECK_NEAR(gray_sample_bilinear(img, 0.25, 0.75, BORDER_REPLICATE), 48.75, 1e-12);

    /* Outside the image. */
    CHECK_NEAR(gray_sample_bilinear(img, -0.5, 0.0, BORDER_REPLICATE), 10.0, 1e-12);
    CHECK_NEAR(gray_sample_bilinear(img, -0.5, 0.0, BORDER_CONSTANT), 5.0, 1e-12);
    CHECK_NEAR(gray_sample_bilinear(img, 1.5, 1.0, BORDER_WRAP), 70.0, 1e-12);
    gray_free(img);
}

/* Bilinear interpolation reproduces affine functions exactly. */
static void test_bilinear_reproduces_affine_function(void)
{
    FloatImage *img = float_create(8, 6);
    for (int y = 0; y < 6; y++)
        for (int x = 0; x < 8; x++)
            float_set(img, x, y, 2.5 * x - 1.5 * y + 4.0);
    for (double y = 0.0; y <= 5.0; y += 0.37)
        for (double x = 0.0; x <= 7.0; x += 0.29)
            CHECK_NEAR(float_sample_bilinear(img, x, y, BORDER_REPLICATE), 2.5 * x - 1.5 * y + 4.0, 1e-12);
    float_free(img);
}

static void test_resize_same_size_is_identity(void)
{
    GrayImage *img = random_gray(9, 7, 5);
    GrayImage *bil = gray_resize_bilinear(img, 9, 7);
    GrayImage *nn = gray_resize_nearest(img, 9, 7);
    CHECK(same_gray(img, bil));
    CHECK(same_gray(img, nn));
    CHECK(gray_resize_bilinear(img, 0, 7) == NULL);
    CHECK(gray_resize_nearest(img, 9, -1) == NULL);
    gray_free(bil);
    gray_free(nn);
    gray_free(img);
}

/* Enlarging a 2-pixel row by 2 with centered pixels: the input centers sit at
 * output positions 0.5 and 2.5, so the output is 10, 10, 20, 30, 30 ... */
static void test_resize_bilinear_known_values(void)
{
    const uint8_t v[] = {10, 30};
    GrayImage *img = make_gray(2, 1, v);
    GrayImage *up = gray_resize_bilinear(img, 4, 1);
    CHECK_EQ_INT(gray_get(up, 0, 0), 10);  /* x = -0.25, replicated */
    CHECK_EQ_INT(gray_get(up, 1, 0), 15);  /* x = 0.25 */
    CHECK_EQ_INT(gray_get(up, 2, 0), 25);  /* x = 0.75 */
    CHECK_EQ_INT(gray_get(up, 3, 0), 30);  /* x = 1.25, replicated */

    GrayImage *nn = gray_resize_nearest(img, 4, 1);
    const uint8_t expected_nn[] = {10, 10, 30, 30};
    for (int x = 0; x < 4; x++)
        CHECK_EQ_INT(gray_get(nn, x, 0), expected_nn[x]);

    gray_free(up);
    gray_free(nn);
    gray_free(img);
}

static void test_resize_downscale_by_two_averages_pairs(void)
{
    /* Halving samples exactly between two input pixels (x = 2u + 0.5). */
    const uint8_t v[] = {0, 100, 200, 40, 0, 100, 200, 40};
    GrayImage *img = make_gray(4, 2, v);
    GrayImage *half = gray_resize_bilinear(img, 2, 1);
    CHECK_EQ_INT(gray_get(half, 0, 0), 50);
    CHECK_EQ_INT(gray_get(half, 1, 0), 120);
    gray_free(half);
    gray_free(img);
}

static void test_float_resize_keeps_constant(void)
{
    FloatImage *img = float_create(3, 5);
    for (int i = 0; i < 15; i++)
        img->data[i] = -12.5;
    FloatImage *big = float_resize_bilinear(img, 11, 4);
    for (int i = 0; i < 44; i++)
        CHECK_NEAR(big->data[i], -12.5, 1e-12);
    float_free(big);
    float_free(img);
}

static void test_rotate_zero_and_full_turn(void)
{
    GrayImage *img = random_gray(9, 6, 77);
    GrayImage *r0 = gray_rotate_bilinear(img, 0.0, 0);
    GrayImage *r360 = gray_rotate_bilinear(img, 360.0, 0);
    CHECK(same_gray(img, r0));
    CHECK(same_gray(img, r360));
    gray_free(r0);
    gray_free(r360);
    gray_free(img);
}

/* On a square image, a 90-degree counterclockwise rotation sends input
 * pixel (x, y) to output (y, n-1-x). */
static void test_rotate_quarter_turn(void)
{
    const int n = 5;
    GrayImage *img = random_gray(n, n, 99);
    GrayImage *rot = gray_rotate_bilinear(img, 90.0, 0);
    for (int y = 0; y < n; y++)
        for (int x = 0; x < n; x++)
            CHECK_EQ_INT(gray_get(rot, y, n - 1 - x), gray_get(img, x, y));

    GrayImage *back = gray_rotate_bilinear(rot, -90.0, 0);
    CHECK(same_gray(img, back));
    gray_free(back);
    gray_free(rot);
    gray_free(img);
}

static void test_rotate_fills_outside(void)
{
    GrayImage *img = gray_create(10, 4);
    memset(img->data, 50, 40);
    GrayImage *rot = gray_rotate_bilinear(img, 90.0, 200);
    /* The 10x4 band becomes a 4x10 band: the left and right ends of the
     * output come from outside the input. */
    CHECK_EQ_INT(gray_get(rot, 0, 0), 200);
    CHECK_EQ_INT(gray_get(rot, 9, 3), 200);
    CHECK_EQ_INT(gray_get(rot, 5, 1), 50);
    gray_free(rot);
    gray_free(img);
}

int main(void)
{
    RUN_TEST(test_kernel_create_rejects_invalid_sizes);
    RUN_TEST(test_kernel_normalize);
    RUN_TEST(test_kernel_flip);
    RUN_TEST(test_kernel_box);
    RUN_TEST(test_gaussian_kernel_properties);
    RUN_TEST(test_gaussian_weights_sum_to_one);

    RUN_TEST(test_convolve_identity_kernel);
    RUN_TEST(test_convolve_vs_correlate_orientation);
    RUN_TEST(test_mean_filter_reference_value);
    RUN_TEST(test_convolve_zero_padding);
    RUN_TEST(test_convolve_laplacian_of_ramp);
    RUN_TEST(test_convolve_kernel_larger_than_image);
    RUN_TEST(test_separable_matches_full_convolution);

    RUN_TEST(test_gaussian_blur_preserves_constant_image);
    RUN_TEST(test_gaussian_impulse_response);
    RUN_TEST(test_gaussian_blur_reduces_variance);

    RUN_TEST(test_median_reference_value);
    RUN_TEST(test_median_removes_impulse_noise);
    RUN_TEST(test_median_preserves_step_edge);
    RUN_TEST(test_median_matches_brute_force);
    RUN_TEST(test_median_invalid_and_trivial_sizes);

    RUN_TEST(test_bilinear_exact_on_pixel_centers);
    RUN_TEST(test_bilinear_between_pixels);
    RUN_TEST(test_bilinear_reproduces_affine_function);
    RUN_TEST(test_resize_same_size_is_identity);
    RUN_TEST(test_resize_bilinear_known_values);
    RUN_TEST(test_resize_downscale_by_two_averages_pairs);
    RUN_TEST(test_float_resize_keeps_constant);
    RUN_TEST(test_rotate_zero_and_full_turn);
    RUN_TEST(test_rotate_quarter_turn);
    RUN_TEST(test_rotate_fills_outside);

    return TEST_REPORT();
}
