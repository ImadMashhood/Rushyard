"""Test private matchmaking, a 7v7 draft and an 8v8 kickoff against real relays."""
import argparse
import socket
import re
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
import time


def check_bridge(game):
    """Distinguish blocked local game sockets from a failed online invitation."""
    helper = game.with_name("rushyard-link.exe")
    with socket.socket() as listener:
        listener.bind(("127.0.0.1", 0))
        listener.listen(1)
        listener.settimeout(8)
        proc = subprocess.Popen([str(helper), str(listener.getsockname()[1])],
                                stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
        try:
            try:
                connection, _ = listener.accept()
            except TimeoutError as exc:
                if proc.poll() is not None and b"10013" in proc.stderr.read():
                    raise RuntimeError("Windows denied the helper's loopback connection (10013) before matchmaking") from exc
                raise RuntimeError("The helper could not reach the game's local socket") from exc
            connection.close()
            print("Local helper connection passed", flush=True)
        finally:
            if proc.poll() is None:
                proc.terminate()
            proc.wait()
            proc.stderr.close()


def check(game, options):
    with TemporaryDirectory(prefix="RushyardRelay") as tmp:
        clients = []
        try:
            for seat in ("host", "guest"):
                folder = Path(tmp) / seat
                folder.mkdir()
                args = [str(game), "-unattended", "-RoomTest", "-RoomTestBarrier", "-FixedSeed", "-nullrhi", "-nosound",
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
            # The observer can finish first when the host is busy with contact.
            # Wait for independent proof of play from both seats before shutdown.
            saved = [Path(tmp) / seat / "Saved" for seat in ("host", "guest")]
            deadline = time.monotonic() + 140
            while time.monotonic() < deadline:
                if all((folder / "PlayComplete.txt").exists() for folder in saved):
                    for folder in saved:
                        (folder / "RoomStop.txt").touch()
                    break
                if any(client.poll() is not None for client in clients):
                    break  # Previous releases exit directly. Check their logs below.
                time.sleep(.2)
            else:
                raise TimeoutError("Waiting for both clients to finish a live play")
            for client in clients:
                if client.wait(timeout=30):
                    raise RuntimeError("Game process failed")
            for index, seat in enumerate(("host", "guest")):
                log = (Path(tmp) / seat / "game.log").read_text(encoding="utf-8", errors="replace")
                if (f"RoomTest complete seat={index}" not in log or
                    "SOMA CPU warmup confirmed" not in log or
                    any(e in log for e in ("RoomTest failed", "invalid solver response", "SOMA transfer failed", "Fatal error"))):
                    raise RuntimeError(f"{seat} did not complete a remote play")
            print("Both players passed", *options, flush=True)
        except Exception:
            # Never print invitations, command lines, or the user's local paths.
            for seat in ("host", "guest"):
                path = Path(tmp) / seat / "game.log"
                if not path.is_file():
                    print(seat, "no game log")
                    continue
                text = path.read_text(encoding="utf-8", errors="replace")
                events = re.findall(r"RoomTest seat=\d+ phase=\d+ role=\d+ slot=\d+", text)
                print(seat, "kick outcomes", re.findall(r"Kick result=\d+ slot=-?\d+", text))
                print(seat, "warmup", "SOMA CPU warmup confirmed" in text,
                      "invite ready", (path.parent / "Saved/RoomTest.txt").exists(),
                      "phases", events[-12:])
                for marker in ("Could not register", "Code unavailable", "Connection failed",
                               "Opponent disconnected", "Cannot launch", "Missing rushyard-link",
                               "Fatal error", "SOMA transfer failed", "RoomTest complete",
                               "SOMA CPU warmup failed", "Could not resolve host"):
                    if marker in text:
                        print(seat, marker)
            raise
        finally:
            for client in clients:
                if client.poll() is None:
                    client.terminate()
                client.wait()


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("windows", type=Path)
    game = parser.parse_args().windows.resolve() / "Rushyard/Binaries/Win64/Rushyard.exe"
    check_bridge(game)
    check(game, ["-RoomDraftTest"])
    check(game, ["-NarrowEight"])
