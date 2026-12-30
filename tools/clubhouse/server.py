"""Rushyard studio. Only the named public assets and per-player edits are served."""
import base64
import ctypes
import ctypes.util
import ipaddress
import json
import os
import secrets
import socket
import sys
import tempfile
import threading
import unicodedata
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlsplit

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(HERE.parent))
from lettering import panel, names

PORT = int(os.environ.get('RUSH_PORT', '8765'))
CONTENT = ROOT / 'Unreal/Rushyard/Content'
LEAGUE = CONTENT / 'League'
BUILD = ROOT / 'Builds/OneHit/Linux/Rushyard/Content/League'
STATE = Path(os.environ.get('RUSH_STATE', ROOT / 'outputs/Roster edits.json'))
SECRET = Path(os.environ.get('RUSH_KEYFILE', Path.home()/'.local/state/rushyard/clubhouse.key'))
PLAYERS = json.loads((LEAGUE/'Caricatures/players.json').read_text())
# Join on the original roster before applying any editable aliases. Real
# names are reference data for Studio only, never part of the game export.
REAL_NAMES = {
    (team['name'], player['alias']): player['realName']
    for conference in json.loads((ROOT/'league.json').read_text())['conferences']
    for division in conference['divisions']
    for team in division['teams']
    for player in team['players'] if player.get('alias')
}
MARKS = json.loads((LEAGUE/'Marks/marks.json').read_text())
lock = threading.Lock()


def address():
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
        try:
            sock.connect(('192.0.2.1', 80))
            ip = sock.getsockname()[0]
            if ipaddress.ip_address(ip).is_private:
                return ip
        except OSError:
            pass
    return '127.0.0.1'


def replace(path, content):
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as f:
        f.write(content)
        f.flush()
        os.fsync(f.fileno())
    os.replace(f.name, path)


def access_key():
    if not SECRET.exists():
        replace(SECRET, secrets.token_urlsafe(24).encode())
    key = SECRET.read_text().strip()
    if len(key) < 24:
        raise ValueError('Invalid access key')
    return key


def connection():
    return f'http://{address()}:{PORT}/#key={access_key()}'


def qr_svg(url):
    class QR(ctypes.Structure):
        _fields_ = [('version', ctypes.c_int), ('size', ctypes.c_int), ('data', ctypes.POINTER(ctypes.c_ubyte))]
    lib = ctypes.CDLL(ctypes.util.find_library('qrencode'))
    lib.QRcode_encodeString8bit.restype = ctypes.POINTER(QR)
    qr = lib.QRcode_encodeString8bit(url.encode(), 0, 1)
    try:
        w = qr.contents.size
        dots = ''.join(f'M{i%w} {i//w}h1v1h-1z' for i in range(w*w) if qr.contents.data[i]&1)
        return f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="-4 -4 {w+8} {w+8}" shape-rendering="crispEdges"><rect x="-4" y="-4" width="100%" height="100%" fill="white"/><path d="{dots}"/></svg>'
    finally:
        lib.QRcode_free(qr)


def jersey(name):
    family = name.split(' ', 1)[-1].strip().upper().replace('’', "'")
    label = ''.join(c for c in family if ord(c) in names)[:13].strip()
    if not any(c.isalnum() for c in label):
        label = ''.join(c for c in name.upper() if c.isalnum() and ord(c) in names)[:13]
    if not label:
        raise ValueError('Use at least one letter or number supported by the jersey font.')
    return panel(label, -1, 0, 0, as_name=True)


def publish(edits):
    # Back lettering travels with the name. Image notes stay outside the game.
    lines = []
    for row in edits.values():
        if row['name'] != PLAYERS[row['id']]['name']:
            data = base64.b64encode(jersey(row['name'])).decode()
            lines.append(f"{row['id']}\t{row['name']}\t{data}\n")
    payload = ''.join(lines).encode()
    destinations = [LEAGUE, BUILD] if 'RUSH_STATE' not in os.environ else [STATE.parent]
    for directory in destinations:
        if directory.is_dir():
            path = directory / 'Names.tsv'
            if lines or path.exists():
                replace(path, payload)


def roster(edits):
    return [{**p, 'original':p['name'], 'note':'', 'revision':0, **edits.get(str(p['id']), {}),
             'realName':REAL_NAMES.get((p['club'], p['name']), '')}
            for p in PLAYERS]


def save(edits, change):
    i = change.get('id')
    if type(i) is not int or not 0 <= i < len(PLAYERS):
        raise ValueError('Unknown player.')
    old = edits.get(str(i), {})
    if change.get('revision') != old.get('revision', 0):
        raise FileExistsError('This player changed on another device. Reload to see the latest version.')
    name, note = change.get('name'), change.get('note')
    if not isinstance(name, str) or not isinstance(note, str):
        raise ValueError('Enter a player name and optional portrait note.')
    name = unicodedata.normalize('NFC', name.strip())
    note = note.strip()
    if not name or len(name) > 40 or any(unicodedata.category(c).startswith('C') for c in name):
        raise ValueError('Use a name of 1 to 40 characters on a single line.')
    if len(note)>1200 or any(unicodedata.category(c) in ('Cs','Cc') and c not in '\n\r\t' for c in note):
        raise ValueError('Use at most 1,200 characters in the image suggestion.')
    row = dict(id=i, name=name, note=note, revision=change['revision']+1)
    updated = {**edits, str(i):row}
    if name != old.get('name', PLAYERS[i]['name']):
        publish(updated)
    try:
        replace(STATE, (json.dumps(updated, ensure_ascii=False, indent=2)+'\n').encode())
    except OSError:
        publish(edits)
        raise
    edits[str(i)] = row
    return row


FILES = {'/':(HERE/'index.html','text/html; charset=utf-8'),
         '/studio.js':(HERE/'studio.js','text/javascript; charset=utf-8'),
         '/studio.css':(HERE/'studio.css','text/css; charset=utf-8')}
for family in ['Anton','Barlow']:
    FILES[f'/{family}.ttf'] = CONTENT/f'Data/{family}.ttf','font/ttf'
for p in PLAYERS:
    for kind, key in [('Caricatures','code'), ('Marks','division')]:
        file = f"{p[key]}.png"
        FILES[f'/art/{file}'] = LEAGUE/kind/file,'image/png'


class Studio(BaseHTTPRequestHandler):
    def setup(self):
        super().setup()
        self.connection.settimeout(12)

    def send(self, status, body, mime='application/json; charset=utf-8', cache=False):
        if isinstance(body, (dict,list)):
            body = json.dumps(body, ensure_ascii=False)
        if isinstance(body, str):
            body = body.encode()
        self.send_response(status)
        self.send_header('Content-Type', mime)
        self.send_header('Content-Length', str(len(body)))
        self.send_header('Cache-Control', 'private, max-age=3600' if cache else 'no-store')
        self.send_header('Referrer-Policy', 'no-referrer')
        self.send_header('Content-Security-Policy', "default-src 'self'; style-src 'self' 'unsafe-inline'; img-src 'self' blob:; frame-ancestors 'none'; base-uri 'none'")
        self.send_header('X-Content-Type-Options', 'nosniff')
        self.end_headers()
        self.wfile.write(body)

    def allowed(self, public=False):
        host = self.headers.get('Host','')
        loop = self.client_address[0] == '127.0.0.1' and host in (f'localhost:{PORT}',f'127.0.0.1:{PORT}')
        remote = host == f'{address()}:{PORT}' and ipaddress.ip_address(self.client_address[0]).is_private
        if (not loop and not remote) or self.headers.get('Origin', 'http://'+host) != 'http://'+host:
            self.send(403, {'error':'Use the local Rushyard link.'})
            return False
        if self.headers.get('Sec-Fetch-Site') == 'cross-site' and not public:
            self.send(403, {'error':'Open Rushyard directly.'})
            return False
        key = self.headers.get('X-Rushyard-Key','').encode()
        if not (public or loop or secrets.compare_digest(key, self.server.key.encode())):
            self.send(401, {'error':'Open the private link from the host computer.'})
            return False
        return True

    def do_GET(self):
        path = urlsplit(self.path).path
        if not self.allowed(path in FILES and not path.startswith('/art/')):
            return
        if path in FILES:
            asset, mime = FILES[path]
            return self.send(200, asset.read_bytes(), mime, mime.startswith(('image/', 'font/')))
        if path == '/api/roster':
            versions = {Path(url).stem:str(file.stat().st_mtime_ns)
                        for url,(file,_) in FILES.items() if url.startswith('/art/')}
            with lock:
                return self.send(200, dict(players=roster(self.server.edits), marks=MARKS, versions=versions,
                    host=self.client_address[0]=='127.0.0.1'))
        if path == '/api/connect' and self.client_address[0]=='127.0.0.1':
            url = connection()
            return self.send(200, dict(url=url, qr=qr_svg(url)))
        self.send(404, {'error':'Not found.'})

    def do_POST(self):
        if not self.allowed():
            return
        if self.path != '/api/player' or self.headers.get_content_type() != 'application/json':
            return self.send(400, {'error':'Expected a player edit.'})
        try:
            size = int(self.headers.get('Content-Length', '0'))
            if not 0 < size <= 16384:
                raise ValueError('Invalid edit size.')
            change = json.loads(self.rfile.read(size))
            if not isinstance(change, dict):
                raise ValueError('Expected one player edit.')
            with lock:
                saved = save(self.server.edits, change)
            self.send(200, saved)
        except FileExistsError as err:
            self.send(409, {'error':str(err)})
        except ValueError as err:
            self.send(400, {'error':str(err)})
        except Exception:
            self.send(500, {'error':'Could not save this edit. Check the name and try again.'})
            raise


if __name__ == '__main__':
    if '--link' in sys.argv:
        print(connection())
        sys.exit(0)
    edits = json.loads(STATE.read_text()) if STATE.exists() else {}
    publish(edits)
    key = access_key()
    servers = []
    for addr in dict.fromkeys(['127.0.0.1',address()]):
        srv = ThreadingHTTPServer((addr,PORT),Studio)
        srv.edits, srv.key = edits, key
        servers.append(srv)
    print(f'Rushyard Studio at http://127.0.0.1:{PORT}/', flush=True)
    for server in servers[1:]:
        threading.Thread(target=server.serve_forever,daemon=True).start()
    servers[0].serve_forever()
