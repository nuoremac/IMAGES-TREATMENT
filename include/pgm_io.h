/**
 * @file pgm_io.h
 * @brief Minimal reader/writer for binary PGM (P5, 8-bit) grayscale images.
 *
 * Helper used by the example program so that the edge filters can be
 * demonstrated without any external image library.
 */

#ifndef PGM_IO_H
#define PGM_IO_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Read a binary PGM (P5) file with a maximum value of 255.
 *
 * Header comments (lines starting with '#') are supported.
 *
 * @param path   File to read.
 * @param width  Receives the image width.
 * @param height Receives the image height.
 * @return A malloc'ed buffer of width * height bytes (free() it), or NULL on
 *         any error (I/O failure, unsupported format, truncated file).
 */
unsigned char *pgm_read(const char *path, int *width, int *height);

/**
 * @brief Write a binary PGM (P5) file.
 *
 * @param path   File to create (overwritten if it exists).
 * @param data   Pixel buffer of width * height bytes.
 * @param width  Image width (> 0).
 * @param height Image height (> 0).
 * @return 0 on success, -1 on error.
 */
int pgm_write(const char *path, const unsigned char *data, int width, int height);

#ifdef __cplusplus
}
#endif

#endif /* PGM_IO_H */
