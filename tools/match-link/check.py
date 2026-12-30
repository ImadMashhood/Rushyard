"""Run two real endpoints through public relays with direct IP disabled."""
import os, socket, subprocess
from pathlib import Path
exe=Path(__file__).parent/'target'/'release'/('rushyard-link.exe' if os.name=='nt' else 'rushyard-link')
def open_peer():
    with socket.socket() as s:
        s.bind(('127.0.0.1',0))
        s.listen(1)
        s.settimeout(10)
        p=subprocess.Popen([exe,str(s.getsockname()[1])],env=dict(os.environ,RUSH_RELAY_ONLY="1"))
        procs.append(p)
        c,_=s.accept()
        c.settimeout(35)
        return c
def read(sock,n):
    b=bytearray()
    while len(b)<n:
        part=sock.recv(n-len(b))
        if not part: raise ConnectionError('unexpected peer close')
        b.extend(part)
    return bytes(b)
procs=[]
try:
    with open_peer() as host,open_peer() as guest:
        host.sendall(b'\x00')
        ticket=read(host,72)
        guest.sendall(b'\x01'+ticket)
        assert read(guest,1)==read(host,1)==b'+'
        for i in range(12):
            command=os.urandom(40)
            guest.sendall(command)
            assert read(host,len(command))==command
            frame=os.urandom(16200)
            host.sendall(frame)
            assert read(guest,len(frame))==frame
        print("Both directions passed through the relay")
finally:
    for p in procs:
        if p.poll() is None:p.terminate()
        p.wait()
