# Weapons, bullets and projectiles: synthesis (agent W)

Target: `game_scarlett_master.exe`, image base `0x140000000`, IDA DB `db5572009a4f`.
Every claim here comes from a ledger entry in `/media/null/ares/gta6/mod/findings.md`, cited by ID.
Confidence labels: **H** high, **M** medium, **L** low.
The C layouts are in `types/weapons.h`, which passes `gcc -fsyntax-only -Wall -Wextra -std=c11`.

## 1. Data model

| Object | Where | Size | Key fields | Ref |
|---|---|---|---|---|
| `CWeaponTypeData` (weapon info) | parser stub `0x146B08A48`, hash `0x454C2E3B` | 1088 B | `+8` Name, `+40` FireType, `+48` WeaponType, `+144` AccuracyInfo, `+160` DamageFallOffDataHash, `+164` DamageModifiersDataHash, `+300` Speed, `+304` BatchSpread, `+404` range block, `+840` WeaponFlags | W-001, W-008, W-010 (H) |
| `CProjectileTypeData` (ammo/projectile info) | stub `0x146AFA940`, hash `0x755DE7DA` | 528 B | `+40` Penetration, `+76` BulletsInBatch, `+88` LifeTime, `+120` LaunchSpeed, `+132` Damping, `+136` GravityFactor, `+140..148` Ricochet tolerances, `+152` FrictionMultiplier, `+172` Explosion, `+360` ProjectileFlags | W-008 (H for names; type name M) |
| `CAmmoTypeData` | stub `0x146AF9240` | 48 B | `+32` AmmoFlags, `+36` WeaponType | W-008 |
| `CWeapon` (runtime) | pool `qword_14ABBE940` | 4560 B | `+40` item → item2 (`+16` `CWeaponTypeData*`, `+32` hash), `+808` ammo slots, `+4184` state, `+4512` clip size | W-002, W-006, W-007 (H) |
| `CBullet` | pool `qword_1495871D0`, max 100 | 1200 B | `+72` shooter, `+368` segments, `+496` count, `+624` flags, `+632` weapon handle | W-003, W-004 (H) |
| Bullet segment | pool `qword_148759AE0`, 128 entries | 192 B | `+0` pos, `+32` vel, `+144` time left, `+148` penetration budget | W-004 (H) |
| Item-info registry | `qword_14A922F80`, lookup `sub_141A1FCE0` | — | entries keyed by joaat at `+32`, kind `+25`, data `+16` | W-009 (M) |

**Damage numbers are not in `CWeaponTypeData`.**
The weapon info refers to separate parser stores by hash: `DamageFallOffDataHash` and `DamageModifiersDataHash`.
At runtime, values are adjusted through keyed stat modifiers (`sub_145334830`, value at `out+32`).
The modifier keys are `RangeModifier`, `FalloffRangeModifier`, `FalloffDamageModifier` and `ClipSize` (W-003, W-007, W-008).

**Lookup by hash.**
- From a ped, the current weapon hash is reached through the inventory slot chain of W-002 (`PedWeaponComp+5136` → … → item2 `+32`).
- From a hash, the static candidate is `sub_141A1FCE0(qword_14A922F80, hash)` (W-009, M).
- Whether `entry+16` is a `CWeaponTypeData*` for weapons is unverified.

## 2. Firing path

1. Trigger: `sub_140E0A130` calls `CWeapon_FireBullets` `0x142526430(CWeapon, fireCtx)` (W-006).
2. Speed is `fireCtx+244`, or `CWeaponTypeData+300` if that is ≤ 0. The result is stored at `fireCtx+464`.
3. For each of `byte fireCtx+220` pellets:
   - the state machine step `0x1452F46D0` runs;
   - `sub_1425300B0` → `sub_1412C9A00` → `CBullet_Create` `0x1412C9A60` (W-003);
   - post-shot FX run in `sub_142527F00`.
4. `CBullet_Create` builds the params (`types/weapons.h: CBulletParams`):
   - lifetime = range × `RangeModifier` / speed, where range comes from `sub_1405FDA70` (W-002/W-003);
   - the falloff modifiers are stored at `+88/+92`;
   - the constructor is `0x1412CA540`.
5. Each frame `CBullet_Process` `0x14115C8F0` runs (W-004):
   - integrate (`0x14115CE40`): straight line with no gravity, plus drag underwater;
   - probe (`0x14115D470`): line shape-test, 8 results, synchronous.
6. Impacts are handled in `CBullet_ProcessImpacts` `0x142516C90` (W-005):
   - up to 10 hits;
   - penetration: subtract `hitRec+8` from `seg+148` and scale time left by 0.3 × ratio;
   - impact FX: `sub_14130CB40` for peds, `sub_140C61D10` otherwise.
7. Damage: `sub_141403440` → `sub_1414027B0` builds a 752-B record, which `sub_1414036E0` enqueues (W-005).
   - The queue is drained by `sub_141150450` and applied by `sub_141150770`.
   - **Hand-off to the A workstream** happens at `sub_141150770`; see A-entries for health and armour application. The damage pipeline is not duplicated here.

Ray-test details (W-004):
- include mask `0x000004200E1934C2`;
- `desc+1144 = 0x200000` and `desc+1152 = 0x400000000000`;
- excludes the shooter and `bullet+88`;
- filter callback `0x144FDDCD0`;
- the continuation probe uses 10 results and restarts 0.1 × dir past the hit.

The shape-test API itself is documented in Q-013/Q-014.

## 3. Ammo, clip and reload (W-007)

- Clip ammo: `CWeapon+808` holds 20-B records; `rec+12` is the rounds in the clip. The current slot is `+824`.
- Clip size: `CWeapon+4512` is computed by `sub_1412E1260` from the `ClipSize` modifier, then `rec+4`, then the default ammo spec.
- Reload is `sub_1412E1F80`. Setting the clip is `sub_140DFA360`, which charges the owner's reserve through `CWeapon+840` vtbl `+16`.
- Reserve: the owner's swiss map `{ammoHash → count}` at `owner+336/+352`, read through `sub_1452DA430`.
  - `sub_1452DA330` returns `cap − count`. That may mean "space left" rather than "reserve" (W-010 caution).
- Infinite ammo `sub_1450AAFB0` is true if any of these holds:
  - an ammo-info flag bit;
  - the ammo hash is present in `invObj+400`;
  - a vehicle-seat flag.
- Infinite clip: `invObj+1102`. Here `invObj = *(CPedInventoryComponent+24)`, using ped map slot 38 (D-005).

## 4. Projectiles (rockets, grenades) — partial

- Tunables are in `CProjectileTypeData` (W-008): `LaunchSpeed +120`, `GravityFactor +136`, `Damping +132`, `LifeTime +88`, `FromVehicleLifeTime +96`, `SeparationTime +128`, `FrictionMultiplier +152`, and `Ricochet/Ped/VehicleRicochetTolerance +140/+144/+148`.
- Projectiles are object entities with these object-map components (W-009):
  - 13 `CObjectProjectileComponent`: 784 B, pool `qword_1499AAF70`;
  - 18 `CObjectRocketComponent`: 128 B;
  - 30 `CProjectilePhysicsComponent`: 656 B, pool `qword_1499AB018`.
- **Open:** the flight/bounce code that consumes `GravityFactor` and the ricochet tolerances has not been located. The manager vtable entries examined were generic (W-010).

## 5. Ricochet and impact materials — open

- Bullet ricochet is not visible in the bullet path. `seg+624` bit0 (forced for players, 35 % random otherwise; W-004) is a candidate gate, but that is unconfirmed (L).
- The material lookup inside `sub_140C61D10` and `sub_14130CB40` has not been traced.
- Projectile ricochet uses the `CProjectileTypeData` tolerances (W-008, M).

## 6. How a mod reads or changes values

| Goal | Method | Ref / confidence |
|---|---|---|
| Bullet speed / range | Write `CWeaponTypeData+300` (Speed) or the range block at `+404` (+16 on foot, +28 in vehicle). Changing these also changes the lifetime, which is range/speed. | W-002, W-006 (H) |
| Pellets per shot | `fireCtx+220` (byte) at `0x142526430` entry | W-006 (M) |
| Infinite clip | Set byte `*(CPedInventoryComponent+24)+1102` | W-007 (H) |
| Infinite ammo | Insert the ammo hash into the `invObj+400` map, or hook `0x1450AAFB0` to return 1 | W-007 (M) |
| Clip size | Hook `sub_145334830` for key `0xDE83B1ED`, or write `CWeapon+4512` after `sub_1412E1260` | W-007 (H) |
| Damage scaling | Hook `sub_141150770` (apply) or the `FalloffDamageModifier` key `0x4F5A46B8` | W-005, W-003 (H) |
| Penetration | Segment `+148` budget (initialised in `sub_14116B980`, untraced) or `CProjectileTypeData+40` | W-004, W-005, W-008 (M) |
| Projectile gravity | `CProjectileTypeData+136` GravityFactor | W-008 (M; consumer unlocated) |

The `.meta` data files are encrypted in the archives (K workstream), so data-side edits need the K pipeline. Patching memory or hooking functions is the static-analysis-backed route.

## 7. Open items

- Where `bullet+264` (damage) gets its value: it is copied from `fireCtx+304`, but the producer is unknown.
- Where the `seg+148` penetration budget is initialised (`sub_14116B980`).
- The projectile flight update and the ricochet consumer.
- Whether the item registry entry `+16` points to `CWeaponTypeData` for weapons.
- The names of the item registry hash `0xA7907185` and type `0xF6FF3137` (it carries damage hashes; likely component data).
- The meaning of `info+372` (cooldown seconds).
