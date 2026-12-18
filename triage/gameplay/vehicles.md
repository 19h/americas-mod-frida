# Vehicles: layout, health/damage, velocity, handling, multipliers, frame order

Workstream C, 2026-12-09. These results come from static analysis of DB `db5572009a4f` (image base `0x140000000`). None of them has been checked at runtime.

- Ledger entries are C-001…C-009 in `mod/findings.md`.
- Builds on D-001/D-005/D-008/D-010/D-011, E-009 and L-014..L-018.
- The C header is `triage/gameplay/types/vehicles.h`. It passes `gcc -fsyntax-only -Wall -Wextra`, and `_Static_assert` offset checks were run against it.

Confidence tags: **H**/**M**/**L** = high/medium/low.

**Name strength.** A name from a parser hash (case-sensitive joaat in `refl_members.tsv`) or a string is stronger than one inferred from behaviour. Names marked * are new cracks from this pass.

## 1. The big picture

GTA-V-style `CVehicle` fields do not exist here.

- `CVehicle` (vtable `0x1461F7650`, D-001) is a thin `CDynamicEntity` shell, about 0x100 bytes.
- Entity type byte `+0x30 == 2`. The handle is at `+0x9C`. The physics instance is at `+0x38`.
- Per-vehicle gameplay state lives in **components**:
  - 51 vehicle-typed slots, through the map at `0x14ABBDFD0` (D-005, C-001);
  - 68 shared ids, through `g_EntityTypeComponents` (D-004). Vehicle damage is shared id 21, `CDamageComponent`.
- **Handling** is not one `CHandlingData*`. Each vehicle's `CVehicleHandlingDataComponent` is a hash map from *parser type hash* to a *sub-handling object* (C-003). Each sub-handling object is a reflected struct whose fields are partly named by the parser (C-004).
- **Health** of a vehicle is derived from one damage fraction: `(1 − CDamageComponent+0x70) × 1000` (C-002).

## 2. Getting the player's vehicle (D-010, C-006)

```c
CPed *p   = *(CPed**)0x14AB56E38;                          // g_LocalPlayerPed (D-007)
u32   ph  = *(u32*)(p + 0x9C);
u8   *tu  = Ped_GetTransportUserComponent(ph);              // 0x144DD7540
CVehicle *veh = (tu && (*(u32*)(tu+0x10) & 0x20)) ? *(CVehicle**)(tu+0x898) : NULL;
u32   vh  = *(u32*)(veh + 0x9C);                            // vehicle handle, type field == 2
```

- Driver: `TransportSeats_GetPedInSeat(Entity_GetTransportComponent(vh)+0x40, 0)`. Internal seat 0 is the driver; script seat −1 maps to internal seat 0 (D-010).
- All vehicles: iterate `g_EntityPoolsByType[2]` = `g_VehiclePool` `0x14ABBE8C8` (E-009).

## 3. Component accessors (C-001)

Every accessor has the signature `uintptr_t fn(u32 handle)`. It returns 0 if the handle is not a vehicle or the slot is empty.

| Slot | Component | Accessor | Conf |
|---|---|---|---|
| 12 | CVehicleControlComponent | `0x144EC2D10` | H (name M) |
| 15 | CVehicleDoorComponent | `0x144F1BF10` | H |
| 16 | CVehicleDrivetrainComponent | `0x145056860` | H |
| 17 | CVehicleDrivingComponent | `0x144E24670` | H |
| 18 | CVehicleEngineComponent | `0x1450572A0` | H |
| 20 | CVehicleFlightModelComponent | `0x145057780` | H |
| 23 | CVehicleHandlingDataComponent | `0x144FE37F0` | H |
| 34 | CVehicleOccupantComponent | `0x144DC1E80` (D-010) | H |
| 43 | CVehicleSuspensionComponent | `0x144E2AFA0` | H |
| 44 | CVehicleTaskComponent | `0x144FE39F0` | H |
| 50 | CVehicleWheelComponent | `0x14515D910` | H |
| shared 21 | CDamageComponent | `Entity_GetDamageComponent` `0x144DB7B80` | H |
| shared 46 | physics/velocity component | `Entity_GetComponent46` `0x1450BB780` (D-011) | H (name M) |

The accessors for the other slots are listed in C-001. Slots 0 (CVehiclePhysicsComponent) and 13 (CVehicleCoreComponent) are not resolved.

**Manual lookup** (no function call):

```c
n   = *(u32*)0x14ABBDFE4;
idx = *(u16*)(*(u64*)0x14ABBDFF0 + 2*(n*(h & 0x1FFFF) + slot));
comp = pools[slot].base + pools[slot].stride * idx;   // pools = *(VehCompPool**)0x14ABBE000
```

## 4. Health and damage (C-002, C-005)

| Value | Where | How to read / write | Conf |
|---|---|---|---|
| damage fraction | `CDamageComponent+0x70` (float, 0..1) | `Entity_GetDamageFraction(vh)` `0x14524FBF0`; write the float directly | H read; M write semantics |
| current health | derived | `Vehicle_GetHealth(veh)` `0x1402BAC90` = `(1−frac)×maxHealth`, or the generic `Entity_GetHealth(e,&cur,&max)` `0x1402BA4E0` | H |
| max health | constant 1000.0 for types 2 and 4 (`[0x146159C28]`) | `Entity_GetDefaultMaxHealth` `0x1402BA570` | H |
| destroyed | `frac >= 1.0` (many readers) | — | H |
| engine "health"? | engine component `+0xA4/+0xA8` cur/max pair | `VehicleEngine_GetA4OverA8Ratio` `0x1449A7360` | L (could be RPM) |
| petrol tank / body health | **no separate floats found** | — | — |

**Mod recipes.**

- **God-mode / repair car:** keep `*(float*)(Entity_GetDamageComponent(vh)+0x70) = 0`. This is M. It may not clear deformation or fire, because those state slots have not been found.
- **One-hit-wreck:** set the fraction to 1.0. This is M. The wreck/explode transition is probably triggered where the fraction is written, so a raw write may skip the explosion.

**Damage pipeline: what is known.**

1. Explosions:
   - `ExplosionVehicleDamageBuffer` (8 × 6208 B at `0x147645870`, static init `0x142511AB0`) is processed by `0x141A68D00` and `0x141F85420`.
   - Explosion *impulse* on vehicles is computed in `0x142545A40`. It is scaled by the vehicle's damage sub-handling `+0x18` (*fExplosionForceMult, C-005).
2. Damage multipliers live in the damage sub-handling (`0x7475B8EA`): fCollisionDamageMult `+0x08`, fWeaponDamageMult `+0x0C`, fDeformationDamageMult `+0x10`, fEngineDamageMult `+0x14`, fWeaponDamageScaledToVehHealthMult `+0x1C`. They are named by the parser (H), but their consumers are **not yet traced**.
3. **Open:** the function that writes `CDamageComponent+0x70` (the damage-apply step). The CDamageComponent vtable `0x14650F810` has only 5 small slots, so the apply logic is in free functions. Next step: find stores `vmovss [reg+70h]` in functions that also read the damage sub-handling stub `0x146C40ED8`. Only 2 functions xref that stub: `0x142545A40` (impulse) and `0x141E3A2B0` (mod/kit apply). So the damage multipliers are probably cached elsewhere first (for example in CVehicleCoreComponent or the damage component). Alternatively, set a hardware write breakpoint on `+0x70` at runtime.

## 5. Velocity and speed (D-011, C-006)

| Quantity | Getter | Conf |
|---|---|---|
| linear velocity (m/s, vec4) | `Entity_GetVelocityByHandle(h, &v)` `0x143195630` → `Comp46_GetVelocity` `0x144E40A00` (reads the physics instance at `entity+0x38`; locks physics) | H |
| speed | `sqrt(vx²+vy²+vz²)` of the above | H |
| `comp46+0x80` vec4 | native `1C84BE80` → `0x14042EA20` → `0x144FBE900` | L (angular velocity?) |
| second instance vector | native `191FD4B4` → `0x143195570` → `0x144FE4920` | L |
| physics-bound natives | `LinearVelocity` `0x141B1D450`, `AngularVelocity` `0x14496DE60` (registrar `0x141EAA310`) | M |

Velocity belongs to the physics instance, not to the entity. To set it, use physics setters (not identified). Do not write memory directly.

## 6. Handling data (C-003, C-004)

**Lookup.**

- Start from `comp = Vehicle_GetHandlingDataComponent(vh)` (192 B).
- `comp+0x28` is `void **objects`, `comp+0x30` is `u32 groupCount` (a power of two), and `comp+0x38` is a pointer to 144-byte groups `{s8 ctrl[16]; {u32 typeHash; u32 index}[16]}`.
- A swiss-table probe with `fmix32(typeHash)` gives `obj = objects[index]`.
- Simplest exact mod method: scan all `groupCount*16` slots for `typeHash`.
- The type hash is also `*(u32*)(stub+16)`, where `stub` is the parser stub global.

**Sub-handling types seen in lookups.** "uses" counts lookups within 12 lines after a `Vehicle_GetHandlingDataComponent` call in the dump; 54 stubs were found.

| Stub | Type hash | Size | Meaning (from member names) | uses |
|---|---|---|---|---|
| `0x146DC9BC0` | edf48412 | 528 | drive/steer/brake/traction (fSteeringLock, fDriveBiasFront, fBrakeForce, fHandBrakeForce, fLowSpeedTractionLossMult) | 30 |
| `0x146DC9DC8` | b4e0f8b0 | 208 | body (fMass, fInitialDragCoeff, drag vectors) | 27 |
| `0x146DC9E98` | 20fccd1c | 288 | ? (`flags`@280) | 25 |
| `0x146DC9D98` | f162038f | 352 | container of structs (Flags@184) | 23 |
| `0x146C481C0` | 8e179807 | 928 | ? | 23 |
| `0x146CD95C0` | 53c1e998 | 168 | bike (fLean*, fWheelie*, fStoppie*) | 21 |
| `0x146C48C18` | 65091873 | 192 | ? | 16 |
| `0x146DC9E48` | 7998e78d | 80 | boat (vecMoveResistance, fProwRaiseMult) | 14 |
| `0x146DC9D60` | aba6ff99 | 80 | ? | 14 |
| `0x146C40D28` | 34a5584c | 48 | misc (fUvAnimationMult, fMiscGadgetVar, fWheelImpactOffset) | 13 |
| `0x146D7A268` | 88d3a1a3 | 352 | engine? (fOilVolume; embeds 100-B CAircraftEngineData*-sized struct) | 12 |
| `0x146C45718` | 0d1b158a | 464 | ? | 12 |
| `0x146C40B18` | 5ed163ea | 72 | landing-gear doors (fGearDoor*) | 6 |
| `0x146C3E460` | 6fdd2f18 | 248 | second drive struct (fDriveBiasFront@172) | 6 |
| `0x146C3E830` | 70317f27 | 48 | petrol (fPetrolTankVolume) | 5 |
| `0x146C429F8` | 648522ca | 16 | ? (float@8, k11@12) | 5 |
| `0x146C4E598` | 75149623 | 80 | submarine/boat? (vTurnRes, fPitchMult, fDiveSpeed) | 2 |
| `0x146C40ED8` | 7475b8ea | 40 | **damage multipliers** | 1 |
| `0x146C3C4F8` | bdaf2dc0 | 240 | suspension | (via other paths) |
| `0x146C49270` | 6d59c63d | 160 | flying (fThrust, fYawMult, …) | (via other paths) |

The full list (54 stubs with counts) is reproducible with:

```
rg -A12 'sub_144FE37F0\(' ext/early_xmas/game_scarlett_master.exe.c | rg -o 'qword_14[0-9A-F]+ \+ 104\)' | sort | uniq -c
```

Joined to `refl_types.tsv` by stub address. Field offsets with names are in C-004 and in `vehicles.h` (`HandlingDamage`, `HandlingBody`, `HandlingPetrol`, `enum HandlingDriveOff`, `enum HandlingSuspensionOff`).

**Mapping to classic handling.meta concepts.**

| Concept | Location | Conf |
|---|---|---|
| mass | body `+0x08` fMass | H |
| drag | body `+0x0C` fInitialDragCoeff; Linear/Angular C/V vectors `+0x50..+0x80` | H / M |
| steering lock | drive `+0x08` | H |
| brake force / bias | drive `+0xB4` / `+0xB8`* | H / M |
| handbrake | drive `+0xCC` | H |
| drive bias front / rear | drive `+0x64` / `+0x68`* | H / M |
| differentials | drive `+0x6C`, `+0x84`, `+0x9C` (24-B structs)* | M |
| traction | fLowSpeedTractionLossMult drive `+0x108`; *fTractionBias `+0x100` | H / M |
| suspension | suspension sub-handling (named fields) | H |
| gears, drive force, top speed | **not identified**: probably among the unnamed floats of drive (edf48412) or engine (88d3a1a3) | — |
| petrol tank | petrol `+0x08` | H |

**How handling is loaded.** CHandlingDataMgr (`0x0744E0C2`, init `0x1458133F0`, G- section) exists. The sub-handling objects are parser-registered, so they are populated by the reflection loader from a data file. That data file was not located: names under `triage/archives/rpfnames/` were not searched in this pass, and per-entry encrypted leaves are off-limits. Ownership (per-model shared versus per-instance copy) is **open**. If shared, a write changes every vehicle of that model.

## 7. Multipliers

| Multiplier | Location | Conf |
|---|---|---|
| collision / weapon / deformation / engine damage mult | damage sub-handling `+0x08/+0x0C/+0x10/+0x14` | H (names), consumers open |
| weapon damage scaled to vehicle health | damage sub-handling `+0x1C` | H (name) |
| explosion force | damage sub-handling `+0x18`* | M (crack + use) |
| player vehicle-collision damage scale | `CPlayerInfo__Tunables` Min/MaxVehicleCollisionDamageScale (members 18/19) | H (names) |
| weapon vs vehicle | weapon tunables struct `74632fee`: VehicleDamageModifier (member 8) | H (name), owner type unnamed |
| engine power / torque / top-speed multipliers | **not found** | — |

## 8. Frame order (C-007)

From the world task graph (`world_taskgraph_dag.tsv`, code order; real concurrency is decided by access edges, L-016):

`58 CKinematic` → `67 VehicleVfxTrail` → **`97 VehicleTask (AI/control)`** → `111/113 physics level step` → `140/144 VehicleAnimation` → **`161 VehicleCore`** → `162 VehicleTask (post)` → `163 VehicleAnimation`

This is medium confidence that AI/control runs before physics and core runs after it. No separate damage, engine or wheel nodes exist. Those are probably updated inside physics callbacks or the core/task updates (open).

## 9. Open questions and next probes

1. Writer of `CDamageComponent+0x70` and the wreck/explosion trigger (runtime write breakpoint, or a static scan for `vmovss [r+70h]` near damage-sub-handling reads).
2. Engine component `+0xA4/+0xA8`: RPM or engine health. Find the per-frame engine update and its relation to `fEngineDamageMult`.
3. Gear count, drive force and max flat velocity in the unnamed floats of edf48412/88d3a1a3. A larger crack with fuel/engine/gear vocabulary in case-kept joaat might find them, or they can be read from the handling data file once located.
4. Slot 0 (CVehiclePhysicsComponent) and slot 13 (CVehicleCoreComponent) accessors and layouts.
5. Whether sub-handling objects are per-model (shared) or per-instance.
6. Velocity setters (physics instance API).
7. The meaning of `comp46+0x80` and of `0x144FE4920`'s vector.

## 10. Artifacts

- `triage/gameplay/types/vehicles.h`: header.
- `triage/gameplay/scratch/tally.py`: accessor field-offset tally over the offline dump.
- `triage/gameplay/scratch/handling_words.txt`, `tok_all.txt`, `tok_small.txt`, `pfx.txt`, `targets_h.txt`, `types_h.txt`: crack inputs.
- `hits2.tsv`, `hits3.tsv`, `thits.tsv`: raw crack hits, unfiltered. Use only the subset accepted in C-004.
