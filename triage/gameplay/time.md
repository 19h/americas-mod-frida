# Time: frame timers, time scale, pause (agent Y)

Binary: `game_scarlett_master.exe`, image base 0x140000000, IDB db5572009a4f.
Ledger: Y-001 to Y-008 in `mod/findings.md`. Builds on L-004, L-005, L-007, L-009, L-011, L-012 (main loop) and Z-001 to Z-008 (clock and weather, see `weather_time.md`).
Types: `triage/gameplay/types/time.h`, checked with `gcc -fsyntax-only -std=c11 -Wall -Wextra`.

## How time flows through one frame

The order below is the default build configuration (`g_bUpdateTimersLate = 1`, Y-001). Every step is an observed call.

| # | Where | What happens to time |
|---|---|---|
| 1 | `CApp_RunGame_Update` step 1, `sub_142361910` | A pending deferred pause request (`qword_14A02D000`) may request a game pause or take a pause token (Y-003). |
| 2 | `CApp_FrameBegin` `0x142246930` | Profiler frame start (`qword_149AB39D8` vfn+0x10, L-012). `fwTimer_Update` is **not** called here unless the `updateTimersInOldLocation` command-line param is present (Y-001). |
| 3 | `CGame_Update` → skeleton update → world task graph (L-005..L-008) | Every system reads the timers stepped at the end of the **previous** frame: `g_fwTimer_Game` (`0x14ABBEF40`) for game ms and `step_s`. The scripts run inside the task-graph window only if nothing is paused and the game frame count changed (Y-006). The clock (Z-002) adds `g_fwTimer_Game` ms × the clock rate. Weather, time cycle and the melee/HUD/camera slow-motion writers update their time-scale slots here (Y-004). |
| 4 | `camManager_PublishRenderedFrame` | Writes time-scale slot 0 from the rendered camera frame (`frame+92`) and recomputes `g_fTimeScale` (Y-004). |
| 5 | `RenderThread_SyncMain` `0x1423CF6A0` | Main waits for the render thread (L-009). The wall time of this wait is part of the next dt. |
| 6 | `CApp_RunGame_Update` step 10 → **`fwTimer_Update` `0x1422264D0`** | (a) count live pause tokens and set `g_PauseTokenLevelBits`; (b) apply the deferred system-pause and game-pause requests; (c) recompute `g_fTimeScale` = min of the 7 slots (max in max mode); (d) `raw = (QPC − prev) × g_fQpcTicksToSeconds`; (e) step the 9 fwTimer instances (paused ones freeze); (f) write the cache `g_fwTimerCache` and the frame id `0x14ABCE29C` (Y-002). |
| 7 | `CApp_FrameEnd` | `++qword_149AB3B28`; profiler frame end. |

So the dt that systems use in frame N is the wall time of frame N−1 (QPC between two `fwTimer_Update` calls), floored at one display interval, capped at 1/15 s and multiplied by the time scale.

During loading screens, `sub_1421B7970` / `sub_1421B79F0` do `CApp_FrameBegin` → `fwTimer_Update` → the system-pause poll `sub_1422349E0` → streaming and UI pumps → `CApp_FrameEnd` (Y-001, Y-003).

## Real-time source

- **QPC.** `sysTimer_InitQpcFrequency` `0x144DAA2E0` caches `1/freq` (`g_fQpcTicksToSeconds` `0x149E4F5C0`), `1000/freq` (`0x14ABC3CA4`), `1e6/freq` (`0x149E4F5C4`) and `1e9/freq` (double `0x1471B6368`) (Y-006).
- **Previous stamp.** `qword_147446270`. `fwTimer_Update` reads QPC once for the delta and again to store the new stamp, so the time spent between the two reads is lost each frame (a few µs).
- **Target frame rate.** `App_GetTargetFrameRate` `0x142241FD0` returns an explicit fps, or refresh ÷ swap interval, or 30. `fwTimer_Init(1/fps)` stores it in `g_fMinFrameTime` `0x146849844` (Y-001).

## Frame delta: measure, clamp, smooth

`fwTimer_Step(t, raw, scale, clip)` `0x142226040` (Y-001, Y-002):

```
if clip:
    dt = min(raw, 1/15)
    if g_bUpdateTimersLate:              # default
        if raw < g_fMinFrameTime: dt = g_fMinFrameTime
        dt *= scale
        if scale != 1: dt = clamp(dt, g_fMinTimeStep, 1/15)
    else:
        dt = max(dt, g_fMinTimeStep) * scale
else:
    dt = raw * scale
ms        = (t.ms_carry*0.001 + dt) * 1000
t.ms_carry = frac(ms)
t.step_s = dt; t.step_ms = (int)(dt*1000); t.inv_step = 1/dt
t.prev_time_ms = t.time_ms; t.time_ms += (int)ms; t.frame_count += 1
```

- There is no smoothing or averaging. The only filtering is the floor and the cap.
- `g_fMinTimeStep` is about 3.33e-4 s at runtime.
- The sub-ms carry stops `time_ms` drifting at high frame rates.

## Time globals

| Address (IDB name) | Scale | Clip | Paused? | Use it for |
|---|---|---|---|---|
| `0x14ABBEF40` `g_fwTimer_Game` | scaled | yes | freezes | game time ms (`+0`), frame (`+4`), dt s (`+0xC`). 7141 / 702 / 1318 xrefs |
| `0x14AB5D010` `g_fwTimer_NonPausedScaled` | scaled | yes | runs | scaled time that keeps running in pause |
| `0x1474FA558` `g_fwTimer_ScaledNonClipped` | scaled | no | freezes | rare |
| `0x14856C6B4` `g_fwTimer_ScaledClipped2` | scaled | yes | freezes | rare, role unknown |
| `0x14A943768` `g_fwTimer_NonScaledClipped` | 1.0 | yes | freezes | real-rate game time (HUD ramps, UI timestamps). 444 xrefs to `+0` |
| `0x14A958358` `g_fwTimer_NonScaledPauseDt` | 1.0 | yes | time freezes, dt still written | UI/camera-style dt in pause |
| `0x14A958380`, `0x14AB73138` | 1.0 | yes | run | non-paused real time |
| `0x14A943788` `g_fwTimer_System` | 1.0 | no | runs | system time; frame count → `0x14ABCE29C` |
| `0x14ABCE278` `g_fwTimerCache` | — | — | — | {game dt, 1/dt, prev s, now s} |
| `0x149AB3B28` | — | — | — | u64 app frame counter (CApp_FrameEnd) |

The role names are behavioural; no strings name the instances (Y-002).

Accessors (Y-006):

| Function | Returns | Callers |
|---|---|---|
| `fwTimer_GetGameTimeMs` `0x1405F2EF0` | game ms | 39 |
| `fwTimer_GameSecondsSince(t)` `0x1406D1EE0` | `(game_ms − t)/1000` | 26 |
| `sub_14163C290(t)` | `game_ms − t < 3000` | 20 |

## Time scale and slow motion (Y-004, Y-005, Y-009)

- **Effective scale.** `g_fTimeScale` `0x146DF5B80` = **min** of the 7 floats at `g_TimeScaleSlots` `0x146DD88F0`. It becomes the **max** when `g_bTimeScaleUseMax` `0x14AB778B0` is non-zero.
- **When it is recomputed.** Every slot writer recomputes it immediately, and `fwTimer_Update` recomputes it again each frame.

| Slot | Owner | Values | Confidence |
|---|---|---|---|
| 0 | camera frame (`camManager_PublishRenderedFrame`, `frame+92`) | per camera | medium |
| 1 | script (`TimeScale_SetScriptSlot` `0x143E957B0`, from handler `scrHandler_SetTimeScale_cand` `0x143E91720` and a component-system callback `sub_142B1C7F0`) | any | high |
| 2 | HUD expand UI (`sub_142259160` cases 4/5, ramp `sub_141F68ED0`) | 0.1 / 1.0 | medium |
| 3 | special ability: focus vision and deadeye (`sub_140C4A7F0` asks the active ability object, vtable `+0xB8`; A-052) | ≤ 1 | high |
| 4 | melee dodge (`Melee_UpdateDodgeTimeScale` `0x142108DC0`, hash `player_meleedodge`) | ≤ 1 | high |
| 5 | vehicle slow motion on `INPUT_VEH_SLOWMO_UD` (`sub_140F88DE0`); not the on-foot ability | ≤ 1 | high for the input, owner feature open |
| 6 | event/clip enter/exit (`sub_144C3F050` / `sub_144C3F160`) | [0.2, 1] | low |

**Propagation**

- The scale reaches simulation **only through the scaled timers**. Anything that integrates with `g_fwTimer_Game.step_s` slows down: physics callers, animation, AI FSM timers (L-001), bullets (W-004), clock and weather (Z-002, Z-005).
- Only 13 functions read `g_fTimeScale` directly, and about 20 recompute the min inline.
- **Audio does not use it.** The audio thread clock is driven by the mixer sample count (Y-006).
- **Script-lock interaction.** While the save-operation lock `g_bScriptTimeScaleLocked` is set, script writes to slot 1 are ignored. A script scale of exactly 0 is converted into a real pause token (Y-005).

## Pause (Y-003)

Paused = `g_bGamePaused` (`0x14ABBE2E0`) **or** `fwTimer_IsPausedByToken()` (any live pause token) **or** `g_bSystemPaused` (`0x14ABBE2E1`).

| Source | Set by | Applied |
|---|---|---|
| Game pause | `fwTimer_RequestGamePause` / `…Unpause` (`0x142226A50/60`). Callers: the script handler `scrHandler_SetGamePaused_cand` → `Game_SetPausedByScript` (it also holds other script threads via byte `+925`), and the deferred request `sub_142361970` | next `fwTimer_Update` |
| Pause tokens | `PauseToken_Acquire(mask)` `0x1422269B0` / `PauseToken_Release(&h)` `0x1459A31D0`. Holders: pause menu (`PauseMenu_OnEnter_cand`, mask 1), save operation, deeplink, story resume, others (mask 1), and a radius-load wait `sub_1423D5150` (mask 2) | next `fwTimer_Update` (edge) |
| System pause | `sub_140878890` → `fwTimer_RequestSystemPause/ClearSystemPause` (`0x142226A70/80`), polled from the loading/frame pumps | next `fwTimer_Update` |

**What pause stops**

- Every pausable fwTimer freezes: game, scaled, non-scaled clipped. Their dt is not zeroed, but time and frame count stop. `0x14A958358` keeps a valid dt.
- The script tick is skipped (`CTheScripts_TickGated`, Y-006).
- The clock and weather updates return early (Z-002, Z-006).
- About 500 call sites test `fwTimer_IsPausedByToken`.
- **Physics.** `sub_142E7D530` is skipped (L-005 step 13), but its body is a request drain, not a physics step (Y-007).

**Reset.** `fwTimer_SessionReset` `0x145A55240` is the `fwTimer` (0x43198286) gameSkeleton element. It clears all pause flags and resets slots 0, 1 and 3 (Y-008).

## Fixed vs variable step (Y-007)

- **The timer layer is variable-step.** There is one `fwTimer_Update` per frame, no accumulator and no substep loop. dt ∈ [1/fps, 1/15] × scale.
- **Render.** It runs one frame behind main (L-009). No interpolation alpha is published.
- **Physics.** Whether the physics engine substeps internally is for agent X. Nothing in the timer code splits the step, and the `Timestep`/`TimeScale` names found among cracked hashes have no traced owner.
- **Correction.** L-004/L-011 described `byte_147453CC0` as "fixed step". It only moves the update location and adds the 1/fps floor (Y-001).

## In-game clock link (Z)

- `CClock_Update` (Z-002) reads `g_fwTimer_Game.time_ms` (`fwTimer_GetGameTimeMs`).
- It is gated by the same three pause sources.
- It therefore follows the time scale: at scale 0.5 a game minute takes 10 s instead of 5 s.
- Weather transitions use `g_fwTimer_Game.step_s` (Z-005).

## Script and network time

- **Script time.** Scripts tick at most once per change of `g_fwTimer_Game.frame_count` and not while paused (Y-006). The candidate handlers for setting time scale and pausing the game are `0x143E91720` and `0x143E906E0`. Their 64-bit script hashes are 0xAF7AB7A9697D509F and 0xD74E21B50513F772, and their names are unproven (Y-005).
- **Wall-clock / POSIX time.** Imports `_time64` (18 refs), `GetSystemTimeAsFileTime`, `GetSystemTimePreciseAsFileTime` and `GetLocalTime` exist. They are not traced here.
- **Network-synchronised time.** Not found in this pass.

## Mod recipes

- **Frame delta.**
  - Game: `((fwTimer*)0x14ABBEF40)->step_s`, i.e. `*(float*)0x14ABBEF4C`.
  - Real: `((fwTimer*)0x14A943788)->step_s`.
  - Real but pausable: `0x14A943774`.
- **Game time.**
  - `*(uint32_t*)0x14ABBEF40` ms.
  - Frame: `*(uint32_t*)0x14ABBEF44`.
- **Slow motion.**
  - Call `TimeScale_SetScriptSlot(0.3f)` (`0x143E957B0`); restore with `1.0f`. The lowest slot wins, so game slow-mo stacks.
  - To go faster than 1.0, call `TimeScale_SetUseMax(1)`, then set the script slot to more than 1. Restore with `TimeScale_SetUseMax(0)`. Note that `sub_142B1CA30` toggles this mode too.
  - The step is capped at 1/15 s after scaling, so very high scales are limited by frame time.
  - To make the game's own focus/deadeye slow motion endless, leave the slots alone and set the ability's infinite flag (`actor_stats.md` §4.1).
- **Freeze / unfreeze.**
  - Hold a token: `h = PauseToken_Acquire(1)`, then `PauseToken_Release(&h)`. Tokens stack with the game's own pauses and take effect at the next `fwTimer_Update`.
  - Or use `fwTimer_RequestGamePause()` / `fwTimer_RequestGameUnpause()`. These share one flag with scripts.
  - A mod that must keep running while frozen should read `g_fwTimer_System` or `g_fwTimer_NonPausedNonScaled` (`0x14A958380`).
- **Hook point.** Hook `fwTimer_Update` (post-call) to see the final dt for the next frame, or `fwTimer_Step` to rewrite a single instance.

## Confidence summary

| Claim | Confidence |
|---|---|
| fwTimer layout, step math, update location, floor/cap | high |
| Instance roles (names) | medium (behavioural) |
| Pause sources and token mechanics | high |
| Pause-token holders' identities | medium |
| Time-scale aggregation | high |
| Slot owners 1, 3 and 4 | high |
| Slot owner 5 | high for the vehicle input, feature unknown |
| Slot owners 0 and 2 | medium |
| Slot owner 6 | low |
| Script handler identities | medium |
| Audio clock independence | high (formula), medium (48 kHz/256 interpretation) |
| No accumulator in timer layer | high |
| No accumulator in physics | open (agent X) |

## Open items

- How a script that set the game pause clears it, given that scripts do not tick while paused. Candidates are `sub_140BB47E0(4)` and a non-script path.
- The vehicle feature behind slot 5, and the owners of slot 6 and of the reflected type 0x23E1EFF2 (`TimeScale`, `BlendOut`, `Duration`). Also the owner system of the slot-1 component callback `sub_142B1C7F0` and its max-mode toggle.
- The meaning of `g_bSystemPaused` (`sub_145071940`, `sub_142234800` status) and of `0x14856C6B4`.
- Physics substepping and render interpolation (agent X / render pass).
- Network time and wall-clock uses of `_time64`.
- Names of the setting hash 0x8F53FA9A and of the two script-handler 64-bit hashes.
