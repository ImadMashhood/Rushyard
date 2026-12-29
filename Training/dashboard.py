"""Loopback-only controls for one local worker. No remote assets or services."""

from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlsplit, parse_qs
from run import ROOT, RUNS, CFG, passed
import argparse, json, subprocess, sys, threading, webbrowser, fcntl

FONT = ROOT.parent / "Unreal/Breakaway/Content/Data"
lock = threading.Lock()
worker = None


def read(path, default=None):
    try:
        return json.loads(path.read_text())
    except (FileNotFoundError, json.JSONDecodeError):
        return default


def list_runs():
    return sorted(
        (
            p.name
            for p in RUNS.iterdir()
            if p.is_dir() and not p.is_symlink() and (p / "status.json").exists()
        ),
        reverse=True,
    )


def busy():
    if worker and worker.poll() is None:
        return True
    with (RUNS / ".worker").open("a") as f:
        try:
            fcntl.flock(f, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            return True
    return False


def details(name):
    runs = list_runs()
    current = (
        (RUNS / "latest.txt").read_text().strip()
        if (RUNS / "latest.txt").exists()
        else ""
    )
    active = busy()
    out = dict(runs=runs, busy=active, current=current, config=CFG)
    if not runs:
        return out
    name = name if name in runs else current if current in runs else runs[0]
    folder = RUNS / name
    state = read(folder / "status.json")
    if state["status"] == "running" and not (active and current == name):
        state.update(
            status="interrupted",
            message="Worker exited. Resume the last complete round.",
        )
    rows = []
    if (folder / "history.jsonl").exists():
        for line in (folder / "history.jsonl").read_text().splitlines()[-120:]:
            try:
                rows.append(json.loads(line))
            except json.JSONDecodeError:
                pass
    out.update(
        state=state,
        history=rows,
        refinable=bool(state.get("best") and passed(state["best"], 2)),
        challenge=read(folder / "challenge.json"),
        onnx=read(folder / "onnx.json"),
    )
    return out


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def send(self, data, mime="application/json", code=200):
        if not isinstance(data, bytes):
            data = json.dumps(data).encode()
        self.send_response(code)
        self.send_header("Content-Type", mime)
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Frame-Options", "DENY")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        try:
            self.wfile.write(data)
        except BrokenPipeError:
            pass

    def do_GET(self):
        if self.headers.get("Host") != host:
            return self.send({}, code=403)
        url = urlsplit(self.path)
        query = parse_qs(url.query)
        name = query.get("id", [""])[0]
        if url.path == "/":
            return self.send(
                (ROOT / "index.html").read_bytes(), "text/html; charset=utf-8"
            )
        if url.path in ["/Barlow.ttf", "/Anton.ttf"]:
            return self.send((FONT / url.path[1:]).read_bytes(), "font/ttf")
        if url.path == "/state":
            return self.send(details(name))
        if name in list_runs() and url.path in [
            "/baseline.json",
            "/best.json",
            "/REPORT.md",
        ]:
            path = RUNS / name / url.path[1:]
            if path.exists():
                return self.send(
                    path.read_bytes(),
                    "text/plain; charset=utf-8"
                    if path.suffix == ".md"
                    else "application/json",
                )
        self.send({}, code=404)

    def do_POST(self):
        global worker
        if (
            self.headers.get("Host") != host
            or self.headers.get("Origin") != "http://" + host
            or self.headers.get("Content-Type") != "application/json"
        ):
            return self.send({}, code=403)
        try:
            size = int(self.headers["Content-Length"])
            if not 0 < size < 2048:
                raise ValueError()
            req = json.loads(self.rfile.read(size))
            if not isinstance(req, dict):
                raise ValueError()
            with lock:
                run = req.get("id")
                if self.path == "/stop":
                    if (
                        not busy()
                        or run not in list_runs()
                        or (RUNS / "latest.txt").read_text() != run
                    ):
                        raise ValueError()
                    (RUNS / run / "STOP").touch()
                    return self.send(dict(ok=True))
                if self.path != "/start":
                    raise ValueError()
                if busy():
                    return self.send(
                        dict(error="Another session is running."), code=409
                    )
                mode = req.get("mode")
                mins = int(req.get("minutes"))
                rounds = int(req.get("rounds"))
                if (
                    mode not in ("gpc", "fast")
                    or not 1 <= mins <= 720
                    or not 1 <= rounds <= 10000
                ):
                    raise ValueError()
                cmd = [
                    sys.executable,
                    "-u",
                    str(ROOT / "run.py"),
                    "--mode",
                    mode,
                    "--minutes",
                    str(mins),
                    "--rounds",
                    str(rounds),
                ]
                if run:
                    if run not in list_runs():
                        raise ValueError()
                    state = read(RUNS / run / "status.json")
                    if req.get("action") == "export":
                        if not state.get("best"):
                            raise ValueError()
                        cmd = [sys.executable, "-u", str(ROOT / "export.py"), run]
                    elif req.get("action") == "refine":
                        if not state.get("best") or not passed(state["best"], 2):
                            raise ValueError()
                        cmd += ["--parent", run]
                    else:
                        if state["status"] == "graduated":
                            raise ValueError()
                        cmd += ["--resume", run]
                with (RUNS / "worker.log").open("a") as logfile:
                    worker = subprocess.Popen(
                        cmd,
                        stdout=logfile,
                        stderr=subprocess.STDOUT,
                        start_new_session=True,
                    )
                self.send(dict(ok=True))
        except (TypeError, KeyError, ValueError):
            self.send(dict(error="Check the selected run and budget."), code=400)


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", type=int, default=8786)
    ap.add_argument("--no-browser", action="store_true")
    args = ap.parse_args()
    RUNS.mkdir(exist_ok=True)
    try:
        srv = ThreadingHTTPServer(("127.0.0.1", args.port), Handler)
    except OSError:
        import urllib.request

        url = f"http://127.0.0.1:{args.port}"
        if b"Breakaway" not in urllib.request.urlopen(url, timeout=2).read(512):
            raise
        print("Athlete Lab already running at " + url)
        if not args.no_browser:
            webbrowser.open(url)
        sys.exit(0)
    host = f"127.0.0.1:{srv.server_port}"
    print("Athlete Lab   http://" + host)
    if not args.no_browser:
        webbrowser.open("http://" + host)
    try:
        srv.serve_forever()
    except KeyboardInterrupt:
        srv.server_close()
