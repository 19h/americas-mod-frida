# Ground vehicles, part 2: blockers 4 and 6 (B-014..B-021)

Static analysis of `game_scarlett_master.exe` (IDA `6185f0b08931`, base `0x140000000`). Nothing here has been run. Evidence is in `mod/findings.md` under the tags in brackets. Where this file disagrees with `ground.md`, this file is newer.

## Status

| Item | Status | Answer |
|---|---|---|
| 4a drag law | Resolved | F = −m(C·v̂ + V·v + V2·\|v\|·v). V2 comes from HandlingBody `+0x0C` each frame [B-015] |
| 4b fSpeedLimiter reader | Not found | Probably unused. The live governor is `gb+0x88`/`+0x8C`, off by default [B-017] |
| 4c rev limiter | Resolved | `0x14519C830`. No change needed if gearing is scaled [B-018] |
| 4d `gb+0x74`, callability | Resolved | `gb+0x74` = 1/redline (rad/s). `0x140F61D30` takes one argument and is callable [B-019] |
| 4e `+0x4270`/`+0x4280` consumer | Resolved | None. Forces are applied as impulses inside each substep [B-020] |
| 6 handling ownership | Resolved | Shared per model, with copy-on-write clones for mod-kit overrides [B-014] |
| 1 archetype maxSpeed reader (bonus) | Resolved | `0x1451EE9B0`. The 150 m/s cap is real and applies to cars [B-021] |

## Recommended car change

The game already has a per-vehicle top-speed scaler with no clamp on the stored value [B-016]. It needs two writes per vehicle and no handling edits.

| # | Write | Where | Value for scale S | When |
|---|---|---|---|---|
| 1 | Top-speed percentage (float) | `sub_144DB7A10(handle) + 0x460` | `(S − 1) × 100`; 9900.0 for S = 100 | Every tick, before physics. Game calls can overwrite it with a value in [−99, 100]. |
| 2 | Archetype max speed (float) | `*(phInst + 8) + 0x64` | ≥ S × stock top speed, plus margin | On spawn, or every tick |

`handle` is `*(u32*)(vehicle + 0x9C)`. `sub_144DB7A10` returns 0 if the component is missing.

From write 1 the game itself does, each frame:

| Effect | Code | Result |
|---|---|---|
| Gearing | `0x1402C498A` → `0x1424E5910` | `gb+0x78 /= S`, `gb+0x7C = S` |
| Drag | `0x145314C80` | V2 ÷ S² |
| Engine torque | `0x140049AC0` → EngineSim `+0xBC` → `0x14519CFF0` | × S |

Wheel force (torque × S, ratio ÷ S) and quadratic drag at S × speed are both unchanged, so the balance point moves to S × speed.

Limits of this route:

- Acceleration is unchanged, so a car takes about S times as long to reach its new top speed.
- The linear (V) and constant (C) drag terms are not scaled, so the top speed lands somewhat below S × stock.
- `gb+0x84` updates at the next gear change. For an immediate effect, also set `gb+0x84 = gb+0x78 × ratios[gb+0xC4]` after the game has rescaled.
- The percentage also feeds other readers (`0x14028E6E0`, `0x142E4FC20`, `0x14163CDB0`, `0x14082B930`, `0x140C084A0`, `0x1438A04A0`) that were not analysed.

## If you edit handling instead

This affects every vehicle of the model, except vehicles holding a mod-kit clone of that type.

| Change | Field | Formula | Takes effect |
|---|---|---|---|
| Drag | HandlingBody (`b4e0f8b0`) `+0x0C` | ÷ S² | Next frame |
| Gearing | `gb+0x78`, `gb+0x84` | ÷ S | At once |
| Gearing via handling | transmission `+0x9C` × S (if `+0xD8` > 0, also `+0xD8` ÷ S), then `0x140F61D30(gb)`, then `gb+0x7C = 1.0f` | see left | After the call |
| Torque | HandlingEngine `+0x20` | × S | At engine init only; see B-004 for the baked fields |

Do not write archetype `+0x90` or component `+0x440`: both are overwritten every frame.

`gb = Vehicle_GetDrivetrainComponent_maybe(handle) + 0x10`. Signature: `void __fastcall Gearbox_ComputeFinalDrive_maybe(void *gb)`.

The speed remap is only identity above 134.112 m/s, so `+0x9C × S` gives exactly S × only when the original was above that [B-008].

## Handling ownership

```
qword_148FE66B8[]            global handling sets, one per handling entry
  set +0x18 objects[]        the real sub-handling objects
      ^  pointers copied by 0x1454D0800, objects are not
comp (per vehicle, 192 B)
  +0x10 embedded set         +0x28 objects[] (own array, shared objects)
  +0x58 -> shared set
  +0x60 u8, 1 = mod kit changed something
```

- Get a private copy: `obj = sub_140FAE400(typeHash, *(void**)(comp + 0x58), comp + 0x10)`. It clones on first use and returns the same clone after that.
- The engine frees clones in `0x1454CDBB0`, on destruction and on every mod-kit refresh. A mod must not free them, and must not cache the pointer across a refresh.
- Cached pointers do not follow a new clone: repoint gearbox `+0x08` and EngineSim `+0x10`.
- VehSim re-reads its handling component and HandlingDrive every frame (`0x1402C6290`).

## Force hook

Drop the `ground.md` option A (scaling VehSim `+0x4270`): nothing reads it. If a force hook is needed, use `0x145194B30(ctx, vec *linearImpulse, vec *angularImpulse)`. Every tyre and drag force passes through it. `ctx[0] == 0` means prediction, so leave those calls alone.

## Rev limiter

With `L = EngineSim[0xD0] × EngineSim[0x70]`:

- At `omega ≥ (1 − HandlingEngine[0x24]) × L`, throttle is cut to 0.
- At `omega > L`, engine torque is 0.
- Omega is then clamped to [0, L], unless HandlingDrive Flags (`+520`) bit 26 or SimCore byte `+117` is set.

`EngineSim+0xD0` is this multiplier (1.0, or 1.1 on boost input). `ground.md` calls it a torque multiplier, which is wrong.

## Still open

1. fSpeedLimiter (`+0xA4`) and fReverseSpeedLimiter (`+0xA8`): no reader found. B-017 lists what was eliminated. Integer-register reads and struct copies were not covered. The default is −1.0, and writing −1.0 is harmless.
2. Whether fragment vehicles' C/V damping template comes from HandlingBody `+0x50/+0x60` or from the fragment resource.
3. The unanalysed readers of `+0x460` listed above.
4. Runtime confirmation. First probe: write 9900.0 to `+0x460`, then check on the next frame that `gb+0x7C` = 100 and component `+0x440` fell by 10⁴.
