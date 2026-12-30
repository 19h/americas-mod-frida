#!/usr/bin/env bash
# Replay an indexed F7 capture without booting Wine or the title.
set -euo pipefail
umask 077
root=$(cd -- "$(dirname -- "$0")/.." && pwd -P)
cd "$root"
profile=${KBM_PROFILE:-play}
[[ $profile =~ ^[a-zA-Z0-9]+$ ]] || exit 2
if (( $# == 0 )); then
    shopt -s nullglob
    shots=("$root/runtime/kbm-$profile/captures/"*/frame-*_*.rdc)
    (( ${#shots[@]} )) || { echo "No F7 replay captures in kbm-$profile." >&2; exit 1; }
    file=${shots[0]}
    for candidate in "${shots[@]}"; do
        if [[ $candidate -nt $file ]]; then file=$candidate; fi
    done
else
    file=$(realpath -e -- "$1")
    shift
fi
[[ $file == "$root/runtime/"* && ${file##*/} =~ ^frame-([0-9]+)_.*\.rdc$ ]] ||
    { echo "Expected a local F7 frame-N_*.rdc." >&2; exit 2; }
frame=${BASH_REMATCH[1]}
scene=${file%/*}
[[ -s $scene/scene.json ]] || { echo "Missing scene index at $scene." >&2; exit 1; }
if pgrep -x game_scarlett_m >/dev/null || [[ -e runtime/native-fps/desktop-gpu-disabled ]]; then
    echo "GPU replay unavailable while the game is running or desktop GPU runs are disabled." >&2
    exit 1
fi
helper=$root/runtime/traverse1211/workprofile
[[ -x $helper ]] || { echo "Missing RenderDoc replay helper at $helper" >&2; exit 1; }
cache=$root/runtime/kbm-$profile/replay-cache
mkdir -p "$cache"/{config,nv,cache}
out=$(mktemp -d "$scene/replay-$frame.XXXXXX")
echo "Replaying $file into $out"
ulimit -c 0
exec systemd-run --user --scope -p MemoryMax=44G -p MemorySwapMax=4G \
    bwrap --die-with-parent --unshare-pid --unshare-net --ro-bind / / --dev-bind /dev /dev --proc /proc \
    --bind "$out" "$out" --bind "$out" /tmp --bind "$cache" "$cache" -- \
    env -u DISPLAY -u WAYLAND_DISPLAY -u ENABLE_VULKAN_RENDERDOC_CAPTURE \
    HOME="$cache" XDG_RUNTIME_DIR="$out" XDG_CONFIG_HOME="$cache/config" XDG_CACHE_HOME="$cache/cache" \
    TMPDIR="$out" TMP="$out" TEMP="$out" RENDERDOC_TEMP="$out" RENDERDOC_DEBUG_LOG_FILE="$out/rd.log" \
    RDOC_XS_REPLAY_SERIAL_PIPELINES=1 RDOC_XS_REPLAY_DEFAULT_OPTIMISATION=1 \
    RDOC_XS_REPLAY_PIPELINE_CACHE="$cache/pipeline.cache" __GL_SHADER_DISK_CACHE_PATH="$cache/nv" \
    __GL_SHADER_DISK_CACHE_SKIP_CLEANUP=1 __GL_SHADER_DISK_CACHE_SIZE=4294967296 \
    python3 -B work/wine/tools/xs-replay/xs-replay.py "$scene" --baseline "frame-$frame" \
        --output "$out/result" --replayer "$helper" --timeout 1800 "$@"
