# Ground vehicles: speed path and limits (B-001..B-013)

These notes are a static analysis of `game_scarlett_master.exe`. The IDA DB hash is `6185f0b08931`, and the offline decompile is `ext/early_xmas/game_scarlett_master.exe.c`. Nothing has been verified at runtime. Ledger tags in brackets refer to `mod/findings.md`.

## 1. Propulsion path, per physics substep

```
CVehiclePhysicsComponent vtbl 0x1465431D0 slot 8  sub_14518C6D0
  -> sub_14518C6F0 (gathers Control/Wheel/Engine/Drivetrain/Handling)
     -> sub_1402C47A0 -> sub_143CF4550 -> sub_1406AD5E0 (VehSim frame setup, dt at +0x4350)   [B-012]
VehSim vtbl 0x1461FA1C0 slot 3 sub_1451332F0  Update(dt)                                       [B-001]
  n = sub_1451351E0(min,max,dt)  (1..100 substeps, speed-independent)                          [B-002]
  per substep sub_145EB4010 -> sub_14026F7A0:                                                   [B-003]
     gearbox  sub_14519B420 (shift sub_14519B080, clutch sub_14519D530)
     brakes   sub_145192470 (HandlingDrive +232..+248)                                         [B-010]
     tyres    sub_145380D60 (contact / combined slip)
     engine   sub_145198890 -> omega integrate sub_1451994F0 (no max clamp)                    [B-005]
     stabiliser clamp sub_145193BD0 (|0.25| / |1.0|)
  forces summed at VehSim+0x4270 / +0x4280, consumer not pinned
Engine component (slot 18) per frame: sub_140049600 -> sub_140049AC0 writes throttle +0xBC,
  torque mult +0xD0 (1.0 / 1.1) on each EngineSim record                                       [B-006]
```

Wheel torque is roughly the engine torque from curve × `fEngineTorqueMultiplier` × `+0xD0`, times the total ratio `gb+0x84` (= finalDrive × gearRatio), with clutch coupling from `sub_145199630`/`sub_1451996E0` applied on top.

## 2. Limits found

| Limit | Site | Offset / source | Scaling at 100× |
|---|---|---|---|
| Gearing top speed | `sub_140F61F40` / `sub_140F61D30` | transmission `+0x9C` fGearboxMaxSpeed (m/s), `+0xD8` fFinalDriveRatio; result `gb+0x78`, `gb+0x84` | Top speed ∝ 1/finalDrive. Raising the speed ×100 cuts wheel torque ÷100 [B-008] |
| Speed remap curve | `sub_1453816E0`, tables `0x1461F7AE0`/`0x1461F7B00` | 0..134.112 m/s mapped down (100→90 mph etc.), identity above 134.112 | Irrelevant above 300 mph [B-008] |
| Redline / idle omega | EngineSim `+0x70` / `+0x74`, baked from the torque curve at init `sub_1453B9CE0` | rad/s | Unchanged if only gearing and torque are scaled [B-004] |
| Rev ceiling | none in `sub_1451994F0` (floor only) | n/a | Limiter cut site is open [B-005] |
| Top-speed % modifier | `comp+1120` via `sub_143D52950` | clamp [−99, +100] % | At most 2× [B-009] |
| fSpeedLimiter / fReverseSpeedLimiter | transmission `+0xA4` / `+0xA8` | consumer not found | Set to 0 or a huge value once found [B-007, B-013] |
| Brake speed blend | HandlingDrive `+232` (speed²), `+236/+240` | handling | ×10⁴ / ×100 [B-010] |
| Aero drag, rolling resistance | not located | HandlingBody `+0x0C` suspected | Assume ∝ v²: ×10⁴ force at 100× v [B-013] |
| Substep budget | `sub_1451351E0` cap 100; VehSim `+0x64/+0x68` Hz | per frame | Displacement per substep ×100 [B-002] |

## 3. Handling ownership

Sims hold pointers into the vehicle's handling component, not copies. Values derived from them are baked at init:

- EngineSim `+0x70..+0x80`, from the torque curve.
- Gearbox `+0x78/+0x84`, from the final drive.

The handling component's objects may be shared across all vehicles of a model; this is unverified (vehicles.md Q5). [B-011]

## 4. Direct control

- VehSim recomputes tyre forces from body velocity every substep. Tyre slip opposes any velocity that the wheels do not support, so a pre-step velocity write gets braked back toward wheel speed.
- Option A: wrap VehSim slot 3 (`0x1461FA1D8`) and scale `+0x4270` (force) after it returns. Medium confidence; confirm the consumer first.
- Option B: multiply the rigid-body linear velocity after the physics world step. This needs the B-2xx foundations hook. Low confidence for ground vehicles because of tyre fighting.
- Option C, recommended: scale the handling (torque ×100², gearing) and neutralise drag and limiters. This keeps the sim self-consistent, but only if drag and the integrator remain stable. [B-012]

## 5. Side effects at 100×

- At 100 substeps per frame, a car at 6000 m/s moves about 2 m per substep at 30 fps. Suspension raycasts and contacts will tunnel through thin geometry. [B-002]
- The stabiliser clamp `sub_145193BD0` saturates. [B-003]
- Brake thresholds are tuned in m/s. [B-010]
- Collision damage scaling: see C-005. Impact energy ∝ v², i.e. ×10⁴. Not traced here.
- Audio, VFX and RPM read-outs use omega. With gearing scaled, RPM stays in range. Native `0x89CE005B` reads `rec+0x34`. [B-005]

## 6. What a 100× mod must change for ground vehicles

| Site | Address / offset | Original value / source | New value or formula | Risk |
|---|---|---|---|---|
| Gearing top speed | transmission sub-handling `+0x9C` fGearboxMaxSpeed (stub `qword_146C3E460`, default `qword_1492E3330`) | per-model handling (m/s) | ×100, then re-run `sub_140F61D30(gb)` or write `gb+0x78`/`gb+0x84` ÷100 | Medium: baked at init [B-008] |
| Final drive override | transmission `+0xD8` fFinalDriveRatio | per-model, ≤0 means derived | if >0: ÷100 | Medium [B-008] |
| Engine torque | HandlingEngine `+0x20` fEngineTorqueMultiplier; baked into EngineSim `+0x78/+0x7C` | per-model | ×100 (compensates the ÷100 ratio) ×100 (to beat v² drag) = ×10⁴; also write EngineSim `+0x78/+0x7C` | High: tyre friction limits traction regardless, so extra torque becomes wheelspin [B-004] |
| Per-frame torque mult | EngineSim `+0xD0` | 1.0 / 1.1 written each frame by `sub_140049AC0` | do not touch; scale elsewhere | Low [B-006] |
| Speed limiter | transmission `+0xA4` fSpeedLimiter, `+0xA8` fReverseSpeedLimiter | per-model | 0 or ≥ the new top speed once the consumer is confirmed | Unknown [B-007, B-013] |
| Top-speed % modifier | component (`sub_144DB7A10`) `+1120` | 0 / script | leave; capped at +100 % | Low [B-009] |
| Brake speed blend | HandlingDrive `+232` (×10⁴), `+236/+240` (×100) | per-model | as stated | Medium [B-010] |
| Aero drag | HandlingBody `+0x0C` (suspected) | per-model | ÷10⁴ if ∝ v² | Unknown: law not pinned [B-013] |
| Substep rate | VehSim `+0x64` / `+0x68` (Hz) | set in ctor `sub_141666700` | raise toward the 100-substep cap | CPU cost; still tunnels [B-002] |
| Alternative force hook | VehSim vtbl slot 3 `0x1461FA1D8` → `sub_1451332F0`; summed force `+0x4270` | per frame | scale after the call | Consumer unconfirmed [B-012] |

## Open items

1. Pin the reader of transmission `+0xA4`/`+0xA8` (fSpeedLimiter).
2. Pin the aero drag and rolling resistance law and its site (HandlingBody `+0x0C`).
3. Find the consumer of VehSim `+0x4270`/`+0x4280`, and where linear velocity is written to the rigid body.
4. Locate the rev-limiter cut. Determine the meaning of `gb+0x74` (init arg of `sub_140F61350`).
5. Determine handling-object sharing per model (vehicles.md Q5).
6. Trace the consumer of `comp+1120` and the native hash for `sub_144A8C3B0`.
