/**
 * @file image_io.h
 * @brief Loading and saving images (PNG, JPEG, BMP, PGM/PPM).
 *
 * Loading accepts PNG, JPEG, BMP and PGM/PPM (binary P5/P6).
 * Saving picks the format from the file extension:
 *   .png, .bmp, .jpg/.jpeg, .pgm/.ppm/.pnm (grayscale is written as P5, color as P6).
 *
 * Save results as PNG: JPEG compression alters pixel values.
 *
 * On failure, load functions return NULL and save functions return -1;
 * image_last_error() then describes what went wrong.
 */
#ifndef IMAGE_IO_H
#define IMAGE_IO_H

#include "image.h"

/** Loads a color image. A grayscale file is loaded with R = G = B. */
RgbImage *rgb_load(const char *path);

/** Loads an image and converts it to grayscale (BT.601 luminance).
 *  A grayscale file keeps exactly its values. */
GrayImage *gray_load(const char *path);

/** Saves a grayscale image. Returns 0 on success, -1 on failure. */
int gray_save(const GrayImage *img, const char *path);

/** Saves a color image. Returns 0 on success, -1 on failure. */
int rgb_save(const RgbImage *img, const char *path);

/** Saves a binary image (object in white, background in black).
 *  Returns 0 on success, -1 on failure. */
int binary_save(const BinaryImage *img, const char *path);

/** Message describing the last load/save error. */
const char *image_last_error(void);

#endif /* IMAGE_IO_H */
