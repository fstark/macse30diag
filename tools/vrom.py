#!/usr/bin/env python3
"""The stand-in video ROM: our own 8K, ending in the identification block the
SE/30's video ROM (UK6) ends with, so that the ROM's video ROM test runs in
MAME with no Apple file. See docs/m5-rest/REST_DESIGN.md, sections 2, 5.7, 8.

  vrom.py OUT        write the stand-in
  vrom.py --crc      print its stored checksum, 8 hex digits
  vrom.py --check F  print the checksum of F computed as the ROM does, and the stored one

The block's last 20 bytes (Designing Cards and Drivers, 3rd ed., pp.156-160):
DirectoryOffset +1FEC, Length +1FF0, CRC +1FF4, RevisionLevel +1FF8,
Format +1FF9, TestPattern +1FFA, Reserved +1FFE, ByteLanes +1FFF.
"""

import sys

SIZE = 0x2000
BLOCK = SIZE - 20
CRC_AT = 0x1FF4
PATTERN = 0x5A932BC7


def checksum(data, length=None):
    """Rotate left 1, add the byte, over Length bytes ending at the top; the
    CRC field counts as 0."""
    if length is None:
        length = int.from_bytes(data[0x1FF0:0x1FF4], "big")
    if length == 0 or length > SIZE:
        length = SIZE
    s = 0
    for i in range(SIZE - length, SIZE):
        s = ((s << 1) | (s >> 31)) & 0xFFFFFFFF
        if not CRC_AT <= i < CRC_AT + 4:
            s = (s + data[i]) & 0xFFFFFFFF
    return s


def stand_in():
    data = bytearray((i * 0x9D + (i >> 8) * 0x5B + 0x11) & 0xFF for i in range(BLOCK))
    data += (0x00FFFFEC).to_bytes(4, "big")       # DirectoryOffset: -20, the block
    data += SIZE.to_bytes(4, "big")               # Length
    data += bytes(4)                              # CRC, below
    data += bytes([1, 1])                         # RevisionLevel, Format
    data += PATTERN.to_bytes(4, "big")
    data += bytes([0x00, 0x0F])                   # Reserved, ByteLanes
    data[CRC_AT:CRC_AT + 4] = checksum(data).to_bytes(4, "big")
    # The address line test (design 5.7) needs byte i and byte i ^ (1 << k)
    # to differ for some i < 256, for every line k; every data bit must be 0
    # and 1 somewhere.
    for k in range(13):
        assert any(data[i] != data[i ^ (1 << k)] for i in range(256)), k
    for b in range(8):
        assert any(x >> b & 1 for x in data) and any(not x >> b & 1 for x in data), b
    return bytes(data)


def main(argv):
    if len(argv) == 2 and argv[1] == "--crc":
        print(f"{int.from_bytes(stand_in()[CRC_AT:CRC_AT + 4], 'big'):08X}")
    elif len(argv) == 3 and argv[1] == "--check":
        with open(argv[2], "rb") as f:
            data = f.read()
        print(f"{checksum(data):08X} {int.from_bytes(data[CRC_AT:CRC_AT + 4], 'big'):08X}")
    elif len(argv) == 2:
        with open(argv[1], "wb") as f:
            f.write(stand_in())
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main(sys.argv)
