# Entities, pools and world queries: triage report

- DB: `game_scarlett_master.exe`, short hash `db5572009a4f`. Input sha256 `e95020b2…08993`, which matches `game/game_scarlett_master.exe`.
- Date: 2026-12-09. Author: fork agent (entities/pools).
- The ledger entries with full evidence are `findings.md` E-001 to E-014. This file is the condensed map for modders.
- Scratch tools in `mod/triage/`:
  - `crack.py`: joaat dictionary cracker, using about 1.16M strings from the exe plus `words.txt`.
  - `immscan.py`: finds joaat(name) as an immediate in the PE's executable sections. It works offline and avoids IDA script timeouts.
  - `_strings.txt`: `strings -n4` output of the exe.

## 1. Name hashing
- Class and pool names are standard **joaat over the lowercased string**, embedded as 32-bit immediates (E-001).
- Some class-name strings are obfuscated at rest and decoded at runtime (CPlayerInfo constructor, E-013). Hash immediates are therefore a more reliable anchor than strings.

## 2. Pools
| Item | Address | Notes |
|---|---|---|
| Game config, pool-size map | `g_GameConfig` 0x14ABBEEF0 | `fwConfig_GetSizeOfPool(cfg+8, cfg+16, joaat, default)` at 0x1450CEF40 |
| Pool ctor (17-bit index) | `fwBasePool_ctor` 0x1416CBE00 | dtor `sub_1421B9400` |
| Pool ctor (24-bit index) | `fwBasePool24_ctor` 0x141895E90 | dtor `sub_14591EFB0` |
| Master world-pool init | `InitEntityAndWorldPools` 0x145AD76B0 | about 90 per-pool initialisers |
| Teardown | `sub_1421C05D0` | |
| Peds size override | `sub_142241AB0` | Sets dependent pool sizes. Ped count is in `dword_14760E6F8`, vehicle count in `dword_14763B2F0` |

fwBasePool layout (E-008, confidence high):
```
+0x00 u8*  storage            +0x08 u32 elemSize      +0x0C u32 capacity
+0x10 u32  usedCount          +0x18 u8* pagedBitmap (large pools) or 0
+0x20 u64  freeHead (low dword = idx, 0x1FFFE = empty; CAS-updated)
+0x28 u32* slots[capacity]    used slot: bits0-16 = 0x1FFFF, bits17-26 = generation
+0x30 u32  usedMask (0x1FFFF; 0xFFFFFF for the 24-bit flavour)
iterate: for i < capacity: if ((slots[i] & usedMask) == usedMask) obj = storage + i*elemSize
```

## 3. Entity type table and handles (the main hook)
- `g_EntityPoolsByType` (0x14ABBE7C0) is an array of 15 pools, indexed by entity type. The type is the byte at `fwEntity+0x30`, and it also occupies handle bits 17–21.
- Handle layout: `idx(17) | type(5)<<17 | gen(10)<<22`. Each entity stores its own handle at `+0x9C`.
- `fwEntity_GetFromHandle` (0x1450FB340) decodes any handle. `CPed_GetFromHandle` (0x1410CDB50) only accepts type 3.

| type | pool | class (vtable) | elem |
|---|---|---|---|
| 1 | `g_BuildingPool` 0x14A9EC938 | CBuilding (0x1462E3FE0) | 0xE0 |
| 2 | `g_VehiclePool` 0x14ABBE8C8 | CVehicle (0x1461F7650; ctor 0x140A8A8E0) | ? |
| 3 | `g_PedPool` 0x14ABB6918 | CPed (0x1462F7170; ctor 0x141FAE9D0) | 0x100 |
| 4 | `g_ObjectPool` 0x14ABBE2E8 | CObject (0x14633E180; ctor 0x145149B20) | 0x110 |
| 5 | 0x149AAE580 | PortalInst | 0x130 |
| 6 | 0x149E58198 | InteriorInst | 0x400 |
| 8 | 0x149974A98 | PtFxSortedEntity | 0xF0 |
| 9 | 0x14A9EC958 | LightEntity | 0x120 |
| 10 | 0x14A9EC960 | ? | |
| 12 | 0x14A9EC948 | EntityBatch | 0x160 |
| 13 | 0x14A9EC950 | GrassBatch | 0x130 |
| 14 | 0x149974AA8 | VehicleGlassComponentEntity | 0xF0 |

Ped creation: `CPedFactory_AllocAndConstructPed` (0x1424A5CF0). It validates the model id, pops a slot from `g_PedPool` and calls `CPed_ctor`. It then calls `sub_143B6A740` and `sub_143F309E0(qword_1499AAD30, ped)`, which is probably registration into world or scene structures.

## 4. Class hierarchy (from the IsClassId virtual at vtable slot 1; E-006/E-007)
```
fwExtensibleBase (0x87F50B35, vtbl 0x1465283F0)
└─ fwEntity (0x9423CDDB, vtbl 0x146208200, ctor fwEntity_ctor 0x144F15270)
   └─ CEntity (0xB1389614, vtbl 0x1462E68F0, ctor CEntity_ctor 0x1402A8460)
      ├─ CDynamicEntity (0x291DD2F1, vtbl 0x1462E6510, ctor 0x145149BC0)
      │  ├─ CPed (0x94821659)  ├─ CVehicle (0xF820AAA9; 4 vtables share IsClassId)  └─ CObject (0x9CEC50B6)
      ├─ CBuilding (0x42E01BA3) ─┬─ CInteriorInst (0xE56F1D67)  └─ CPortalInst (0x3910DFE8)
      ├─ CLightEntity (0x794D80F0)  ├─ CEntityBatch (0xF34DE615)  ├─ CGrassBatch (0xD66F8E78)
      ├─ CPtFxSortedEntity (0xA279B40D)  ├─ CVehicleGlassComponentEntity (0x5FE8ED09)
      └─ ? (0x6461D6D0, IsClassId 0x1435CA8E0)
```
- There is no CPhysical level.
- CPed is 0x100 bytes and adds no fields to CDynamicEntity. Gameplay state is component-based: for example the `CHealthComponent` pool at `qword_1499AAED8` (56 B elements), and several pools sized by the ped count (E-013).
- A runtime class test is `obj->vtbl[1](obj, joaat("CPed"))`. Slot 2 is probably `GetClassId(out*)`, e.g. `sub_1424DE560` for CVehicle (medium).

## 5. Base field layout (E-010)
| Off | Field | Confidence |
|---|---|---|
| +0x00 | vtable | high |
| +0x20 | archetype pointer? (zeroed by the ctor; analogy with GTA V) | low |
| +0x30 | u8 entity type (pool index) | high |
| +0x34 | u32 flags (initialised to 3; CDynamicEntity ORs in 0x40010000) | high (that it is a flags field) |
| +0x40..+0x7F | transform: rows right (1,0,0), forward (0,1,0), up, **position +0x70** | medium |
| +0x9C | u32 self-handle | high |
| +0xB0..+0xDF | CEntity fields (flags +0xB0/+0xB4, refcounted pointer +0xD8) | medium |
| +0xE0..+0xFB | CDynamicEntity fields | medium |
| +0x100..+0x10F | CObject extra | medium |

## 6. Archetypes and model info (E-012)
- `fwArchetypeManager_GetArchetype(modelId)` is at 0x144E929D0. The model id is 22 bits (`& 0x3FFFFF`). It tests a bit in the bitmap `qword_1476D5CC0` and reads from `g_ArchetypePool` (0x1476D5C98), with stride `dword_1476D5CA0`.
- Archetype fields: `+0x58` is the model id, `+0x5C` the registered index and `+0x60` probably the name hash (low confidence). The registration function is `sub_1403D5CF0`.
- CModelInfo init is `sub_145AB7CD0(2)`. The `CBaseModelInfo` pool is `qword_1498F14D0` (0xC0 B). The ped, vehicle, weapon, time and MLO model-info pool initialisers are near 0x145ABBA20–0x145ABBE20.
- **Open:** the hash → modelId lookup (`GetArchetypeFromHashKey`) has not been found.

## 7. Not found yet / next steps
- **Local player.** CPlayerInfo has constructor 0x141E11890, factory 0x145CD0590 and vtable 0x1465A8200, and is 2640 bytes. No direct global has been identified. Next, check xrefs to vtable 0x1465A8200, the type-3 pool readers `sub_143B221E0`, `sub_143B22760` and `sub_143B228E0`, and the script native for the player ped id (script workstream).
- **Ped → component linkage** has not been traced. Candidate fields are `+0x28`, `+0xA8` and `+0xD8`. `sub_1453DF200(type)` returns `off_1461DF8A8[type-2]` for types 2–4, which looks like per-type component descriptor tables. Follow `sub_1407E3090(desc, ped, 0x8661A111?)` in `sub_142B62B70`.
- **World queries and shape tests**: none found by hash or string (E-014). Route through the raycast and shape-test native handlers.
- `CGameWorld` hash hits in `sub_14589F400` and at 0x1458A2993 have not been analysed.
- Archetype hash map: `sub_14258E410` / `sub_144D9EDB0`.

## IDB changes made (renames and comments only; no byte patches)
- Renamed functions: `fwEntity_GetFromHandle`, `CPed_GetFromHandle`, `fwEntity_ctor`, `CEntity_ctor`, `CDynamicEntity_ctor`, `CPed_ctor`, `CObject_ctor`, `CVehicle_ctor`, `fwBasePool_ctor`, `fwBasePool24_ctor`, `fwConfig_GetSizeOfPool`, `InitEntityAndWorldPools`, `fwArchetypeManager_GetArchetype` and `CPedFactory_AllocAndConstructPed`.
- Renamed globals: `g_EntityPoolsByType`, `g_PedPool`, `g_VehiclePool`, `g_ObjectPool`, `g_BuildingPool`, `g_GameConfig` and `g_ArchetypePool`.
- Repeatable comments were added on `g_EntityPoolsByType` and `fwBasePool_ctor`.
- The IDB was not saved to disk; the analyst decides when to save.
