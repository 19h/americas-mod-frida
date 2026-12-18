# Frame pacing and the 30 fps cap

Ledger: **F-046**, **F-047**; background on the timer in **Y-001** and **Y-002**. Static analysis only: DB `db5572009a4f`, offline dump `ext/early_xmas/game_scarlett_master.exe.c`, and PE bytes from `game/game_scarlett_master.exe`. Nothing was run and nothing was patched.

## 1. How the cap is produced

One number, the **target frame rate** (default 30), feeds two independent limits:

```
config(+528 fps, +532 swapInterval)           config = sub_14504C1B0()  (= vtbl[9]()+1104)
        │
        ├─► App_GetTargetFrameRate 0x142241FD0
        │       +528 ? +528 : (+532 ? refresh/+532 : 30.0)
        │       └─► g_fMinFrameTime = 1/fps     ──► fwTimer_Step dt floor  (LIMIT B: sim time)
        │
        └─► Settings_ApplyFramePacing_maybe 0x1422434A0   (and twin sub_141E0FB30)
                fps' = (+528==0 || +528>=1000) ? 1000 : +528
                qword_1498F84AC.lo = 1e6/fps'      (period, µs)
                byte_14A943950    = 0xFF           (interval index: auto)
                        │  per frame
                        ▼
              present packet byte_1475E0DD8: +60 u16 fps = 1e6/period, +62 idx
                        ▼
              sub_14247AB10(req)  — interval setter
                idx==0xFF → r = refresh (qword_14A9438D4 = 60/1 or 120/1)
                            idx = fps>r ? 1 : min(r/fps, 4)
                len = dword_1461ECE60[5*is120 + idx]
                ID3D12Device +0x270 SetFrameIntervalX(dev, NULL, len, period, 0)   (LIMIT A: present)
```

Frame-length table at `0x1461ECE60`, in µs:

| row | idx0 | idx1 | idx2 | idx3 | idx4 |
|---|---|---|---|---|---|
| 0 (60 Hz output) | 16667 | 16667 | 33333 | 50000 | 66667 |
| 1 (120 Hz output, `byte_14760E660=1`) | 8333 | 8333 | 16667 | 25000 | 33333 |

`byte_14760E660` is set when the display output's mode list contains a 120 Hz entry. Otherwise refresh is taken as 60/1.

**Defaults, with target 30:**
- 60 Hz output: idx 2, 33333 µs.
- 120 Hz output: idx 4, 33333 µs.
- In both cases the dt floor is 1/30 s.

## 2. Key globals

| Address | Meaning | Unit |
|---|---|---|
| config `+528` | explicit target frame rate (0 = derive) | Hz |
| config `+532` | swap interval used for the derived rate | vblanks |
| config `+524` (byte) | ORed with 2 → `dword_14A94390C` | count (frames in flight, medium confidence) |
| `qword_1498F84AC` lo | frame period | µs |
| `qword_1498F84AC` hi | custom length, copied to packet +64 | µs (custom mode) |
| `byte_14A943950` | interval index request (0xFF = auto) | index |
| `qword_14A9438D4` | output refresh {num, den} | Hz |
| `byte_14760E660` | 120 Hz mode available | bool |
| `g_fMinFrameTime` | simulation dt floor (Y-001) | s |
| `dword_1461ECE60[2][5]` | frame-length table | µs |

## 3. Review of the externally proposed patch set

None of these patches should be applied as written. F-046 has the detail.

| Patch | Verdict | Why |
|---|---|---|
| `0x14224359A` `mov eax,8333; nop` | **Reject** | Reads 8333 as fps, not µs. The clamp turns it into 1000 fps, so presentation drops to 1 vblank. `g_fMinFrameTime` is untouched: `App_GetTargetFrameRate` re-reads memory. The game would then advance 2× or 4× faster than real time. The patch also misses the second writer `sub_141E0FB30`. |
| `0x1422435F2` `xor eax,eax` | **Reject: crashes** | It overwrites 2 of 7 bytes. The leftover bytes decode to `xchg [rdx+rax],cl; add [rax],al`, a write to address 0 (F-047). The field is not VSync, and the following `or eax,2` makes it 2 anyway. |
| `0x142470DA1` 1000→120 | Reject; not needed | 1000 is an initial *period* in µs, not a reciprocal, and the history slots are rewritten every frame. |
| `0x14222617B` immediate | Reject; not needed | The quoted "original" bytes are wrong: the real value is `{0.05f, 50}`, meaning 50 ms. The replacement mixes units, and the value is only an initial setting. |
| leave `0x146159D50` (30.0f) alone | Agree | That constant has unrelated readers. |

## 4. What a coherent uncap requires

**The requirement.** Present interval and dt floor must change together. The only way to do that in one place is to raise the target rate itself: the *value* of config `+528`, or the return value of `App_GetTargetFrameRate` combined with both `qword_1498F84AC` writers.

**Option 1 (preferred): set config `+528`** to 60 or 120 before `0x1422434A0` runs, or re-run the apply afterwards. Both limits follow automatically:

| `+528` | Output | Period | Packet fps | idx | len | dt floor |
|---|---|---|---|---|---|---|
| 60 | 60 Hz | 16667 | 60 | 1 | 16667 | 1/60 |
| 120 | 120 Hz | 8333 | 120 | 1 | 8333 | 1/120 |
| 120 | 60 Hz only | 8333 | 120 | 1 (120 > 60) | 16667 | 1/120 (harmless: below the real frame time) |

Open: where `+528` and `+532` are populated from (title profile, setting, or platform) is not traced yet. That source is the cleanest place to make the change.

**Option 2 (code): patch both readers.** Patch `0x14224359A` to `B8 3C 00 00 00 90` (`mov eax,60; nop`) or `B8 78 00 00 00 90` (`mov eax,120; nop`), and the same pattern in `sub_141E0FB30`. Also make `App_GetTargetFrameRate` return the same value. Three sites have to stay in agreement, which makes this inferior to option 1.

**Wine-side note.** `work/wine/dlls/d3d12_xs/device.c` `xs_dev_SetFrameIntervalX` honours `length_us` and accepts an `XS_FRAME_INTERVAL_US` override. `WaitFrameEventX` sleeps to that cadence. The override changes presentation only. With the title's floor still 1/30, it has the same game-speed hazard as the rejected patch (a). Whether Wine's output exposes a 120 Hz mode decides which row of the frame-length table the title uses.

## 5. Things that are not the cap

- `dword_14A94390C` is not VSync (F-046 b).
- The `1/15 s` upper clamp on dt (Y-001) only matters below 15 fps.
- The telemetry strings (`AvgFps`, etc.) do not feed into pacing.

## 6. Verification plan (needs approval: these require a run)

1. Stock binary: read `qword_1498F84AC`, `word_1475E0E14`, `g_fMinFrameTime` and `+528`/`+532`, and enable the Wine `TRACE` of `SetFrameIntervalX(length_us=…)`. Expect 33333, 30, 0.0333, and either `+528 = 30` or `+528 = 0` with `+532 = 2`.
2. With `+528` set to 60 in memory and the apply re-triggered (or set before boot): expect 16667, 60, 0.01667, and `length_us = 16667`. Check that in-game clock advance per wall-clock second is unchanged (C-/Y- clock entries).
