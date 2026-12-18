# vspeed100

A DLL that makes the player's car, plane or boat up to 100× faster in `game_scarlett_master.exe`. It applies itself when loaded.

**It has not been run in the game yet.** The tests only check it against the executable on disk.

## Build

```bash
cmake --preset release
cmake --build --preset release
ctest --preset release
```

Needs MinGW-w64 GCC with C++23, CMake 3.28+ and Ninja. The tests also need the workspace's Wine build. They map the game executable without executing it, and use `runtime/prefix_tools`.

For a different multiplier: `cmake --preset release -DVSPEED_FACTOR=10`.

| Output | Use |
|---|---|
| `build/vspeed100.dll` | Load it into the game with any injector |
| `build/proxy/amd_fidelityfx_loader_xbox.dll` | The same code, standing in for a DLL the game loads by itself |

## Load it without an injector

Run from the workspace root. This uses a private copy of the title folder; never change `game/`.

```bash
cp -a runtime/title_skip_startup runtime/title_vspeed
cd runtime/title_vspeed
mv amd_fidelityfx_loader_xbox.dll amd_fidelityfx_loader_xbox_orig.dll
cp ../../mod/vspeed100/build/proxy/amd_fidelityfx_loader_xbox.dll .
```

Then launch `runtime/title_vspeed/game_scarlett_master.exe` the usual way. To remove the mod, delete that folder.

The DLL writes `vspeed100.log` beside itself. Look for `installed`, then one line per vehicle entered.

## What it does

| Vehicle | Change |
|---|---|
| Car, bike | Sets the game's own top-speed percentage. Held to 100 m per frame so it stays on loaded map. |
| Plane | Cuts drag and thrust fall-off, and stops lift growing with speed |
| Boat | Raises design speed, and removes the rule that zeroes a boat at 500 m/s |
| Helicopter | Lifts the speed and force limits only, so it will not be much faster |

Every vehicle also has its 150 m/s physics limit raised.

Only the player's vehicle is changed, and it is put back on exit. The exception is boats: handling is shared, so other boats using the same handling change too. If a boat despawns while you are in it, that edit stays until its data is reloaded.

It does nothing in any other process, or if the executable is not the analysed build.

## Known limits

- Acceleration stays close to normal, so reaching top speed takes a long time.
- Nothing stops fast vehicles passing through thin walls.
- Map streaming may not keep up.

Evidence for every address is in `../findings.md`, section B and F-051 to F-057.
