#!/usr/bin/env python3
"""Build packaging/macos/AgIsoDDOPGenerator.icns from packaging/agisoddopgenerator.svg.

Needs rsvg-convert (librsvg2-bin on Debian and Ubuntu, librsvg on Homebrew). The icon is
committed, so run this only after changing the SVG:

    packaging/macos/make-icns.py
"""

import os
import re
import struct
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SVG = os.path.join(ROOT, "packaging", "agisoddopgenerator.svg")
ICNS = os.path.join(ROOT, "packaging", "macos", "AgIsoDDOPGenerator.icns")

# macOS app icons keep their artwork inside 824 of 1024 pixels, so it lines up with other icons
ARTWORK_SHARE = 824 / 1024

# Element type and pixel size; every element holds a PNG
ELEMENTS = [
    ("icp4", 16),
    ("icp5", 32),
    ("icp6", 64),
    ("ic07", 128),
    ("ic08", 256),
    ("ic09", 512),
    ("ic10", 1024),
    ("ic11", 32),
    ("ic12", 64),
    ("ic13", 256),
    ("ic14", 512),
]


def padded_svg(text):
    match = re.search(r'viewBox="([-\d.]+) ([-\d.]+) ([\d.]+) ([\d.]+)"', text)
    if match is None:
        sys.exit("No viewBox in " + SVG)
    x, y, width, height = (float(value) for value in match.groups())
    side = max(width, height) / ARTWORK_SHARE
    left = x - (side - width) / 2
    top = y - (side - height) / 2
    text = text.replace(match.group(0), 'viewBox="%.3f %.3f %.3f %.3f"' % (left, top, side, side), 1)
    text = re.sub(r'(<svg[^>]*?) width="[\d.]+"', r"\1", text, count=1)
    return re.sub(r'(<svg[^>]*?) height="[\d.]+"', r"\1", text, count=1)


def main():
    with open(SVG, encoding="utf-8") as source:
        svg = padded_svg(source.read())

    with tempfile.TemporaryDirectory() as work:
        padded = os.path.join(work, "icon.svg")
        with open(padded, "w", encoding="utf-8") as target:
            target.write(svg)

        pngs = {}
        for size in sorted({size for _, size in ELEMENTS}):
            png = os.path.join(work, "%d.png" % size)
            subprocess.run(["rsvg-convert", "-w", str(size), "-h", str(size), "-o", png, padded], check=True)
            with open(png, "rb") as image:
                pngs[size] = image.read()

    body = b"".join(
        kind.encode("ascii") + struct.pack(">I", 8 + len(pngs[size])) + pngs[size] for kind, size in ELEMENTS
    )
    with open(ICNS, "wb") as icns:
        icns.write(b"icns" + struct.pack(">I", 8 + len(body)) + body)


if __name__ == "__main__":
    main()
