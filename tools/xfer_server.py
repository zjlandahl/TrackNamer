#!/usr/bin/env python3
"""Tiny file-transfer web server for the LC 575 (Phase 0/1 build transfer).

usage: python tools/xfer_server.py [port]      (default 8000)

Serves ONLY the files in <repo>/transfer/ and accepts uploads into
<repo>/transfer/uploads/. Pages are plain HTML 2.0 with no CSS or JS, so
Netscape 2-4, MacWeb, iCab and friends can use them over HTTP/1.0.

Uploads from a classic Mac lose the resource fork, so on the Mac always
StuffIt + BinHex (.hqx) or MacBinary (.bin) a file before uploading it.
"""
import html
import os
import re
import socket
import sys
import time
import urllib.parse
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

ROOT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "transfer")
UPLOADS = os.path.join(ROOT, "uploads")
MAX_UPLOAD = 32 * 1024 * 1024

TYPES = {".hqx": "application/mac-binhex40", ".bin": "application/macbinary",
         ".sit": "application/x-stuffit", ".txt": "text/plain"}


def safe_name(name):
    name = urllib.parse.unquote(name)  # Netscape 2 sends "TOC%20dump.txt"
    name = re.split(r"[\\/:]", name)[-1]  # Mac paths use ':'
    name = re.sub(r"[^A-Za-z0-9._ -]", "_", name).strip(" .") or "upload"
    return name[:64]


def split_part(part):
    """Split a multipart part into (headers, data) at the first blank line,
    whichever line ending the browser used."""
    hits = [(part.find(sep), len(sep)) for sep in (b"\r\n\r\n", b"\n\n", b"\r\r")]
    hits = [h for h in hits if h[0] >= 0]
    if not hits:
        return part, b""
    i, n = min(hits)
    return part[:i], part[i + n:]


def listing():
    rows = []
    for sub in ("", "uploads"):
        d = os.path.join(ROOT, sub)
        if not os.path.isdir(d):
            continue
        for n in sorted(os.listdir(d)):
            p = os.path.join(d, n)
            if os.path.isfile(p) and not n.startswith("."):
                href = urllib.parse.quote((sub + "/" if sub else "") + n)
                rows.append('<LI><A HREF="/f/%s">%s%s</A> (%d bytes)'
                            % (href, sub + "/" if sub else "", html.escape(n), os.path.getsize(p)))
    return "\n".join(rows) or "<LI>(no files)"


class Handler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.0"
    server_version = "TrackNamerXfer/1.0"

    def send_page(self, body, code=200):
        page = ("<HTML><HEAD><TITLE>TrackNamer transfer</TITLE></HEAD><BODY>"
                "<H2>TrackNamer transfer</H2>%s<HR>"
                "<H3>Download</H3><UL>%s</UL><HR>"
                "<H3>Upload to this PC</H3>"
                "<P>BinHex (.hqx) or MacBinary (.bin) the file first, or its resource fork is lost.</P>"
                '<FORM METHOD="POST" ACTION="/upload" ENCTYPE="multipart/form-data">'
                '<INPUT TYPE="FILE" NAME="file"> <INPUT TYPE="SUBMIT" VALUE="Upload">'
                "</FORM></BODY></HTML>" % (body, listing())).encode("latin-1", "replace")
        self.send_response(code)
        self.send_header("Content-Type", "text/html")
        self.send_header("Content-Length", str(len(page)))
        self.end_headers()
        self.wfile.write(page)

    def do_GET(self):
        path = urllib.parse.unquote(self.path.split("?")[0])
        if path in ("/", "/index.html"):
            return self.send_page("")
        if path.startswith("/f/"):
            rel = path[3:]
            parts = rel.split("/")
            if (len(parts) == 1 or (len(parts) == 2 and parts[0] == "uploads")) \
                    and all(p and p == safe_name(p) for p in parts):
                p = os.path.join(ROOT, *parts)
                if os.path.isfile(p):
                    with open(p, "rb") as fh:
                        data = fh.read()
                    self.send_response(200)
                    self.send_header("Content-Type", TYPES.get(os.path.splitext(p)[1].lower(),
                                                               "application/octet-stream"))
                    self.send_header("Content-Length", str(len(data)))
                    self.end_headers()
                    self.wfile.write(data)
                    return
        self.send_page("<P><B>Not found.</B></P>", 404)

    def do_POST(self):
        if self.path != "/upload":
            return self.send_page("<P><B>Not found.</B></P>", 404)
        print("UPLOAD headers:", dict(self.headers.items()), flush=True)
        ctype = self.headers.get("Content-Type", "")
        m = re.search(r'boundary=(?:"([^"]+)"|([^\s;,]+))', ctype, re.I)
        if "chunked" in self.headers.get("Transfer-Encoding", "").lower():
            body = self.read_chunked()
        elif self.headers.get("Content-Length"):
            length = int(self.headers["Content-Length"])
            body = self.rfile.read(min(length, MAX_UPLOAD + 1))
        else:  # HTTP/1.0 without a length: read until the client closes
            body = self.rfile.read(MAX_UPLOAD + 1)
        why = None
        if not m:
            why = "no multipart boundary in Content-Type: %r" % ctype
        elif not body:
            why = "empty request body"
        elif len(body) > MAX_UPLOAD:
            why = "file larger than %d bytes" % MAX_UPLOAD
        if why:
            print("UPLOAD rejected:", why, "| body starts", body[:200], flush=True)
            return self.send_page("<P><B>Bad upload:</B> %s</P>" % html.escape(why), 400)
        boundary = b"--" + (m.group(1) or m.group(2)).encode("latin-1")
        saved = []
        for part in body.split(boundary)[1:]:
            if part.startswith(b"--"):
                break
            # headers end at a blank line; accept CRLF, LF or bare-CR browsers
            head, data = split_part(part)
            fn = re.search(rb'filename="([^"]*)"', head, re.I)
            if not fn or not fn.group(1):
                print("UPLOAD part without filename:", head[:200], flush=True)
                continue
            for eol in (b"\r\n", b"\n", b"\r"):
                if data.endswith(eol):
                    data = data[:-len(eol)]
                    break
            name = safe_name(fn.group(1).decode("mac_roman", "replace"))
            os.makedirs(UPLOADS, exist_ok=True)
            dest = os.path.join(UPLOADS, name)
            if os.path.exists(dest):
                stem, ext = os.path.splitext(name)
                dest = os.path.join(UPLOADS, "%s-%s%s" % (stem, time.strftime("%H%M%S"), ext))
            with open(dest, "wb") as fh:
                fh.write(data)
            saved.append("%s (%d bytes)" % (os.path.basename(dest), len(data)))
            print("UPLOAD saved", dest, len(data), "bytes", flush=True)
        msg = ("<P><B>Saved:</B> %s</P>" % html.escape(", ".join(saved))) if saved \
            else "<P><B>No file received.</B></P>"
        self.send_page(msg)

    def read_chunked(self):
        out = bytearray()
        while len(out) <= MAX_UPLOAD:
            size = int(self.rfile.readline().split(b";")[0].strip() or b"0", 16)
            if size == 0:
                while self.rfile.readline().strip():  # trailers
                    pass
                break
            out += self.rfile.read(size)
            self.rfile.readline()
        return bytes(out)

    def log_message(self, fmt, *args):
        print("%s %s" % (self.client_address[0], fmt % args), flush=True)


def main():
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 8000
    os.makedirs(UPLOADS, exist_ok=True)
    try:
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        s.connect(("10.255.255.255", 1))
        ip = s.getsockname()[0]
        s.close()
    except OSError:
        ip = "<this PC's IP>"
    print("Serving %s on http://%s:%d/" % (ROOT, ip, port), flush=True)
    ThreadingHTTPServer(("0.0.0.0", port), Handler).serve_forever()


if __name__ == "__main__":
    main()
