# Render pipeline — deep pass (ledger P-001 … P-008)

Binary: `game_scarlett_master.exe`, IDA DB `db5572009a4f`, base `0x140000000`.
Primary evidence: the offline CodeDumper dump `ext/early_xmas/game_scarlett_master.exe.c` (same binary), read with
`triage/deep/fn.py` / `calls.py`, and spot `get_xrefs` / `search_strings` checks in IDA.
D3D12.X vtable slot names come from the project's own Wine implementation, which runs this title:
`work/wine/dlls/d3d12_xs/{queue.c,device.c}`.
Confidence tags: **H** = direct dump evidence, **M** = strong inference, **L** = hypothesis.
Type layouts: `types/render_pipeline.h`.

## 1. Threads and ownership

| Thread | Entry | Role | Ledger |
|---|---|---|---|
| Main (sysThreadType 1) | game loop | updates the camera → `sub_140A81940` snapshots the viewport into ring slot `qword_14A210D10` | P-007, R-009 |
| Draw-list build task (type 16) | `sub_143D967B0` → `sub_140804940`; task hash `0xF47916BB` registered at `0x141F0CF4F` | runs every phase's BuildDrawList, enqueues nodes into `qword_149C3B740` | P-003, P-004 |
| Render thread (type 2) | `sub_1423CEFE0` / `RenderThread_Frame` `sub_1423CF210` / `sub_1423CF4C0` | dequeues DL nodes and executes them inline or on subrender threads; BeginFrame/EndFrame; end-of-frame delegates | P-005 |
| Subrender ×5 ("Subrender:%02u") | dispatch ring `qword_149C3BA30[128]` | executes DL command lists in parallel | P-005 |
| GPU submit/present | `sub_142481E90`, started by `sub_145CABA60` (stack 0x8000) | ExecuteCommandLists2X, WaitFrameEventX, **PresentX**, Signal | P-006 |

## 2. Main-thread side: phases → draw lists

- **Phase manager** `qword_14983C0E0`: an array of phase pointers at `+0` with a u16 count at `+8`, filled by `sub_141D87EF0` (31 phases) through `sub_141DFFEE0`. The viewport argument is `xmmword_14A94D9F0` (the CViewport*).
- **Phase object** (`CRenderPhase` analogue): base ctor `sub_145766AF0`, vtable `off_1463DD810`. The 23-slot vtables are spaced 0xB8 apart. Key slots:
  - `+0x60` IsActive
  - `+0x68` BuildDrawList
  - `+0x70` early build
  - `+0x78` secondary build (DL types 83–89)
- Phase table (vtable → ctor → DL type) is in P-003 and summarised below.
- **Per-frame build order** (`sub_140804940`, P-004):
  1. DL 62
  2. DL 32
  3. every phase `vfn+0x70` (early)
  4. DL 90
  5. `sub_1401A1A30` on `mgr+0x50` list
  6. every phase `vfn+0x68` (BuildDrawList)
  7. frame end: `sub_143D97300` → `sub_143D97350` → `sub_140511A40` (DL 64)
- **Draw-list manager** `qword_149C3B740` (P-001):
  - BeginDrawList `sub_144FF03C0(mgr, type, fn, phase, viewport, a6)` allocates a 0x30-byte node and pushes it to the 128-entry ring at `mgr+0x50`.
  - Phase wrapper `sub_144FF02E0`.
  - Commands are appended with `sub_14032B530` as `{next, fn, 16-aligned payload}`.
  - Per-type tables `+0x520` (type) and `+0x530` (exec mode) decide inline vs subrender execution.

### Phase → draw-list type (P-002/P-003; names unknown, no hash cracks)

| Phase vtable | Ctor | DL types |
|---|---|---|
| `1463DDB40` | `sub_145C0C5F0`, `qword_14A02CF00` main scene ("depthonly_draw") | 65 (early); 66–82 (main BuildDrawList, via `sub_143296180`/`140137470`); 83 (secondary) |
| `1463DDC10` | `sub_145B66570` | 1 (builder `sub_1415B4AA0`, 898 lines) |
| `1463DD9C0` | `sub_145766970` | 28, 23+n, 48, 27; 85 |
| `1463DE130` | `sub_141AA4450` ×16 | 21; 84 (cascade/probe-like, L) |
| `1463DDD70` | "raincollision" `sub_145D44230` | 41; 89 |
| `1463DDE30` | `sub_141EB7960` (36 KB ctor) | 45; 87 |
| `1463DE920` | FPWeaponRedDot `sub_1432B5C40` | 10/11/13/14 |
| others | see P-003 | 6, 7, 8, 15, 16, 18, 19, 20, 30, 36, 42, 43, 44, 46, 47, 58, 60, 86 |

## 3. Render thread → GPU

`RenderThread_Frame` (P-005):
1. Wait for the build event.
2. `iface+8` BeginFrame.
3. `sub_1443C38A0` executes the queued DL nodes in order. Each node runs its command list; types flagged for subrender go to `qword_149C3BA30`.
4. `iface+0x10` EndFrame.
5. Flip `ctx+0x5C`.
6. Signal `ctx+0x40`.
7. `sub_1450070F0` fires the end-of-frame delegate list (`ymmword_1471B8DA0`).

Command lists are handed to the submit thread through the 96-entry packet ring. `sub_142481E90` (P-006):
- **Type 3** packets obtain a frame-event token: `device+0x280` WaitFrameEventX → `qword_1475E0E88`.
- **Type 1** packets run a callback.
- **Present** packets do the following:
  1. stamp stage 5 (`sub_140A1C290`)
  2. optionally wait for the frame token from 16 frames back (`qword_1475DE4B0` history)
  3. `queue+0x100` **PresentX**(planeCount, planes, params)
  4. stamp stage 6
- Batched lists go out through `queue+0x118` (ExecuteCommandLists2X). `queue+0x80` Signal ends each batch.

Device and queues (P-006):
- device `qword_148759D00`, with 11 alias copies
- main queue `qword_148759FF8`
- `CreateCommandQueueX` queues `qword_1475E7038/40/48/50`
- display-change notifier `qword_1475DE450` (resolution at `+40/+44`)

**Per-frame GPU pass order is NOT established** in this pass. The DL type order above is the *recording* order of the main-scene phase (65 → 66…82 → 83). The seed functions (lighting `sub_140CBD110`, G-buffer `sub_145A2BFD0`, shadows `sub_1416C8260`/`sub_141116B90`, LUT `sub_141F8DCE0`, ACES `sub_145B06AA0`, bloom `sub_141DF8210`, FidelityFX `sub_1428EF700`) were not mapped to DL types. That is the next step: grep the DL builder bodies (e.g. `sub_1415B4AA0`, `sub_143296180`) for calls into those seeds.

## 4. Viewport and world→screen (P-007)

- `CViewport* vp = *(CViewport**)&xmmword_14A94D9F0`. The grcViewport is at `vp+0x10` (0x730 bytes), and the source camFrame is at `vp+0x740`.
- Snapshot ring: `grcViewport g_vpSnap[4]` at `0x14A94BBB0` (stride 0x730), followed by `camFrame g_camSnap[4]` at `0x14A94BBB0+0x1CC0` (stride 0xB0). The ring index is `(int)qword_14A210D10`.
- In the grcViewport (offsets relative to `vp+0x10`):

  | Offset | Content |
  |---|---|
  | `+0x080` | Projection (jittered) |
  | `+0x140` | View |
  | `+0x180` | Projection (main) |
  | `+0x1C0` | Camera world (rows right/fwd/up/pos, w=1) |
  | `+0x6D0..+0x6F4` | near, far, fovDeg, aspect, tan(fov/2) |
  | `+0x720/+0x724` | width/height (M) |

- Projection is reversed-Z, right-handed, row-vector:
  - `P[0][0]=1/(tan·aspect)`
  - `P[1][1]=1/tan`
  - `P[2][2]=n/(f−n)`
  - `P[2][3]=−1`
  - `P[3][2]=f·n/(f−n)`

**Recipe** (game thread, after the camera update; use the slot just written):

```c
grcViewport *v = (grcViewport*)(0x14A94BBB0 + 0x730 * (int)*(int64_t*)0x14A210D10);
// World position: the camera stores sector-encoded positions (F-015). sub_140875BC0 decodes w-lane int16 sector ×(8589936704.0 bit-pattern scale)
// and adds it to xyz. Convert the entity position to the same absolute float frame before the transform.
float4 p = {x, y, z, 1};
float4 c = mul(mul(p, v->view /*+0x140*/), v->proj /*+0x080 or +0x180*/);
if (c.w <= 0) offscreen;
sx = (c.x/c.w*0.5f+0.5f)*W;  sy = (0.5f - c.y/c.w*0.5f)*H;   // W,H from +0x720/+0x724 (M) or the back-buffer size
```

Caveat (L): if large-world precision is handled by camera-relative rendering, then the view translation may already be camera-relative (row 3 = −pos·R uses the decoded absolute position, H). Validate by projecting the camera's own forward point.

## 5. HUD / debug / overlay (P-008, partial)

- CScriptHud skeleton init `0x1458A2EAE`. `sub_1429DF820` resets HUD components for init mode 8.
- DrawText Manager ctor `sub_141D08450`.
- `rage__SimpleScaleform` reflection at `0x14592628F`.
- ScaleformRenderManager is a plausible crack.
- The Scaleform render entry and debug-line buffers are **not traced**.
- Overlay hook recommendation:
  1. End-of-frame delegate via `sub_141D5A4E0` (render thread)
  2. Hook the PresentX site in `sub_142481E90`
  3. Inject a draw list from a hooked phase `BuildDrawList`

## 6. Diagram

```mermaid
flowchart TD
  subgraph Main["Main thread (type 1)"]
    CAM[camManager update] --> SNAP["sub_140A81940: CViewport SetCamera sub_140874E80<br/>memcpy → g_vpSnap[idx] 0x14A94BBB0"]
  end
  subgraph Build["DL build task (type 16) sub_143D967B0"]
    B0["sub_140804940"] --> B1["DL62, DL32"] --> B2["phases vfn+0x70"] --> B3["DL90"] --> B4["phases vfn+0x68 BuildDrawList<br/>(31 phases, qword_14983C0E0)"] --> B5["frame end DL64"]
  end
  SNAP --> B0
  B4 -->|"sub_144FF03C0 nodes"| RING[("dlDrawListMgr qword_149C3B740<br/>ring[128] @+0x50")]
  subgraph Render["Render thread (type 2)"]
    R0["RenderThread_Frame sub_1423CF210"] --> R1["BeginFrame iface+8"] --> R2["sub_1443C38A0 execute nodes"] --> R3["EndFrame iface+0x10"] --> R4["end-of-frame delegates sub_1450070F0"]
    R2 --> SUB["Subrender x5 qword_149C3BA30"]
  end
  RING --> R0
  subgraph GPU["Submit thread sub_142481E90"]
    G0["packet ring[96]"] --> G1["queue+0x118 ExecuteCommandLists2X"] --> G2["device+0x280 WaitFrameEventX"] --> G3["queue+0x100 PresentX"] --> G4["queue+0x80 Signal"]
  end
  R3 --> G0
  SUB --> G0
```

## 7. Open items
- Map the seed pass functions to DL types to get the true GPU pass order (G-buffer → shadows → lighting → post → FidelityFX → HUD).
- Phase and DL names: the per-phase hashes passed to `sub_141AA4900`/`sub_1415DDF70` (e.g. 2006403032/277185042) are uncracked.
- Confirm the PresentX planes and params layout (`pkt+0x38` count; the planes array is built just before the call).
- Scaleform movie render entry; debug primitives.

## 8. Gap pass (ledger P-009 … P-017)

### 8.1 Per-frame GPU pass order (render-stage enum, P-009/P-010/P-011)
`sub_140369A50(ctx, id)` stamps `ctx+8 = id`. Ids rise monotonically through every multi-stage function, so stage number ≈ GPU order. Execution order = DL enqueue order.

| Stage(s) | Owner (DL type / fn) | Content (technique evidence) |
|---|---|---|
| 0 | DL62 `sub_142246990`, DL32 | frame begin / globals |
| 1–2 | `sub_1415298E0` | `visibility_buffer` |
| 4–11 | DL17 | early (untagged) |
| 12, 53 | DL45, DL21 (16× cascade-like phase) | `meshlet_culling`; DL21 = shadow cascades (L) |
| 18–36 | DL7, DL8, DL36 (+22–29), DL58, DL33, DL41 | DL36 → `sky_scattering` at 26/27 |
| 40–61 | DL67, DL37, main scene `sub_140137470` (43, 48), 50–52, DL27/28/23+n/48 (54), DL42, DL40, DL43 | scene geometry buckets incl. `deferred_draw` G-buffer (L) |
| 62–83 | DL1 `sub_1415B4AB0` | water mask (66), distant (67), deferred/tiled lighting (68), particles prerender (69), shadow mask clear + cascade processing + GI probes + mirror + TAA prep (70), scattering + shadow reveal (71), probes/SSS (72–73), indirect diffuse (74), stochastic reflections (75), VRS/SSS/TAA (80) |
| 88–111 | DL11 | fire, water shading, silhouettes, reflections |
| 112–128 | DL13, DL14 | lightning, VRS, `water_clip_fx`, forward `im` |
| 131 | DL60 | `vfx_trail`, `EntityMask`, `ContourMode` |
| 135 | DL15 `sub_1404ADB70` | TAA (`sub_14146C320`) |
| 137–174 | `sub_1417BD7F0` (22 KB, called from DL15) | ACES prep 137 → TAA2/FSR 145 → hair 147 → **Bloom 148** → distortion 156 → postfx 163 → … → final 171–174 (+radar) |
| 178 | DL30 `sub_140FDAAE0` | **UI**: uiMap movies, script HUD layers 2/4/8/0x10 |
| 183–185 | `sub_1425F4EF0`, `sub_140118CB0` | composite/output (`postfx`) |
| 187 | `sub_142257860` / `sub_142257E80` / `sub_144FD1B20` | pre-present (`postfx_splines`, `qr_code`) |
| 191 | DL16 | `im` |
| 192 | DL64 frame end | — |

FidelityFX: singleton `qword_147B98E08` (vtable `off_146300B50`, `+0x60` = `sub_1428EF700`), reached from the TAA path at stage 80/135/145.

### 8.2 Queues (P-012)

| Wrapper | Queue | Desc | Kind |
|---|---|---|---|
| `off_1468929D0[0]` = `&unk_1475E0E98` | `qword_148759FF8` | `{DIRECT}` | main |
| `[1..4]` | `qword_1475E7038/40/48/50` | `D3D12XBOX_COMMAND_QUEUE_DESC` `{COMPUTE, 0, pipe 1/2/3/0, q 0/0/0/1}` | async compute |

All queues are submitted by `sub_142481E90`. Each packet carries `{queue*, idx}`. The per-pass queue choice is a runtime probe.

### 8.3 HUD (P-013)
- `HudBuf[2]` sits at `0x1492C76F0 + 32008*i`: 400 × 80-byte entries, count at `+32000`.
- Write index = `(int)qword_14A210D10`; read index = high dword.
- Writer `sub_143C34710` (sprite/rect) runs under lock `qword_14AAD44E0`. It is called from script native handlers `sub_143C07A00/B10/C20/D40`.
- Reader: DL30 → `sub_1429E4920(layer)` → `sub_1450A69B0` → `sub_1401E9FF0` → `sub_1429E3220`.
- Scaleform movie draws are vtable-dispatched (not statically resolved) and are assumed to be in the same stage 178.

### 8.4 Debug draw (P-014)
There are no debug-draw strings, so it is compiled out (M). Generic primitives use the `im` technique only.

### 8.5 Viewport (P-015)
- `+0x720/+0x724` are the pixel width/height (floats).
- View `+0x140` is **absolute world**: positions are sector-decoded ×32 m. It is not camera-relative.
- `+0x380` holds the raw-vs-smoothed relative view.
- Render projection is `+0x080` (jittered); cull/gameplay projection is `+0x180` (M).

**World→screen recipe:**
1. Compute `p = (x+32sx, y+32sy, z, 1)`.
2. Compute `c = p·View·Proj180`.
3. Reject the point if `c.w ≤ 0`.
4. Compute `px = (c.x/c.w·0.5+0.5)·W` and `py = (0.5−c.y/c.w·0.5)·H`.

### 8.6 PresentX (P-016)
Present entry is 80 bytes:
- `+8+24i` plane: `{res*, colorSpace, right, bottom}`
- `+56` count
- `+62` flags byte
- `+72` frame id

Each plane maps to `D3D12XBOX_PRESENT_PLANE_PARAMETERS{Token, 1, &res, &{0,0,r,b}, &{0,0,1,1}, colorSpace}`.

### 8.7 Overlay hooks (P-017)
1. Main thread: queue rects/sprites through `sub_143C34710` under the `qword_14AAD44E0` lock.
2. Render thread: hook `sub_1429E4920` at `layer==0x10`.
3. Submit thread: hook the PresentX site in `sub_142481E90` (plane 0 resource at `entry+8`).

### 8.8 Runtime probes (not run; no title/GPU launch in this pass)
1. Breakpoint on `sub_140369A50`: log `edx` per thread for one frame. Expect a non-decreasing id sequence matching 8.1.
2. Log the bound RT/DSV per stage (or `XS_DUMP_TARGETS` + `passgraph.py`). Expect G-buffer MRTs before 62 and lighting inputs in 68–70.
3. At the `+0x118` call in `sub_142481E90`, log `pkt[1]`. Any value 1–4 is async compute; note the stage ids of the lists.
4. `qword_147B98E08->vfn[+0x60]` and `sub_1428E3CA0` should fire once per frame, in that order.
5. Count increments at `0x1492C76F0+32008*i+32000` while a script draws.
6. Project the player and `camPos + 10·fwd` using 8.5.
7. Under the Wine `+d3d12_xs` PresentX trace, expect a plane count and dimensions matching `entry+20/+24`.

Scripts and indexes for this pass are in `triage/deep/gap/`:
- `cg_build.py` → `cg.tsv`, `strs.tsv`
- `gv_build.py` → `gv.tsv`
- `namecalls.py` → `names.tsv`, `tg.tsv`
- `stages.py`, `tagseq.py` (with `postfx_seq.txt`, `ui_seq.txt`), `upto.py`, `dlmap.py`
