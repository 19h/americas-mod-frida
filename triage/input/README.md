# Input surface: adding mouse and keyboard

This page pulls together the three input layers. The detail is in:
- [platform.md](platform.md): devices, ledger I-001..I-014
- [control_mapping.md](control_mapping.md): actions, I-100..I-108
- [consumers.md](consumers.md): gameplay, camera, UI and scripts, I-202..I-209

Coordinator checks are F-045 (GameInput kinds, mouse stub) and F-048 (action names). The C layouts are in `types/input_{platform,control,consumers}.h`.

All of this comes from static analysis. Nothing has been run in the title yet.

## 1. Data flow, one frame

```
GameInput (only import; kinds Gamepad 0x40000 + Keyboard 0x10; Mouse 0x20 never requested)
  └─ Input_UpdateDevices_maybe 0x140A1C260   (world task node 0x49C8CF56)
       ├─ KbdGI_Poll_maybe 0x1443A1C30   → g_KeyBuffers 0x149AB17E8 (256 B, 0x80 = down)   WORKS
       ├─ g_KbmDevice 0x149AB1BC0        → mouse sources 0x1000..0x100B: value fn 0x145239A60 returns constants  DEAD
       ├─ PadGI_Update_maybe 0x1407A4150 ×4 (g_PadGI 0x149AB1CE0, stride 0x4B0; raw +1176/+1192, processed +48/+56..+76)
       └─ PadDevice_EmitSources_maybe 0x140323930 → source events 0x3000..0x3013
  └─ CControlMgr_Update_maybe 0x142232FF0 → Mapper_UpdateFrame 0x1441CB8E0
       events → source records → bindings (streamed data) → max-|v| merge → ActionValue_Set 0x1443A25F0
  └─ consumers read g_Control_maybe 0x14AB778D0 +0x2A50 + 4·action → 352-B record → value set (+0xD0)
       (inert twin 0x14AB7B190 when player control is withheld)
```

## 2. Actions a mouse and keyboard mod needs to drive

| Need | Action (index) | Shape | Notes |
|---|---|---|---|
| Walk/run | `INPUT_MOVE_LR` (65), `INPUT_MOVE_UD` (66) | −1..1 | Feed WASD as a normalised vector; the game applies camera heading itself. No walk action exists, so scale the vector for walking. |
| Sprint | `INPUT_SPRINT` | held / within 1000 ms | Holding the key is enough to pass the gate. |
| Look | `INPUT_LOOK_LR` (6), `INPUT_LOOK_UD` (7) | −1..1 **rate** | A mouse gives an angle, not a rate. See §3. |
| Throttle / brake | vehicle accelerate / brake actions | 0..1 | Map keys to 0 or 1; a ramp is optional. |
| Steer | vehicle LR action | −1..1 | |
| Handbrake | `INPUT_VEH_HANDBRAKE_ALT` (171) and primary | bool | |
| Menus | `INPUT_FRONTEND_AXIS_X/Y` and accept/cancel | axis / bool | `INPUT_CURSOR_*` (564–581) exist in the enum, but nothing reads them. |
| Other buttons | the 546 named actions | bool / hold | See the table in control_mapping.md. |

## 3. Recommended routes, cheapest first

1. **Wine only, no title change.** The workspace's Wine GameInput already supplies a real keyboard device. When no physical pad is connected it also supplies a "Keyboard Stand-in Gamepad" (WASD → left stick, IJKL → right stick). Add mouse deltas to that stand-in's right stick in Wine. Every action then works, and so does aim assist, as it would on a pad. The drawback is that mouse-look becomes a rate, so it feels like a stick with no 1:1 aiming. That is acceptable for a first step. (I-013)
2. **Action injection inside the title.** Hook just after `Mapper_UpdateFrame` returns and write action values (I-106 recipe):
   - resolve the action's handle and check its generation;
   - require the action to be active;
   - roll its value if stale;
   - write it with `ActionValue_Set` if |v| is larger;
   - mark it touched.

   This reaches every polled consumer and script native. Consumers that only use listener callbacks are not enumerated yet.
3. **True mouse-look (1:1).** Add mouse delta × sensitivity to the gameplay and aim camera's heading and pitch, clamped by `camAimCameraMetadata` +100/+104.
   - **Open:** the camera's look-input read site has not been found (I-20x). None of the 56 direct look-stick readers is in the camera system.
   - Writing only the published render frame `0x14A02CF40` does not move the camera's internal state.
4. **Aim assist.** Soft-lock fine aim `0x143529AD0` turns stick input into a turn rate. For a mouse, clear `AllowSoftLockFineAim` (+8) or `LockType` (+0) in all six targeting blocks at 0x149E33DA8 + {2520, 3584, 4648, 5712, 6776, 7840}.
5. **Native binding (longer term).** The source catalogue at `0x1465EFE60` still contains `KEY_*` and `MOUSE_*` sources, and the settings layer still has `CustomMappingKey` remaps. Two things would make native bindings work:
   - binding data that names those sources;
   - a working mouse value function to replace the stub at `0x145239A60`.

## 4. Open items

- Where the camera reads look input. This blocks route 3.
- The main vehicle drive consumer.
- The listener-only action consumers.
- The writer of the one-frame disable request at value set `+0x46`.
- Whether any shipped binding data names `KEY_*` or `MOUSE_*` sources.
- The consumer of the inversion and sensitivity settings.
- 312 unnamed actions.
- The map cursor state, XGameUi text entry, and Scaleform input routing.
