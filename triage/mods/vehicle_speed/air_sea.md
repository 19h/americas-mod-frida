# Aircraft and watercraft speed: what limits it and how to scale it 100×

This covers ledger entries B-100..B-110 in `mod/findings.md`, written by agent B-airsea on 2026-12-11. The C layouts are in `types/air_sea.h`.

Provenance: IDA DB `6185f0b08931` (not the baseline db5572009a4f), the offline decompile dump, and jcrack. Everything here was derived statically; nothing was run.

## 1. Class identification (B-108, medium)

The vehicle kind byte is `veh+0xFA`.

| Kind | Class | Evidence |
| --- | --- | --- |
| 1 | Fixed-wing plane. Wheels run through the ground sim; a seaplane also runs the watercraft path. | FM init plane copy in `sub_1415AAED0`; physics path `sub_1402C4000` |
| 5, 6 | Rotorcraft (heli / blimp-like) | FM init `sub_1415AA980` (g = 9.8); vtable `0x1465118D0` slot 145 = `sub_1402C8430` |
| 9–11 | Boats | `sub_1402C1E80` → `sub_143CFED30` |
| 10, 11 | Boats that also have landing gear (amphibious?, low) | `(kind & 0xFE) == 10` → `sub_143D03610` |
| 12–14 | Submarine-like (low) | `sub_143CFF860` → `sub_143D00740` |

The aircraft test in the code is `kind <= 6 && (0x62 >> kind) & 1`, in `sub_1402C1E80`.

The typed components are:

| Component | Accessor |
| --- | --- |
| FlightModel | `0x145057780` |
| FlightController | `0x145299740` |
| LandingGear | `0x14528A760` |
| Propeller | `0x144EBBF10` |
| Submersible | `0x144DD0A10` |
| WaterCraft | `0x144F80AF0` |

The kind 1 path is the aircraft path; B-012 describes it as a ground path.

## 2. Aircraft flight model

### Handling

The `CHandlingFlying` struct (hash 6d59c63d, 160 B) is embedded in container `f162038f` at +192 (plane) and in `6bbb5d79` at +32 (second mode). See B-100.

`sub_1415AA770` copies these fields into the FM component once, at init (B-101). Editing handling after a vehicle has spawned therefore has no effect on that vehicle.

### Per-frame update

For rotorcraft the per-frame update is `sub_1402C8430` (B-102). It runs one of two models:

- the full rotor/surface model `sub_1402C8C70`, with force accumulator `sub_1403B7D80`;
- the simplified model `sub_1438E5D50`.

Forces are applied through `sub_1402C9260` and torques through `sub_1402C94B0`.

For planes, the per-frame path is `sub_1402C4000` → `sub_1402C4480` / `sub_14518F3B0` (and `sub_143D0AAB0` for VTOL). The site where plane forces are applied is still open.

### Speed limits

- **Force clamp** (B-103, high). `sub_1402C9260` caps every force it applies at 150 m/s² × max(1, mass); a larger force is rescaled to 149.9·m. This is the hard limiter for rotorcraft.
- **Thrust fall-off** (B-104, medium). Thrust is reduced by `dot(fwd, v) × fThrustFallOff`, doubled when flying backwards, and then capped by a min. Thrust reaches zero near v ≈ (throttle term) / fThrustFallOff.
- **Drag and resistance** (B-104, medium):
  - quadratic drag from `sub_1438E3F50`;
  - a local-frame resistance c0 + c1·v + c2·v² from fm+176/+192/+208, built in `sub_1402C9B90`, scaled by mass, and itself applied through the clamped wrapper.
- **Control-surface deflection** is clamped to ±30° (`sub_1438E62E0`). This limits handling but not speed.
- **Archetype maxSpeed** is 150 m/s by default, with maxAngSpeed 2π (B-105). The text loader doesn't set them. Where the cap is enforced is not yet located and is handed to B-2xx.

### Rotor model

`sub_1403B7D80` loops over 32-B rotor or surface records (count at +516, array at +520, scale at +672). The rotor speed is not tied to vehicle speed in the code read so far. Rotor VFX and audio were not traced.

## 3. Watercraft

The per-frame path (B-107) is:

1. `sub_1402C1E80`
2. `sub_143CFED30`
3. `sub_1402CBB80(wc+368)`, the buoyancy samples
4. `sub_14205C4B0`, handling scale factors
5. `sub_1402CF8B0`, the force build

`sub_1402CF8B0` builds forces through `sub_1402CB490(…, 1/dt)` and applies them **directly** with `sub_14084F010` / `sub_14084F1F0`. Boats therefore bypass the 150 m/s² clamp.

**Buoyancy** (B-109). Hull sample points are built once by `sub_1416C0320` from the boat keel block (count at +308) and bone arrays. They are sampled once per frame, with no substepping seen. At 100× speed a boat moves about 100·v·dt per frame, so wave sampling aliases. Expect bouncing or launching, and planing instability.

**Drag and resistance.** These come from `7998e78d` vecMoveResistance (+16) and the submarine fMoveResXY / fMoveResZ. The law is not pinned; assume v².

**Propulsion and rudder.** The fields are boat +348 fImpellerForceMult and +264 fRudderForce (cracks). Their readers have not been found.

**Submarine.** The dive speed is `75149623`+52 fDiveSpeed. Its consumer is not found; the candidates are `sub_143D3C3A0` and `sub_143D00740`.

## 4. Side effects at 100× (mostly unverified, low)

- **World and altitude.** The ALTITUDE_WARNING_LOW string is at `0x14678663C` (`sub_1458FD140`). No world ceiling clamp was found. Streaming (STREAM_VEHICLE_AIRCRAFT_%d, `sub_1420F7550`) will lag; that belongs to B-2xx.
- **Collision and CCD.** At 15 km/s, per-frame travel exceeds broadphase margins. Tunnelling is likely; see B-2xx.
- **Damage.** The fBodyDamageControlEffectMult and fGearDownDragV terms scale with speed. Water-impact damage was not traced.
- **Boat damping.** `sub_143CFED30` gates wc+1744 damping on speed × 2.237 ≥ 20 mph. That only affects behaviour near the threshold.
- **AI.** Pilots and boat AI (CTaskVehicleGoToPlane / Helicopter / LandPlane / PlaneChase / FleeBoat / BoatCombat tunables) will overshoot. The player-only mod should gate on the driver being the player.

## What a 100× mod must change for aircraft / boats

| Site | Address / offset | Original value / source | New value / formula | Risk |
| --- | --- | --- | --- | --- |
| Force clamp in ApplyForce | `sub_1402C9260`, constants `0x14615B35C` / `0x1461747C0` | 150.0 / 149.9 m/s² × mass | Hook the function: if the vehicle is a player aircraft, skip the clamp and call `sub_14084F010` with the force (or raise the limit to 150×10⁴). Do not patch the shared constant. | High: shared by 11 callers, including ped and other code (`sub_14348B760`, `sub_1442D6730`) |
| Archetype linear speed cap | phArchetypePhys +0x64 (ctor `0x14095F7B0`, default qword `0x14617D680`) | 150.0 m/s | ≥ 100 × class top speed (e.g. 2.0e4) on each player vehicle archetype | Medium: reader not found (B-2xx); a shared archetype affects all vehicles of the model |
| Angular speed cap | phArchetypePhys +0x68 | 2π rad/s | Leave unchanged (turn rate need not scale) | Low |
| Thrust | FM comp +32 (from flying +0) | Handling fThrust | ×10⁴ with quadratic drag kept, or ×100 if the drag terms are ÷100 | High: the clamp must be gone first |
| Thrust speed fall-off | FM comp +84 (from flying +4) | fThrustFallOff | ÷100 | Medium |
| Quadratic and local resistance | FM comp +176/+192/+208 (c0, c1, c2) | From `sub_1415AB2F0` (vecSpeedRes?) | c1 ÷100, c2 ÷10⁴ | Medium: source unverified (B-104) |
| Gear-down drag | FM +40 (from flying +56) | fGearDownDragV | ÷10⁴ or leave (gear up at speed) | Low |
| Write timing | after `sub_1415AA770` (FM init) | Values copied at spawn | Write FM fields after init, or patch handling before spawn | Medium |
| Boat propulsion | boat handling +348 fImpellerForceMult, +264 fRudderForce | Handling | Force ×10⁴ (v² resistance); rudder ×1 to ×10 | Medium: reader unlocated; names are cracks |
| Boat resistance | `7998e78d` +16 vecMoveResistance | Handling | ÷10⁴ (quadratic) or ÷100 (linear); verify the law | Medium |
| Buoyancy sampling | `sub_1402CBB80` / `sub_1402CF8B0` per frame | 1 sample pass per frame | Substep the boat force pass N = ceil(v·dt / 1 m), or accept instability | High |
| Submarine dive | `75149623` +52 fDiveSpeed; +32/+36 MoveRes | Handling | ×100; MoveRes ÷10⁴ | Medium: consumer unlocated |
| Player gating | veh+0xFA kind; driver check | – | Apply only for kinds {1,5,6,9–14} driven by the player | Low |

## Open items (B-110)

- The reader of rudder +264 and impeller +348.
- The site where plane (kind 1) forces are applied.
- The reader of archetype +0x64.
- The submarine dive consumer.
- The origin of FM +176.
