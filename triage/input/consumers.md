# Input consumers: modder checklist (I-200..I-209)

This covers the `game_scarlett_master.exe` IDB `db5572009a4f`, with image base 0x140000000. It is static analysis only and has not been verified at runtime.
The ledger entries in `mod/findings.md` hold the evidence. Types are in `types/input_consumers.h`. Action names come from the provisional joaat crack in `scratch/actions.tsv`. The sibling I-1xx mapping supersedes it where the two differ.

## 0. How every consumer reads input (I-200, I-201, I-202)

- Every consumer goes through the same chain: control object → u32 handle `{u16 id, u8 type}` → 352-byte action record → value object (`rec+208`) → accessor.
- The control object is `g_Control` 0x14AB778D0. When control is withheld (cutscene, menu, disabled), consumers read the inert twin 0x14AB7B190 instead, or get null.
- Handle slot for action index `i` is `g_Control + 0x2A50 + 4*i`. The 858 action hashes are at 0x146191240.
- Accessors and their shapes:

  | Accessor | Shape |
  |---|---|
  | `0x14501BC80` | axis, f32 in [-1, 1] |
  | `0x140133970` | trigger, f32 in [0, 1] |
  | `0x144DB8640` | raw value |
  | `0x1452D2970` | down |
  | `0x1452D2920` | just pressed |
  | `0x140763780` | just released |
  | `0x140BE9B10` / `0x1404B7D40` | history, with a millisecond window |

- The last argument of every accessor is a read-flags mask, normally `dword_14A9B3F50`. Bit `0x8` ignores the action's disable flag. I-202 corrects I-200, which called this argument a time.
- Consumers never see devices. **Recommended seam:** make the action value objects return keyboard/mouse-derived values (sibling I-1xx), and patch individual consumers only where the value shape is wrong for a mouse (camera and aim, below).

## 1. On-foot movement

| Consumer | Reads | Shape | Mouse/keyboard treatment |
|---|---|---|---|
| `0x140DA7B70` move direction (I-203) | MOVE_LR (65), MOVE_UD (66) | axes in [-1, 1]. The game does `atan2(-LR, -UD) + camHeading` (`dword_14A951450`) | Feed WASD as a vector in [-1, 1] and normalise diagonals. **Do not rotate by the camera**; the game already does. |
| `0x1404D8000` press timestamps (I-203) | SPRINT, JUMP, DIVE just-pressed; SPRINT history (`dword_14A02E1C4`); MOVE stick angle | edges and an angle | Normal key edges are enough. |
| `0x140BC3880` / `0x140BC3BA0` sprint gate (I-204) | SPRINT down, or pressed within 1000 ms | bool | Hold Shift. Tap emulation is not needed for this gate. |
| Sprint meter `CPlayerInfo::sSprintControlData` (I-204) | TapAdd/HoldSub/... | float tunables | **Open:** consumer not located. Check whether holding decays speed. |
| Walk / jog | stick magnitude (`sub_141698080` deadzone `dword_14A9AE05C`; `sub_1452D2B30` magnitude) | magnitude in [0, 1] | No walk action was found among these consumers. A walk-modifier key should scale the MOVE vector, e.g. to 0.5. |
| JUMP (37 sites), DUCK (71), COVER (86, 7 functions), DIVE (105) | down / just pressed | bool | Plain keys. |

## 2. Interaction

| Consumer | Reads | Treatment |
|---|---|---|
| ENTER (50): `0x140BC27C0`, `0x140BC2C10`, `0x140DA6960`, and others (10 functions) | edges and hold | Plain key (F/E). |
| PICKUP (77) `0x14050A9D0`, CONTEXT (101) | edges | Plain key. |
| MELEE_ATTACK (309): 14 functions (`0x140BC1150`, `0x1447560B0`, ...) | edges and history | Plain key or mouse button. |
| Two-stick / radial consumer `0x1436F1E10` (I-207) | 4 actions by hash, table indices 351-354 (uncracked) | Stores the vector, magnitude and atan2 angle of each stick. To select a wedge with the mouse, convert the cursor offset from the wheel centre into a stick vector. |
| Weapon wheel / HUD quick select (775-848 `INPUT_HUD_QUICK_SELECT_*`), PHONE (56) | **Open:** wheel angle consumer not traced. Direct select actions exist: `INPUT_SELECT_WEAPON_*` 364-372. | Bind the number keys to `SELECT_WEAPON_*`. |

## 3. Camera and aim

| Consumer | Reads | Shape | Treatment |
|---|---|---|---|
| Soft-lock fine aim `0x143529AD0` (I-205) | LOOK_LR/UD raw | **Rate model.** Speed = lerp(FineAimHorSpeedMin, Max), pow ramp, × dt | Mouse deltas fed here feel wrong. Disable soft-lock fine aim for mouse users: `CTargettingDifficultyInfo.AllowSoftLockFineAim` (+8) or `LockType` (+0) in all six blocks at 0x149E33DA8 + {2520, 3584, 4648, 5712, 6776, 7840}. Otherwise bypass this function. |
| Look helpers (I-206): `0x1407C8450` raw, `0x140954F70` clamped (x, -y), `0x1452D2B30` cached (flags 8) | LOOK_LR/UD | axes in [-1, 1] | For ped head-look and aim helpers, feeding a scaled mouse delta clamped to [-1, 1] is acceptable. |
| Gameplay follow/aim camera | **Open.** No `cam*` function reads the LOOK slots directly (I-206). It probably uses the indexed path or a control-helper index. | presumably a stick rate (GTA-V lineage: `InputMagPowerFactor`, Acceleration, MaxSpeed in `cam*Metadata*InputResponse`) | Recommended: patch the camera orientation update to add mouse delta × sensitivity directly to heading and pitch, after the stick rate. Writing the published frame (`camSetRenderedFrame` 0x145DB2BD0, heading `dword_14A951450`, pitch `dword_14A02CFF8`) does not change the director's state. |
| Pitch limits | `camAimCameraMetadata` MinPitch +100 / MaxPitch +104; `camFreeCameraMetadata` MaxPitch +104 | degrees | Clamp the mouse-driven pitch to these limits. |
| Sensitivity / invert | `rage::fwControlsSettings` (360 B), `fwCameraSettings` (224 B), `InvertSense` member (stub `0x146BC4D58`) | options | Read the invert option and apply it to mouse Y. |
| Aim assist / lock-on: `CPlayerPedTargeting::Tunables` (8904 B), INTERACT_LOCKON (528) `0x144AC4C10` | | | Prefer the free-aim settings for mouse users. |

## 4. Vehicle

| Consumer | Reads | Shape | Treatment |
|---|---|---|---|
| Steering: VEH_MOVE_LR (154), 6 functions; VEH_MOVE_UD (155), 19 functions | axes | [-1, 1] | A/D give ±1. Ramp it if smooth steering is wanted. |
| Throttle / brake: VEH_ACCELERATE (165) / VEH_BRAKE (166) | triggers | [0, 1] | W/S give 0..1. **Open:** the main drive consumer was not found. The only direct reader `0x1436F5410` is a throttle-window sequence check. |
| Handbrake `0x142233E40` (I-207) | VEH_HANDBRAKE (170), or index 171 when `sub_142233E30()` is true | down | Space. |
| Fly: VEH_FLY_* (178-226), MOUSE_CONTROL_OVERRIDE (199/239) | axes and triggers | | The `*_MOUSE_CONTROL_OVERRIDE` actions have **no direct reader** (I-208), so the PC mouse-steer path looks absent. |

## 5. UI

| Consumer | Reads | Treatment |
|---|---|---|
| Frontend accept/cancel `0x141BAE8B0` | FRONTEND_ACCEPT (396) / CANCEL (397) | Enter/Esc, or mouse buttons. |
| Pause `0x142356570` | FRONTEND_PAUSE (394) | Esc. |
| Map open `0x142356DA0` | INPUT_MAP (362) | M. |
| Map cursor / waypoint `0x142325620` (M-006) | a position from the map context; source not traced | UI data (`data_01c29c000.RBF0`) names `INPUT_FRONTEND_AXIS_X/Y`. Translate the mouse into a FRONTEND_AXIS deflection, or write the cursor state directly once it is located. |
| `INPUT_CURSOR_*` (565-572) | **no consumer** (I-208) | Feeding them does nothing; the cursor UI must be built or redirected. |
| Text entry (XGameUi) | not traced here | Open. |

## 6. Script (I-209)

| Item | Detail |
|---|---|
| Natives | `GetValue` `0x14223E140`, `HistoryPressed` `0x14223EFB0` (plausible names), plus `0x144BCA980` / `0x144BCF600` (kind, hash) → `0x140A33560` / `0x140B1AFB0`. Scripts read the same action layer, so injecting at that layer also reaches scripted minigames. |
| Disable-control | `DisableInput` `0x1432194E0` is a counter at `qword_1498C14C8+1072`. Before an injector drives the player, it should honour this counter and the inert-twin path. |

## Open items

1. The gameplay follow-camera look read: trace the indexed-form sites (`[reg+reg*4+2A50h]`) and the `camControlHelper` objects.
2. The main vehicle drive consumer for throttle, brake and steer.
3. The consumer of `sSprintControlData`.
4. The weapon wheel angle consumer, and the names for indices 351-354.
5. The map cursor state and its writer. XGameUi text entry. Scaleform routing.
