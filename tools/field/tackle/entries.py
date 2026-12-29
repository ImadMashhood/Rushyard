"""Collect only the two animated poses immediately before the physical solve.
The learner never reads a recorded outcome or the runner's later motion.
"""
from pathlib import Path
import socket,subprocess,tempfile,sys
import numpy as np
from single import Single

ROOT=Path(__file__).resolve().parents[3]
TRAIN=[-.35,-.20,-.12,.05,.21,.40,.50,.60]
HOLDOUT=[-.50,-.25,-.07,.14,.32,.55,.65,.80]

def collect(lane):
    with tempfile.TemporaryDirectory() as tmp,socket.socket(socket.AF_UNIX,socket.SOCK_SEQPACKET) as server:
        address=tmp+'/capture'
        server.bind(address)
        server.listen(1)
        server.settimeout(15)
        call=[str(ROOT/'Builds/OneHit/Linux/Rushyard.sh'),'-YardOneCheck','-nullrhi','-nosound',
              '-UseFixedTimeStep','-FPS=60','-unattended','-NoCrashDialog','-YardPair='+address,f'-Lane={lane}']
        batch=[]
        empty=np.zeros(185,'<f4')
        empty[0]=-1
        with subprocess.Popen(call,cwd=ROOT,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL) as game:
            conn,_=server.accept()
            with conn:
                while raw:=conn.recv(4096):
                    batch.append(np.frombuffer(raw,'<f4'))
                    conn.sendall(empty.tobytes())
            assert game.wait(timeout=10)==0
        return batch

if __name__=='__main__':
    folder=Path(sys.argv[1])
    folder.mkdir(exist_ok=True,parents=True)
    p=Single(None)
    for lane in TRAIN+HOLDOUT:
        for cmd in collect(lane):
            if p.probe(cmd[13:].reshape(2,2,87),cmd[4:8].reshape(2,2),cmd[8]):
                print('entry',lane,flush=True)
                np.save(folder/f'{lane}.npy',cmd)
                break
        else: print('no contact',lane,flush=True)
