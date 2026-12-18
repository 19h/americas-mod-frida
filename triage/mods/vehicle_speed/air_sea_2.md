# Planes and boats: force paths, speed knobs, buoyancy pass

This closes blockers 3 and 5 of `SPEC.md`. Ledger: B-111..B-118, agent B-airsea2, 2026-12-11. It corrects parts of `air_sea.md`; where they differ, use this file.

Provenance: IDA DB `6185f0b08931`, static analysis only. Nothing was run. Formulas come from decompiles, with disassembly where Hex-Rays dropped xmm arguments. Struct offsets on the handling types are from B-100 and B-106; names marked (crack) are jcrack guesses.

Notation: `FM` = flight-model component (accessor `0x145057780`). The flight functions receive `rcx = FM+32`, so their internal offsets are 32 lower than component offsets. All FM offsets below are component offsets. `PC` = vehicle physics component (accessor `0x144DB7A10`). `S` = speed multiplier.

## 1. Planes (blocker 3: resolved)

### 1.1 Call path

```
VehPhysComp_Update 0x14518C6F0
  0x14518C961  call [vtable+0x3F0]            slot 126; plane vtable 0x1465121D0
    Plane_ProcessFlight 0x1456AE7C0(veh, dt)
      0x1456B04D0   sets linear and angular damping on the archetype   <- drag
      0x1456AF710   flight step
         FM+484 <= 0 : 0x1438E5300   simple model
         FM+484 >  0 : 0x1402C8C70   surface/thruster model (shared with helicopters)
           -> Vehicle_ApplyForceClamped 0x1402C9260     150*max(1,mass) clamp, per call
             -> 0x1402C9390   PC+0x400 += F             (torque: 0x1402C95E0, PC+0x410)
  later in the same update:
    0x1405B6850   flush: 0x1405B68EA call 0x14084F050 (rigid body), then zero PC+0x400/+0x410
```

`sub_1402C4480` and `sub_14518F3B0`, the previous leads, are not force sites. The second drives bone springs.

The VTOL second mode (`FM+784`, blend `FM+836`) goes through `0x143826FA0` -> `0x1438E6E40`. Not covered here.

### 1.2 Where each force is applied (simple model, `0x1438E5300`)

| Force | Call to `0x1402C9260` | Formula |
|---|---|---|
| Thrust | `0x1438E569D` | `m · FM120 · t · fwd` |
| Speed brake | `0x1438E5725` | `-m · FM120 · 0.01 · FM96 · brake · max(v,0) · density · fwd` |
| Side-slip | `0x1438E57AE` | `-m · FM80 · slip_angle · abs(v)² · right` (sign follows the slip direction) |
| Lift | `0x1438E5B4C` | `m · FM120 · clamp((angle·A + FM68) · v² · FM112, ±7.15) · up` |
| Altitude ceiling | `0x1438E5C05` | downward, at most `2 · m · FM120` |
| Gear drag | `0x1438E5C71` | `-m · FM40 · gear · v · density · fwd` |
| Local resistance | via `0x1402C96B0`, call at `0x1438E5C8A` | zero for planes, see 1.4 |

Thrust (`0x1438E3E30`):

```
t = throttle' * FM32                              throttle' = 0.5 + 0.5*throttle in the air with v > 0
t *= 0.75 on the ground; 0.25 or 0.45 in reverse
if t*v > 0:  t *= 1 - min(vc² * FM84, 1)          vc = clamp(forward airspeed, ±FM116)
t *= FM96                                         FM96 = 1.0 by default
```

`A` is `FM72` or `FM76` depending on the sign of the angle of attack and the aircraft's up vector. `density` is 1 up to 800 m altitude and falls linearly to 0 at 2000 m (`0x14523ED70`).

The surface model computes thrust in `0x1403BDCC0` from the same `FM32`, `FM84` and `FM116`, multiplied by `sqrt(density)` (when `FM+708` byte != 1), so it has no thrust above 2000 m. It sums everything, then makes one main clamped call at `0x1402C8F2D`. Which planes use it depends on the model's handling data and was not determined.

### 1.3 Drag

Aerodynamic drag is not one of the forces above. It is archetype damping, rewritten every frame by `0x1456B04D0`:

| Archetype field | Role | Source |
|---|---|---|
| `+0x80` xyz | linear, `c1·v` | flying handling +72 fMoveRes |
| `+0x90` xyz | quadratic, `c2·abs(v)·v` | `PC+1088` × player component `+408` (if > 0) |
| `+0xB0` xyz | angular linear | vecTurnRes |
| `+0xC0` xyz | angular quadratic | vecSpeedRes |

- `PC+1088` is itself rewritten every frame by `0x145314C80` as `HandlingBody+0x0C / (1 + top_speed_pct/100)²`. This is the reader of `HandlingBody+0x0C` that SPEC blocker 4 was looking for.
- The damping law is visible in `0x1402C6290` (`0x1402C72C3`..`0x1402C72F3`): per local axis, `c0·sign + c1·v + c2·abs(v)·v`, limited so it cannot reverse the motion in one step.
- The rigid-body integrator's own read of these fields was not located. That it uses the same law is inferred (medium-high).

### 1.4 FM fields, and what controls top speed

| FM offset | Meaning | Rewritten each frame? | Affects top speed |
|---|---|---|---|
| +32 | fThrust | no | yes |
| +84 | fThrustFallOff (quadratic for planes) | **yes**, from handling +196, or 0 if FlightController +705 != 1 | yes: thrust is 0 at `v = 1/sqrt(FM84)` |
| +116 | cap on the airspeed used by fall-off, brakes, gear drag and most control torques (HandlingBody +168) | no | yes |
| +96 | thrust multiplier (simple model only) | no | yes |
| +112 | lift multiplier | no | no, but needed for control |
| +80 | side-slip | no | no, but needed for control |
| +44, +48, +52, +68, +72, +76, +120 | yaw, pitch, roll, lift terms, gravity | **yes** | no |
| +208, +224, +240 | local resistance vectors | no | **no** |

On the last row: `air_sea.md` lists these as +176/+192/+208, which is relative to `FM+32`. `sub_1415AB2F0` does not write them in the code scanned; only the constructor does, with zero. The plane context also zeroes their scale factor (ctx+48, written in `0x1417FD890`). Scaling them does nothing for a plane.

Level-flight balance, with `G = FM120` and throttle full, gear up:

```
G · FM96 · FM32 · (1 - vc²·FM84) = c1·V + c2·V²
```

### 1.5 What the mod changes

The equation is unchanged under `V -> S·V` if `FM84 -> /S²`, `c1 -> /S`, `c2 -> /S²`. Thrust stays stock, so the 150 m/s² clamp never engages and does not need bypassing. The cost is time: acceleration stays stock, so reaching S times the speed takes about S times as long. Raise `FM32` separately to shorten that, up to the clamp.

| Change | Where | How |
|---|---|---|
| Thrust fall-off | entry of `0x1438E5300` and `0x1402C8C70` (`rcx = FM+32`, `rdx = veh`) | if veh is the player's plane and `veh+0xFA == 1`: `[rcx+0x34] /= S²`. Not cumulative: the caller rewrites it first |
| Drag | after `0x1456B04D0` (`rcx = veh`) | `A = *(*(sub_144E25990(handle)+24)+8)`; `A+0x80` xyz `/= S`, `A+0x90` xyz `/= S²`. Not cumulative |
| Lift | `FM+112`, once | `/= S²` |
| Side-slip | `FM+80`, once | `/= S²` |
| Speed cap | archetype `+0x64` | ≥ S × top speed |

Alternative for `c2` without the second hook: write `1/S²` to player component `+408`. It is per-player and also covers boats. The script setter `0x144519FE0` only accepts 1..50, so write memory directly. Not checked: whether anything else resets it.

Without the lift change, lift saturates at +7.15 g and the plane cannot fly level. Control torques that do not use the `FM116`-capped speed were not read, so handling at high S is unverified.

Is the archetype shared between planes of one model? Not determined. If it is, the drag change reaches other planes of that model.

### 1.6 Altitude

`0x14018F670` sets a soft ceiling: 700 m for a player driver and 2450 m otherwise, unless an area lookup (`0x141FFB5C0`) supplies a value. Above it, vertical thrust and lift fade out over 175 m and a downward force is added while climbing. `air_sea.md` reports no ceiling; this is one.

## 2. Boats (blocker 5: resolved except the +16 vector)

### 2.1 Call path

```
Boat_UpdatePhysics 0x143CFED30(veh, dt)
  0x143CFEDBF  0x1402CBB80(wc+368, veh, dt)     hull volume and flooding state
  0x14205C4B0  sets archetype damping
  0x143CFF5BC  Boat_ApplyForces 0x1402CF8B0(wc, dt)
      n = 0x1420910D0(dt) = clamp(ceil(120·dt), 1, 100)
      n times: 0x140D32350(ctx, dt/n)  forces into ctx+160, torques into ctx+176
               0x1405CB440             integrate a private copy of velocity and pose
      0x1402CB490(..., 1/dt)  average force over the whole frame
      0x1402D062D  call 0x14084F1F0  torque
      0x1402D0654  call 0x14084F010  force        not clamped
```

ctx+224 holds a pointer to the boat handling object, so boat handling is read live. Nothing in the fields below is copied at init.

### 2.2 The handling fields

| Field (8e179807) | Reader | What it does |
|---|---|---|
| **+32** | `0x14522F540` | **design top speed, m/s. This is the top-speed knob.** |
| +52 | `0x1424E60F0` | maximum propeller slip speed |
| +56 | `0x1424E60F0` | how hard the propeller loads the engine |
| +284 prop radius (crack) | `0x140D336A3` | propeller diameter = 2 × this |
| +264 rudder (crack) | `0x1439817B0` | side force at each steered propeller |
| +272 | `0x143981BE0` | side force at each separate rudder blade |
| +312 keel (crack) | `0x1455C29A0` | side force at each keel point |
| +348 "impeller" (crack) | `0x140D32D2A` in `0x140D32B00` | **not propulsion.** Force along the boat's own down axis, gated by byte +340 |

`7998e78d` +16 has no reader in the 13 consumers of that type that were checked (the other two are registration stubs). Hull drag does not come from it.

### 2.3 Propulsion

Per propeller, `0x1424E60F0` returns an acceleration:

```
pitch = V · 1.2 · gear_ratio / (0.85 · omega_max)         V = handling+32 × top-speed boost
vp    = omega · pitch / ratio                             speed the propeller is trying for
slip  = clamp(vp - v_water, ±handling+52)
F     = D² · 785.4 · wet · slip · max(vp, |v_water|)      785.4 = 1000·pi/4
a     = F / mass ;   then / (v/Vref)²  once v > Vref      Vref = handling+32 × (1 + pct/100)
```

It is applied along the steered propeller axis by `0x1439812A0` (call at `0x140D33811`). Thrust reaches zero when the boat moves at `vp`, so `handling+32` sets the top speed.

Rudder and keel forces all use `coefficient · mass · min(v_side², |v_side|, 20)`. They saturate at 20 m/s sideways, so they do not grow with speed.

### 2.4 Drag

`0x14205C4B0` and `0x145314EF0` write archetype damping every frame, as for planes:

- linear `+0x80` = HandlingBody +96 × a factor near 1;
- quadratic `+0x90` = `PC+1088` × player component +408;
- angular from HandlingBody +128 and +144.

### 2.5 Hard limits found

- **500 m/s per axis.** After each substep, if any component of the simulated velocity is ≥ 500 m/s, the whole vector is set to zero (`0x1402D0231` and the loop copy; constant `0x14615A2D4`). The boat then receives a force that tries to stop it within the frame. Keep the target below 500 m/s. This caps S well under 100 for a fast boat.
- **Archetype `+0x64`.** `0x1405CB440` clamps the simulated speed to the archetype's max speed through vtable slot 16 (`0x145315A80`, which reads `+0x64`). This is a confirmed reader of the field in SPEC blocker 1, for boats. The default 150 m/s therefore holds boats, and raising the field releases this clamp.

### 2.6 What the mod changes

| Change | Value | Note |
|---|---|---|
| handling +32 | × S | shared by every boat using that handling object |
| handling +52 | × S | lets slip scale, so thrust grows as S² |
| handling +56 | ÷ S³ | otherwise the propeller load stalls the engine |
| `A+0x80` xyz | ÷ S | hook after `0x14205C4B0` |
| `A+0x90` xyz | leave | thrust already grows as S². Alternatively keep +52 stock, so thrust grows only as S: then divide this by S and +56 by S² |
| archetype +0x64 | ≥ target speed, < 500 | |
| impeller +348, rudder +264 | leave | |

Thrust is limited by engine power as well as by slip; that balance was not solved numerically.

## 3. Running the buoyancy pass N times

**Do not do it.** It is not valid, and it is not needed.

- `0x1402CF8B0` takes `rcx = WaterCraft component`, `xmm1 = dt`. dt sets the substep count, the substep length and the final `1/dt`. It already substeps at 120 Hz, up to 100.
- Each call starts from the rigid body's current velocity, which does not change until the physics step. Each also adds its average force to the body. N calls with dt/N apply about N times the correct force.
- To refine it, hook `0x1420910D0` (`rcx = entity`, `xmm1 = dt`, returns int) and return a larger n. Keep n ≤ 100; larger values were not checked.
- `0x1402CBB80` takes `rcx = wc+368`, `rdx = veh`, `xmm2 = dt`. It tracks flooding and fill level. It divides a velocity change by dt, so splitting dt would overstate acceleration by N. It also draws random numbers per call.
- Hull buoyancy itself is a third system. `0x14084ED40` applies its force and torque from a result struct (+0x50, +0x60) and takes no dt. Boat substeps treat that force as constant over the frame, so extra substeps do not refine wave contact.

## 4. Not resolved

- The rigid-body integrator's read of archetype damping and of `+0x64` for planes and cars.
- Whether archetypes and handling objects are shared between vehicles of one model.
- Which planes use the surface model (`FM+484 > 0`).
- The reader, if any, of `7998e78d` +16.
- What resets player component +408.
