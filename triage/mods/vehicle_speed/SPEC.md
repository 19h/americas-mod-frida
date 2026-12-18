# Hypothetical mod: 100× faster cars, aircraft and boats

This specification brings together the B-section of the ledger: B-001..B-013 (ground), B-100..B-110 (air and sea) and B-200..B-210 (foundations). Coordinator checks are in F-051..F-053.

Every address is an IDB virtual address (image base `0x140000000`) on DB `6185f0b08931` / executable sha256 `e95020b2…` (canonical) or `88262e54…` (skip-startup copy). **The process is relocated at load**, so rebase every address (§2).

Everything below comes from static analysis. Nothing has been run. Items marked **BLOCKER** must be resolved before a working mod can be written. The C skeleton is `src/vspeed100.c` with `src/vspeed100.def`. It compiles as a syntax check and leaves every blocker as an inert, clearly marked stub.

> **Update, later on 2026-12-11.** All eight blockers have been investigated (F-055, F-056, B-014..B-021, B-111..B-118). Section 5 gives the answers. Where they conflict with the tables in sections 1 to 4, **section 5 and `src/vspeed100.c` win**. See also [ground_2.md](ground_2.md) and [air_sea_2.md](air_sea_2.md).

Detail lives in [ground.md](ground.md), [air_sea.md](air_sea.md) and [foundations.md](foundations.md), and in the headers under `types/`.

---

## 1. Physics of the request, and the feasibility verdict

**Units.**
- Displacement per frame: v·dt. The game runs at 30 fps with dt capped at 1/15 s (Y-001; frame rate in `../../perf/uncap_surface.md`).

**Example speeds.**

| Class | Stock speed | At 100× | Per 30 fps frame |
|---|---|---|---|
| Car | ≈ 60 m/s | 6,000 m/s | 200 m |
| Plane | ≈ 150 m/s | 15,000 m/s | 500 m |

**Force scaling.**
- If drag grows with v², the propulsive force must grow ×10⁴ to hold a 100× terminal speed.
- Otherwise drag must be cut ÷10⁴, or both changed partly.

**Hard walls found in the engine:**

| # | Wall | Value | Source | Verdict |
|---|---|---|---|---|
| W1 | Archetype linear speed cap `phArchetype+0x64` | 150 m/s default; never loaded from data | B-105 | Must raise. **BLOCKER**: the enforcing code is not located, so it is unknown whether raising the field is enough. |
| W2 | Vehicle force clamp `0x1402C9260` | ‖F‖ ≥ 150·max(1, m) is rescaled | B-103, F-052 | Must bypass for helicopters and the other 10 callers. Must keep the vehicle (type-2) branch. |
| W3 | Discrete collision, no CCD | — | B-206 | 200–500 m per step tunnels through everything thin. Needs a probe-ahead limiter. |
| W4 | Imap streaming suspended when the focus moves > 300 m in one frame | `0x146159E20` = 300.0, `jbe` at `0x140CA3473` | B-207, F-053 | Planes at 100× exceed 300 m/frame. Patch the `jbe` while active, or keep the focus step ≤ 300 m. |
| W5 | No streaming look-ahead; collision streams only near the focus | — | B-207, B-209 | Ground vehicles at 6 km/s outrun map collision and **fall through the world**. |
| W6 | Ground vehicles run ≤ 100 substeps per frame, independent of speed | — | B-002 | Wheel raycasts tunnel. |
| W7 | Boat buoyancy is sampled once per frame | — | B-109 | Aliasing makes boats launch. Needs substeps. |

**Verdict.**
- **Aircraft (W1, W2, W4):** most achievable. There is no ground contact, and W4 has a known one-instruction workaround.
- **Boats:** need a buoyancy substep loop.
- **Ground vehicles:** cannot sustain 100× top speed on real roads, because W5 is a property of the streaming design. A practical mod scales acceleration and top speed but adds a governor:
  - the limit is the distance to the edge of loaded collision, or the probe-ahead hit;
  - a "100× when the road ahead is clear" mode is the honest target.

---

## 2. Foundations (class-independent)

| Need | How | Ref | Confidence |
|---|---|---|---|
| Load code | Proxy `amd_fidelityfx_loader_xbox.dll` (13 KB, 5 exports: `ffxConfigure`, `ffxCreateContext`, `ffxDestroyContext`, `ffxDispatch`, `ffxQuery`). Place it in a **private copy** of `runtime/title_skip_startup/`; there it is a symlink to `game/`. Replace the symlink only in the copy, rename the original to `amd_fidelityfx_loader_xbox_orig.dll`, and forward the exports. | B-200 | high |
| Rebase | `base = GetModuleHandleW(NULL)`; `va = base + (idb_va − 0x140000000)`. DYNAMIC_BASE and HIGH_ENTROPY_VA are set, and the base differs per run. | B-201, F-053 | high |
| Identity guard | TimeDateStamp `0x6AF783D4`, SizeOfImage `0x0B06D000`, CheckSum `0x072AA97F`, entry RVA `0x56A1EC8`, RSDS GUID at `0x14678F5CC`. Variant probe at `0x1406AEDAE`: `41 80 BC 24` = canonical, `E8 11 1C 89` = skip-startup. `memcmp` every hook site. | B-208, F-053 | high |
| CFG / anti-tamper | GUARD_CF clear and GuardFlags 0, so indirect-call detours are allowed. No code self-hash was found. | B-200, F-053 | high / medium |
| Tick hook (A) | `off_146845E20` is a writable function pointer called by `rage_AppFrame` `0x144EACC80` on the main thread between frames. Wait until it equals `sub_1400661E0` (after static init), then compare-and-swap in the mod, chaining the original. | B-202 | high (pointer), medium (whether the second task graph is idle) |
| Physics hook (B) | The single `call CPhysics_Update` at `0x142671D8A` (`E8 E1 C1 29 01` → `0x14390DF70`). Retarget its rel32 to a stub within ±2 GB (VirtualAlloc near the image). Do not use `.text` padding. | B-202, F-053 | high |
| Gate | Only tick when `g_CApp` `0x1471273A0` state cur (+16) and next (+18) are both 3. Main thread only. | B-202 | high |
| Physics lock | The engine getters take the reader/writer lock `0x14A95DEB8` themselves. Writes are only safe in Hook A, or just before or after `CPhysics_Update` in Hook B. | B-205, physics.md §4 | medium |
| Enumerate vehicles | `fwBasePool* = *(0x14ABBE8C8)`. A slot is live when `(usedMask & ~slotWord) == 0`; also check entity `+0x30 == 2` and handle `+0x9C` index == slot. Keep handles, not pointers, across frames. | B-203, E-008/E-009 | high |
| Player vehicle | `ped = *(0x14AB56E38)`; `tu = Ped_GetTransportUserComponent(ped+0x9C)` `0x144DD7540`; if `tu+0x10 & 0x20`, `veh = *(tu+0x898)`. | D-010, vehicles.md §2 | high |
| Class | `int8 veh+0xFA` = `VehicleType` (from archetype `+0x1DC`). Values are verified in the PE table: −1 NONE, 0 CAR, 1 PLANE, 2 QUADBIKE, 3 DRAFT, 5 HELI, 6 BLIMP, 7 BIKE, 8 BICYCLE, 9 BOAT, 10 CANOE, 12 TRAIN. Values 4, 11, 13 and 14 are unnamed; 11 takes the water path. | B-203, B-210, F-053 | high |
| Protection | VirtualProtect around every code-byte write; restore protection; keep originals for revert. | B-200 | medium (Wine behaviour not run) |

---

## 3. What to change, by class

`×k` means multiply by k. **S = 100** is the speed factor; D is the drag-law exponent: 1 for linear drag, 2 for v² drag. When it is not yet pinned, assume D = 2.

### 3.1 Shared (all classes)

| Site | Original | New | Ref | Status |
|---|---|---|---|---|
| phArchetype `+0x64` max linear speed | 150 m/s | ≥ S × class top speed (e.g. 2.0e4) | B-105 | **BLOCKER**: the reader is not found, and phInst `+0x08` → archetype is assumed (foundations.h). The field may be shared per model. |
| phArchetype `+0x68` max angular speed | 2π rad/s | leave | B-105 | — |
| Force clamp `0x1402C9260` | 150·max(1, m) | Detour: for a mod-owned vehicle, take the unclamped path and keep the `+48 == 2` → `sub_1402C9390(sub_144DB7A10(h))` branch | B-103, F-052 | **BLOCKER**: the force argument for `sub_1402C9390` is not recovered. Patching just the compare is the simpler alternative, but the compare bytes are not yet extracted. |
| Streaming `jbe` at `0x140CA3473` | `76 05` | `EB 05` while the mod is active and v·dt > 300 m. Restore it on teleport or mod-off. Never write the shared 300.0f constant. | B-207, F-053 | ready |
| Tunnelling governor | none | Each frame, line-probe from the position along v·dt using `sub_1446D14A0` (Q-014). On a hit, clamp the target speed to the hit distance ÷ dt. | B-206, Q-014 | Probe API known; its threading in Hook A is not verified. |

### 3.2 Ground: CAR, QUADBIKE, BIKE, BICYCLE

| Site | Original | New | Ref | Status |
|---|---|---|---|---|
| Transmission `+0x9C` fGearboxMaxSpeed (type `6fdd2f18`, stub `0x146C3E460`) | per model, m/s | ×S | B-007, B-008 | ready |
| Baked final drive, gearbox `+0x78` and `+0x84` | computed at init | ÷S, or re-run `Gearbox_ComputeFinalDrive_maybe` `0x140F61D30` on the gearbox | B-008 | Re-run signature not confirmed; direct write is the fallback. |
| Transmission `+0xD8` fFinalDriveRatio | ≤ 0 = derived | if > 0: ÷S | B-008 | ready |
| HandlingEngine `+0x20` fEngineTorqueMultiplier, plus baked EngineSim `+0x78/+0x7C` | per model | ×S·S^(D−1), i.e. ×10⁴ for v² drag. The first S makes up for the ÷S ratio. | B-004 | Traction-limited: past the tyre friction limit, extra torque only becomes wheelspin. |
| Aero drag, HandlingBody `+0x0C` (suspected) | per model | ÷S^D | B-013 | **BLOCKER**: the law and the reader are not pinned. |
| fSpeedLimiter `+0xA4` / reverse `+0xA8` | per model | 0 or ≥ the new top speed | B-007 | **BLOCKER**: no reader found; the effect is unknown. |
| Brake blend HandlingDrive `+232` / `+236` / `+240` | per model | ×S² / ×S / ×S | B-010 | ready (medium confidence) |
| Substep rate VehSim `+0x64` / `+0x68` (Hz) | from constructor `0x141666700` | raise toward the 100 cap | B-002 | CPU cost; this only reduces W6. |
| Top-speed percentage, component `+1120` | 0 | leave (clamped at +100 %) | B-009 | — |

**Handling ownership.**
- The simulation holds pointers into the handling component.
- Some values are copied at init, so after a handling edit the mod must also rewrite the copies in already-spawned vehicles.
- Whether handling is shared per model is **open** (B-011). The mod must therefore apply each edit once per (model, field) and remember the originals for restore.

### 3.3 Aircraft: PLANE, HELI, BLIMP

| Site | Original | New | Ref | Status |
|---|---|---|---|---|
| Flight-model component (slot 20, accessor `0x145057780`) `+32` thrust | copied from flying-handling `+0` at FM init `0x1415AA770` | ×S^D | B-101 | Write after FM init. W2 must be removed first. |
| FM `+84` thrust fall-off with speed | from flying `+4` | ÷S | B-104 | ready (medium) |
| FM `+176` / `+192` / `+208` resistance c0 / c1 / c2 | from `sub_1415AB2F0` | c1 ÷S, c2 ÷S² | B-104 | Source not traced (medium). |
| FM `+40` gear-down drag | from flying `+56` | leave (gear up at speed) | B-101 | — |
| Plane (kind 1) force site | — | — | B-110 | **BLOCKER**: not located. The helicopter path is `0x1402C8430` → `0x1402C8C70` / `0x1438E5D50`. |

### 3.4 Water: BOAT, CANOE, 11

| Site | Original | New | Ref | Status |
|---|---|---|---|---|
| Boat handling (`8e179807`) `+348` fImpellerForceMult | per model | ×S^D | B-106 | **BLOCKER**: reader not located; the name is a crack. |
| Boat handling `+264` fRudderForce | per model | ×1..10 | B-106 | Same blocker. |
| Hull resistance (`7998e78d`) `+16` vecMoveResistance | per model | ÷S^D | B-106 | Law not verified. |
| Buoyancy pass `0x1402CBB80` → forces `0x1402CF8B0` | once per frame | Run it N = ⌈v·dt / 1 m⌉ times with dt/N (detour around the pass) | B-107, B-109 | High risk; the arguments of the pass are not documented. |
| Submarine-like (`75149623`) `+52` fDiveSpeed, `+32/+36` MoveRes | per model | ×S, ÷S^D | B-106 | Consumer unknown; which VehicleType uses it is unknown. |

Boats are not affected by the W2 clamp: they apply force through `0x14084F010` directly (B-107).

---

## 4. Lifecycle the mod must implement

1. **DllMain** (in the proxy): load the original DLL and forward its exports. Start one worker thread and do nothing else. No game calls under the loader lock.
2. **Worker:**
   - run the identity guard;
   - wait for `off_146845E20 == VA(0x1400661E0)`;
   - CAS-install Hook A;
   - optionally install Hook B and the force-clamp detour after their byte checks.

   Any mismatch → stay inert and log.
3. **Hook A (each frame, main thread, state 3):**
   1. Find the player vehicle and its class.
   2. On a new vehicle handle: snapshot its originals and apply the class table (§3).
   3. On leaving or despawning: restore the snapshot.
   4. Update the streaming `jbe` state from the predicted v·dt.
   5. Run the tunnelling governor.
4. **Hook B (around `CPhysics_Update`):** a buoyancy substep or any velocity-level action would go here. This is a stub until a velocity writer is found; the rigid-body SetVelocity is not pinned (physics.md §3.5).
5. **Unload:**
   - restore every patched byte and every swapped pointer (CAS back);
   - restore all handling and archetype snapshots;
   - free the stub page.

**Scope.** The mod applies to the player's vehicle only. AI vehicles would overshoot their paths (B-108), and shared per-model handling would leak into traffic. Restore on exit.

---

## 5. Blockers: answers

| # | Question | Answer | What the mod does | Confidence |
|---|---|---|---|---|
| 1 | What enforces 150 m/s? | Helper `0x1451EE9B0` gets the limit from archetype vtable `+0x80` (returns `+0x64`); the collider step and impulses rescale velocity to it | Raise archetype `+0x64` | high |
| 2 | Way around the force cap | The rescale in `0x1402C9260` is reached only by `jnb` at `0x1402C92C4` | `73 3E` → `90 90` while needed | high |
| 3 | Where plane forces are applied | Vtable `0x1465121D0` slot 126 → `0x1456AE7C0` → `0x1456AF710` → thrust `0x1438E569D`, lift `0x1438E5B4C` (clamped); drag is archetype damping set by `0x1456B04D0` | Wrap slot 126 and scale `+0x80` ÷S, `+0x90` ÷S²; FM+116 ÷S; lift scaled by airspeed. Thrust stays stock, so the force cap does not matter | high for the path, medium for the resulting speed |
| 4 | Car drag and speed limiter | Drag is `F = −m(C·v̂ + V·v + V2·\|v\|·v)`, applied per substep at `0x145560300`. No reader of fSpeedLimiter was found, so it looks unused; the live governor is `0x14519E150`, non-limiting by default | Write `(S−1)·100` to vehicle physics component `+0x460`; the game scales gearing, drag and torque | high for drag, medium for "unused" |
| 5 | Boat propulsion | Propeller `0x1424E60F0`, applied at `0x140D33811`; boat handling `+32` is design speed, `+52` slip, `+56` load; net force at `0x1402D0654`. Velocity is zeroed at ≥ 500 m/s per axis | `+32` ×S, `+52` ×S, `+56` ÷S³; patch `0x1402D023F` `74 05` → `EB 05` | high for the code, medium for the result |
| 6 | Handling shared per model? | Yes: `0x1454D0800` copies pointers. Only mod-kit overrides get private clones | Cars and planes need no handling edit. Boat edits affect every boat sharing that handling, and are restored on exit | high |
| 7 | Set velocity | Collider = `*(phInst+0x20)`, vtable `+0x38` | Used by the ground-speed governor | high |
| 8 | Second task graph at Hook A | Joined by `sub_1407B5A80` in `CGame_Update`, before Hook A | Nothing needed | medium |

Boat buoyancy already substeps at 120 Hz (B-117), so wall W7 and its substep loop no longer apply.

### 5.1 Original blocker list (superseded)

| # | Blocker | Why it matters | Cheapest resolution |
|---|---|---|---|
| 1 | Reader of phArchetype `+0x64`; confirm phInst `+0x08` → this archetype | W1 holds every class at 150 m/s | Static: xrefs of `[reg+64h]` in the collider integrate path. Runtime: a write breakpoint is not possible because the field is read-only, so read-watch it. |
| 2 | Force argument of `sub_1402C9390`, or the compare bytes in `0x1402C9260` | W2 bypass | Disassemble `0x1402C9260` fully. |
| 3 | Plane force site | Aircraft scaling | Trace `sub_1402C4480` / `sub_14518F3B0` to a collider force call. |
| 4 | Car drag law and site; fSpeedLimiter reader | Ground top speed | Readers of HandlingBody `+0x0C` and transmission `+0xA4`. |
| 5 | Boat impeller and rudder readers; buoyancy pass arguments | Boats | Readers of boat handling `+348` / `+264`. |
| 6 | Handling shared per model? | Edit or restore scope | Compare handling object pointers of two spawned vehicles of one model (runtime) or trace the allocator. |
| 7 | Rigid-body velocity setter / collider velocity offset | Direct speed control, governor | Decompile `Comp46_GetVelocity` `0x144E40A00` (about 11 KB) to the collider field it reads. |
| 8 | Second task graph idle at Hook A | Thread safety | Runtime probe, or trace `qword_1498F6A00` kick/wait. |

---

## 6. Verification plan (needs explicit approval: each step is a title run)

1. Inert load: the proxy loads, the guard passes, Hook A fires once per present, and the game is unaffected (frame-time A/B).
2. Read-only telemetry: log player vehicle class, speed (`Entity_GetVelocityByHandle` `0x143195630`), archetype `+0x64`, and FM `+32`.
3. Aircraft first: raise W1 and remove W2 for the player helicopter only. Confirm speed passes 150 m/s and that the streaming `jbe` patch keeps the map loading.
4. Boats: add buoyancy substeps, then scale propulsion.
5. Ground: apply the gearing and torque changes with the governor on. Measure where W5 causes fall-through.

Throughout: run memory-capped on native Wayland in a private prefix and title copy (AGENTS.md §7), record Xids, and never touch `game/`.
