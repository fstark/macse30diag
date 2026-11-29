#!/usr/bin/env python3
"""Execute the cases in MAME and compare each picture with its expected report.

  bench.py [CASE...]   every tests/cases/*.case, or the cases named

A case file is zero or more "fault: <Lua call>" lines, then at most one of
each of these, before a line "---" and the 34 rows of the expected screen:

  ram: SIZE            MAME's -ramsize (8M when absent)
  rtc: YYYYMMDDhhmmss  the clock chip's time (DEFAULT_RTC when absent), in UTC
  mame: OPTIONS        more MAME options, as shell words (mame: -fdc:1 "")
  vrom: real           Fred's video ROM (build/roms-real); skipped without it
  passes: N            the picture at the end of pass N (1 when absent)

{STORED} is replaced by the CRC stored in the image, {CRC_RD} by the CRC of
the image with the case's rom_flip and rom_long applied; {VCRC} by the stand-in
video ROM's stored checksum, {VCRC_RD} by its checksum with the case's
vrom_flip applied (tools/vrom.py). In a fault line, {SYM name} is the address
of symbol name, from the ELF file.
Each case writes build/cases/NAME/{case.lua,screen.png,screen.txt}.
See docs/m1-hello/HELLO_DESIGN.md, section 9, and docs/m5-rest/REST_DESIGN.md,
section 9, and docs/m6-passes/PASSES_DESIGN.md, section 9.1.
"""

import concurrent.futures
import difflib
import os
import re
import shlex
import shutil
import subprocess
import sys
import zlib

TOOLS = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(TOOLS)
sys.path.insert(0, TOOLS)
import crc  # noqa: E402
import screen  # noqa: E402
import vrom  # noqa: E402

# Emulated seconds before the picture when the case's last pass never ends (a
# video RAM fault, a crash): three times the time to the first summary. Each
# pass after the first adds a slice of the cell test, about 25 s.
SECONDS = 6
PASS_SECONDS = 60

MAME = os.environ.get("MAME", "mame")
DEFAULT_RAM = "8M"      # MAME's -ramsize when a case has no ram: line
DEFAULT_RTC = "20261121140500"  # the clock chip's time when a case has no rtc: line
IMAGE = os.path.join(ROOT, "build", "macse30diag.rom")
ELF = os.path.join(ROOT, "build", "macse30diag.elf")
NM = os.environ.get("NM") or shutil.which("m68k-elf-nm") or "m68k-linux-gnu-nm"
ROMPATH = os.path.join(ROOT, "build", "roms")
REAL_ROMPATH = os.path.join(ROOT, "build", "roms-real")
REAL_VROM = os.path.join(ROOT, "apple", "se30vrom.uk6")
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
    opts = {"ram": DEFAULT_RAM, "rtc": DEFAULT_RTC, "mame": "", "vrom": "", "passes": "1"}
    for line in lines[:sep]:
        key = line.split(":", 1)[0]
        if key == "fault":
            faults.append(line[len("fault:"):].strip())
        elif key in opts and ":" in line:
            opts[key] = line.split(":", 1)[1].strip()
        elif line.strip():
            sys.exit(f"{path}: not a case line: {line!r}")
    if opts["vrom"] not in ("", "real"):
        sys.exit(f"{path}: vrom: real is the only value")
    if not opts["passes"].isdigit() or int(opts["passes"]) < 1:
        sys.exit(f"{path}: passes: a number from 1")
    rows = lines[sep + 1:]
    while rows and rows[-1] == "":
        rows.pop()
    if len(rows) != screen.ROWS:
        sys.exit(f"{path}: {len(rows)} rows, expected {screen.ROWS}")
    return faults, opts, rows


def symbols():
    """name -> address, from the ELF file; "name:end" -> its end, for the
    symbols with a size."""
    out = subprocess.run([NM, "-S", ELF], capture_output=True, text=True, check=True).stdout
    table = {}
    for line in out.splitlines():
        parts = line.split()
        if len(parts) == 3:
            table[parts[2]] = int(parts[0], 16)
        elif len(parts) == 4:
            table[parts[3]] = int(parts[0], 16)
            table[parts[3] + ":end"] = int(parts[0], 16) + int(parts[1], 16)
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


def vcrc_read(faults):
    """The stand-in video ROM's checksum as the ROM computes it with the
    case's vrom_flip(off, bit) faults applied."""
    data = bytearray(vrom.stand_in())
    for fault in faults:
        for off, bit in re.findall(r"vrom_flip\(\s*(\w+)\s*,\s*(\d+)\s*\)", fault):
            data[int(off, 0)] ^= 1 << int(bit)
    return vrom.checksum(bytes(data))


def run(name, image, table):
    faults, opts, expected = parse(os.path.join(CASES, name + ".case"))
    rompath = ROMPATH
    if opts["vrom"] == "real":
        if not os.path.exists(REAL_VROM):
            return name, None, f"{name}: skipped, no {os.path.relpath(REAL_VROM, ROOT)}"
        rompath = REAL_ROMPATH
    faults = [resolve(f, table) for f in faults]
    stored = crc.stored(image)
    vstored = int.from_bytes(vrom.stand_in()[vrom.CRC_AT:vrom.CRC_AT + 4], "big")
    expected = [r.replace("{STORED}", f"{stored:08X}")
                 .replace("{CRC_RD}", f"{crc_read(image, faults):08X}")
                 .replace("{VCRC}", f"{vstored:08X}")
                 .replace("{VCRC_RD}", f"{vcrc_read(faults):08X}") for r in expected]

    d = os.path.join(OUT, name)
    os.makedirs(d, exist_ok=True)
    png = os.path.join(d, "screen.png")
    txt = os.path.join(d, "screen.txt")
    for stale in (png, txt):
        if os.path.exists(stale):
            os.remove(stale)
    body = "\n".join("    " + f for f in faults)
    passes = int(opts["passes"])
    seconds = SECONDS + PASS_SECONDS * (passes - 1)
    with open(os.path.join(d, "case.lua"), "w") as f:
        f.write(f"dofile({BENCH_LUA!r})\n"
                f"bench.start{{ out = {png!r}, seconds = {seconds}, passes = {passes},\n"
                f"             pass_addr = 0x{table['pass_number']:08X},"
                f" limit_addr = 0x{table['pass_limit']:08X},\n"
                f"             main_lo = 0x{table['c_main']:08X},"
                f" main_hi = 0x{table['c_main:end']:08X},\n"
                f"             faults = function()\n{body}\n             end }}\n")

    cmd = [MAME, "macse30", "-rompath", rompath,
           "-video", "none", "-sound", "none", "-nothrottle", "-skip_gameinfo",
           "-noreadconfig", "-nonvram_save", "-snapview", "native", "-nosnapbilinear",
           "-str", str(seconds + 10), "-ramsize", opts["ram"], "-rtc", opts["rtc"],
           "-cfg_directory", d, "-nvram_directory", d, "-snapshot_directory", d,
           "-autoboot_script", os.path.join(d, "case.lua")] + shlex.split(opts["mame"])
    env = dict(os.environ, TZ="UTC")     # -rtc is read as local time (machine.cpp:177-235)
    try:
        p = subprocess.run(cmd, cwd=d, env=env, capture_output=True, text=True, timeout=300)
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
    failed = [n for n, ok, _ in results if ok is False]
    skipped = [n for n, ok, _ in results if ok is None]
    for _, _, report in results:
        print(report)
    ran = len(names) - len(skipped)
    print(f"{ran - len(failed)} of {ran} cases pass" + (f", {len(skipped)} skipped" if skipped else ""))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
