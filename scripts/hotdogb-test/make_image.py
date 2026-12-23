#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Pack a header v2 image for "fastboot boot". Never flash the result."""
import argparse
import hashlib
from pathlib import Path
import struct

PAGE = 4096
MAX_KERNEL = 0x03400000


def pad(data):
    return data + bytes(-len(data) % PAGE)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--kernel", type=Path, required=True)
    parser.add_argument("--ramdisk", type=Path, required=True)
    parser.add_argument("--dtb", type=Path, nargs="+", required=True)
    parser.add_argument("--cmdline", default="console=tty0 ignore_loglevel panic=10")
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()

    kernel, ramdisk = args.kernel.read_bytes(), args.ramdisk.read_bytes()
    dtb = b"".join(path.read_bytes() for path in args.dtb)
    if kernel[56:60] != b"ARM\x64":
        raise SystemExit("kernel is not an uncompressed arm64 Image")
    if struct.unpack_from("<Q", kernel, 16)[0] > MAX_KERNEL:
        raise SystemExit("kernel is larger than the bootloader allows")

    digest = hashlib.sha1()
    for part in (kernel, ramdisk, b"", b"", dtb):
        digest.update(part + struct.pack("<I", len(part)))
    # Addresses match the boot.img that this phone already starts from.
    header = struct.pack("<8s10I", b"ANDROID!", len(kernel), 0x8000, len(ramdisk), 0x01000000,
                         0, 0, 0x100, PAGE, 2, 0x220001AA)
    header += struct.pack("<16s512s32s1024s", b"7t-test", args.cmdline.encode(),
                          digest.digest(), b"")
    header += struct.pack("<IQIIQ", 0, 0, 1660, len(dtb), 0x01F00000)
    assert len(header) == 1660
    args.output.write_bytes(pad(header) + pad(kernel) + pad(ramdisk) + pad(dtb))


if __name__ == "__main__":
    main()
