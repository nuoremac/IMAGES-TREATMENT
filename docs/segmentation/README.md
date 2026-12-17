# Segmentation

Thresholding, Otsu's method and K-means clustering, implemented by hand in C11.

```mermaid
flowchart LR
    I[Input image] --> G[Grayscale]
    G --> T[Single threshold] --> B1[Binary mask]
    G --> M[Multiple thresholds] --> C1[Class map]
    G --> O[Otsu] --> B2[Binary mask]
    G --> K[Gray K-means] --> C2[Class map]
    I --> R[RGB K-means] --> C3[Class map]
```

## API

Declared in `include/segmentation.h`.

| Function | Input | Output |
|---|---|---|
| `gray_threshold` | gray image, `t` | `BinaryImage` |
| `gray_multi_threshold` | gray image, thresholds | `LabelImage` |
| `gray_otsu_value` | gray image | threshold (`-1` on error) |
| `gray_threshold_otsu` | gray image | `BinaryImage` |
| `gray_kmeans` | gray image, `k`, `max_iter` | `LabelImage` |
| `rgb_kmeans` | RGB image, `k`, `max_iter` | `LabelImage` |
| `label_classes_to_gray` | class map, `k` | `GrayImage` |

Returned images must be freed by the caller. Image functions return `NULL` on failure.

## Methods

**Single threshold.** A pixel is `1` if its value is `>= t`, else `0`.

**Multiple thresholds.** `n` increasing thresholds give classes `0..n`.

**Otsu.** Picks the threshold `T` minimizing the intra-class variance:

$$\sigma_w^2(T) = w_0\sigma_0^2 + w_1\sigma_1^2$$

The code maximizes the equivalent inter-class term $w_0 w_1 (\mu_0 - \mu_1)^2$.

**K-means.** Assigns each pixel to the nearest center, moves each center to the
mean of its class, and repeats until stable or `max_iter` is reached.

| Variant | Initialization |
|---|---|
| Gray | centers evenly spread between min and max |
| RGB | darkest pixel, then farthest-point selection |

Both are deterministic: the same input gives the same result.

## Usage

```bash
make
make test
mkdir -p output
./build/examples/segmentation my_image.png
```

## Results

| Input | Otsu |
|---|---|
| ![Input](input.png) | ![Otsu](otsu.png) |

| Multiple thresholds (85, 170) | RGB K-means (k = 3) |
|---|---|
| ![Multiple thresholds](multi_threshold.png) | ![K-means](kmeans_color.png) |

## Limitations

- A global threshold is sensitive to uneven lighting.
- The number of classes `k` must be chosen by the user.
- K-means depends on its initialization and may reach a local optimum.
- RGB farthest-point initialization is sensitive to outlier colors.
- Not implemented: adaptive thresholding, split-and-merge, region growing.