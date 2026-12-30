#!/usr/bin/env bash
# Called by play-kbm.sh --test. No hardware input, desktop socket or GPU.
set -euo pipefail
cd "$(dirname "$0")/.."
export K="$PWD/runtime/kbm-test" B="${KBM_TEST_BUILD:-$PWD/runtime/kbm-play/build}"
export TMPDIR="$K/tmp" TMP="$K/tmp" TEMP="$K/tmp"
mkdir -p -m 700 "$K"/{tmp,home,rt,cache,state,config,data}
if [[ ! -d $K/prefix ]]; then cp -a --reflink=auto runtime/traverse1211/prefix "$K/prefix"; fi
cc=(x86_64-w64-mingw32-gcc -O2 -Wall -Werror -Iwork/wine-build/include work/wine/tools/xs-replay/gameinput-kbm.c)
"${cc[@]}" -o "$K/kbm.exe" -luser32
"${cc[@]}" -shared -DMOCK_XINPUT -o "$K/xinput1_4.dll" -luser32
exec systemd-run --user --scope --quiet --unit="kbm-test-$$" \
    -p MemoryMax=2G -p MemorySwapMax=0 -p RuntimeMaxSec=45s -p TimeoutStopSec=3s \
    bwrap --unshare-pid --unshare-net --die-with-parent --ro-bind / / --bind "$K" "$K" \
    --bind-try /sys/kernel/security/apparmor/.access /sys/kernel/security/apparmor/.access \
    --dev /dev --proc /proc \
    --bind "$TMPDIR" /tmp --tmpfs /run/user -- /bin/bash -eu -c '
ulimit -c 0
unset WAYLAND_DISPLAY DISPLAY WAYLAND_SOCKET DBUS_SESSION_BUS_ADDRESS WINE_GAMEINPUT_INVERT_Y WINE_GAMEINPUT_MOUSE_SPEED
export XDG_RUNTIME_DIR="$K/rt" HOME="$K/home" XDG_CACHE_HOME="$K/cache" XDG_STATE_HOME="$K/state"
export XDG_CONFIG_HOME="$K/config" XDG_DATA_HOME="$K/data" WINEPREFIX="$K/prefix"
export GSETTINGS_BACKEND=memory NO_AT_BRIDGE=1 GNOME_DISABLE_CRASH_DIALOG=1 LIBGL_ALWAYS_SOFTWARE=1
export GALLIUM_DRIVER=llvmpipe LP_NUM_THREADS=2 MESA_SHADER_CACHE_DISABLE=true VK_DRIVER_FILES=/usr/share/vulkan/icd.d/lvp_icd.json
export WINEDEBUG=-all,+ginput,+loaddll WINEDLLOVERRIDES="gameinput=b;xinput1_4=n;winedbg.exe=d"
socket="kbm-$RANDOM"
dbus-run-session -- gnome-shell --wayland --no-x11 --headless --wayland-display="$socket" \
    --virtual-monitor=1024x768@60 >"$K/compositor.log" 2>&1 &
g=$!
for i in {1..80}; do
    if [[ -S "$K/rt/$socket" ]]; then break; fi
    kill -0 "$g" || { tail -25 "$K/compositor.log"; exit 1; }
    sleep .1
done
[[ -S "$K/rt/$socket" ]]
sleep 1
export WAYLAND_DISPLAY="$socket"
cd "$K"
for mode in on inverse off; do
    case "$mode" in
        on) export WINE_GAMEINPUT_KBM=1 ;;
        inverse) export WINE_GAMEINPUT_INVERT_Y=1 WINE_GAMEINPUT_MOUSE_SPEED=25 ;;
        off) unset WINE_GAMEINPUT_KBM WINE_GAMEINPUT_INVERT_Y ;;
    esac
    rc=0
    "$B/wine" "$K/kbm.exe" --isolated-desktop >"$K/$mode.log" 2>&1 || rc=$?
    grep -Ei "gameinput|ginput:|failed \(error|look |Unhandled|xinput1_4" "$K/$mode.log" | tail -15
    if (( rc )); then tail -7 "$K/$mode.log"; exit "$rc"; fi
done
"$B/server/wineserver" -w
'
