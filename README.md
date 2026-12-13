# Image Processing in C

Team project: 20 image processing features, implemented by hand in C (C11).
The [stb](https://github.com/nothings/stb) single-header libraries (`third_party/`) are used
**only** to read and write image files. Nothing else needs to be installed.

## Prerequisites: a C compiler, `make` and `git`

### Ubuntu / Linux

```bash
sudo apt update
sudo apt install -y build-essential git
```

`build-essential` installs `gcc` and `make`.

### Windows

Choose **one** of the two options.

**Option A — WSL (recommended, same commands as Ubuntu)**

1. Open PowerShell **as administrator** and run `wsl --install`, then restart the computer.
2. Open the **Ubuntu** app from the Start menu and create your Linux user.
3. Follow the Ubuntu instructions above inside that terminal.

**Option B — MSYS2 (native Windows)**

1. Download and install MSYS2 from <https://www.msys2.org>.
2. Open the **MSYS2 UCRT64** terminal (not "MSYS2 MSYS") and run:
   ```bash
   pacman -Syu
   pacman -S --needed mingw-w64-ucrt-x86_64-gcc make git
   ```
3. Always build the project from the **MSYS2 UCRT64** terminal.
   Programs are produced as `.exe` files, but you can run them exactly as shown below
   (e.g. `./build/examples/demo_j1`).

### Check the installation (all systems)

```bash
gcc --version
make --version
git --version
```

All three commands must print a version number.

**Recommended editor:** VS Code with the **C/C++** extension (Microsoft).

## Getting started

```bash
git clone https://github.com/nuoremac/IMAGES-TREATMENT.git
cd IMAGES-TREATMENT
make                                   # build the library and the examples
make test                              # build and run all tests
mkdir -p output
./build/examples/demo_j1               # demo on a synthetic image
./build/examples/demo_j1 my_image.png  # demo on your own image
make clean                             # remove the build/ folder
```

## Layout

| Path                                   | Contents                                          | Owner              |
|----------------------------------------|---------------------------------------------------|--------------------|
| `include/image.h`, `src/image.c`       | image structures, pixel access, borders, conversions | shared core (J1) |
| `include/image_io.h`, `src/image_io.c` | loading / saving                                  | shared core (J1)   |
| `basic.h` / `basic.c`                  | histogram, luminance, contrast, linear transform, equalization | Ossombe Raoul |
| `filtering.h` / `filtering.c`          | bilinear interpolation, 2D convolution, Gaussian, median | Fomethe Maximilien |
| `morphology.h` / `morphology.c`        | connected components, erosion, dilation, opening, closing | Raphael Tchihale |
| `edges.h` / `edges.c`                  | Prewitt, Sobel, Laplacian                          | Mogou Lybawo      |
| `segmentation.h` / `segmentation.c`    | single and multiple thresholding, Otsu, K-means    | Mbah Moffo        |
| `frequency.h` / `frequency.c`          | 2D FFT, IFFT, low-pass / high-pass filters         | Meli Kuete        |
| `tests/`                               | unit tests (`test.h` = small test helpers)         | everyone          |
| `examples/`                            | demo programs                                      | everyone          |
| `third_party/`                         | stb_image / stb_image_write (do not modify)        | —                 |

Each member's header is in `include/` and their source file in `src/`.

**Each member only edits their own files:** `include/<module>.h`, `src/<module>.c`,
`tests/test_<module>.c` and `examples/<module>.c`. The `Makefile` picks up new files
automatically, so there is no need to touch it.

## Conventions

- `x` = column, `y` = row, origin `(0, 0)` at the top-left; pixels are stored row by row:
  pixel `(x, y)` is `img->data[y * img->width + x]`.
- Image types (all have the fields `width`, `height`, `data`):

  | Type          | Pixel      | Use |
  |---------------|------------|-----|
  | `GrayImage`   | `uint8_t`  | grayscale 0..255 |
  | `FloatImage`  | `double`   | intermediate computations (convolution, gradients, FFT) |
  | `RgbImage`    | `Rgb` (`r`, `g`, `b`) | color |
  | `BinaryImage` | `uint8_t`  | masks: `1` = object, `0` = background |
  | `LabelImage`  | `uint32_t` | component labels (`0` = background) |

- **Memory:** every function that returns an image allocates a **new** one (or returns `NULL` on
  failure). The caller must free it with the matching `*_free` function. Functions never modify
  their input image.
- **Naming:** functions are prefixed by the type they work on (`gray_...`, `float_...`, `rgb_...`)
  or named `<from>_to_<to>` for conversions.

## Core API

```c
#include "image.h"
#include "image_io.h"

/* Creation / destruction */
GrayImage *img  = gray_create(640, 480);   /* filled with 0 (black) */
GrayImage *copy = gray_clone(img);
gray_free(copy);                           /* also: float_, rgb_, binary_, label_ */

/* Pixel access (an assert fails if (x, y) is outside the image) */
uint8_t v = gray_get(img, x, y);
gray_set(img, x, y, 255);
in_bounds(img->width, img->height, x, y);  /* 1 inside, 0 outside */

/* Neighborhoods: value of a pixel that may be outside the image */
gray_get_border(img, x - 1, y, BORDER_REPLICATE, 0);
/* modes: BORDER_CONSTANT (returns the last argument), BORDER_REPLICATE, BORDER_MIRROR, BORDER_WRAP
   also: float_get_border, binary_get_border, and border_index() for any other type */

/* Conversions (each returns a new image) */
GrayImage   *gray = rgb_to_gray(rgb);           /* BT.601: 0.299 R + 0.587 G + 0.114 B */
RgbImage    *rgb2 = gray_to_rgb(gray);
FloatImage  *f    = gray_to_float(gray);        /* for computations */
GrayImage   *g1   = float_to_gray_saturate(f);  /* round + clamp to 0..255 */
GrayImage   *g2   = float_to_gray_normalized(f);/* min -> 0, max -> 255 (gradients, spectra) */
GrayImage   *g3   = binary_to_gray(mask);       /* 1 -> 255, 0 -> 0 */
uint8_t      s    = saturate_u8(-12.7);         /* -> 0 */

/* Files: PNG, JPEG, BMP, PGM/PPM (format chosen from the extension) */
GrayImage *in = gray_load("input.png");         /* NULL on failure */
if (!in) fprintf(stderr, "%s\n", image_last_error());
gray_save(in, "output/result.png");             /* 0 on success, -1 on failure */
rgb_save(rgb, "output/result.png");
binary_save(mask, "output/mask.png");
```

Save results as **PNG**: JPEG compression alters pixel values. The output folder must exist.

## Writing tests

Create `tests/test_<module>.c`; `make test` builds and runs it automatically.

```c
#include "basic.h"
#include "test.h"

static void test_histogram_of_black_image(void)
{
    GrayImage *img = gray_create(4, 4);
    /* ... */
    CHECK_EQ_INT(gray_get(img, 0, 0), 0);
    CHECK_NEAR(3.14159, 3.14, 0.01);
    CHECK(img != NULL);
    gray_free(img);
}

int main(void)
{
    RUN_TEST(test_histogram_of_black_image);
    return TEST_REPORT();
}
```

## Deliverables for each member

1. Documented code: a comment on every public function in `include/<module>.h`, the
   implementation in `src/<module>.c`.
2. Unit tests in `tests/test_<module>.c`.
3. An example `examples/<module>.c` that loads an image, applies the processing, and saves the
   results in `output/`.

Before every `git push`: `make clean && make && make test` (no warnings, all tests passing),
then `git pull --rebase`.
