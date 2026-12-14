/**
 * @file filtering.c (example)
 * @brief Demo of the interpolation and spatial filtering module.
 *
 *     make examples
 *     mkdir -p output
 *     ./build/examples/filtering [input_image] [output_folder]
 *
 * Without an input image, a synthetic test pattern is generated.
 *
 * Produced files (PNG, in the output folder):
 *   original                  the grayscale input
 *   zoom_nearest, zoom_bilinear
 *                             a 64x64 crop enlarged 8 times by pixel copy and
 *                             by bilinear interpolation
 *   rotate_30                 rotation by 30 degrees (bilinear, gray fill)
 *   sharpen                   convolution by a 3x3 sharpening kernel
 *   noisy_impulse             10 % salt and pepper noise
 *   impulse_mean3, impulse_gauss1, impulse_median3
 *                             that noise filtered by a 3x3 mean, a Gaussian
 *                             (sigma = 1) and a 3x3 median
 *   noisy_gaussian            additive Gaussian noise (sigma = 20)
 *   gaussian_mean3, gaussian_gauss1, gaussian_median3
 *                             the same three filters on that noise
 *
 * For each denoising result the PSNR against the clean image is printed:
 * the higher, the closer to the original.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "filtering.h"
#include "image_io.h"

#define ZOOM_CROP 64
#define ZOOM_FACTOR 8

static const char *out_dir = "output";

/* Saves `img` as <out_dir>/<name>.png. Returns 0 on success. */
static int save(const GrayImage *img, const char *name)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s.png", out_dir, name);
    if (!img || gray_save(img, path) != 0) {
        fprintf(stderr, "cannot write %s: %s\n", path, img ? image_last_error() : "no image");
        return -1;
    }
    return 0;
}

/* Peak signal-to-noise ratio in dB between two images of the same size. */
static double psnr(const GrayImage *ref, const GrayImage *img)
{
    double mse = 0.0;
    size_t n = (size_t)ref->width * ref->height;
    for (size_t i = 0; i < n; i++) {
        double d = (double)ref->data[i] - img->data[i];
        mse += d * d;
    }
    mse /= (double)n;
    return mse == 0.0 ? INFINITY : 10.0 * log10(255.0 * 255.0 / mse);
}

/* Small deterministic generator (xorshift32) so that every run produces the
 * same noise and the same figures. */
static uint32_t rng_state = 2463534242u;

static double uniform01(void)
{
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return (rng_state >> 8) * (1.0 / 16777216.0);
}

/* Standard normal sample (Box-Muller). */
static double normal01(void)
{
    double u1 = uniform01(), u2 = uniform01();
    if (u1 < 1e-12)
        u1 = 1e-12;
    return sqrt(-2.0 * log(u1)) * cos(2.0 * 3.14159265358979323846 * u2);
}

/* Each pixel is replaced, with probability `density`, by 0 or 255. */
static GrayImage *add_impulse_noise(const GrayImage *img, double density)
{
    GrayImage *out = gray_clone(img);
    if (!out)
        return NULL;
    for (size_t i = 0; i < (size_t)out->width * out->height; i++)
        if (uniform01() < density)
            out->data[i] = uniform01() < 0.5 ? 0 : 255;
    return out;
}

/* Adds a centered Gaussian noise of standard deviation `sigma`. */
static GrayImage *add_gaussian_noise(const GrayImage *img, double sigma)
{
    GrayImage *out = gray_clone(img);
    if (!out)
        return NULL;
    for (size_t i = 0; i < (size_t)out->width * out->height; i++)
        out->data[i] = saturate_u8(out->data[i] + sigma * normal01());
    return out;
}

/* Copy of the w x h block whose top-left corner is (x0, y0), clipped to the
 * image. */
static GrayImage *crop(const GrayImage *img, int x0, int y0, int w, int h)
{
    if (x0 + w > img->width)
        w = img->width - x0;
    if (y0 + h > img->height)
        h = img->height - y0;
    GrayImage *out = gray_create(w, h);
    if (!out)
        return NULL;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            gray_set(out, x, y, gray_get(img, x0 + x, y0 + y));
    return out;
}

/* Synthetic test pattern: smooth gradient, sharp disc and square, thin
 * lines and a fine checkerboard, to exercise both smoothing and edges. */
static GrayImage *synthetic_image(void)
{
    const int n = 256;
    GrayImage *img = gray_create(n, n);
    if (!img)
        return NULL;
    for (int y = 0; y < n; y++)
        for (int x = 0; x < n; x++) {
            int v = 60 + (x + y) / 4;
            if ((x - 80) * (x - 80) + (y - 90) * (y - 90) < 45 * 45)
                v = 210;
            if (x >= 150 && x < 220 && y >= 40 && y < 110)
                v = 30;
            if (y >= 160 && y < 230 && x >= 30 && x < 120 && ((x / 4 + y / 4) % 2 == 0))
                v = 240;
            if (x >= 150 && x < 230 && y >= 150 && y < 230 && (x - 150) % 10 < 2)
                v = 20;
            img->data[(size_t)y * n + x] = (uint8_t)v;
        }
    return img;
}

/* Filters `noisy` with the three smoothing filters, saves the results as
 * <prefix>_mean3, <prefix>_gauss1 and <prefix>_median3 and prints their
 * PSNR against `clean`. Returns 0 on success. */
static int compare_denoisers(const GrayImage *clean, const GrayImage *noisy, const char *prefix)
{
    char name[64];
    int status = 0;

    Kernel *box = kernel_box(3);
    GrayImage *mean = box ? gray_convolve_saturate(noisy, box, BORDER_MIRROR) : NULL;
    GrayImage *gauss = gray_gaussian_blur(noisy, 1.0, BORDER_MIRROR);
    GrayImage *median = gray_median_filter(noisy, 3, BORDER_MIRROR);
    kernel_free(box);

    if (!mean || !gauss || !median) {
        fprintf(stderr, "out of memory\n");
        status = -1;
    } else {
        printf("  %-14s PSNR = %6.2f dB\n", "noisy", psnr(clean, noisy));
        printf("  %-14s PSNR = %6.2f dB\n", "mean 3x3", psnr(clean, mean));
        printf("  %-14s PSNR = %6.2f dB\n", "Gaussian s=1", psnr(clean, gauss));
        printf("  %-14s PSNR = %6.2f dB\n", "median 3x3", psnr(clean, median));

        snprintf(name, sizeof name, "%s_mean3", prefix);
        status |= save(mean, name);
        snprintf(name, sizeof name, "%s_gauss1", prefix);
        status |= save(gauss, name);
        snprintf(name, sizeof name, "%s_median3", prefix);
        status |= save(median, name);
    }

    gray_free(mean);
    gray_free(gauss);
    gray_free(median);
    return status;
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

    int status = save(img, "original");

    /* Interpolation: enlarge a central crop with both methods. */
    int cw = img->width < ZOOM_CROP ? img->width : ZOOM_CROP;
    int ch = img->height < ZOOM_CROP ? img->height : ZOOM_CROP;
    GrayImage *patch = crop(img, (img->width - cw) / 2, (img->height - ch) / 2, cw, ch);
    GrayImage *zoom_nn = patch ? gray_resize_nearest(patch, cw * ZOOM_FACTOR, ch * ZOOM_FACTOR) : NULL;
    GrayImage *zoom_bl = patch ? gray_resize_bilinear(patch, cw * ZOOM_FACTOR, ch * ZOOM_FACTOR) : NULL;
    GrayImage *rotated = gray_rotate_bilinear(img, 30.0, 128);
    status |= save(zoom_nn, "zoom_nearest");
    status |= save(zoom_bl, "zoom_bilinear");
    status |= save(rotated, "rotate_30");
    printf("Interpolation: %dx%d crop enlarged x%d (nearest, bilinear), rotation by 30 degrees\n",
           cw, ch, ZOOM_FACTOR);

    /* Convolution with a user-defined kernel: identity + Laplacian, which
     * enhances details (coefficients sum to 1, mean level preserved). */
    const double sharpen_coeffs[] = {0, -1, 0, -1, 5, -1, 0, -1, 0};
    Kernel *sharpen_k = kernel_from_array(3, 3, sharpen_coeffs);
    GrayImage *sharpened = sharpen_k ? gray_convolve_saturate(img, sharpen_k, BORDER_REPLICATE) : NULL;
    status |= save(sharpened, "sharpen");
    kernel_free(sharpen_k);
    printf("Convolution:   3x3 sharpening kernel\n\n");

    /* Smoothing filters against two kinds of noise. */
    GrayImage *impulse = add_impulse_noise(img, 0.10);
    GrayImage *gaussian = add_gaussian_noise(img, 20.0);
    status |= save(impulse, "noisy_impulse");
    status |= save(gaussian, "noisy_gaussian");

    if (impulse && gaussian) {
        printf("Salt and pepper noise (10 %%):\n");
        status |= compare_denoisers(img, impulse, "impulse");
        printf("\nGaussian noise (sigma = 20):\n");
        status |= compare_denoisers(img, gaussian, "gaussian");
    }

    if (status == 0)
        printf("\nResults written to %s/\n", out_dir);

    gray_free(img);
    gray_free(patch);
    gray_free(zoom_nn);
    gray_free(zoom_bl);
    gray_free(rotated);
    gray_free(sharpened);
    gray_free(impulse);
    gray_free(gaussian);
    return status == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
