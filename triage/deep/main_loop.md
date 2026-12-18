# GTA VI Scarlett: the main game loop, step by step (deep pass)

- DB: `db5572009a4f`, image base 0x140000000.
- Ledger: `findings.md` L-001 to L-012.
- Types: `types/main_loop.h`.
- Task-graph nodes: `world_taskgraph_nodes.tsv`.
- Hash names are from hashcrack H-003/H-004. Only the confirmed and plausible tiers are used.
- Confidence: **H** is supported directly by a decompile or disassembly. **M** is a strong inference. **L** is a guess.

## 1. Threads and handoffs

| Thread | Entry | Per-frame role |
|---|---|---|
| Main | `rage_AppFrame` 0x144EACC80 → CApp fsm | Runs the game update and builds render commands. Each frame ends by blocking until the render thread is done. |
| Render | `RenderThread_Entry` → `RenderThread_Main` 0x1423CEFE0 → `RenderThread_Frame` 0x1423CF210 | Runs the current render closure, drains the command ring, swaps buffers and signals done. |
| Workers | sysTaskPool pools (G-007) | Run the world task graph's ~109 nodes. The main thread helps while it is linked through `sub_14221C4C0`. |

Main and render rendezvous once per frame with two semaphores: a kick and a done (L-009). They have a pipelining depth of one frame, with double-buffered indices `+88` (main) and `+92` (render). A flush runs the handshake 4 times (L-010).

## 2. Ordered frame timeline (CApp state 3)

```
rage_AppFrame 0x144EACC80
└─ off_146845E20 → sub_1400661E0 → fsmMachine_Update(&g_CApp) 0x1453EBEA0      [main]
   ├─ fsm.stateTime += gameTimer.stepSec
   └─ CApp_UpdateState 0x1453EBFE0 (evt = 1, state 3)
      └─ CApp_RunGame_Update 0x140812620
         ├─ [exit check] sub_140450920 && sub_14038D7C0 → transition-out, then request state 4
         ├─ 1  sub_142361910
         ├─ 2  sub_142246930  FRAME BEGIN
         │     ├─ profiler vtbl+0x10 (frame start)
         │     ├─ fwTimer_Update sub_1422264D0   (variable-step mode; updates all 9 timers, L-011)
         │     └─ sub_1407DD420, sub_14143AB20(0), sub_14060EBC0
         ├─ 3  sub_1423C1540  QPC → ring[frameId % 5]
         ├─ 4  sub_140A1C290(qword_146CEE300, 1, 0)   marker
         ├─ 5  CGame_Update 0x1421B6CA0  ────────────────────────────── see §3
         ├─ 6  sub_1423CB230  pre-render: sub_1402E3DB0, timed sub_141984FE0(0), sub_142218410
         ├─ 7  sub_1423CF6A0(1)  MAIN↔RENDER SYNC  ───────────────────── see §4
         ├─ 8  sub_1423C1660  render-wait duration → ring
         ├─ 9  sub_140A1C290(…, 2, 0)   marker
         ├─ 10 fwTimer_Update (fixed-step mode only); sub_142434490 if byte_1497DFE50
         ├─ 11 sub_1421C2E60  clear +1147 flags on the array at xmmword_1471277C8
         ├─ 12 byte_146C69946 = 1
         ├─ 13 transitions: → state 5 (quit) | → state 4 (restart/session change)
         ├─ 14 sub_1423C15D0  frame-duration ring
         ├─ 15 sub_142246970  FRAME END: profiler vtbl+0x18, ++qword_149AB3B28, dword_149AB3B24 = (x+1) % 3
         ├─ 16 sub_141DF4DC0 if byte_1475DEDC1
         └─ 17 sub_1409EF0E0 → sub_1409EF0F0(qword_146CEE300)
```

## 3. CGame_Update 0x1421B6CA0

| # | Call | Thread | Reads / writes (H unless marked) |
|---|---|---|---|
| 1 | `sub_1421B7020` (gated by `sub_1421B6FC0` and `sub_1421B6FD0`) | main | — |
| 2 | `sub_141D83960`: session FSM on `dword_1498F828C` (cases 0–16), looped until stable | main | session state |
| 3 | **gameSkeleton_Update(0x147127458, 1)**: update type 1 | main | see the table below |
| 4 | `sub_1428BC4A0`: timed FSM on `dword_1478CCAC0` while `byte_149DF77CC` | main | 5000/3000 ms timeouts |
| 5 | `byte_146C69946 = 1` | main | "in update" flag (M) |
| 6 | **gameSkeleton_Update(&g_gameSkeleton, 2)**: update type 2 | main plus workers | see the table below |
| 7 | `sub_14221C4C0(0,1)`, `(1,0)` | main | links scheduler pools so main steals jobs |
| 8 | `sub_1407B5A90(qword_1498F6A00)` | main | L: post-world |
| 9 | `byte_14875C029 = 0`, `byte_146C69946 = 0` | main | |
| 10 | `sub_1406C5340` | main | |
| 11 | `sub_142622120` (`sub_1453F67C0` + vtbl+0x20) | main | |
| 12 | `sub_140B3E560` (`…580/590/6A0/7D0`) | main | |
| 13 | `sub_142E7D530(qword_14AB6C900)`, unless paused (`byte_14ABBE2E0`, `sub_144F7B6A0`, `byte_14ABBE2E1`) | main | L: paused-sensitive post-update |
| 14 | `sub_14221C4F0(0,1)`, `(1,0)` | main | unlinks the pools |

### Update type 1 (`sub_14589F120`, L-006)

| # | Hash | Name | Function | Notes |
|---|---|---|---|---|
| 1 | 0x667FB370 | GameModeManager (plausible) | `sub_14093DC10` | → `sub_142AFE490(qword_14AAE3B70)` |
| 2 | 0xB5DA66B1 | CPlatform (plausible) | `sub_1409DD790` | → `sub_1409DD7B0` if `qword_1499AA6B8` |
| 3 | 0x45B950AC | ? | `sub_141C398A0` | `qword_1492E0448` |
| 4 | 0x52D59C5D | ? | `sub_1421C6C80` | `sub_1405489F0`; writes the pause byte `qword_1499AAD40+1785`; `sub_1406040E0` |
| 5 | 0x59DA177B | ? | `sub_1402B5760` | `sub_145180CD0(*(qword_1499AAD40+1128), 0, 1, 0)` |
| 6 | 0xB6331929 | **group CNetwork** | | 0x2D5BC9FC `sub_140333C90`; **Network** 0xB1BD3841 `sub_1401DA1F0` |
| 7 | 0x09A59FF3 | CPersistenceMgr (plausible) | `sub_140BBC240` | `sub_14548AE50(qword_1476D4710)` |
| 8 | 0xCFF8E8F8 | VideoPlaybackThumbnailManager | `nullsub_1` | |
| 9 | 0x70B5BB62 | ? | `sub_14223CD30` | → `sub_14223CAC0` |

### Update type 2 (`sub_14589F200`, L-007)

| # | Hash | Name | Function | Thread | Notes |
|---|---|---|---|---|---|
| 1 | 0xE7C56E9C | group Misc (empty) | | | |
| 2 | 0x54283B57 | ? | `nullsub_1` | | |
| 3 | 0x95B099CD | ? | `sub_1406C3940` | main | `qword_1493F3648` |
| 4 | 0x4A825A8B | ? | `sub_14067B730` | main | `qword_1499AAD40` |
| 5 | 0x1B02D5BB | ? | `sub_1405399F0` | main | |
| 6 | 0xC5D4866B | **CScene** | `sub_1421C1D50` | main | `sub_142671D70`, `sub_1426702E0`, `sub_1410989D0` |
| 7 | 0x34E25B24 | ? | `sub_1435BB6A0` | main | `sub_140A74560(0)`, `sub_140A74A40` |
| 8 | 0x568CA1FA | ? | `sub_145534C80` | main | |
| 9 | 0x00401185 | ? | `sub_142B417B0` | main | drains a deferred-callback ring (stride 168) at `qword_147BDBB98` |
| 10 | 0xB898EDD3 | **group: world** | | | |
| 10a | 0xCFA184D1 | ? (**WORLD KICK**) | `sub_1404AB570` | main → **workers** | `graph+1996 = 1`, `+1992 = 2`; starts the task graph |
| 10b | 0x73F6B337 | ? | `sub_140CA3370` | main | runs concurrently with the graph |
| 10c | 0x249760F7 | **CTheScripts** | `sub_140B1AE00` | main | script VM tick, once per game-timer frame |
| 10d | 0x446B10E6 | ? | `sub_1405DF580` | main | |
| 10e | 0xC685BAF5 | ? | `sub_140A05770` | main | |
| 11 | 0xCC3BA53A | ? | `sub_141F673A0` | main | |
| 12 | 0x24F2C141 | ? (**WORLD WAIT**) | `sub_140B18E00` | main joins | waits for the graph, drains the callback ring `qword_1499759D8`, clears `+1996` |
| 13 | 0x3D068A64 | ? | `sub_140470A10` | main | |
| 14 | 0x11A85335 | ? | `sub_141F673A0` | main | the same function as #11 |
| 15 | 0x2028175C | ? | `sub_141158300` | main | |
| 16 | 0x4819BF6E | ? | `sub_140A2D5B0` | main | |
| 17 | 0x50DD0EF5 | group | | | contains **Audio** 0xB80C6AE8 `sub_142431600` |
| 18 | 0xCD438623 | group | | | 0x2DCD15D9 `sub_143B2CD50`; 0xA7B04034 `nullsub_1` |

`gameloop_systems.md` misprints the hashes in row 18; the values above are correct (L-007).

## 4. Main↔render sync: `sub_1423CF6A0(1)` and `RenderThread_Frame`

**Main thread (`sub_1423CF6A0`):**

1. If the queue state is not 3, close the command queue `qword_149C3B740`:
   - `sub_1408049F0` sets state 2 and publishes the frame id: `dword_14ABCE29C` → `dword_14ABCE2A0`.
   - `sub_140511A80` → `sub_140511B10` advances the 128-slot ring write index (+1104) and releases semaphore +1216. State becomes 3.
   - `sub_140511AD0` toggles the main buffer index (`qword_14A210D10 = 1 - x`).
2. Release **kick** (`ctl+56`, via `sub_141F6E540`). QPC → `qword_14A210D98`. Profiler vtbl+0x20.
3. Wait for **done** (`ctl+64`):
   - With a closure active: loop `Sleep(1)` + `sub_140313550` (message pump, so the window stays responsive).
   - Otherwise: `WaitForSingleObject(INFINITE)` via `sub_1423CEEB0`.
4. Profiler vtbl+0x28. Queue state = 1 (recording). QPC → `qword_14A210DA0`.
5. iface vtbl+0x38, then `sub_140B18CE0`: deferred frees that are now safe because render has consumed the buffer.

**Render thread (`RenderThread_Frame`, closure active):**

1. `sub_140433420(ctl+72)`, then run `current.fn(&current)`: the game-world renderer or a loading/pause renderer.
2. Poll **kick** with timeout 0, then iface vtbl+0x18(kicked), then `sub_14526AA00`.
3. If kicked:
   - `sub_1443C4690` drains the ring: wait on semaphore +1216, advance the read index, run each `{next, fn, payload}` node.
   - Toggle the render index.
   - Call `qword_1475DE450` vtbl+0xA0/+0x80 (M: device frame begin/end or present pacing).
   - Swap closures (`sub_1423CF3F0`: pending → current).
   - Release **done**.
4. With no closure active, the loading path `sub_1423CF4C0` runs instead.

Changing what is rendered goes through `sub_141B507A0(closure)`, which writes `pending` under a lock and sets the changed flag. Callers are the loading-screen and game-render setters `sub_1422571E0`, `sub_142257DA0`, `sub_142257E00`, `sub_142258C70` and `sub_142258DB0`.

```mermaid
sequenceDiagram
    participant M as Main (CApp_RunGame_Update)
    participant W as Worker pools
    participant R as Render thread
    M->>M: FrameBegin: profiler start, fwTimer_Update
    M->>M: CGame_Update: skeleton update type 1 (platform, network, persistence)
    M->>M: update type 2: Misc… CScene, callback ring
    M->>W: 0xCFA184D1 kick world task graph (~109 nodes: camera, …)
    M->>M: CTheScripts tick and siblings (concurrent with graph)
    M->>W: 0x24F2C141 wait/join graph and drain callbacks
    M->>M: remaining elements, Audio, post-update
    M->>M: pre-render (sub_1423CB230): build render commands into the ring slot
    M->>R: close queue (sema +1216) and release KICK (+56)
    R->>R: (already running closure for previous frame)
    R->>R: poll KICK → drain ring, toggle idx, swap closure
    R-->>M: release DONE (+64)
    M->>M: deferred free, timers (fixed step), transitions, FrameEnd
```

## 5. World task graph (L-008)

- Built once at CGameWorld init (`sub_142670F60` → `sub_145C37D60` → `sub_141F128F0`) into `qword_14A02DFB8`, a 4240-byte object.
- 109 `sub_141C86590(closure, hash, 0)` task creations; the full list is in `world_taskgraph_nodes.tsv`. There are also 77 `sub_141C864B0` calls (M: dependency or stage edges) and 297 memcpy-and-free pairs (closure copies).
- The node hashes are not cracked, and the node functions are mostly small thunks in 0x143E5E080–0x143E5F730.
- The camera is reached from the node dispatch `sub_1453B0D60` → `funcs_1453B0D6E[type]` → … → `camManager_Update` 0x140C6C630.
- Next steps:
  1. Crack the 109 node hashes as lowercase class or task names.
  2. Decompile the 0x143E5Exxx thunks in batches of 8 to name each node's target system.
  3. Decode `sub_141C864B0` to recover the edges, giving the true intra-frame ordering of peds, vehicles, physics and animation.

## 6. fwTimer and frame pacing (L-011)

- Raw dt comes from QPC (scaled by `dword_149E4F5C0`).
- It is clipped to [`dword_146847660` ≈ 0.33 ms, 1/15 s] and scaled by the minimum of 7 requester scales.
- Nine instances step each frame. The game timer 0x14ABBEF40 freezes while paused. The system timer 0x14A943788 always runs, and its frame count is the global frame id.
- No sleep or limiter appears in the main loop. The frame is paced by the render handshake, so present/vsync pacing lives behind the render iface or `qword_1475DE450` (M).
- **Mod hooks:**
  - Slow motion: write a requester slot in `xmmword_146DD88F0..dword_146DD8908`.
  - Pause: use `sub_142226A50`/`A60`.
  - Per-frame callback: wrap an update-2 element fn, for example `sub_140B1AE00` for script timing, or `sub_140B18E00` for "after world simulation, before render build".

## 7. App lifecycle (L-002, L-003)

- **State 0:** pre-init.
- **State 1:** `CApp_CoreInit`, which brings up the fwTimer, profiler, `g_GameConfig` and the render thread.
- **State 2:** `sub_14081B270`.
  - Loading-screen render function.
  - `sub_1421B8960`: `CGame_RegisterSkeletonSystems`, then init mask 1 systems.
  - Session init `sub_1421B7680`: masks 4 then 8.
  - Then `sub_1421B77C0`: masks 0x10 and 0x20, map config, one script tick.
- **State 3:** RunGame (§2).
- **State 4 (restart)** and **state 5 (quit)** both run `sub_1421B6960`:
  - `sub_1421B6AB0`: render flush ×4, then shutdown mask 8.
  - Shutdown mask 1.
  - Teardown of 11 subsystems.
  - Skeleton reset `sub_142225D90`.
  - Then state 4 → 2 (re-init) and state 5 → 6 (quit, return 2).
- Core shutdown is `sub_142246820`: profiler destroyed, `sub_1423CEE50` (render thread stop), and so on.

## 8. Open items

1. Roles of `sub_142E7D530`, `sub_1407B5A90` and `sub_140B3E560`.
2. Identity of `qword_1475DE450` (M: gfx device or present).
3. Cracking the task-graph hashes and decoding the edges (§5).
4. Viewport copy `sub_140A81940` into 0x14A94BBB0[`qword_14A210D10`] (double-buffered by the main index, per the R section). Not re-verified here.
5. The exact `RenderCmdQueue` slot stride.

## 9. Gap pass 2: world task graph decoded (L-014 to L-018)

This supersedes the §5 reading that the 77 `sub_141C864B0` calls are "edges". They reset the top node's access record. The full table is `world_taskgraph_dag.tsv`: 199 static node-creating calls plus 23 descriptor nodes, with hash, entry, target, pools, deps, access declarations and label.

### 9.1 How the graph is described and ordered

1. **Build (once).** `WorldTaskGraph_Build` sets itself as the thread's current graph (`TLS[0]+296`). Each node is pushed by `sub_14258D750` (256-byte node plus 3888-byte access record, at most 1024 nodes) through one of these creators:

   | Creator | Node kind |
   |---|---|
   | `sub_141C86590` | task |
   | `sub_141D07DD0` | marker |
   | `sub_1421C25A0` | sync |
   | `sub_1421C30D0` | subgraph |
   | `sub_1421C3A50` | job wrapper |
   | `sub_143E8xxxx` | per-entity system object (via `sub_1421C3410`) |
   | `sub_141C1A620` | data-driven descriptors |

2. **Declare.** After each push, the builder declares what the node touches:
   - `sub_141C864B0` resets the node's access record.
   - `sub_1412EC180(id, a, b)` sets per-slot 512-bit access sets.
   - `sub_1412EC470(id)` sets graph-level bits.
   - `or [node+0xD8], 0x4000 / 0x400 / 0x800` sets node flags.
   - Explicit dependencies go to `record+3840`, either by pointer (`sub_141C86590` third argument) or by hash (`sub_141A4A4B0` → `sub_1413EC8B0`).
3. **Finalize.** `sub_140144140` adds an edge whenever two nodes in the same segment conflict (`sub_14500A600` over the resolved access sets). `sub_140143BB0` then builds the successor lists and counters and the root list `graph+136`.
4. **Frame.** At update-2 element 10a (`WorldTaskGraph_Kick`), `sub_14509B3E0` submits the roots to `sysTaskPool`. Each finished node signals its successors (`sub_1402B5780`: `--node+112`, then schedule). Some closures also implement manual fan-in barriers: they decrement `graph+2056/+2072/+2120` and fire the gate nodes at `graph+2000/+2004/+2008/+2020`.
5. **Join.** At element 12 (`WorldTaskGraph_WaitFinish`), the main thread helps through `sub_1422D3810`, drains the callback ring `qword_1499759D8`, clears `+1996`, and fires **graph #2** (`qword_1498F6A00`) through its gate `+2088`. Graph #2 is re-armed each frame by `sub_1407B5A90`. A third graph, `qword_1493F3628`, built by `sub_141F04CD0`, holds the DL-build task 0xF47916BB.

All explicit dependencies point backwards, so **builder code order is a valid serial order** (M). The real parallel tiers depend on the conflict edges, which only a runtime dump gives; L-016 has the recipe.

### 9.2 Ordered outline (code order; see the TSV for every row)

| Seq | Block | What runs |
|---|---|---|
| 0–30 | early tasks | Misc singleton updates. 13 is a join→gate. 22 (6C677F0D) is the prerequisite of descriptor 18. |
| 31–34, 48, 51 | ped systems | Per-ped component systems over `g_PedPool` |
| 35–47 | tasks | Manager 0xD1C6A9AF (36–38, 43), 0xB45956DD (40). 45 is a pause-gated gate fire. |
| 49–60 | sync, markers, tasks | 50 arms a sub-schedule. 55 joins → gate. Markers 53 and 56. |
| 61–84 | **ped/vehicle systems** | 61–79 and 82–84 run on the ped pool. 67 runs on the vehicle pool. 68 is an object-pool manager. |
| 85–93 | manager 0x26403150 | 7 tasks touching the local player ped and the ped pool. 93 is EDUPInterface. |
| 94–100 | systems | Peds (94–95), vehicles (97), objects (99) |
| 101–117 | tasks | **Physics level 111 and 113**, CInventoryManager 114, gate re-arm 115 |
| 118–125 | markers, systems | Marker BF22148A (118) is a prerequisite of descriptor 5. 123 joins → gate. |
| **126** | **descriptor chain** | 23 nodes: scene-update phases 0→1→2→3→4→6→7 plus jobs, then **camera** (types 20, 21, 22) |
| 127–163 | systems | Mostly the ped pool. Sync node 158. |
| 164–175 | tasks | 164 fires graph #2's gate. CStatsMgr 166–167. 169–174 use `qword_14A210CB0`. |
| 176–198 | late | 10× `sub_143E5F1F0` nodes, parallel job dispatches (186, 187), sync 194, final node 198 |

### 9.3 Descriptor sub-DAG (exact static dependencies)

```mermaid
graph LR
  T22s["static 6C677F0D (seq 22)"] --> D18
  M118["marker BF22148A (seq 118)"] --> D5
  S94["sys F674EE6A (seq 94)"] --> D3
  D0["0 phase0"] --> D3["3 phase1 ×5"]
  D1["1"] --> D2["2"] --> D3
  D2 --> D4["4 job"] --> D5["5"]
  D3 --> D5 --> D6["6 phase2 ×3"]
  D3 --> D6 --> D7["7"] --> D8["8 phase3"] --> D9["9 phase4 ×3"]
  D7 --> D9 --> D10["10"]
  D8 --> D10 --> D11["11 phase6 ×10"] --> D13["13 job"]
  D12["12"] --> D13 --> D14["14 job"] --> D18["18"]
  D13 --> D15["15 job"] --> D16["16 phase7 ×5"] --> D17["17"] --> D18
  D13 --> D16
  D18 --> D19["19 job"] --> D20["20 CAM camManager_Update(1)"] --> D21["21 CAM camManager_Update(0)"] --> D22["22 CAM snapshot"]
  D20 --> D22
```

**The camera runs after entity movement.** The three camera nodes are the tail of the descriptor chain, so they run after every scene-update phase (0–7) and its parallel jobs. They are followed only by the snapshot (type 22) that render reads. Whether the camera also waits for the ped-system nodes is decided by access conflicts (ids 30 and 139); verify this at runtime (L-016).

### 9.4 Where things run (from this pass)

| Subsystem | Location |
|---|---|
| Peds / AI | ~45 system nodes over `g_PedPool` (31–163). Each is a 456-byte system object with an update/invoke pair. |
| Vehicles | Systems 67 and 97 (`g_VehiclePool`), plus the vehicle reads in descriptor 22 |
| Objects | System 99, task 68 |
| Physics | Tasks 111 and 113 (`qword_14ABBF348`) |
| Animation and scene movement | Descriptor scene-update phases (`qword_149A626F8`; M for "animation") |
| Camera | Descriptors 20–22 |
| Events | The `CEventGroups_CreateAll` task 0xC0FDF1EE is **not** in the world graph. It is registered by `sub_145B430F0` ← `sub_145B41260` ← `sub_141DECC30` ← `sub_145BF0B10`, a different builder. |
| Scripts | Outside the graph, on main (element 10c), concurrently with the graph |
| Population | Not identified among the nodes in this pass |

**Hash cracking: 0 hits** over a ≈2.1e7 candidate space (L-016).
