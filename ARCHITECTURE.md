# game_scarlett_master.exe — top-down architecture (RAGE, Xbox Series)

This document brings together the triage workstreams. It contains no evidence of its own: every claim cites
the ledger entry in `findings.md` that holds the evidence anchors and provenance. Where an entry was later
superseded, this document cites the newest one. Details live in the per-area reports under `triage/` and
`triage/deep/`, and the C layouts in `triage/deep/types/*.h`.

| | |
|---|---|
| Binary | `game_scarlett_master.exe`, sha256 `e95020b2…8993`, IDB `db5572009a4f`, image base `0x140000000` |
| Status | Static analysis only. No claim below has been checked in a running title. Each ledger entry's *falsify-by* step is the runtime test to run. |
| Confidence | **H** = read directly from decompile, disasm or bytes. **M** = strong inference. **L** = lead. |
| Address use | All addresses are absolute at image base `0x140000000`. Rebase with `actual_base − 0x140000000`. |

---

## 0. Conventions you need before reading anything else

| Topic | Rule | Ref |
|---|---|---|
| Name hashing | joaat. Skeleton system, pool, class, component and event names are **lowercased** before hashing. Parser/reflection struct and member names are **case-preserved**, with `::` written as `__`. | F-014, F-018, H-004 |
| Cracked names | `triage/hashcrack/cracked.tsv` holds 5,380 of 52,368 hashes in tiers confirmed / plausible / weak. For lowercase-hashed names, the capitalisation in that file is generator noise and not evidence. | H-004, F-016 |
| World positions | A `vec4` where xyz are local within a 32 m cell and `w` holds two int16 sector numbers. Decode: `world = (x + 32·(int16)lo16(w), y + 32·(int16)hi16(w), z)`. Both the camera (`camFrame+0x30`) and entities (`+0x70`) use this. | F-015, D-003 |
| Handles | `u32 = idx:17 \| type:5 \| gen:10`. Entities store their own handle at `+0x9C`. Script objects store one at `obj+16`. | F-013, E-008, Q-005 |
| Asset handles | Store-local `slot \| moduleIdx<<22`. The global streaming index is 28 bits. | G-008, T-001 |
| Offline dump | `ext/early_xmas/game_scarlett_master.exe.c` is a dump of the **same** binary and can be grepped. It predates the IDB renames. | S-001, F-020 |
| RTTI | Present only for the Xbox Live services library. Game classes are identified by vtable plus IsClassId hash. | F-002, E-007 |

---

## 1. Layer view

```
┌──────────────────────────────────────────────────────────────────────────────┐
│ Script programs (script.rpf, encrypted)  ── bytecode VM scrVM_Interpret        │ Q-001/F-021
│   scrThread ×N (0x578 B) ── class/method binding ── engine "natives"           │ S-004, V-005, Q-009
├──────────────────────────────────────────────────────────────────────────────┤
│ Game layer (C*)                                                               │
│  CGame / gameSkeleton systems: CGameWorld, CStreaming, CTheScripts, CPhysics, │ G-004, H-003/4
│  camManager, CRenderer, CPedPopulation, CVehiclePopulation, CNetwork, Audio … │
│  World task graph (109 nodes on workers) ── CEventGroup ×10                    │ L-008, V-006/7
├──────────────────────────────────────────────────────────────────────────────┤
│ Framework (fw*)                                                               │
│  fwEntity hierarchy + component pools ── fwArchetype ── fwAssetStore/strStreaming│ E-007, D-004/5, T-*
│  fwTimer ×9 ── fwConfig (g_GameConfig) ── parser/type registry (19k types)       │ L-011, V-001..4
├──────────────────────────────────────────────────────────────────────────────┤
│ RAGE core                                                                     │
│  sysIpc threads ── sysTaskPool ×4 ── dlDrawListMgr ── grcDevice (D3D12.X)      │ G-006/7, P-001, R-*
│  RPF9 file devices ── Scaleform GFx (AS3) UI ── in-house physics               │ T-008, F-004, Q-007
├──────────────────────────────────────────────────────────────────────────────┤
│ Platform: GameOS / D3D12.X (PresentX, ExecuteCommandLists2X) / DirectStorage   │ P-006, F-019
└──────────────────────────────────────────────────────────────────────────────┘
```

---

## 2. Root globals (the RAGE equivalent of gEnv)

RAGE has no single environment struct. Everything is reachable from this set of singletons.

| Root | Address | What hangs off it | Ref |
|---|---|---|---|
| `g_CApp` | `0x1471273A0` | App state machine (states 0–6) | G-002, L-002 |
| `g_gameSkeleton` | `0x147127458` | Init/shutdown/update system lists, keyed by hash | G-004 |
| `g_fwTimer_Game` | `0x14ABBEF40` | Game time and step; frozen while paused. Eight sibling timers; the system timer is at `0x14A943788`. | L-011 |
| `g_GameConfig` | `0x14ABBEEF0` | `CGameConfig`: pool sizes, population, streaming config. Named layout in V-008. | E-002, V-008 |
| `g_EntityPoolsByType[15]` | `0x14ABBE7C0` | Every entity pool, indexed by type byte (`+0x30`) | E-009, F-013 |
| `g_EntityTypeComponents[type]` | `0x14ABBF3B0` | Shared component pools, ids 0–67 | D-004 |
| Ped / Vehicle / Object component maps | `0x14ABBEEB8` / `0x14ABBDFD0` / `0x14ABBE010` | Type-specific component pools: 77 / 51 / 31 | D-005 |
| `g_LocalPlayerPed` | `0x14AB56E38` | `CPed*` of the local player | D-007, F-022 |
| `g_ArchetypePool` | `0x1476D5C98` | Archetypes (model info) by model id | E-012, T-010 |
| `g_strStreamingModules` | `0x14ABCD210` | About 40 streaming modules and asset stores | G-008, T-001 |
| Streaming engine | `0x14764B240` | 503 shards of 160 B, holding sparse 28-B info entries | T-005, F-020 |
| `g_parTypeRegistry` | `0x14ABCD240` | Runtime type descriptors (name hash → layout, vtable) | V-002 |
| `g_sysTaskPools` | `0x1471BFD00` | 4 worker pools (8/5/1/1 threads) | G-007 |
| `g_camRenderedFrame` | `0x14A02CF40` | Final camera of the frame (camFrame, 0xA8 B) | R-*, F-015 |
| `CViewport*` | `*(xmmword_14A94D9F0)` | grcViewport at `+0x10`. Snapshot ring `[4]` at `0x14A94BBB0`. | P-007 |
| Draw-list manager | `qword_149C3B740` | 128-node render command ring | P-001, F-017 |
| Render-phase manager | `qword_14983C0E0` | 31 render phases | P-002/3 |
| `g_d3dDevice` / main queue | `0x148759D00` / `0x148759FF8` | D3D12.X device and direct queue | R-*, P-006 |
| `sm_Threads` (scripts) | `qword_149DF7858` (+u16 count `0x149DF7860`) | Script threads | S-004 |
| Event groups | created by `0x145BD8FE0` | 10 `CEventGroup` singletons | V-006/7 |
| Physics world (level) | `qword_14ABBF348` | 82,360-B object; slot table at `+40` of `{inst*, u16 gen}`; hit handle `slot\|gen<<16` | Q-012, F-023 (`qword_14AB6C900` is an object-push queue, Q-011) |

---

## 3. Lifecycle

```
start → WinMain 0x145A91BD0 → rage_Run 0x141D109B0
          ├─ rage_AppInit 0x14221EDC0
          ├─ loop: rage_AppFrame 0x144EACC80 → off_146845E20 → fsmMachine_Update(&g_CApp)
          └─ rage_AppShutdown 0x14221EF90
```

| CApp state | What happens | Ref |
|---|---|---|
| 0 | Pre-init | L-002 |
| 1 | `CApp_CoreInit` 0x142240DA0: fwTimer, profiler, `g_GameConfig`, render thread | L-002 |
| 2 | Game init `sub_14081B270`: loading-screen renderer → `CGame_RegisterSkeletonSystems` 0x14589F0E0, then init mask 1 → session init masks 4 and 8 → masks 0x10 and 0x20, map config, one script tick | L-003 |
| 3 | **RunGame**: the per-frame loop in §4 | L-004 |
| 4 | Restart: render flush ×4, shutdown masks 8 then 1, teardown of 11 subsystems, skeleton reset, then back to state 2 | L-003 |
| 5 → 6 | Quit: the same teardown, then exit | L-003 |

The skeleton has 329 init registrations, 570 shutdown registrations and 32 update elements. The init and shutdown
system names are cracked in `cracked.tsv` (H-003/H-004). The full tree is in `triage/scratch/tree.md` (G-005).

---

## 4. One frame, step by step (CApp state 3)

All on the main thread unless marked. Order is as decompiled (L-004..L-010). "World" work in step 5.4 runs on
workers while scripts run on main.

1. **Frame begin** `sub_142246930`: profiler start → `fwTimer_Update` (all 9 timers; dt is clamped to
   about 0.33 ms–1/15 s and scaled by the minimum of 7 time-scale requesters). L-011
2. Frame-time stamp (QPC ring) and marker 1.
3. **`CGame_Update` 0x1421B6CA0**:
   1. Session FSM `sub_141D83960` (cases 0–16).
   2. **Skeleton update type 1** (9 entries): GameModeManager → CPlatform → … → **CNetwork group** → CPersistenceMgr →
      video thumbnails → … L-006
   3. Timed FSM `sub_1428BC4A0`.
   4. **Skeleton update type 2** (18 entries), in order: L-007
      - Misc group → … → **CScene** `sub_1421C1D50`, the streaming/scene step that runs before the world (T-009) →
        deferred-callback ring drain `sub_142B417B0`.
      - **World group:**
        1. **KICK** `0xCFA184D1` `sub_1404AB570`. This starts the 109-node **world task graph** on the worker pools.
           Camera (`camManager_Update` 0x140C6C630), AI, animation and vehicles are believed to run here. Event
           groups are a graph node (`0xC0FDF1EE`). L-008, V-006
        2. `sub_140CA3370` (main, concurrent with the graph).
        3. **CTheScripts** `sub_140B1AE00` → `scrThread_UpdateAllThreads` 0x143DEC110 → `scrVM_Interpret`.
           This runs once per game-timer frame, concurrently with the graph. Event adds are deferred while scripts run
           (`g_bEventGroupDeferAdds`). Q-008, V-007
        4. Two more main-thread elements.
      - Element 11.
      - **WAIT** `0x24F2C141` `sub_140B18E00`: join the graph and drain its callback ring.
      - Remaining elements → group with **Audio** `sub_142431600` → final group.
   5. Post-update: link the scheduler pools so the main thread steals jobs → `sub_1407B5A90` → … →
      **physics-candidate step** `sub_142E7D530(qword_14AB6C900)`, which runs only if not paused → unlink the pools.
      L-005, Q-007
4. **Pre-render** `sub_1423CB230`. In parallel, the **draw-list build task** (thread type 16) runs:
   DL62 → DL32 → phase `vfn+0x70` → DL90 → phase `vfn+0x68 BuildDrawList` ×31 → DL64. Nodes are pushed into the ring
   at `qword_149C3B740`. The viewport snapshot `sub_140A81940` has already been taken after the camera update.
   P-004, P-007
5. **Main↔render handshake** `RenderThread_SyncMain` 0x1423CF6A0: close the queue (state 3) → release KICK → wait for DONE
   (pumping messages) → reopen the queue (state 1) → deferred frees. F-017, L-009
6. Timer (fixed-step mode), transitions to state 4 or 5, then **frame end** (`++frameCounter`).

**Render thread**, one frame behind: run the current render closure → drain the ring (inline, or on the
5 Subrender threads) → BeginFrame/EndFrame → flip → release DONE → end-of-frame delegates. P-005, L-009

**Submit thread** `sub_142481E90`: packet ring of 96 → `ExecuteCommandLists2X` → `WaitFrameEventX` →
**`PresentX`** → `Signal`. Pacing and vsync live here, not in the main loop. P-006, F-019

```mermaid
sequenceDiagram
  participant M as Main
  participant W as Workers
  participant B as DL build task
  participant R as Render
  participant S as Submit
  M->>M: FrameBegin, fwTimer_Update
  M->>M: Skeleton upd 1 (platform, network, persistence)
  M->>M: Skeleton upd 2: CScene (streaming)
  M->>W: KICK world task graph (camera, AI, anim, vehicles, events…)
  M->>M: CTheScripts → scrVM_Interpret (events deferred)
  M->>W: WAIT/join graph, drain callbacks
  M->>M: Audio, physics-candidate step
  M->>B: viewport snapshot → 31 phases BuildDrawList → DL ring
  M->>R: KICK
  R->>R: execute DL nodes (+5 Subrender)
  R->>S: command lists / present packet
  R-->>M: DONE
  S->>S: ExecuteCommandLists2X → PresentX → Signal
```

**Still open (ordering inside the world graph):** decoding the 77 edge calls (`sub_141C864B0`) and cracking the 109
node hashes in `triage/deep/world_taskgraph_nodes.tsv`. L-008

---

## 5. Threads

| Type bit | Thread | Entry | Ref |
|---|---|---|---|
| 1 | Main | `rage_Run` | G-006 |
| 2 | Render | `RenderThread_Entry` 0x1423CEFB0 → `RenderThread_Main` 0x1423CEFE0 | G-006, R-* |
| 4 | Subrender ×5 | dispatch ring `qword_149C3BA30` | G-006, P-005 |
| 8 | Task workers | `g_sysTaskPools` (4 pools) | G-007 |
| 16 | DL build | `sub_143D967B0` | P-004 |
| 0x100 | aiNavThread | — | G-006 |
| — | GPU submit/present | `sub_142481E90` (started by `sub_145CABA60`) | P-006 |
| — | Audio mix/engine (plausible names) | config hashes 0x0AAF0C57 / 0x4DAE2C6C | H-004 |

Threads are created through `sysIpcCreateThread` 0x141AD0FD0, and `sysThreadType_Set` 0x144FAB4B0 sets the TLS type bit. G-006

---

## 6. Subsystems

### 6.1 Entities and components (data model)

```
fwExtensibleBase → fwEntity → CEntity ─┬─ CDynamicEntity ─┬─ CPed     (vt 0x1462F7170, 0x100 B)
                                       │                  ├─ CVehicle (vt 0x1461F7650)
                                       │                  └─ CObject  (vt 0x14633E180, 0x110 B)
                                       ├─ CBuilding ─┬─ CInteriorInst / CPortalInst
                                       └─ CLightEntity, CEntityBatch, CGrassBatch, CPtFxSortedEntity, …
```

This is E-007 and D-001. Unlike GTA V there is **no CPhysical layer**.

- **Entity layout** (D-002/D-003, `types/entity_model.h`):

  | Offset | Field |
  |---|---|
  | `+0x20` | archetype |
  | `+0x30` | type byte |
  | `+0x38` | physics instance (M) |
  | `+0x40/50/60` | right/forward/up |
  | `+0x70` | packed position |
  | `+0x9C` | self-handle |

  Key vtable slots: SetModelId `+0x48`, GetPosition `+0x138`, SetMatrix `+0x170`, SetPosition `+0x178`.
- **Components hold all gameplay state.** The entity struct is thin.
  - Lookup goes from handle to slot to index to pool, in two schemes: shared ids 0–67, and per-type maps.
  - Examples: Health (shared 31), Damage (21), ped Player (51), Task (70), Weapon (75), vehicle Engine (18), Wheel (50).
  - Tables are in `comp_registry*.tsv`. D-004/D-005
- **Archetypes:** `GetArchetype(modelId)` 0x144E929D0. In the archetype, `+0x5C` is the model id, `+0x60` the name hash (M), and
  `+132&7` selects the drawable store. Lookup from model *name* hash is blocked on the runtime store index `dword_14AB5D128`.
  D-006, T-010
- **Lifecycle:** pools come from `InitEntityAndWorldPools` 0x145AD76B0, sized via `fwConfig_GetSizeOfPool`. Peds are
  created in `CPedFactory_AllocAndConstructPed` 0x1424A5CF0. E-002..E-004

### 6.2 Streaming, resources, map data

- **Store vtable** (T-003): `+0x10` FindByHash, `+0x40` Remove, `+0x68` GetPtr, `+0xA0` GetDependencies,
  `+0xE0` AddSlot, `+0xF0` IsSlotValid. The slot order differs from GTA V.
- **Engine:**
  - Request `strStreaming_RequestObject` 0x140136980 (public `sub_14044A6F0`).
  - Remove 0x1400E9520.
  - Blocking load-all 0x141C82B20.
  - Load state is in `entry+26` bits 5–8, where 5 means loaded. T-005/T-006, F-020
- **Map data:**
  - `fwMapDataStore_SetupSlot` 0x140B984A0 builds a dependency graph of parent, links, up to 32 map-data deps and up to 31 ytyp deps.
  - Permanent map data is loaded at startup by `sub_1423D83B0`.
  - **Gap:** the step from loaded map data to CEntity instances was not located. T-007
- **I/O:** RPF9 archives (`9FPR`) are read by `rpf9_ReadHeader` 0x141FB2600. The TOC is decrypted in three stages by `sub_1408EC210`,
  using keys from the in-binary store `0x1466E5900` (K-010, F-029). Payloads are zlib. DirectStorage and decompression were not traced. T-008, H-007

### 6.3 Script runtime

- **VM:** a stack VM, `scrVM_Interpret` 0x143DE2550.
  - The 16-bit opcode is unscrambled by `×0x3315` mod 2^16 and dispatched through a 530-entry table.
  - VM state is at `TLS[0]+0x1478`. F-021, Q-001/Q-002
- **Threads:**
  - Start: `scrThread_StartNewScript` 0x1429DEA20.
  - Update: vtable `+0x18`.
  - Per-thread statics are at `+0x2C0`. There is no GTA V-style global block. Object state lives in a GC heap at
    `ymmword_14ABCE178`. S-004/S-005, Q-005
- **Engine API:**
  - Classes are keyed by hash64. Methods are bound through `scrNative_RegisterThunk` 0x14165D4B0 into the native vector
    `xmmword_1498C4840` and the dispatch table `qword_1474F8708`.
  - 2,119 bindings extracted (`natives.tsv`), 368 named.
  - No camera, spawn or raycast class among the named ones. V-005, Q-009, Q-010
- **Integrity check:** a program's name hash is duplicated, rotated, at `+0x24`. A mismatch sets a flag at
  `qword_1498C1810`. Patching one copy without the other trips it. S-005

### 6.4 Events

- Pools: `g_CEventPool` 0x14AB5D008 and `g_CEventNetworkPool` 0x14856E300.
- An event's type is a joaat hash at `+0x10`. Vtable `+0x38` is GetScriptData.
- There are 10 `CEventGroup` queues. Each has 32 slots with priority eviction, per-type listeners called synchronously,
  and a deferred buffer that is used while scripts run.
- API: `CEventGroup_AddAndNotify` 0x1426AB1F0 → `CEventGroup_AddInternal` 0x1426AB300.
- Script reads go through `CEventGroup_GetEventAtIndex` 0x1429CE0D0. V-006/V-007

### 6.5 Reflection / parser metadata (the route to field-level types)

- There are about 19,178 static stubs: name hash, size, and a signature blob of member records (offset, name hash, `parMemberType`).
- On first use, `parTypeRegistry_CreateDescriptor` 0x140C884B0 builds the descriptor and inserts it into `g_parTypeRegistry`.
- **Static extraction:** `triage/deep/refl_types.tsv` (16,434 types) and `refl_members.tsv` (77,044 members) give named field
  layouts for game data and tunables, and for 124 classes also their vtable. V-001..V-004, V-008, F-018
- Loaders that apply metadata files to objects: `sub_141621A70` (`.zmt`) and `sub_141795170` (`.meta`). F-008, V-008

### 6.6 Camera

- `camManager_Update` 0x140C6C630 iterates the directors at `0x148012930`, then publishes through
  `camManager_PublishRenderedFrame` 0x140F51CB0. The write into the global goes through `camSetRenderedFrame` 0x145DB2BD0.
- **camFrame** (0xA8 B):

  | Offset | Field |
  |---|---|
  | `+0x00/10/20` | right/fwd/up |
  | `+0x30` | packed position |
  | `+0x50` | vertical FOV (deg) |
  | `+0x54/58` | near/far |
  | `+0xA4` | cut flags |

- Getters: `camGetRenderedPosition` 0x144F2B0E0, `camGetRenderedFov` 0x1453D3CD0, and others. R-001..R-010, F-015

### 6.7 Rendering

- **31 render phases.** A phase's vtable has `+0x68` BuildDrawList.
- **Draw-list ring:** 128 nodes of `{next, fn, payload}` per draw-list type, each run inline or on a subrender thread. P-001..P-004
- **grcViewport** (`CViewport+0x10`):

  | Offset | Field |
  |---|---|
  | `+0x080` | jittered projection |
  | `+0x140` | view |
  | `+0x180` | main projection |
  | `+0x1C0` | camera world matrix |
  | `+0x6D0` | near/far/fov/aspect |
  | `+0x6F4` | tan(fov/2) |

  Projection is reversed-Z, right-handed, with row vectors. P-007
- **Device:** created through `D3D12XboxCreateDevice` in `grcDevice_InitClass` 0x142478440. Present happens on the submit thread. R-*, P-006
- **Gaps:** the true GPU pass order (seed functions are not yet mapped to draw-list types), and the Scaleform/HUD and debug-draw entry points. P-008

---

## 7. Data flow

```mermaid
flowchart LR
  RPF[RPF9 archives] --> IO[file device / rpf9_ReadHeader] --> STR[strStreaming engine<br/>503 shards]
  STR --> STORES[asset stores: MapData, MapTypes, Txd, Drawable, Frag, Script, Scaleform…]
  META[.meta / .zmt] -->|parser + g_parTypeRegistry| CFG[g_GameConfig, tunables, cam metadata]
  CFG -->|pool sizes| POOLS[entity + component pools]
  STORES -->|MapTypes| ARCH[g_ArchetypePool]
  STORES -->|MapData ⇢ gap| ENT[CEntity instances]
  ARCH --> ENT
  POOLS --> ENT
  ENT --> COMP[components: health, task, weapon, wheel…]
  STORES -->|ScriptStore| VM[script VM threads]
  VM -->|bound natives| COMP
  VM -->|bound natives| ENT
  ENT --> WG[world task graph: AI / anim / vehicles / camera]
  WG --> CAM[g_camRenderedFrame]
  CAM --> VP[viewport snapshot ring]
  VP --> PH[31 render phases → DL ring]
  ENT --> PH
  PH --> RT[render thread → subrender] --> SUB[submit thread → PresentX]
```

## 8. Event flow

```mermaid
flowchart LR
  SYS[game systems: AI, network, UI, peds] -->|alloc g_CEventPool| EV[CEvent +0x10 typeHash]
  EV -->|CEventGroup_AddAndNotify| Q{scripts running?}
  Q -- yes --> DEF[group deferred buffer]
  Q -- no --> GRP[CEventGroup 32-slot queue]
  GRP -->|sync| LIS[listeners by typeHash]
  DEF --> GRP
  GRP -->|GetEventAtIndex / GetEventData| SCR[script VM]
```

---

## 9. Query cookbook (pointers into the reports)

| Need | Recipe | Where |
|---|---|---|
| Iterate peds, vehicles, objects | walk `g_EntityPoolsByType[3/2/4]`, check slot occupancy | `entity_model.md` §6.1 |
| Handle → entity | `fwEntity_GetFromHandle` 0x1450FB340 | F-013 |
| World position | decode `+0x70` (or call vtable `+0x138` / `sub_144DC3790`) | D-003, Q-006 |
| Health | `Entity_GetHealth(e, &cur, &max)` 0x1402BA4E0 | D-008, F-022 |
| Local player | `*(CPed**)0x14AB56E38` | D-007, F-022 |
| Component of an entity | shared/typed lookup snippets | `entity_model.md` §3 |
| Entities in radius | pool walk plus distance test (no spatial API found) | `script_queries.md` §3A |
| Camera position, orientation, FOV | `g_camRenderedFrame` plus getters | F-015, R-* |
| World → screen | viewport ring slot, view × proj, reversed-Z | `render_pipeline.md` §4 |
| Is an asset loaded / request one | store `IsSlotValid` plus engine state 5 / `RequestObject` | `streaming_mapdata.md` §5 |
| List every reflected type | walk `g_parTypeRegistry` buckets | `events_reflection.md` §1 |
| Observe all events | detour `CEventGroup_AddInternal` 0x1426AB300 | V-007 |
| List every script-bound engine function | walk `xmmword_1498C4840`, or break on `scrNative_RegisterThunk` | V-005 |

## 10. Hook points by purpose

| Purpose | Hook | Thread | Ref |
|---|---|---|---|
| Per-frame tick, before the world | wrap a skeleton update-2 element before KICK (e.g. CScene `sub_1421C1D50`) | main | L-007 |
| Per-frame tick, after the world settles | after `sub_140B18E00` (WAIT) | main | L-007 |
| Script-synchronous logic | wrap `sub_140B1AE00` (CTheScripts) | main | Q-008 |
| Camera override | `camSetRenderedFrame` 0x145DB2BD0 | worker (inside the world graph) | R-*, L-008 |
| Slow motion / pause | time-scale requester slots; `sub_142226A50/A60` | main | L-011 |
| Endless focus / deadeye | `0x144515150(ped, slot, on)` for slots 0 and 1; reapply when the ability object changes | main | A-052..A-059 |
| Overlay drawing | end-of-frame delegate via `sub_141D5A4E0`; or the PresentX site in `sub_142481E90` | render / submit | P-008 |
| Event observation | `CEventGroup_AddInternal` 0x1426AB300 | producer's thread | V-007 |
| Whole-frame bracket | `off_146845E20` (writable app-frame function pointer) | main | G-002 |

**Threading caveat.** Pools and components are mutated by world-graph tasks on worker threads. Read them from the
script tick or after WAIT, and never during the graph from another thread (Q-008).

---

## 11. Gap-pass results (2026-12-09) and what remains open

These results come from static analysis only; none of them has been checked at runtime. Each report has a "Runtime probes" list that would confirm the medium-confidence items. Corrections to §2–§10 made by this pass:

- The physics world is `qword_14ABBF348`. `qword_14AB6C900` is an object-push queue, so drop it as a physics candidate. (Q-011, Q-012)
- The world task graph has 222 nodes, not 109. The camera runs after the scene-update phases. (L-014..L-018)
- Streaming runs on its own graph, `qword_147455E68`, concurrently with the world graph and scripts. (T-013, T-014)
- Model keys are 64-bit. Model lookup goes through `fwArchetypeManager_GetArchetypeFromHashKey` `0x1400BF810`. (D-013, T-012)
- Entity type 10 is the light-emitter-model entity, pool `0x14A9EC960`. (E-015)

| Gap | Status | Key results | Still open |
|---|---|---|---|
| 1 Raycast / spatial | **Mostly closed** | Shape-test descriptor + `sub_1400D0610(desc, async)`, 64-byte hit records. Sync line probe `sub_1446D14A0(_, &start, &end, &holder, flags)`. Physics handle → entity via `sub_14540D1F0`. Sphere overlap `sub_14445ABC0` (M). No script native reaches these. (Q-013..Q-016, F-023) | Visible-entity list (CPostScan lead). 6 shape kinds. Thread safety. |
| 2 World task graph | **Structure closed** | Builder, kick/wait semantics, 3 graphs. Dependencies = explicit predecessors + resource-conflict edges + join counters (`sub_141C864B0` is a list reset, F-024). Ped/vehicle/object/physics node placement. (`world_taskgraph_dag.tsv`, `main_loop.md` §9) | True parallel tiers need runtime probe L-016. 209 node hashes uncracked. |
| 3 Map data → entities | **Closed** | `CMapDataContents_ConstructEntities` → jobs → `fwMapData_ConstructEntity` `0x145453AB0` → archetype `CreateEntity` → entity `InitEntityFromDefinition` (vt `+0x30`) (T-011, F-027). Imap scan around focus `xmmword_147455B40`. | Portal tracker and runtime room/portal structs. DirectStorage request path. |
| 4 GPU / HUD | **Mostly closed** | Stage-id ordered pass sequence (0–192). 1 direct + 4 compute queues. HUD command buffer `0x1492C76F0`, drawn at stage 178. Debug draw compiled out (M). Viewport w/h `+0x720/+0x724`, absolute view matrix. PresentX entry layout. Overlay hooks. (P-009..P-017, F-025) | Per-pass queue assignment. Scaleform draw site. G-buffer stage (L). |
| 5 Player / vehicle / archetype | **Mostly closed** | Ped → vehicle `tu+0x898` (flag bit 5 of `+0x10`). Seats `+0x44+4·seat` (F-026). Velocity `0x143195630`. Player record = ped slot 51. 15 more component names (M). | Name → u64 model key. Wanted-level field (3 candidates). Money/stats. |
| 6 RPF9 archives | **TOC closed** | Three-stage TOC decrypt in `sub_1408EC210`. Stage 1 uses outer key `0x10000001` on the head. Stages 2 and 3 use each archive's section-1 key on the body and tail. All keys are in store `0x1466E5900` (K-010). This decrypts 22/22 archives: 6,534 rows, plus nested `9FPR`. Decrypted offsets were verified against on-disk bytes (F-029). Payloads are zlib (K-003). Recursive expansion gives 4,373 TOCs and 1,255,039 rows (K-011). `name_hash` is MurmurHash3-x64-128 (low qword) of the folded path, resolved by `sub_145305880` → `sub_144F66DE0`. 5,503 names are recovered so far (K-013). | The remaining ~1.01M name hashes need vocabulary. `tail_hash` is unknown. The 1,398 per-entry encrypted leaves (`algo=0x11`, keyids `0x10000029–30`, vtable `sub_1455DC010`) are decrypted by the user's `rpf9_extract.py`. The 746 script programs are extracted and linearly disassemblable (K-015). K-009's "key not in binary" was wrong. |
| 7 Hash vocabulary | **Partly advanced** | The full plaintext-leaf harvest (K-014) produced 50M tokens. Filtering to identifier shape gives 114 new joaat names (FDR ≈ 0.033), with IDB comments at 114 sites. 5,503 archive file names were recovered (K-013). | The task-graph node names (`sub_141C86590`), the render-phase pair `0x779747D8`/`0x10858212` and the method hashes are still uncracked. The script programs, the most likely source of those strings, are behind the K-012 cipher. |

Pre-gap-pass list, kept for reference:

1. **Raycast / shape-test API and spatial queries:** not found. Leads are `qword_14760E898` (CPedGeometryAnalyser cache)
   and the physics world `qword_14AB6C900`. Q-007, E-014
2. **Order inside the world task graph:** 109 node hashes uncracked, edges not decoded. L-008
3. **Map data → CEntity instantiation** and the per-frame streaming update position. T-007, T-009
4. **GPU pass order; Scaleform/HUD/debug draw.** P-008
5. **Player → vehicle link**, CPlayerInfo ↔ ped, and model-name → archetype lookup. D-007, D-006. *Gap pass 5:*
   - Closed:
     - ped→vehicle through `tu+0x898`, and seats through shared component 63 (D-010);
     - velocity (D-011);
     - the player record is CPedPlayerComponent, and "Player Info" is tuning (D-012);
     - key→archetype uses u64 keys and 88-byte buckets (D-013).
   - Still open:
     - the name→u64 key hash;
     - which wanted-component field is the wanted level;
     - money/stats storage.
   - Runtime probes are listed in `triage/deep/entity_model.md` §8.3.
6. **Script semantics.** The per-entry RPF9 encryption (`algo=0x11`) is solved: the user's `rpf9_extract.py`, 1,398/1,398 entries, all 746 programs extracted. All 746 programs are length-decodable (K-015). Still open: opcode names, the string and native tables, and NATIVE index → hash. K-012, K-015, T-008, H-007
7. **About 90% of hashes unnamed.** New vocabulary would need archive contents or runtime-decoded strings. H-004

## 12. Superseded conclusions (read the ledger before relying on older reports)

| Old | Superseded by | Change |
|---|---|---|
| S-006: no bytecode VM | F-021, Q-001 | A bytecode VM exists |
| V-005: AOT-compiled runtime | F-021 | The binding is valid; execution is the VM |
| G-003: `qword_149AB39D8` = render interface | R-*, F-017 | It is a frame timer/profiler |
| F-005: text→prime in the binary | F-010, F-011 | It was a tool-output artefact |
| E-005 hash values | E-006 | Corrected hashes |
| T caveat: the dump is from an earlier image | F-020 | It is the same binary |
| H-003 totals | H-004 | Corrected totals |
| C-002 "×1000" stated as a constant | F-034 | Max health depends on the type byte: 1000 for types 2 and 4, a function for type 3, otherwise 100 |
| D-012 / §11 gap 5: wanted-level field unresolved | J-entries, F-041 | The star level is at `+0x5F2C`, derived from the points at `+0x5F28` |
| L-004/L-011: `byte_147453CC0` is a fixed-step switch | Y-entries | It only chooses where the timer update runs; there is no fixed step |
| L-005: `sub_142E7D530` is a physics-step candidate | Y-007, X-003 | It is a request-queue drain; the physics step is a separate path |
| Q-011: impulse `0x1408002A0` acts on rigid bodies | X-007 | It acts on rope/cloth segments |
| X-002: gravity is a single vector | F-040 | Gravity is stored as a magnitude and a unit direction |
| Z-004 default weather hashes | Z-004 (edited in place), F-032 | Corrected in place; the original values were not kept |

## 13. Gameplay surfaces (gameplay pass, 2026-12-09)

Each area has a synthesis doc and a C header under `triage/gameplay/`. Ledger sections A, C, W, M, Z and N hold the
evidence. The coordinator spot-checks are F-032 to F-037. All of this is static analysis; no value has been confirmed
at runtime.

| Area | Doc / header | Entry points for a mod | Biggest open item |
|---|---|---|---|
| Actor stats and damage (A) | `actor_stats.md` / `types/actor_stats.h` | Player ped `*(CPed**)0x14AB56E38`. Health handler at `DamageComponent+0x20` (F-037). Encoded segments, so write with `Ped_SetHealth` 0x14191D9B0 / `Ped_ChangeHealth` 0x142B83BC0. Stamina at `0x1450DBE50`+0x58. Focus vision and deadeye are ped slot 65 abilities, infinite flag via 0x144515150 (A-054). Damage chain ends at `0x143BA5D00`. Stats in `g_StatsMgr` `*0x14A922F98` (values XORed with their own address). No hunger or thirst system was found. | Armour location; damage type ids; player cash balance |
| Vehicles (C) | `vehicles.md` / `types/vehicles.h` | Health = (1 − `DamageComponent+0x70`) × 1000 (F-034). Velocity `0x143195630`. Handling split into 54 sub-handlings in component slot 23. Player vehicle via F-026 (`+0x898`). | Writer of `+0x70` and the wreck path; power, torque and top-speed fields; whether handling is shared per model |
| Weapons (W) | `weapons.md` / `types/weapons.h` | `CWeapon_FireBullets` 0x142526430: pellet count at `ctx+220`, speed at `info+300` (F-035). Up to 100 `CBullet`s, straight-line line tests, penetration budget. Damage queue applied in `sub_141150770`. Ammo is per ammo-hash map; infinite clip at inventory `+1102`. | Where bullet damage is produced; ricochet and projectile flight |
| World position, blips, markers (M) | `world_markers.md` / `types/world_markers.h` | Heading = atan2(−fwd.x, fwd.y). Teleport via focus `0x14AB56F20`. Blip pool `0x147BC6828`. Waypoint `0x1474FC268` (set = `+0x08` != 0 or `+0x2E`, F-033). Marker manager `0x149AA53B0`. | Zones and area names; interior/room membership; blip style names |
| Weather, clock, daylight (Z) | `weather_time.md` / `types/weather_time.h` | `g_ClockDateTime` 0x14AB5CDC0, `CClock_SetTime` 0x141AB9B20 (F-032). Weather prev/next/blend at 0x14AB46190, `Weather_ForceNow` / `Weather_StartTransition`. Time-cycle frame output at 0x14AB48D40. | Weather and time-cycle variable names; links to the render passes |
| Ownership and garages (O) | `ownership_garages.md` / `types/ownership_garages.h` | Garage array of 96-B records at `0x14A9E90E8` (`Garages_Update` 0x142943EF0). Vehicle snapshot store `0x14A4B9C28`: `VehSnapshotStore_Create` 0x14594B040 makes a 224-B record with a random id (F-038). Save blocks `CSaveGarages` and `CSavedVehicles`. "Owned" status is held by scripts, not as a flag on the vehicle. | Which script holds the owned ids; respawn of stored vehicles |
| Time (Y) | `time.md` / `types/time.h` | `fwTimer_Update`: QPC delta clamped to [1/fps, 1/15 s] and multiplied by the time scale; no fixed step. Game timer `0x14ABBEF40` (dt at `+0xC`). Time scale `0x146DF5B80` is the min of 7 slots at `0x146DD88F0`, or the max when `0x14AB778B0` is set (F-039). Script slow motion via `0x143E957B0`; it is reset to 1.0 while `0x1498F8278` is set. Pause tokens `0x1422269B0` / `0x1459A31D0`. Slot 3 is the special-ability slow motion and slot 5 a vehicle one (Y-009). | Owner of slot 6 and the feature behind slot 5; system-pause meaning |
| Physics (X) | `physics.md` / `types/physics.h` | In-house RAGE `ph*`. Level `0x14ABBF348`, simulator `0x1490905C0`. One variable-dt step per frame before the task graph. Gravity magnitude `0x146DD5D7C` (9.8) and direction `0x149090750`, set through `0x1459B2640` (F-040). Materials are 144-B records. SetPosition vfn `+0x178` with the physics flag warps the body. | Rigid-body impulse/velocity setters; solver internals; shape-type list |
| Crime and wanted (J) | `crime_wanted.md` / `types/crime_wanted.h` | `Crime_Submit` 0x141DD72B0 → `Wanted_ReportCrime` → points `+0x5F28` → level `+0x5F2C` (0–6) via thresholds (F-041) → `Wanted_OnLevelChanged` (event 454). Set level with `Wanted_SetLevel` 0x142367480; cap with `Wanted_SetMaxLevel` 0x14582F080. | Police dispatch per level; seen/hidden and evasion timers; crime type names |
| Navigation (N) | `navigation.md` / `types/navigation.h` | `ScriptRoute_Request` 0x143A8DEF0 (8 slots, F-036). Path server request/poll/result. Navmesh grid of 128 m sectors. Road network `0x14A9E88C0` and nearest node `0x14513BD30`. | GPS-to-waypoint route; navmesh point and line-of-sight queries; cover |
