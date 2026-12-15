/**
 * @file test_edge_filters.c
 * @brief Unit tests for the Prewitt, Sobel and Laplacian filters.
 *
 * Self-contained (no test framework): every check increments a global counter
 * and failures are reported with file and line. The process exit code is 0
 * only if all checks pass.
 *
 * Expected values were computed by hand from the kernels (see comments).
 */

#include "edge_filters.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_checks = 0;
static int g_failures = 0;

#define CHECK(cond)                                                          \
    do {                                                                     \
        ++g_checks;                                                          \
        if (!(cond)) {                                                       \
            ++g_failures;                                                    \
            fprintf(stderr, "  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);\
        }                                                                    \
    } while (0)

#define CHECK_PIXEL(img, w, x, y, expected)                                  \
    do {                                                                     \
        ++g_checks;                                                          \
        int got_ = (img)[(y) * (w) + (x)];                                   \
        if (got_ != (expected)) {                                            \
            ++g_failures;                                                    \
            fprintf(stderr, "  FAIL %s:%d: pixel (%d,%d) = %d, expected %d\n",\
                    __FILE__, __LINE__, (int)(x), (int)(y), got_,            \
                    (int)(expected));                                        \
        }                                                                    \
    } while (0)

/* ------------------------------------------------------------------------ */
/* Image builders                                                            */
/* ------------------------------------------------------------------------ */

/** Image filled with a constant value. */
static void fill(unsigned char *img, int w, int h, unsigned char v)
{
    memset(img, v, (size_t)w * (size_t)h);
}

/** Vertical step: columns x < split are 0, the others are `high`. */
static void vertical_step(unsigned char *img, int w, int h, int split,
                          unsigned char high)
{
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            img[y * w + x] = (x < split) ? 0 : high;
}

/** Horizontal step: rows y < split are 0, the others are `high`. */
static void horizontal_step(unsigned char *img, int w, int h, int split,
                            unsigned char high)
{
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            img[y * w + x] = (y < split) ? 0 : high;
}

/** Transpose a w x h image into a h x w image. */
static void transpose(const unsigned char *src, unsigned char *dst, int w, int h)
{
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            dst[x * h + y] = src[y * w + x];
}

/* ------------------------------------------------------------------------ */
/* Tests                                                                     */
/* ------------------------------------------------------------------------ */

static void test_invalid_arguments(void)
{
    unsigned char a[16] = {0}, b[16] = {0};

    CHECK(prewitt_filter(NULL, b, 4, 4) == EDGE_ERR_NULL);
    CHECK(sobel_filter(a, NULL, 4, 4) == EDGE_ERR_NULL);
    CHECK(laplacian_filter(NULL, NULL, 4, 4, 4) == EDGE_ERR_NULL);
    CHECK(edge_threshold(NULL, b, 4, 4, 10) == EDGE_ERR_NULL);

    CHECK(prewitt_filter(a, b, 0, 4) == EDGE_ERR_SIZE);
    CHECK(sobel_filter(a, b, 4, -1) == EDGE_ERR_SIZE);
    CHECK(laplacian_filter(a, b, 0, 0, 8) == EDGE_ERR_SIZE);
    CHECK(edge_threshold(a, b, 4, 0, 10) == EDGE_ERR_SIZE);

    CHECK(prewitt_filter(a, a, 4, 4) == EDGE_ERR_ALIAS);
    CHECK(sobel_filter(a, a, 4, 4) == EDGE_ERR_ALIAS);
    CHECK(laplacian_filter(a, a, 4, 4, 4) == EDGE_ERR_ALIAS);

    CHECK(laplacian_filter(a, b, 4, 4, 6) == EDGE_ERR_PARAM);
    CHECK(laplacian_filter(a, b, 4, 4, 0) == EDGE_ERR_PARAM);
    CHECK(edge_threshold(a, b, 4, 4, -1) == EDGE_ERR_PARAM);
    CHECK(edge_threshold(a, b, 4, 4, 256) == EDGE_ERR_PARAM);

    CHECK(prewitt_filter(a, b, 4, 4) == EDGE_OK);
}

static void test_status_strings(void)
{
    CHECK(edge_status_string(EDGE_OK) != NULL);
    CHECK(edge_status_string(EDGE_ERR_NULL) != NULL);
    CHECK(edge_status_string(EDGE_ERR_SIZE) != NULL);
    CHECK(edge_status_string(EDGE_ERR_ALIAS) != NULL);
    CHECK(edge_status_string(EDGE_ERR_PARAM) != NULL);
    CHECK(edge_status_string((EdgeStatus)-99) != NULL);
}

/* A constant image has no edge. This also validates the border policy:
 * with zero padding, the borders of a bright constant image would respond. */
static void test_constant_image_has_no_edges(void)
{
    const int sizes[][2] = { {8, 8}, {1, 1}, {1, 5}, {5, 1}, {2, 2}, {7, 3} };
    for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; ++s) {
        int w = sizes[s][0], h = sizes[s][1];
        unsigned char *src = malloc((size_t)w * h);
        unsigned char *dst = malloc((size_t)w * h);
        fill(src, w, h, 100);

        int ok = 1;
        EdgeStatus r[4];
        r[0] = prewitt_filter(src, dst, w, h);
        for (int i = 0; i < w * h; ++i) ok &= (dst[i] == 0);
        r[1] = sobel_filter(src, dst, w, h);
        for (int i = 0; i < w * h; ++i) ok &= (dst[i] == 0);
        r[2] = laplacian_filter(src, dst, w, h, 4);
        for (int i = 0; i < w * h; ++i) ok &= (dst[i] == 0);
        r[3] = laplacian_filter(src, dst, w, h, 8);
        for (int i = 0; i < w * h; ++i) ok &= (dst[i] == 0);

        CHECK(r[0] == EDGE_OK && r[1] == EDGE_OK && r[2] == EDGE_OK && r[3] == EDGE_OK);
        CHECK(ok);
        free(src);
        free(dst);
    }
}

/* Vertical step 0 -> 10 between columns 3 and 4.
 * Prewitt: Gx = 3 * 10 = 30 on columns 3 and 4, Gy = 0   -> 30.
 * Sobel:   Gx = (1 + 2 + 1) * 10 = 40                     -> 40.
 * Every other column, and the top/bottom borders, give 0. */
static void test_vertical_step_gradient(void)
{
    enum { W = 8, H = 6 };
    unsigned char src[W * H], dst[W * H];
    vertical_step(src, W, H, 4, 10);

    CHECK(prewitt_filter(src, dst, W, H) == EDGE_OK);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
            CHECK_PIXEL(dst, W, x, y, (x == 3 || x == 4) ? 30 : 0);

    CHECK(sobel_filter(src, dst, W, H) == EDGE_OK);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
            CHECK_PIXEL(dst, W, x, y, (x == 3 || x == 4) ? 40 : 0);
}

/* Same as above rotated: tests the Gy kernel. */
static void test_horizontal_step_gradient(void)
{
    enum { W = 6, H = 8 };
    unsigned char src[W * H], dst[W * H];
    horizontal_step(src, W, H, 4, 10);

    CHECK(prewitt_filter(src, dst, W, H) == EDGE_OK);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
            CHECK_PIXEL(dst, W, x, y, (y == 3 || y == 4) ? 30 : 0);

    CHECK(sobel_filter(src, dst, W, H) == EDGE_OK);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
            CHECK_PIXEL(dst, W, x, y, (y == 3 || y == 4) ? 40 : 0);
}

/* Vertical step 0 -> 10.
 * 4-connectivity, x = 3: left 0 + right 10 + up 0 + down 0 - 4*0   =  10
 *                  x = 4: left 0 + right 10 + up 10 + down 10 - 40 = -10
 * 8-connectivity, x = 3: 3 right neighbours at 10, rest 0          =  30
 *                  x = 4: 3 left at 0, 5 others at 10, - 8*10      = -30
 * The output is the absolute value. */
static void test_vertical_step_laplacian(void)
{
    enum { W = 8, H = 6 };
    unsigned char src[W * H], dst[W * H];
    vertical_step(src, W, H, 4, 10);

    CHECK(laplacian_filter(src, dst, W, H, 4) == EDGE_OK);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
            CHECK_PIXEL(dst, W, x, y, (x == 3 || x == 4) ? 10 : 0);

    CHECK(laplacian_filter(src, dst, W, H, 8) == EDGE_OK);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
            CHECK_PIXEL(dst, W, x, y, (x == 3 || x == 4) ? 30 : 0);
}

/* Single bright pixel (value 10) at the centre (2, 2) of a 5x5 image. */
static void test_impulse_response(void)
{
    enum { W = 5, H = 5 };
    unsigned char src[W * H], dst[W * H];
    fill(src, W, H, 0);
    src[2 * W + 2] = 10;

    /* Prewitt: the impulse enters a neighbour's window with weight 1.
     * Side neighbours: |G| = 10. Diagonal neighbours: Gx = Gy = 10,
     * |G| = sqrt(200) = 14.14 -> 14. The centre pixel itself sits on the
     * zero-weight row/column of both kernels -> 0. */
    CHECK(prewitt_filter(src, dst, W, H) == EDGE_OK);
    CHECK_PIXEL(dst, W, 2, 2, 0);
    CHECK_PIXEL(dst, W, 1, 2, 10);
    CHECK_PIXEL(dst, W, 3, 2, 10);
    CHECK_PIXEL(dst, W, 2, 1, 10);
    CHECK_PIXEL(dst, W, 2, 3, 10);
    CHECK_PIXEL(dst, W, 1, 1, 14);
    CHECK_PIXEL(dst, W, 3, 3, 14);
    CHECK_PIXEL(dst, W, 0, 0, 0);
    CHECK_PIXEL(dst, W, 4, 4, 0);

    /* Sobel: side neighbours see the impulse with weight 2 -> 20;
     * diagonal neighbours see it with weight 1 on both axes -> 14. */
    CHECK(sobel_filter(src, dst, W, H) == EDGE_OK);
    CHECK_PIXEL(dst, W, 2, 2, 0);
    CHECK_PIXEL(dst, W, 1, 2, 20);
    CHECK_PIXEL(dst, W, 3, 2, 20);
    CHECK_PIXEL(dst, W, 2, 1, 20);
    CHECK_PIXEL(dst, W, 2, 3, 20);
    CHECK_PIXEL(dst, W, 1, 1, 14);
    CHECK_PIXEL(dst, W, 3, 1, 14);
    CHECK_PIXEL(dst, W, 0, 0, 0);

    /* Laplacian 4: centre |-4 * 10| = 40, the 4 side neighbours 10,
     * diagonals are not in the kernel -> 0. */
    CHECK(laplacian_filter(src, dst, W, H, 4) == EDGE_OK);
    CHECK_PIXEL(dst, W, 2, 2, 40);
    CHECK_PIXEL(dst, W, 1, 2, 10);
    CHECK_PIXEL(dst, W, 3, 2, 10);
    CHECK_PIXEL(dst, W, 2, 1, 10);
    CHECK_PIXEL(dst, W, 2, 3, 10);
    CHECK_PIXEL(dst, W, 1, 1, 0);
    CHECK_PIXEL(dst, W, 0, 0, 0);

    /* Laplacian 8: centre |-8 * 10| = 80, all 8 neighbours 10. */
    CHECK(laplacian_filter(src, dst, W, H, 8) == EDGE_OK);
    CHECK_PIXEL(dst, W, 2, 2, 80);
    CHECK_PIXEL(dst, W, 1, 1, 10);
    CHECK_PIXEL(dst, W, 3, 1, 10);
    CHECK_PIXEL(dst, W, 1, 2, 10);
    CHECK_PIXEL(dst, W, 2, 3, 10);
    CHECK_PIXEL(dst, W, 0, 0, 0);
    CHECK_PIXEL(dst, W, 4, 2, 0);
}

/* A full-contrast step overflows 8 bits and must saturate at 255. */
static void test_saturation(void)
{
    enum { W = 8, H = 4 };
    unsigned char src[W * H], dst[W * H];
    vertical_step(src, W, H, 4, 255);

    CHECK(prewitt_filter(src, dst, W, H) == EDGE_OK);
    CHECK_PIXEL(dst, W, 3, 1, 255);
    CHECK_PIXEL(dst, W, 4, 1, 255);
    CHECK_PIXEL(dst, W, 0, 1, 0);

    CHECK(sobel_filter(src, dst, W, H) == EDGE_OK);
    CHECK_PIXEL(dst, W, 3, 1, 255);
    CHECK_PIXEL(dst, W, 4, 1, 255);

    CHECK(laplacian_filter(src, dst, W, H, 8) == EDGE_OK);
    CHECK_PIXEL(dst, W, 3, 1, 255);
    CHECK_PIXEL(dst, W, 4, 1, 255);
}

/* Transposing the input must transpose the output: none of the operators
 * favours a direction in the magnitude they return. */
static void test_transpose_symmetry(void)
{
    enum { W = 7, H = 5 };
    unsigned char src[W * H], srcT[H * W];
    unsigned char out[W * H], outT[H * W], expect[H * W];

    unsigned int seed = 12345u; /* deterministic LCG */
    for (int i = 0; i < W * H; ++i) {
        seed = seed * 1664525u + 1013904223u;
        src[i] = (unsigned char)(seed >> 24);
    }
    transpose(src, srcT, W, H);

    CHECK(prewitt_filter(src, out, W, H) == EDGE_OK);
    CHECK(prewitt_filter(srcT, outT, H, W) == EDGE_OK);
    transpose(out, expect, W, H);
    CHECK(memcmp(outT, expect, sizeof expect) == 0);

    CHECK(sobel_filter(src, out, W, H) == EDGE_OK);
    CHECK(sobel_filter(srcT, outT, H, W) == EDGE_OK);
    transpose(out, expect, W, H);
    CHECK(memcmp(outT, expect, sizeof expect) == 0);

    CHECK(laplacian_filter(src, out, W, H, 4) == EDGE_OK);
    CHECK(laplacian_filter(srcT, outT, H, W, 4) == EDGE_OK);
    transpose(out, expect, W, H);
    CHECK(memcmp(outT, expect, sizeof expect) == 0);

    CHECK(laplacian_filter(src, out, W, H, 8) == EDGE_OK);
    CHECK(laplacian_filter(srcT, outT, H, W, 8) == EDGE_OK);
    transpose(out, expect, W, H);
    CHECK(memcmp(outT, expect, sizeof expect) == 0);
}

static void test_threshold(void)
{
    unsigned char src[6] = { 0, 9, 10, 11, 128, 255 };
    unsigned char dst[6];

    CHECK(edge_threshold(src, dst, 3, 2, 10) == EDGE_OK);
    CHECK(dst[0] == 0 && dst[1] == 0 && dst[2] == 255 &&
          dst[3] == 255 && dst[4] == 255 && dst[5] == 255);

    /* Boundary thresholds. */
    CHECK(edge_threshold(src, dst, 6, 1, 0) == EDGE_OK);
    for (int i = 0; i < 6; ++i) CHECK(dst[i] == 255);
    CHECK(edge_threshold(src, dst, 6, 1, 255) == EDGE_OK);
    for (int i = 0; i < 5; ++i) CHECK(dst[i] == 0);
    CHECK(dst[5] == 255);

    /* In-place use is explicitly allowed for the threshold. */
    CHECK(edge_threshold(src, src, 6, 1, 128) == EDGE_OK);
    CHECK(src[0] == 0 && src[3] == 0 && src[4] == 255 && src[5] == 255);
}

/* The filters must not write outside the destination buffer. */
static void test_no_buffer_overrun(void)
{
    enum { W = 5, H = 4, GUARD = 16 };
    unsigned char src[W * H];
    unsigned char buf[GUARD + W * H + GUARD];
    unsigned char *dst = buf + GUARD;

    vertical_step(src, W, H, 2, 200);
    memset(buf, 0xAB, sizeof buf);

    CHECK(prewitt_filter(src, dst, W, H) == EDGE_OK);
    CHECK(sobel_filter(src, dst, W, H) == EDGE_OK);
    CHECK(laplacian_filter(src, dst, W, H, 4) == EDGE_OK);
    CHECK(laplacian_filter(src, dst, W, H, 8) == EDGE_OK);
    CHECK(edge_threshold(src, dst, W, H, 100) == EDGE_OK);

    int guards_intact = 1;
    for (int i = 0; i < GUARD; ++i) {
        guards_intact &= (buf[i] == 0xAB);
        guards_intact &= (buf[GUARD + W * H + i] == 0xAB);
    }
    CHECK(guards_intact);
}

/* ------------------------------------------------------------------------ */

typedef void (*TestFn)(void);

int main(void)
{
    static const struct { const char *name; TestFn fn; } tests[] = {
        { "invalid arguments",            test_invalid_arguments },
        { "status strings",               test_status_strings },
        { "constant image has no edges",  test_constant_image_has_no_edges },
        { "vertical step (Prewitt/Sobel)",test_vertical_step_gradient },
        { "horizontal step (Prewitt/Sobel)", test_horizontal_step_gradient },
        { "vertical step (Laplacian)",    test_vertical_step_laplacian },
        { "impulse response",             test_impulse_response },
        { "saturation at 255",            test_saturation },
        { "transpose symmetry",           test_transpose_symmetry },
        { "threshold",                    test_threshold },
        { "no buffer overrun",            test_no_buffer_overrun },
    };

    for (size_t i = 0; i < sizeof tests / sizeof tests[0]; ++i) {
        int before = g_failures;
        tests[i].fn();
        printf("[%s] %s\n", g_failures == before ? " OK " : "FAIL", tests[i].name);
    }

    printf("\n%d checks, %d failure(s)\n", g_checks, g_failures);
    return g_failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
