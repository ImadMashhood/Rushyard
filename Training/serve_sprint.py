"""Read-only dashboard. Default to loopback, optionally bind a specific LAN address."""

import argparse
import ipaddress
import json
import re
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

import review
from contact_stages import overview,folder
from pace_plan import forecast
from pathway import ROADMAP

ROOT = Path(__file__).resolve().parent
RUN = ROOT / "runs/gen5-02"
CONTROL = ROOT / "runs/gen5-5"
PRIVATE = tuple(
    ipaddress.ip_network(s) for s in ("10.0.0.0/8", "172.16.0.0/12", "192.168.0.0/16")
)


class DashboardServer(ThreadingHTTPServer):
    def __init__(self, interface=None, port=8787):
        if interface:
            target = ipaddress.IPv4Interface(interface)
            if not any(target.network.subnet_of(net) for net in PRIVATE):
                raise ValueError(
                    "Specify a private IPv4 address with its subnet prefix"
                )
            self.network = target.network
            host = str(target.ip)
        else:
            host = "127.0.0.1"
            self.network = ipaddress.ip_network("127.0.0.0/8")
        super().__init__((host, port), Replay)
        self.hosts = {f"{host}:{self.server_port}"}
        if not interface:
            self.hosts.add(f"localhost:{self.server_port}")

    def verify_request(self, request, client_address):
        return ipaddress.ip_address(client_address[0]) in self.network


def read_snapshot(path):
    # One atomically published file contains both history and matching frames.
    source = path.read_text().split("const d=", 1)[1]
    return json.JSONDecoder().raw_decode(source)[0]


class Replay(BaseHTTPRequestHandler):
    def do_POST(self):
        if (
            self.headers.get("Host") not in self.server.hosts
            or self.path != "/review/edit"
        ):
            return self.send_error(403)
        return review.handle(self)

    def do_HEAD(self):
        if self.path.endswith(".mp4") or self.path in ("/angles","/angles/","/match","/match/","/tackles","/tackles/"):
            return self.do_GET()
        self.send_error(405)

    def do_GET(self):
        if self.headers.get("Host") not in self.server.hosts:
            return self.send_error(403)
        if self.path in ("/angles", "/angles/", "/match", "/match/", "/tackles", "/tackles/"):
            file = {"/match":"south-match.html", "/angles":"pass-angles.html", "/tackles":"tackles.html"}[self.path.rstrip("/")]
            page = (ROOT.parent / "docs" / file).read_bytes()
            self.send_response(200)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.send_header("Cache-Control", "no-store")
            self.send_header("Content-Length", str(len(page)))
            self.end_headers()
            if self.command != "HEAD":
                self.wfile.write(page)
            return
        angle = re.fullmatch(r"/angles/(current|revised|compare)-[123]\.mp4", self.path)
        rep = re.fullmatch(r"/tackles/(all|[1-5])\.mp4", self.path)
        if rep or angle or self.path in ("/mobile.mp4","/hand/slow.mp4","/hand/reel.mp4","/hand/before-after.mp4","/arena.mp4","/contact.mp4","/clash.mp4","/blend.mp4","/match.mp4"):
            if rep:
                media = ROOT.parent / "docs/screenshots/Pro/tackles" / (rep[1]+".mp4")
            elif angle or self.path == "/mobile.mp4":
                media = ROOT.parent / "docs/screenshots/Pro/angles" / self.path.split("/")[-1]
            elif self.path == "/match.mp4":
                media = ROOT.parent / "docs/screenshots/Pro/South-Match.mp4"
            elif self.path == "/blend.mp4":
                media = ROOT.parent / "docs/screenshots/Pro/DynamicMotion.mp4"
            elif self.path == "/clash.mp4":
                media = ROOT.parent / "docs/screenshots/Pro/FullContact.mp4"
            elif self.path == "/contact.mp4":
                media = ROOT.parent / "docs/screenshots/Pro/ContactLab.mp4"
            elif self.path == "/arena.mp4":
                media = ROOT.parent / "docs/screenshots/Foundry/Foundry-Park.mp4"
            else:
                media = ROOT.parent / "AnimationLibrary/hand" / self.path.split("/")[-1]
            if not media.is_file():return self.send_error(404)
            size=media.stat().st_size
            start,end=0,size-1
            requested = self.headers.get("Range") if self.command == "GET" else None
            if requested:
                r = re.fullmatch(r"bytes=(\d{0,15})-(\d{0,15})", requested)
                if r and r[1]:
                    start = int(r[1])
                    end = min(end, int(r[2] or end))
                elif r and r[2]:
                    start = max(0, size - int(r[2]))
                else:
                    start = size
                if start > end:
                    self.send_response(416)
                    self.send_header("Content-Range", f"bytes */{size}")
                    self.send_header("Content-Length", "0")
                    self.end_headers()
                    return
            self.send_response(206 if requested else 200)
            if requested:self.send_header("Content-Range",f"bytes {start}-{end}/{size}")
            self.send_header("Accept-Ranges","bytes")
            self.send_header("Content-Type","video/mp4")
            self.send_header("Content-Length",str(end-start+1))
            self.end_headers()
            if self.command == 'HEAD':
                return
            with media.open('rb') as f:
                f.seek(start)
                try:
                    while f.tell()<=end:
                        block=f.read(min(65536,end-f.tell()+1))
                        if not block:break
                        self.wfile.write(block)
                except (ConnectionResetError,BrokenPipeError):pass
            return
        if re.fullmatch(r"/hand/(?:index\.html|(?:viewer|catalog|[A-Z]{2}[0-9]{2}|ref-[a-z0-9]+-[0-9]+-[0-9]+)\.js|list\.json|motions\.csv|by-frame\.csv|pass-review\.csv)?", self.path):
            asset=ROOT.parent/'AnimationLibrary/hand'/(self.path.split('/')[-1] or 'index.html')
            if not asset.is_file():return self.send_error(404)
            page=asset.read_bytes()
            self.send_response(200)
            mime={'.html':'text/html','.js':'text/javascript','.json':'application/json','.csv':'text/csv'}[asset.suffix]
            self.send_header("Content-Type", mime+"; charset=utf-8")
            self.send_header("Content-Length", str(len(page)))
            self.send_header("Cache-Control","no-store")
            self.send_header("X-Content-Type-Options","nosniff")
            self.end_headers()
            self.wfile.write(page)
            return
        stage_id = r"(5-6|5-7a|5-7b|5-8)"
        track = re.fullmatch(r"/replay56/(?:" + stage_id + r"/)?(ref|(?:a|b|c[0-9]{1,5})-[0-7])\.json", self.path)
        summary = re.fullmatch(r"/recovery(?:-" + stage_id + r")?\.json", self.path)
        home = self.path in ("/", "/recovery") and (folder('5-6') / "progress.json").exists()
        if home or summary or track:
            try:
                mime = "application/json"
                if track:
                    page = (folder(track[1] or '5-6') / "clips" / f"{track[2]}.json").read_bytes()
                elif summary:
                    schedule=overview()
                    selected=summary[1] or schedule['current']
                    progress=json.loads((folder(selected)/'progress.json').read_text())
                    progress.update(schedule=schedule,selected=selected)
                    progress["age"] = max(0, int(time.time() - progress["updated"]))
                    page = json.dumps(progress, separators=(",", ":")).encode()
                else:
                    page = (ROOT / "recovery_view.html").read_bytes()
                    mime = "text/html"
            except FileNotFoundError:
                return self.send_error(404, "Replay unavailable")
            self.send_response(200)
            self.send_header("Content-Type", mime + "; charset=utf-8")
            self.send_header("Content-Length", str(len(page)))
            self.send_header("Cache-Control", "no-store")
            self.send_header("X-Content-Type-Options", "nosniff")
            self.end_headers()
            self.wfile.write(page)
            return
        control_page = self.path == "/control" or (self.path == "/" and (CONTROL / "progress.json").exists())
        clip = re.fullmatch(r"/control-([0-5]-[0-9]{1,9})\.json", self.path)
        stage = re.fullmatch(r"/stage-([0-9]{1,2})\.json", self.path)
        attempt = re.fullmatch(r"/attempt-([1-9][0-9]{0,8})\.json", self.path)
        try:
            if self.path == "/skeletons" or self.path.startswith("/review/"):
                return review.handle(self)
            if self.path == "/skeletons/classic":
                page = (
                    (ROOT / "references/skills/Skeletons.html")
                    .read_bytes()
                    .replace(b'href="http://127.0.0.1:8787/"', b'href="/"')
                )
                self.send_response(200)
                self.send_header("Content-Type", "text/html; charset=utf-8")
                self.send_header("Content-Length", str(len(page)))
                self.send_header("Cache-Control", "no-store")
                self.end_headers()
                self.wfile.write(page)
                return
            if control_page:
                data = {}
            elif self.path == "/control.json":
                data = json.loads((CONTROL / "progress.json").read_text())
                data["age"] = max(0, int(time.time() - data["updated"]))
                data.pop("best", None)
                for row in data["passed"]:
                    row.pop("weights", None)
            elif clip:
                data = json.loads((CONTROL / "attempts" / f"{clip[1]}.json").read_text())
            elif attempt:
                data = json.loads((RUN / "attempts" / f"{attempt[1]}.json").read_text())
            elif stage:
                data = read_snapshot(RUN / f"stage-{stage[1]}.html")
                # A saved comparison only needs its label and position tracks.
                data = {
                    k: data[k]
                    for k in (
                        "before",
                        "after",
                        "bestRound",
                        "level",
                        "top",
                        "name",
                        "practiceSpeed",
                        "trainingClip",
                        "enduranceClip",
                    )
                    if k in data
                }
                data["frameRound"] = data["bestRound"]
            elif self.path in ("/", "/sprint", "/data.json"):
                snapshot = RUN / "progress.html"
                data = read_snapshot(snapshot)
                data["snapshotAge"] = max(
                    0, int(time.time() - snapshot.stat().st_mtime)
                )
                data["roadmap"] = ROADMAP
                data["forecast"] = forecast(data)
                data["uiVersion"] = (
                    ROOT / "sprint_view.html"
                ).stat().st_mtime_ns // 1000000
            else:
                return self.send_error(404)
        except FileNotFoundError:
            return self.send_error(
                404 if stage or attempt or clip else 503, "Replay unavailable"
            )
        payload = json.dumps(data, separators=(",", ":"), allow_nan=False)
        mime = "application/json"
        if control_page:
            mime = "text/html"
            payload = (ROOT / "control_view.html").read_text()
        elif self.path in ("/", "/sprint"):
            mime = "text/html"
            payload = (
                (ROOT / "sprint_view.html")
                .read_text()
                .replace('href="http://127.0.0.1:8787/skeletons"', 'href="/skeletons"')
                .replace("=DATA,", "=" + payload + ",")
            )
        page = payload.encode()
        self.send_response(200)
        self.send_header("Content-Type", mime + "; charset=utf-8")
        self.send_header("Content-Length", str(len(page)))
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.end_headers()
        self.wfile.write(page)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument(
        "--lan",
        help="Bind only this private address and allow its subnet, e.g. 192.168.4.253/22",
    )
    review.initialize()
    with DashboardServer(parser.parse_args().lan) as server:
        print(
            f"Gen 5 dashboard at http://{server.server_address[0]}:{server.server_port}/",
            flush=True,
        )
        server.serve_forever()
