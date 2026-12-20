#!/usr/bin/env python3
"""Tell which firmware build a Charmera needs, from a photo it took on its ORIGINAL firmware.

Usage: python3 tools/which_build.py PICT0001.jpg [more.jpg ...]

The builds differ in the JPEG header they write for photos (checked in the firmware code):
  - v006 / v008_test (SuperPix SP140A-class sensor): 1,424-byte header with an EXIF block
    ("Generalplus")
  - v012 (OmniVision OV9732 sensor): bare 624-byte header, no EXIF
The header shows the firmware family, not the sensor. An EXIF header means SP140A (v006/v008
can't take photos on an OV9732). A bare header usually means OV9732, but at least one SP140A
camera shipped with a build that writes it too (issue #1), so it's a strong hint, not proof.
A photo taken after flashing tells you what the camera runs now, not what it needs.
"""
import struct
import sys


def header_info(data):
    """(header length up to and including the SOS segment, has EXIF) or None if not a JPEG."""
    if data[:2] != b"\xff\xd8":
        return None
    i, exif = 2, False
    while i + 4 <= len(data) and data[i] == 0xFF:
        marker = data[i + 1]
        length = struct.unpack(">H", data[i + 2:i + 4])[0]
        if marker == 0xE1 and data[i + 4:i + 10] == b"Exif\0\0":
            exif = True
        if marker == 0xDA:              # start of scan: the header ends with this segment
            return i + 2 + length, exif
        i += 2 + length
    return None


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    for path in sys.argv[1:]:
        info = header_info(open(path, "rb").read(4096))
        if info is None:
            print(f"{path}: not a JPEG from this camera")
            continue
        length, exif = info
        if length == 624 and not exif:
            verdict = ("probably v012 (OmniVision OV9732): use the v012 image. Some SP140A cameras "
                       "write this header too: if photo mode freezes after installing, switch to v008 "
                       "(docs/RESTORE.md, \"Switching to the other build\")")
        elif exif and length == 1424:
            verdict = "v006/v008_test (SP140A-class): use the v008_test image"
        else:
            verdict = "unknown header; please open an issue with the photo's first 2 KB"
        print(f"{path}: {length}-byte header, {'EXIF' if exif else 'no EXIF'} -> {verdict}")


if __name__ == "__main__":
    main()
