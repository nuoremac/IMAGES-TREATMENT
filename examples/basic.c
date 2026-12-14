/**
 * @file basic.c (example)
 * @brief Demo of the basic processing module: histogram, luminance/contrast,
 *        linear transforms with and without saturation, equalization.
 *
 *     make examples
 *     mkdir -p output
 *     ./build/examples/basic [input_image] [output_folder]
 *
 * Without an input image, a dark, low-contrast synthetic image is generated.
 * For each result, the image and its histogram are saved, and the luminance
 * and contrast are printed.
 */
#include <stdio.h>
#include <stdlib.h>

#include "basic.h"
#include "image_io.h"

#define HIST_HEIGHT 150

static const char *out_dir = "output";

/* Prints the statistics of `img`, saves it as <name>.png and its histogram as
 * <name>_hist.png. Returns 0 on success. */
static int report(const char *name, const GrayImage *img)
{
    char path[1024];
    uint8_t lo, hi;
    gray_min_max(img, &lo, &hi);
    printf("%-18s luminance = %6.2f   contrast = %6.2f   Michelson = %.3f   range = [%3d, %3d]\n",
           name, luminance(img), contrast(img), contrast_michelson(img), lo, hi);

    size_t hist[GRAY_LEVELS];
    histogram(img, hist);
    GrayImage *hist_img = histogram_image(hist, HIST_HEIGHT);

    snprintf(path, sizeof path, "%s/%s.png", out_dir, name);
    int status = gray_save(img, path);
    snprintf(path, sizeof path, "%s/%s_hist.png", out_dir, name);
    if (status == 0)
        status = hist_img ? gray_save(hist_img, path) : -1;
    if (status != 0)
        fprintf(stderr, "%s\n", image_last_error());
    gray_free(hist_img);
    return status;
}

/* Dark, low-contrast test image: values roughly in [40, 110]. */
static GrayImage *synthetic_image(void)
{
    GrayImage *img = gray_create(256, 256);
    if (!img)
        return NULL;
    for (int y = 0; y < 256; y++)
        for (int x = 0; x < 256; x++) {
            int v = 40 + x / 6 + y / 8;                   /* diagonal gradient */
            if ((x - 128) * (x - 128) + (y - 128) * (y - 128) < 60 * 60)
                v += 15;                                  /* faint disc */
            gray_set(img, x, y, (uint8_t)v);
        }
    return img;
}

int main(int argc, char **argv)
{
    if (argc > 2)
        out_dir = argv[2];

    GrayImage *img = argc > 1 ? gray_load(argv[1]) : synthetic_image();
    if (!img) {
        fprintf(stderr, "%s\n", argc > 1 ? image_last_error() : "out of memory");
        return EXIT_FAILURE;
    }
    printf("Image: %d x %d pixels\n\n", img->width, img->height);

    GrayImage *stretched = linear_stretch(img);
    GrayImage *saturated = linear_stretch_percent(img, 2.0);
    GrayImage *brighter = linear_transform(img, 1.0, 60.0);
    GrayImage *equalized = histogram_equalize(img);

    int status = 0;
    status |= report("original", img);
    status |= report("stretch", stretched);
    status |= report("stretch_saturated", saturated);
    status |= report("brighter", brighter);
    status |= report("equalized", equalized);

    if (status == 0)
        printf("\nImages and histograms written to %s/\n", out_dir);

    gray_free(img);
    gray_free(stretched);
    gray_free(saturated);
    gray_free(brighter);
    gray_free(equalized);
    return status == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
