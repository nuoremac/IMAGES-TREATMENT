/**
 * @file example_edges.c
 * @brief Demonstration of the Prewitt, Sobel and Laplacian edge filters.
 *
 * Usage:
 *   example_edges [input.pgm | -] [output_directory]
 *
 * - With no argument (or "-"), a synthetic 256x256 test scene is generated: a smooth
 *   horizontal gradient background, a bright rectangle, a disc, and a little
 *   deterministic noise (to show how the Laplacian amplifies noise).
 * - With an input binary PGM (P5), that image is processed instead.
 *
 * The program writes the following binary PGM files in the output directory
 * (default: "output"):
 *   input.pgm, prewitt.pgm, sobel.pgm, laplacian4.pgm, laplacian8.pgm,
 *   sobel_threshold.pgm
 */

#include "edge_filters.h"
#include "pgm_io.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SYNTH_SIZE 256

/** Build the synthetic test scene (SYNTH_SIZE x SYNTH_SIZE). */
static unsigned char *make_synthetic_scene(void)
{
    unsigned char *img = malloc((size_t)SYNTH_SIZE * SYNTH_SIZE);
    if (img == NULL) {
        return NULL;
    }

    unsigned int seed = 2024u; /* deterministic noise */
    for (int y = 0; y < SYNTH_SIZE; ++y) {
        for (int x = 0; x < SYNTH_SIZE; ++x) {
            int v = 40 + (x * 80) / SYNTH_SIZE;          /* gradient 40..120 */

            if (x >= 40 && x < 120 && y >= 50 && y < 130) {
                v = 220;                                 /* bright rectangle */
            }
            int dx = x - 180, dy = y - 170;
            if (dx * dx + dy * dy < 50 * 50) {
                v = 190;                                 /* disc */
            }

            seed = seed * 1664525u + 1013904223u;
            v += (int)((seed >> 24) % 9u) - 4;           /* noise in [-4, +4] */

            img[y * SYNTH_SIZE + x] =
                (unsigned char)(v < 0 ? 0 : (v > 255 ? 255 : v));
        }
    }
    return img;
}

/** Write one result, reporting errors on stderr. Returns 0 on success. */
static int save(const char *dir, const char *name, const unsigned char *data,
                int w, int h)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    if (pgm_write(path, data, w, h) != 0) {
        fprintf(stderr, "error: cannot write %s\n", path);
        return -1;
    }
    printf("  wrote %s\n", path);
    return 0;
}

/** Run one filter and abort on failure. */
#define RUN(call)                                                            \
    do {                                                                     \
        EdgeStatus st_ = (call);                                             \
        if (st_ != EDGE_OK) {                                                \
            fprintf(stderr, "error: %s failed: %s\n", #call,                 \
                    edge_status_string(st_));                                \
            goto cleanup;                                                    \
        }                                                                    \
    } while (0)

int main(int argc, char **argv)
{
    /* "-" (or no argument) selects the synthetic scene. */
    const char *input_path =
        (argc > 1 && strcmp(argv[1], "-") != 0) ? argv[1] : NULL;
    const char *out_dir = (argc > 2) ? argv[2] : "output";

    int w = SYNTH_SIZE, h = SYNTH_SIZE;
    int status = EXIT_FAILURE;
    unsigned char *src = NULL, *out = NULL;

    if (input_path != NULL) {
        src = pgm_read(input_path, &w, &h);
        if (src == NULL) {
            fprintf(stderr, "error: cannot read '%s' (expected binary P5 PGM, maxval 255)\n",
                    input_path);
            return EXIT_FAILURE;
        }
    } else {
        src = make_synthetic_scene();
        if (src == NULL) {
            fprintf(stderr, "error: out of memory\n");
            return EXIT_FAILURE;
        }
    }

    out = malloc((size_t)w * (size_t)h);
    if (out == NULL) {
        fprintf(stderr, "error: out of memory\n");
        goto cleanup;
    }

    printf("Processing a %dx%d image, results in '%s/'\n", w, h, out_dir);

    if (save(out_dir, "input.pgm", src, w, h) != 0) {
        fprintf(stderr, "hint: create the directory first (mkdir -p %s)\n", out_dir);
        goto cleanup;
    }

    RUN(prewitt_filter(src, out, w, h));
    if (save(out_dir, "prewitt.pgm", out, w, h) != 0) goto cleanup;

    RUN(sobel_filter(src, out, w, h));
    if (save(out_dir, "sobel.pgm", out, w, h) != 0) goto cleanup;
    RUN(edge_threshold(out, out, w, h, 100));
    if (save(out_dir, "sobel_threshold.pgm", out, w, h) != 0) goto cleanup;

    RUN(laplacian_filter(src, out, w, h, 4));
    if (save(out_dir, "laplacian4.pgm", out, w, h) != 0) goto cleanup;

    RUN(laplacian_filter(src, out, w, h, 8));
    if (save(out_dir, "laplacian8.pgm", out, w, h) != 0) goto cleanup;

    status = EXIT_SUCCESS;

cleanup:
    free(src);
    free(out);
    return status;
}
