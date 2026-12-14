# Interpolation and spatial filtering — results

Module: `include/filtering.h`, `src/filtering.c` (owner: Fomethe Maximilien).
Tests: `tests/test_filtering.c` (31 tests). Demo: `examples/filtering.c`.

The images below were produced by the demo program on `building.jpg`, a test
image from the OpenCV sample data (`samples/data/building.jpg`, Apache 2.0):

```bash
make
mkdir -p output
./build/examples/filtering building.jpg output
```

Run without arguments, the demo uses a built-in synthetic pattern instead, so
it works without any input file. Noise is generated with a fixed seed: the
figures below are reproducible.

## Bilinear interpolation

A 64x64 crop from the center of the image, enlarged 8 times.

| Nearest neighbor (pixel copy) | Bilinear (4 neighbors) |
|:---:|:---:|
| ![nearest](zoom_nearest.png) | ![bilinear](zoom_bilinear.png) |

Pixel copy produces visible 8x8 blocks. Bilinear interpolation weights the 4
surrounding pixels by their distance, which gives continuous gray levels
(the result is smooth but slightly blurred, since no new detail is created).

Rotation by 30 degrees, each output pixel being sampled at the inverse-rotated
position with bilinear interpolation (gray fill outside the source):

![rotation](rotate_30.png)

## 2D convolution

Convolution by the sharpening kernel
`[0 -1 0; -1 5 -1; 0 -1 0]` (identity minus the Laplacian). The coefficients
sum to 1, so the mean gray level is preserved while edges are accentuated.

| Original | Sharpened |
|:---:|:---:|
| ![original](original.png) | ![sharpen](sharpen.png) |

## Gaussian and median filters against impulse noise

10 % of the pixels replaced by 0 or 255 (salt and pepper noise), then filtered
with a 3x3 mean, a Gaussian (sigma = 1, 7x7 support) and a 3x3 median.

| Noisy | Mean 3x3 |
|:---:|:---:|
| ![noisy](noisy_impulse.png) | ![mean](impulse_mean3.png) |
| **Gaussian, sigma = 1** | **Median 3x3** |
| ![gaussian](impulse_gauss1.png) | ![median](impulse_median3.png) |

PSNR against the clean image (higher is better):

| Filter        | Salt and pepper (10 %) | Gaussian noise (sigma = 20) |
|---------------|-----------------------:|----------------------------:|
| none (noisy)  | 14.44 dB | 22.66 dB |
| mean 3x3      | 22.55 dB | 29.61 dB |
| Gaussian, s=1 | 23.28 dB | 29.59 dB |
| median 3x3    | **33.26 dB** | 28.52 dB |

Linear filters only spread an impulse over its neighbors: the noise becomes
gray spots instead of disappearing. The median discards the outliers of each
window and removes almost all of it while keeping edges sharp. On Gaussian
noise, where every pixel is slightly perturbed, averaging is the right tool
and the linear filters perform better.

## Implementation notes

- **Borders**: every neighborhood operation takes a `BorderMode`
  (`BORDER_CONSTANT` = zero padding, `REPLICATE`, `MIRROR`, `WRAP`). Borders
  are resolved through per-axis index tables, so no padded copy of the image
  is made and the inner loops contain no border logic.
- **Convolution vs correlation**: `float_convolve` follows the mathematical
  definition (kernel rotated by 180 degrees); `float_correlate` applies the
  mask as is. They differ only for non-symmetric kernels, which matters for
  derivative filters.
- **Gaussian**: separable, computed as two 1D passes of `2 * ceil(3 sigma) + 1`
  coefficients instead of one 2D pass (7 + 7 instead of 49 multiplications per
  pixel for sigma = 1). A test checks that the separable path matches the full
  2D convolution for every border mode.
- **Median**: sliding histogram (Huang, Yang and Tang, 1979). Moving the window
  by one pixel updates `2 * size` histogram entries and the running median
  moves by a few levels, so the cost grows linearly with the window size. A
  test compares it with a brute-force median on random images for sizes 3 to 9
  and every border mode.
- **Resizing**: pixel centers are aligned
  (`x_in = (x_out + 0.5) * w_in / w_out - 0.5`), which keeps the image
  centered and makes resizing to the same size an exact identity.
