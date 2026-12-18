# Camera look input: where it enters and how to add 1:1 mouse look

All of this was derived statically from `game_scarlett_master.exe` (base 0x140000000) using the IDB and `ext/early_xmas/game_scarlett_master.exe.c`. The ledger entries are I-210 to I-216 in `mod/findings.md`, and the layouts are in `types/input_camera.h`. The interpretations are labelled with a confidence level. None of this has been checked at runtime.

## Summary

The gameplay camera does not read the LOOK_LR/LOOK_UD slots directly (this explains I-206). It belongs to a component-graph camera class, `1f13c983` (vtable 0x1465B60B0), whose nodes exchange values through numbered channels.

1. **Read** (`sub_144232F00`): action indices are taken from metadata at +48/+52/+56 (presumably 6/7), on the camera control returned by `sub_140512AE0()`. The stick values are negated.
2. **Shape and smooth** (`sub_144232CA0`): optional direction shaping. A critically damped smoother uses rise and fall constants (meta+76/+80) and dt from `qword_14A958364`. The node also computes |v|^meta+72. Results go out on channels 55 (x), 56 (y), 54 (zoom/alternate) and 60.
3. **Input block** (orientation component at cam+4688, block at comp+2672, `sub_140E4E3D0`): the block takes channels 55/56, multiplies by the channel-59 scale (block+32) and by a multiplier-node product (block+48), and sets a look-active byte at block+148.
4. **Integrate** (`sub_1408F36C0` → `sub_1408F3960`): the base orientation is frame-converted. The block (x = heading, y = pitch) is added at **0x1408F39E5** (`vaddps`). Heading wraps to ±π (`sub_1408F3A90`, with an optional relative-heading limit at comp+7184). Pitch is clamped to [comp+7200, comp+7204] (`sub_1408F3A30`), and that pair is itself clamped to ±1.5620697 rad (89.5°) by `sub_140F14BF0`. The result goes to comp+16 (heading, pitch, radians) and to comp+7216/+7232. A second orientation at comp+7280 is integrated the same way (`sub_14037FBF0`).
5. **Frame** (`sub_140FBCC20`, slot 32): the camera frame is built from forward cam+22912, up cam+17168 and position cam+15488. FOV is clamped to [1, 130].

## Recommended hook (confidence: medium)

Hook at the return of `sub_140E4E3D0` inside `sub_14420A0E0`: the call is at 0x14420A142 and execution resumes at **0x14420A147**. At that point `rsi` holds `comp = cam + 4688`. The next instruction is `mov rax, [rsi+1C88h]`, which reads comp+7304. Do this:

```
float *d = (float *)(comp + 2672);
d[0] += mouse_dx * sens;  /* heading, rad */
d[1] += mouse_dy * sens;  /* pitch, rad; sign is unverified */
*(uint8_t *)(comp + 2672 + 148) = 1;  /* look-active, suppresses auto-follow */
```

This is after every game-side sensitivity multiply and before the add, the ±π wrap and the pitch clamp, so the existing limits still apply. It also feeds both orientations (comp+16 and comp+7280). Zero the stick contribution (or leave the stick live) as you prefer.

The alternative is a hook at 0x1408F39E5 that adds the delta to `xmm0`. That hook is narrower, but it is also reached from `sub_14037FBF0` (flag 1), so the delta would be applied twice per frame unless you filter by the flag.

## Override and reset sources (confidence: low-medium)

- `sub_140677760` re-seeds heading and pitch from the attach matrix (`comp+7168`) under some flags, and copies comp+7232 → comp+16. This is a hard reset on mount or attach changes.
- Auto-follow and recentre gates: `sub_144262480` (via `sub_144263870`, look active) computes a recentre weight that decays over metadata times after look input stops. Other gates are `sub_14586E820`/`sub_14586E9E0` (move-stick idle) and `sub_1442135C0` → `sub_144213800` (move activity).
- Slot 33 (`sub_140E86880`) adds the extra relative heading and pitch from channels 137/138 after the integration. Script or animation offsets land here.

## Other cameras

| Camera | Input entry | Status |
| --- | --- | --- |
| On-foot follow (1f13c983) | `sub_144232F00` → channels 55/56 → 0x1408F39E5 | medium |
| Aim / third-person aim | Probably the same framework with different metadata. Class 12fb39d9 shares slot 33 with 1f13c983. `camAimCameraMetadata` has MinPitch +100, MaxPitch +104 and relative heading +108/+112. | not traced |
| First person | Not identified among the uncracked class hashes | open |
| Vehicle | VEH_DRIVE_LOOK 512/513 readers are in I-207. No vehicle camera class has been tied to them. | open |
| Scripted fly | `sub_14322CB40`, actions 716–719 | high |
| Cinematic | `sub_14417C860`, actions 145/142 | medium |
| Data-bound free cam (a1790424) | `sub_1441A27F0`/`A2A30`/`A2C20`; the binding has a per-axis invert byte | medium |

## Open items

- The default metadata action indices (+48/+52) need a look at the metadata instances.
- What fills block+0 from block+16: probably the node at block+832 (vtable 0x1465B6550, ctor `sub_14585CB70`). The fill could be a response curve. Disassemble `sub_140E4E3D0` and that node's vfns.
- Whether a dt factor sits in the block+48 multiplier chain (`sub_1442092F0`). This does not matter for the recommended hook.
- Invert: no reader of the `rage__fwControllerSettings` invert fields was found on this path.
- Look-behind, first-person, aim and vehicle cameras remain open.
