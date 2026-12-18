# Navigation: navmesh, path server, road network and routes

Binary `game_scarlett_master.exe`, image base `0x140000000`, IDB `db5572009a4f`. This is static analysis only. Ledger entries are N-001 to N-007 in `mod/findings.md`. Types are in `types/navigation.h`, which passes `gcc -fsyntax-only -std=c11`. The IDB names below are agent N's renames; nothing has been saved.

## 1. Navmesh store and grid (N-001, N-004)

- **Stores.** There are two streaming modules:
  - `"NavMeshes"` has two domain slots in `xmmword_14A9E8898`. It is created by `sub_143A8DDA0` with vtable `0x1461FD2B0`.
  - `"SpatialNav"` lives in `qword_1491F9190`, with vtable `0x1461FD4E0`.
  - Manifests: `navmeshes_manifest%i` (×10) and `platform:/levels/%s/navmeshes/navmeshes_swaps.zmt`.
- **Grid.** 512 × 512 sectors of 128 m, centred on the origin (±32768 m).
  - `idx = ((floor(y/128)+256) << 9) | (floor(x/128)+256)`.
  - Neighbours are ±1 and ±512.
  - A sector's centre is `128·cx − 32704`, and likewise for y.
- **Lookup.** `NavMesh_GetByIndex` `0x144F0EB80(idx, domain)` returns the resident `NavMesh*` or 0.
  - Indices −6 to −2 select special meshes in `qword_1491F9450[]`.
  - `NavMesh_FindClosestLoaded` `0x143A81300` finds the closest loaded mesh by bounds centre.
  - `NavMeshStore_ListLoaded` `0x140873760` lists the loaded meshes.
- **Navmesh object.** These fields are partial:
  - `+152` polygon pages: 44-byte polys, 372 per page. Medium confidence.
  - `+160` bounds: float AABB plus int16 quantised XY.
  - `+200` sector index.
  - `+224` header, which holds the neighbour stitch stamps.
- **Poly reference.** `{u32 navmesh, u32 poly}`. A poly value of `0xFFFF` means none.

## 2. Path server (N-002, N-003, N-005)

- **Thread.** `aiNavThread` (thread-type bit `0x100`, G-006). The thread main is `PathServer_ThreadMain` `0x142578290`, and `PathServer_Init` `0x143A6C810` sets everything up.
  - There are 18 request pools in `qword_1491F9020[18]`.
  - Requests are queued in a priority heap `qword_1491F90B0`, which the thread consumes.
- **Request header.** `+8` handle, `+12` pool type, `+205` state byte. States run 0 free → 2 queued → 3/4 processing → 5 complete → 6 read.
- **Result codes.** 0 ok, 19 bad handle, 21 not ready, 22 yield.
- **Path API (pool 0):**
  1. `PathRequestParams_Init` `0x140EDC170(params)`. The block is about 0x5C78 B. Set `+0x10` start and `+0x20` end; `+0xCE0` takes the ped handle and `+0xCF0` the navmesh override.
  2. `PathServer_RequestPath` `0x140EDCAA0(params)` returns a handle.
  3. Poll `PathServer_IsRequestComplete` `0x1402561B0(handle)`.
  4. Read `PathServer_GetPathResult` `0x1455034A0(handle, &n, vec4 pts[], u64 flags[], info)`.
  5. Cancel with `0x14025A010` if needed. Results are reclaimed after 30 s if never read (`sub_143A895D0`).
  - Other pools (LOS, closest position and so on) have their own entry functions, listed in N-003. Their parameter semantics are not decoded.
- **Main-thread tasks.** These are task-graph nodes built in `sub_143910450`:
  - `0x63C450B7` → `PathServer_MainThreadUpdate_Focus` `0x140F916B0`. It updates the nav streaming focus circles, then runs `NavStreaming_UpdateFocusRequests` `0x140F91DE0`, which requests NavMeshes, SpatialNav cells and `"water_gps"`.
  - `0xE7626F30` → `PathServer_MainThreadUpdate_Results` `0x143A89380`. It runs the route slot consumer and housekeeping every 2 s.
- **Ready-made wrapper.** `sub_142947720(start*, end*)` (named `PathRequest_SubmitDefault_maybe`) sets a fixed flag set and submits. Its purpose is uncertain.

## 3. Script route service (N-007) — the simplest "route A→B" for a mod

- **Request.** `ScriptRoute_Request` `0x143A8DEF0(owner≠0, ped*/NULL, &start, &end, flags)` returns an id, or −1.
  - It returns −1 if fewer than 1000 ms have passed since the last request (global) or all 8 slots are busy.
- **Poll.** `ScriptRoute_GetStatus(id)` returns 2 while pending, 1 when done and 0 for an unknown id.
- **Read.** Check `ScriptRoute_Succeeded`, then use `ScriptRoute_GetPointCount` and `ScriptRoute_GetPoint(out, id, i)`.
- **Release.** Call `ScriptRoute_Cancel(id)`. Slots also expire after about 8 s.
- **Storage.** Slots are 8 × 32000 B at `0x1491F94A0`. Points are at `+23760 + 64·i` and the count is at `+23748`.
- **Origin.** The calls come from script-native-shaped handlers `sub_144BD2740…2950`, whose registration was not traced. The points come from a navmesh path, post-processed and smoothed by `sub_142026F30`/`sub_1455BE840`.

## 4. Road network / vehicle path nodes (N-006)

- **Layout.**
  - `g_RoadNetwork` is at `0x14A9E88C0`; its init is gameSkeleton `0x5A875D9D` (cracked as "CRoadNetwork", plausible only).
  - There are 4800 regions, streamed as `"nodes%d"`, in a 60 × 80 grid of 512 m. `rx = clamp(x/512+30)` and `ry = clamp(y/512+40)` (see `RoadNet_RegionXFromWorldX/Y`), and `region = rx + 60·ry`.
  - The region pointer is at `*(RoadNetwork+3120+8·region)`. Each region has nodes at `+0` (52 B each), the node count at `+8` and links at `+16` (32 B each).
- **Node address.** `u32 = region | index << 16`.
- **Node fields.** `+0` xyz, `+20` its own address, `+38` first link, `+44` link count.
- **Link fields.** `+4` target address, `+8`/`+12` widths, `+20` flags, `+26`/`+27` lane counts.
- **Nearest node.** Call `RoadNet_NearestNodeParams_Init` `0x140BBED00(&q)`, then set `q.pos` and `q.max_dist` (+16). Then call `RoadNet_FindNearestNode` `0x14513BD30(g_RoadNetwork, &q)` and read `q.result` (+112).
  - An optional filter callback goes at +40, with its user data at +48.
  - `RoadNet_ClosestRoadPointWithHeading` `0x141C879D0` returns a road position plus heading in degrees.
  - `RoadNet_ClosestRoadEdgePoint` `0x141A95C70` returns a road-edge point.
- **Area iteration.** `RoadNet_ForEachNodeInAABB` `0x144FD0130`.
- **Streaming.** `RoadNet_RequestRegionsAround` `0x144E91B90(net, x, y, r)`. Nodes are only present in resident regions.
- **Vehicles.** Vehicle behaviour on these nodes belongs to agent C.

## 5. GPS and waypoint

- **Player waypoint.** Agent M covers it in M-006: `g_WaypointMgr` (`qword_1474FC268`), with x/y at `+20/+24`. `sub_1422B34A0` is the waypoint's per-frame check: it clears the waypoint when the player is within 10 m (`sub_1422B3A60`).
- **GPS data and the drawn route.** `platform:/data/ui/loose/map/data/gps` is loaded through `rage__fwuiGpsDefs` (`sub_145A650E0`). The "Gps_Draw" hash `0xDF8CACDC` is a UI setting.
- **Not found.** The road-network route search that produces the on-map GPS line was not located.
  - The best leads are the 66 callers of `RoadNet_FindNearestNode_Checked` `0x14513B900` and the users of the link walk in `0x14001A900`.
  - For now a mod can compute its own A* over road nodes from §4, or use §3 for on-foot routes.

## 6. Other queries — status

- **Nearest navmesh point, on-navmesh and LOS.** These are path-server pool types 1, 2 and others (N-003 entry points). Their parameters are not decoded.
- **Cover.** `CoverMetaDataStore` (`sub_145920CE0`) and the `coverregions`/`coverlayers` archive check (`sub_141B9B900`) were found by string only. The cover point layout is not analysed. Tunables are `CCoverTuning`, `CTaskCover__Tunables` and `CTacticalAnalysisCoverPoints__Tunables` (refl).
- **Ped route following.** `CTaskMoveFollowNavMesh__Tunables` and `CPedRoute__Tunables` are reflected. The task code that consumes `PathServer_GetPathResult` (`sub_1411DDA40` thunk, `sub_143A8EAF0`) was not traced.

## 7. Threading summary

| Work | Thread or phase | Evidence |
| --- | --- | --- |
| Path search | `aiNavThread` | N-002 |
| Request submit, poll and read | Any game thread. Requests are pooled under the heap lock `qword_147649A68`. | N-002, N-003 |
| Nav streaming focus and route slots | Main task-graph nodes `0x63C450B7` and `0xE7626F30` | N-005 |
| Road-node queries | Synchronous; read resident regions only | N-006 |
