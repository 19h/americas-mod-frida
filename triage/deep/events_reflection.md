# Events, reflection/type registry, parser metadata, script binding (deep pass V)

- **Database and image.** DB `db5572009a4f`; image `game/game_scarlett_master.exe` (sha256 `e95020b2…8993`).
- **Ledger entries.** V-001..V-008 in `/media/null/ares/gta6/mod/findings.md`. Each entry carries its own evidence and provenance, so this report only summarises them.
- **Layouts.** Struct layouts are in `types/events_reflection.h`. Every field there is annotated with its offset, an evidence address and a confidence level.
- **Tables:**
  - `refl_types.tsv`: one row per reflected type (stub VA, name hash, name, size, align, sig flags, member count, vtable).
  - `refl_members.tsv`: one row per member (owner, index, offset, member hash, name, type, subtype, raw record bytes).
  - Both are produced by `refl_extract.py` (sha256 `d56178bb…`). Names are joined from the H-workstream dictionaries `hashcrack/cracked.tsv` and CodeWalker `metanames.tsv` (H-002/H-003); a name's confidence is the one recorded in `cracked.tsv`.

## 1. Reflection / parser registry (V-001..V-004)

RAGE's parser metadata and its runtime type registry are the same mechanism here.

1. **Static stub in `.data`.** Every reflected type has one, and there are about 19,178 of them:
   - `{cached*, sig*, u32 nameHash, u32 size, u16 flags, u32 memberOffset[n]}`.
   - The name hash is `joaat` of the **case-preserved** name, with `::` replaced by `__`. Example: `fwConfigManager__fwPoolSizeEntry` = `0x239608BB`.
2. **Signature blob.** It is packed and unaligned: `{u8 flags; u16 n; u16 recOff[n]; [vtable*]; [base*, memberType*[n]]}`.
3. **Member record.** The common part is 0x28 bytes:
   - `+0x10` offset, `+0x18` member name hash (also case-preserved joaat), `+0x1C` type, `+0x1D` subtype.
   - The type codes match GTA V's `parMemberType`. Verified codes: 0 bool, 5 int, 6 uint, 7 float, 11 string, 12 struct, 13 array, 14 enum, 15 bitset, 16 map.
4. **Lazy creation.** `if (!stub->cached) parTypeRegistry_CreateDescriptor(stub, getTypeFn)` (`0x140C884B0`):
   - It builds a 128-byte `parTypeDescriptor`.
   - It creates one accessor object per member, chosen by type through `parMember_CreateAccessor` `0x140DEEE40`, which switches on `byte_1466DE9D2[3*type]`.
   - It inserts the descriptor into `g_parTypeRegistry` (`0x14ABCD240`), an open-addressing map at `+0x48/+0x4C/+0x50`. Buckets are 16 bytes `{key, desc*}`, hashed with murmur3 fmix32.

**Enumerating every live type at runtime:**

```c
parTypeRegistry *r = *(parTypeRegistry**)0x14ABCD240;
for (uint32_t i = 0; i < r->capacity; i++)
    if (r->buckets[i].key) {
        parTypeDescriptor *d = r->buckets[i].desc;
        // d->nameHash, d->size, d->align, d->classVtable, d->members[0..d->nMembers)
        // each member accessor: ((void**)acc)[1] -> parMemberRecord (offset, nameHash, type, subType)
    }
```

**Static coverage (V-003):**
- 19,178 stubs in total. 16,434 have a sig in the file and 2,744 have a sig that is generated at runtime (in BSS).
- 77,044 member records.
- 870 type names and 13,873 member names resolved with the current dictionaries.

**Worked example (V-008): `CGameConfig`.** Its descriptor gives the named layout behind `g_GameConfig`:
- `ConfigPopulation` at 72
- `Config2dEffects` at 816
- `ConfigModelInfo` at 912
- `ConfigExtensions` at 992
- `ConfigStreamingEngine` at 1040
- `ConfigOnlineServices` at 1064
- `Threads` (map) at 1256
- a run of boolean enum flags from 1272: `AllowCrouchedMovement`, `AllowParachuting`, `AllowStealthMovement`, …

Pool sizes come from the `fwConfigManager::fwPoolSizeEntryArray{ atArray<fwPoolSizeEntry{atHashString PoolName; int PoolSize}> Entries }` shape.

**Sig flag bit 1** (124 types) carries the class's C++ vtable, which `desc+0x10` points to. That gives a name-hash → vtable map for polymorphic metadata and tunables classes (V-004).

## 2. Script class / native binding (V-005)

There is no `(hash → handler)` native table in this build; see S-006. The binding works like this:
- Scripts are organised as classes keyed by a 64-bit hash. `scrThread+0x248/+0x250` is a class map; on a miss the lookup falls back to `program+…` through `sub_140C275F0(thread+0x270)`.
- Methods are 32-byte `scrMethodEntry {nameHash, sigId, flags, slot}` records, found with `scrClass_FindMethodSlot` `0x1412879E0`.
- An engine-side binder such as `sub_1418344A0` follows these steps:
  1. It resolves the class, `scrThread_FindClassByHash64(thread, 0xE5125CB6FB927BAA)`.
  2. For each method it calls `scrNative_RegisterThunk(nativeFn, nameHash, sig, …)` `0x14165D4B0`, which records the function in the vector `xmmword_1498C4840` and returns a handle `idx|0xC0000000`.
  3. It patches the global dispatch table `qword_1474F8708[classBase+slot] = handle|0xFF00080000`.
- Method names include ToString, Dispose, Finalize, GetType, AddHours, WhenAny, Compare and Merge (H-003/H-004). They point to a C#/.NET-like class library compiled ahead of time.
- **Observing natives:**
  - Walk `xmmword_1498C4840`. Each record holds the C++ function and the method name hash.
  - Or break on `scrNative_RegisterThunk`.

## 3. Event system (V-006, V-007)

- **Event objects** come from pools:
  - `g_CEventPool` `0x14AB5D008`, element size 0x1F0
  - `g_CEventNetworkPool` `0x14856E300`, element size 0x1E0, 900 slots
  - a small `CEventEngine` pool owned by `qword_1477B1688`
- **Event fields:**
  - `+0x10` is the event type: the lowercase joaat of the GTA V-style enum name. Example: `0xE1BAF876` = `event_network_script_event`.
  - The vtable protocol is: dtor, Clone, IsSame, GetPriority, …, GetScriptData(out, size) at `+0x38`, CanEvict at `+0x40`, RemovesSameType at `+0x48`.
- **Groups.** There are 10 global `CEventGroup` singletons, created by `CEventGroups_CreateAll` `0x145BD8FE0`. That function is registered as a frame-task node (`sub_141C86590`, hash `0xC0FDF1EE`).
  - Each group is a 32-slot queue with a free list, an active-index list and eviction by priority.
  - Each group has a per-event-type listener hash table.
  - Each group has an embedded deferred buffer.
- **Adding an event: `CEventGroup_AddAndNotify` (`0x1426AB1F0`).**
  - If `g_bEventGroupDeferAdds` (`0x14AB7F998`) is set, the event goes to the deferred buffer. The flag is toggled by script update code (`sub_140B1AE10` and `sub_1429DEB90`), so this mode applies while scripts are running.
  - Otherwise the event is inserted into the queue, cloned on insert, under `g_EventGroupLock` `0x14AB7F9A0`. The listeners registered for `event->typeHash` are then called synchronously: `listener->vfn0(listener, event)`.
- **Script-side consumption:**
  - `CEventGroup_GetEventAtIndex(count, idx[], groupType, i)` (`0x1429CE0D0`) maps groupType 0..8 to the globals.
  - `CEventGroup_GetEventData` (`0x1409D42C0`) calls `event->GetScriptData(out, size)` under the lock. It returns 5 when there is no event.
- **Ways to hook or observe events:**
  - (a) Detour `CEventGroup_AddInternal` `0x1426AB300` to see every event entering any group, together with its type hash.
  - (b) Insert a listener node into a group's `+0x290` table for push notification by type.
  - (c) Poll `activeIdx[]` / `activeCount` (`+0x24C` / `+0x28C` for the 32-slot layout). The other layouts use different offsets; see the header.

## 4. Data and event flow

```mermaid
flowchart LR
  subgraph Static[".data / .rdata (static)"]
    STUB["parTypeStub ×19,178\n(nameHash, size, sig)"] --> SIG["sig blob → parMemberRecord[]\n(member hash, offset, type)"]
  end
  STUB -- "first use: 0x140C884B0" --> REG["g_parTypeRegistry 0x14ABCD240\nhash→parTypeDescriptor"]
  META[".meta / .zmt files\n(platform:/data/gameconfig …)"] -- "loaders 0x141621A70 / 0x141795170\nwalk descriptor members" --> OBJ["C++ objects\n(g_GameConfig 0x14ABBEEF0, tunables, cam*Metadata)"]
  REG --> OBJ
  OBJ -- "fwConfig_GetSizeOfPool" --> POOLS["entity / component / event pools"]

  subgraph Script["script runtime (AOT native code)"]
    THR["scrThread (0x578)\n+0x248 class map, +0x270 program"] --> CLS["scrClass\n(methods: nameHash, sigId, slot)"]
  end
  BIND["engine binders e.g. 0x1418344A0"] -- "scrNative_RegisterThunk 0x14165D4B0" --> NREC["xmmword_1498C4840\n(native records)"]
  BIND -- "dispatch[base+slot]=handle" --> DISP["qword_1474F8708 dispatch table"]
  CLS --> DISP --> NREC

  GAME["game systems (AI, network, UI, peds…)"] -- "alloc from g_CEventPool / g_CEventNetworkPool" --> EV["CEvent (+0x10 typeHash)"]
  EV -- "CEventGroup_AddAndNotify 0x1426AB1F0" --> GRP["10 CEventGroup singletons\n(32-slot queues)"]
  GRP -- "listener vfn0(event) (sync)" --> LIS["subscribers by typeHash"]
  GRP -- "deferred while g_bEventGroupDeferAdds" --> DEF["+0x2A8 deferred buffer"]
  GRP -- "GetEventAtIndex 0x1429CE0D0 / GetEventData 0x1409D42C0" --> THR
```

## 5. Open questions and next discriminating probes

1. **Type codes ≥ 17** (the matrix and vector types) are mapped by analogy with GTA V only. Check: decompile one accessor class per `byte_1466DE9D2` group (vtables `off_14659E6C0`, `off_1465A1360`, …).
2. **Struct members don't link to their type statically.** Struct-typed records hold no stub pointer in the file, so the link is probably resolved at runtime or through the `flags&4` list. Check: decompile `sub_141A40F30` and the struct accessor `sub_140DEEFE0`.
3. **2,744 BSS sigs.** These are generated at runtime, probably for templated arrays and maps. Check: find the writers of `0x149DBE590`.
4. **Event groupType names** (AI, network, error, UI, …). Check: decompile the large group ctor `sub_141DD2C50` (0x8CF8 bytes); also take a runtime snapshot of `activeCount` per group during known gameplay.
5. **`sigId` semantics** for script methods, and the class-base allocator `sub_1453D3CE0`.
6. **Frame position.** Event adds are synchronous and so happen at the producer's point in the frame. Consumption happens during the script tick (`sub_140B1AE00/10`, CTheScripts; G-005). Exact ordering against other updates belongs to the L workstream.

## 6. IDB changes made

Renames (strong evidence, cited per V-entry):

| Name | Address |
|---|---|
| `parTypeRegistry_CreateDescriptor` | `0x140C884B0` |
| `parTypeDescriptor_ctor` | `0x140C88520` |
| `parTypeDescriptor_InitFromStub` | `0x140C88700` |
| `parTypeRegistry_Insert` | `0x140C885D0` |
| `g_parTypeRegistry` | `0x14ABCD240` |
| `parMember_CreateAccessor` | `0x140DEEE40` |
| `scrClass_FindMethodSlot` | `0x1412879E0` |
| `scrMethodEntry_Init` | `0x14129D500` |
| `scrNative_RegisterThunk` | `0x14165D4B0` |
| `scrThread_FindClassByHash64` | `0x141C03370` |
| `CEventGroup_AddInternal` | `0x1426AB300` |
| `CEventGroup_AddAndNotify` | `0x1426AB1F0` |
| `CEventGroup_GetEventAtIndex` | `0x1429CE0D0` |
| `CEventGroup_GetEventData` | `0x1409D42C0` |
| `CEventGroups_CreateAll` | `0x145BD8FE0` |
| `g_CEventPool` | `0x14AB5D008` |
| `g_CEventNetworkPool` | `0x14856E300` |
| `g_bEventGroupDeferAdds` | `0x14AB7F998` |
| `g_EventGroupLock` | `0x14AB7F9A0` |

Three of these overwrote names that another deep-pass agent had just assigned:

| Address | Earlier name | New name |
|---|---|---|
| `0x1412879E0` | `scrType_FindMember` | `scrClass_FindMethodSlot` |
| `0x14129D500` | `scrMember_Init` | `scrMethodEntry_Init` |
| `0x14165D4B0` | `scrNative_RegisterRecord` | `scrNative_RegisterThunk` |

No bytes were patched and the IDB was not saved.
