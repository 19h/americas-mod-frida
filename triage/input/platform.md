# Input platform / device layer (I-001..I-014)

Binary `game_scarlett_master.exe` (IDA DB `db5572009a4f`, base `0x140000000`). Each section cites the ledger entries in `mod/findings.md` that support it. Types and addresses are in `types/input_platform.h`. Siblings own the control/action layer (I-1xx, `g_Control` `0x14AB778D0`) and the consumers (I-2xx).

## 1. Platform APIs (I-001, I-002, I-003)

- The only input import is **GameInput.dll ordinal 1 (`GameInputCreate`)**, IAT `0x146793F10`. There is no XInput, raw input, `GetKeyState` or `GetCursorPos`.
- The window class "sgaWindowClass" uses `DefWindowProcA` as its WndProc. The pump `sub_1424846D0` ignores messages, so there is no `WM_INPUT`, `WM_MOUSEMOVE` or `WM_KEYDOWN` handling.
- `GameInput_GetInstance_maybe` `0x1459258A0` creates the instance and caches it in `g_IGameInput` `0x149AB15E8`.
- Kinds used: **Gamepad 0x40000** and **Keyboard 0x10**. Mouse 0x20 is never requested.

| Call site | IGameInput / reading / device method | Purpose |
|---|---|---|
| `0x1459257E0` | `RegisterDeviceCallback`(+0x48) Gamepad, Connected, Blocking; also `XUserRegisterForChangeEvent` | pad hot-plug (I-011) |
| `0x142211010` | `UnregisterCallback`(+0x68) | shutdown |
| `0x142211B40` / `0x142211BE0` | `GetCurrentReading`(+0x20) / `GetPreviousReading`(+0x30), Gamepad | pad read, "press a button" detection |
| `0x142212780` | `FindDeviceFromId`(+0x80) | re-resolve a device |
| `0x1407A4150` | reading `GetGamepadState`(+0xB0); device `SetRumbleState`(+0x50) | pad update (I-007) |
| `0x1443A0F00` | `RegisterDeviceCallback` Keyboard | keyboard hot-plug (I-004) |
| `0x1443A1C30` | `GetCurrentReading`/`GetNextReading` Keyboard, `GetKeyCount`(+0x70), `GetKeyState`(+0x78) | keyboard poll |
| `0x1443A1B50` | `UnregisterCallback` | keyboard shutdown |
| `0x140298EE0` | device `GetDeviceInfo`(+0x18) → family | controller type 3/4/5 |

## 2. Device objects (I-006)

- Devices are polymorphic objects. Vtable slot `+0x10` is Update, `+0x48` is GetSourceValue(sourceId), and `+0x40` enumerates the active sources. The listener list is at `+8`.
- `InputDeviceRegistry_Add_maybe` `0x145C18620` stores each device in one of 32 slots in `g_InputDeviceSlots` `0x149AB14C8`.
- Source id = `type<<12 | index`:
  - `0x00nn` keyboard VK
  - `0x10nn` mouse button
  - `0x200n` mouse axis
  - `0x30nn` pad
- Each event is `{slot | src<<8, 7 = pressed / 11 = released, 0, value}`.

| Object | Address | Vtable | Notes |
|---|---|---|---|
| KBM device | `g_KbmDevice` `0x149AB1BC0` | `0x1465F2100` | keyboard live, mouse stubbed |
| GameInput pads ×4 | `g_PadGI` `0x149AB1CE0` + k·0x4B0 | `0x1465F1CC0` (base `0x1465F1C40`) | GameInput-backed |
| Default pad objects | `0x14A943E18` + k·0x498 | — | placeholders before assignment |
| Player pad slots | `g_PadSlots` `0x14A943DF8[4]` | — | assigned by `0x1458B8BB0` / `0x141BCF190` |

## 3. Per-frame update (I-008)

1. Task-graph node hash `0x49C8CF56` (created in `sub_1421C7200`, closure `0x1421D0C40`) calls `0x140A1C210`.
2. That takes the lock `qword_147451410`, sets frame-timing stage 0, and calls `Input_UpdateDevices_maybe` `0x140A1C260`.
3. `Input_UpdateDevices_maybe` runs, in order:
   1. `KbdGI_Poll_maybe` `0x1443A1C30`: fills `g_KeyBuffers[g_KeyBufIndex]`.
   2. `g_KbmDevice->Update` (`0x145457890`): key change events. The mouse axis events always carry 0.
   3. `PadGI_UpdateAll_maybe` `0x1407A40F0`: `PadGI_Update_maybe` on each of the 4 pads.
   4. `PadSlots_EmitSources_maybe` `0x140323890` → `PadDevice_EmitSources_maybe` `0x140323930`: pad bits become source events 0x3000–0x3013. This is the **device→control boundary**; the control layer is I-1xx.

Other facts:
- A second caller of the update is `sub_1422347D0`.
- Init chain: CControlMgr init `0x141E09DC0` (case 2) → `Input_InitDevices_maybe` `0x1443A0EC0`.
- Which thread runs the node is **open**.

## 4. Pad struct (I-007, I-009, I-010): `PadGI`, 0x4B0 bytes

| Off | Type | Meaning |
|---|---|---|
| +44 | i32 | player slot (−1 = none) |
| +48 / +52 | u32 | buttons this frame / last frame (bit order below) |
| +56,+60 | f32 | left stick, processed (deadzoned) |
| +64,+68 | f32 | right stick, processed |
| +72+4i | f32 | per-button value; [0] L2, [1] R2 analog |
| +1084..+1107 | f32 | axis values emitted as sources (medium) |
| +1116 / +1117 / +1118 | u8 | connected / was connected / connect edge |
| +1119 / +1120 / +1132 | u8 | rumble active / dirty / enabled |
| +1136 | f32[8] | tuning {0.25, 0.25, 0, 0, 0.039, 0.039, 0, 0} (deadzones; medium) |
| +1168 / +1172 | f32 | rumble high / low frequency |
| +1176 | f32[4] | **raw** {LX, −LY, RX, −RY} from GameInput |
| +1192 | u32 | **raw** button bits from GameInput |

Bit order (GameInput mask in parentheses):

| Bit | Button | Bit | Button |
|---|---|---|---|
| 0 | L2 | 8 | View (2) |
| 1 | R2 | 9 | L3 (0x1000) |
| 2 | L1 (0x400) | 10 | R3 (0x2000) |
| 3 | R1 (0x800) | 11 | Menu (1) |
| 4 | Y (0x20) | 12 | DUp (0x40) |
| 5 | B (8) | 13 | DRight (0x200) |
| 6 | A (4) | 14 | DDown (0x80) |
| 7 | X (0x10) | 15 | DLeft (0x100) |

`PadGI_Update_maybe` works as follows:
1. It reads every GameInput device of the user record (`InputUserMgr_GetUserRecord_maybe(mgr, pad+44)`).
2. It ORs their buttons, takes the max of the triggers and the largest stick, and writes the raw fields.
3. Then `+48 ← +1192`, and sticks are processed into +56..+68 by `sub_1401FEC90` / `sub_1420CD2B0`.
4. Last, it applies rumble.

## 5. Keyboard (I-004): live

- `KbdGI_Init_maybe` registers the Keyboard callback. `KbdGI_OnDevice_maybe` keeps 40-byte `{dev*, id[32]}` records in `g_KbdGI_Devices` `0x149AB1B88`.
- Each frame, `KbdGI_Poll_maybe`:
  1. Reads the readings since the last poll.
  2. For each `GameInputKeyState`, maps it to a VK index with `KbdGI_MapKey_maybe` `0x1443A1F60`. Non-extended navigation keys become numpad VKs; the extended test is `(scan & 0xE000) == 0xE000`.
  3. Builds `g_KeyBuffers[idx][256]` (0x80 = down; `0x149AB17E8`, index `g_KeyBufIndex` `0x149AB1AE8`).
- `KbdDevice_GetSourceValue_maybe` serves source ids 0x0000–0x00FF.
- `sub_14085EA30` (I-012) reads the table for "last input device" tracking.

## 6. Mouse (I-005): compiled out

- `KbmDevice_MouseSourceValue_maybe` `0x145239A60` returns constants for buttons 0x1000–0x100B. For axes 0x2000/0x2001 it returns `0.0 × (1/width | 1/height)`; the scale is written by `sub_141F77F70`.
- No code requests GameInput Mouse readings. The action table (sibling I-201) still contains `INPUT_CURSOR_X/Y`, `CURSOR_ACCEPT/CANCEL` and `*_MOUSE_CONTROL_OVERRIDE`.

## 7. User / pairing / hot-plug (I-011)

- `g_InputUserMgr_maybe` `0x149AB3020` holds 72-byte `PadDevRec {id[32], dev*, lock}` records.
- User record u is at `mgr + 680 + 160·u` (u ≤ 3): `+36` device count, `+40` records.
- Connect and disconnect come through `PadGI_OnDevice_maybe` `0x142211CC0` under the lock `mgr+1488`.
- Pairing:
  - There is no `XUserFindForDevice`.
  - Controllers are assigned by "first device with a new press" (`0x1406AECE0` → `0x1422115F0`).
  - `XUserRegisterForChangeEvent` handles sign-in changes.
- Rumble: pad `+1168` / `+1172` → `SetRumbleState`. `PadGI_StopRumble_maybe` `0x1405398D0` zeroes it.

## 8. Wine `dlls/gameinput` (I-013), read-only, HEAD `0924e3b1790`

| Title use | Wine behaviour |
|---|---|
| Gamepad callback / reading | Pads 0–3 come from evdev/XInput. **Device 4, "Keyboard Stand-in Gamepad", is active when no physical pad is present.** Its mapping: WASD → LS, IJKL → RS, Enter/Space → A, Esc → B, X/E → X, Y/F → Y, Q/R → LB/RB, Z/C → LT/RT, arrows → D-pad, Tab → View, M/P → Menu, LShift/LCtrl → L3/R3. |
| Keyboard callback / GetKeyState | Device 5 (I8042). Keys come from `GetAsyncKeyState` VK 8..254 with scanCode `MapVirtualKeyW(VK_TO_VSC_EX)` and virtualKey = VK, max 16 keys. The title's keyboard table therefore fills on Wine. |
| Mouse | Device 6 produces readings, but the title never asks for them. |
| SetRumbleState | Forwarded for pads 0–3 only. |
| RegisterReadingCallback | E_NOTIMPL. The title does not use it. |

## 9. Injection points (I-014)

**(a) Pad state.** Wrap `PadGI_Update_maybe` `0x1407A4150` (pad vtable `0x1465F1CC0`+0x10). Overwrite `rawButtons` +1192, the analog values +72/+76, `rawSticks` +1176 ({LX, −LY, RX, −RY}) and `connected` +1116 before step 3 of the update, so the game applies its own deadzones. Alternatively, write `+48` and `+56..+68` after the update. A narrower hook is the `GetGamepadState` vtable call (+0xB0) inside that function. The first consumer of the result is `PadDevice_EmitSources_maybe` `0x140323930`.

**(b) Keyboard.** It already works through GameInput. Read `g_KeyBuffers + 256·g_KeyBufIndex`, or write it after `KbdGI_Poll_maybe` in the same frame. Whether the action mapping binds keyboard sources belongs to I-1xx.

**(c) Mouse.** Choose one:
1. Patch `KbmDevice_MouseSourceValue_maybe` axis cases to return accumulated deltas. This only helps if I-1xx bindings use 0x2000/0x2001.
2. Fold mouse deltas into the right stick in (a).
3. Do it Wine-side: drive the stand-in gamepad's right stick from mouse deltas in `gameinput.c` `sample_keyboard`/poll. No title change is needed, but it only applies while no physical pad is connected.

## 10. Confidence and open items

- **High:** imports, kinds, call sites, keyboard path, mouse stub, pad raw fields, the update chain, and the Wine behaviour as read.
- **Medium:** user-manager record roles, the +1084 source axes, the tuning semantics.
- **Open:**
  - which thread runs node `0x49C8CF56`
  - the writer of pad +1084..+1107
  - the 148-byte filter objects at +152..+932
  - the user-manager `+40..+520` record block
  - the last-input event hashes `0x4E2C7FEC` / `0xCEBD2C68` and the writer of `dword_14AB7B114`
  - which actions bind keyboard sources (I-1xx)
