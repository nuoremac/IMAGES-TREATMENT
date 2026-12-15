# Edge detection filters: Prewitt, Sobel, Laplacian

C99 implementation of three classic spatial edge detectors for 8-bit grayscale
images, with unit tests and a runnable example.

| Filter    | Derivative | Output                          | Notes                                   |
|-----------|-----------|---------------------------------|-----------------------------------------|
| Prewitt   | 1st order | `sqrt(Gx² + Gy²)`               | uniform smoothing                       |
| Sobel     | 1st order | `sqrt(Gx² + Gy²)`               | weighted smoothing, more noise-robust   |
| Laplacian | 2nd order | `abs(response)`, 4 or 8 neighbours | isotropic, very sensitive to noise   |

## Layout

```
include/edge_filters.h    public API (documented)
include/pgm_io.h          minimal PGM reader/writer used by the example
src/edge_filters.c        Prewitt, Sobel, Laplacian, thresholding
src/pgm_io.c
tests/test_edge_filters.c unit tests (no external framework)
examples/example_edges.c  demo program
docs/example_result.png   result of the example
Makefile
```

## Build, test, run

```sh
make            # build tests and example (-Wall -Wextra -Wpedantic -Werror)
make test       # run the unit tests
make example    # writes PGM results into output/
./build/example_edges my_image.pgm out_dir   # use your own binary PGM (P5)
```

## API

All filters take raw row-major buffers (`pixel(x, y) = buf[y * width + x]`),
so they plug into any image structure without conversion.

```c
EdgeStatus prewitt_filter  (const unsigned char *src, unsigned char *dst, int width, int height);
EdgeStatus sobel_filter    (const unsigned char *src, unsigned char *dst, int width, int height);
EdgeStatus laplacian_filter(const unsigned char *src, unsigned char *dst, int width, int height, int connectivity /* 4 or 8 */);
EdgeStatus edge_threshold  (const unsigned char *src, unsigned char *dst, int width, int height, int threshold);
```

Conventions:

- **Borders:** out-of-image pixels are replaced by the nearest border pixel, so a
  constant image gives no response, even on its borders.
- **Output:** rounded and saturated to `[0, 255]`.
- **Errors:** every function returns an `EdgeStatus` (`EDGE_OK`, `EDGE_ERR_NULL`,
  `EDGE_ERR_SIZE`, `EDGE_ERR_ALIAS`, `EDGE_ERR_PARAM`); see `edge_status_string()`.
- `src` and `dst` must be different buffers (except for `edge_threshold`).

## Example result

Synthetic scene (gradient background, rectangle, disc, light noise):

![Example result](docs/example_result.png)

The Prewitt and Sobel responses are close; the Laplacian responds strongly to
noise (8-connectivity most of all), which is why it is usually applied after a
Gaussian smoothing (Laplacian of Gaussian).

## Tests

`tests/test_edge_filters.c` checks, with hand-computed expected values:
invalid arguments, constant images (border policy), vertical and horizontal
steps, impulse response, saturation, transpose symmetry, thresholding and
absence of buffer overruns. The suite also passes under
`-fsanitize=address,undefined`.

## Delivery (team workflow)

```sh
git clone https://github.com/nuoremac/IMAGESTREATMENT.git
cd IMAGESTREATMENT
git checkout -b Ulrich/edge-detection-filters
# copy this folder into the repository, then:
git add edge_detection
git commit -m "Add Prewitt, Sobel and Laplacian edge filters with tests and example"
git push -u origin Ulrich/edge-detection-filters
```
