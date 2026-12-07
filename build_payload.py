#!/usr/bin/env python3
"""Build all mods (mods/*.c, entry point main() in mods/main.c) into HACK.BIN.

Usage:
  python3 build_payload.py                 # v008 build -> HACK.BIN
  python3 build_payload.py --fw v012       # v012 build -> build/v012/HACK.BIN
  python3 build_payload.py --listing       # also print the disassembly

Firmware addresses come from tools/fwaddrs.py, written into a generated fw_addrs.h. The payload
checks at start-up that it runs on the build it was made for and otherwise does nothing.
"""
import argparse
import glob
import struct
import os
import shutil
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "tools"))
import fwaddrs  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
TOOLS = os.path.expanduser("~/Library/Arduino15/packages/adafruit/tools/arm-none-eabi-gcc/9-2019q4/bin")
SDK = os.path.join(HERE, "sdk")
CFLAGS = ["-mcpu=arm7tdmi", "-marm", "-Os", "-fPIE", "-ffreestanding", "-fno-builtin",
          "-fno-tree-loop-distribute-patterns", "-ffunction-sections", "-Wall", "-I", SDK]
MAX_SIZE = 0x10000  # the loader reads at most 64 KB
VERSION = open(os.path.join(HERE, "VERSION")).read().strip()
CFLAGS.append(f'-DCEX_VERSION="{VERSION}"')


def tool(name):
    """arm-none-eabi tool from PATH, or from the Adafruit Arduino board package."""
    return shutil.which("arm-none-eabi-" + name) or os.path.join(TOOLS, "arm-none-eabi-" + name)


def seal(path):
    """Writes the image size and checksum that crt0 checks before running (words 1 and 2)."""
    data = bytearray(open(path, "rb").read())
    if len(data) % 4 or data[4:12] != bytes(8) or struct.unpack_from("<I", data, 0)[0] >> 24 != 0xEA:
        sys.exit("payload does not start with crt0's check header")
    total = 0
    for (w,) in struct.iter_unpack("<I", data):
        total = (((total << 1) | (total >> 31)) + w) & 0xFFFFFFFF
    struct.pack_into("<II", data, 4, len(data), total)
    open(path, "wb").write(data)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--listing", action="store_true")
    ap.add_argument("--fw", choices=sorted(fwaddrs.BUILDS), default="v008",
                    help="firmware build to target (default v008)")
    ap.add_argument("-o", "--output")
    args = ap.parse_args()
    if not args.output:
        args.output = os.path.join(HERE, "HACK.BIN") if args.fw == "v008" else \
            os.path.join(HERE, "build", args.fw, "HACK.BIN")
    os.makedirs(os.path.dirname(os.path.abspath(args.output)), exist_ok=True)

    srcs = sorted(glob.glob(os.path.join(HERE, "mods", "*.c")))
    with tempfile.TemporaryDirectory() as tmp:
        elf = os.path.join(tmp, "payload.elf")
        open(os.path.join(tmp, "fw_addrs.h"), "w").write(fwaddrs.c_header(args.fw))
        subprocess.run([tool("gcc"), *CFLAGS, "-I", tmp, "-nostdlib", "-Wl,--gc-sections", "-Wl,--no-warn-mismatch",
                        "-T", os.path.join(SDK, "payload.ld"), "-o", elf,
                        os.path.join(SDK, "crt0.S"), os.path.join(SDK, "lib.c"), *srcs, "-lgcc"], check=True)
        subprocess.run([tool("objcopy"), "-O", "binary", "-R", ".bss", elf, args.output], check=True)
        nm = subprocess.run([tool("nm"), elf], capture_output=True, text=True, check=True).stdout
        bss_end = int(next(l.split()[0] for l in nm.splitlines() if l.endswith(" __bss_end")), 16)
        open(os.path.splitext(args.output)[0] + ".map", "w").write(nm)  # symbols for emulate.py
        if args.listing:
            print(subprocess.run([tool("objdump"), "-d", "-h", elf], capture_output=True, text=True).stdout)
    seal(args.output)
    size = os.path.getsize(args.output)
    if bss_end <= MAX_SIZE:
        # Always 64 KB on the card: the loader reads up to 64 KB anyway (crt0's check covers only
        # the image, and .bss is zeroed after it). A file whose size never changes can be
        # updated in place, so its directory entry is never rewritten; updates made through
        # the camera's USB disk mode were seen to lose the new size (see docs).
        with open(args.output, "ab") as f:
            f.write(bytes(MAX_SIZE - size))
    if bss_end > MAX_SIZE:
        sys.exit(f"Payload needs {bss_end} bytes with .bss; the loader's buffer is {MAX_SIZE}.")
    print(f"Charmera EX {VERSION}: {args.output}  {size} bytes (+{bss_end - size} bytes .bss, padded to {MAX_SIZE}), firmware build {args.fw}")


if __name__ == "__main__":
    main()
