/**
 * @file segmentation.c
 * @brief Segmentation demo.
 *
 * Usage (from the project root, after `mkdir -p output`):
 *     ./build/examples/segmentation [image]
 * Without an argument, a synthetic color image is used.
 */
#include <stdio.h>
#include <stdlib.h>

#include "image_io.h"
#include "segmentation.h"

#define CLASSES 3
#define MAX_ITER 100

/* Noisy background with a red disc and a light rectangle. */
static RgbImage *synthetic_image(void)
{
    RgbImage *img = rgb_create(256, 256);
    if (!img)
        return NULL;
    for (int y = 0; y < img->height; y++) {
        for (int x = 0; x < img->width; x++) {
            Rgb p = {40, 50, 70};
            int dx = x - 80, dy = y - 90;
            if (dx * dx + dy * dy <= 50 * 50)
                p = (Rgb){200, 60, 50};
            if (x >= 140 && x < 230 && y >= 140 && y < 220)
                p = (Rgb){210, 220, 190};
            int noise = (x * 7 + y * 13) % 21 - 10;
            p.r = saturate_u8(p.r + noise);
            p.g = saturate_u8(p.g + noise);
            p.b = saturate_u8(p.b + noise);
            rgb_set(img, x, y, p);
        }
    }
    return img;
}

/* Each save helper frees the image and returns 0 on success. */
static int save_gray(GrayImage *img, const char *path)
{
    int status = img ? gray_save(img, path) : -1;
    gray_free(img);
    if (status != 0)
        fprintf(stderr, "cannot save %s\n", path);
    return status;
}

static int save_binary(BinaryImage *img, const char *path)
{
    int status = img ? binary_save(img, path) : -1;
    binary_free(img);
    if (status != 0)
        fprintf(stderr, "cannot save %s\n", path);
    return status;
}

static int save_classes(LabelImage *classes, const char *path)
{
    GrayImage *view = label_classes_to_gray(classes, CLASSES);
    label_free(classes);
    return save_gray(view, path);
}

/* K-means on colors: paints each pixel with the color of its class center. */
static int save_color_kmeans(const RgbImage *img, const char *path)
{
    Rgb centers[CLASSES];
    LabelImage *classes = rgb_kmeans(img, CLASSES, MAX_ITER, centers);
    RgbImage *out = classes ? rgb_create(img->width, img->height) : NULL;
    int status = -1;
    if (out) {
        size_t n = (size_t)img->width * img->height;
        for (size_t i = 0; i < n; i++)
            out->data[i] = centers[classes->data[i]];
        status = rgb_save(out, path);
    }
    if (status != 0)
        fprintf(stderr, "cannot save %s\n", path);
    rgb_free(out);
    label_free(classes);
    return status;
}

int main(int argc, char **argv)
{
    RgbImage *color = argc > 1 ? rgb_load(argv[1]) : synthetic_image();
    GrayImage *gray = color ? rgb_to_gray(color) : NULL;
    if (!gray) {
        fprintf(stderr, "cannot load the input image: %s\n",
                argc > 1 ? image_last_error() : "out of memory");
        rgb_free(color);
        return EXIT_FAILURE;
    }

    const uint8_t thresholds[CLASSES - 1] = {85, 170};
    uint8_t t = 0;
    int errors = 0;

    errors |= rgb_save(color, "output/seg_input.png");
    errors |= save_binary(gray_threshold(gray, 128), "output/seg_threshold.png");
    errors |= save_classes(gray_multi_threshold(gray, thresholds, CLASSES - 1),
                           "output/seg_multi_threshold.png");
    errors |= save_binary(gray_threshold_otsu(gray, &t), "output/seg_otsu.png");
    errors |= save_classes(gray_kmeans(gray, CLASSES, MAX_ITER, NULL),
                           "output/seg_kmeans_gray.png");
    errors |= save_color_kmeans(color, "output/seg_kmeans_color.png");

    gray_free(gray);
    rgb_free(color);

    if (errors) {
        fprintf(stderr, "some results were not saved (does output/ exist?)\n");
        return EXIT_FAILURE;
    }
    printf("Otsu threshold: %d\nResults saved in output/\n", t);
    return EXIT_SUCCESS;
}