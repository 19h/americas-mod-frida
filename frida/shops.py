"""Keep shopUnlocks active on the current local Gadget until stopped or disconnected."""
import argparse
import fcntl
import json
import os
from pathlib import Path
import signal
import threading

import frida


HERE = Path(__file__).resolve().parent
MARKER = HERE.parents[1] / "runtime" / "scarlett-shops.active"


def run_once(device, app, done, active, wait):
    session = device.attach(app.pid)
    session.on("detached", lambda *_: done.set())
    try:
        agent = session.create_script((HERE / "scarlett.js").read_text())
        agent.load()
        rpc = agent.exports_sync
        if not rpc.status()["verified"]:
            raise SystemExit("No verified Scarlett image")
        while active() and not done.is_set():
            try:
                status = rpc.shop_unlocks(True)
            except frida.core.RPCException as exc:
                if not wait or not any(msg in str(exc) for msg in (
                    "Load local gameplay first", "Shop catalogue is not ready", "Invalid shop tables"
                )):
                    raise
                done.wait(2)
                continue
            print(json.dumps(status), flush=True)
            while active() and not done.wait(0.5):
                pass
            break
        if not session.is_detached:
            print(json.dumps(rpc.shop_unlocks()), flush=True)
            rpc.stop()
            agent.unload()
    finally:
        session.detach()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--wait", action="store_true", help="wait for the next Gadget and playable character")
    parser.add_argument("--stop", action="store_true", help="stop the running shops.py helper")
    args = parser.parse_args()
    if args.stop:
        MARKER.unlink(missing_ok=True)
        return
    done = threading.Event()
    for sig in (signal.SIGINT, signal.SIGTERM):
        signal.signal(sig, lambda *_: done.set())
    with MARKER.open("a+") as marker:
        try:
            fcntl.flock(marker, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            raise SystemExit("Shop helper already running")

        def active():
            try:
                return os.path.samestat(os.fstat(marker.fileno()), MARKER.stat())
            except FileNotFoundError:
                return False

        try:
            if args.wait:
                print("Waiting for one Scarlett gameplay session", flush=True)
            while active() and not done.is_set():
                device = frida.get_remote_device()
                try:
                    app = device.get_frontmost_application()
                except (frida.ServerNotRunningError, frida.TransportError):
                    app = None
                if app and app.name == "Gadget":
                    run_once(device, app, done, active, args.wait)
                    return
                if not args.wait:
                    raise SystemExit("No frontmost Gadget")
                done.wait(2)
        finally:
            if active():
                MARKER.unlink(missing_ok=True)


if __name__ == "__main__":
    main()
