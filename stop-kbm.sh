#!/usr/bin/env bash
# Stop only the title. Leave the launcher running to finish reports and indexing.
set -euo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd -P)
profile=${KBM_PROFILE:-play}
[[ $profile =~ ^[a-zA-Z0-9]+$ && $profile != test ]] || { echo "Invalid KBM_PROFILE" >&2; exit 1; }
if (( $# )); then
    echo "Usage: [KBM_PROFILE=play] $0"
    [[ $1 == --help || $1 == -h ]]
    exit
fi

exec python3 -B - "$root/runtime/kbm-$profile/prefix" <<'PY'
import os
from pathlib import Path
import re
import select
import signal
import sys

prefix = Path(sys.argv[1])
expected = b"WINEPREFIX=" + os.fsencode(prefix)
for proc in Path("/proc").glob("[0-9]*"):
    try:
        if proc.stat().st_uid != os.getuid() or proc.joinpath("comm").read_bytes() != b"game_scarlett_m\n":
            continue
        # Pin the process before verifying its identity, even if its PID gets reused.
        fd = os.pidfd_open(int(proc.name))
        try:
            if not re.search(rb"/gta6-kbm-[0-9]+\.scope$", (proc / "cgroup").read_bytes(), re.M):
                continue
            if expected not in (proc / "environ").read_bytes().split(b"\0"):
                continue
            poll = select.poll()
            poll.register(fd, select.POLLIN)
            signal.pidfd_send_signal(fd, signal.SIGTERM)
            if not poll.poll(10000):
                signal.pidfd_send_signal(fd, signal.SIGKILL)
                if not poll.poll(5000):
                    sys.exit(f"PID {proc.name} has not exited.")
            print(f"Stopped {prefix.parent.name} (PID {proc.name}).")
            break
        finally:
            os.close(fd)
    except (FileNotFoundError, ProcessLookupError):
        continue
else:
    print(f"No running game for {prefix.parent.name}.")
PY
