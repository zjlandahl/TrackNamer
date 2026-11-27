#!/usr/bin/env python3
"""Dump an Apple "CD Remote Programs" database (Technote DV 25).

usage: cdrp_dump.py <file> [--toc a.toc.txt ...]

<file> may be MacBinary, AppleDouble/AppleSingle, BinHex or a raw resource
fork. With --toc, every IndX entry is matched against the TOC files and each
candidate meaning of the IndX "disc length" field is tested, to settle
PLAN.md section 4.4 unknown #1.
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from rsrcfork import load_fork, parse_fork  # noqa: E402


def bcd(b):
    return (b >> 4) * 10 + (b & 0x0F)


def is_bcd(b):
    return (b >> 4) <= 9 and (b & 0x0F) <= 9


def msf(frames):
    return "%02d:%02d:%02d" % (frames // 4500, frames // 75 % 60, frames % 75)


def read_toc(path):
    """Parse the text format written by tools/tocdump (see docs/research.md)."""
    toc = {"name": os.path.basename(path), "tracks": {}}
    with open(path, encoding="utf-8") as fh:
        lines = fh.readlines()
    for line in lines:
        f = line.split("#", 1)[0].split()
        if not f:
            continue

        def fr(s):
            m, s_, x = (int(v) for v in s.split(":"))
            return (m * 60 + s_) * 75 + x
        if f[0] == "first":
            toc["first"] = int(f[1])
        elif f[0] == "last":
            toc["last"] = int(f[1])
        elif f[0] == "leadout":
            toc["leadout"] = fr(f[1])
        elif f[0] == "track":
            toc["tracks"][int(f[1])] = fr(f[2])
    return toc


def length_candidates(toc):
    """Candidate meanings for the IndX length, all in frames."""
    t1 = toc["tracks"][min(toc["tracks"])]
    lo = toc["leadout"]
    return {
        "lead-out address": lo,
        "lead-out - 150 (2 s lead-in)": lo - 150,
        "lead-out - track 1 start": lo - t1,
    }


def decode_indx(d):
    version, count = struct.unpack(">HH", d[:4])
    entries = []
    for i in range(count):
        e = d[4 + 6 * i:10 + 6 * i]
        if len(e) < 6:
            break
        ntracks = e[0]
        raw = e[1:4]
        rid = struct.unpack(">h", e[4:6])[0]
        entries.append({
            "ntracks": ntracks,
            "raw": raw,
            "bcd_ok": all(is_bcd(b) for b in raw),
            "bcd_frames": (bcd(raw[0]) * 60 + bcd(raw[1])) * 75 + bcd(raw[2]),
            "bin_value": int.from_bytes(raw, "big"),
            "id": rid,
        })
    return version, count, entries, len(d)


def decode_prog(d):
    n = struct.unpack(">H", d[:2])[0]
    return n, [(d[2 + 2 * i], bcd(d[3 + 2 * i]), d[3 + 2 * i]) for i in range(n)]


def decode_strn(d):
    n = struct.unpack(">H", d[:2])[0]
    out = []
    p = 2
    for _ in range(n):
        ln = d[p]
        out.append(d[p + 1:p + 1 + ln].decode("mac_roman"))
        p += 1 + ln
    return n, out, len(d) - p


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    path = argv[1]
    tocs = []
    if "--toc" in argv:
        tocs = [read_toc(p) for p in argv[argv.index("--toc") + 1:]]
    with open(path, "rb") as fh:
        fmt, fork = load_fork(fh.read())
    res = parse_fork(fork)
    print("file: %s  (container: %s, fork %d bytes)" % (path, fmt, len(fork)))
    types = sorted({k[0] for k in res if k != "__attrs__"})
    print("resource types:", ", ".join("'%s'x%d" % (t, sum(1 for k in res if k[0] == t)) for t in types))

    indx = [k for k in res if k[0] == "IndX"]
    if not indx:
        print("!! no IndX resource")
        return 1
    if indx != [("IndX", 128)]:
        print("!! unexpected IndX set:", indx)
    version, count, entries, size = decode_indx(res[indx[0]]["data"])
    print("\nIndX %d: version $%04X, %d CDs, %d bytes (expected %d)"
          % (indx[0][1], version, count, size, 4 + 6 * count))

    verdict = {}
    for i, e in enumerate(entries):
        print("\n--- CD #%d  ID %d  tracks %d  length bytes %s"
              % (i, e["id"], e["ntracks"], e["raw"].hex(" ")))
        print("    as BCD: %s%s   as binary: %d (=%s if frames)"
              % (msf(e["bcd_frames"]), "" if e["bcd_ok"] else " (NOT valid BCD)",
                 e["bin_value"], msf(e["bin_value"])))
        prog = res.get(("ProG", e["id"]))
        strn = res.get(("STR#", e["id"]))
        if prog:
            n, steps = decode_prog(prog["data"])
            default = all(f == 1 and t == i + 1 for i, (f, t, _) in enumerate(steps))
            print("    ProG: %d steps %s" % (n, "(default order, all play)" if default else
                  " ".join("%s%d" % ("" if f else "-", t) for f, t, _ in steps)))
        else:
            print("    !! no ProG %d" % e["id"])
        if strn:
            n, strs, extra = decode_strn(strn["data"])
            print("    STR#: count %d (= 1 + tracks? %s)%s"
                  % (n, n == 1 + e["ntracks"], "  trailing bytes: %d" % extra if extra else ""))
            for j, s in enumerate(strs):
                print("      %2d %s %r" % (j + 1, "disc " if j == 0 else "trk%2d" % j, s))
        else:
            print("    !! no STR# %d" % e["id"])

        for toc in tocs:
            ntr = toc["last"] - toc["first"] + 1
            if ntr != e["ntracks"]:
                continue
            for label, frames in length_candidates(toc).items():
                hit_bcd = e["bcd_ok"] and frames == e["bcd_frames"]
                hit_bin = frames == e["bin_value"]
                if hit_bcd or hit_bin:
                    enc = "BCD M:S:F" if hit_bcd else "binary frame count"
                    print("    MATCH %s: %s, encoded as %s" % (toc["name"], label, enc))
                    verdict.setdefault((label, enc), []).append(toc["name"])
    if tocs:
        print("\n=== length field verdict ===")
        if not verdict:
            print("no candidate matched; compare the numbers above by hand")
        for (label, enc), names in verdict.items():
            print("  %s, %s: %s" % (label, enc, ", ".join(names)))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
