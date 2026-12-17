/**
 * @file segmentation.h
 * @brief Segmentation: thresholding, Otsu's method and K-means clustering.
 *
 * Class maps are returned as LabelImage: each pixel holds a class index in
 * 0..k-1 (here 0 is an ordinary class, not necessarily the background).
 * Every returned image is new and must be freed by the caller.
 */
#ifndef SEGMENTATION_H
#define SEGMENTATION_H

#include <stddef.h>
#include <stdint.h>

#include "image.h"

/** Maximum number of classes. */
#define SEG_MAX_CLASSES 256

/**
 * Single threshold: a pixel is 1 if its value is >= t, 0 otherwise.
 * Returns NULL if img is NULL or on allocation failure.
 */
BinaryImage *gray_threshold(const GrayImage *img, uint8_t t);

/**
 * Multiple thresholding: `count` thresholds give `count + 1` classes.
 * The class of a pixel is the number of thresholds <= its value.
 * Thresholds must be strictly increasing and 1 <= count < SEG_MAX_CLASSES.
 * Returns NULL on invalid arguments or allocation failure.
 */
LabelImage *gray_multi_threshold(const GrayImage *img,
                                 const uint8_t *thresholds, size_t count);

/**
 * Otsu's threshold T: splits the histogram into [0, T-1] and [T, 255] with
 * minimal intra-class variance. If several T are equally good, the smallest
 * one is returned. A uniform image gives 0. Returns -1 if img is NULL.
 */
int gray_otsu_value(const GrayImage *img);

/**
 * Binarizes img with Otsu's threshold. If t_out is not NULL, it receives the
 * threshold used. Returns NULL on failure.
 */
BinaryImage *gray_threshold_otsu(const GrayImage *img, uint8_t *t_out);

/**
 * K-means on gray levels. Centers start evenly spread between the darkest and
 * brightest levels, so the result is reproducible and classes are ordered from
 * dark (0) to bright (k-1). A class may stay empty if the image has fewer than
 * k distinct levels.
 *
 * @param k        number of classes, 1..SEG_MAX_CLASSES
 * @param max_iter maximum number of iterations, >= 1
 * @param centers  if not NULL, receives the k class centers
 * @return the class map, or NULL on invalid arguments or allocation failure
 */
LabelImage *gray_kmeans(const GrayImage *img, int k, int max_iter,
                        double *centers);

/**
 * K-means on RGB colors (Euclidean distance). The first center is the darkest
 * pixel, each next one is the pixel farthest from the centers already chosen,
 * so the result is reproducible. Parameters are those of gray_kmeans();
 * centers, if not NULL, receives k colors rounded to 8 bits.
 */
LabelImage *rgb_kmeans(const RgbImage *img, int k, int max_iter, Rgb *centers);

/**
 * Makes a class map visible: class c becomes gray level 255 * c / (k - 1)
 * (black if k is 1). Classes >= k are drawn white. Returns NULL on invalid
 * arguments or allocation failure.
 */
GrayImage *label_classes_to_gray(const LabelImage *classes, int k);

#endif /* SEGMENTATION_H */