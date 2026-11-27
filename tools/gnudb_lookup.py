#!/usr/bin/env python3
"""Look up a disc on GnuDB over CDDBP from a modern machine (Phase 0).

usage: gnudb_lookup.py <disc.toc.txt> [--save transcript.txt]
                       [--hello "user host"] [--server host:port]

Computes the CDDB disc ID from a tocdump TOC file, runs
hello / proto 6 / query / read (every match) / quit, and prints the raw
session. --save writes it to a file (use tests/fixtures/<name>.gnudb.txt).
The default hello is deliberately anonymous: "tracknamer localhost".
"""
import socket
import sys
import os

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from cdrp_dump import read_toc  # noqa: E402


def disc_id(offsets, leadout):
    """offsets/leadout in absolute frames (including the 150-frame lead-in)."""
    n = sum(sum(map(int, str(o // 75))) for o in offsets)
    t = leadout // 75 - offsets[0] // 75
    return ((n % 0xFF) << 24) | (t << 8) | len(offsets)


def main(argv):
    args = argv[1:]

    def opt(name, default):
        if name in args:
            i = args.index(name)
            val = args[i + 1]
            del args[i:i + 2]
            return val
        return default
    save = opt("--save", None)
    hello = opt("--hello", "tracknamer localhost")
    host, port = opt("--server", "gnudb.gnudb.org:8880").split(":")
    if len(args) != 1:
        print(__doc__)
        return 2
    toc = read_toc(args[0])
    tracks = [toc["tracks"][t] for t in sorted(toc["tracks"])]
    did = disc_id(tracks, toc["leadout"])
    query = "cddb query %08x %d %s %d" % (did, len(tracks), " ".join(map(str, tracks)),
                                          toc["leadout"] // 75)
    log = []
    s = socket.create_connection((host, int(port)), timeout=20)
    f = s.makefile("rb")

    def rl():
        # keep the server's exact bytes: it does not always send valid UTF-8
        line = f.readline().rstrip(b"\r\n").decode("utf-8", "surrogateescape")
        log.append("< " + line)
        return line

    def send(cmd):
        log.append("> " + cmd)
        s.sendall((cmd + "\r\n").encode("utf-8"))
        return rl()

    def body():
        lines = []
        while True:
            line = rl()
            if line == ".":
                return lines
            lines.append(line)

    rl()
    send("cddb hello %s TrackNamer 0.1" % hello)
    send("proto 6")
    r = send(query)
    matches = []
    if r.startswith("200"):
        matches = [r[4:]]
    elif r[:3] in ("210", "211"):
        matches = body()
    for m in matches:
        categ, mid = m.split()[:2]
        if send("cddb read %s %s" % (categ, mid)).startswith("210"):
            body()
    send("quit")
    s.close()
    text = "\n".join(log) + "\n"
    print("# disc id %08x" % did)
    print(text.encode("utf-8", "surrogateescape").decode("utf-8", "backslashreplace"), end="")
    if save:
        with open(save, "wb") as fh:
            fh.write(("# disc id %08x from %s\n" % (did, os.path.basename(args[0])) + text)
                     .encode("utf-8", "surrogateescape"))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
