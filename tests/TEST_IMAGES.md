# Test Images

This document lists the TIFF test images used by the TiffCraft test suite,
grouped by source folder. For every image the table shows the image name,
dimensions, bits per sample, samples / photometric interpretation, compression,
planar configuration and whether the current version of TiffCraft supports it.

## `tests/imagecodecs-samples`

The 332-file upstream `cgohlke/imagecodecs-samples` TIFF corpus lives in its
own generated inventory,
[`tests/IMAGECODECS_TEST_IMAGES.md`](IMAGECODECS_TEST_IMAGES.md), and is not
reproduced here.

## `tests/libtiff-pics`

Sample images contributed by the libtiff project (fetched via the
`tests/libtiff-pics` submodule).

### Test image format table

The following table lists the test images.

| Image | Dimensions | Bits per sample | Samples / Photometric | Compression | Planar config | Tiled | TiffCraft support |
|---|---|---|---|---|---|---|---|
| `caspian.tif` | 279x220 | 64 bpp x3 | RGB (3 samples) | Deflate | Separate | No | ❌ Not supported |
| `cramps-tile.tif` | 800x607 | 8 bpp | Gray (1 sample) | None | Chunky | Yes (Tile 256x256) | ✅ Supported |
| `cramps.tif` | 800x607 | 8 bpp | Gray (1 sample) | PackBits | Chunky | No | ✅ Supported |
| `dscf0013.tif` | 640x480 | 8 bpp x3 | YCbCr (3 samples) | None | Chunky | No | ✅ Supported |
| `fax2d.tif` | 1728x1082 | 1 bpp | Gray (1 sample) | CCITT G3 | Chunky | No | ❌ Not supported |
| `g3test.tif` | 1728x1103 | 1 bpp | Gray (1 sample) | CCITT G3 | Chunky | No | ❌ Not supported |
| `jello.tif` | 256x192 | 8 bpp | Palette (1 sample) | PackBits | Chunky | No | ✅ Supported |
| `jim___ah.tif` | 664x813 | 1 bpp | Gray (1 sample) | None | Chunky | No | ✅ Supported |
| `jim___cg.tif` | 277x339 | 8 bpp | Gray (1 sample) | None | Chunky | No | ✅ Supported |
| `jim___dg.tif` | 277x339 | 8 bpp | Gray (1 sample) | None | Chunky | No | ✅ Supported |
| `jim___gg.tif` | 277x339 | 8 bpp | Gray (1 sample) | None | Chunky | No | ✅ Supported |
| `ladoga.tif` | 158x118 | 16 bpp | Gray (1 sample) | Deflate | Chunky | No | ❌ Not supported |
| `off_l16.tif` | 333x225 | 16 bpp | CIE L*a*b* (1 sample) | None | Chunky | No | ❌ Not supported |
| `off_luv24.tif` | 333x225 | 16 bpp x3 | CIE L*u*v* (3 samples) | None | Chunky | No | ❌ Not supported |
| `off_luv32.tif` | 333x225 | 16 bpp x3 | CIE L*u*v* (3 samples) | None | Chunky | No | ❌ Not supported |
| `oxford.tif` | 601x81 | 8 bpp x3 | RGB (3 samples) | LZW | Separate | No | ❌ Not supported |
| `pc260001.tif` | 640x480 | 8 bpp x3 | RGB (3 samples) | None | Chunky | No | ✅ Supported |
| `quad-jpeg.tif` | 512x384 | 8 bpp x3 | YCbCr (3 samples) | JPEG | Chunky | No | ❌ Not supported |
| `quad-lzw.tif` | 512x384 | 8 bpp x3 | RGB (3 samples) | LZW | Chunky | No | ❌ Not supported |
| `quad-tile.tif` | 512x384 | 8 bpp x3 | RGB (3 samples) | LZW | Chunky | Yes (Tile 128x128) | ❌ Not supported |
| `smallliz.tif` | 160x160 | 8 bpp x3 | YCbCr (3 samples) | Old JPEG | Chunky | No | ❌ Not supported |
| `strike.tif` | 256x200 | 8 bpp x4 | RGB (4 samples, extra sample) | LZW | Chunky | No | ❌ Not supported |
| `text.tif` | 1512x359 | 4 bpp | Gray (1 sample) | ThunderScan (*) | Chunky | No | ❌ Not supported |
| `ycbcr-cat.tif` | 250x325 | 8 bpp x3 | YCbCr (3 samples) | LZW | Chunky | No | ❌ Not supported |
| `zackthecat.tif` | 234x213 | 8 bpp x3 | YCbCr (3 samples) | Old JPEG | Chunky | Yes (Tile 240x224) | ❌ Not supported |

> (*) **Note:** `text.tif` uses TIFF compression code `32809`, labeled **ThunderScan**,
> which is a **non-standard** compression value. libTiff only supports ThunderScan decompression, it does not support
> writing images with ThunderScan compression.

## `tests/libtiff-pics/depth`

Generated flower images used for format coverage (bits per sample, planar and
palette combinations).

### Test image format table

The following table lists the test images.

| Image | Dimensions | Bits per sample | Samples / Photometric | Compression | Planar config | Tiled | TiffCraft support |
|---|---|---|---|---|---|---|---|
| `flower-minisblack-02.tif` | 73x43 | 2 bpp | Gray (1 sample) | None | Chunky | No | ✅ Supported |
| `flower-minisblack-04.tif` | 73x43 | 4 bpp | Gray (1 sample) | None | Chunky | No | ✅ Supported |
| `flower-minisblack-06.tif` | 73x43 | 6 bpp | Gray (1 sample) | None | Chunky | No | ✅ Supported |
| `flower-minisblack-08.tif` | 73x43 | 8 bpp | Gray (1 sample) | None | Chunky | No | ✅ Supported |
| `flower-minisblack-10.tif` | 73x43 | 10 bpp | Gray (1 sample) | None | Chunky | No | ✅ Supported |
| `flower-minisblack-12.tif` | 73x43 | 12 bpp | Gray (1 sample) | None | Chunky | No | ✅ Supported |
| `flower-minisblack-14.tif` | 73x43 | 14 bpp | Gray (1 sample) | None | Chunky | No | ✅ Supported |
| `flower-minisblack-16.tif` | 73x43 | 16 bpp | Gray (1 sample) | None | Chunky | No | ✅ Supported |
| `flower-minisblack-24.tif` | 73x43 | 24 bpp | Gray (1 sample) | None | Chunky | No | ✅ Supported |
| `flower-minisblack-32.tif` | 73x43 | 32 bpp | Gray (1 sample) | None | Chunky | No | ✅ Supported |
| `flower-palette-02.tif` | 73x43 | 2 bpp | Palette (1 sample) | None | Chunky | No | ✅ Supported |
| `flower-palette-04.tif` | 73x43 | 4 bpp | Palette (1 sample) | None | Chunky | No | ✅ Supported |
| `flower-palette-08.tif` | 73x43 | 8 bpp | Palette (1 sample) | None | Chunky | No | ✅ Supported |
| `flower-palette-16.tif` | 73x43 | 16 bpp | Palette (1 sample) | None | Chunky | No | ✅ Supported |
| `flower-rgb-contig-02.tif` | 73x43 | 2 bpp x3 | RGB (3 samples) | None | Chunky | No | ✅ Supported |
| `flower-rgb-contig-04.tif` | 73x43 | 4 bpp x3 | RGB (3 samples) | None | Chunky | No | ✅ Supported |
| `flower-rgb-contig-08.tif` | 73x43 | 8 bpp x3 | RGB (3 samples) | None | Chunky | No | ✅ Supported |
| `flower-rgb-contig-10.tif` | 73x43 | 10 bpp x3 | RGB (3 samples) | None | Chunky | No | ✅ Supported |
| `flower-rgb-contig-12.tif` | 73x43 | 12 bpp x3 | RGB (3 samples) | None | Chunky | No | ✅ Supported |
| `flower-rgb-contig-14.tif` | 73x43 | 14 bpp x3 | RGB (3 samples) | None | Chunky | No | ✅ Supported |
| `flower-rgb-contig-16.tif` | 73x43 | 16 bpp x3 | RGB (3 samples) | None | Chunky | No | ✅ Supported |
| `flower-rgb-contig-24.tif` | 73x43 | 24 bpp x3 | RGB (3 samples) | None | Chunky | No | ✅ Supported |
| `flower-rgb-contig-32.tif` | 73x43 | 32 bpp x3 | RGB (3 samples) | None | Chunky | No | ✅ Supported |
| `flower-rgb-planar-02.tif` | 73x43 | 2 bpp x3 | RGB (3 samples) | None | Separate | No | ✅ Supported |
| `flower-rgb-planar-04.tif` | 73x43 | 4 bpp x3 | RGB (3 samples) | None | Separate | No | ✅ Supported |
| `flower-rgb-planar-08.tif` | 73x43 | 8 bpp x3 | RGB (3 samples) | None | Separate | No | ✅ Supported |
| `flower-rgb-planar-10.tif` | 73x43 | 10 bpp x3 | RGB (3 samples) | None | Separate | No | ✅ Supported |
| `flower-rgb-planar-12.tif` | 73x43 | 12 bpp x3 | RGB (3 samples) | None | Separate | No | ✅ Supported |
| `flower-rgb-planar-14.tif` | 73x43 | 14 bpp x3 | RGB (3 samples) | None | Separate | No | ✅ Supported |
| `flower-rgb-planar-16.tif` | 73x43 | 16 bpp x3 | RGB (3 samples) | None | Separate | No | ✅ Supported |
| `flower-rgb-planar-24.tif` | 73x43 | 24 bpp x3 | RGB (3 samples) | None | Separate | No | ✅ Supported |
| `flower-rgb-planar-32.tif` | 73x43 | 32 bpp x3 | RGB (3 samples) | None | Separate | No | ✅ Supported |
| `flower-separated-contig-08.tif` | 73x43 | 8 bpp x4 | CMYK (4 samples) | None | Chunky | No | ❌ Not supported |
| `flower-separated-contig-16.tif` | 73x43 | 16 bpp x4 | CMYK (4 samples) | None | Chunky | No | ❌ Not supported |
| `flower-separated-planar-08.tif` | 73x43 | 8 bpp x4 | CMYK (4 samples) | None | Separate | No | ❌ Not supported |
| `flower-separated-planar-16.tif` | 73x43 | 16 bpp x4 | CMYK (4 samples) | None | Separate | No | ❌ Not supported |

## `tests/ycbcr_images`

The images are generated synthetically for testing purposes by
`tests/ycbcr_images/generate_ycbcr.py`.

### Test image format table

The following table lists the test images.

| Image | Dimensions | Compression | Planar config | Subsampling | Tiled | TiffCraft support |
|---|---|---|---|---|---|---|
| `ycbcr-chunky-1x1.tif` | 63x47 | None | Chunky | 1x1 | No | ✅ Supported |
| `ycbcr-chunky-2x1.tif` | 63x47 | None | Chunky | 2x1 | No | ✅ Supported |
| `ycbcr-chunky-2x2.tif` | 61x45 | None | Chunky | 2x2 | No | ✅ Supported |
| `ycbcr-chunky-4x1.tif` | 61x47 | None | Chunky | 4x1 | No | ✅ Supported |
| `ycbcr-chunky-4x2.tif` | 57x43 | None | Chunky | 4x2 | No | ✅ Supported |
| `ycbcr-chunky-4x4.tif` | 63x61 | None | Chunky | 4x4 | No | ✅ Supported |
| `ycbcr-planar-1x1.tif` | 63x47 | None | Separate | 1x1 | No | ✅ Supported |
| `ycbcr-planar-2x1.tif`¹ | 63x47 | None | Separate | 2x1 | No | ✅ Supported |
| `ycbcr-planar-2x2.tif`¹ | 61x45 | None | Separate | 2x2 | No | ✅ Supported |
| `ycbcr-planar-4x1.tif`¹ | 61x47 | None | Separate | 4x1 | No | ✅ Supported |
| `ycbcr-planar-4x2.tif`¹ | 57x43 | None | Separate | 4x2 | No | ✅ Supported |
| `ycbcr-planar-4x4.tif`¹ | 63x61 | None | Separate | 4x4 | No | ✅ Supported |
| `ycbcr-planar-4x4-varying.tif`¹ | 31x35 | None | Separate | 4x4 | No | ✅ Supported |
| `ycbcr-chunky-tiled-1x1.tif` | 63x47 | None | Chunky | 1x1 | Yes (Tile 16x16) | ✅ Supported |
| `ycbcr-chunky-tiled-2x1.tif` | 63x47 | None | Chunky | 2x1 | Yes (Tile 16x16) | ✅ Supported |
| `ycbcr-chunky-tiled-2x2.tif` | 61x45 | None | Chunky | 2x2 | Yes (Tile 16x16) | ✅ Supported |
| `ycbcr-chunky-tiled-4x1.tif` | 61x47 | None | Chunky | 4x1 | Yes (Tile 16x16) | ✅ Supported |
| `ycbcr-chunky-tiled-4x2.tif` | 57x43 | None | Chunky | 4x2 | Yes (Tile 16x16) | ✅ Supported |
| `ycbcr-chunky-tiled-4x4.tif` | 63x61 | None | Chunky | 4x4 | Yes (Tile 16x16) | ✅ Supported |
| `ycbcr-planar-tiled-1x1.tif` | 63x47 | None | Separate | 1x1 | Yes (Tile 16x16) | ✅ Supported |
| `ycbcr-planar-tiled-2x1.tif`¹ | 63x47 | None | Separate | 2x1 | Yes (Tile 16x16) | ✅ Supported |
| `ycbcr-planar-tiled-2x2.tif`¹ | 61x45 | None | Separate | 2x2 | Yes (Tile 16x16) | ✅ Supported |
| `ycbcr-planar-tiled-4x1.tif`¹ | 61x47 | None | Separate | 4x1 | Yes (Tile 16x16) | ✅ Supported |
| `ycbcr-planar-tiled-4x2.tif`¹ | 57x43 | None | Separate | 4x2 | Yes (Tile 16x16) | ✅ Supported |
| `ycbcr-planar-tiled-4x4.tif`¹ | 63x61 | None | Separate | 4x4 | Yes (Tile 16x16) | ✅ Supported |
| `ycbcr-planar-tiled-4x4-small.tif`¹ | 9x5 | None | Separate | 4x4 | Yes (Tile 16x16) | ✅ Supported |
| `ycbcr-planar-tiled-4x4-aligned.tif`¹ | 32x32 | None | Separate | 4x4 | Yes (Tile 16x16) | ✅ Supported |
| `ycbcr-planar-tiled-4x4-varying.tif`¹ | 31x35 | None | Separate | 4x4 | Yes (Tile 16x16) | ✅ Supported |
| `ycbcr-color-coeffs-bt709.tif` | 64x48 | None | Chunky | 1x1 | No | ✅ Supported |
| `ycbcr-color-refbw-limited-range.tif` | 64x48 | None | Chunky | 1x1 | No | ✅ Supported |

¹ Not supported by libtiff.

## `tests/compression_images`

| Image | Dimensions | Layout | Expected result | TiffCraft support |
|---|---|---|---|---|
| `packbits-gray-small-tile.tif` | 16x5 | 8-bit grayscale, PackBits, 16x16 tile | `reference_images/packbits-gray-small-tile.pgm` | ✅ Supported |
| `packbits-gray-edge-tile.tif` | 73x43 | 8-bit grayscale, PackBits, 16x16 tiles with partial edges | `reference_images/flower-minisblack-08.pgm` | ✅ Supported |
| `packbits-bilevel-unaligned.tif` | 73x43 | 1-bit grayscale, PackBits, rows not byte-aligned | `reference_images/packbits-bilevel-unaligned.pbm` | ✅ Supported |
| `packbits-gray-02.tif` | 73x43 | 2-bit grayscale, PackBits, strips | `reference_images/flower-minisblack-02.pgm` | ✅ Supported |
| `packbits-gray-04.tif` | 73x43 | 4-bit grayscale, PackBits, strips | `reference_images/flower-minisblack-04.pgm` | ✅ Supported |
| `packbits-gray-16.tif` | 73x43 | 16-bit grayscale, PackBits, strips | `reference_images/flower-minisblack-16.pgm` | ✅ Supported |
| `packbits-palette-02.tif` | 73x43 | 2-bit palette, PackBits, strips | `reference_images/flower-palette-02.ppm` | ✅ Supported |
| `packbits-palette-04.tif` | 73x43 | 4-bit palette, PackBits, strips | `reference_images/flower-palette-04.ppm` | ✅ Supported |
| `packbits-palette-02-tiled.tif` | 73x43 | 2-bit palette, PackBits, 16x16 tiles with partial edges | `reference_images/flower-palette-02.ppm` | ✅ Supported |
| `packbits-rgb-chunky.tif` | 73x43 | 8-bit RGB, PackBits, chunky strips | `reference_images/flower-rgb-contig-08.ppm` | ✅ Supported |
| `packbits-rgb-planar.tif` | 73x43 | 8-bit RGB, PackBits, separate-plane strips | `reference_images/flower-rgb-planar-08.ppm` | ✅ Supported |
| `packbits-rgb-planar-multistrip.tif` | 73x43 | 8-bit RGB, PackBits, separate planes with three strips per plane | `reference_images/flower-rgb-planar-08.ppm` | ✅ Supported |
| `packbits-rgb-chunky-tiled.tif` | 73x43 | 8-bit RGB, PackBits, chunky 16x16 tiles with partial edges | `reference_images/flower-rgb-contig-08.ppm` | ✅ Supported |
| `packbits-rgb-planar-tiled.tif` | 73x43 | 8-bit RGB, PackBits, separate-plane 16x16 tiles with partial edges | `reference_images/flower-rgb-planar-08.ppm` | ✅ Supported |
| `packbits-rgb-chunky-16.tif` | 73x43 | 16-bit RGB, PackBits, chunky strips | `reference_images/flower-rgb-contig-16.ppm` | ✅ Supported |
| `packbits-ycbcr-chunky-1x1.tif`² | 63x47 | 8-bit YCbCr, PackBits, chunky strips, 1x1 chroma | `reference_images/ycbcr-chunky-1x1.ppm` | ✅ Supported |
| `packbits-ycbcr-chunky-2x2.tif`² | 61x45 | 8-bit YCbCr, PackBits, chunky strips, 2x2 chroma | `reference_images/ycbcr-chunky-2x2.ppm` | ✅ Supported |
| `packbits-ycbcr-chunky-tiled-1x1.tif`² | 63x47 | 8-bit YCbCr, PackBits, chunky 16x16 tiles, 1x1 chroma | `reference_images/ycbcr-chunky-tiled-1x1.ppm` | ✅ Supported |
| `packbits-ycbcr-chunky-tiled-2x2.tif`² | 61x45 | 8-bit YCbCr, PackBits, chunky 16x16 tiles, 2x2 chroma | `reference_images/ycbcr-chunky-tiled-2x2.ppm` | ✅ Supported |
| `packbits-ycbcr-planar-tiled-1x1.tif`² | 63x47 | 8-bit YCbCr, PackBits, separate-plane 16x16 tiles, 1x1 chroma | `reference_images/ycbcr-planar-tiled-1x1.ppm` | ✅ Supported |

² The YCbCr images use PackBits as a nonstandard TIFF 6.0 extension.

The images can be regenerated with
[`generate_packbits.py`](compression_images/generate_packbits.py).
