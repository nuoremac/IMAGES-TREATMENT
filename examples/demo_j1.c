/**
 * @file demo_j1.c
 * @brief Demo of the shared core: loading, grayscale conversion, pixel access, saving.
 *
 *     make examples
 *     ./build/examples/demo_j1 [input_image] [output_folder]
 *
 * Without an input image, a synthetic gradient is generated.
 * Results go to `output/` by default (the folder must exist: `mkdir -p output`).
 */
#include <stdio.h>
#include <stdlib.h>

#include "image.h"
#include "image_io.h"

/* Builds "<dir>/<name>" into buf. */
static const char *out_path(char *buf, size_t size, const char *dir, const char *name)
{
    snprintf(buf, size, "%s/%s", dir, name);
    return buf;
}

int main(int argc, char **argv)
{
    const char *input = argc > 1 ? argv[1] : NULL;
    const char *out_dir = argc > 2 ? argv[2] : "output";
    char path[1024];

    RgbImage *rgb;
    if (input) {
        rgb = rgb_load(input);
        if (!rgb) {
            fprintf(stderr, "%s\n", image_last_error());
            return EXIT_FAILURE;
        }
    } else {
        /* Gradient: red along x, green along y. */
        rgb = rgb_create(256, 128);
        for (int y = 0; y < rgb->height; y++)
            for (int x = 0; x < rgb->width; x++)
                rgb_set(rgb, x, y, (Rgb){(uint8_t)x, (uint8_t)(2 * y), 128});
        if (rgb_save(rgb, out_path(path, sizeof path, out_dir, "synthetic.png")) != 0) {
            fprintf(stderr, "%s\n", image_last_error());
            rgb_free(rgb);
            return EXIT_FAILURE;
        }
    }

    printf("Image: %d x %d pixels\n", rgb->width, rgb->height);

    GrayImage *gray = rgb_to_gray(rgb);
    int cx = rgb->width / 2, cy = rgb->height / 2;
    Rgb c = rgb_get(rgb, cx, cy);
    printf("Center pixel (%d, %d): RGB = (%d, %d, %d), gray = %d\n", cx, cy, c.r, c.g, c.b,
           gray_get(gray, cx, cy));
    printf("Pixel (-1, -1) outside the image: mirror = %d, constant = %d\n",
           gray_get_border(gray, -1, -1, BORDER_MIRROR, 0),
           gray_get_border(gray, -1, -1, BORDER_CONSTANT, 0));

    /* Negative, computed pixel by pixel. */
    GrayImage *negative = gray_clone(gray);
    for (int y = 0; y < negative->height; y++)
        for (int x = 0; x < negative->width; x++)
            gray_set(negative, x, y, (uint8_t)(255 - gray_get(gray, x, y)));

    BinaryImage *mask = gray_to_binary_mask(gray);

    int status = EXIT_SUCCESS;
    if (gray_save(gray, out_path(path, sizeof path, out_dir, "gray.png")) != 0 ||
        gray_save(negative, out_path(path, sizeof path, out_dir, "negative.png")) != 0 ||
        binary_save(mask, out_path(path, sizeof path, out_dir, "mask.png")) != 0) {
        fprintf(stderr, "%s\n", image_last_error());
        status = EXIT_FAILURE;
    } else {
        printf("Results written to %s/\n", out_dir);
    }

    rgb_free(rgb);
    gray_free(gray);
    gray_free(negative);
    binary_free(mask);
    return status;
}
