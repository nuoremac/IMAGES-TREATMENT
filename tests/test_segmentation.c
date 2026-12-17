/**
 * @file test_segmentation.c
 * @brief Unit tests of the segmentation module.
 */
#include <string.h>

#include "segmentation.h"
#include "test.h"

/* One-row image built from an array of values. */
static GrayImage *row_image(const uint8_t *values, int n)
{
    GrayImage *img = gray_create(n, 1);
    memcpy(img->data, values, (size_t)n);
    return img;
}

static void test_single_threshold(void)
{
    const uint8_t v[] = {0, 99, 100, 255};
    GrayImage *img = row_image(v, 4);
    BinaryImage *b = gray_threshold(img, 100);

    CHECK_EQ_INT(b->data[0], 0);
    CHECK_EQ_INT(b->data[1], 0);
    CHECK_EQ_INT(b->data[2], 1);
    CHECK_EQ_INT(b->data[3], 1);
    CHECK_EQ_INT(img->data[1], 99); /* input unchanged */
    CHECK(gray_threshold(NULL, 100) == NULL);

    binary_free(b);
    gray_free(img);
}

static void test_multi_threshold(void)
{
    const uint8_t v[] = {0, 49, 50, 149, 150, 255};
    const uint32_t expected[] = {0, 0, 1, 1, 2, 2};
    const uint8_t t[] = {50, 150};
    GrayImage *img = row_image(v, 6);
    LabelImage *l = gray_multi_threshold(img, t, 2);

    for (int i = 0; i < 6; i++)
        CHECK_EQ_INT(l->data[i], expected[i]);

    label_free(l);
    gray_free(img);
}

static void test_multi_threshold_errors(void)
{
    const uint8_t v[] = {10};
    const uint8_t unsorted[] = {150, 50};
    const uint8_t repeated[] = {50, 50};
    GrayImage *img = row_image(v, 1);

    CHECK(gray_multi_threshold(img, unsorted, 2) == NULL);
    CHECK(gray_multi_threshold(img, repeated, 2) == NULL);
    CHECK(gray_multi_threshold(img, unsorted, 0) == NULL);
    CHECK(gray_multi_threshold(img, NULL, 1) == NULL);

    gray_free(img);
}

static void test_otsu_bimodal(void)
{
    const uint8_t v[] = {10, 12, 14, 200, 202, 204};
    GrayImage *img = row_image(v, 6);
    uint8_t t = 0;
    BinaryImage *b = gray_threshold_otsu(img, &t);

    CHECK(t > 14 && t <= 200);
    CHECK_EQ_INT(t, gray_otsu_value(img));
    for (int i = 0; i < 6; i++)
        CHECK_EQ_INT(b->data[i], i >= 3);

    binary_free(b);
    gray_free(img);
}

static void test_otsu_edge_cases(void)
{
    const uint8_t v[] = {77, 77, 77};
    GrayImage *img = row_image(v, 3);

    CHECK_EQ_INT(gray_otsu_value(img), 0);
    CHECK_EQ_INT(gray_otsu_value(NULL), -1);
    CHECK(gray_threshold_otsu(NULL, NULL) == NULL);

    gray_free(img);
}

static void test_gray_kmeans(void)
{
    const uint8_t v[] = {10, 20, 120, 130, 240, 250};
    GrayImage *img = row_image(v, 6);
    double c[3];
    LabelImage *l = gray_kmeans(img, 3, 100, c);

    for (int i = 0; i < 6; i++)
        CHECK_EQ_INT(l->data[i], i / 2);
    CHECK_NEAR(c[0], 15.0, 1e-9);
    CHECK_NEAR(c[1], 125.0, 1e-9);
    CHECK_NEAR(c[2], 245.0, 1e-9);

    label_free(l);
    gray_free(img);
}

static void test_gray_kmeans_edge_cases(void)
{
    const uint8_t v[] = {42, 42};
    GrayImage *img = row_image(v, 2);
    double c[4];
    LabelImage *l = gray_kmeans(img, 4, 10, c);

    CHECK(l != NULL);
    CHECK_EQ_INT(l->data[0], l->data[1]);
    CHECK_NEAR(c[l->data[0]], 42.0, 1e-9);
    CHECK(gray_kmeans(img, 0, 10, NULL) == NULL);
    CHECK(gray_kmeans(img, 257, 10, NULL) == NULL);
    CHECK(gray_kmeans(img, 2, 0, NULL) == NULL);

    label_free(l);
    gray_free(img);
}

static void test_rgb_kmeans(void)
{
    const Rgb pixels[] = {{0, 0, 0},     {10, 0, 0},  {250, 0, 0},
                          {240, 0, 0},   {0, 0, 250}, {0, 0, 240}};
    RgbImage *img = rgb_create(6, 1);
    memcpy(img->data, pixels, sizeof pixels);
    Rgb c[3];
    LabelImage *l = rgb_kmeans(img, 3, 100, c);

    for (int i = 0; i < 6; i += 2)
        CHECK_EQ_INT(l->data[i], l->data[i + 1]);
    CHECK(l->data[0] != l->data[2]);
    CHECK(l->data[0] != l->data[4]);
    CHECK(l->data[2] != l->data[4]);
    CHECK_EQ_INT(c[l->data[0]].r, 5);
    CHECK_EQ_INT(c[l->data[2]].r, 245);
    CHECK_EQ_INT(c[l->data[4]].b, 245);
    CHECK(rgb_kmeans(NULL, 3, 100, NULL) == NULL);

    label_free(l);
    rgb_free(img);
}

static void test_rgb_kmeans_single_class(void)
{
    RgbImage *img = rgb_create(2, 1);
    img->data[1] = (Rgb){100, 200, 50};
    Rgb c[1];
    LabelImage *l = rgb_kmeans(img, 1, 100, c);

    CHECK_EQ_INT(c[0].r, 50);
    CHECK_EQ_INT(c[0].g, 100);
    CHECK_EQ_INT(c[0].b, 25);

    label_free(l);
    rgb_free(img);
}

static void test_classes_to_gray(void)
{
    LabelImage *l = label_create(4, 1);
    for (int i = 0; i < 4; i++)
        l->data[i] = (uint32_t)i;
    GrayImage *g = label_classes_to_gray(l, 3);

    CHECK_EQ_INT(g->data[0], 0);
    CHECK_EQ_INT(g->data[1], 128);
    CHECK_EQ_INT(g->data[2], 255);
    CHECK_EQ_INT(g->data[3], 255);
    CHECK(label_classes_to_gray(l, 0) == NULL);

    gray_free(g);
    label_free(l);
}

int main(void)
{
    RUN_TEST(test_single_threshold);
    RUN_TEST(test_multi_threshold);
    RUN_TEST(test_multi_threshold_errors);
    RUN_TEST(test_otsu_bimodal);
    RUN_TEST(test_otsu_edge_cases);
    RUN_TEST(test_gray_kmeans);
    RUN_TEST(test_gray_kmeans_edge_cases);
    RUN_TEST(test_rgb_kmeans);
    RUN_TEST(test_rgb_kmeans_single_class);
    RUN_TEST(test_classes_to_gray);
    return TEST_REPORT();
}