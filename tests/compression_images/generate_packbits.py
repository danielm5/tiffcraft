#!/usr/bin/env python3
"""Regenerate PackBits test images and their dedicated reference images.

Requires Python 3, libtiff tools and development files, GCC, and ImageMagick 7.
From the repository root, run:

    python tests/compression_images/generate_packbits.py

Use --output-dir to write compression_images/ and reference_images/ elsewhere.
Existing flower and YCbCr references are reused unchanged.
"""

import argparse
import os
import shutil
import struct
import subprocess
import tempfile
from pathlib import Path

TEST_DIR = Path(__file__).resolve().parent.parent
IMAGE_DIR = TEST_DIR / "compression_images"
DEPTH_DIR = TEST_DIR / "libtiff-pics" / "depth"


def run(*args):
    subprocess.run([str(arg) for arg in args], check=True)


def make_small_tile(images, references):
    """Create the 16x5 image stored in a full 16x16 tile."""
    data = b"".join(bytes([15] + [10 * row] * 16) for row in range(16))
    tags = [
        (256, 3, 16), (257, 3, 5), (258, 3, 8), (259, 3, 32773),
        (262, 3, 1), (277, 3, 1), (284, 3, 1), (322, 3, 16),
        (323, 3, 16), (324, 4, 146), (325, 4, len(data)),
    ]
    header = b"II*\0" + struct.pack("<IH", 8, len(tags))
    entries = b"".join(struct.pack("<HHII", tag, typ, 1, value)
                       for tag, typ, value in tags)
    (images / "packbits-gray-small-tile.tif").write_bytes(
        header + entries + struct.pack("<I", 0) + data)
    rows = [" ".join([str(10 * row)] * 16) for row in range(5)]
    (references / "packbits-gray-small-tile.pgm").write_bytes(
        ("P2\n16 5\n255\n" + "\n".join(rows) + "\n").encode("ascii"))


def make_images(images, helper):
    source = TEST_DIR / "libtiff-pics" / "jim___ah.tif"
    run("tiffcrop", "-L", "-U", "px", "-z", "151,101,223,143", "-s",
        "-c", "packbits", source, images / "packbits-bilevel-unaligned.tif")

    conversions = [
        ("flower-minisblack-08.tif", "packbits-gray-edge-tile.tif",
         ("-t", "-w", "16", "-l", "16")),
        ("flower-minisblack-02.tif", "packbits-gray-02.tif", ("-s",)),
        ("flower-minisblack-04.tif", "packbits-gray-04.tif", ("-s",)),
        ("flower-minisblack-16.tif", "packbits-gray-16.tif", ("-s",)),
        ("flower-palette-02.tif", "packbits-palette-02.tif", ("-s",)),
        ("flower-palette-04.tif", "packbits-palette-04.tif", ("-s",)),
        ("flower-palette-02.tif", "packbits-palette-02-tiled.tif",
         ("-t", "-w", "16", "-l", "16")),
        ("flower-rgb-contig-08.tif", "packbits-rgb-chunky.tif",
         ("-s", "-p", "contig")),
        ("flower-rgb-planar-08.tif", "packbits-rgb-planar.tif",
         ("-s", "-p", "separate")),
        ("flower-rgb-planar-08.tif", "packbits-rgb-planar-multistrip.tif",
         ("-s", "-r", "16", "-p", "separate")),
        ("flower-rgb-contig-08.tif", "packbits-rgb-chunky-tiled.tif",
         ("-t", "-w", "16", "-l", "16", "-p", "contig")),
        ("flower-rgb-planar-08.tif", "packbits-rgb-planar-tiled.tif",
         ("-t", "-w", "16", "-l", "16", "-p", "separate")),
        ("flower-rgb-contig-16.tif", "packbits-rgb-chunky-16.tif",
         ("-s", "-p", "contig")),
    ]
    for source, output, options in conversions:
        run("tiffcp", "-L", *options, "-c", "packbits",
            DEPTH_DIR / source, images / output)

    ycbcr = TEST_DIR / "ycbcr_images"
    run("magick", ycbcr / "ycbcr-chunky-1x1.tif", "-colorspace", "YCbCr",
        "-compress", "RLE", images / "packbits-ycbcr-chunky-1x1.tif")
    run(helper, ycbcr / "ycbcr-chunky-2x2.tif",
        images / "packbits-ycbcr-chunky-2x2.tif")
    for layout in ("chunky", "planar"):
        run(helper, ycbcr / f"ycbcr-{layout}-tiled-1x1.tif",
            images / f"packbits-ycbcr-{layout}-tiled-1x1.tif")
    run(helper, ycbcr / "ycbcr-chunky-tiled-2x2.tif",
        images / "packbits-ycbcr-chunky-tiled-2x2.tif")


def make_reference(renderer, source, directory, output, kind):
    run(renderer, source, directory)
    magic, dimensions, maxval, rgb = (directory / "ifd00.ppm").read_bytes().split(b"\n", 3)
    width, height = map(int, dimensions.split())
    if magic != b"P6" or maxval != b"255" or len(rgb) != width * height * 3:
        raise ValueError(f"Unexpected reference image from {source}")

    if kind == "P3":
        values = rgb
    else:
        pixels = [rgb[i:i + 3] for i in range(0, len(rgb), 3)]
        if any(pixel[0] != pixel[1] or pixel[1] != pixel[2] for pixel in pixels):
            raise ValueError(f"Expected grayscale pixels from {source}")
        values = [pixel[0] for pixel in pixels]
        if kind == "P1":
            if any(value not in (0, 255) for value in values):
                raise ValueError(f"Expected bilevel pixels from {source}")
            values = [int(value == 0) for value in values]

    header = f"{kind}\n{width} {height}\n"
    if kind == "P1":
        lines = (" ".join(map(str, values[i:i + width]))
                 for i in range(0, len(values), width))
    else:
        header += "255\n"
        lines = map(str, values)
    output.write_bytes((header + "\n".join(lines) + "\n").encode("ascii"))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output-dir", type=Path, default=TEST_DIR,
                        help="parent directory for generated images and references")
    args = parser.parse_args()

    with tempfile.TemporaryDirectory() as temp:
        tmp = Path(temp)
        images, references, rendered = tmp / "compression_images", tmp / "reference_images", tmp / "rendered"
        for directory in (images, references, rendered):
            directory.mkdir()
        suffix = ".exe" if os.name == "nt" else ""
        helper, renderer = tmp / f"make_ycbcr_packbits{suffix}", tmp / f"render_ppm{suffix}"
        run("gcc", IMAGE_DIR / "make_ycbcr_packbits.c", "-ltiff", "-o", helper)
        run("gcc", TEST_DIR / "ycbcr_images" / "dscf0013_ppm.c", "-ltiff", "-o", renderer)
        make_small_tile(images, references)
        make_images(images, helper)
        make_reference(renderer, images / "packbits-bilevel-unaligned.tif",
                       rendered, references / "packbits-bilevel-unaligned.pbm", "P1")
        for name, kind in (("cramps", "P2"), ("jello", "P3")):
            make_reference(renderer, TEST_DIR / "libtiff-pics" / f"{name}.tif",
                           rendered, references / f"{name}.{'pgm' if kind == 'P2' else 'ppm'}", kind)

        for directory in (images, references):
            destination = args.output_dir / directory.name
            destination.mkdir(parents=True, exist_ok=True)
            for path in directory.iterdir():
                shutil.copyfile(path, destination / path.name)


if __name__ == "__main__":
    main()
