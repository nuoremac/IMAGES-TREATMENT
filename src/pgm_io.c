/**
 * @file pgm_io.c
 * @brief Minimal binary PGM (P5) reader/writer. See pgm_io.h.
 */

#include "pgm_io.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>

/**
 * @brief Read the next unsigned integer of a PGM header, skipping blanks
 *        and '#' comments.
 * @return The value, or -1 on error / EOF.
 */
static long read_header_int(FILE *f)
{
    int c = fgetc(f);
    for (;;) {
        if (c == EOF) {
            return -1;
        }
        if (c == '#') {
            while (c != '\n' && c != EOF) {
                c = fgetc(f);
            }
        } else if (isspace(c)) {
            c = fgetc(f);
        } else {
            break;
        }
    }
    if (!isdigit(c)) {
        return -1;
    }
    long value = 0;
    while (isdigit(c)) {
        value = value * 10 + (c - '0');
        if (value > 1000000L) {
            return -1;
        }
        c = fgetc(f);
    }
    /* The single whitespace byte after the last header field is consumed
     * by the loop above (c holds it); nothing to push back. */
    return value;
}

unsigned char *pgm_read(const char *path, int *width, int *height)
{
    if (path == NULL || width == NULL || height == NULL) {
        return NULL;
    }
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        return NULL;
    }

    unsigned char *data = NULL;
    if (fgetc(f) != 'P' || fgetc(f) != '5') {
        goto fail;
    }
    long w = read_header_int(f);
    long h = read_header_int(f);
    long maxval = read_header_int(f);
    if (w <= 0 || h <= 0 || maxval != 255) {
        goto fail;
    }

    size_t n = (size_t)w * (size_t)h;
    data = (unsigned char *)malloc(n);
    if (data == NULL) {
        goto fail;
    }
    if (fread(data, 1, n, f) != n) {
        goto fail;
    }

    fclose(f);
    *width = (int)w;
    *height = (int)h;
    return data;

fail:
    free(data);
    fclose(f);
    return NULL;
}

int pgm_write(const char *path, const unsigned char *data, int width, int height)
{
    if (path == NULL || data == NULL || width <= 0 || height <= 0) {
        return -1;
    }
    FILE *f = fopen(path, "wb");
    if (f == NULL) {
        return -1;
    }
    size_t n = (size_t)width * (size_t)height;
    int ok = fprintf(f, "P5\n%d %d\n255\n", width, height) > 0
          && fwrite(data, 1, n, f) == n;
    if (fclose(f) != 0) {
        ok = 0;
    }
    return ok ? 0 : -1;
}
