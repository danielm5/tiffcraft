/*
 * Recompress YCbCr test images with libtiff PackBits.
 * Used by tests/compression_images/generate_packbits.py.
 */
#include <stdint.h>
#include <stdio.h>
#include <tiffio.h>

int main(int argc, char **argv) {
    if (argc != 3) {
        fprintf(stderr, "usage: %s source.tif output.tif\n", argv[0]);
        return 2;
    }

    TIFF *src = TIFFOpen(argv[1], "r");
    if (!src) return 1;
    TIFF *dst = TIFFOpen(argv[2], "wl");
    if (!dst) {
        TIFFClose(src);
        return 1;
    }

    uint32_t width, height, rows, tileWidth, tileHeight;
    uint16_t hs, vs, positioning, planar, photometric, compression, bits, samples;
    float *coeffs, *ref;
    const int tiled = TIFFIsTiled(src);
    int ok = TIFFGetField(src, TIFFTAG_IMAGEWIDTH, &width) &&
        TIFFGetField(src, TIFFTAG_IMAGELENGTH, &height) &&
        (tiled ? (TIFFGetField(src, TIFFTAG_TILEWIDTH, &tileWidth) &&
                  TIFFGetField(src, TIFFTAG_TILELENGTH, &tileHeight))
               : TIFFGetField(src, TIFFTAG_ROWSPERSTRIP, &rows)) &&
        TIFFGetField(src, TIFFTAG_YCBCRSUBSAMPLING, &hs, &vs) &&
        TIFFGetFieldDefaulted(src, TIFFTAG_YCBCRPOSITIONING, &positioning) &&
        TIFFGetFieldDefaulted(src, TIFFTAG_PLANARCONFIG, &planar) &&
        TIFFGetFieldDefaulted(src, TIFFTAG_PHOTOMETRIC, &photometric) &&
        TIFFGetFieldDefaulted(src, TIFFTAG_COMPRESSION, &compression) &&
        TIFFGetFieldDefaulted(src, TIFFTAG_BITSPERSAMPLE, &bits) &&
        TIFFGetFieldDefaulted(src, TIFFTAG_SAMPLESPERPIXEL, &samples) &&
        TIFFGetField(src, TIFFTAG_YCBCRCOEFFICIENTS, &coeffs) &&
        TIFFGetField(src, TIFFTAG_REFERENCEBLACKWHITE, &ref) &&
        (planar == PLANARCONFIG_CONTIG ||
         (tiled && planar == PLANARCONFIG_SEPARATE && hs == 1 && vs == 1)) &&
        photometric == PHOTOMETRIC_YCBCR &&
        compression == COMPRESSION_NONE && bits == 8 && samples == 3;
    if (ok) ok =
        TIFFSetField(dst, TIFFTAG_IMAGEWIDTH, width) &&
        TIFFSetField(dst, TIFFTAG_IMAGELENGTH, height) &&
        TIFFSetField(dst, TIFFTAG_BITSPERSAMPLE, bits) &&
        TIFFSetField(dst, TIFFTAG_SAMPLESPERPIXEL, samples) &&
        TIFFSetField(dst, TIFFTAG_PLANARCONFIG, planar) &&
        TIFFSetField(dst, TIFFTAG_PHOTOMETRIC, photometric) &&
        TIFFSetField(dst, TIFFTAG_YCBCRSUBSAMPLING, hs, vs) &&
        TIFFSetField(dst, TIFFTAG_YCBCRPOSITIONING, positioning) &&
        TIFFSetField(dst, TIFFTAG_YCBCRCOEFFICIENTS, coeffs) &&
        TIFFSetField(dst, TIFFTAG_REFERENCEBLACKWHITE, ref) &&
        TIFFSetField(dst, TIFFTAG_COMPRESSION, COMPRESSION_PACKBITS) &&
        (tiled ? (TIFFSetField(dst, TIFFTAG_TILEWIDTH, tileWidth) &&
                  TIFFSetField(dst, TIFFTAG_TILELENGTH, tileHeight))
               : TIFFSetField(dst, TIFFTAG_ROWSPERSTRIP, rows));

    const tmsize_t size = ok ? (tiled ? TIFFTileSize(src) : TIFFStripSize(src)) : 0;
    void *buf = size > 0 ? _TIFFmalloc(size) : NULL;
    if (!buf) ok = 0;
    const uint32_t nrects = tiled ? TIFFNumberOfTiles(src) : TIFFNumberOfStrips(src);
    for (uint32_t i = 0; ok && i < nrects; ++i) {
        const tmsize_t count = tiled ? TIFFReadEncodedTile(src, i, buf, size)
                                     : TIFFReadEncodedStrip(src, i, buf, size);
        if (count <= 0 || (tiled ? TIFFWriteEncodedTile(dst, i, buf, count)
                                 : TIFFWriteEncodedStrip(dst, i, buf, count)) < 0) ok = 0;
    }
    if (ok) ok = TIFFWriteDirectory(dst);
    if (!ok) fprintf(stderr, "Failed to write PackBits YCbCr image\n");
    if (buf) _TIFFfree(buf);
    TIFFClose(dst);
    TIFFClose(src);
    return ok ? 0 : 1;
}
