#!/usr/bin/env python3
"""Execute the cases in MAME and compare each picture with its expected report.

  bench.py [CASE...]   every tests/cases/*.case, or the cases named

A case file is zero or more "fault: <Lua call>" lines, at most one "ram: SIZE"
line (MAME's -ramsize, 8M when absent), a line "---", then the
42 rows of the expected screen. {STORED} is replaced by the CRC stored in the
image, {CRC_RD} by the CRC of the image with the case's rom_flip applied.
In a fault line, {SYM name} is the address of symbol name, from the ELF file.
Each case writes build/cases/NAME/{case.lua,screen.png,screen.txt}.
See docs/m1-hello/HELLO_DESIGN.md, section 9.
"""

import concurrent.futures
import difflib
import os
import re
import subprocess
import sys
import zlib

TOOLS = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(TOOLS)
sys.path.insert(0, TOOLS)
import crc  # noqa: E402
import screen  # noqa: E402

# Emulated seconds before the snapshot: twice the time to the summary.
SECONDS = 2

MAME = os.environ.get("MAME", "mame")
DEFAULT_RAM = "8M"      # MAME's -ramsize when a case has no ram: line
IMAGE = os.path.join(ROOT, "build", "macse30diag.rom")
ELF = os.path.join(ROOT, "build", "macse30diag.elf")
NM = os.environ.get("NM", "m68k-elf-nm")
ROMPATH = os.path.join(ROOT, "build", "roms")
CASES = os.path.join(ROOT, "tests", "cases")
OUT = os.path.join(ROOT, "build", "cases")
BENCH_LUA = os.path.join(ROOT, "tests", "bench.lua")


def parse(path):
    with open(path, encoding="utf-8") as f:
        lines = f.read().split("\n")
    if "---" not in lines:
        sys.exit(f"{path}: no '---' line")
    sep = lines.index("---")
    faults = []
    ram = DEFAULT_RAM
    for line in lines[:sep]:
        if line.startswith("fault:"):
            faults.append(line[len("fault:"):].strip())
        elif line.startswith("ram:"):
            ram = line[len("ram:"):].strip()
        elif line.strip():
            sys.exit(f"{path}: not a fault line: {line!r}")
    rows = lines[sep + 1:]
    while rows and rows[-1] == "":
        rows.pop()
    if len(rows) != screen.ROWS:
        sys.exit(f"{path}: {len(rows)} rows, expected {screen.ROWS}")
    return faults, ram, rows


def symbols():
    """name -> address, from the ELF file."""
    out = subprocess.run([NM, ELF], capture_output=True, text=True, check=True).stdout
    table = {}
    for line in out.splitlines():
        parts = line.split()
        if len(parts) == 3:
            table[parts[2]] = int(parts[0], 16)
    return table


def resolve(fault, table):
    def one(m):
        if m.group(1) not in table:
            sys.exit(f"no symbol {m.group(1)} in {ELF}")
        return f"0x{table[m.group(1)]:08X}"
    return re.sub(r"\{SYM (\w+)\}", one, fault)


def crc_read(image, faults):
    """The CRC the ROM computes when the case's rom_flip and rom_long faults
    apply: their taps are in place before step 2 reads the image."""
    data = bytearray(image)
    for fault in faults:
        for off, bit in re.findall(r"rom_flip\(\s*(\w+)\s*,\s*(\d+)\s*\)", fault):
            data[int(off, 0)] ^= 1 << int(bit)
        for addr, value in re.findall(r"rom_long\(\s*(\w+)\s*,\s*(\w+)\s*\)", fault):
            off = int(addr, 0) - 0x40000000
            if 0 <= off < len(data):
                data[off:off + 4] = (int(value, 0) & 0xFFFFFFFF).to_bytes(4, "big")
    return zlib.crc32(bytes(data[:crc.CRC_OFFSET])) & 0xFFFFFFFF


def run(name, image, table):
    faults, ram, expected = parse(os.path.join(CASES, name + ".case"))
    faults = [resolve(f, table) for f in faults]
    stored = crc.stored(image)
    expected = [r.replace("{STORED}", f"{stored:08X}")
                 .replace("{CRC_RD}", f"{crc_read(image, faults):08X}") for r in expected]

    d = os.path.join(OUT, name)
    os.makedirs(d, exist_ok=True)
    png = os.path.join(d, "screen.png")
    txt = os.path.join(d, "screen.txt")
    for stale in (png, txt):
        if os.path.exists(stale):
            os.remove(stale)
    body = "\n".join("    " + f for f in faults)
    with open(os.path.join(d, "case.lua"), "w") as f:
        f.write(f"dofile({BENCH_LUA!r})\n"
                f"bench.start{{ out = {png!r}, seconds = {SECONDS},\n"
                f"             faults = function()\n{body}\n             end }}\n")

    cmd = [MAME, "macse30", "-rompath", ROMPATH,
           "-video", "none", "-sound", "none", "-nothrottle", "-skip_gameinfo",
           "-noreadconfig", "-nonvram_save", "-snapview", "native", "-nosnapbilinear",
           "-str", "60", "-ramsize", ram,
           "-cfg_directory", d, "-nvram_directory", d, "-snapshot_directory", d,
           "-autoboot_script", os.path.join(d, "case.lua")]
    try:
        p = subprocess.run(cmd, cwd=d, capture_output=True, text=True, timeout=300)
        log = p.stdout + p.stderr
    except subprocess.TimeoutExpired as e:
        log = f"timed out after {e.timeout} s\n"
    with open(os.path.join(d, "mame.log"), "w") as f:
        f.write(log)
    if not os.path.exists(png):
        return name, False, f"{name}: no picture. MAME said:\n{log}"

    got = screen.text(png)
    with open(txt, "w", encoding="utf-8") as f:
        f.write("\n".join(got) + "\n")
    if got == expected:
        return name, True, f"{name}: ok"
    diff = difflib.unified_diff(expected, got, f"{name} expected", f"{name} got", lineterm="")
    return name, False, f"{name}: FAIL\n" + "\n".join(diff)


def main(argv):
    names = argv[1:] or sorted(f[:-5] for f in os.listdir(CASES) if f.endswith(".case"))
    if not names:
        sys.exit("no case")
    with open(IMAGE, "rb") as f:
        image = f.read()
    with concurrent.futures.ThreadPoolExecutor(max_workers=os.cpu_count()) as pool:
        table = symbols()
        results = list(pool.map(lambda n: run(n, image, table), names))
    failed = [n for n, ok, _ in results if not ok]
    for _, _, report in results:
        print(report)
    print(f"{len(names) - len(failed)} of {len(names)} cases pass")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
