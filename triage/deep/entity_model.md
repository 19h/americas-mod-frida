# Entity data model, components, archetypes and query recipes (deep pass D)

| | |
|---|---|
| Binary | `game_scarlett_master.exe`, IDB `db5572009a4f`, image base 0x140000000 |
| Offline dump | `ext/early_xmas/game_scarlett_master.exe.c` (same binary, S-001) |
| Ledger | `findings.md` D-001..D-008, building on E-003..E-013, Q-005/Q-006, H-003/H-004 and F-015/F-016 |
| C types | `triage/deep/types/entity_model.h` |
| Generated tables | `comp_registry.tsv` (shared ids), `comp_registry_typed.tsv` (ped, vehicle and object maps), `comp_access.tsv` (587 accessor sites), `vt_centity.txt` |

Confidence uses H (high), M (medium) and L (low).

Component names come from `cracked.tsv` with confidence confirmed or plausible. They are corroborated by the alphabetical id order (D-004/D-005). Capitalisation of joaat names is generator output and not evidence (F-016): read `CobjEctDoorComponent` as `CObjectDoorComponent`.

## 1. Top-down shape

```
g_EntityPoolsByType[15] @0x14ABBE7C0  (fwBasePool*, by type byte)          E-009
 ├─ [2] Vehicle pool 0x14ABBE8C8   CVehicle  (vt 0x1461F7650)
 ├─ [3] Ped pool     0x14ABB6918   CPed      (vt 0x1462F7170, 0x100 B)
 ├─ [4] Object pool  0x14ABBE2E8   CObject   (vt 0x14633E180, 0x110 B)
 └─ [1,5,6,8,9,12,13,14] buildings, interiors, portals, lights, batches …
                 │ entity+0x9C handle = idx | type<<17 | gen<<22
                 ▼
 g_EntityTypeComponents[type] @0x14ABBF3B0 (0x238-B records)   shared ids 0..67   D-004
 PedComponentMap      @0x14ABBEEB8   77 ped-only component pools                  D-005
 VehicleComponentMap  @0x14ABBDFD0   51 vehicle-only pools
 ObjectComponentMap   @0x14ABBE010   31 object-only pools
                 │
 entity+0x20 → fwArchetype ← GetArchetype(modelId) 0x144E929D0                    D-002/D-006
 g_LocalPlayerPed @0x14AB56E38 (CPed*)                                            D-007
```

The entity classes are thin (0xE0–0x110 bytes): a transform, the archetype, flags and the handle. All gameplay state lives in component pools, which are keyed by the entity's pool index and looked up through the handle.

## 2. Entity layout and vtable

Field layout: see `entity_model.h`. The essentials:

| Offset | Field | Evidence | Conf |
|---|---|---|---|
| +0x00 | vtable | | H |
| +0x20 | `fwArchetype*` | `0x1451258D0` | H |
| +0x28 | draw handler | `0x140151BB0` | M |
| +0x30 | u8 entity type | `0x144F15270` | H |
| +0x38 | physics instance | `0x1400C3F00`, `0x144E258F0` | M |
| +0x40/+0x50/+0x60 | right / forward / up | `0x14011D0A0` | H |
| +0x70 | position, sector-packed | `0x144DC3790`, `0x14265D960` | H |
| +0x88 | LOD distance | `0x1451256E0` | M |
| +0x9C | self-handle | `0x144F15270` | H |
| +0xA4 | scene node index | `0x142742190` | M |
| +0xB0 | CEntity flags | | M |
| +0xB4 | subtype bits 1..5 | | M |

Position decode (D-003): `world = (p.x + 32*(int16)p.w_lo, p.y + 32*(int16)p.w_hi, p.z)`. This is the same encoding as the camera (F-015).

Vtable slots (byte offsets, D-001):

| Slot | Function | Role |
|---|---|---|
| 0x00 | `0x142742700` | dtor |
| 0x08 | | IsClassId |
| 0x10 / 0x18 | | GetClassId / base GetClassId |
| 0x28 | | type descriptor |
| 0x30 | `0x140A5DDE0` | InitFromDefinition |
| 0x38 / 0x40 | | create extensions |
| 0x48 | `0x1451256D0` | SetModelId |
| 0xF8 | | raw +0x38 |
| 0x100 | `0x1452A2420` | GetFragInst |
| 0x138 / 0x190 | `0x1456ED6D0` / `0x14555F510` | GetPosition |
| 0x170 | `0x14011D0A0` | SetMatrix |
| 0x178 | `0x14265D960` | SetPosition |
| 0x180 | `0x14265D9C0` | SetHeading |
| 0x1A0 | `0x144EAFE00` | transform-changed |
| 0x200 | `0x140151BB0` | remove draw |
| 0x210 | | bound radius |
| 0x218..0x230 | | archetype bounds |

Vtable lengths: fwEntity 53, CEntity 95, CDynamicEntity 124, CPed 125, CVehicle 145, CObject 127, CBuilding 95 slots. CVehicle has 4 extra vtables (E-007).

## 3. Components

Shared lookup (D-004). The accessors are inlined in 587 functions, for example `0x144E7DA80` for id 31 and `0x144DB7B80` for id 21.

```c
EntityTypeComponents *r = (void*)(0x14ABBF3B0 + 0x238*((h>>17)&0x1F));
if (!r->numSlots) return 0;
uint8_t s = r->slotOf[id];                 if (s == 255) return 0;
uint16_t i = r->indexMap[s + (h&0x1FFFF)*r->numSlots]; if (i == 0xFFFF) return 0;
return r->pools[s].base + r->pools[s].stride * i;
```

Type-specific lookup (D-005). An example is ped slot 71 in `0x144302460`:

```c
if ((h & 0x3E0000) != 0x60000) return 0;              // ped
uint16_t i = PedMap.indexMap[PedMap.n*(h&0x1FFFF) + slot]; if (i==0xFFFF) return 0;
return PedMap.pools[slot].base + PedMap.pools[slot].stride * i;  // pools = *(0x14ABBEEE8)
```

Shared ids 0..67 have 64 registered, with pool globals in `comp_registry.tsv`. Key ids:

| Id | Component |
|---|---|
| 1 | fwAttachment |
| 4 | fwSceneUpdate |
| 17 | Blip |
| 21 | Damage |
| 31 | Health (56 B) |
| 35 | Inventory |
| 41 | Model |
| 45 | Persistence |
| 53 | Relationship |
| 59 | Target |
| 66 | Visibility |
| 67 | WaterStatus |

Ped map (77 slots). Key slots:

| Slot | Component |
|---|---|
| 15 | Combat |
| 18 | Core (400 B) |
| 23 | Driving |
| 25 | Equipment |
| 38 | Inventory |
| 44 | Motion |
| 46 | Navigation |
| 50 | Physics |
| 51 | Player |
| 56 | Ragdoll |
| 68 | Stamina |
| 70 | Task |
| 71 | TransportUser |
| 74 | Wanted |
| 75 | Weapon (6448 B) |
| 76 | Witness |

Vehicle map (51 slots). Key slots:

| Slot | Component |
|---|---|
| 0 | Physics |
| 13 | Core |
| 15 | Door |
| 16 | Drivetrain |
| 18 | Engine |
| 23 | HandlingData |
| 43 | Suspension |
| 49 | Weapon |
| 50 | Wheel |

Train components sit at slots 1 and 3–5.

Object map (31 slots). Key slots:

| Slot | Component |
|---|---|
| 0 | DoorInteraction |
| 5 | Door |
| 10 | Physics |
| 11 | Pickup |
| 13 | Projectile |
| 25 | TrafficLight |
| 29 | Weapon |

Component lifecycle:
- The registrations `0x141D35540`/`0x141D344E0`/`0x141D36660` (shared) and `0x145AE57E0`/`0x145AE6A70`/`0x145ADF1D0` (typed) are called from static initialisers.
- Map sizing happens in `0x145AD8050`/`0x145AD7FE0`/`0x145AD7F70`.
- Removal clears the index to 0xFFFF and frees the pool slot (`0x140153750`, `0x14015F2D0`).

## 4. Archetypes

- `GetArchetype(modelId)` is `0x144E929D0`. It checks the bitmap `0x1476D5CC0`, then returns `*(0x1476D5C98 + stride@0x1476D5CA0 * id)`.
- `arch+0x5C` is the model id and `arch+0x60` is the name hash.
- Hash → id goes through the store `qword_14ABCD210[dword_14AB5D128]`, via vfn +0xE0 plus the base index (`0x14258E410`). The store index is runtime-set.
- `arch+0x84 & 7` is the model type. Bit 8 is required for a player-capable ped (`0x142363A00`).

## 5. Local player (D-007)

- `CPed *player = *(CPed**)0x14AB56E38`. It is set by `0x1456FAD00`, which is a registered reference, so it is nulled on destroy.
- Spawn path: `0x1426738D0` → `0x142363A00` → `0x1424A6520`. The last step allocates CPedPlayerComponent from `0x1499AAFF8`, which is ped slot 51.
- The CPlayerInfo object (vtable 0x1465A8200, E-013) is not yet linked to a field. The lead is the ped slot 51 component.

## 6. Query recipes

The pseudo-C below uses absolute addresses: rebase by `actual_base - 0x140000000`.

```c
/* 6.1 iterate all peds / vehicles / objects  (E-008, E-009, 0x143930B00) */
fwBasePool *pool = ((fwBasePool**)0x14ABBE7C0)[type];     // 2 veh, 3 ped, 4 obj
for (uint32_t i = 0; i < pool->capacity; i++) {
    uint32_t s = pool->slotWords[i];
    if ((pool->usedMask & ~s) != 0) continue;              // free slot
    fwEntity *e = (fwEntity*)(pool->storage + pool->elemSize * i);
    /* (paged pools: if pool->pagedBitmap, check page residency first — M) */
}

/* 6.2 resolve a handle → entity  (E-009/E-011) */
fwBasePool *p = ((fwBasePool**)0x14ABBE7C0)[(h>>17)&0x1F];
uint32_t i = h & 0x1FFFF, s = p->slotWords[i];
if ((p->usedMask & ~s) == 0) e = p->storage + p->elemSize*i;   // + generation compare, E-008
/* or call the resolvers listed in E-011 */

/* 6.3 world position (D-003) */
vec4 v = e->posPacked; int16_t sx = ((int16_t*)&v.w)[0], sy = ((int16_t*)&v.w)[1];
world = (v.x + 32*sx, v.y + 32*sy, v.z);       // or call vfn +0x138 / 0x144DC3790

/* 6.4 model hash / id (D-002, D-006) */
uint32_t modelId = e->archetype->modelIndex;   // +0x5C
uint32_t hash    = e->archetype->nameHash;     // +0x60 (M)

/* 6.5 health (D-008) — preferred: call 0x1402BA4E0(e, &cur, &max) */
if (e->type == 3) { d = SharedComp(h, 21); hb = *(HealthBlock**)(*(u8**)(d+0x20)+0x68); }
else              { c = SharedComp(h, 31); hb = *(HealthBlock**)(c+0x10); }
cur = hb->health /*+0x40*/; max = hb->maxHealth /*+0x38*/;

/* 6.6 local player + handle */
CPed *pl = *(CPed**)0x14AB56E38;  uint32_t ph = pl->handle /* +0x9C */;

/* 6.7 player's vehicle — OPEN: ped slot 71 CPedTransportUserComponent (0x144302460)
   and slot 23 CPedDrivingComponent are the candidates; vehicle field offset not pinned. */

/* 6.8 entities near a point — no spatial query API located (E-014, Q-007).
   Fallback: 6.1 + 6.3 with a distance test; scene node +0xA4 (M) indexes
   0x1498E6400/08 and is the lead for a spatial structure. */
```

Script-side equivalents: Q-005 (script ped reference → handle at `this+16`) and Q-006 (`IsEntityInVolume`, which uses the same decode).

## 7. Open items

- Player → vehicle field (ped slots 71/23). **Closed in D-010.**
- CPlayerInfo ↔ ped link. **Closed in D-012:** the per-player record is CPedPlayerComponent; "Player Info" is tuning.
- Model-info store index `dword_14AB5D128`. **Closed in D-013:** it is a runtime registration index.
- Shared ids 6, 7, 9–11, 23, 26, 34, 42, 44, 54 and 62 are unnamed. **Partly closed in D-014.**
- Ped slots 0, 1, 4, 40, 55 and 63 are unnamed. **Ped slot 0 is named in D-014.**
- Vehicle slot 2 (unregistered), 7 and 14 are unnamed. **Vehicle slot 14 is named in D-014.**
- CVehicle slots 124..144 are not mapped. **Partly mapped in D-015.**
- Spatial query.

## 8. Gap pass 5 (D-010 … D-016)

### 8.1 Recipe: local player → vehicle → velocity and model

```c
CPed *ped = *(CPed**)0x14AB56E38;                       /* g_LocalPlayerPed, D-007 */
uint32_t h = *(uint32_t*)((char*)ped + 0x9C);
char *tu = Ped_GetTransportUserComponent(h);             /* 0x144DD7540, ped slot 71 */
CVehicle *veh = (tu && (*(uint32_t*)(tu+0x10) & 0x20)) ? *(CVehicle**)(tu+0x898) : 0;
if (veh) {
    uint32_t vh = *(uint32_t*)((char*)veh + 0x9C);       /* type field 2 => (vh&0x3E0000)==0x40000 */
    float v[4]; Entity_GetVelocityByHandle(vh, v);       /* 0x143195630, D-011, m/s */
    char *arch = *(char**)((char*)veh + 0x20);           /* D-002 */
    uint32_t modelId = *(uint32_t*)(arch + 0x5C);
    uint64_t modelKey = *(uint64_t*)(arch + 0x60);       /* u64! D-013 */
    uint8_t  mtype = *(uint8_t*)(arch + 0x99) & 7;       /* 5 = vehicle, 6 = ped */
    char *seats = Entity_GetTransportComponent(vh) + 0x40;   /* shared id 63 */
    CPed *driver = TransportSeats_GetPedInSeat(seats, 0);    /* script seat -1 == internal 0 */
}
```

Physics-free alternative: `Ped_IsInVehicle(x, veh)` (`0x1403E7DE0`).

### 8.2 Layouts (offsets in bytes)

| Struct | Field | Notes |
|---|---|---|
| CPedTransportUserComponent (vt `0x146377ED0`, pool `0x1499AB230`) | `+0x10` flags (`0x20` in vehicle, `0x800` secondary transport); `+0x890` reg-ref, `+0x898` vehicle; `+0x8E8` secondary transport entity | D-010 |
| TransportSeats (= CTransportComponent `+0x40`) | `+0` driver seat u8; `+2` max seat u8; `+8` layout ptr; `+0x44 + 4*i` ped handle (16 seats, `0x1FFFF` empty) | D-010 |
| CVehicleOccupantComponent (vt `0x1465450A0`) | `+0xC4` count, `+0xC8` → 160-byte seat-state entries (`+0x50` state) | D-010 |
| CPedPlayerComponent (13248 B, pool `0x1499AAFF8`) | `+0xA0` 238-byte identity block (copied from `0x1498489C8`) | D-012 |
| Archetype bucket (88 B × nb at `0x1476D5CD8`, nb = u32 `0x1476D5CD4`) | `+4` n, `+8` u64 keys, `+0x18` u32 ids, `+0x24/+0x28` removed ids, `+0x38` pending n, `+0x3C` lock, `+0x48/+0x50` sorted pending `{u64,u32}` | D-013 |
| Archetype | `+0x38` min-z offset, `+0x5C` id, `+0x60` u64 key, `+0x84&7` store kind, `+0x99&7` model type, `+0x1DC` vehicle class | D-013 |

### 8.3 Runtime probes (statically unresolvable)

1. Is the high dword of `arch+0x60` zero? If so, test `joaat(lower(name))`. Otherwise find the 64-bit name hash (D-013).
2. Which `CPedWantedComponent` field (`+0xCC00` / `+0x5F2C` / `+0xCD84`) is the wanted level (D-012)?
3. Where money/stats live (stat-system globals; not found in components).
4. `g_ModelInfoStoreModuleIdx` value (registration order).
5. The meaning of `tu+0x8E8` (mount vs towed transport).
6. Confirm `Comp46_GetVelocity` units against the position delta (D-011).
