"""Self-tests for the Phase 0 host tools. Run: python tools/test_tools.py"""
import io
import os
import struct
import sys
import unittest
from contextlib import redirect_stdout

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cdrp_dump  # noqa: E402
from gnudb_lookup import disc_id  # noqa: E402
from rsrcfork import build_fork, load_fork, parse_fork, _crc_xmodem  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))


def to_bcd(n):
    return ((n // 10) << 4) | (n % 10)


def sample_db():
    """A synthetic database laid out per Technote DV 25: one 3-track CD whose
    IndX length is the lead-out address 05:10:20 in BCD."""
    indx = struct.pack(">HH", 0x1214, 1) + bytes([3, to_bcd(5), to_bcd(10), to_bcd(20)]) + struct.pack(">h", 4321)
    prog = struct.pack(">H", 3) + bytes([1, 0x01, 1, 0x02, 0, 0x03])
    strs = ["Album", "One", "Two", "Three"]
    strn = struct.pack(">H", len(strs)) + b"".join(bytes([len(s)]) + s.encode("mac_roman") for s in strs)
    return {("IndX", 128): indx, ("ProG", 4321): prog, ("STR#", 4321): strn}


def macbinary(fork, name=b"CD Remote Programs"):
    h = bytearray(128)
    h[1] = len(name)
    h[2:2 + len(name)] = name
    h[65:69] = b"rsrc"
    h[69:73] = b"RSED"
    struct.pack_into(">II", h, 83, 0, len(fork))
    h[122] = 129
    h[123] = 129
    struct.pack_into(">H", h, 124, _crc_xmodem(h[:124]))
    return bytes(h) + fork + bytes(-len(fork) % 128)


def appledouble(fork):
    hdr = struct.pack(">II16sH", 0x00051607, 0x00020000, bytes(16), 1)
    off = len(hdr) + 12
    return hdr + struct.pack(">III", 2, off, len(fork)) + fork


class Tests(unittest.TestCase):
    def test_fork_roundtrip(self):
        db = sample_db()
        fork = build_fork(db)
        res = parse_fork(fork)
        for k, v in db.items():
            self.assertEqual(res[k]["data"], v)
        self.assertEqual(build_fork(res), fork)

    def test_named_resource(self):
        fork = build_fork({("STR ", -16000): {"data": b"\x02hi", "name": "Greeting", "attrs": 0x20}})
        r = parse_fork(fork)[("STR ", -16000)]
        self.assertEqual((r["name"], r["attrs"], r["data"]), ("Greeting", 0x20, b"\x02hi"))

    def test_containers(self):
        fork = build_fork(sample_db())
        self.assertEqual(load_fork(fork), ("raw fork", fork))
        self.assertEqual(load_fork(macbinary(fork)), ("MacBinary", fork))
        self.assertEqual(load_fork(appledouble(fork)), ("AppleDouble", fork))

    def test_dump_and_length_verdict(self):
        fork = build_fork(sample_db())
        toc = os.path.join(HERE, "..", "tests", "fixtures", "example.toc.txt")
        path = os.path.join(os.environ.get("TEMP", "/tmp"), "cdrp_test.bin")
        with open(path, "wb") as f:
            f.write(macbinary(fork))
        out = io.StringIO()
        with redirect_stdout(out):
            self.assertEqual(cdrp_dump.main(["x", path, "--toc", toc]), 0)
        text = out.getvalue()
        self.assertIn("version $1214, 1 CDs", text)
        self.assertIn("ProG: 3 steps 1 2 -3", text)
        self.assertIn("count 4 (= 1 + tracks? True)", text)
        self.assertIn("lead-out address, BCD M:S:F: example.toc.txt", text)

    def test_binhex_roundtrip(self):
        from rsrcfork import encode_binhex
        for rsrc in (build_fork(sample_db()), b"\x90" * 300 + b"ab" + b"\0" * 999,
                     bytes(range(256)) * 20, b"x\x90\x00\x90\x90"):
            h = encode_binhex("CD Remote Programs", b"rsrc", b"RSED", 0, b"", rsrc)
            self.assertEqual(load_fork(h), ("BinHex", rsrc))

    def test_stage_app_rename(self):
        import stage_app
        from rsrcfork import macbinary_info
        tmp = os.path.join(os.environ.get("TEMP", "/tmp"), "stage_test")
        os.makedirs(tmp, exist_ok=True)
        src = os.path.join(tmp, "TrackNamerHelper.bin")
        with open(src, "wb") as f:
            f.write(macbinary(build_fork(sample_db()), name=b"TrackNamerHelper"))
        with redirect_stdout(io.StringIO()):
            self.assertEqual(stage_app.main(["x", src, tmp, "TrackNamer Helper"]), 0)
        with open(os.path.join(tmp, "TrackNamer Helper.bin"), "rb") as f:
            mb = f.read()
        name, _, _, flags, _, rsrc = macbinary_info(mb)
        self.assertEqual(name, "TrackNamer Helper")
        self.assertEqual(mb[2 + len(name)], 0)  # old, longer name fully cleared
        self.assertTrue(flags & 0x2000)
        self.assertEqual(struct.unpack(">H", mb[124:126])[0], _crc_xmodem(mb[:124]))
        with open(os.path.join(tmp, "TrackNamer Helper.hqx"), "rb") as f:
            self.assertEqual(load_fork(f.read()), ("BinHex", rsrc))

    def test_real_lc575_database(self):
        # Written by AppleCD Audio Player on Burt's LC 575 (2026-11-27).
        fx = os.path.join(HERE, "..", "tests", "fixtures")
        out = io.StringIO()
        with redirect_stdout(out):
            cdrp_dump.main(["x", os.path.join(fx, "CD_Remote_Programs_1.bin"), "--toc",
                            os.path.join(fx, "christmas_in_the_aire.toc.txt"),
                            os.path.join(fx, "christmas.toc.txt")])
        text = out.getvalue()
        self.assertIn("version $1214, 3 CDs", text)
        self.assertEqual(text.count("(= 1 + tracks? True)"), 3)
        self.assertIn("lead-out address, BCD M:S:F: christmas_in_the_aire.toc.txt, christmas.toc.txt",
                      text)
        self.assertIn("'Track  1'", text)  # player's default title: two spaces

    def test_tracknamer_written_database(self):
        # Written by TrackNamer 0.3d on the LC 575 (2026-11-27; the .bak from
        # the hardware test): Christmas in the Aire replaced with GnuDB titles,
        # A Fresh Aire Christmas added.
        fx = os.path.join(HERE, "..", "tests", "fixtures")

        def res(name):
            with open(os.path.join(fx, name), "rb") as fh:
                return parse_fork(load_fork(fh.read())[1])
        orig = res("CD_Remote_Programs_1.bin")
        new = res("CD_Remote_Programs_2_tracknamer.bin")
        for k in [("ProG", 32027), ("STR#", 32027), ("ProG", 30752), ("STR#", 30752)]:
            self.assertEqual(orig[k]["data"], new[k]["data"])  # untouched discs
        oi, ni = orig[("IndX", 128)]["data"], new[("IndX", 128)]["data"]
        self.assertEqual(ni[:2] + ni[4:22], oi[:2] + oi[4:22])  # version + old entries
        self.assertEqual(ni[2:4], b"\x00\x04")
        self.assertEqual(ni[22:], bytes([12, 0x41, 0x50, 0x64]) + struct.pack(">h", 11774))
        strn = new[("STR#", 20459)]["data"]
        self.assertIn(b"\x2cMannheim Steamroller - Christmas In The Aire", strn)
        self.assertIn(b"Gl\x8aubigen", strn)  # MacRoman a-umlaut
        self.assertEqual(new[("ProG", 20459)]["data"], orig[("ProG", 20459)]["data"])

    def test_disc_id_matches_gnudb(self):
        # GnuDB itself computed d50ad513 for these offsets
        # (tests/fixtures/gnudb_session_nomatch.txt). Lead-out = 2775 s.
        offs = [150, 4087, 15325, 24312, 30905, 33395, 46027, 61637, 75657, 85125,
                92720, 103587, 113487, 123352, 139150, 150700, 157435, 167735, 177262]
        self.assertEqual(disc_id(offs, 2775 * 75), 0xd50ad513)


if __name__ == "__main__":
    unittest.main()
