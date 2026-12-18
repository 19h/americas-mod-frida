# Streaming, resources and map data → entities (deep pass)

DB `db5572009a4f`, `game_scarlett_master.exe`. Ledger entries T-001 to T-010 in `mod/findings.md`. Types are in `types/streaming_mapdata.h`. Confidence is shown as H (high), M (medium) or L (low). Game data was only read, using `xxd`; nothing was written under `game/`.

## 1. Module registry and asset stores

- **Registry:** `g_strStreamingModules` `0x14ABCD210` (G-008). Modules are added by `strStreamingModuleMgr_AddModule`.
- **Handles:**
  - store-local: `local | moduleIdx<<22` (H);
  - global `strIndex` = `module+8` + local, 28 bits (H).
- **Store layout:**
  - `strStreamingModule` header: 0x38 bytes (T-001).
  - `fwAssetStore` slot pool: `+0x38..+0x60` (T-004).
  - Name map at `+0x80`. MapData uses **64-bit** keys and MapTypes uses 32-bit keys (H).
- **Vtables:** the slot map and the diff of the six vtables are in T-003. The key offsets are:
  - `+0x10` FindByHash
  - `+0x40` Remove
  - `+0x68` GetPtr
  - `+0xA0` GetDependencies
  - `+0xE0` AddSlot
  - `+0xE8` RemoveSlot
  - `+0xF0` IsSlotValid
  - `+0xF8` NumUsed
- **Main stores:**

  | Store | Instance | Vtable | Type id |
  |---|---|---|---|
  | MapData | `0x14A024230` | `0x1461D07F0` | 73 |
  | MapTypes | `0x147C21AC8` | `0x1461D0ED0` | 74 |
  | Txd | `0x14AB42E88` | `0x1461D0050` | 5 |
  | Script | `0x149DD7BC8` | `0x14630AAE0` | 89 |
  | ModelInfo | `0x148FDD128` | `0x146505270` | — |

  The ModelInfo store sits on top of `g_ArchetypePool` `0x1476D5C98`.

## 2. Streaming engine

- **Engine object:** `strStreamingEngine_Get` `0x144D9EDA0` returns `E = &qword_14764B240`.
  - E holds **503 shards × 160 bytes**.
  - Each shard has a double-buffered sparse list of **28-byte entries**, one per active object (T-005).
  - The state field is `entry+26`, bits 5–8, where 5 means loaded.
  - Required or "don't delete" flags are at `entry+25`, mask `0xF1`.
- **API:** listed in T-006. The functions are `strStreaming_RequestObject`, the public `sub_14044A6F0`, `strStreaming_RemoveObject`, ClearRequiredFlags `sub_144F66640`, and the blocking `strStreaming_LoadAllRequestedObjects` `0x141C82B20`.
- **Initialisation:** `CStreaming_Init` `0x141D65F10` configures the engine from `"platformcrc:/data/streaming"`. That string is obfuscated in the binary with `c[i] = b[i] + 0xA0 - i` (T-009).
- **Position in the frame:**
  - CScene is update-type-2 element 6 (L-007). It runs before the world task-graph kick and before scripts.
  - The per-frame pump steps are probably `sub_1422159F0`, `sub_141474E00`, `sub_1409D8EC0` and `sub_1454F5080`. They are seen inside the blocking loader (M).
  - Their skeleton registration was not found. This is an open gap.
- **Threads and DirectStorage:** not reached in this pass.
  - The `xcrdapi`/DStorage path and the decompression workers remain open.
  - The deferred lock-free request ring at `E+92448` points to requests coming from worker threads.

## 3. I/O and the RPF9 format (T-002, T-008)

- **File open:** `sub_140FC2240` creates the file object. The device is chosen by path prefix through `sub_140968480`.
- **Archive and header read:**
  - The archive is built by `sub_140FC2540`.
  - It calls `rpf9_ReadHeader` `0x141FB2600`, which reads 16 bytes and checks the magic `9FPR`.
  - It then reads `hdr[1]` bytes, or in split mode `hdr[2]` bytes plus a tail.
- **TOC layout:**
  - The header is 0x40 bytes of plain fields, followed by tables at offsets computed by `sub_14087AFF0`. The table bases are p1 to p5.
  - The layout was checked exactly against `script.rpf`.
  - For `data.rpf` the formulas cover only the first 0x2340 bytes of the 0xF510-byte resident TOC. The remainder is not yet decoded.
- **Decryption:** no decrypt or decompress step was found between the read and the parse (M).
  - The bytes at 0x40–0x5F are identical across archives, which argues against per-archive encryption.
  - **No key location was found.** If decryption exists, it lives in a device's vt+96 `Read`.
  - The falsification test is in T-008.
- **Pack mount:** `sub_143339340` formats `"%s.rpf"` and the `zmt` metadata name (T-001/T-002 context).

## 4. Map data → entities

```
manifest record --sub_143E5CB50/sub_1423CB290--> fwMapDataStore_SetupSlot (0x140B984A0)
   resolves: imap deps (u64 hashes, ≤32), parent, link1..3 (u64), ytyp deps (u32, ≤31)
   -> slot.links[] + slot.linkDesc bitfields; streaming AABB -> extents (store+0xC8)
request: sub_1423D70D0(idx,prio) recursively requests parent, deps, links
startup: sub_1423D83B0 loads every PERMANENT (+37&0x20) slot, blocks, then builds world AABB
unload : sub_1421C1A00 / sub_1423D8170 / sub_1423CADC0 (also frees StaticBounds 0x14AAD3DA0 by hash)
```

- **Slot def and extents:** the 48-byte slot def and the extents-object layout are in T-007. LOD depth is stored in `state` bits 17–18.
- **Archetypes:** ytyp deps go to the MapTypes slots. Archetypes live in `g_ArchetypePool`. `fwArchetypeManager_GetArchetype(id)` `0x144E929D0` looks one up (T-010).
- **Archetype → drawable:** `archetype+132 & 7` selects the store: Fragment `0x14A92E8A0`, Drawable `0x14A92E7D0` or Dwd `0x14A92E700`. `+88` is the index within that store.
- **CEntity:** `CEntity+0x20` holds the archetype pointer (E-010/F-013).
- **Entity instantiation:** the gap is closed in §9 (T-011). The earlier leads turned out to be the extents "active" bit (`sub_1451C93B0`/`sub_1403030F0`) and the parent→children map (`sub_144FEAE90`).
- **Interiors:** `CMloArchetypeDef` is tested in `sub_144E8B4B0` (H-004). The portals and rooms layout was not reached.

## 5. Query recipes (pseudo-C)

```c
/* helpers */
strStreamingModule *mod(int i){ return ((strStreamingModule**)0x14ABCD210)[i]; }
strIndex toGlobal(fwAssetStore *s, uint32_t h){ uint32_t g; sub_144D9EDB0(s->base.firstIndex,&g,h); return g; }

/* is asset loaded? (store-level) */
bool IsLoaded(fwAssetStore *s, uint32_t h){
    if (!((bool(*)(void*,uint32_t))s->base.vtbl[0xF0/8])(s,h)) return false;  /* IsSlotValid */
    return *(void**)fwAssetStore_GetSlot(s,h) != NULL;                        /* contents */
}
/* engine-level: entry exists and state==5 */
bool IsLoadedEngine(strIndex g){
    if (!sub_144E51F40(g)) return false;
    strInfoEntry *e = strStreaming_FindInfo(strStreamingEngine_Get(), g);
    return e && ((e->prioState >> 5) & 0xF) == 5;
}

/* request asset X by name (MapData: 64-bit key; others: slot +0x10 FindByHash) */
void Request(fwAssetStore *s, uint64_t key, uint32_t flags){
    uint32_t h; struct { uint64_t pad, key; } k = {0, key};
    ((void(*)(void*,uint32_t*,void*))s->base.vtbl[0x10/8])(s,&h,&k);
    if ((h & 0x3FFFFF) == 0x3FFFFF) return;
    sub_14044A6E0(toGlobal(s,h), flags, /*prio*/2);   /* MapData startup uses (2,2) */
    /* optional block: strStreaming_LoadAllRequestedObjects(-1); */
}
/* release */
void Release(fwAssetStore *s, uint32_t h){ strIndex g=toGlobal(s,h); sub_144F66640(g,1); sub_144F665E0(g); }

/* enumerate loaded map data */
void EnumMapData(void (*cb)(uint32_t h, fwMapDataDef*)){
    fwAssetStore *s = (fwAssetStore*)0x14A024230; void *it[1]={s}; struct{void*p;int i;} c;
    for (sub_145350ED0(it,&c); c.p || c.i!=-1; sub_144EAA760(&c)) {
        uint32_t h; sub_144EAA740(s->base.moduleIdx, c.i, &h);
        fwMapDataDef *d = (fwMapDataDef*)fwAssetStore_GetSlot(s,h);
        if (d->contents) cb(h,d);
    }
}

/* archetype for model name: ModelInfo FindByHash (vt+0x10 is pure in ModelInfo -> use the
   bucket table at 0x1476D5CD8: bucket = key % HIDWORD(qword_1476D5CD0); scan keys[], take slots[]) */
void *GetArchetype(uint32_t archetypeHandle){ return fwArchetypeManager_GetArchetype(archetypeHandle); }
```

## 6. Diagram

```mermaid
flowchart TD
  RPF["*.rpf (RPF9 '9FPR')"] -->|sub_140FC2240 open via device prefix| DEV[fiDevice vt+96 Read]
  DEV -->|rpf9_ReadHeader 0x141FB2600| TOC[TOC blob: 0x40 hdr + tables p1..p5]
  TOC --> MOUNT["pack mount sub_143339340 (%s.rpf + zmt meta)"]
  MOUNT --> MAN["manifest records"]
  MAN -->|sub_143E5CB50 / sub_1423CB290| SETUP["fwMapDataStore_SetupSlot 0x140B984A0"]
  SETUP --> DEF["fwMapDataDef slot: links, linkDesc, state, extents"]
  DEF -->|sub_1423D70D0 recursive request| REQ["strStreaming_RequestObject → E shards (503×160B)"]
  REQ -->|worker/IO + pump sub_1422159F0..| LOADED["entry state=5; slot.contents != 0"]
  LOADED --> YTYP["MapTypes deps → archetypes in g_ArchetypePool"]
  YTYP --> ARCH["fwArchetype +88/+132 → Frag/Drawable/Dwd store"]
  LOADED -.gap: instantiation not located.-> ENT["CEntity (ctor 0x1402A8460), +0x20 = archetype"]
  ENT --> WORLD["world / scene graph (CGameWorld init sub_142670F60)"]
```

## 7. IDB edits (renames only, not saved)

| Address | New name |
|---|---|
| `0x144D9EDA0` | `strStreamingEngine_Get` |
| `0x140136980` | `strStreaming_RequestObject` |
| `0x1400E9520` | `strStreaming_RemoveObject` |
| `0x144E4F4F0` | `strStreaming_FindInfo` |
| `0x141FB2600` | `rpf9_ReadHeader` |
| `0x140B984A0` | `fwMapDataStore_SetupSlot` |
| `0x141D65F10` | `CStreaming_Init` |
| `0x141C82B20` | `strStreaming_LoadAllRequestedObjects` |

## 8. Open items

1. ~~Entity instantiation loop (§4 gap).~~ Closed by T-011 (see §9).
2. ~~Position of the per-frame streaming update in the skeleton.~~ Closed by T-013 and T-014.
3. DirectStorage / `xcrdapi` I/O: the factory and queue are found (T-015). The request building and decompression submission (`sub_1428C9CD0` and siblings) are still open.
4. The `data.rpf` TOC beyond p5: see K-001 and K-002 (the K workstream).
5. Interiors: the entity sets and proxy pool are found (T-016). `CPortalTracker`, the rooms/portals runtime structures and `CInteriorInst` are still open.
6. `CGameWorld` / `CModelInfoManager::Init` `sub_145AB7CD0` / INSTANCESTORE `sub_145B6DB70` (not decompiled).

## 9. Gap pass (T-011 … T-017)

### 9.1 imap → CEntity, end to end

```
CMapData (parser object, 1120 B; vtable 0x14655BE00)
  └─ vt[1] CMapData_CreateContents 0x1407B6260 → contents (304 B, vtable 0x14655CE30)
MapDataStore pending-contents list {u32 slot, CMapData*} @0x14A0244B8 / count 0x14A0244B4
  └─ fwMapDataStore_ProcessPendingContents 0x1409D9C30: contents vt+8,+16,+24,+32,+40,+48,+56,+64,+72
       vt+40 = CMapDataContents_ConstructEntities 0x1409DA1D0(contents, slotDef, mapData, slot, jobCtx)
         └─ CMapDataContents_ConstructAll 0x1423D1C50
              ├─ entities   (+208/+216)   → CMapDataContents_QueueEntityJobs 0x141F6E960
              ├─ props      (+328/+336)   → sub_141F6EB80
              └─ grass      (+344/+352)   → sub_141F6EDB0
                 job: CMapDataContents_ConstructEntitiesJob 0x1423D11D0 → ConstructEntityRange 0x1423D0F30
                   for each def: fwMapData_ConstructEntity 0x145453AB0(kind=12, def, slot)
                     arch = fwArchetypeManager_GetArchetypeFromHashKey 0x1400BF810(*(u64*)(def+32))
                     e    = arch->vt[6] CBaseModelInfo_CreateEntity 0x145149980(arch, 12, def[+125])
                              type → factory table 0x148FDCE48: 1 building pool, 2/3 object pool, 5 pool 0x149E58198
                     e->vt+0x48 SetModelId(modelId)
                     e->vt+0x30 InitEntityFromDefinition(e, def, arch, slot)   base 0x140A5DDE0
```

### 9.2 Who runs it, and when

| Context | Path | Notes |
|---|---|---|
| Free-roam frame | world group **10b** `CStreaming_SceneGraphKick` `0x140CA3370` kicks graph `qword_147455E68`. Task **0x97B93543** `0x1422A1F80` runs `0x1409DA140`(graph+2488). Element **13** `0x140470A10` joins. | Concurrent with the world graph (10a) and scripts (10c). Focus = `xmmword_147455B40`; a jump of more than 300 m flushes (`sub_141F69530`). |
| Imap selection | Graph node `0x1422A2C90`: ±0.1 box at the focus → `sub_141088FE0` on the MapData extents (store+0xC8) and the StaticBounds extents | The "box streamer" scan. |
| Loading screen | 50 ms timer `sub_1410D6460` → `0x1409D8E70` → `strStreamingEngine_UpdateGlobal` `0x1409D8EC0` → `strStreamingEngine_Update` `0x1409D9030` → `0x1409D9C30` | Also `Sleep(33)` loops `sub_1421B7070`/`sub_1421B7200` → `sub_1421B7970`. |
| Blocking flush | `sub_142596530`, `sub_141C82B20`, `sub_141E10090` | Loop `strStreamingEngine_Update` until the request queues are empty. |

### 9.3 I/O

- **Local device** (vtable `0x1462FDAE0`): vt+96 = `fiDeviceLocal_ReadOverlapped` `0x140314200` is a raw `ReadFile` at an offset. It does no transform, so TOC decryption (K-002) happens after the read.
- **DirectStorage device** (`qword_1478F5E80 = 0x1462FC550`): the factory is `qword_1478F5E78` from `DStorageGetFactory`, with a 32 MiB staging buffer. Queues are named "fiDeviceDirectStorage" (`0x1428C9460`). Files are opened through `factory->vt+32` (`0x1428C8BE0`).

### 9.4 Interiors

- The `CMloArchetypeDef`, `CMloInstanceDef`, `fwMapData` and `CMapData` reflected layouts are in T-016 and `types/streaming_mapdata.h`.
- Entity sets: `CMapDataContents_ActivateEntitySet` `0x143E53E60` uses the same `fwMapData_ConstructEntity`.
- Interior proxies: pool `qword_149E576C8` (proxy +160 MapData slot, +164 StaticBounds slot). Activation `sub_141744810` → `0x1426648B0` toggles the extents "active" bit 0x80 (`0x1451C93B0` / `0x1403030F0`).

### 9.5 Recipes

```c
// Model name → archetype (64-bit key, see T-012; verify key width at runtime)
int id; void *arch = ((void*(*)(uint64_t,int*,char))0x1400BF810)(key, &id, 0);

// Spawn-like construction from a synthetic CEntityDef (≥144 B, zeroed):
//   *(u64*)(def+32)=archKey; position @+56 (vec3); rotation quat @+16; flags @+72;
//   lodDist @+96; lodLevel @+126; type-override byte @+125 (0 = archetype default)
void *e = ((void*(*)(uint8_t,void*,uint32_t))0x145453AB0)(12, def, 0x3FFFFF /* no slot */);

// Hook points
//   0x145453AB0  every imap / entity-set entity creation (args: kind, def, slot; ret CEntity*)
//   0x1409DA1D0  once per imap placement (contents, slotDef, CMapData*, slot)
//   0x1422A2C90  streaming focus box (xmmword_147455B40) → override to stream around a free camera
```

The recipes are untested: no title run was made (see the "Falsify by" lines of T-011 to T-016).
