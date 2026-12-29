"""The film editor serves tracked frames only, with a separate local edit history."""

import hmac
import json
import math
import os
import re
import secrets
import sqlite3
from contextlib import closing
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

ROOT = Path(__file__).resolve().parent
STORE = Path(
    os.getenv("BREAKAWAY_REVIEW_DIR", Path.home() / ".local/share/breakaway-review")
)
LIBRARY = json.loads((ROOT / "references/skills/football.json").read_text())
FRAMES = {(i, f["t"]): f for i, c in enumerate(LIBRARY["clips"]) for f in c["frames"]}


def initialize():
    STORE.mkdir(mode=0o700, parents=True, exist_ok=True)
    try:
        with open(
            STORE / "code", "x", opener=lambda path, flags: os.open(path, flags, 0o600)
        ) as f:
            f.write(secrets.token_urlsafe(15))
    except FileExistsError:
        pass
    with closing(database()) as db:
        db.execute("""CREATE TABLE IF NOT EXISTS revisions (
            id INTEGER PRIMARY KEY, joint TEXT, value TEXT,
            created TEXT DEFAULT CURRENT_TIMESTAMP)""")
        db.execute("CREATE INDEX IF NOT EXISTS by_joint ON revisions(joint,id)")


def database():
    return sqlite3.connect(STORE / "corrections.sqlite", timeout=5)


def validate(request):
    if type(request) is not dict:
        raise ValueError
    indices = [request[k] for k in ("clip", "frame", "actor", "joint", "version")]
    if not all(type(v) is int and 0 <= v < 2**53 for v in indices):
        raise ValueError
    c, t, a, j, version = indices
    pose = FRAMES[c, t]["poses"][a]
    if j >= len(pose):
        raise ValueError
    value = request["value"]
    if value is not None:
        if type(value) is not dict or set(value) != {"x", "y", "z", "state"}:
            raise ValueError
        if value["state"] not in ("placed", "hidden"):
            raise ValueError
        width = LIBRARY["clips"][c].get("width", 1280)
        for k, bounds in (
            ("x", (0, width)),
            ("y", (0, width * 9 / 16)),
            ("z", (-width, width)),
        ):
            n = value[k]
            if (
                type(n) not in (int, float)
                or not math.isfinite(n)
                or not bounds[0] <= n <= bounds[1]
            ):
                raise ValueError
    return f"{c}/{t}/{a}/{j}", version, value


def list_edits():
    with closing(database()) as db:
        rows = db.execute("""SELECT joint,id,value FROM revisions
            WHERE id IN (SELECT max(id) FROM revisions GROUP BY joint)""")
        return {key: {"version": v, "value": json.loads(val)} for key, v, val in rows}


def append(request):
    key, expected, val = validate(request)
    with closing(database()) as db, db:
        db.execute("BEGIN IMMEDIATE")
        current = (
            db.execute(
                "SELECT max(id) FROM revisions WHERE joint=?", (key,)
            ).fetchone()[0]
            or 0
        )
        if expected != current:
            return None
        revision = db.execute(
            "INSERT INTO revisions(joint,value) VALUES(?,?)",
            (key, json.dumps(val, allow_nan=False)),
        ).lastrowid
        return {"version": revision, "value": val}


def reply(h, status, data, mime="application/json"):
    if not isinstance(data, bytes):
        data = json.dumps(data, separators=(",", ":"), allow_nan=False).encode()
    h.send_response(status)
    h.send_header("Content-Type", mime)
    h.send_header("Content-Length", str(len(data)))
    h.send_header("Cache-Control", "private, no-store")
    h.send_header("X-Content-Type-Options", "nosniff")
    h.send_header("Referrer-Policy", "no-referrer")
    h.send_header(
        "Content-Security-Policy",
        "default-src 'none'; script-src 'self'; style-src 'self' 'unsafe-inline'; connect-src 'self'; img-src 'self' blob:; frame-ancestors 'none'; base-uri 'none'; form-action 'none'",
    )
    h.end_headers()
    h.wfile.write(data)


def handle(h, public=False):
    path = h.path
    local = not public and h.client_address[0] == "127.0.0.1"
    if path in ("/skeletons", "/") and h.command == "GET":
        page = (ROOT / "review.html").read_bytes()
        if public:
            page = page.replace(b'id="links"', b'id="links" hidden')
        return reply(h, 200, page, "text/html; charset=utf-8")
    if path == "/review/app.js" and h.command == "GET":
        return reply(
            h, 200, (ROOT / "review.js").read_bytes(), "text/javascript; charset=utf-8"
        )
    if h.headers.get("X-Review") != "1":
        return reply(h, 403, {"error": "Access required"})
    if not local:
        expected = (STORE / "code").read_bytes().strip()
        provided = h.headers.get("Authorization", "").encode("latin1")
        if len(expected) < 16 or not hmac.compare_digest(
            provided, b"Bearer " + expected
        ):
            return reply(h, 401, {"error": "Access code required"})
    if path == "/review/data" and h.command == "GET":
        return reply(h, 200, {**LIBRARY, "edits": list_edits()})
    match = re.fullmatch(r"/review/frame/(\d{1,2})/(\d{1,6})", path, re.ASCII)
    if match and h.command == "GET":
        i, t = map(int, match.groups())
        if (i, t) in FRAMES:
            try:
                image = (STORE / "frames" / str(i) / f"{t}.jpg").read_bytes()
            except FileNotFoundError:
                return reply(h, 404, {"error": "Frame missing"})
            return reply(h, 200, image, "image/jpeg")
    if path == "/review/edit" and h.command == "POST":
        try:
            size = int(h.headers.get("Content-Length", "0"))
            if (
                h.headers.get_content_type() != "application/json"
                or not 0 < size <= 1024
            ):
                raise ValueError
            result = append(json.loads(h.rfile.read(size)))
        except (
            ValueError,
            KeyError,
            IndexError,
            TypeError,
            OverflowError,
            RecursionError,
        ):
            return reply(h, 400, {"error": "Invalid joint or position"})
        if result is None:
            return reply(
                h,
                409,
                {
                    "error": "This joint changed on another device. Reload before editing."
                },
            )
        return reply(h, 200, result)
    return reply(h, 404, {"error": "Unavailable"})


class Editor(BaseHTTPRequestHandler):
    timeout = 12

    def do_GET(self):
        handle(self, public=True)

    do_POST = do_GET


if __name__ == "__main__":
    os.umask(0o077)
    initialize()
    with ThreadingHTTPServer(("127.0.0.1", 8791), Editor) as server:
        server.serve_forever()
