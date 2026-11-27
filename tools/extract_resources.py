#!/usr/bin/env python3
"""Write every resource of a Mac file to <outdir>/<TYPE>_<id>.bin.

usage: extract_resources.py <file (.bin/.hqx/AppleDouble/raw fork)> <outdir>

Used to turn a real "CD Remote Programs" into plain fixture files that the
C host tests (tests/host) can compare against byte-for-byte.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from rsrcfork import load_fork, parse_fork  # noqa: E402


def main(argv):
    if len(argv) != 3:
        print(__doc__)
        return 2
    with open(argv[1], "rb") as fh:
        res = parse_fork(load_fork(fh.read())[1])
    os.makedirs(argv[2], exist_ok=True)
    for key, val in res.items():
        if key == "__attrs__":
            continue
        rtype, rid = key
        name = "%s_%d.bin" % (rtype.strip(), rid)
        with open(os.path.join(argv[2], name), "wb") as fh:
            fh.write(val["data"])
        print(name, len(val["data"]))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
