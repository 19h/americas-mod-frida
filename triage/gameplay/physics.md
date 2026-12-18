# Physics engine: how it works, for modders

Scope: `game_scarlett_master.exe` (base 0x140000000, IDB db5572009a4f), static analysis only.
Ledger entries: **X-001..X-007** in `mod/findings.md`. Related entries: Q-011..Q-016, F-023, M-002, W-004/W-005/W-008, C-005..C-007, Y-001.
Header: `triage/gameplay/types/physics.h` (checked with `gcc -fsyntax-only -std=c11 -Wall -Wextra -Wpedantic`).

Confidence key: **[H]** high, **[M]** medium, **[L]** low/guess. Where a name comes from, as opposed to how sure it is:
- **[string]**: from a binary string.
- **[hash]**: from a joaat-cracked parser or pool hash.
- unmarked names are behavioural, i.e. inferred from what the code does.

---

## 1. Architecture overview

```
CEntity (ped / vehicle / object)
   +0x38 ─► phInst ("phInstGta" / "fragInstGta" pools [hash], X-001)
              +0x08 ─► phArchetype ─ +0x20 ─► phBound (112-B base; Capsule, Composite, Plane... [hash])
              +0x10   level handle (gen<<16 | slot)
              +0x38   collider/owner object (velocity state lives here)
              +0x48   back-pointer to CEntity (Q-012)
              +0x50   4x4 matrix (position row +0x80, sector-packed in w)
              +0xF8 / +0x100  type / include collision flags (u64)

g_phLevel     qword_14ABBF348  (0x141B8 B)  instance registry + broadphase   [X-004, Q-012]
g_phSimulator qword_1490905C0  (0x22F20 B)  stepping, solver, worker jobs     [X-003]
g_phGravity   xmmword_146DD5290 = (0,0,-9.8,0), Z-up                         [X-002]
materials     qword_14A9B33C0  144-B phMaterial records                       [X-006]
```

- The engine is **RAGE's own `rage::ph*` / `frag*`** physics, the same lineage as GTA V. There is no Havok, PhysX, Bullet, Jolt or NaturalMotion code, import or string. Ragdoll behaviour names such as `rollDownStairs` exist as hashed parameters only. **[H] X-001**
- **Pools.** The game-side pool names `phInstGta`, `fragInstGta`, `fragCacheHeadroom` and `MaxBroadphasePairs` are confirmed by hash. `MaxRopeConstraints` and `MaxRopeCount` are plausible only. **X-001**
- **Instance → entity.** The link is `phInst+0x48` → CEntity. Shape tests return handles that resolve this way (Q-012, F-023).

## 2. One physics step, walked through

Frame position: **update type 2, element 6 (CScene `sub_1421C1D50`)**, which runs *before* the world task graph is kicked (main_loop.md).

1. `sub_142671D70` → **`CPhysics_Update` `0x14390DF70`** loads `dt = g_fwTimer_Game+0xC`. This is the variable, clamped, time-scaled game dt; Y-001 owns its details. **[H] X-003**
2. If physics is enabled (`byte_146C6FA54 == 1`) it calls `phSimulator_UpdateGlobal(dt)` `0x140AC6A10` → **`phSimulator_Update(g_phSimulator, dt)` `0x140AC6A20`**, which does three things:
   - accumulates sim time `sim+134188 += dt` and increments the frame counters;
   - runs the pre-step callbacks (`sim+134232`, `+134456`, `+134488`) and `sub_144454830`;
   - calls **`phSimulator_UpdateInternal` `0x1406CB9D0`**.
3. `phSimulator_UpdateInternal` runs four phases **[M]** (phase names are behavioural):
   - **integrate / velocity**: `sub_1406CBEB0`, using the solver object at `sim+134840`;
   - **collide**: `phSimulator_CollidePass` `0x1406CCCD0` → `phSimulator_CollideJobs` `0x14444E0E0`. This stores `1/dt`, then fans out **8 worker jobs** (`dword_149FD6AA8`) over the broadphase pair list (80-B pair records);
   - **push-out loop**: `0x1406CBC70` repeats the collide pass **at most 10 times** while overlaps remain;
   - **solve and post**: builds the 0x20BB0-B solver object (`sub_1406CC8B0`), then the post-step grouping and sorting (`sub_1406CC540`) and `sub_1406CBC00`.
4. After the step it sets `level+82296 = 1`, then calls `sub_143BE5980` (when `sim+134716 == 0`).
5. Later the same frame, world task-graph nodes **111** and **113** do level maintenance: they flush and rebuild the level's deferred list and run broadphase housekeeping under `g_phLevelLock`. They do not run a second simulation step. **[M] X-003**
6. Post-update, the deferred object-impulse queue `qword_14AB6C900` drains (Q-011).

Key facts:
- **One step per frame, variable dt, no fixed-step accumulator, no CPhysics-level substepping.** **[H]**
- Physics therefore runs at frame rate. Time scale (Y-002) scales dt directly.
- The solver iteration count and the integrator were **not decoded** (open).

## 3. Reference

### 3.1 Level (`g_phLevel`, X-004)

| Off | Meaning |
|---|---|
| +0x08 | deferred/maintenance list (task nodes 111/113) |
| +0x10 / +0x14 | object count / next index (u16) |
| +0x16 / +0x18 | per-state counters (state 3 vs other) |
| +0x20 / +0x24 | capacity / max objects |
| +0x28 | 16-B slot array `{phInst*, u16 gen, u16 nextFree}` |
| +344 | 2048 × 40-B node pool (spatial nodes) **[L]** |
| +82296 | "stepped this frame" flag |
| +82304 | 144-B record pool |
| +82344 | broadphase object (136 B): 80-B pair records at `+0x68`, count `+0x78` |
| +82352 | 64-B-entry pool |

- **Handle → instance.** A handle packs the slot index in the low 16 bits and the generation in the high 16 bits; reject handles below 0x10000. Read `slots[h & 0xFFFF]` and use its `inst` only if the slot's generation equals `h >> 16`. `phLevel_Resolve()` in the header implements this.
- **`phLevel_AddObject` `0x140A858E0`** `(level, &outHandle, inst, state)` takes the level lock and:
  - requires `archetype->bound`;
  - copies the archetype's type and include flags onto the instance;
  - inserts the instance into the broadphase.

  Removal goes through broadphase `sub_144432AE0`.

### 3.2 Bodies: phInst / archetype / bound (X-001, X-004)

- See `physics.h` for the offsets.
- **phBound base.** The base is 112 B. The reflected subtypes are `phBoundCapsule`, `phBoundComposite` and `phBoundPlane` **[hash]**. The full shape-type enum was **not** decoded. `sub_141342D30` special-cases bound kinds 8 and 10 when scaling extents **[L]**.
- **Mass and velocity** are read through the collider at `phInst+0x38`. `Comp46_GetVelocity` `0x144E40A00` adds the bound CG offset (`bound+0x50`).
- **Sleep and activation:** `phLevel_AddObject` routes `state == 3` to `sub_14444BCF0` and everything else to `sub_144444B50`, with separate counters. This is probably inactive vs active **[M]**. The sleep thresholds were not found.

### 3.3 Gravity (X-002)

- `g_phGravity` is a single global. It is set at session init via `phSimulator_SetGravity(&(0,0,-9.8))`.
- Calling the setter also rescales vehicle tuning: `dword_146C31090 = |g|/9.8`, applied over the vehicle pool.
- To change world gravity, **call the setter rather than writing the vector**: a direct write skips that rescale. Per-object gravity factors (e.g. projectiles, W-008) are applied by their consumers.

### 3.4 Collision, materials, filtering

- **Filtering.** Every instance carries a u64 *type* mask (`+0xF8`) and a u64 *include* mask (`+0x100`), both seeded from the archetype. A pair collides when each side's include mask covers the other's type. This is the RAGE convention: **[M]** in general, **[H]** for bullets. Bullets use include mask `0x000004200E1934C2` (W-004/W-005).
- **Materials (X-006).** The `phMaterial` record is 144 B:

  | Off | Field **[string]** |
  |---|---|
  | +36 | friction |
  | +40 | elasticity |
  | +48 | spring constant |
  | +52 | spring damping |
  | +56 | rolling friction |

  Records are looked up by a 16-bit material id via `qword_14A9B33C0` (`sub_1403E1990`) **[M]**. The surface DB is `common:/data/materials` (`mbs_material_database`). **The rule for combining two materials in a contact was not found.**
- **Collision → damage** is handled in gameplay code, not via physics callbacks:
  - vehicles: C-002/C-005;
  - bullets: W-005 (deferred damage queue);
  - explosions: C-005 force pass `0x142545A40`. It splits by target: vehicles go to `sub_142547110`, other objects to `sub_142548340`.

  The generic contact-callback → damage path for prop-on-ped impacts is **open**.

### 3.5 Moving things: teleport, velocity, impulse

- **Teleport (answers M-002, X-005)**: call **vtable slot `+0x178`** with `(ent, &pos, bUpdateWorld=1, bUpdatePhysics=1, bWarp=1)`.
  - On CDynamicEntity and its subclasses this calls vfn `+0x1C0` UpdatePhysicsFromEntity, which warps the phInst (matrix plus broadphase reset).
  - `CEntity_SetPosition_base` `0x14265D960` **does not** move the body. If you call it directly on a ped or vehicle, the physics body stays behind and the entity snaps back.
  - Vehicles additionally fix up the trailer, the wheels and the driving component (`CVehicle_SetPosition` `0x141A57430`).
- **Velocity, force, impulse.** Script exposes only *getters*: Mass, BodyMass, LinearVelocity, AngularVelocity, Gravity, Phys, IsPhysical (X-007).
  - The rigid-body SetVelocity / ApplyImpulse entry points were **not pinned**.
  - `sub_1408002A0`, used by the Q-011 queue, acts on 80-B verlet-style segment records. It looks like a rope or cloth impulse, not a rigid body **[M]**.
  - Best lead for rigid bodies: the callees of `sub_142548340` (explosion → object) and the collider at `phInst+0x38`.
- **Freeze / set mass**: no API was found. Clearing the instance from the level (broadphase remove) or zeroing the collider velocity are possible routes, but both are unverified.

### 3.6 Shape tests

See Q-013 (descriptor, 13 shape kinds, sync/async submit `sub_1400D0610`), Q-014 (line-probe wrappers), Q-015 (none reachable from script), Q-016 (sphere "entities in radius") and F-023 (spot check). Probes respect the same include/type masks as §3.4. Nothing new was added here.

### 3.7 Constraints, ropes, ragdoll, vehicles

- **Rope and constraint pools** are sized at init (`MaxRopeConstraints` → simulator params; X-003). The rope and constraint solver itself was not traced.
- **Ragdoll.** CPedRagdollComponent is component id 56 (pool hash 0x3F0F5EBB). NM-like behaviour parameters such as `rollDownStairs` are read through `sub_144FF7CA0` (X-001). The ragdoll is RAGE frag articulated bodies (`fragInstGta`). The activation thresholds (`CVehicleOverrideRagdollThreshold`) were not traced.
- **Vehicles.** Physics coupling (handling, wheels, damage, explosion force) is covered by **C-001..C-007**. CVehiclePhysicsComponent is component 0. Gravity changes propagate to vehicles via X-002.

## 4. Threading rules for mods

- The simulator step runs on the **main thread** inside CScene and fans out to 8 worker jobs. The level is protected by `g_phLevelLock` (`dword_14AAD4568`).
- **Safe points** for reading or writing instance state:
  - immediately before `sub_142671D70`;
  - after `CPhysics_Update` returns.

  Never mutate instance state from a task-graph job or another thread while `phSimulator_UpdateInternal` runs.
- Handle lookups on other threads should take `g_phLevelLock`, or at least tolerate generation mismatch.

## 5. IDB names added (all behavioural unless noted)

| Address | Name |
|---|---|
| `0x1459B2640` | `phSimulator_SetGravity` |
| `0x1459B27D0` | `phSimulator_StoreGravityVec` |
| `0x14390B4A0` | `CPhysics_Init_Case2` |
| `0x14390DF70` | `CPhysics_Update` |
| `0x140AC6A10` | `phSimulator_UpdateGlobal` |
| `0x140AC6A20` | `phSimulator_Update` |
| `0x1406CB9D0` | `phSimulator_UpdateInternal` |
| `0x1406CCCD0` | `phSimulator_CollidePass` |
| `0x14444E0E0` | `phSimulator_CollideJobs` |
| `0x1406CBC70` | `phSimulator_PushOutLoop_max10` |
| `0x14444D390` | `phSimulator_Init` |
| `0x14444E0B0` | `phSimulator_InitWorkerCount` |
| `0x141DB2DB0` | `phLevel_Init` |
| `0x145C0C480` | `phLevel_ctor_guess` |
| `0x140A858E0` | `phLevel_AddObject` |
| `0x1451C3730` | `phLevel_AssignHandle` |
| `0x14265D960` | `CEntity_SetPosition_base` |
| `0x1452AE150` | `CDynamicEntity_SetPosition` |
| `0x141A57430` | `CVehicle_SetPosition` |
| `0x1452AE040` | `CObject_SetPosition` |
| `0x1401E0FD0` | `CDynamicEntity_UpdatePhysicsFromEntity` |
| `0x141A3A870` | `CPed_UpdatePhysicsFromEntity` |
| `0x1401E1A20` | `CVehicle_UpdatePhysicsFromEntity` |
| `0x144896800` | `phMaterial_LoadText` (keys **[string]**) |
| `0x1448968E0` | `phMaterial_SaveText` (keys **[string]**) |
| `0x1403E1990` | `phMaterial_LookupById_guess` |

Globals:

| Address | Name |
|---|---|
| `0x14ABBF348` | `g_phLevel` |
| `0x1490905C0` | `g_phSimulator` |
| `0x146DD5290` | `g_phGravity` |
| `0x146DD5D7C` | `g_phGravityMag` |
| `0x14AAD4568` | `g_phLevelLock` |
| `0x14A9B33C0` | `g_phMaterialMgr_guess` |

The IDB was not saved.

## 6. Open questions (next probes)

1. **Solver.** Decode the iteration count, integrator (symplectic Euler?) and sleep thresholds inside `sub_1406CBEB0` / `sub_144BACC70` / `sub_1406CC8B0`.
2. **Rigid-body impulse and velocity setters.** Follow `sub_142548340` and the collider object at `phInst+0x38`.
3. **Bound types.** Decode the phBound type enum and per-type vtables; check whether the kinds 8 and 10 handled in `sub_141342D30` are capsule and plane.
4. **Contacts.** Find the material combine rule and the contact → damage callback for generic props.
5. **Broadphase.** Confirm the algorithm: SAP vs AABB tree in the 136-B object.
6. **Physics-adjacent manager `qword_14A95DEE0`.** Its pools at `+336` and `+134144` hold records carrying level handles (`+56`) and gate on `inst+342 == 1`. Likely the frag cache or articulated-body manager **[L]**.
