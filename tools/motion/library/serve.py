"""Local-only preview server with media seeking. The library also opens offline."""

import re
import mimetypes
from pathlib import Path
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

LIB = Path(__file__).resolve().parents[3] / "AnimationLibrary"


class Library(BaseHTTPRequestHandler):
    def do_HEAD(self):
        self.do_GET()

    def do_GET(self):
        if self.headers.get("Host") not in ("127.0.0.1:8788", "localhost:8788"):
            return self.send_error(403)
        route = self.path.split("?", 1)[0]
        if route == "/":
            route = "/index.html"
        if route=='/hand/':route='/hand/index.html'
        is_hand = re.fullmatch(r"/hand/(?:index\.html|(?:viewer|catalog|[A-Z]{2}[0-9]{2}|ref-[a-z0-9]+-[0-9]+-[0-9]+)\.js|list\.json|(?:slow|reel|before-after)\.mp4|(?:motions|by-frame|pass-review)\.csv)",route)
        if not is_hand and not re.fullmatch(
            r"/(?:index\.html|(?:catalog|library)\.js|(?:film|tracks|thumb|curves)/[0-9a-z-]+\.(?:mp4|js|jpg|zip))",
            route,
        ):
            return self.send_error(404)
        file = (LIB / route[1:]).resolve()
        if not file.is_relative_to(LIB) or not file.is_file():
            return self.send_error(404)
        size = file.stat().st_size
        start, end = 0, size - 1
        partial = self.headers.get("Range")
        if partial:
            m = re.fullmatch(r"bytes=(\d{1,18})-(\d{0,18})", partial)
            if not m:
                return self.send_error(416)
            start, end = int(m[1]), min(end, int(m[2] or end))
            if start > end:
                return self.send_error(416)
        self.send_response(206 if partial else 200)
        if partial:
            self.send_header("Content-Range", f"bytes {start}-{end}/{size}")
        self.send_header("Accept-Ranges", "bytes")
        self.send_header(
            "Content-Type",
            mimetypes.guess_type(str(file))[0] or "application/octet-stream",
        )
        self.send_header("Content-Length", str(end - start + 1))
        self.send_header("Cache-Control", "no-cache")
        self.end_headers()
        if self.command == "HEAD":
            return
        try:
            with file.open("rb") as f:
                f.seek(start)
                while start <= end:
                    block = f.read(min(65536, end - start + 1))
                    if not block:
                        break
                    self.wfile.write(block)
                    start += len(block)
        except (BrokenPipeError, ConnectionResetError):
            pass


if __name__ == "__main__":
    with ThreadingHTTPServer(("127.0.0.1", 8788), Library) as server:
        server.serve_forever()
