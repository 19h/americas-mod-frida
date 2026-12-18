# Foundations for a 100× vehicle-speed C mod (B-200..B-210)

This is a static analysis of `game_scarlett_master.exe` (IDA DB hash `6185f0b08931`, input sha256 `e95020b2…8993`), the offline decompile `ext/early_xmas/game_scarlett_master.exe.c`, the Wine tree `work/wine` (HEAD `54e6d51e568`) and existing run logs. Nothing was run. Tags in brackets are `mod/findings.md` entries. The constants are in `types/foundations.h`, which passes `gcc -fsyntax-only -std=c11 -Wall -Wextra -Wpedantic`.

Sibling slices: ground vehicles in `ground.md` [B-001..B-013], aircraft and boats in `air_sea.md` [B-100..B-110]. This document covers what both of them need: getting code into the process, ticking it at the right moment, finding and classifying vehicles, global physics and streaming limits, and refusing to run on the wrong build.

**All addresses are IDB VAs at 0x140000000. Under this Wine the exe is relocated on every launch, so always use `FND_VA(base, va)` [B-201].**

## 1. Code injection under Wine

### What loads from where [B-200]

| Module | Origin in the `+loaddll` trace (`runtime/live-try.fdpkr8z6/run_wineplayer26.log`) |
|---|---|
| `game_scarlett_master.exe` | native, title dir (relocated to `0x7FF6…`/`0x7FF7…`) |
| `amd_fidelityfx_loader_xbox.dll` (13 KB, 5 exports) | **native, title dir** |
| `Bink2Scarlett.dll`, `libHttpClient.GDK.dll`, `XboxBvhBuilder.dll` | native, title dir |
| `MSVCP140`, `VCRUNTIME140(_1)`, `concrt140` | builtin, although copies sit in the title dir |
| `xmem`, `d3d12_xs`, `chad`, `xg_xs`, `xapu`, `AcpHal`, `XCRDAPI`, `GameInput`, `WINHTTP`, `ws2_32`, `MFPlat`, `bcrypt`, … | Wine builtins (`work/wine/dlls/*`) |

### PE facts [B-200]

- DllCharacteristics `0x8160`: ASLR (DYNAMIC_BASE + HIGH_ENTROPY_VA) and NX. **CFG is not enabled.** The load-config check and dispatch pointers go to `_guard_check_icall_nop` and `_guard_dispatch_icall_nop`, and the function table is empty.
- There are 599,676 relocations. Wine's `assign_exe_map_address` puts the image at a random base in `0x7FF600000000..0x7FF800000000` [B-201].
- `.text` is R-X, `.rdata` R, `.data` RW (68 MB virtual).
- The two TLS callbacks are standard MSVC CRT code (dynamic TLS initialisation and destructors).
- No anti-tamper was found:
  - The exe imports no VirtualProtect or NtProtect/NtQueryVirtualMemory.
  - VirtualQueryEx is used only by the minidump writer.
  - No integrity or anti-tamper strings appear (ASCII scan).
  - One section walker (`0x141E0A320`) records the `.rdata` bounds, but only for pointer range tests.
  - Confidence is medium: an inlined `.text` hash would not be caught by these checks.

### Injection routes, ranked [B-201]

1. **Proxy `amd_fidelityfx_loader_xbox.dll` in a private copy of the title directory.**
   - Rename the original, forward its 5 exports, and start a worker thread from `DllMain`.
   - It is imported statically and already loaded native, and only the FSR path uses it.
   - `runtime/title_skip_startup/` holds symlinks into `game/`. Copy the directory and replace that one symlink; never write into `game/`.
2. **`WINEDLLOVERRIDES` plus a native proxy of a builtin** (e.g. `xapu=n,b`). This works, but the proxy must load the same-name Wine builtin by explicit path. Overrides by themselves cannot add a DLL to the process.
3. **Wine loader hook** (describe only; a production Wine change under AGENTS.md rules). An opt-in environment variable makes `ntdll` load a named DLL after static imports, or `LoadAppInitDlls` is implemented in `kernelbase`, where it is a stub today.

Code patches need `VirtualProtect(PAGE_EXECUTE_READWRITE)` on the page; Wine maps image sections copy-on-write. Keep patch stubs out of the `.text` tail padding (`0x145F40966..`), because the skip-startup copy has a 126-B cave there [B-208].

## 2. Per-frame hook [B-202]

Frame order for update type 2, from `triage/deep/main_loop.md` and L-017:

```
rage_Run 0x141D109B0 -> rage_AppFrame 0x144EACC80 -> *off_146845E20 (= sub_1400661E0 -> fsmMachine_Update(&g_CApp))
  ... CGame update type 2:
   6  CScene 0x1421C1D50 -> CScene_PhysicsStep_maybe 0x142671D70 -> [0x142671D8A] call CPhysics_Update 0x14390DF70   <- Hook B
  10a world task-graph KICK (vehicle nodes 97/161, level nodes 111/113 ...)
  10b streaming scene-graph kick 0x140CA3370 -> 300 m jump check [B-207]
  10c scripts
  12  WAIT world graph
  13  scene-graph join 0x140470A10
  (render sync, present)                                                                               <- Hook A runs around all of this
```

| | Hook A: whole-frame pointer swap | Hook B: physics call-site retarget |
|---|---|---|
| Site | `.data` `off_146845E20` | rel32 at `0x142671D8A` (`e8 e1 c1 29 01`), the only call of `CPhysics_Update` |
| Patch | `InterlockedCompareExchangePointer(slot, VA(0x1400661E0), mod_frame)` after static init has stored that default (file value `0x14221EF70`) | VirtualAlloc a stub within ±2 GB of the site, write `mov rax, wrapper; jmp rax`, rewrite rel32 |
| Code bytes changed | none | 4 |
| When it runs | between frames, main thread | exactly before and after the one physics step per frame, main thread |
| Use for | pool scans, archetype edits, streaming focus, low-frequency work | velocity and force scaling that must be integrated by the next step; read-back probes |

Rules:

- Do all physics and entity mutation on the main thread inside these two windows. The world graph is not running at Hook B; the streaming scene graph was joined at element 13 of the previous frame.
- Graph #2 (`qword_1498F6A00`) may still be busy at Hook A. This is unverified.
- Engine getters such as `Comp46_GetVelocity` `0x144E40A00` take the physics reader/writer lock themselves (`g_phGlobalRWLock_state_maybe` `0x14A95DEB8`, plus a per-collider lock) [B-205]. Do not take or emulate those locks, and do not call into the engine from the proxy's worker thread.
- Gate the tick on `g_CApp` (`0x1471273A0`) state, with current and next state both equal to 3 (RunGame).
- dt is `*(float*)VA(0x14ABBEF4C)`, clamped to ≤ 1/15 s.

## 3. Vehicles: enumeration and class [B-203, B-204]

- Pool: `*(fwBasePool**)VA(0x14ABBE8C8)`, with the E-008 layout.
  - A slot is live if `(usedMask & ~slotWord) == 0`.
  - Cross-check entity `+0x30 == 2` and `(u32 at +0x9C) & 0x1FFFF == idx`.
  - Store handles, not pointers.
  - `fnd_for_each_vehicle()` in the header implements this.
- **Class: `(int8_t)veh[0xFA]`.**
  - The ctor sets it to −1; `CVehicle_vfn48_CacheVehicleType` `0x140F3F590` copies it from archetype `+0x1DC`.
  - The archetype value comes from the `CVehicleTypeData.type` member (+560, parser enum `VehicleType`, `0x146D70CF8`).

| value | name | mod class |
|---|---|---|
| −1 | NONE | skip |
| 0 | CAR | ground |
| 1 | PLANE | air (also runs ground wheels [B-108]) |
| 2 | QUADBIKE | ground |
| 3 | DRAFT (plausible crack) | skip |
| 4 | ? | skip |
| 5 | HELI | air |
| 6 | BLIMP | air |
| 7 | BIKE | ground |
| 8 | BICYCLE | ground |
| 9 | BOAT | water |
| 10 | CANOE | water |
| 11 | ? (takes the water path) | water |
| 12 | TRAIN | skip (rail) |
| 13, 14 | ? | skip |

## 4. Global physics limits at 100× [B-206, B-210, siblings]

| Limit | Value / site | Effect at 100× | Mod action |
|---|---|---|---|
| Step count | 1 simulator step per frame, dt ≤ 1/15 s [X-003, L-011] | 200–400 m per step at 6,000 m/s | substep in the mod (several smaller velocity applications) or accept |
| Collision | discrete; no CCD/sweep code or names found; push-out ≤ 10 passes [X-003] | tunnelling through thin static geometry and other vehicles | line-probe ahead (Q-014 `0x1446D14A0`) and cap the multiplier when a hit is closer than v·dt |
| Linear / angular speed cap | phArchetypePhys `+0x64` = 150 m/s, `+0x68` = 2π, not loaded from data [B-105]; reader not located [B-210] | caps any vehicle above 150 m/s | raise both per vehicle archetype, then confirm with the Hook B read-back probe |
| Force cap | `Vehicle_ApplyForce` `0x1402C9260`: \|F\| ≤ 150·mass [B-103] | thrust capped at 15 g | hook it, or apply forces directly (`sub_14084F010`) |
| Ground substeps | VehSim ≤ 100 per frame, speed-independent [B-002] | wheel sampling tunnelling | raise the VehSim rate fields within the cap |
| World extents | none in `phLevel_Init`; positions sector-packed ±1,048,576 m [D-003] | none | none |
| Float precision | cell-local floats in 32 m sectors | none | none |
| Sleep thresholds | not located | unknown | open |

## 5. Streaming at speed [B-207, B-209]

- Each frame, element 10b compares the focus position against the last one. If the focus moved more than **300 m** (the shared constant `0x146159E20`, compared at `0x140CA346B`), it arms `g_StreamFocusJumpUntilFrame` (`0x147455B30`) to frame + 3.
- While that window is armed, the box streamer (`0x1422A2C90`) **skips MapData (imap) requests**. StaticBounds (collision) requests still run.
- Both request boxes are ±0.1 m at the focus. There is no velocity look-ahead in that path.
- A speed factor `max(1, min(1, |v|/40)·22)` is derived from the focus velocity into `0x1492DEF50+16`. Its consumers are unclassified, and it saturates at 40 m/s [B-209].
- Above roughly 9,000 m/s at 30 fps (4,500 m/s at the dt cap), the focus moves more than 300 m per frame, so imap streaming stays off for as long as the speed lasts.

| Can raise / change | Must accept |
|---|---|
| Patch `jbe` at `0x140CA3473` (`76 05` → `eb 05`) while active, restoring it for teleports | no prefetch along the velocity; the vehicle outruns imap and collision loads |
| Drive the focus yourself: `SetFocusPosAndVel` `0x14275FF60` to a point ≤ 300 m ahead [M-002] | collision exists only near the focus, so AI vehicles far from the player have no ground |
| Scale speed by streaming state (probe for static bounds ahead) | pop-in at high speed |
| Never write the shared `300.0` constant (≥ 12 readers) | camera lag and speed limits are only leads (reflected `MaxTranslationSpeed` in types `37c5e2f7` and `c8967734`) |

## 6. Build identity guard [B-208]

1. Read the in-memory PE header at `GetModuleHandleW(NULL)` and require:

   | Field | Value |
   |---|---|
   | TimeDateStamp | `0x6AF783D4` |
   | SizeOfImage | `0x0B06D000` |
   | CheckSum | `0x072AA97F` |
   | AddressOfEntryPoint | `0x56A1EC8` |
   | RSDS GUID at `VA(0x14678F5CC)` | `2a6912ba-eb4f-427f-4c4c-44205044422e` |

2. Before each patch or swap, compare the exact site bytes: `0x144EACC80` (27 B), `0x142671D8A` (5 B), `0x140CA346B` (10 B).
3. Classify the variant by the 4 bytes at `VA(0x1406AEDAE)`: `41 80 bc 24` = canonical, `e8 11 1c 89` = skip-startup copy.
4. File hashes are for documentation only: canonical `e95020b2…8993`, skip copy `88262e54…1090`. The mapped image is relocated, so it cannot be hashed against them.

## Open items

- The consumer of phArchetypePhys `+0x64`/`+0x68`: where the speed clamp is applied, and whether it reads the archetype or a collider copy [B-105, B-210].
- Sleep and deactivation thresholds, and any swept or CCD test inside `phSimulator_CollideJobs` `0x14444E0E0`.
- VehicleType values 4, 11, 13 and 14, and confirmation of the 3 = DRAFT crack.
- Whether graph #2 (`qword_1498F6A00`) is idle at Hook A.
- A streaming pre-request API to load imaps along the path (T-006), and the six readers of `0x1492DEF50`.
- Camera follow limits at speed, and world kill zones or out-of-map handling.
- None of this has been observed at runtime. The hooks, the VirtualProtect behaviour under Wine and the lock assumptions need a live check.

## Mod skeleton requirements

- [ ] Ship as a proxy `amd_fidelityfx_loader_xbox.dll` in a private copy of the title directory. Forward all 5 exports to the renamed original. Never write under `game/`.
- [ ] Compute `base = GetModuleHandleW(NULL)` and rebase every address with `FND_VA` (the image is relocated on every launch).
- [ ] Identity guard: check the PE header fields and RSDS GUID; `memcmp` every hook site before touching it; detect the skip-startup variant; refuse to run on any mismatch.
- [ ] From a worker thread, wait until `off_146845E20 == VA(0x1400661E0)`, then CAS in `mod_frame` (Hook A). Re-check it periodically and restore it on unload.
- [ ] Optionally retarget `call CPhysics_Update` at `0x142671D8A` through a near VirtualAlloc'd stub (Hook B). Do not use the `.text` tail padding.
- [ ] Tick only when the `g_CApp` current and next state are both 3, and only on the main thread inside Hook A or B. Never touch physics from the worker thread.
- [ ] Enumerate vehicles via the pool at `0x14ABBE8C8` with the live-slot, type-byte and handle checks. Store handles, not pointers.
- [ ] Classify by `veh[0xFA]`: ground {0,2,7,8}, air {1,5,6}, water {9,10,11}; skip everything else.
- [ ] Per vehicle model, raise phArchetypePhys `+0x64`/`+0x68` (150 m/s / 2π) and deal with the 150·mass force cap (B-103, B-105). The per-class handling changes come from `ground.md` and `air_sea.md`.
- [ ] Apply velocity scaling in Hook B `mod_post` or `mod_pre`. Probe ahead along velocity·dt for static bounds and limit the multiplier on a hit (tunnelling).
- [ ] Streaming: keep the focus step ≤ 300 m per frame (manage the focus, or patch the `jbe` while active and restore it on exit). Never write the shared 300.0 constant.
- [ ] Use VirtualProtect around every code patch and restore the original protection. Keep a revert path for every patch and swap.
- [ ] Before shipping, verify at runtime: one Hook A and B call per present, the archetype clamp read-back, focus re-arming at 100×, and `veh[0xFA]` values on known models.
