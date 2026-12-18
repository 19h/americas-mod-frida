# Weather, clock and time cycle (agent Z)

Binary: `game_scarlett_master.exe`, image base 0x140000000, IDB db5572009a4f.
Ledger: Z-001 to Z-008 in `mod/findings.md`. Related entries: L-011 (`g_fwTimer_Game`) and L-017 (task graphs).
Types: `triage/gameplay/types/weather_time.h`, checked with `gcc -fsyntax-only -std=c11`.

## Per-frame order

Every arrow below is an observed call. The order between graphs comes from L-017 and has not been measured.

| Step | Unit | Path | Result |
|---|---|---|---|
| 1 | Clock | graph `qword_1499AAD40`, task 0xAB14A6BD → `sub_141511FE0` → `sub_1415120B0` (CClock_Update) | Advances `0x14AB5CDC0` by the game timer. `dword_148D7A990` receives the seconds moved this frame. (Z-002) |
| 2 | Weather | graph #2, task 0x3018C2A5 → `sub_140B0BEC0` → `sub_140B0C990` → `sub_142370F50` | Advances the schedule, cross-fade and transition, then fires change callbacks and about 20 effect updaters. (Z-006) |
| 3 | Sun and moon | `sub_143D82CB0` → `sub_140279FD0` → `sub_1454FFCD0` | Writes the sun vector `0x148617FD0` and probably the moon vector `0x148617FF0`. (Z-008) |
| 4 | Time cycle | graph #2, task 0xDB4ADDD8 → `sub_1405DCC20` → `sub_1405DCC40(1)` | Blends keyframes into `0x14AB48D40`. It runs again as `sub_1405DCC40(0)` after the camera update, from `sub_140A81940` → `sub_141BCD930`. (Z-007) |

The pause gates are `byte_14ABBE2E0`, `byte_14ABBE2E1` and `sub_144F7B6A0()`. They stop both the clock and the weather.

## Clock (Z-001 to Z-003)

**State**

`0x14AB5CDC0` holds 8 i32 fields: weekday, day, month (0-based), year, hour, minute, second, subsecond.

**Rate**

- `0x147F028E4` holds ms per game minute; the default is 5000.
- `0x147F028E0` is an f32 multiplier.
- `sub_1410344A0` returns the effective ms per game minute.

**Freeze**

- Setting `0x147F028DC = 1` puts the clock in fixed mode.
- Setting `byte_1492E0031 = 1` holds the clock.

**API**

| Function | Purpose |
|---|---|
| `sub_143013920(h,m,s)` | Set time |
| `sub_143013AE0(d,mo,y)` | Set date |
| `sub_143013930` | Add time |
| `sub_1430138D0(ms)` | Set rate |
| `sub_143013A50` | Advance to a target time |

**Data and save**

- Data-file record type 42 is parsed by `sub_141B3ED70`. It holds:
  - the `fixed`/`dynamic` mode;
  - up to 24 `sample` entries (hour, duration, `uw_tc_mod`, interpolation type);
  - `region` names, with region 0 = `GLOBAL`.
- The savegame struct is `CSimpleVariablesSaveStructure`.

## Weather (Z-004 to Z-006)

**Data**

- Every record of type 26 is parsed as `CContentsOfWeatherXmlFile` (parser name).
- It yields three tables:
  - the 56-B `WeatherType` table at `*(u64*)0x14AB45EB8`, with its count in the low dword of `0x14AB45E80`;
  - the 368-B visual settings table at `*(u64*)0x14AB45E98`, built from the parser type 0xC6A7215F, whose members include `Sun`, `WindMin`, `WindMax`, `Rain`, `Snow`, `Fog` and `Sandstorm`;
  - a list of timecycle file names at `0x14AB45ED0`.
- `WeatherType.settings->timecycle_hash` at +332 selects the keyframe slot.

**State**

- `0x14AB46190` holds {prev, next, blend}.
- `0x14AB461B0` holds the timed transition: target, total ms, remaining ms and progress.
- `0x14AB461CC` is the override type.
- `0x14AB461D0` is the freeze flag.
- `0x14AB46140` is the position in the schedule. It is saved with the game.

**Schedule**

- The schedule data is `WeatherCycles` (parser name).
- The day's schedule is `dayList[(days since 1970) % n]`. Each schedule is an 80-B entry `{u16 n @+24, u32 type[] @+32, f32 dayFraction[] @+48}`.
- `sub_141581280` and `sub_1415812E0` turn that schedule into {prev, next, blend}.

**Weather API**

| Function | Purpose |
|---|---|
| `sub_142371E60(type, flags)` | Force the weather now. It also snaps the wind, rain and snow values through `sub_141D906E0`. |
| `sub_142370EB0(type, secs, keep)` | Fade to `type` over `secs`. |
| `sub_142371FA0(type)` | Set the override. |
| `sub_142370E70()` | Clear the override, the transition and the freeze. |
| `sub_1423721A0(b)` | Freeze the schedule. |

**Recipe**

To find a type index, scan the table for `*(u32*)(types + 56*i) == joaat(name)`. Then call ForceNow for an instant change or StartTransition for a fade. Weather type names are not recovered. Read them at runtime from the hashes, or crack them against the weather XML once it is extracted.

## Time cycle (Z-007 and Z-008)

**Variables**

- There are 1407 variables. Their table is `0x14AB7ED20` (24 B per entry, name hash at +4).
- Code refers to some variables by fixed id: 250–257 come from the weather-type floats, and 750–757 are the transition slots.

**Keyframes**

- `0x14AB46988` holds 64 slots of 73,280 B each, one per timecycle file.
- Each slot holds 2 regions × 13 samples of half-float keyframes, 2816 B each.
- The slots are loaded at CVisualEffects init (mode 8) from `<name>.xml`. The file layout is `Cycle` / `Region` / per-variable float lists / `high_level_vars`.

**Per-frame blend**

1. The keyframe pair is chosen by the **sun azimuth**: `atan2` over the vector `0x148617FD0`, mapped through the 13-bucket table at `0x1465E1E10`. The hour of day does not select it directly.
2. Prev and next keyframes are blended by the weather blend.
3. The transition target is blended on top by its progress.
4. The region is blended, either forced by `dword_14AB4BAD4` or chosen automatically.
5. The result goes to **`0x14AB48D40`** (0x1600 B).

**Mod hooks**

- To change a time-cycle value for the current frame, write `((float*)0x14AB48D40)[var]` after the time-cycle task (0xDB4ADDD8) runs. It is rewritten every frame.
- To change a weather's look persistently, edit its keyframe slot.
- The render consumers of `0x14AB48D40` are `sub_140065EC0`, `sub_140229B00`, `sub_140495DE0`, `sub_140BB6AD0`, `sub_141F87230`, `sub_1452A9590` and `sub_1452A99C0`. They have not been mapped to P- render passes.

## Confidence

| Claim | Confidence |
|---|---|
| Clock layout and API | High |
| Weather tables, state machine and API | High |
| Per-frame call chains | High |
| Time-cycle storage geometry | High |
| Field meanings for rain, snow and fog | Medium |
| Second region semantics | Medium |
| `0x148617FF0` is the moon direction | Medium |
| Schedule semantics | Medium |
| Clock subsecond units | Low |

## Open items

- The names of the weather and time-cycle hashes are not cracked: the skeleton hash 0x1EE0812B and the task-node hashes. Extracting the weather XML from the archives (allowed for plaintext records) would name the types and variables.
- Time-cycle variable names: the 1407-entry hash table needs a name list.
- `xmmword_14AB46200`, `qword_14AB46210`: wind and gust state written by `sub_141D906E0`, `sub_1406E7980` and `sub_140653900`. Only partly read.
- Regional weather beyond the two time-cycle regions; `qword_14AB46900` auto-region blend producer.
- Linking the `0x14AB48D40` readers to P- render-pass entries.
- `sub_140C57130` (CScene) time accumulators `0x14876F800/804`, possibly wind or shader time.
- Script natives for weather and clock are unidentified in `natives.tsv`. The callers `sub_143346330`, `sub_14334A6F0` and `sub_14334B5D0` of the clock API are candidates.
