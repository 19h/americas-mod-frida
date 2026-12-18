# Crime and wanted system (agent J)

This document covers `game_scarlett_master.exe` (image base 0x140000000) and was built by static analysis only. Evidence is in ledger entries J-001 to J-011 in `/media/null/ares/gta6/mod/findings.md`. The C layouts are in `types/crime_wanted.h`. Confidence levels: **H** high, **M** medium, **L** low.

## 1. How a crime becomes a wanted level and a police response

1. **A producer creates a crime (H, J-005).**
   - Producers include AI and incident events (`sub_141E34880`), native-shaped script handlers (`sub_143E99BC0`), the "+1 star" helper `sub_142367300`, `Wanted_SetLevel` itself, and about 20 other call sites listed in J-005.
   - Each producer calls `Crime_Construct` `0x145834D60` and then `Crime_Init(crime, type, perp, victim, a5, a6)` `0x145750F80`.
   - The type comes from `CrimeInfo_TypeFromEnum` `0x140886630`. It maps a small code enum to a data-driven crime type through `g_CrimeInfoMgr` `0x1498F7FB8`, which is loaded from parser type index 623.
   - Crime names were **not** recovered. The crime records are data and their names are hashed.
2. **The crime is submitted (H, J-005).**
   - `Crime_Submit` `0x141DD72B0` applies vetoes and then calls `Wanted_ReportCrime` `0x142DC30C0`.
   - The jurisdiction is taken from the crime's `+184`. If that is empty, it uses the perpetrator's wanted component `+0xCC00`; the default is `0x11CA4541` ("Law").
   - The crime is then filed in the perpetrator's per-jurisdiction slot at `comp + 0x56F0 + 480*slot`. There are 3 slots.
3. **Witnesses confirm the crime (M, J-009).**
   - The witness component is ped slot 76 (`Ped_GetWitnessComponent` `0x141169B70`), and it remembers crimes.
   - A deferred job, `Witness_ProcessReportsJob` `0x142DCA370`, walks the remembered crimes. For each one it calls `sub_145BDC030`, which calls `sub_141DD7160(perp, witness, report, 1)` and records a last-seen position.
   - A witness can be intimidated (`sub_14223B390`, "SILENT_INTIMIDATED_WITNESS").
   - A witnessed crime adds points through `sub_142DBF060` (J-005).
4. **Points become a level (H, J-001/J-002/J-003).**
   - `Wanted_SetPoints` `0x145828EB0` clamps the points to `g_WantedMaxPoints` and stores them at `comp+0x5F28`.
   - `Wanted_RecomputeLevel` `0x1409B1440` then sets the level, `comp+0x5F2C` (0..6), to the highest L for which `points >= WantedLevels[L].+688`.
5. **A level change fans out (H, J-004).**
   - `Wanted_OnLevelChanged` `0x1456E3A80` posts event type 454. The event holds the old level at `+176`, the new level at `+180` and the ped handle at `+184`.
   - It also plays a per-level audio or music hash, emits the telemetry event "Wanted_Level", and pushes the level to the UI model (J-010).
6. **Incidents drive the response (M, J-006/J-008).**
   - Each jurisdiction slot points at an incident in `g_IncidentPool` `0x14A02CEB8`. The pool holds 42 incidents of 45,760 bytes each.
   - The incident carries its own points, level, aggression, flags and a timer at `+44224`. The HUD reads that timer (J-010).
   - The per-frame tick `PedWanted_Update` `0x1409AF380` refreshes the incidents, expires crimes, recomputes the level and runs timers.
   - Police AI conditions reference incident sieges and CSI pursuit time (J-006).
7. **The episode ends (H/M, J-003/J-008).**
   - `Wanted_Clear(comp, 4, full)` clears the wanted state; it is reached through `Wanted_SetLevel(…, 0)` and `Wanted_ClearForPed`.
   - Closing an incident also ends it: `sub_142DC3C50` calls SetPoints(0, 8).
   - On respawn, `Wanted_ResetAll` `0x142DC1550` runs.
8. **Dispatch (L, J-009).**
   - The skeleton system `0xEF740FF9` ("CDispatchDataManager", plausible) loads the dispatch tables at `qword_14A951628` (136-byte records, sorted by hash) and `qword_14A951638` (72-byte records).
   - The number of units per level, spawning, roadblocks and helicopters were **not** traced. The per-level tuning value has members named `Helis` (+88) and `Vehicles` (+272), which are the likely count sources.

The logic is native C++. Scripts reach it only through native-shaped handlers (J-002/J-003). Which ysc programs call those handlers is unknown, because native hashes are not stored raw in the programs.

## 2. Key structures

| Struct | Where | Key fields |
|---|---|---|
| CPedWantedComponent | ped slot 74; `Ped_GetWantedComponent` `0x144F68B80`; pool `qword_1499AB248` | `+0x10` flags; `+0x56E0`/`+0x56E8` difficulty time and value; `+0x56F0` slots[3] × 480; `+0x5CA4`/`+0x5CA8`/`+0x5D28` nearby-wanted list and meter; `+0x5D2C` clear time; **`+0x5F28` points; `+0x5F2C` level**; `+0x5F30` previous level; `+0x5F34` reason; `+0xCC00` jurisdiction |
| Crime | `Crime_Construct`, vtable `0x1463B7340` | `+184` jurisdiction, `+192` type, `+240/+264/+288` perpetrator, victim and third refs (handles at +16 within each ref), `+320` position, `+336` info, `+344` points (i16), `+352` id, `+372` time |
| Incident | `g_IncidentPool` | `+11088` jurisdiction, `+44200` flags, `+44224` timer, `+45552` points, `+45604` level, `+45636` closed |
| Wanted tuning | `g_WantedTuning` `0x14A020540`, reflected type `0xD7D55D9C` | `+0` `WantedLevels` map (728-byte slots; the value is reflected type `0x9B7E21C4` with the threshold at `+688`) |
| Globals | | `g_WantedMaxPoints` `0x14A0206C8`, `g_WantedMaxLevel` `0x14A0206CC` |

Reason codes passed to SetPoints and Clear: 4 means script or direct, 8 means the incident closed, and 3 and 5 trigger the escalation helpers (J-004).

## 3. Mod recipes

- **Read the level:** `*(u32*)(Ped_GetWantedComponent(ped_handle) + 0x5F2C)`. Read the points from `+0x5F28`.
- **Set the level:** `Wanted_SetLevel(ped, L, 1, 1, 1)` `0x142367480`. This is what native `0x88C97E5E37D82C5F` calls.
- **Clear the level:** `Wanted_SetLevel(ped, 0, …)`, or `Wanted_ClearForPed` `0x1423679F0`.
- **Cap or disable:**
  - `Wanted_SetMaxLevel(0)` `0x14582F080` (native `0x11DC91E6D75B42D3`) or `Wanted_SetMaxPoints` `0x14599C200`.
  - Alternatively, write the per-level thresholds in memory.
- **Suppress crimes:** hook `Crime_Submit` `0x141DD72B0` and return before it calls `Wanted_ReportCrime`.
- **Suppress witness reporting:** hook `Witness_ProcessReportsJob` `0x142DCA370`.
- **Suppress dispatch:** open; no verified hook yet.
- **Frame placement:** `PedWanted_Update` runs inside the ped component update (`sub_143FED900` → `sub_143FEDB90`/`sub_143FEDF20` → `sub_1409AF340`).

## 4. Open items

- Crime type names and the crime-info record layout. The 2,856-byte records each hold variants of 264 bytes. The reflected candidates are `0x146A999E8` and `0x146A99FE0`.
- The seen/hidden state, the search-area radius and evasion. The reflected names `LastSpottedDistance`, `TimeEvadingForMaxValue` and `Decay` exist (J-007), but the code readers were not traced.
- Dispatch spawning, units per level, roadblocks and helicopters.
- Several level audio hashes are uncracked (J-004). Bounties were not found.
- Which scripts call the wanted natives.
