#!/usr/bin/env bash
# Launch the local Scarlett profile with Wine's optional player-one overlay.
set -euo pipefail
umask 077
root=$(cd -- "$(dirname -- "$0")/.." && pwd -P)
cd "$root"
base=$root/runtime/traverse1211
profile=${KBM_PROFILE:-play}
[[ $profile =~ ^[a-zA-Z0-9]+$ && $profile != test ]] || { echo "Invalid KBM_PROFILE" >&2; exit 1; }
run=$root/runtime/kbm-$profile
build=$root/work/wine-build
diagnostics=${KBM_DIAGNOSTICS:-2}
reporter=$root/work/wine/tools/xs-replay/xs-fault-report.py
backend=dlls/wined3d/x86_64-windows/wined3d.dll
win32u=dlls/win32u/win32u.so
dll=dlls/gameinput/x86_64-windows/gameinput.dll
title=$root/runtime/title_skip_startup/game_scarlett_master.exe
seed=$root/runtime/claude-live/saves_outside_prison
cache=$base/controller-fg-20261213-2219
saves=drive_c/users/null/AppData/Local/WineGameOS/Saves
export XDG_RUNTIME_DIR="${XDG_RUNTIME_DIR:-/run/user/$(id -u)}"
export WAYLAND_DISPLAY="${WAYLAND_DISPLAY:-wayland-0}"
unset DISPLAY WAYLAND_SOCKET
mode=play
case ${1:-} in
    --help|-h)
        echo "Usage: $0 [--check | --test | --water | --replay | --] [title arguments]"
        echo "F7 saves two frames and shader evidence. --replay adds a Vulkan capture (no DLSS-G)."
        echo "KBM_CAPTURE=frames|water|replay|off. Default frames. --water adds native water pass readbacks and vertex exports."
        echo "F6 toggles driving. F8 releases or restores keyboard and mouse controls."
        echo "Defaults: XS_DLSSG=1 XS_PRESENT_SYNC=0 XS_TESS_MESH_1D=1 KBM_DIAGNOSTICS=2 VKD3D_REPORT_BINDINGS=0"
        echo "Experimental hardware ray tracing defaults on for the RTX 4090 in normal play. XS_HW_RT=0 restores screen lighting."
        echo "KBM_RT_CACHE selects an existing NVIDIA cache directory inside the profile, overriding config/rt-cache."
        echo "The first run compiles hundreds of material pipelines. XS_RT_STATS=1 logs GPU counters."
        echo "Diagnostics 2 keeps command history with GPU markers every 32 commands, 1 tracks lists, 0 disables launcher diagnostics."
        echo "Run mod/stop-kbm.sh with the same KBM_PROFILE to stop the game."
        echo "VKD3D_CHECKPOINT_STRIDE=1 requests individual GPU command markers at level 2 (higher overhead)."
        echo "WINE_GAMEINPUT_MOUSE_SPEED=100 (1..1000 percent), WINE_GAMEINPUT_INVERT_Y=1"
        exit 0 ;;
    --check) mode=check; shift ;;
    --test) mode=test; shift ;;
    --water) KBM_CAPTURE=water; shift ;;
    --replay) KBM_CAPTURE=replay; XS_DLSSG=0; shift ;;
    --) shift ;;
esac
fail() { echo "$*" >&2; exit 1; }
capture=${KBM_CAPTURE:-frames}
case $capture in
    off|frames) XS_DLSSG=${XS_DLSSG:-1} ;;
    water)
        XS_DLSSG=${XS_DLSSG:-1}
        # Diagnostic selectors from the captured water pipeline manifest.
        # These only choose the evidence recorded on F7.
        export XS_CAPTURE_PASSES="${XS_CAPTURE_PASSES:-88ea5675,2c72d2aa,d7249459,08bdfb94,1e3c4cf1,b19b0c1c,4cd07e43,df7e0b51,d3887cd3}"
        export XS_CAPTURE_VERTICES="${XS_CAPTURE_VERTICES:-d3887cd3}"
        ;;
    replay)
        [[ ${XS_DLSSG:-0} != 1 ]] || fail "Use --replay to launch without frame generation."
        XS_DLSSG=0
        layer=$root/runtime/window-replay/native-work/layer
        rd=$root/runtime/victory_title_oracle/renderdoc/build-wayland/lib/librenderdoc.so
        ;;
    *) fail "Use KBM_CAPTURE=frames, water, replay or off." ;;
esac
[[ $diagnostics =~ ^[012]$ ]] || fail "KBM_DIAGNOSTICS must be 0, 1 or 2."
stride=0
if [[ $diagnostics == 2 ]]; then
    stride=${VKD3D_CHECKPOINT_STRIDE:-32}
    [[ $stride =~ ^([1-9]|[12][0-9]|3[0-2])$ ]] || fail "VKD3D_CHECKPOINT_STRIDE must be 1 through 32."
fi
if [[ $mode == play ]]; then
    [[ ! -e runtime/native-fps/desktop-gpu-disabled ]] || fail "GPU runs disabled by workspace marker."
    if pgrep -x game_scarlett_m >/dev/null; then
        fail "The title is already running. Exit it before starting the keyboard/mouse profile."
    fi
    socket=$WAYLAND_DISPLAY
    [[ $socket == /* ]] || socket=$XDG_RUNTIME_DIR/$socket
    [[ -S $socket ]] || fail "Missing Wayland socket $socket"
fi
mkdir -p "$run/tmp"
export TMPDIR="$run/tmp" TMP="$run/tmp" TEMP="$run/tmp"
exec 9>"$run/launcher.lock"
flock -n 9 || fail "Another keyboard/mouse launch is active."
[[ -x $base/armguardship/wine && -f $title && -d $seed ]] || fail "Missing local Wine build, title or outside save."
[[ -f $build/$dll ]] || fail "Build GameInput first. See mod/KEYBOARD_MOUSE.md."
grep -aq WINE_GAMEINPUT_MOUSE_SPEED "$build/$dll" || fail "GameInput build predates keyboard/mouse support."

# Install updates in the locked private build. Leave the source prefix,
# reference build and other Wine sessions alone.
if [[ ! -d $run/build ]]; then
    stage=$(mktemp -d "$run/tmp/build.XXXXXXXX")
    cp -a --reflink=auto "$base/armguardship/." "$stage/"
    mv -T "$stage" "$run/build"
fi
if ! cmp -s "$build/$dll" "$run/build/$dll"; then
    install -m 755 "$build/$dll" "$run/build/$dll.new"
    mv -T "$run/build/$dll.new" "$run/build/$dll"
fi
sha256sum "$run/build/$dll"
if [[ $mode == test ]]; then
    export KBM_TEST_BUILD="$run/build"
    exec bash "$root/mod/test-kbm.sh"
fi
if [[ -z ${XS_HW_RT:-} && $capture != replay ]] && command -v nvidia-smi >/dev/null &&
        [[ $(nvidia-smi --query-gpu=name --format=csv,noheader 2>/dev/null) == "NVIDIA GeForce RTX 4090" ]]; then
    XS_HW_RT=1
fi
export XS_HW_RT="${XS_HW_RT:-0}"
[[ $XS_HW_RT == 0 || $XS_HW_RT == 1 ]] || fail "XS_HW_RT must be 0 or 1."
if [[ $capture != off || $XS_HW_RT == 1 ]]; then
    xs=dlls/d3d12_xs/x86_64-windows/d3d12_xs.dll
    dxgi=dlls/dxgi/x86_64-windows/dxgi.dll
    bridge=dlls/d3d12_xs/d3d12_xs.so
    grep -aq XS_CAPTURE_PRESENT_ONLY "$build/$xs" && grep -aq 'F7 capture requested' "$build/$dll" ||
        fail "Build dlls/d3d12_xs/all and dlls/gameinput/all first."
    if [[ $capture == water ]]; then
        grep -aq XS_CAPTURE_VERTICES "$build/$xs" && grep -aq XS_CAPTURE_PASSES "$build/$xs" ||
            fail "Rebuild dlls/d3d12_xs/all for native water captures."
    fi
    modules=("$xs")
    if [[ $XS_HW_RT == 1 ]]; then
        grep -aq RT_BUILDER "$build/$xs" && grep -aq vkCmdBuildAccelerationStructuresKHR "$build/$backend" ||
            fail "Build dlls/d3d12_xs/all and dlls/wined3d/all for hardware ray tracing."
        modules+=("$backend")
        export XS_AMBIENT=off
    fi
    if [[ $capture == replay ]]; then
        [[ -r $rd && -d $layer && -f $build/$bridge ]] && grep -aq WineDXGIWaitForPresentSubmission "$build/$dxgi" ||
            fail "Replay needs the local RenderDoc layer, d3d12_xs.so and rebuilt DXGI."
        modules+=("$bridge" "$dxgi")
    fi
    for module in "${modules[@]}"; do
        if ! cmp -s "$build/$module" "$run/build/$module"; then
            if [[ -f $run/build/$module ]]; then
                mkdir -p "$run/pre-capture/$(dirname "$module")"
                cp -an "$run/build/$module" "$run/pre-capture/$module"
            fi
            install -m 755 "$build/$module" "$run/build/$module.new"
            mv -T "$run/build/$module.new" "$run/build/$module"
        fi
    done
fi
if [[ $diagnostics != 0 ]]; then
    if ! grep -aq VKFAULT_NATIVE "$run/build/$backend"; then
        if grep -aq VKFAULT_NATIVE "$build/$backend"; then
            install -m 755 "$build/$backend" "$run/build/$backend.new"
            mv -T "$run/build/$backend.new" "$run/build/$backend"
        else
            echo "Extended fault information unavailable. Rebuild dlls/wined3d/all in work/wine-build." >&2
        fi
    fi
    export VKD3D_REPORT_FAULT=1 VKD3D_QUEUE_CHECKPOINTS="$diagnostics"
    export VKD3D_REPORT_BINDINGS="${VKD3D_REPORT_BINDINGS:-0}"
    if [[ $diagnostics == 2 ]]; then
        if ! grep -aq VKD3D_CHECKPOINT_STRIDE "$run/build/$backend"; then
            echo "This backend only supports individual GPU markers." >&2
            stride=1
        fi
        export VKD3D_CHECKPOINT_STRIDE="$stride"
        echo "GPU checkpoint interval is $stride commands."
    fi
    if ! grep -aq 'VK_MEMORY tick=' "$run/build/$win32u" && grep -aq 'VK_MEMORY tick=' "$build/$win32u"; then
        install -m 755 "$build/$win32u" "$run/build/$win32u.new"
        mv -T "$run/build/$win32u.new" "$run/build/$win32u"
    fi
    echo "GPU diagnostics level $diagnostics. Reports are saved beside the title log."
fi
if [[ ! -d $run/prefix ]]; then
    stage=$(mktemp -d "$run/tmp/prefix.XXXXXXXX")
    rsync -a --exclude="/$saves/" "$base/prefix/" "$stage/"
    mkdir -p "$stage/$saves"
    cp -a "$seed/." "$stage/$saves/"
    mv -T "$stage" "$run/prefix"
fi
export WINEPREFIX="$run/prefix" WINE_GAMEINPUT_KBM=1
export WINEDLLOVERRIDES="gameinput=b" WINEESYNC=1 WINE_GAMEOS_CONSOLE_MODE=0x64 WINE_GAMEOS_FAST_CORES=1
export WINEDEBUG="${WINEDEBUG:-+timestamp,err+all,warn+d3d12_xs,warn+ginput}"
if [[ $diagnostics != 0 ]]; then export WINEDEBUG="$WINEDEBUG,trace+vkmemory"; fi
export XS_SHADER_CACHE_DIR="$run/sc" __GL_SHADER_DISK_CACHE_PATH="$run/nv"
export __GL_SHADER_DISK_CACHE_SKIP_CLEANUP=1
export XS_DYNAMIC_QUAD_MASK=1 XS_LINEAR_READBACK=1 XS_LOCAL_RAW_SRV_MB=0 XS_VRAM_BUDGET_MB=16200
if [[ $XS_HW_RT == 1 ]]; then
    # Leave space for acceleration structures, command pools and the desktop.
    # Bound retained command buffers after bursts of short guest lists.
    export XS_VRAM_BUDGET_MB=12800 XS_RT_COMPILE_WORKERS="${XS_RT_COMPILE_WORKERS:-12}"
    export XS_COMMAND_CHUNKS="${XS_COMMAND_CHUNKS:-1}"
    if [[ -z ${KBM_RT_CACHE:-} && -f $run/config/rt-cache ]]; then
        KBM_RT_CACHE=$(<"$run/config/rt-cache")
        [[ -n $KBM_RT_CACHE ]] || fail "Empty cache selection in $run/config/rt-cache."
    fi
    if [[ -n ${KBM_RT_CACHE:-} ]]; then
        [[ $KBM_RT_CACHE =~ ^rt-nv(-[a-zA-Z0-9]+)*$ && -d $run/$KBM_RT_CACHE && ! -L $run/$KBM_RT_CACHE ]] ||
            fail "KBM_RT_CACHE must name an existing rt-nv or rt-nv-NAME directory in this profile."
        export __GL_SHADER_DISK_CACHE_PATH="$run/$KBM_RT_CACHE"
    elif [[ -d $run/rt-nv ]]; then
        export __GL_SHADER_DISK_CACHE_PATH="$run/rt-nv"
    fi
    export __GL_SHADER_DISK_CACHE_SIZE="${__GL_SHADER_DISK_CACHE_SIZE:-17179869184}"
    if [[ -d $run/rt-sc ]]; then export XS_SHADER_CACHE_DIR="$run/rt-sc"; fi
    echo "Hardware ray tracing enabled. Initial material pipeline compilation can take several minutes."
fi
export __GL_SHADER_DISK_CACHE_SIZE="${__GL_SHADER_DISK_CACHE_SIZE:-8589934592}"
if [[ $capture != replay ]]; then
    echo "NVIDIA cache $__GL_SHADER_DISK_CACHE_PATH (limit $__GL_SHADER_DISK_CACHE_SIZE bytes)"
fi
export XS_HUD=1 XS_PSO_WAIT_MS=0 XS_DLSSG XS_PRESENT_SYNC="${XS_PRESENT_SYNC:-0}"
# Expand compact tessellation dispatches so nearby terrain writes its material.
export XS_TESS_MESH_1D="${XS_TESS_MESH_1D:-1}"
export XS_AMBIENT="${XS_AMBIENT:-screen}"
export MALLOC_ARENA_MAX=4 MALLOC_MMAP_THRESHOLD_=131072 MALLOC_TRIM_THRESHOLD_=131072
if [[ $XS_DLSSG == 1 ]]; then
    export XS_STREAMLINE_DIR="$root/runtime/dlss45/sdk_bundle"
    export WINE_DXGI_VULKAN_INTEROP=1 WINE_D3D12_CUDA_INTEROP=1
    export WINEPATH="Z:${XS_STREAMLINE_DIR//\//\\}"
    export WINEDLLOVERRIDES="gameinput=b;nvapi64,nvofapi64,_nvngx=n"
fi

export XDG_CONFIG_HOME="$run/config" XDG_STATE_HOME="$run/state" XDG_CACHE_HOME="$run/cache"
mkdir -p "$run/pw/pulse" "$run/config" "$run/state" "$run/cache"
if [[ ! -e $run/cache/used_psos.idx && -f $HOME/.cache/d3d12_xs/used_psos.idx ]]; then
    cp "$HOME/.cache/d3d12_xs/used_psos.idx" "$run/cache/used_psos.idx"
fi
export XS_USED_PSOS_PATH="Z:${run//\//\\}\\cache\\used_psos.idx"
case ${KBM_AUDIO:-desktop} in
desktop)
    unset PIPEWIRE_RUNTIME_DIR PULSE_RUNTIME_PATH PULSE_SINK
    export PULSE_SERVER="unix:$XDG_RUNTIME_DIR/pulse/native"
    [[ -S $XDG_RUNTIME_DIR/pulse/native ]] || fail "Desktop audio socket unavailable."
    wpctl get-volume @DEFAULT_AUDIO_SINK@ || fail "No desktop audio output."
    echo "Using desktop audio."
    ;;
silent)
    export PIPEWIRE_RUNTIME_DIR="$run/pw" PULSE_RUNTIME_PATH="$run/pw/pulse"
    export PULSE_SERVER="unix:$PULSE_RUNTIME_PATH/native" PULSE_SINK=balcony
    cp -a "$base/config/pipewire" "$run/config/"
    children=()
    cleanup() {
        if (( ${#children[@]} )); then
            kill "${children[@]}" 2>/dev/null || true
            wait "${children[@]}" 2>/dev/null || true
        fi
    }
    trap cleanup EXIT
    pipewire >"$run/pipewire.log" 2>&1 & children+=("$!")
    for i in {1..100}; do
        if [[ -S $run/pw/pipewire-0 ]] && pw-link -i >/dev/null 2>&1; then break; fi
        sleep .1
    done
    pw-link -i >/dev/null || fail "Private PipeWire did not start."
    pipewire-pulse >"$run/pulse.log" 2>&1 & children+=("$!")
    wireplumber -p policy >"$run/policy.log" 2>&1 & children+=("$!")
    for i in {1..100}; do
        if [[ -S $PULSE_RUNTIME_PATH/native ]] && pw-link -i | grep -q '^balcony:playback_FL'; then break; fi
        sleep .1
    done
    pw-link -i | grep -q '^balcony:playback_FL' || fail "Missing private audio sink."
    echo "Using private silent audio."
    ;;
*) fail "KBM_AUDIO must be desktop or silent." ;;
esac
if [[ $mode == check ]]; then
    echo "Hardware RT=$XS_HW_RT"
    echo "Command chunks=${XS_COMMAND_CHUNKS:-0} placement budget=$XS_VRAM_BUDGET_MB MiB"
    echo "DLSS-G=$XS_DLSSG present_sync=$XS_PRESENT_SYNC tess_mesh_1d=$XS_TESS_MESH_1D ambient=$XS_AMBIENT diagnostics=$diagnostics bindings=${VKD3D_REPORT_BINDINGS:-0} capture=$capture"
    "$run/build/wine" --version
    echo "Private build, prefix and audio ready. No title started."
    exit 0
fi
for dir in sc nv; do
    if [[ ! -d $run/$dir ]]; then
        stage=$(mktemp -d "$run/tmp/$dir.XXXXXXXX")
        if [[ -d $cache/$dir ]]; then cp -a --reflink=auto "$cache/$dir/." "$stage/"; fi
        mv -T "$stage" "$run/$dir"
    fi
done
ulimit -c 0
# Preserve headroom for the desktop, driver, and non-placed allocations.
if command -v nvidia-smi >/dev/null; then
    free=$(nvidia-smi --query-gpu=memory.free --format=csv,noheader,nounits)
    if [[ $free =~ ^[0-9]+$ ]]; then
        (( free > 5000 )) || fail "Insufficient free GPU memory."
        if (( free - 5000 < XS_VRAM_BUDGET_MB )); then export XS_VRAM_BUDGET_MB=$((free - 5000)); fi
    fi
fi
log=$run/title-$(date +%Y%m%d-%H%M%S).log
[[ ! -e $log ]] || log=$run/title-$(date +%Y%m%d-%H%M%S)-$$.log
echo "F6 toggles driving, F8 releases or restores controls. Log at $log"
cd "$run"
unit=gta6-kbm-$$
command=("$run/build/wine" "$title" -skipToIIS "$@")
if [[ $capture != off ]]; then
    mkdir -p "$run/captures"
    shot=$(mktemp -d "$run/captures/$(basename "$log" .log).XXXXXX")
    mkdir "$shot/corpus"
    export XS_DUMP_TARGETS=trigger XS_DUMP_DIR="Z:$shot" XS_DUMP_TRIGGER="Z:$shot/now"
    export WINE_GAMEINPUT_CAPTURE="$XS_DUMP_TRIGGER" XS_CAPTURE_PRESENT_ONLY=1 XS_CORPUS_DIR="Z:$shot/corpus"
    export WINEDEBUG="$WINEDEBUG,warn+d3d12_xs"
    if [[ $capture == replay ]]; then
        # RenderDoc changes driver pipeline keys. Keep its writes out of
        # the ordinary play cache, including on an interrupted capture.
        export __GL_SHADER_DISK_CACHE_PATH="$run/replay-nv"
        mkdir -p "$__GL_SHADER_DISK_CACHE_PATH"
        export VK_ADD_IMPLICIT_LAYER_PATH="$layer${VK_ADD_IMPLICIT_LAYER_PATH:+:$VK_ADD_IMPLICIT_LAYER_PATH}"
        export ENABLE_VULKAN_RENDERDOC_CAPTURE=1 XS_CAPTURE_LAYER="$rd"
        export RENDERDOC_TEMP="$shot" RENDERDOC_DEBUG_LOG_FILE="$shot/rd.log" RENDERDOC_CAPFILE="$shot/frame"
        export XS_HOLD_MAX_MS=180000
    fi
    echo "F7 capture ($capture) at $shot"
    ln -s "../../$(basename "$log")" "$shot/title.log"
    printf '%s\n' "$capture" >"$shot/mode"
    (cd "$run/build" && sha256sum "$dll" "${modules[@]}" "$backend" dlls/ntdll/ntdll.so) >"$shot/modules.sha256"
    if [[ $capture == replay ]]; then sha256sum "$rd" >>"$shot/modules.sha256"; fi
fi
if [[ $diagnostics != 0 ]]; then
    # Keep the identities of the selected build with the log, even after a
    # rebuild. These are hash inputs only. No shader or title data is copied.
    {
        printf 'XS_RUN start=%s scope=%s.scope queue=%s stride=%s dlssg=%s bindings=%s checkout=%s\n' \
            "$(date +%s)" "$unit" "$VKD3D_QUEUE_CHECKPOINTS" "$stride" "$XS_DLSSG" "$VKD3D_REPORT_BINDINGS" \
            "$(git -C "$root/work/wine" rev-parse HEAD 2>/dev/null || echo unknown)"
        if command -v nvidia-smi >/dev/null; then
            nvidia-smi --query-gpu=driver_version,pci.device_id --format=csv,noheader,nounits |
                awk -F', *' '{print "XS_RUN driver=" $1 " gpu=" $2}' || true
        fi
        for module in "$run/build"/dlls/{ntdll/{ntdll.so,x86_64-windows/ntdll.dll},d3d12_xs/x86_64-windows/d3d12_xs.dll,xg_xs/x86_64-windows/xg_xs.dll} "$run/build/$backend" "$run/build/$dll" "$run/build/$win32u"; do
            if hash=$(sha256sum "$module"); then
                printf 'XS_BINARY module=%s sha256=%s\n' "${module##*/}" "${hash%% *}"
            fi
        done
    } >"$log"
    nice -n 15 python3 -B "$reporter" "$log" --monitor "$unit.scope" &
    monitor_pid=$!
    # exec preserves the scope child's PID for correlation with kernel Xids.
    command=(/bin/bash -c 'printf "XS_RUN pid=%s\n" "$$"; exec "$@"' _ "${command[@]}")
else
    : >"$log"
fi
status=0
if [[ $capture != off ]]; then
    nice -n 15 python3 -B "$root/work/wine/tools/xs-replay/capture-index.py" "$shot" \
        --shader-dir "$XS_SHADER_CACHE_DIR" --follow "$$" 9>&- &
    index_pid=$!
fi
systemd-run --user --scope --expand-environment=no --unit="$unit" -p MemoryMax=44G -p MemorySwapMax=4G \
    "${command[@]}" >>"$log" 2>&1 || status=$?
if [[ $capture != off ]]; then
    touch "$shot/finished"
    wait "$index_pid" || echo "Capture indexing failed. Raw files retained at $shot." >&2
fi
if [[ $diagnostics != 0 ]]; then
    wait "$monitor_pid" || echo "Memory sampling ended early." >&2
    corpus_args=()
    if [[ $capture != off ]]; then
        corpus_args=(--manifest "$shot/corpus/manifest.jsonl")
    fi
    # A missing journal or partial log must never mask the game's exit code.
    nice -n 15 python3 -B "$reporter" "$log" --exit-code "$status" --journal \
        --shader-dir "$XS_SHADER_CACHE_DIR" "${corpus_args[@]}" --output "${log%.log}.fault.json" ||
        echo "Diagnostics incomplete. Original log at $log" >&2
fi
exit "$status"
