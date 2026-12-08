#!/usr/bin/env python3
"""Build a Charmera EX release archive.

Usage: python3 tools/make_release.py [-o OUTDIR]

Builds HACK.BIN for both firmware builds and packs, into dist/charmera-ex-<VERSION>.zip:
  charmera-ex-<VERSION>/v012/HACK.BIN   OmniVision OV9732 cameras (supported)
  charmera-ex-<VERSION>/v008/HACK.BIN   SP140A-class cameras (experimental)
  charmera-ex-<VERSION>/HACK.INI        default settings
  charmera-ex-<VERSION>/INSTALL.md, RESTORE.md, LICENSE, CHANGELOG.md, SHA256SUMS
No firmware is included: install files are built from a firmware image by each user.
Needs arm-none-eabi-gcc on PATH, like build_payload.py.
"""
import argparse
import hashlib
import os
import subprocess
import sys
import zipfile

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BUILDS = (("v012", "OmniVision OV9732 cameras, including the Millennium Edition (supported)"),
          ("v008", "SP140A-class cameras (experimental: not yet tested on a camera)"))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("-o", "--outdir", default=os.path.join(HERE, "dist"))
    args = ap.parse_args()
    version = open(os.path.join(HERE, "VERSION")).read().strip()
    name = f"charmera-ex-{version}"
    os.makedirs(args.outdir, exist_ok=True)

    files = {}                                   # path in archive -> bytes
    for build, _ in BUILDS:
        out = os.path.join(HERE, "build", build, "HACK.BIN")
        subprocess.run([sys.executable, os.path.join(HERE, "build_payload.py"), "--fw", build, "-o", out],
                       check=True)
        files[f"{build}/HACK.BIN"] = open(out, "rb").read()
    files["HACK.INI"] = open(os.path.join(HERE, "HACK.INI"), "rb").read()
    for src, dst in (("docs/INSTALL.md", "INSTALL.md"), ("docs/RESTORE.md", "RESTORE.md"),
                     ("LICENSE", "LICENSE"), ("CHANGELOG.md", "CHANGELOG.md")):
        files[dst] = open(os.path.join(HERE, src), "rb").read()
    sums = "".join(f"{hashlib.sha256(data).hexdigest()}  {path}\n" for path, data in sorted(files.items()))
    files["SHA256SUMS"] = sums.encode()

    zpath = os.path.join(args.outdir, f"{name}.zip")
    with zipfile.ZipFile(zpath, "w", zipfile.ZIP_DEFLATED) as z:
        for path, data in sorted(files.items()):
            info = zipfile.ZipInfo(f"{name}/{path}", date_time=(2026, 1, 1, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = 0o644 << 16
            z.writestr(info, data)
    print(f"\n{zpath}")
    for build, what in BUILDS:
        print(f"  {build}/HACK.BIN  {what}")
    print(sums, end="")


if __name__ == "__main__":
    main()
