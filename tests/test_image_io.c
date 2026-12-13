/**
 * @file test_image_io.c
 * @brief Tests for loading and saving images (written to build/tests/tmp/).
 */
#include "image_io.h"
#include "test.h"

#include <stdio.h>
#include <string.h>

#define TMP "build/tests/tmp/"

static int same_gray(const GrayImage *a, const GrayImage *b)
{
    return a && b && a->width == b->width && a->height == b->height &&
           memcmp(a->data, b->data, (size_t)a->width * a->height) == 0;
}

static GrayImage *gradient(int w, int h)
{
    GrayImage *img = gray_create(w, h);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            gray_set(img, x, y, (uint8_t)(x * 30 + y));
    return img;
}

static void check_gray_round_trip(const char *path)
{
    GrayImage *img = gradient(7, 5);
    CHECK_EQ_INT(gray_save(img, path), 0);
    GrayImage *loaded = gray_load(path);
    if (!loaded)
        fprintf(stderr, "  %s\n", image_last_error());
    CHECK(same_gray(img, loaded));
    gray_free(img);
    gray_free(loaded);
    remove(path);
}

static void test_gray_png(void) { check_gray_round_trip(TMP "gray.png"); }
static void test_gray_bmp(void) { check_gray_round_trip(TMP "gray.bmp"); }
static void test_gray_pgm(void) { check_gray_round_trip(TMP "gray.pgm"); }

static void test_rgb_round_trip(void)
{
    const char *paths[] = {TMP "rgb.png", TMP "rgb.ppm", TMP "RGB.PNG"};
    for (int k = 0; k < 3; k++) {
        RgbImage *img = rgb_create(4, 3);
        for (int y = 0; y < 3; y++)
            for (int x = 0; x < 4; x++)
                rgb_set(img, x, y, (Rgb){(uint8_t)(x * 60), (uint8_t)(y * 80), 200});
        CHECK_EQ_INT(rgb_save(img, paths[k]), 0);
        RgbImage *loaded = rgb_load(paths[k]);
        CHECK(loaded && loaded->width == 4 && loaded->height == 3 &&
              memcmp(img->data, loaded->data, 4 * 3 * sizeof(Rgb)) == 0);
        rgb_free(img);
        rgb_free(loaded);
        remove(paths[k]);
    }
}

static void test_jpeg_is_close(void)
{
    /* JPEG is lossy: only check that the values stay close. */
    GrayImage *img = gray_create(16, 16);
    for (int i = 0; i < 256; i++)
        img->data[i] = 128;
    CHECK_EQ_INT(gray_save(img, TMP "gray.jpg"), 0);
    GrayImage *loaded = gray_load(TMP "gray.jpg");
    CHECK(loaded != NULL);
    if (loaded)
        for (int i = 0; i < 256; i++)
            CHECK(loaded->data[i] >= 126 && loaded->data[i] <= 130);
    gray_free(img);
    gray_free(loaded);
    remove(TMP "gray.jpg");
}

static void test_binary_save(void)
{
    BinaryImage *mask = binary_create(3, 3);
    for (int i = 0; i < 3; i++)
        binary_set(mask, i, i, 1);
    CHECK_EQ_INT(binary_save(mask, TMP "mask.png"), 0);
    GrayImage *g = gray_load(TMP "mask.png");
    CHECK(g != NULL);
    if (g) {
        CHECK_EQ_INT(gray_get(g, 1, 1), 255);
        CHECK_EQ_INT(gray_get(g, 1, 0), 0);
    }
    binary_free(mask);
    gray_free(g);
    remove(TMP "mask.png");
}

static void test_reads_handwritten_pgm(void)
{
    /* P5 file of 3x1 pixels: 0, 128, 255. */
    FILE *f = fopen(TMP "small.pgm", "wb");
    CHECK(f != NULL);
    if (!f)
        return;
    fputs("P5\n3 1\n255\n", f);
    const unsigned char px[3] = {0, 128, 255};
    fwrite(px, 1, 3, f);
    fclose(f);

    GrayImage *img = gray_load(TMP "small.pgm");
    CHECK(img != NULL);
    if (img) {
        CHECK_EQ_INT(img->width, 3);
        CHECK_EQ_INT(img->height, 1);
        CHECK_EQ_INT(img->data[1], 128);
        CHECK_EQ_INT(img->data[2], 255);
    }
    gray_free(img);
    remove(TMP "small.pgm");
}

static void test_errors(void)
{
    CHECK(gray_load(TMP "does_not_exist.png") == NULL);
    CHECK(strstr(image_last_error(), "does_not_exist.png") != NULL);

    GrayImage *img = gray_create(2, 2);
    CHECK_EQ_INT(gray_save(img, TMP "file.xyz"), -1);
    CHECK_EQ_INT(gray_save(img, TMP "no_such_dir/file.png"), -1);
    gray_free(img);
}

int main(void)
{
    RUN_TEST(test_gray_png);
    RUN_TEST(test_gray_bmp);
    RUN_TEST(test_gray_pgm);
    RUN_TEST(test_rgb_round_trip);
    RUN_TEST(test_jpeg_is_close);
    RUN_TEST(test_binary_save);
    RUN_TEST(test_reads_handwritten_pgm);
    RUN_TEST(test_errors);
    return TEST_REPORT();
}
