# Camera and rendering triage: game_scarlett_master.exe

Task: triage the camera system (final frame, FOV, clip planes, directors), the projection, the render thread, the D3D12.X device and the render phases, for modding. Each claim below points to a ledger entry R-001 to R-010 in `../findings.md`.

**Scope:** all addresses are in IDB `db5572009a4f` (image base 0x140000000). The IDB was **not saved**, and no bytes were patched.

## 1. Camera system (cammanager, joaat 0xA571EEF5)

| Item | Address | Notes |
|---|---|---|
| Skeleton init / shutdown | `sub_141E199E0` / `sub_143238140` | R-003 |
| `camManager_Update` | `0x140C6C630` | Iterates directors, blends, picks the dominant camera, then publishes (R-004). |
| `camManager_PublishRenderedFrame` | `0x140F51CB0` | Writes `g_camRenderedFrame`. |
| `camFrame_CopyValidated` | `0x1453AF8B0` | Clamps FOV, near and scale (R-005). |
| `camFrame_ctor` | `0x140809010` | |
| `g_camDirectors` / count | `0x148012930` / `0x148012938` (u16) | The director's camera is at `dir+0x238`. |
| `g_camDominantDirector` | `0x1498C14E8` | |
| `g_camDominantRenderedCamera` | `0x1498C1580` | Copied to `0x1498C1588`. |
| **`g_camRenderedFrame`** | **`0x14A02CF40`** | The authoritative final camera. |
| Post-update (snapshots) | `sub_140A811E0` → `sub_140A81940` | R-009 |

### camFrame layout (0xA8 bytes; R-005, R-006, R-008)

| Offset | Field |
|---|---|
| `+0x00` | right vector (row a) |
| `+0x10` | **forward** vector (row b); pitch = `asin(f.z)`, heading = `atan2(-f.x, f.y)`; Z is up |
| `+0x20` | up vector (row c) |
| `+0x30` | position. xyz are local floats; `w` holds two int16 **sector** indices (X, Y) with 32.0 units per sector |
| `+0x40` | vec4, default all 1 |
| `+0x50` | **full vertical FOV in degrees**, clamped [1, 130]; used as `tanf(fov * π/360)` |
| `+0x54` | near clip, ≥ 0.01 |
| `+0x58` | far clip |
| `+0x5C` | scale, ≥ 0.001 |
| `+0x60..+0x9F` | DOF and motion-blur style parameters |
| `+0xA0` | value in [0, 100] |
| `+0xA4` | u16 flags: `0x4` position cut, `0x8` rotation cut |

**World position:** `x + 32*(int16)w_lo`, `y + 32*(int16)w_hi`, `z`. Use `camGetRenderedPosition` (`0x144F2B0E0`, 340 callers) rather than the raw floats.

### Accessors (renamed in the IDB)

| Name | Address | Returns |
|---|---|---|
| `camGetRenderedRight` | `0x1407CE5C0` | `+0x00` |
| `camGetRenderedForward` | `0x1451FCCF0` | `+0x10` (136 callers) |
| `camGetRenderedUp` | `0x1407CE5D0` | `+0x20` |
| `camGetRenderedPosition` | `0x144F2B0E0` | decoded world position |
| `camGetRenderedFov` | `0x1453D3CD0` | `+0x50` |
| `camGetRenderedNearClip` | `0x143DDC150` | `+0x54` |
| `camGetRenderedFarClip` | `0x1406CDFC0` | `+0x58` |
| `camCopyRenderedFrameTo` | `0x1441A4140` | copies the frame to `a1+32` |
| `camSetRenderedFrame` | `0x145DB2BD0` | validated write into the global; the natural mod hook point |

Derived globals (R-005):
- heading `dword_14A951450`, pitch `dword_14A02CFF8`, roll `dword_1498C14E0`
- velocity `xmmword_1498C1460` and `xmmword_149E58200`
- angular speeds `dword_1499AAC18` and `dword_1499AAC1C`

## 2. Viewport and projection

- I found no standalone projection builder. Consumers compute `tanf(fov·π/360)` themselves, as in `sub_14266AE50`, which builds frustum steps along the forward vector.
- `sub_140A81940` builds a 0x730-byte viewport-like block through `sub_144A247E0(frame, dominantCam, obj)` and stores per-buffer copies at `0x14A94BBB0 + 0x730*idx`. The camFrame copies are at `0x14A94BBB0 + 0x1CC0 + 0xB0*idx`, where `idx = qword_14A210D10` and there are probably 4 buffers (R-009).
- **Open:** confirm the matrix layout inside the 0x730 block and decompile `sub_144A247E0`. It is the prime candidate for the grcViewport `SetCamera` / `ComputeMatrices` analogue.

## 3. Render thread and device

| Item | Address | Notes |
|---|---|---|
| `RenderThread_Entry` → `RenderThread_Main` | `0x1423CEFB0` → `0x1423CEFE0` | Loops until `sub_145441BE0(ctx+0x28)` (R-002). |
| `RenderThread_Frame` | `0x1423CF210` | See below. |
| Command executor | `sub_1443C4690(qword_149C3B740)` | 128-slot ring at `this+0x50`, ring index at `+0x454`. Commands are `{next, fn, aligned payload}` (R-009). |
| `qword_149AB39D8` | | A QPC frame timer, **not** the renderer (R-001). |
| `grcDevice_InitClass` | `0x142478440` | `D3D12XboxCreateDevice` at `0x1424785B7`, IID ID3D12Device11 (R-007). |
| `g_d3dDevice` | `0x148759D00` | 86 xrefs; out-pointer global `0x1475DF048`. |
| XboxBvhBuilder construction | `0x14247944F` | |
| FidelityFX `ffxDispatch` | thunk `0x145F3FFB0` | Called from `sub_1428EF700` at `0x1428F03DB`. |

`RenderThread_Frame` structure:
- kick event at `ctx+0x38`
- interface at `ctx+8`: vfn `+0x18` is BeginFrame
- `sub_1423CF3E0` / `sub_1423CF3F0` are frame begin and end
- `sub_1423CF4C0` is the idle path

## 4. Renderer systems (skeleton)

| System | Functions |
|---|---|
| CRenderer `0x9EAF5465` | init `sub_140CBA630` (mode 2 builds config from `g_GameConfig+0x20` → `+0x4B8`, then sets up lighting through `sub_140CC8170` / `sub_140CBE210`); shutdown `sub_142605980` (about 40 teardown calls in mode 1) |
| CRenderTargetMgr | `sub_142610FC0` |
| postfx | `sub_141E777E0` |
| Cascade shadows | `sub_1456FDCE0` |
| lights | `sub_14573FDB0` |
| CScriptHud | `sub_1429DF820` / `sub_1429E4600` |
| CRenderThreadInterface | `nullsub_1` |

## 5. Frame-graph seeds (R-010)

| Stage | Functions |
|---|---|
| Shadows | `sub_1416C8260` (screen-bounds clear), `sub_141116B90` (shadow reveal tiles), `sub_1415EAF50` |
| Lighting | `sub_140CBD110` (tiled and deferred lighting techniques), `sub_140CC4B00` (indirect diffuse) |
| G-buffer | `sub_145A2BFD0`, `sub_1457097E0`, `sub_145D5CFA0`, `sub_145BCF040` |
| Reflections | `sub_1432B2880`, `sub_14374F390`, `sub_145C11310` |
| Post-processing | `sub_141F8DCE0` (LUT), `sub_145B06AA0` (ACES), `sub_141DF8210` (Bloom) |

The retail build keeps few pass labels.

## 6. Not done and next steps

- **Present path:** check `RenderThread_Frame` → `sub_1423CF3F0` and `sub_1450070E0` for a D3D12.X `PresentX` or `ID3D12CommandQueue` call through `g_d3dDevice`.
- **Viewport:** decompile `sub_144A247E0` and confirm the layout of the 0x730 block.
- **Debug draw and HUD:** CScriptHud `sub_1429DF820`, `DrawText Manager` (string), and the Scaleform entry points.
- **Render phases:** map the command-producer side (who appends to `qword_149C3B740`) to build the phase order.
