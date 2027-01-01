#!/usr/bin/env python3
# BSD 2-Clause License
# Copyright (c) 2025-2026 Daniel Moreno
#
# Regenerates tests/IMAGECODECS_TEST_IMAGES.md (and the derived
# tests/imagecodecs-manifest.tsv consumed by the reference generator)
# deterministically from the tests/imagecodecs-samples submodule (pinned)
# and the case lists in tests/tiffImagecodecsTest.cpp, which are the single
# source of truth for supported/unsupported status and reasons.
# Stdlib only, with its own TIFF parser.
#
# Run from the repository root:
#   python3 tests/generate_imagecodecs_test_images.py

import os
import re
import struct
import subprocess
import sys

EXPECTED_FILE_COUNT = 332

TESTS_DIR = os.path.dirname(os.path.abspath(__file__))
REPO_ROOT = os.path.dirname(TESTS_DIR)
SAMPLES_DIR = os.path.join(TESTS_DIR, "imagecodecs-samples", "images", "tiff")
MANIFEST = os.path.join(TESTS_DIR, "imagecodecs-manifest.tsv")
TEST_FILE = os.path.join(TESTS_DIR, "tiffImagecodecsTest.cpp")
REF_DIR = os.path.join(TESTS_DIR, "reference_images", "imagecodecs")
OUTPUT = os.path.join(TESTS_DIR, "IMAGECODECS_TEST_IMAGES.md")

TYPE_SIZES = {1: 1, 2: 1, 3: 2, 4: 4, 5: 8, 6: 1, 7: 1, 8: 2, 9: 4, 10: 8, 11: 4, 12: 8}
TYPE_FMT = {1: "B", 3: "H", 4: "I", 6: "b", 8: "h", 9: "i"}

PHOTOMETRIC_NAMES = {
    0: "Gray", 1: "Gray", 2: "RGB", 3: "Palette", 4: "TransparencyMask",
    5: "CMYK", 6: "YCbCr", 8: "CIE L*a*b*", 9: "ICCLab", 10: "CIE L*u*v*",
}
COMPRESSION_NAMES = {
    1: "None", 2: "CCITT RLE", 3: "CCITT G3", 4: "CCITT G4", 5: "LZW",
    6: "Old JPEG", 7: "JPEG", 8: "Deflate", 32773: "PackBits",
    32809: "ThunderScan", 32946: "Deflate (legacy)",
}
def parse_values(data, bo, typ, count, raw):
    """Return list of ints for numeric types, else None."""
    if typ not in TYPE_FMT:
        return None
    fmt = TYPE_FMT[typ]
    size = struct.calcsize(fmt) * count
    if size > len(raw) or count == 0:
        return None
    try:
        return list(struct.unpack(bo + fmt * count, raw[:size]))
    except struct.error:
        return None


def parse_classic_ifds(data, bo):
    first = struct.unpack(bo + "I", data[4:8])[0]
    ifds = []
    seen = set()
    offset = first
    while offset and offset not in seen and 0 < offset <= len(data) - 2:
        seen.add(offset)
        count = struct.unpack(bo + "H", data[offset:offset + 2])[0]
        tags = {}
        for i in range(count):
            eoff = offset + 2 + i * 12
            if eoff + 12 > len(data):
                break
            tag, typ, cnt = struct.unpack(bo + "HHI", data[eoff:eoff + 8])
            size = TYPE_SIZES.get(typ, 0) * cnt
            raw = b""
            if size and size <= 4:
                raw = data[eoff + 8:eoff + 8 + size]
            elif size:
                voff = struct.unpack(bo + "I", data[eoff + 8:eoff + 12])[0]
                if 0 <= voff <= len(data):
                    raw = data[voff:voff + size]
            vals = parse_values(data, bo, typ, cnt, raw)
            if vals is not None:
                tags[tag] = vals
        ifds.append(tags)
        noff = offset + 2 + count * 12
        if noff + 4 > len(data):
            break
        offset = struct.unpack(bo + "I", data[noff:noff + 4])[0]
    return ifds


def parse_bigtiff_ifds(data, bo):
    # Classic-BigTIFF (magic 43) header is 16 bytes; IFD entries are 20 bytes.
    if len(data) < 16:
        return []
    first = struct.unpack(bo + "Q", data[8:16])[0]
    ifds = []
    seen = set()
    offset = first
    while offset and offset not in seen and 0 < offset <= len(data) - 8:
        seen.add(offset)
        count = struct.unpack(bo + "Q", data[offset:offset + 8])[0]
        tags = {}
        for i in range(count):
            eoff = offset + 8 + i * 20
            if eoff + 20 > len(data):
                break
            tag, typ, cnt = struct.unpack(bo + "HHQ", data[eoff:eoff + 12])
            size = TYPE_SIZES.get(typ, 0) * cnt
            raw = b""
            if size and size <= 8:
                raw = data[eoff + 12:eoff + 12 + size]
            elif size:
                voff = struct.unpack(bo + "Q", data[eoff + 12:eoff + 20])[0]
                if 0 <= voff <= len(data):
                    raw = data[voff:voff + size]
            vals = parse_values(data, bo, typ, cnt, raw)
            if vals is not None:
                tags[tag] = vals
        ifds.append(tags)
        noff = offset + 8 + count * 20
        if noff + 8 > len(data):
            break
        offset = struct.unpack(bo + "Q", data[noff:noff + 8])[0]
    return ifds


def parse_all_ifds(path):
    with open(path, "rb") as fh:
        data = fh.read()
    if len(data) < 8:
        return []
    if data[:2] == b"II":
        bo = "<"
    elif data[:2] == b"MM":
        bo = ">"
    else:
        return []
    magic = struct.unpack(bo + "H", data[2:4])[0]
    if magic == 42:
        return parse_classic_ifds(data, bo)
    elif magic == 43:
        return parse_bigtiff_ifds(data, bo)
    return []


def parse_ifd0(path):
    ifds = parse_all_ifds(path)
    return ifds[0] if ifds else {}


def first(tags, tag, default=None):
    vals = tags.get(tag)
    if vals:
        return vals[0]
    return default


def parse_test_cases():
    """Parse supported/unsupported case lists from tiffImagecodecsTest.cpp.

    Supported entries are TestFileCase initializers:
      {"imagecodecs-samples/images/tiff/<file>", "reference_images/imagecodecs/<ref>", <ifd>, <margin>}
    Unsupported entries are (file, reason) pairs:
      {"<file>.tif", "<reason>"},
    Returns (supported, unsupported) where supported is a list of
    (file, ifd, reference) and unsupported is a list of (file, reason)."""
    text = open(TEST_FILE).read()
    supported = [
        (m.group(1), int(m.group(3)), m.group(2))
        for m in re.finditer(
            r'\{"imagecodecs-samples/images/tiff/([^"]+)",\s*'
            r'"reference_images/imagecodecs/([^"]+)",\s*(\d+),', text)
    ]
    unsupported = [
        (m.group(1), m.group(2))
        for m in re.finditer(r'^\s*\{"([A-Za-z0-9_]+\.tif)",\s*"([^"]+)"\},?',
                             text, flags=re.MULTILINE)
    ]
    return supported, unsupported


def render_row(fname, tags, support):
    spp = first(tags, 277, 1)
    bps_vals = tags.get(258) or [1] * (spp if spp else 1)
    if spp == 1 or len(set(bps_vals)) == 1:
        bits = f"{bps_vals[0]} bpp" if spp == 1 else f"{bps_vals[0]} bpp x{spp}"
    else:
        bits = ", ".join(f"{b} bpp" for b in bps_vals)
    photometric = first(tags, 262, 1)
    photo_name = PHOTOMETRIC_NAMES.get(photometric, f"Unknown ({photometric})")
    if spp == 1:
        samples = f"{photo_name} (1 sample)"
    elif photo_name == "RGB" and spp and spp > 3:
        samples = f"{photo_name} ({spp} samples, extra sample)"
    else:
        samples = f"{photo_name} ({spp} samples)"
    compression = first(tags, 259, 1)
    compression_name = COMPRESSION_NAMES.get(compression, f"Unknown ({compression})")
    markers = ""
    if first(tags, 322) is not None or first(tags, 323) is not None:
        markers += "†"
    if first(tags, 284, 1) == 2:
        markers += "‡"
    return (f"| `{fname}`{markers} | {bits} | {samples} | {compression_name} "
            f"| {support} |")


def git_output(*args):
    return subprocess.run(
        ["git", *args], cwd=REPO_ROOT, check=True,
        stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True).stdout.strip()


def main():
    if not __debug__:
        sys.exit("error: do not run with python3 -O; validation asserts would be disabled")
    assert os.path.isdir(SAMPLES_DIR), f"samples dir missing: {SAMPLES_DIR} (submodule not initialized)"
    files = sorted(f for f in os.listdir(SAMPLES_DIR)
                   if os.path.isfile(os.path.join(SAMPLES_DIR, f)))
    assert len(files) == EXPECTED_FILE_COUNT, \
        f"expected {EXPECTED_FILE_COUNT} files, found {len(files)}"

    # Pinned SHA: rev-parse must match the gitlink; submodule status must be clean.
    status = subprocess.run(
        ["git", "submodule", "status", "--", "tests/imagecodecs-samples"],
        cwd=REPO_ROOT, check=True, stdout=subprocess.PIPE,
        stderr=subprocess.PIPE, text=True).stdout.rstrip("\n")
    assert status and status[0] == " ", f"imagecodecs-samples submodule not clean/initialized: {status!r}"
    sha = git_output("-C", "tests/imagecodecs-samples", "rev-parse", "HEAD")
    # Gitlink in the index (pre-commit) or HEAD tree (post-commit).
    gitlink = ""
    for args in (["ls-files", "-s", "--", "tests/imagecodecs-samples"],
                 ["ls-tree", "HEAD", "--", "tests/imagecodecs-samples"]):
        out = git_output(*args)
        if out:
            parts = out.split()
            # ls-files: "<mode> <sha> <stage>\t<path>"; ls-tree: "<mode> <type> <sha>\t<path>"
            gitlink = parts[1] if parts[0] == "160000" and len(parts) > 1 else ""
            if gitlink:
                break
    assert gitlink == sha, f"pinned SHA {sha} does not match gitlink {gitlink!r}"

    # Case lists in the test file are the single source of truth.
    supported, unsupported = parse_test_cases()
    supported_by_file = {}
    for fname, ifd, ref in supported:
        supported_by_file.setdefault(fname, []).append((ifd, ref))
    unsupported_by_file = dict(unsupported)
    assert len(unsupported_by_file) == len(unsupported), \
        "duplicate unsupported entries in test file"
    assert not (set(supported_by_file) & set(unsupported_by_file)), \
        "file listed as both supported and unsupported in test file"
    assert len({(f, i) for f, i, _ in supported}) == len(supported), \
        "duplicate supported (file, IFD) entries in test file"
    listed = set(supported_by_file) | set(unsupported_by_file)
    assert listed == set(files), \
        "test case lists do not cover exactly the files on disk: " \
        f"unlisted={sorted(set(files) - listed)} unknown={sorted(listed - set(files))}"
    for fname, entries in supported_by_file.items():
        assert any(ifd == 0 for ifd, _ in entries), \
            f"supported file without IFD 0 entry: {fname}"

    ifds_total_by_file = {
        fname: max(1, len(parse_all_ifds(os.path.join(SAMPLES_DIR, fname))))
        for fname in files
    }

    # Regenerate the manifest (derived intermediate for the reference
    # generator) from the test case lists. Written before the reference
    # asserts below so a newly supported file updates it even when its
    # reference image has not been generated yet.
    manifest_rows = []
    for fname in files:
        if fname in supported_by_file:
            for ifd, ref in sorted(supported_by_file[fname]):
                manifest_rows.append([fname, str(ifd), str(ifds_total_by_file[fname]),
                                      "supported", "1", ref, "ok"])
        else:
            manifest_rows.append([fname, "0", str(ifds_total_by_file[fname]),
                                  "unsupported", "0", "-", unsupported_by_file[fname]])
    with open(MANIFEST, "w", newline="\n") as fh:
        fh.write("file\tifd\tifds_total\tresult\tselected\treference\treason\n")
        for row in manifest_rows:
            fh.write("\t".join(row) + "\n")

    # Reference integrity asserts.
    manifest_refs = [ref for _, _, ref in supported]
    assert len(manifest_refs) == len(set(manifest_refs)), "duplicate manifest references"
    missing_refs = [r for r in manifest_refs
                    if not os.path.isfile(os.path.join(REF_DIR, r))]
    assert not missing_refs, \
        "reference images missing (run makeImagecodecsReferenceImg, then re-run this script): " \
        + ", ".join(sorted(missing_refs))
    on_disk_refs = sorted(os.listdir(REF_DIR)) if os.path.isdir(REF_DIR) else []
    assert sorted(manifest_refs) == on_disk_refs, \
        f"reference orphans/missing: manifest={sorted(manifest_refs)} disk={on_disk_refs}"

    supported_ifd0 = len(supported_by_file)
    multi_ifd_files = sum(1 for n in ifds_total_by_file.values() if n > 1)
    selected_supported = supported
    lines = []
    lines.append("# imagecodecs-samples TIFF Test Images")
    lines.append("")
    lines.append(f"This document lists the {len(files)} TIFF files in the upstream "
                 "`cgohlke/imagecodecs-samples` corpus (submodule at "
                 "`tests/imagecodecs-samples`) in a format similar to `tests/TEST_IMAGES.md`. "
                 "It is generated by `tests/generate_imagecodecs_test_images.py` from "
                 "the case lists in `tests/tiffImagecodecsTest.cpp`; do not edit the table by hand.")
    lines.append("")
    lines.append("## Source and license")
    lines.append("")
    lines.append("- Source: https://github.com/cgohlke/imagecodecs-samples")
    lines.append("- License: Creative Commons Attribution 4.0 International (CC-BY-4.0), "
                 "https://creativecommons.org/licenses/by/4.0/ — upstream states in its "
                 "`LICENSE` file: \"Creative Commons Attribution 4.0 International Public License\"")
    lines.append(f"- Pinned commit: `{sha}` "
                 f"(https://github.com/cgohlke/imagecodecs-samples/commit/{sha})")
    lines.append("- The sample files are used unmodified. Reference images are generated "
                 "locally from them with libtiff (`tests/makeImagecodecsReferenceImg.cpp`).")
    lines.append("- The CC-BY-4.0 license coexists with this project's BSD-2-Clause license; "
                 "the sample files are used for tests only.")
    lines.append("")
    lines.append("## Summary")
    lines.append("")
    lines.append(f"- Files: {len(files)}")
    lines.append(f"- Supported on IFD 0 (TiffCraft `TiffExporterAny`): {supported_ifd0}")
    lines.append(f"- Multi-IFD files: {multi_ifd_files}")
    lines.append(f"- Tested IFDs (selected supported): {len(selected_supported)}")
    lines.append(f"- Reference images: {len(on_disk_refs)}")
    lines.append("")
    lines.append("All files are 31x32, chunky and stripped unless marked: † tiled "
                 "(16x16), ‡ planar separate. Dimensions and tags are those of IFD 0. "
                 "Supported files have one or more tested IFDs; the exact mapping to "
                 "reference images is in `tests/imagecodecs-manifest.tsv`.")
    lines.append("")
    lines.append("### Test image format table")
    lines.append("")
    lines.append("The following table lists the test images.")
    lines.append("")
    lines.append("| Image | Bits per sample | Samples / Photometric | "
                 "Compression | TiffCraft support |")
    lines.append("|---|---|---|---|---|")
    for fname in files:
        tags = parse_ifd0(os.path.join(SAMPLES_DIR, fname))
        if fname in unsupported_by_file:
            support = f"❌ Not supported — {unsupported_by_file[fname]}"
        else:
            support = "✅ Supported"
        lines.append(render_row(fname, tags, support))
    lines.append("")
    lines.append("## Regeneration")
    lines.append("")
    lines.append("All outputs (manifest, references, and this document) are committed and "
                 "must be regenerated together after any pin bump. After moving the "
                 "submodule pin, stage the new gitlink first (`git add .gitmodules "
                 "tests/imagecodecs-samples`) or the generator fails its pin check; if the "
                 "file count changed, update `EXPECTED_FILE_COUNT` in the generator. The "
                 "preset/binary-dir names below are the Linux examples from `build.sh` "
                 "output; substitute your platform's equivalents:")
    lines.append("")
    lines.append("```sh")
    lines.append("# 1. Update the supported/unsupported case lists in tests/tiffImagecodecsTest.cpp.")
    lines.append("# 2. Regenerate tests/imagecodecs-manifest.tsv and this document from them:")
    lines.append("python3 tests/generate_imagecodecs_test_images.py")
    lines.append("# 3. If it reports missing reference images, generate them and re-run step 2.")
    lines.append("#    If it reports orphan references, delete those files first:")
    lines.append("cmake --preset gcc-release -DBUILD_MAKE_REFERENCE_IMG=ON")
    lines.append("cmake --build build/release --target makeImagecodecsReferenceImg -j")
    lines.append("./build/release/bin/makeImagecodecsReferenceImg tests")
    lines.append("cmake --preset gcc-release -DBUILD_MAKE_REFERENCE_IMG=OFF")
    lines.append("```")
    lines.append("")
    with open(OUTPUT, "w", newline="\n") as fh:
        fh.write("\n".join(lines))
    print(f"Wrote {OUTPUT}: {len(files)} files, {supported_ifd0} supported IFD 0, "
          f"{multi_ifd_files} multi-IFD, {len(selected_supported)} selected")
    return 0


if __name__ == "__main__":
    sys.exit(main())
