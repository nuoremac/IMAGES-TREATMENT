/**
 * @file test_basic.c
 * @brief Tests for histogram, luminance/contrast, linear transforms and equalization.
 */
#include "basic.h"
#include "test.h"

#include <stdlib.h>

/* Builds a w x h image from an array of values. */
static GrayImage *make(int w, int h, const uint8_t *values)
{
    GrayImage *img = gray_create(w, h);
    for (int i = 0; i < w * h; i++)
        img->data[i] = values[i];
    return img;
}

/* ---- histogram ---------------------------------------------------------- */

static void test_histogram_counts(void)
{
    const uint8_t v[] = {0, 0, 10, 255, 10, 10};
    GrayImage *img = make(3, 2, v);
    size_t h[GRAY_LEVELS];
    histogram(img, h);
    CHECK_EQ_INT(h[0], 2);
    CHECK_EQ_INT(h[10], 3);
    CHECK_EQ_INT(h[255], 1);
    CHECK_EQ_INT(h[1], 0);
    size_t total = 0;
    for (int i = 0; i < GRAY_LEVELS; i++)
        total += h[i];
    CHECK_EQ_INT(total, 6);
    gray_free(img);
}

static void test_histogram_normalized_sums_to_one(void)
{
    const uint8_t v[] = {0, 0, 10, 255};
    GrayImage *img = make(2, 2, v);
    double h[GRAY_LEVELS];
    histogram_normalized(img, h);
    CHECK_NEAR(h[0], 0.5, 1e-12);
    CHECK_NEAR(h[10], 0.25, 1e-12);
    double sum = 0;
    for (int i = 0; i < GRAY_LEVELS; i++)
        sum += h[i];
    CHECK_NEAR(sum, 1.0, 1e-12);
    gray_free(img);
}

static void test_histogram_cumulative(void)
{
    const uint8_t v[] = {0, 0, 10, 255};
    GrayImage *img = make(2, 2, v);
    size_t c[GRAY_LEVELS];
    histogram_cumulative(img, c);
    CHECK_EQ_INT(c[0], 2);
    CHECK_EQ_INT(c[9], 2);
    CHECK_EQ_INT(c[10], 3);
    CHECK_EQ_INT(c[254], 3);
    CHECK_EQ_INT(c[255], 4);
    gray_free(img);
}

static void test_histogram_image(void)
{
    size_t h[GRAY_LEVELS] = {0};
    h[0] = 10; /* full bar */
    h[1] = 5;  /* half bar */
    GrayImage *img = histogram_image(h, 100);
    CHECK_EQ_INT(img->width, 256);
    CHECK_EQ_INT(img->height, 100);
    CHECK_EQ_INT(gray_get(img, 0, 0), 0);    /* full bar reaches the top */
    CHECK_EQ_INT(gray_get(img, 1, 49), 255); /* half bar stops at mid-height */
    CHECK_EQ_INT(gray_get(img, 1, 50), 0);
    CHECK_EQ_INT(gray_get(img, 1, 99), 0);
    CHECK_EQ_INT(gray_get(img, 2, 99), 255); /* empty level: no bar */
    gray_free(img);
    CHECK(histogram_image(h, 0) == NULL);
}

/* ---- luminance / contrast ----------------------------------------------- */

static void test_luminance_and_contrast(void)
{
    const uint8_t v[] = {0, 100, 200, 100};
    GrayImage *img = make(2, 2, v);
    CHECK_NEAR(luminance(img), 100.0, 1e-12);
    /* deviations: -100, 0, 100, 0 -> variance 5000 */
    CHECK_NEAR(contrast(img), sqrt(5000.0), 1e-9);
    CHECK_NEAR(contrast_michelson(img), 1.0, 1e-12);
    uint8_t lo, hi;
    gray_min_max(img, &lo, &hi);
    CHECK_EQ_INT(lo, 0);
    CHECK_EQ_INT(hi, 200);
    gray_free(img);
}

static void test_contrast_of_uniform_image_is_zero(void)
{
    GrayImage *img = gray_create(5, 5);
    for (int i = 0; i < 25; i++)
        img->data[i] = 77;
    CHECK_NEAR(luminance(img), 77.0, 1e-12);
    CHECK_NEAR(contrast(img), 0.0, 1e-12);
    CHECK_NEAR(contrast_michelson(img), 0.0, 1e-12);
    gray_free(img);

    GrayImage *black = gray_create(2, 2);
    CHECK_NEAR(contrast_michelson(black), 0.0, 1e-12);
    gray_free(black);
}

/* ---- linear transforms -------------------------------------------------- */

static void test_apply_lut(void)
{
    const uint8_t v[] = {0, 1, 2, 255};
    GrayImage *img = make(4, 1, v);
    uint8_t lut[GRAY_LEVELS];
    for (int i = 0; i < GRAY_LEVELS; i++)
        lut[i] = (uint8_t)(255 - i);
    GrayImage *out = apply_lut(img, lut);
    CHECK_EQ_INT(out->data[0], 255);
    CHECK_EQ_INT(out->data[2], 253);
    CHECK_EQ_INT(out->data[3], 0);
    CHECK_EQ_INT(img->data[0], 0); /* input untouched */
    gray_free(img);
    gray_free(out);
}

static void test_linear_stretch_uses_full_range(void)
{
    const uint8_t v[] = {50, 100, 150};
    GrayImage *img = make(3, 1, v);
    GrayImage *out = linear_stretch(img);
    CHECK_EQ_INT(out->data[0], 0);
    CHECK_EQ_INT(out->data[1], 128); /* 127.5 rounded */
    CHECK_EQ_INT(out->data[2], 255);
    gray_free(img);
    gray_free(out);
}

static void test_linear_stretch_uniform_image(void)
{
    GrayImage *img = gray_create(2, 2);
    for (int i = 0; i < 4; i++)
        img->data[i] = 90;
    GrayImage *out = linear_stretch(img);
    CHECK(out != NULL);
    for (int i = 0; i < 4; i++)
        CHECK_EQ_INT(out->data[i], 90);
    gray_free(img);
    gray_free(out);
}

static void test_linear_stretch_saturated_clips(void)
{
    const uint8_t v[] = {0, 100, 150, 200, 255};
    GrayImage *img = make(5, 1, v);
    GrayImage *out = linear_stretch_saturated(img, 100, 200);
    CHECK_EQ_INT(out->data[0], 0);   /* below smin -> 0 */
    CHECK_EQ_INT(out->data[1], 0);   /* smin -> 0 */
    CHECK_EQ_INT(out->data[2], 128); /* middle -> 127.5 rounded */
    CHECK_EQ_INT(out->data[3], 255); /* smax -> 255 */
    CHECK_EQ_INT(out->data[4], 255); /* above smax -> 255 */
    CHECK(linear_stretch_saturated(img, 200, 100) == NULL);
    CHECK(linear_stretch_saturated(img, 100, 100) == NULL);
    gray_free(img);
    gray_free(out);
}

static void test_linear_stretch_percent(void)
{
    /* 100 pixels: one at 0, one at 255, the rest between 100 and 197. */
    GrayImage *img = gray_create(100, 1);
    img->data[0] = 0;
    img->data[99] = 255;
    for (int i = 1; i < 99; i++)
        img->data[i] = (uint8_t)(100 + i - 1);

    /* 1 % clipped: the two outliers are ignored, [100, 197] -> [0, 255]. */
    GrayImage *out = linear_stretch_percent(img, 1.0);
    CHECK_EQ_INT(out->data[1], 0);
    CHECK_EQ_INT(out->data[98], 255);
    CHECK_EQ_INT(out->data[0], 0);
    CHECK_EQ_INT(out->data[99], 255);
    gray_free(out);

    /* 0 % gives the same result as linear_stretch. */
    GrayImage *a = linear_stretch_percent(img, 0.0);
    GrayImage *b = linear_stretch(img);
    for (int i = 0; i < 100; i++)
        CHECK_EQ_INT(a->data[i], b->data[i]);
    gray_free(a);
    gray_free(b);

    CHECK(linear_stretch_percent(img, 50.0) == NULL);
    CHECK(linear_stretch_percent(img, -1.0) == NULL);
    gray_free(img);
}

static void test_linear_transform(void)
{
    const uint8_t v[] = {0, 100, 200};
    GrayImage *img = make(3, 1, v);

    GrayImage *brighter = linear_transform(img, 1.0, 100.0);
    CHECK_EQ_INT(brighter->data[0], 100);
    CHECK_EQ_INT(brighter->data[1], 200);
    CHECK_EQ_INT(brighter->data[2], 255); /* 300 saturated */

    GrayImage *negative = linear_transform(img, -1.0, 255.0);
    CHECK_EQ_INT(negative->data[0], 255);
    CHECK_EQ_INT(negative->data[2], 55);

    GrayImage *darker = linear_transform(img, 1.0, -150.0);
    CHECK_EQ_INT(darker->data[0], 0); /* -150 saturated */
    CHECK_EQ_INT(darker->data[2], 50);

    gray_free(img);
    gray_free(brighter);
    gray_free(negative);
    gray_free(darker);
}

/* ---- equalization ------------------------------------------------------- */

static void test_equalize_maps_extremes(void)
{
    /* Four levels, equally frequent, packed in a narrow range. */
    const uint8_t v[] = {100, 101, 102, 103, 100, 101, 102, 103};
    GrayImage *img = make(4, 2, v);
    GrayImage *out = histogram_equalize(img);
    /* cum = 2, 4, 6, 8 ; cum_min = 2 ; out = 255 * (cum - 2) / 6 */
    CHECK_EQ_INT(out->data[0], 0);
    CHECK_EQ_INT(out->data[1], 85);
    CHECK_EQ_INT(out->data[2], 170);
    CHECK_EQ_INT(out->data[3], 255);
    gray_free(img);
    gray_free(out);
}

static void test_equalize_flattens_histogram(void)
{
    /* Dark image with a skewed histogram. */
    GrayImage *img = gray_create(64, 64);
    srand(42);
    for (int i = 0; i < 64 * 64; i++)
        img->data[i] = (uint8_t)((rand() % 60) * (rand() % 60) / 60);
    GrayImage *out = histogram_equalize(img);

    uint8_t lo, hi;
    gray_min_max(out, &lo, &hi);
    CHECK_EQ_INT(lo, 0);
    CHECK_EQ_INT(hi, 255);
    /* An equalized image has a mean close to the middle and a larger contrast. */
    CHECK(fabs(luminance(out) - 127.5) < 15.0);
    CHECK(contrast(out) > contrast(img));

    /* Equalization keeps the order of gray levels (monotonic LUT). */
    for (int i = 0; i < 64 * 64; i++)
        for (int j = i + 1; j < i + 3 && j < 64 * 64; j++)
            if (img->data[i] < img->data[j])
                CHECK(out->data[i] <= out->data[j]);
    gray_free(img);
    gray_free(out);
}

static void test_equalize_uniform_image(void)
{
    GrayImage *img = gray_create(3, 3);
    for (int i = 0; i < 9; i++)
        img->data[i] = 42;
    GrayImage *out = histogram_equalize(img);
    for (int i = 0; i < 9; i++)
        CHECK_EQ_INT(out->data[i], 42);
    gray_free(img);
    gray_free(out);
}

int main(void)
{
    RUN_TEST(test_histogram_counts);
    RUN_TEST(test_histogram_normalized_sums_to_one);
    RUN_TEST(test_histogram_cumulative);
    RUN_TEST(test_histogram_image);
    RUN_TEST(test_luminance_and_contrast);
    RUN_TEST(test_contrast_of_uniform_image_is_zero);
    RUN_TEST(test_apply_lut);
    RUN_TEST(test_linear_stretch_uses_full_range);
    RUN_TEST(test_linear_stretch_uniform_image);
    RUN_TEST(test_linear_stretch_saturated_clips);
    RUN_TEST(test_linear_stretch_percent);
    RUN_TEST(test_linear_transform);
    RUN_TEST(test_equalize_maps_extremes);
    RUN_TEST(test_equalize_flattens_histogram);
    RUN_TEST(test_equalize_uniform_image);
    return TEST_REPORT();
}
