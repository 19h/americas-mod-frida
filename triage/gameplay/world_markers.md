# World position, blips, waypoint, markers and points of interest (gameplay pass M)

Binary `game_scarlett_master.exe`, IDB `db5572009a4f`, image base `0x140000000`.
Static analysis only; nothing here has been run. Ledger IDs in brackets; the ledger
(`mod/findings.md`) has the evidence and the falsification test for each.
C layouts: `triage/gameplay/types/world_markers.h` (checked with `gcc -fsyntax-only`).

## 1. Coordinates, entity transform and heading

| What | Where | Ref |
|---|---|---|
| Entity matrix | `+0x40` right, `+0x50` forward, `+0x60` up, `+0x70` position | D-003 |
| Position encoding | `+0x70` xyz is local to a 32 m cell; w = `int16 sectorX` (lo), `int16 sectorY` (hi). World = `(x+32·sx, y+32·sy, z)`. Decoder `0x144DC3790`. | D-003, Q-006, R-008 |
| Get / set | vfn `+0x138` GetPosition(out), `+0x178` SetPosition(vec, bUpdate) (re-encodes), `+0x170` SetMatrix(mat, bUpdate) | D-001 |
| Heading | not stored. `atan2f(-fwd.x, fwd.y)` radians, 0 = +Y, CCW positive; UI uses degrees (`×57.2958`) | M-001 |
| Units / axes | metres, Z up, right-handed; camera forward is −Z in view space | P-015 |
| Physics instance | vfn `+0x100` GetFragInst; physics world `qword_14ABBF348` | D-001, Q-012 |

Plain (non-sector) world floats are used by: blip sources [M-004], the waypoint
record [M-006], focus mode 2 [M-002], gameplay-marker descriptors [M-008] and
shape-test results (Q-014).

### Player and camera

- Local player ped: `g_LocalPlayerPed` `*(CPed**)0x14AB56E38` (D-007). Position =
  decode(`ped+0x70`); handle `ped+0x9C` (E-009/F-013).
- In a vehicle: `ped` → vehicle through `tu+0x898` (F-026); use the vehicle's `+0x70`.
- Rendered camera: `g_camRenderedFrame` `0x14A02CF40`, position via
  `camGetRenderedPosition` `0x144F2B0E0` (F-015, R-005..R-008).
- The streaming focus defaults to the ped handle in `dword_14691D518` [M-002].

## 2. Teleport path

1. `FocusEntityMgr_SetPosAndVel(&dest, &zeroVel)` `0x14275FF60` — mode 2, so the
   streaming kick (T-014, `0x140CA3370`) scans imaps/collision around `dest`. A
   >300 m focus jump triggers the flush `sub_141F69530` by itself.
2. Wait at least one frame for map data and bounds (T-011..T-014).
3. `SetPosition` vfn `+0x178` on the ped (or the vehicle it is in), bUpdate = 1. To
   also set heading, build the Z-rotation matrix [M-001] and use vfn `+0x170`.
4. `FocusEntityMgr_Clear` `0x145885500` to return the focus to the player.

`g_FocusEntityMgr` `0x14AB56F20`: `+0` mode, `+4` entity handle, `+0x10` position,
`+0x20` velocity [M-002]. Not covered: physics-body warp (whether SetPosition moves
the physics instance or a separate call is needed), ground-Z probing (use Q-014's
line probe `sub_1446D14A0` downwards), and interior assignment on arrival.

## 3. Blips

GTA VI's blips are not GTA V's `CBlip` array. They are `fwuiBlip` UI objects.

```
g_fwuiBlipMgr (0x14999ABD0, = uiRoot+566080)       style table g_BlipStyleTable 0x14999AA00
      |                                              (sorted 40-B records, count u16 0x14999AA08)
      +-- fwuiBlipMgr_CreateBlip(mgr, styleHash, &src)  0x140C1C150 [M-003]
             -> slot in g_fwuiBlipPool 0x147BC6828 (336 B, hash "FwuiBlip")
             -> blip+0xB0 = source (position provider)  [M-004]
             -> style stack +0x40/+0x44/+0x48, base +0x88 [M-005]
             -> id at +0x140 = (poolIndex<<8)|gen7
```

| Operation | Function | Ref |
|---|---|---|
| Manager | `fwuiBlipMgr_Get` `0x140C1A840` | M-003 |
| Create | `fwuiBlipMgr_CreateBlip` `0x140C1C150` | M-003 |
| Remove | `fwuiBlipMgr_RemoveBlip` `0x1401F1400` (deferred: sets `+0x14A`) | M-003 |
| Find by id | `fwuiBlipMgr_GetBlipById` `0x140C1A850` | M-003 |
| Position | source vfn `+0x28` GetPosition(out); coordinate source `+0x10` pos, `+0x08` heading deg (360 = none) | M-004 |
| Linked entity | source vfn `+0xB8` | M-004 |
| Look (sprite, colour, scale, priority) | style hashes; `fwuiBlip_PushStyle` `0x142A56E30`; derived `+0x10C` range, `+0x11B` priority | M-005 |
| Entity blip | shared component 17 `CBlipComponent` (144 B, pool `0x1499AAE70`); `BlipComponent_GetBlip` `0x140C83120` | M-007 |

**Enumerate:** walk `g_fwuiBlipPool` with the fwBasePool liveness test (F-013:
`(slotWord & ~mask) == 0`), skip `pendingDelete != 0`, call the source's GetPosition.
**Route flag / GPS:** a route attached to a blip is the waypoint/route-slot system
[M-006]; path finding is the N workstream (`platform:/data/ui/loose/map/data/gps`,
`Gps_Draw` hash 0xDF8CACDC in `sub_14226C250`).

## 4. Waypoint (player map marker)

`g_WaypointMgr` `0x1474FC268` (= uiRoot+565168), slot 0 at `+8` (48-B records) [M-006]:

| mgr offset | Field |
|---|---|
| `+0x08` | blip* (non-null when set) |
| `+0x10` | target entity handle (0x1FFFF = none) |
| `+0x14`, `+0x18` | x, y (world floats) |
| `+0x28` | state (2 = set) |
| `+0x2C` | has-entity byte |
| `+0x2E` | pending-set byte (counts as set) |

Read: `Waypoint_IsSet(mgr)` `0x140D8A770`, then x/y above; z from the blip source
[M-004]. Set: `Waypoint_Set(mgr, &xy, z, 0)` `0x1422E06E0`. Clear:
`Waypoint_Clear(mgr, 0)` `0x1422ADAA0`. Map-cursor toggle:
`Waypoint_ToggleAtCursor` `0x142325620`. Event hashes: `Waypoint_Set` 0x5AFBAFCC,
`Waypoint_Remove` 0xACDA34F4, `Waypoint_Removed` 0xA28298EC (plausible cracks).
A telemetry mirror of the position is kept at `0x1476CFF70`.

## 5. 3D world markers

`g_GameplayMarkerMgr` `0x149AA53B0` (72 B), markers in `g_GameplayMarkerPool`
`0x147C30A20` (80 B each) [M-008].

- Build a descriptor with `GameplayMarkerDesc_ctor` `0x142D13E40` (64 B):
  `+0x10` position, `+0x30` type hash (default 0x33402F32), `+0x34` scale, `+0x38` alpha.
- `GameplayMarkerMgr_Create(mgr, &desc)` `0x142D0E880` → u32 id;
  `GameplayMarkerMgr_Update(mgr, id, &desc)` `0x142D0F010`;
  `GameplayMarkerMgr_Remove(mgr, id)` `0x142D0EBB0`.
- Content (352 B) = three concentric elements (scale ×0.472, ×1.286, ×2.0) with a
  colour handle from the type hash (`sub_1416D5FF0`).
- Per frame: world task-graph node 93 (`0xB64431E4`) → `GameplayMarkerMgr_UpdateAll`
  `0x142D0F170`. The node's old "EDUPInterface" label is a hash collision; see M-008.
- The manager also keeps a blip-id → alpha map at `+0x30/+0x38`, used to fade the
  HUD elements of blips that have a world marker (`sub_14224B920`).

## 6. Points of interest, zones, interiors, scenario points

| Topic | Status | Ref |
|---|---|---|
| Scenario points | store `g_ScenarioPointMgr` `0x14AB5D000` (10,608 B), sized from pool hash `CScenarioPoint`; 8000-node spatial index; reflection types `CScenarioPointRegion/Manifest/Group` | M-009 |
| Interiors | proxy pool `qword_149E576C8`, MLO defs, entity sets | T-016 |
| Entity → interior | `CPortalTracker` component (shared 48), pool `0x1499AB010`, 144 B; fields not decoded | M-010 |
| POI marker manager | `g_POIMarkerMgr` `0x149DC62D0` (16 B); behaves like a player-state effect toggle, not a POI list | M-010 (low) |
| Zones / area names | not found in code; data bundles `compoundNN{Blip,Scenario,Zone}` exist in the archives | M-010 |
| Map UI data | `platform:/data/ui/loose/map/data/{fwuiAreaBlipStyle,gps,map_buildings,map_interiors_attr,fog_data}` | M-005, M-010 |
| Radar draw | render stage 174 `radar` `sub_143376070` | P-entries |

## 7. Frame timing

- Entity transforms change during the world task graph (L-008..L-018); scripts run
  concurrently in world group 10c.
- Streaming focus is read at world-group element 10b (T-014) — set it before that.
- Gameplay markers update at world task node 93 [M-008].
- Entity blips update from the per-component pass (`sub_143F9FF60`/`sub_143FA01A0`
  → `BlipComponent_Update` `0x140C1CAA0`) [M-007]; removal is deferred via `+0x14A`.
- Waypoint and blip creation post UI events (`qword_1474FC240`), so call them on the
  game/UI thread.

## 8. IDB changes (not saved)

Renamed (48): the functions and globals named in this document, all tagged with
their M-ID in the rename reason; 12 repeatable comments `[M-00x]` on the key
functions.

## 9. Open items, cheapest next step first

1. Blip style names: dump `g_BlipStyleTable` hashes and crack them against the
   `fwuiAreaBlipStyle` data file (K tools) — gives sprite/colour per style.
2. Zones: decode one `compoundNNZone` plaintext file via the K readers.
3. `CPortalTracker` fields: decompile the component's update to find the interior
   proxy index and room id.
4. Scenario point record: follow the value type of the map read by `sub_14074A300`.
5. Teleport: confirm whether SetPosition moves the physics instance (look at vfn
   `+0x1A0` post-transform update `0x144EAFE00`).
6. Runtime checks listed under "Falsify by" in M-002..M-008.
