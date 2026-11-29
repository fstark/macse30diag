#!/usr/bin/env python3
"""The release zip: the four chip files and a short text file.

  release.py IMAGE SIMMDIR OUT.zip

The zip holds a folder macse30diag-VERSION/ with uc1.bin to uc4.bin (from
`make simm`) and README.txt: the version (the title on the screen, from
src/report.S), the ROM's checksum (its last 4 bytes) and the source it was
built from (git describe).
"""

import os
import re
import subprocess
import sys
import zipfile

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
LANES = (("uc4.bin", "D24-D31"), ("uc3.bin", "D16-D23"), ("uc2.bin", "D8-D15"), ("uc1.bin", "D0-D7"))


def version():
    with open(os.path.join(ROOT, "src", "report.S")) as f:
        m = re.search(r'^s_title:\s*\.asciz\s*"SE/30 DIAG ([^"]+)"', f.read(), re.M)
    if not m:
        sys.exit("release.py: no s_title in src/report.S")
    return m.group(1)


def source():
    try:
        return subprocess.run(["git", "describe", "--tags", "--always", "--dirty"], cwd=ROOT,
                              capture_output=True, text=True, check=True).stdout.strip()
    except (OSError, subprocess.CalledProcessError):
        return "unknown"


def main(argv):
    if len(argv) != 4:
        sys.exit(__doc__)
    image, simm, out = argv[1:]
    with open(image, "rb") as f:
        crc = f.read()[-4:].hex().upper()
    v = version()
    folder = f"macse30diag-{v}"
    files = "\n".join(f"  {name}  {lanes}" for name, lanes in LANES)
    text = f"""macse30diag {v}: a diagnostic ROM for the Macintosh SE/30
https://github.com/fstark/macse30diag

The screen's title reads "SE/30 DIAG {v}".
ROM checksum: {crc} (the ROM checksum line shows it)
Built from: {source()}

Four chip files for a ROM SIMM of four 512 KB flash chips, one byte of
each 32-bit word per chip:
{files}
Each holds the 256 KB ROM repeated to the SIMM's 2 MB, as Apple's ROM is.
If you have Apple's ROM as four files for your SIMM, these go in the same
order.
"""
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr(f"{folder}/README.txt", text)
        for name, _ in LANES:
            z.write(os.path.join(simm, name), f"{folder}/{name}")
    print(f"{out}: {folder}, checksum {crc}")


if __name__ == "__main__":
    main(sys.argv)
