#!/usr/bin/env python3
"""The ROM SIMM's four flash chips: one byte of each 32-bit word per chip.

  simm.py split IMAGE DIR   write DIR/uc1.bin to uc4.bin, 512K each
  simm.py join DIR OUT      the image the four chip files hold, 2M

The first byte of a word (D24-D31) is on uc4, the last (D0-D7) on uc1, as on
Fred's ROM-inator, read back on 2026-11-29. The image is repeated up to the
SIMM's 2M, as the stock 256K ROM repeats in its address space (macii.cpp:895).
"""

import os
import sys

CHIP_SIZE = 0x80000
SIMM_SIZE = 4 * CHIP_SIZE
CHIPS = ("uc4", "uc3", "uc2", "uc1")    # the bytes of a word, first to last


def split(image):
    if not image or SIMM_SIZE % len(image) or len(image) % 4:
        sys.exit(f"{len(image)} bytes: the image must divide {SIMM_SIZE} and be whole longs")
    full = image * (SIMM_SIZE // len(image))
    return {name: full[lane::4] for lane, name in enumerate(CHIPS)}


def join(chips):
    full = bytearray(SIMM_SIZE)
    for lane, name in enumerate(CHIPS):
        full[lane::4] = chips[name]
    return bytes(full)


def read(path, size=None):
    with open(path, "rb") as f:
        data = f.read()
    if size is not None and len(data) != size:
        sys.exit(f"{path}: {len(data)} bytes, expected {size}")
    return data


def main(argv):
    if len(argv) != 4 or argv[1] not in ("split", "join"):
        sys.exit(__doc__)
    cmd, src, dst = argv[1:]
    if cmd == "split":
        os.makedirs(dst, exist_ok=True)
        for name, data in split(read(src)).items():
            with open(os.path.join(dst, name + ".bin"), "wb") as f:
                f.write(data)
    else:
        chips = {name: read(os.path.join(src, name + ".bin"), CHIP_SIZE) for name in CHIPS}
        with open(dst, "wb") as f:
            f.write(join(chips))


if __name__ == "__main__":
    main(sys.argv)
