"""Run one bounded series. A pause/error always stops the chain."""

import fcntl
import os
import signal
import subprocess
import sys
import time
from contact_stages import STAGES, RUNS, QUEUE, read, folder
from run import put


def launch():
    guard = (RUNS / ".contact-queue").open("a")
    fcntl.flock(guard, fcntl.LOCK_EX | fcntl.LOCK_NB)
    stop = RUNS / "STOP-CONTACT"
    signal.signal(signal.SIGTERM, lambda *_: stop.touch())

    def publish(status, key):
        put(QUEUE, dict(status=status, stage=key, updated=time.time(), pid=os.getpid()))
        print(status, key, flush=True)

    def wait_for_worker():
        with (RUNS / ".worker").open("a") as lock:
            while not stop.exists():
                try:
                    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
                    return
                except BlockingIOError:
                    time.sleep(2)

    key = "5-6"
    try:
        publish("Waiting", key)
        wait_for_worker()
        for key in STAGES:
            state = read(key)
            if stop.exists() or (folder(key) / "STOP").exists():
                publish("Paused", key)
                return
            if (
                state
                and state["status"] == "Finished"
                and state["round"] >= state["limit"]
            ):
                if not (folder(key) / f"policy-{state['best']}.pt").is_file():
                    raise RuntimeError("Missing saved policy")
                continue
            if key == "5-6":
                publish("Paused", key)
                return
            publish("Starting", key)
            proc = subprocess.Popen(
                [
                    sys.executable,
                    "-u",
                    str(RUNS.parent / "recovery.py"),
                    "--stage",
                    key,
                    "--resume",
                    "--rounds",
                    "100",
                ]
            )
            announced = False
            while proc.poll() is None:
                if stop.exists():
                    proc.terminate()
                    proc.wait()
                    publish("Paused", key)
                    return
                if not announced and (read(key) or {}).get("status") == "Training":
                    publish("Running", key)
                    announced = True
                time.sleep(2)
            if proc.returncode:
                raise RuntimeError(f"{key} exited with {proc.returncode}")
            state = read(key)
            if (
                not state
                or state["status"] != "Finished"
                or state["round"] < state["limit"]
            ):
                publish("Paused", key)
                return
        publish("Finished", key)
    except BaseException:
        publish("Failed", key)
        raise
    finally:
        guard.close()


if __name__ == "__main__":
    launch()
