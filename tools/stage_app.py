#!/usr/bin/env python3
"""Prepare a Retro68-built app for the LC 575.

usage: stage_app.py <App.bin (MacBinary from Retro68)> <outdir> [Mac name]

Sets the Finder "has bundle" flag (Rez can't), so the Finder uses the app's
BNDL/icon, clears "inited" so the Finder registers it, then writes
<outdir>/<name>.bin (MacBinary II, CRC fixed) and <outdir>/<name>.hqx.
The optional Mac name renames the file (CMake targets can't have spaces).
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from rsrcfork import _crc_xmodem, encode_binhex, macbinary_info  # noqa: E402

HAS_BUNDLE = 0x2000
INITED = 0x0100


def main(argv):
    if len(argv) not in (3, 4):
        print(__doc__)
        return 2
    with open(argv[1], "rb") as fh:
        mb = bytearray(fh.read())
    if len(argv) == 4:
        new = argv[3].encode("mac_roman")
        if not 1 <= len(new) <= 31:
            print("Mac name must be 1..31 characters")
            return 2
        mb[1] = len(new)
        mb[2:65] = new.ljust(63, bytes(1))
    name, ftype, creator, flags, data, rsrc = macbinary_info(bytes(mb))
    flags = (flags | HAS_BUNDLE) & ~INITED
    mb[73] = flags >> 8           # Finder flags, high byte
    mb[101] = flags & 0xFF        # Finder flags, low byte (MacBinary II)
    if mb[122] < 129:
        mb[122] = mb[123] = 129   # mark as MacBinary II so the low byte counts
    struct.pack_into(">H", mb, 124, _crc_xmodem(bytes(mb[:124])))
    os.makedirs(argv[2], exist_ok=True)
    base = os.path.join(argv[2], name)
    with open(base + ".bin", "wb") as fh:
        fh.write(mb)
    with open(base + ".hqx", "wb") as fh:
        fh.write(encode_binhex(name, ftype, creator, flags, data, rsrc))
    print("staged %s (%s/%s, flags $%04X) -> %s.bin, .hqx"
          % (name, ftype.decode(), creator.decode(), flags, base))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
