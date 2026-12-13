/**
 * @file test_image.c
 * @brief Tests for the shared image structures, pixel access, borders and conversions.
 */
#include "image.h"
#include "test.h"

#include <math.h>

/* 4x2 image:
 *   0 1 2 3
 *   4 5 6 7 */
static GrayImage *sample(void)
{
    GrayImage *img = gray_create(4, 2);
    for (int i = 0; i < 8; i++)
        img->data[i] = (uint8_t)i;
    return img;
}

static void test_create_is_zeroed(void)
{
    GrayImage *img = gray_create(3, 2);
    CHECK(img != NULL);
    CHECK_EQ_INT(img->width, 3);
    CHECK_EQ_INT(img->height, 2);
    for (int i = 0; i < 6; i++)
        CHECK_EQ_INT(img->data[i], 0);
    gray_free(img);
}

static void test_create_rejects_invalid_sizes(void)
{
    CHECK(gray_create(0, 5) == NULL);
    CHECK(float_create(5, -1) == NULL);
    CHECK(rgb_create(1 << 30, 1 << 30) == NULL);
    gray_free(NULL); /* must not crash */
}

static void test_row_major_layout(void)
{
    GrayImage *img = sample();
    CHECK_EQ_INT(gray_get(img, 0, 0), 0);
    CHECK_EQ_INT(gray_get(img, 3, 0), 3);
    CHECK_EQ_INT(gray_get(img, 0, 1), 4);
    CHECK_EQ_INT(gray_get(img, 2, 1), 6);
    gray_free(img);
}

static void test_set_get(void)
{
    GrayImage *img = sample();
    gray_set(img, 1, 1, 42);
    CHECK_EQ_INT(gray_get(img, 1, 1), 42);
    CHECK_EQ_INT(img->data[5], 42);

    BinaryImage *mask = binary_create(2, 2);
    binary_set(mask, 1, 0, 200); /* any non-zero value is stored as 1 */
    CHECK_EQ_INT(binary_get(mask, 1, 0), 1);
    binary_free(mask);

    LabelImage *labels = label_create(2, 2);
    label_set(labels, 1, 1, 70000);
    CHECK_EQ_INT(label_get(labels, 1, 1), 70000);
    label_free(labels);
    gray_free(img);
}

static void test_clone_is_independent(void)
{
    GrayImage *img = sample();
    GrayImage *copy = gray_clone(img);
    gray_set(copy, 0, 0, 99);
    CHECK_EQ_INT(gray_get(img, 0, 0), 0);
    CHECK_EQ_INT(gray_get(copy, 0, 0), 99);
    CHECK_EQ_INT(gray_get(copy, 3, 1), 7);
    gray_free(img);
    gray_free(copy);
}

static void test_in_bounds(void)
{
    CHECK(in_bounds(4, 2, 0, 0));
    CHECK(in_bounds(4, 2, 3, 1));
    CHECK(!in_bounds(4, 2, -1, 0));
    CHECK(!in_bounds(4, 2, 4, 0));
    CHECK(!in_bounds(4, 2, 0, 2));
}

static void test_border_modes(void)
{
    GrayImage *img = sample();
    /* Constant */
    CHECK_EQ_INT(gray_get_border(img, -1, 0, BORDER_CONSTANT, 255), 255);
    /* Replicate */
    CHECK_EQ_INT(gray_get_border(img, -3, 0, BORDER_REPLICATE, 0), 0);
    CHECK_EQ_INT(gray_get_border(img, 10, 5, BORDER_REPLICATE, 0), 7);
    /* Mirror, row 0 = 0 1 2 3 */
    CHECK_EQ_INT(gray_get_border(img, -1, 0, BORDER_MIRROR, 0), 0);
    CHECK_EQ_INT(gray_get_border(img, -2, 0, BORDER_MIRROR, 0), 1);
    CHECK_EQ_INT(gray_get_border(img, 4, 0, BORDER_MIRROR, 0), 3);
    CHECK_EQ_INT(gray_get_border(img, 5, 0, BORDER_MIRROR, 0), 2);
    CHECK_EQ_INT(gray_get_border(img, 0, 2, BORDER_MIRROR, 0), 4);
    /* Wrap */
    CHECK_EQ_INT(gray_get_border(img, -1, 0, BORDER_WRAP, 0), 3);
    CHECK_EQ_INT(gray_get_border(img, 4, 0, BORDER_WRAP, 0), 0);
    CHECK_EQ_INT(gray_get_border(img, 0, -1, BORDER_WRAP, 0), 4);
    /* Inside the image the mode has no effect. */
    CHECK_EQ_INT(gray_get_border(img, 2, 1, BORDER_CONSTANT, 0), 6);
    gray_free(img);
}

static void test_mirror_on_single_pixel(void)
{
    CHECK_EQ_INT(border_index(-5, 1, BORDER_MIRROR), 0);
    CHECK_EQ_INT(border_index(7, 1, BORDER_MIRROR), 0);
    CHECK_EQ_INT(border_index(-1, 3, BORDER_CONSTANT), -1);
}

static void test_luma(void)
{
    CHECK_EQ_INT(rgb_to_luma((Rgb){0, 0, 0}), 0);
    CHECK_EQ_INT(rgb_to_luma((Rgb){255, 255, 255}), 255);
    CHECK_EQ_INT(rgb_to_luma((Rgb){255, 0, 0}), 76);  /* 76.245 */
    CHECK_EQ_INT(rgb_to_luma((Rgb){0, 255, 0}), 150); /* 149.685 */
    CHECK_EQ_INT(rgb_to_luma((Rgb){0, 0, 255}), 29);  /* 29.07 */
    for (int v = 0; v < 256; v++)                     /* gray stays gray */
        CHECK_EQ_INT(rgb_to_luma((Rgb){(uint8_t)v, (uint8_t)v, (uint8_t)v}), v);
}

static void test_saturate(void)
{
    CHECK_EQ_INT(saturate_u8(-5.0), 0);
    CHECK_EQ_INT(saturate_u8(300.0), 255);
    CHECK_EQ_INT(saturate_u8(12.4), 12);
    CHECK_EQ_INT(saturate_u8(12.5), 13);
    CHECK_EQ_INT(saturate_u8(NAN), 0);
}

static void test_gray_rgb_round_trip(void)
{
    GrayImage *img = sample();
    RgbImage *rgb = gray_to_rgb(img);
    Rgb p = rgb_get(rgb, 1, 1);
    CHECK(p.r == 5 && p.g == 5 && p.b == 5);
    GrayImage *back = rgb_to_gray(rgb);
    for (int i = 0; i < 8; i++)
        CHECK_EQ_INT(back->data[i], img->data[i]);
    gray_free(img);
    rgb_free(rgb);
    gray_free(back);
}

static void test_float_round_trip(void)
{
    GrayImage *img = gray_create(16, 16);
    for (int i = 0; i < 256; i++)
        img->data[i] = (uint8_t)i;
    FloatImage *f = gray_to_float(img);
    CHECK_NEAR(float_get(f, 15, 15), 255.0, 0.0);
    GrayImage *back = float_to_gray_saturate(f);
    for (int i = 0; i < 256; i++)
        CHECK_EQ_INT(back->data[i], i);
    gray_free(img);
    float_free(f);
    gray_free(back);
}

static void test_normalization(void)
{
    FloatImage *f = float_create(3, 1);
    f->data[0] = -10.0;
    f->data[1] = 0.0;
    f->data[2] = 10.0;
    GrayImage *g = float_to_gray_normalized(f);
    CHECK_EQ_INT(g->data[0], 0);
    CHECK_EQ_INT(g->data[1], 128);
    CHECK_EQ_INT(g->data[2], 255);
    gray_free(g);

    for (int i = 0; i < 3; i++) /* constant image -> black */
        f->data[i] = 42.0;
    g = float_to_gray_normalized(f);
    for (int i = 0; i < 3; i++)
        CHECK_EQ_INT(g->data[i], 0);
    gray_free(g);
    float_free(f);
}

static void test_binary_conversions(void)
{
    BinaryImage *mask = binary_create(2, 1);
    binary_set(mask, 0, 0, 1);
    GrayImage *g = binary_to_gray(mask);
    CHECK_EQ_INT(g->data[0], 255);
    CHECK_EQ_INT(g->data[1], 0);
    BinaryImage *back = gray_to_binary_mask(g);
    CHECK_EQ_INT(back->data[0], 1);
    CHECK_EQ_INT(back->data[1], 0);
    binary_free(mask);
    gray_free(g);
    binary_free(back);
}

int main(void)
{
    RUN_TEST(test_create_is_zeroed);
    RUN_TEST(test_create_rejects_invalid_sizes);
    RUN_TEST(test_row_major_layout);
    RUN_TEST(test_set_get);
    RUN_TEST(test_clone_is_independent);
    RUN_TEST(test_in_bounds);
    RUN_TEST(test_border_modes);
    RUN_TEST(test_mirror_on_single_pixel);
    RUN_TEST(test_luma);
    RUN_TEST(test_saturate);
    RUN_TEST(test_gray_rgb_round_trip);
    RUN_TEST(test_float_round_trip);
    RUN_TEST(test_normalization);
    RUN_TEST(test_binary_conversions);
    return TEST_REPORT();
}
