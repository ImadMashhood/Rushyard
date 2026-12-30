"""Test private matchmaking, a 7v7 draft and an 8v8 kickoff against real relays."""
import argparse
import re
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
import time


def check(game, options):
    with TemporaryDirectory(prefix="RushyardRelay") as tmp:
        clients = []
        try:
            for seat in ("host", "guest"):
                folder = Path(tmp) / seat
                folder.mkdir()
                args = [str(game), "-unattended", "-RoomTest", "-nullrhi", "-nosound",
                        "-ExecCmds=t.MaxFPS 60", f"-UserDir={folder}", f"-abslog={folder / 'game.log'}", *options]
                if seat == "guest":
                    invite = Path(tmp) / "host/Saved/RoomTest.txt"
                    deadline = time.monotonic() + 65
                    while time.monotonic() < deadline:
                        if clients[0].poll() is not None:
                            raise RuntimeError("Host stopped before creating an invitation")
                        if invite.exists() and invite.stat().st_size:
                            code = invite.read_text(encoding="ascii")
                            if not re.fullmatch(r"[A-HJ-NP-Z2-9]{10}", code):
                                raise RuntimeError("Expected a 10-character lobby code")
                            args.append("-RoomJoin=" + code.lower())
                            break
                        time.sleep(.25)
                    else:
                        raise TimeoutError("No relay invitation")
                clients.append(subprocess.Popen(args, cwd=game.parents[3],
                    env=dict(os.environ, RUSH_RELAY_ONLY="1"),
                    stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL))
            for client in clients:
                if client.wait(timeout=145):
                    raise RuntimeError("Game process failed")
            for index, seat in enumerate(("host", "guest")):
                log = (Path(tmp) / seat / "game.log").read_text(encoding="utf-8", errors="replace")
                if (f"RoomTest complete seat={index}" not in log or
                    "SOMA CPU warmup confirmed" not in log or
                    any(e in log for e in ("RoomTest failed", "invalid solver response", "SOMA transfer failed", "Fatal error"))):
                    raise RuntimeError(f"{seat} did not complete a remote play")
            print("Both players passed", *options, flush=True)
        finally:
            for client in clients:
                if client.poll() is None:
                    client.terminate()
                client.wait()


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("windows", type=Path)
    game = parser.parse_args().windows.resolve() / "Rushyard/Binaries/Win64/Rushyard.exe"
    check(game, ["-RoomDraftTest"])
    check(game, ["-NarrowEight"])
