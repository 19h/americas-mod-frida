# Garages, stored vehicles and vehicle ownership

Binary `game_scarlett_master.exe`, IDB `db5572009a4f`, image base `0x140000000`.
This file is static analysis only. Each claim cites its ledger entry in `mod/findings.md`
(O-001..O-010, plus F-014 for the garage manager init). The C layouts are in
`types/ownership_garages.h`, which passes `gcc -fsyntax-only -std=c11 -Wall -Wextra`.
Function names below are IDB renames made in this pass.

## 1. What is native and what is script

| Layer | Native (exe) | Script (ysc) |
| --- | --- | --- |
| Garage definitions, boxes, doors, per-frame update | yes (O-001..O-004) | opens, closes and configures through natives |
| Vehicle-in-garage test | yes, `Garage_IsVehicleInsideAndPermitted` (O-004) | |
| Store on leaving a script garage | yes, two vehicles per garage (O-003, O-005) | no native respawn path from those slots was found |
| Vehicle snapshot store (model, extras, mods, damage) | yes, id-keyed, max 50 "full" saved records (O-006, O-007) | holds the ids |
| Which vehicles are "owned", personal-vehicle recall/delivery, impound | **no native flag found** (O-009) | yes, very likely |
| Persistence | two save blocks (O-008) | script globals hold the ids (not traced) |

A modder can treat the snapshot store as the inventory backend. "Ownership" is the set of
snapshot ids that a script keeps. It is not a bit on `CVehicle`.

## 2. Garage definitions (garages.meta) — O-001

- The file is `common:/data/garages.meta`. `sub_145A2CF50` loads it with parser type `CGarageInitDataList`.
- Each item is a `CGarageInitData` (48 B) with these fields: `boxes[]` (base, delta1, delta2, ceiling, useLineIntersection), `type`, `name`, `owner`, `permittedVehicleType`, `startedWithVehicleSavingEnabled`, `isEnclosed`, `isMPGarage`, `InteriorBoxIDX` and `ExteriorBoxIDX`.
- `type` names, matched exactly by hash: `GARAGE_NONE`, `GARAGE_MISSION`, `GARAGE_RESPRAY`, `GARAGE_FOR_SCRIPT_TO_OPEN_AND_CLOSE`, `GARAGE_AMBIENT_PARKING` and `GARAGE_SAFEHOUSE_PARKING_ZONE` (values 0..5).
- To add a garage, add an item. If its type is 3, keep the total number of type-3 garages at 30 or fewer, because the slot array is fixed and the index is unchecked (O-005).

## 3. Runtime garages — O-002..O-004

- The array is `g_Garages_data` at `0x14A9E90E8`, with a u16 count at `0x14A9E90F0`. Each `CGarage` is 96 B.
- Enumerate with: `for (i < count) g = data + 96*i`.
- Useful fields:

  | Offset | Field |
  | --- | --- |
  | `+48` | door object handle |
  | `+64` | permitted vehicle-type bitmask, indexed by `veh+250` |
  | `+68` | name hash |
  | `+72` | owner |
  | `+88` | type |
  | `+89` | state |
  | `+91` | script slot |
  | `+92` | flags: `0x02` leave camera alone, `0x20` saving enabled, `0x10` stored |

- `Garages_FindByNameHash` (`0x1429440B0`) and `Garages_FindByScriptSlot` (`0x1429440F0`) return the garage's index in the array.
- Update timing: `Garages_Update` (`0x142943EF0`) runs once per frame. It first clears `g_Garage_PlayerInside` (`0x14A9E90F8`), then sets it again while the player is inside a non-script garage.
- Type 3 with saving enabled works like this: state goes 0→1 when the player comes near. When the player leaves (1→0), `Garage_StoreVehiclesInSlots` captures the two nearest permitted vehicles inside and deletes them.

## 4. Stored-vehicle record `CStoredVehicle` (224 B) — O-006

- `StoredVehicle_StoreFromVehicle(rec, veh, mask)` lives at `0x141C729D0`.
- Header fields:

  | Offset | Field |
  | --- | --- |
  | `+0` / `+8` | mask |
  | `+16` | id |
  | `+20` | `veh+248` |
  | `+24` | model key, from model-info `+736` |
  | `+28` | model-info `+848` |

- Each mask bit adds a section:

  | Mask bit | Section |
  | --- | --- |
  | `0x01` | extras list at `+32` |
  | `0x04` | mod block at `+104`, plus `+160`, a u32 per installed kit slot, up to 185 slots |
  | `0x20` | component values at `+208..+216` |
  | `0x40` | 144-B rows at `+80` |
  | `0x80` | 48-B part rows at `+64` |
  | `0x02`, `0x08`, `0x10` | other sections, semantics open |

- Mods are therefore stored with the record. The exact meaning of most sections beyond model and mods is still open.
- `StoredVehicle_ApplyToVehicle_maybe` (`0x1457DFE60`) writes a record back onto an existing vehicle.

## 5. Snapshot store (owned-vehicle backend) — O-007

- The global is `g_VehSnapshotStore` at `0x14A4B9C28`: `{u32 cap, u32 count, CStoredVehicle** data}`.
- API:

  | Function | Address | What it does |
  |---|---|---|
  | `VehSnapshotStore_Create(veh, mask)` | `0x14594B040` | new record; random unique id; returns id |
  | `VehSnapshotStore_Restore(veh, id)` | `0x145CAE8F0` | recapture into an existing id |
  | `VehSnapshotStore_ApplyToVehicle(veh, id, requireTemp, arg)` | `0x1424EF550` | apply a record to a spawned vehicle |
  | `VehSnapshotStore_Remove(id, onlyIfTemp)` | `0x1424EF5C0` | delete a record |
  | `sub_1424EF650(id, &model, &extras, &key2)` | | read a record's model info |
  | `VehSnapshotStore_CountFullSaved` | `0x14586BC00` | number of full saved records |

- Mask bit 32 marks a record as temporary, so it is not saved. Bit 2 of `+8` marks a "full" record. At most 50 full saved records are allowed; the natives refuse a 51st.
- Script-native handlers (by hash64; the script-side names are unknown):
  - create temporary: `0x22F74E670A7452D6`, `0x7C4A420DE0927E91`
  - create saved: `0xB06B500DCD937238`, with a reduced or full variant
  - restore or promote: `0x2D38D84FA78DE555`, `0xBEDBDBFD91A69E2E`
  - apply: `0x0BD67FB8D7739376`, `0x0C9944B00BBAAA5B`
  - list ids: `0xFDD11D31045E5532`
  - request the model or assets for an id: `0xECAB6CD21D966CC2`, `0x07F708582FFBA237`
- Spawning an owned vehicle from a modder's code:
  1. Read the model with `sub_1424EF650`.
  2. Stream it in and create the vehicle through the normal vehicle-creation path (see `vehicles.md`).
  3. Call `VehSnapshotStore_ApplyToVehicle(veh, id, 0, 0)`.

  Note that `arg` was not traced; 0 is a guess.
- To add a vehicle to the inventory, call `VehSnapshotStore_Create(veh, 0xFFFFFFFF)`. That mask saves a full record and is subject to the cap of 50.

## 6. Persistence — O-008

- **`CSaveGarages`** (vtable `0x1462FBA50`) saves, for each garage, `{NameHash, Type, bLeaveCameraAlone, bSavingVehiclesEnabled}`. On load the flags are re-applied by name hash. Its `SafeHouses[].VehiclesSavedInThisSafeHouse` (GTA V's `CSavedVehicle`: coordinates, model, livery, plate…) is sized but never filled in this build. This finding is medium confidence.
- **`CSavedVehicles`** (vtable `0x1462FBAA0`) saves every non-temporary snapshot as `{id, version=1, crc, bytes[]}`. The serialiser is `VehSnapshot_Serialise` (`0x1424F0CA0`). Records that are not full are saved with mask `0x83`, i.e. model, extras and parts only. On load, every saved record is deleted and then rebuilt from the blobs, so ids are stable across saves.
- The script-garage slots (§3) are not written to the save by these blocks.
- The names of the save blocks themselves are decoded at run time and were not recovered.

## 7. Ownership checks and crime (link to J)

- `Garages_IsVehicleInSavingScriptGarage` (`0x145551F60`) exempts garaged vehicles from two cleanup and marking paths (O-009).
- No native "player-owned" test on a vehicle was found. A stolen-own-vehicle rule would have to come from script or from the tunable `CTaskStealVehicle__Tunables.CanStealPlayersVehicle`. The stats `stolenvehiclesbymethod` and `stolenvehicletype` exist. See the J (crime) section for wanted-level consequences.

## 8. Open items

- Map the script natives to names. This needs the per-program native-table decoding: the table at `+0xA8` has unique values per program, so it is encoded.
- Name the script(s) that hold the owned-vehicle ids. Candidates are `compound*garage`, `compoundlapolillanegrasafehouse`, and the shared/story controllers.
- Find any path that respawns vehicles from the 30×2 script-garage slots.
- Work out the semantics of record sections `0x02/0x08/0x10/0x20/0x40` and of `CGarage+72` owner versus `occupant+96`.
- Recover the save-block name strings (runtime-decoded at `0x1478B2FA0`).
