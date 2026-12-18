# Q deep pass: script runtime, world queries and physics

This covers DB `db5572009a4f` (`game_scarlett_master.exe`, base 0x140000000) and the offline dump `ext/early_xmas/game_scarlett_master.exe.c`. Ledger entries: **Q-001 … Q-008** in `mod/findings.md`. Types are in `triage/deep/types/script_queries.h`.

Confidence labels: **H** means proven by decompile/disasm, **M** means a consistent inference, **L** means a lead only.

## 1. Script execution (settled)

| Item | Finding | Ref |
|---|---|---|
| Interpreter | `scrVM_Interpret` 0x143DE2550: a 530-case switch. The opcode is `(u16)(raw16*0x3315)`; operands decode as `((b^K[i])*0x6D)&0xFF`. This supersedes S-006 ("no VM"). | Q-001 H |
| Call path | `CTheScripts` element `sub_140B1AE00` → `scrThread_UpdateAllThreads` 0x143DEC110 → `GtaThread_Update` → `sub_143DE1000` → `scrVM_CallMethod` 0x143DE1F10 → `scrVM_Interpret` | Q-002 H |
| VM context | TLS[0]+0x1478: `+0x10` state, `+0x48` code, `+0x50` frame, `+0x58` limit, `+0x60` depth, `+0x90` eval top | Q-002 H |
| Program contents | A managed-style type system. Each type descriptor is 136 B (built-ins at 0x14ABC3CB0), with 32-B member records at `type+40`/`+48` and a method table at `+88`. A program's module list is at `+328`/`+324` (24-B entries). | Q-002 H/M |
| Script files | `game/script.rpf` and `pack/story000/story000_script.rpf` are RPF9, encrypted. They are not extracted, because no local tool exists. | T-002 |
| Globals/statics | Per-thread statics are at `thread+0x2C0` (a buffer of `prog+0x118` bytes), with the GC pointer bitmap at `+0x2C8`. **No GTA-V-style global block was found.** Object state lives in the GC heap `ymmword_14ABCE178` (2 MiB), and every native applies a card-mark barrier. | S-005, Q-005 M |
| Native API | 2,130 `scrNative_RegisterRecord` sites. Each is bound per (type hash64, member joaat32, sig) into `module+0x58[base+slot] = id|0xFF00080000`. The ABI is `void impl(u64 **ctx)`. 2,119 are extracted to `natives.tsv` (368 named, 28 literal class keys). | Q-003/Q-004 H |
| Handle ↔ entity | A script object holds a **pool handle at `obj+16`** (`idx:17|type:5|gen:10`, the same format as `fwEntity+0x9C`). `GetPed` resolves it against `g_PedPool`. `GetGuid` (`sub_143190600`) builds a 16-byte GUID from `ped+0x9C` with kind tags 0–7. | Q-005 H |

The IDB names follow V-005/F-018: `scrClass_FindMethodSlot` 0x1412879E0, `scrMethodEntry_Init` 0x14129D500, `scrNative_RegisterThunk` 0x14165D4B0, `scrThread_FindClassByHash64` 0x141C03370.

### 1a. Where binding and execution happen (Q-009)

- **Bind, once per session.** CTheScripts init `sub_1429DEB90` (case 0x20) runs in this order:
  1. `scrThread_AllocateThreads`.
  2. `sub_142BB6D10`, which loads the core program `0xB407AF85` into module `qword_147BDD7A8`.
  3. The class binders, in three fan-outs: `sub_145C600B0` (16), `sub_145C631D0` (12) and the callback `sub_145C60010` (17).
  4. The per-thread `sub_141C03370` binders (V-005).
- **Execute, every frame.** The CTheScripts update element runs `scrThread_UpdateAllThreads` → `scrVM_CallMethod` → `scrVM_Interpret`. Natives are dispatched through the tagged ids in the module tables.
- **Conflict with V-005.** V-005 reads the runtime as ahead-of-time compiled ("consistent with S-006"). That conflicts with Q-001, where a 530-case interpreter is decompiled and reached from the thread update. Both can hold: the AOT-style class library carries bound natives, and the bytecode runs in `scrVM_Interpret`. A breakpoint on `scrVM_Interpret` during play settles which it is.

### 1b. Engine-facing API classes (Q-010, `binder_classes.tsv`)

| Class (key64 / binder) | Rows | Role (from named members) |
|---|---|---|
| 0x21C308508B7B3B75 | 211 | physics body / skeleton parts: FindPart, Bound*, Linear/AngularVelocity, BodyMass, Gravity |
| 0xB30B53CAF6C4E2A4 | 109 | ragdoll / behaviour: InRagdoll, NewBody, RequestClipSet |
| 0x48363E46BAB4388F | 107 | ped-reference blackboard: GetPed, Get/SetGuid, Get/Set Bool/Float/Int/Hash |
| `sub_141D7B380` | 129 | scene/sequence: Load, IsRunning, GetPed, GetVehicle, IsEntityInVolume, SetTransform |
| `sub_145DD13A0` (0xA133426C5A93024C) | 7 | entity reference: Is/Get Ped/Vehicle/Object |
| `sub_143EDA340` ×3 | 58 each | blackboards: Add/Get Bool/Float/Guid/Transform/String/Time |
| 0x009914FA3C573CB2, 0x87BBB97303D3F9DD, `sub_145DCED50` | 24/17/33 | anim network params, tags and events |
| `sub_145D310B0` ×4 | 49 each | environment: GetRain, GetWindDirection, GetLod |
| `sub_141ED5120` | 66 | data/asset store: Query, ComplexQuery, LoadAsync |
| `sub_1444CF5E0`, `sub_145C1CA10`, `sub_143213B50`, `sub_145C90E40` | 12/8/5/48 | game flow / UI / input |

There is **no camera, spawn, raycast or spatial-query class** among the 2,119 bindings; 368 of them are named.

The fwScriptGuid hash 0x7311A8D7 site `sub_145C8FE20` was not re-examined. The GUID path above goes through `sub_144E6EA40`/`sub_144E6E9F0` instead, and the link between them is unverified.

## 2. World queries and physics (partially resolved)

- **Engine:** in-house. No Havok, PhysX, Jolt or Bullet strings were found (Q-007, E-014).
- **CPhysics** 0x782937BA: init `sub_14390D390` (cases 2, 4 and 32) and shutdown `sub_14390D420`.
  - The init sizes a 280-B element array `xmmword_149090790`.
  - It caps the instance count `dword_149090744` at 32,766.
  - It constructs an 82,360-B object (`sub_145C0C480`, vtbl 0x1466228F0).
  - It references the `fragCacheEntriesProps` pool size, which points to a frag cache. (Q-007 H for the facts.)
- **Physics world candidate:** `qword_14AB6C900`. It is the argument of the per-frame `sub_142E7D530` (L-005 step 13) and of the CPhysics shutdown. Its role is **L-M**.
- *(Superseded by §6: the physics level is `qword_14ABBF348`, and shape tests are located in Q-013/Q-014.)*
- **Shape tests / raycast: NOT LOCATED (as of Q-007).** No probe, ray, shape or LOS member name cracked; 60k compositions were tried (Q-004). The `Bound*` natives on type 0x21C308508B7B3B75 are per-part bound/pose accessors (`sub_1451E9330(skel, part)`), not world queries.
- **Async/LOS lead:** CPedGeometryAnalyser init `sub_145CAD4A0` creates `qword_14760E898`, a pool of 320-B entries sized by config hash 0x180D6F9D (default 512). `sub_1409E3020` uses it as a 24-byte-keyed hash cache (`xmmword_14A952390` buckets). This is a probe-result cache candidate. **L**
- **Spatial search:** no grid or fwScan visible list was found. The available route is pool iteration (E-008/E-009) plus position decode (Q-006). `IsEntityInVolume` (`sub_144C01A10` → `sub_1431618A0`) shows the engine pattern: `sub_144DC3790(&entity[+0x70], out)` followed by a volume test.

## 3. Query recipes (pseudo-C)

```c
/* Common: decode a packed position (entity +0x70, or camFrame +0x30). F-015, Q-006 */
static vec3 unpack_pos(const __m128 *p) {               /* equivalent of sub_144DC3790 (H for layout) */
    const float *f = (const float *)p; uint32_t w = ((const uint32_t *)p)[3];
    return (vec3){ f[0] + 32.0f * (int16_t)(w & 0xFFFF),
                   f[1] + 32.0f * (int16_t)(w >> 16),
                   f[2] };
}

/* A. Entities within a radius (H: pools/handles, M-H: position encoding) */
void entities_in_radius(vec3 c, float r, void (*cb)(void *ent)) {
    fwBasePool **tbl = (fwBasePool **)0x14ABBE7C0;      /* E-009 */
    int types[] = {3 /*ped*/, 2 /*vehicle*/, 4 /*object*/};
    for (int t = 0; t < 3; ++t) {
        fwBasePool *p = tbl[types[t]]; if (!p) continue;
        for (uint32_t i = 0; i < p->capacity; ++i) {
            if ((p->slots[i] & p->usedMask) != p->usedMask) continue;   /* E-008 */
            uint8_t *e = p->storage + (size_t)p->elemSize * i;
            vec3 q = unpack_pos((__m128 *)(e + 0x70));
            if (dist2(q, c) <= r * r) cb(e);
        }
    }
}
/* Run this from the script tick or after the world WAIT (Q-008); pools are mutated by world tasks. */

/* B. Handle <-> entity */
void *ent  = fwEntity_GetFromHandle(h);                 /* 0x1450FB340, E-011 */
uint32_t h = *(uint32_t *)((uint8_t *)ent + 0x9C);
void *ped  = sub_1431939B0(*(uint32_t *)(scriptObj + 16)); /* script ped ref -> CPed, Q-005 */

/* C. Raycast from the camera — PARTIAL: the engine shape-test entry is unknown */
vec3 o   = unpack_pos((__m128 *)(0x14A02CF40 + 0x30));  /* F-015 */
vec3 fwd = /* camFrame matrix forward row: see the R workstream for its offset */;
/* No engine probe API is known. As a fallback, run a ray-vs-bounding-sphere test over recipe A,
   using archetype radius arch+0x2C (V-00x, M) with the archetype at entity+0x20 (E-010, unverified). */

/* D. Visible entity list for the frame — NOT LOCATED (no fwScan / CPostScan list found).
   Proxy: recipe A filtered by the camera frustum (camFrame FOV at +0x50). */
```

## 4. Where scripts, AI and physics run in the frame (Q-008)

`CGame_Update` (L-005) runs update type 2 (L-007):

1. **KICK** of the world task graph, `sub_1404AB570`. The ~109 world nodes (camera, likely AI, anim and vehicles) start on workers (L-008).
2. **CTheScripts**, `sub_140B1AE00`. The VM runs concurrently with the world graph.
3. **WAIT**, `sub_140B18E00`.
4. After the skeleton update, and only when not paused: `sub_142E7D530(qword_14AB6C900)`, the candidate physics step → `sub_142E7D550` and `sub_140C14420`.

## 5. Open items / next discriminating steps

- ~~Decompile `sub_142E7D550`, `sub_140C14420` and the xrefs to `qword_14AB6C900`.~~ Done in §6: it is an impulse queue (Q-011).
- Expand the users of `qword_14760E898` (dump lines 2316918, 14194637 and 14210889). This is now low priority, because the shape-test API is located.
- ~~Filter `natives.tsv` for a probe native.~~ Done: none exists (Q-015).
- Decrypt `script.rpf` and harvest member-name strings to name the other ~1,000 hashes.

## 6. Gap pass (2026-12-09, Q-011 … Q-016)

Section 2 is superseded as follows:

| Former claim (§2) | Now | Ref |
|---|---|---|
| `qword_14AB6C900` is the physics world candidate | It is a **deferred object-impulse queue**. `sub_142E7D550` pops 64-B entries (count at `+116`), resolves them through `g_ObjectPool`, runs a capsule test and applies velocity. `sub_140C14420` → `sub_1454963B0` recentres the bounds of skeletal instances. | Q-011 H/M |
| Physics world unknown | **`qword_14ABBF348`** = the phLevel. It is allocated as 0x141B8 B, constructed by `sub_145C0C480`, and stored at 0x14390B69B in CPhysics init. `+40` points to 16-B slots `{phInst*, u16 gen}`; the handle is `slot | gen<<16`. The phInst user-data entity is at `+72` (valid if `+340` bit 0 is set). | Q-012 H/M-H |
| Shape tests not located | **Located.** The descriptor (~0x5D0 B) has its shape block at `+1184` (13 kinds). Submit is `sub_1400D0610(desc, async)`: sync returns the hit count; async queues on `qword_147ED0450` (ring of 300). Results are 64-B records, and an instance → entity resolver exists. | Q-013 M-H |
| — | Ready-made sync line probes: `sub_1446D14A0` and `sub_1440E1080` (ignore-owner variant). | Q-014 H |
| No probe native | Confirmed: no native reaches the API (call-graph BFS, depth ≤ 8, direct calls only). | Q-015 M-H |
| Spatial search = pool walk only | The engine's own radius query is a **kind-2 sphere overlap** (`sub_14445ABC0(&centre, &radius, results, a4, n)`). The visible-entity list is still **not located**: CPostScan owns two 992-B-record arrays at 0x14765B050 and 0x14765B060 (L). | Q-016 M |

Cross-check: `fwEntityHead.entityType` at +0x30 (48) and `selfHandle` at +0x9C (156) agree with the shape-test consumers, which read `ent+48 == 2` (vehicle) and pass `ent+156` to the component maps.

### 6a. Recipes (pseudo-C; types in `types/script_queries.h`)

```c
/* C'. Camera raycast -> hit entity  (Q-012/13/14). Call from a game/world thread hook. */
typedef uint8_t (*LineProbe_t)(void*, const float*, const float*, ShapeTestResult*, uint8_t);
typedef void   *(*InstToEnt_t)(uint32_t);
LineProbe_t  probe   = (LineProbe_t)0x1446D14A0;
InstToEnt_t  inst2ent = (InstToEnt_t)0x14540D1F0;

alignas(16) float o[4], e[4];
vec3 p = unpack_pos((__m128 *)(0x14A02CF40 + 0x30));    /* F-015 */
const float *fwd = (const float *)(0x14A02CF40 + 0x10);  /* forward, per R workstream; verify */
o[0]=p.x; o[1]=p.y; o[2]=p.z; o[3]=0;
for (int i = 0; i < 3; ++i) e[i] = o[i] + 200.0f * fwd[i]; e[3] = 0;
alignas(32) ShapeTestResult r = {0};
r.instHandle = 0; r.component = 0xFFFFFFFF; r.u40 = 0xFFFF;   /* same pre-init as callers */
if (probe(0, o, e, &r, 1 /* adds include bit 32 */)) {
    void *ent = r.instHandle ? inst2ent(r.instHandle) : 0;     /* fwEntity* or 0 (map geometry) */
    uint8_t type = ent ? *((uint8_t *)ent + 0x30) : 0;         /* 2 veh, 3 ped, 4 obj (E-009) */
    /* r.pos = hit point (world), r.normal = surface normal */
}

/* A'. Entities in radius via the engine broadphase (physical instances only)  (Q-016, M) */
typedef void (*SphereOverlap_t)(const float*, const float*, ShapeTestResult*, void*, int);
alignas(32) ShapeTestResult hits[32];
for (int i = 0; i < 32; ++i) { memset(&hits[i], 0, 64); hits[i].component = ~0u; hits[i].u40 = 0xFFFF; }
alignas(16) float c[4] = {x, y, z, 0}, rad[4] = {R, 0, 0, 0};
((SphereOverlap_t)0x14445ABC0)(c, rad, hits, /*a4 unknown: try 0*/ 0, 32);
for (int i = 0; i < 32 && hits[i].instHandle; ++i) { void *ent = inst2ent(hits[i].instHandle); /* dedupe */ }
/* Fallback that covers non-physical entities: recipe A (pool walk). */

/* D. Visible entity list: NOT LOCATED. Keep the frustum-filtered recipe A. */
```

### 6b. Runtime probes (to promote the M items to H)

1. Break on `sub_1400D0610` and dump `*(u8*)(*(u64*)rcx + 30)` (the kind) and `edx` (async). This confirms the kind census and which kinds run synchronously during play.
2. Call `sub_1446D14A0` with the camera ray (recipe C′). Check that `r.pos` lies on the segment and that `inst2ent(r.instHandle)` equals an entity in the pool table `0x14ABBE7C0[type]`.
3. For that hit, read `*(*(u64*)(0x14ABBF348)+40) + 16*(h&0xFFFF)`. Its `inst+72` should equal the entity, and `inst+340` bit 0 should be set.
4. Put a write breakpoint on `0x14AB6C900+116`, then cause an explosion or melee push next to a prop. The counter should increment and drain the same frame (Q-011).
5. Call `sub_14445ABC0` with radius 10 at the player position, and compare the result set against recipe A. Expect a subset limited to physical entities. Try `a4 = 0` first; if it crashes, trace `sub_1412953A0`.
6. Read the CPostScan arrays at 0x14765B050/0x14765B060 (count at `+4`, data at `+8`, 992-B records) during play. Check whether the count tracks the on-screen entity count.
