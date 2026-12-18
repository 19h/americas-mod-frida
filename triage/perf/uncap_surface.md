# Frame-rate uncap surface (30 → 60 / 120 / uncapped)

Ledger: `mod/findings.md` section U (U-001 to U-007). Pacing background: [frame_pacing.md](frame_pacing.md),
F-046 and F-047. Nothing here has been applied. No bytes were patched, the IDB was not saved, and no runs were made.

## 1. Where the cap comes from

| Field | Config off | Member (joaat) | Value in console presets | Code default |
| --- | --- | --- | --- | --- |
| tripleBuffered | +524 | `0x492F95E8` | false | 0 |
| frameRateLimit | +528 | `0x72A45E99` | **30** | 0 (parser default) |
| vSync | +532 | `0xE9E67B25` | 2 (SafeMode: 1) | 2 |

- Config = settings+1104 (`system`), and `video` = config+472 (U-001).
- The source is `platform:/data/settings/presets.zmt` (data.rpf row 484, RBF0). It is loaded by `Settings_LoadPresetsFile` `0x141D6FF00`.
- The preset key is `0xBEEFBABE` on Series X and `0xDEADBEEF` on Series S (`Settings_ApplyPlatformPreset_maybe` `0x145B56BC0`, U-002).

## 2. What reads frameRateLimit (all follow the one value)

```
config+528 ──► appliers 0x1422434A0 / 0x141E0FB30 ──► g_FramePeriodUs 0x1498F84AC = 1e6/clamp(v)
   │                                                  ├─► 0x14247AB10 present interval (table 0x1461ECE60, 60/120 Hz rows)
   │                                                  ├─► 0x140120530 QPC limiter (Sleep/spin)
   │                                                  └─► 0x143EAF5D0 target fps (scripts, quota scaler)
   └─► App_GetTargetFrameRate 0x142241FD0 ──► g_fMinFrameTime 0x146849844 = 1/fps (fwTimer_Step floor)
```

If frameRateLimit = 0, the present interval goes to 1000 fps while the sim floor falls back to refresh/vSync = 30. That mismatch is the double-speed hazard. Use ≥1000 for uncapped, never 0.

## 3. Ranked plan

| # | Target | Change | Risk |
| --- | --- | --- | --- |
| 1 | 60 | config+528 = 60 (manager+3752 current copy, or the pending copy plus re-apply via `sub_1422429D0` / `sub_141D70C40`), or edit the preset data | low |
| 1 | 120 | config+528 = 120. On console the present uses 8333 µs only if a 120 Hz mode is listed; otherwise 16667 | medium (U-005 frame-counted items) |
| 1 | uncapped | config+528 = 1000 | medium-high |
| 2 | any | code fallback (proven in `runtime/native-fps/native-cadence-60.exe`); see the table below | low |
| Wine | any | also set `XS_FRAME_INTERVAL_US` = 16667 / 8333 / 1000. The XS device fails the IDXGIDevice QI, so 120 Hz is never seen (U-004). Setting only the env var doubles the sim speed | — |

Code fallback sites. File offset = RVA − 0xC00.

| RVA | Function | Original | New |
| --- | --- | --- | --- |
| `0x1E0FC62` | `sub_141E0FB30` | `8B 87 10 02 00 00` | `B8 <fps:le32> 90` |
| `0x224359A` | `0x1422434A0` | `8B 86 10 02 00 00` | `B8 <fps:le32> 90` |
| `0x2241FE2` | `App_GetTargetFrameRate` | `74 12` | `66 90` |
| `0x2241FE9` | `App_GetTargetFrameRate` | `8B 80 10 02 00 00` | `B8 <fps:le32> 90` |

## 4. Hazards (things that assume 30 fps)

| Item | Class | Effect above 30 | Conf. |
| --- | --- | --- | --- |
| fwTimer dt floor/clamp [1/fps, 1/15] | dt | handled by the plan; the 1/15 clamp only matters below 15 fps | high |
| `FixedStep30Hz_Tick_maybe` `0x144FEFB40` | fixed-step | stays ≤30 Hz, decoupled | high |
| `fminf(x,1/30)` clamps, (1/30)/dt ratios | dt | safe | high |
| `FramePacing_ScaleCountByTargetFps` `0x140234490` (×0.5 at ≥60, ×0.7 at 40) → dequeue quota `sub_1429D0E50` | target-fps keyed | 60: same per-second rate; 120: 2× | medium |
| Frame-counter modulo staggering (`%3,%5,%10,%14,%30,%120`, 7 functions) | frame-counted | N× more per second | medium |
| `sub_144527E40` 1/60-or-1/30 frame threshold | frame-duration | minor | low |
| `FrameTime_UpdateAdaptiveScale_maybe` `0x14257F820` | frame-counted EMA | benign (clamps at window min) | medium |
| Physics: one variable-dt step per frame (X-003) | dt | stability at small dt and CPU cost not verified | medium |
| Scripts tick once per frame-counter change (Y-006) | frame-counted | depends on whether scripts use timers or frame counts | low |
| 82 functions using the 1/30f constant `0x14615B6B4` | mixed | only sampled | low |
| DRS / TAA | — | no DRS strings found; TAA not checked | low |

## 5. Open items

- Whether a saved user settings file overrides the preset (`sub_1422367A0`, `sub_1422437A0`).
- The contradiction in U-004: the Wine trace shows idx 2 although the refresh QI fails.
- The owner of `0x144FEFB40`. The 33.333 ms accumulator in `sub_141337EF0`.
- Semantics of each modulo-stagger site, and CPopulationConfig `*PopulationFrameRate`.
- Script natives that expose frame counts.
- A runtime check of sim parity at 60 fps: world clock against QPC.
