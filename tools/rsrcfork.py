"""Classic Mac resource fork reading/writing, plus unwrapping of the container
formats a resource fork usually travels in on a modern machine.

Supported inputs (auto-detected by load_fork):
  - MacBinary I/II/III (.bin)
  - AppleSingle / AppleDouble (incl. macOS "._name" files)
  - BinHex 4.0 (.hqx)
  - a raw resource fork (e.g. copied from "name/..namedfork/rsrc" on macOS)

Pure Python, no dependencies. Big-endian throughout, like the Mac.
"""
import struct

# ---------------------------------------------------------------- resource fork

def parse_fork(data):
    """Return {(type_str, id): {"data": bytes, "name": str|None, "attrs": int}}
    plus the map's file attributes under key "__attrs__"."""
    if len(data) < 16:
        raise ValueError("resource fork too short")
    data_off, map_off, data_len, map_len = struct.unpack(">IIII", data[:16])
    if map_off + map_len > len(data) or data_off + data_len > len(data):
        raise ValueError("resource fork header points past end of data")
    m = data[map_off:map_off + map_len]
    file_attrs, type_list_off, name_list_off = struct.unpack(">HHH", m[22:28])
    n_types = struct.unpack(">H", m[type_list_off:type_list_off + 2])[0] + 1
    if n_types == 0x10000:  # count-1 of 0xFFFF means no types
        n_types = 0
    out = {"__attrs__": file_attrs}
    tl = type_list_off
    for t in range(n_types):
        e = tl + 2 + 8 * t
        rtype = m[e:e + 4].decode("mac_roman")
        count = struct.unpack(">H", m[e + 4:e + 6])[0] + 1
        ref_off = struct.unpack(">H", m[e + 6:e + 8])[0]
        for r in range(count):
            p = tl + ref_off + 12 * r
            rid, name_off, attr_and_off = struct.unpack(">hHI", m[p:p + 8])
            attrs = attr_and_off >> 24
            doff = attr_and_off & 0xFFFFFF
            name = None
            if name_off != 0xFFFF:
                q = name_list_off + name_off
                name = m[q + 1:q + 1 + m[q]].decode("mac_roman")
            q = data_off + doff
            ln = struct.unpack(">I", data[q:q + 4])[0]
            out[(rtype, rid)] = {"data": data[q + 4:q + 4 + ln], "name": name, "attrs": attrs}
    return out


def build_fork(resources, file_attrs=0):
    """Inverse of parse_fork. `resources` maps (type, id) -> bytes or a dict
    like parse_fork returns. Types are emitted in first-seen order, resources
    within a type in the given order."""
    order = []
    by_type = {}
    for key, val in resources.items():
        if key == "__attrs__":
            file_attrs = val
            continue
        rtype, rid = key
        if isinstance(val, (bytes, bytearray)):
            val = {"data": bytes(val), "name": None, "attrs": 0}
        if rtype not in by_type:
            by_type[rtype] = []
            order.append(rtype)
        by_type[rtype].append((rid, val))

    data_area = bytearray()
    names = bytearray()
    types = bytearray()
    refs = bytearray()
    ref_base = 2 + 8 * len(order)  # ref lists start after the type list
    for rtype in order:
        items = by_type[rtype]
        types += rtype.encode("mac_roman") + struct.pack(">HH", len(items) - 1, ref_base + len(refs))
        for rid, val in items:
            name_off = 0xFFFF
            if val.get("name") is not None:
                name_off = len(names)
                nb = val["name"].encode("mac_roman")
                names += bytes([len(nb)]) + nb
            refs += struct.pack(">hHII", rid, name_off,
                                (val.get("attrs", 0) << 24) | len(data_area), 0)
            data_area += struct.pack(">I", len(val["data"])) + val["data"]
    type_list = struct.pack(">H", (len(order) - 1) & 0xFFFF) + types + refs
    map_hdr_len = 28
    rmap = bytearray(16) + struct.pack(">IHH", 0, 0, file_attrs)
    rmap += struct.pack(">HH", map_hdr_len, map_hdr_len + len(type_list))
    rmap += type_list + names
    data_off = 256  # the Resource Manager convention
    map_off = data_off + len(data_area)
    hdr = struct.pack(">IIII", data_off, map_off, len(data_area), len(rmap))
    out = bytearray(hdr) + bytes(data_off - 16) + data_area + rmap
    out[map_off:map_off + 16] = hdr  # map starts with a copy of the header
    return bytes(out)

# ---------------------------------------------------------------- containers

def _crc_xmodem(data, crc=0):
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) & 0xFFFF if crc & 0x8000 else (crc << 1) & 0xFFFF
    return crc


def _is_macbinary(d):
    if len(d) < 128 or d[0] != 0 or d[74] != 0 or not (1 <= d[1] <= 63):
        return False
    dlen, rlen = struct.unpack(">II", d[83:91])
    if dlen > 0x7FFFFFFF or rlen > 0x7FFFFFFF:
        return False
    if d[82] == 0 and _crc_xmodem(d[:124]) == struct.unpack(">H", d[124:126])[0]:
        return True  # MacBinary II/III with valid CRC
    return d[82] == 0 and 128 + ((dlen + 127) & ~127) + rlen <= len(d) + 127


def _from_macbinary(d):
    dlen, rlen = struct.unpack(">II", d[83:91])
    sec2 = struct.unpack(">H", d[120:122])[0] if d[122] >= 129 else 0
    start = 128 + ((sec2 + 127) & ~127)
    rstart = start + ((dlen + 127) & ~127)
    return d[rstart:rstart + rlen]


def _from_applesingle(d):
    n = struct.unpack(">H", d[24:26])[0]
    for i in range(n):
        eid, off, ln = struct.unpack(">III", d[26 + 12 * i:38 + 12 * i])
        if eid == 2:
            return d[off:off + ln]
    raise ValueError("AppleSingle/Double file has no resource fork entry")


_HQX = "!\"#$%&'()*+,-012345689@ABCDEFGHIJKLMNPQRSTUVXYZ[`abcdefhijklmpqr"


def _from_binhex(text):
    s = text.decode("latin-1")
    start = s.index("(This file must be converted with BinHex")
    s = s[s.index(":", start) + 1:]
    s = s[:s.index(":")]
    bits = 0
    nbits = 0
    raw = bytearray()
    for ch in s:
        if ch in "\r\n\t ":
            continue
        bits = (bits << 6) | _HQX.index(ch)
        nbits += 6
        if nbits >= 8:
            nbits -= 8
            raw.append((bits >> nbits) & 0xFF)
            bits &= (1 << nbits) - 1
    out = bytearray()  # undo RLE (0x90 marker)
    i = 0
    while i < len(raw):
        b = raw[i]
        if b == 0x90 and i + 1 < len(raw):
            cnt = raw[i + 1]
            if cnt == 0:
                out.append(0x90)
            else:
                out += bytes([out[-1]]) * (cnt - 1)
            i += 2
        else:
            out.append(b)
            i += 1
    nlen = out[0]
    p = 1 + nlen + 1 + 4 + 4 + 2
    dlen, rlen = struct.unpack(">II", out[p:p + 8])
    p += 8 + 2  # header CRC
    p += dlen + 2
    return bytes(out[p:p + rlen])


def load_fork(data):
    """Detect the container and return (format_name, raw_resource_fork)."""
    if data[:4] in (b"\x00\x05\x16\x00", b"\x00\x05\x16\x07"):
        return ("AppleSingle" if data[3] == 0 else "AppleDouble"), _from_applesingle(data)
    if b"(This file must be converted with BinHex" in data[:4096]:
        return "BinHex", _from_binhex(data)
    if _is_macbinary(data):
        return "MacBinary", _from_macbinary(data)
    parse_fork(data)  # raises if it isn't one
    return "raw fork", data


def macbinary_info(d):
    """Split a MacBinary file into (name, type, creator, finder_flags, data, rsrc)."""
    if not _is_macbinary(d):
        raise ValueError("not a MacBinary file")
    name = d[2:2 + d[1]].decode("mac_roman")
    dlen, rlen = struct.unpack(">II", d[83:91])
    sec2 = struct.unpack(">H", d[120:122])[0] if d[122] >= 129 else 0
    start = 128 + ((sec2 + 127) & ~127)
    data = d[start:start + dlen]
    rstart = start + ((dlen + 127) & ~127)
    flags = (d[73] << 8) | (d[101] if d[122] >= 129 else 0)
    return name, d[65:69], d[69:73], flags, data, d[rstart:rstart + rlen]


def encode_binhex(name, ftype, creator, flags, data, rsrc):
    """BinHex 4.0 encode a file (bytes in, bytes out, CR line endings)."""
    nb = name.encode("mac_roman")[:63]
    hdr = bytes([len(nb)]) + nb + b"\0" + ftype + creator + struct.pack(
        ">HII", flags & 0xF8FF, len(data), len(rsrc))  # clear inited/changed bits

    def withcrc(b):
        return b + struct.pack(">H", _crc_xmodem(b))
    raw = withcrc(hdr) + withcrc(data) + withcrc(rsrc)
    rle = bytearray()  # 0x90 run-length encoding
    i = 0
    while i < len(raw):
        b = raw[i]
        run = 1
        while i + run < len(raw) and raw[i + run] == b and run < 255:
            run += 1
        rle += b"\x90\x00" if b == 0x90 else bytes([b])
        if run >= 3:
            rle += bytes([0x90, run])
        elif run == 2:
            rle += b"\x90\x00" if b == 0x90 else bytes([b])
        i += run
    chars = []
    bits = nbits = 0
    for b in rle:
        bits = (bits << 8) | b
        nbits += 8
        while nbits >= 6:
            nbits -= 6
            chars.append(_HQX[(bits >> nbits) & 0x3F])
        bits &= (1 << nbits) - 1
    if nbits:
        chars.append(_HQX[(bits << (6 - nbits)) & 0x3F])
    body = ":" + "".join(chars) + ":"
    lines = [body[i:i + 64] for i in range(0, len(body), 64)]
    return ("(This file must be converted with BinHex 4.0)\r" + "\r".join(lines) + "\r").encode("ascii")
