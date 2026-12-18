# Keyboard and mouse on Wine

From the workspace root, run `bash mod/play-kbm.sh`. This starts the local
outside-save profile on native Wayland. Exit any existing title session
first. The launcher leaves the controller profile and the title files alone.
It uses a private, persistent save under `runtime/kbm-play/prefix`, private
copies of the warm caches, the desktop's default audio output and a 44 GiB memory /
4 GiB swap scope. The first launch copies several GiB. Logs go to
`runtime/kbm-play/title-*.log`. Set `XS_DLSSG=1` for frame generation.

Set `KBM_AUDIO=silent` for the private null sink during unattended tests.

**F8** releases the pointer and pauses keyboard and mouse controls. Press it
again with the game focused to resume. **F6** switches between on-foot and
driving controls. Switch back manually when leaving the vehicle. The mapping
does not inspect player state.

| Input | Xbox control |
| --- | --- |
| WASD | Left stick, normalized diagonals. Hold G for reduced deflection |
| Mouse or IJKL | Right stick |
| Left / right mouse button | RT / LT. C / Z also work |
| Enter or Shift | A, including accept and sprint |
| Backspace or B | B, including cancel |
| Space, E or X | X |
| F or Y | Y, including vehicle entry and exit |
| Q / R or mouse buttons 4 / 5 | LB / RB |
| Ctrl / middle click or V | Left / right stick click |
| Arrow keys, wheel up / down | D-pad |
| M or Tab / Esc or P | View / Menu |
| F6 driving mode | W / S for RT / LT, A / D for steering, Space for RB |

The title reads GameInput gamepad and keyboard devices and has no live mouse
reader. See [the input analysis](triage/input/README.md). The opt-in mapper
uses foreground Raw Input and combines controls with pad 0. Stronger stick
vectors win, buttons combine and triggers retain physical analog values until
a mapped key overrides them. Other pad slots remain separate. The keyboard
device publishes no keys in this mode to avoid double input. Controller
prompts, camera acceleration, dead zones and turn limits still apply. Mouse
motion controls turn rate, so it cannot give pixel-for-pixel aiming.

Set `WINE_GAMEINPUT_MOUSE_SPEED` to an integer percentage from 1 to 1000
(default 100) and `WINE_GAMEINPUT_INVERT_Y=1` to reverse mouse Y. For example,

```bash
WINE_GAMEINPUT_MOUSE_SPEED=70 bash mod/play-kbm.sh
```

## Crash reports

The launcher defaults to `KBM_DIAGNOSTICS=2`. Wine keeps a bounded CPU
history of individual commands and marks GPU progress at list boundaries
and after every 16 commands. On device loss the report includes the next
group of possible commands and flags any missing history. Use
`VKD3D_CHECKPOINT_STRIDE=1` to mark each command on the GPU. This can
substantially increase frame times. Use `KBM_DIAGNOSTICS=1` for command-list
boundaries or `KBM_DIAGNOSTICS=0` for a normal timing run without launcher
diagnostics. Leave `XS_CHECKPOINTS` unset to use the queue markers.

Both diagnostic levels also record the driver's live and recently unmapped
address ranges when supported. This reserves about 29 MiB per Vulkan
instance and helps identify stale GPU addresses after a crash. Set
`VKD3D_REPORT_BINDINGS=0` to skip this history.

Both diagnostic levels sample the game scope into `title-*.memory.jsonl`
every two seconds and log live Vulkan allocations. The report compares
these counters with the kernel OOM snapshot when available.

After exit, look for `title-*.fault.json` beside the log. It includes
the first failure, recent frame and DLSS-G counters, driver and build
identities, kernel events, available buffer address matches and nearby
shader cache names. Keep the matching log. A marker narrows the search
but cannot prove which command failed. If the launcher itself dies,
run the following from the workspace root, substituting the log name.

```bash
python3 work/wine/tools/xs-replay/xs-fault-report.py runtime/kbm-play/title-RUN.log \
    --shader-dir runtime/kbm-play/sc --output runtime/kbm-play/recovered-RUN.fault.json
```

## Build and check

New profiles start from `runtime/traverse1211/armguardship`. The launcher
refreshes GameInput and installs the diagnostic wined3d build when missing.
The existing play profile has the primary checkout's graphics and memory
modules. Rebuild the input and diagnostic DLLs with the commands below.

```bash
mkdir -p runtime/kbm-build-tmp
export TMPDIR="$PWD/runtime/kbm-build-tmp" TMP="$PWD/runtime/kbm-build-tmp" TEMP="$PWD/runtime/kbm-build-tmp"
make -C work/wine-build -j4 dlls/gameinput/x86_64-windows/gameinput.dll dlls/wined3d/all
bash mod/play-kbm.sh --check
bash mod/play-kbm.sh --test
```

`--check` prepares the private build and prefix and checks the selected audio route without
starting the game. `--test` runs the GameInput entry-point test in a separate
software-only Wayland desktop with simulated input and a mock XInput device.
Logs are under `runtime/kbm-test`. The test DLL stays there. Neither mode
injects input into the desktop or a running game.

To use another launcher with the rebuilt Wine tree, set
`WINE_GAMEINPUT_KBM=1` and select Wine's builtin `gameinput`. Leave the
variable unset for ordinary GameInput behavior.
