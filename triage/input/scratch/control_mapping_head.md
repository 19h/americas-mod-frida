# Control and action mapping layer (I-mapping, I-100..I-107)

Target: `game_scarlett_master.exe`, image base 0x140000000, IDB `db5572009a4f`. Static analysis only.
The ledger entries in `mod/findings.md` hold the evidence and how to falsify each claim. The C layouts are in
`triage/input/types/input_control.h`, which passes `gcc -fsyntax-only -std=c11 -Wall -Wextra`.
Sibling work: devices are I-001..I-014, consumers are I-200..I-209.

## 1. Data flow, one frame

```
GameInput / pad objects (I-007, I-004)
   │  device listener → {slot | srcId<<8, kind, 0, value}
   ▼
g_Control+0x2970  raw event queue (16 B)                         [I-103]
   │  Mapper_ApplyRawEvents 0x1441CB9E0
   ▼
source records (120 B, Swiss table g_Control+0x5B0)              [I-103]
   │  marks bindings active (g_Control+0x5E0, double-buffered)
   ▼
Mapper_EvaluateActiveBindings 0x1454CF590 → binding state machine
   │  Mapper_OnBindingFired 0x1441CBF80
   ▼
ActionValues_MergeBinding 0x1441C5E80   max |value| per component  [I-104]
   │  ActionValue_Set 0x1443A25F0 → record +0 source, +4 value, history
   ▼
action record (352 B) → value set rec+0xD0                         [I-105]
   │  Mapper_RollTouchedActions 0x14544AC20 (prev = cur, cur = 0 next frame)
   ▼
consumers: InputAction_GetValueObj 0x14501BC50 → accessors (I-200, I-202)
```

All of this runs in `Mapper_UpdateFrame` 0x1441CB8E0, called from `CControlMgr_Update_maybe` 0x142232FF0, once
per frame under lock 0x14AB77B98 (I-100). The inert twin `0x14AB7B190` is a second instance. Consumers read it
whenever control is withheld (I-200).

## 2. Key structures (offsets verified by decompile)

| Object | Where | Size | Key fields |
|---|---|---|---|
| `g_Control_maybe` | 0x14AB778D0 | ≥ 0x3298 | `+0x2C0` map / touched-set owner, `+0x308` records, `+0x2970` event queue, `+0x2A44` frame byte, `+0x2A45` generation, `+0x2A50` handles `[857]` |
| Action handle | `g_Control+0x2A50+4*i` | 4 | `u16 id; u8 gen; u8 0`. Valid when `id != 0 && gen == g_Control[+0x2A45]` |
| Action record | `records + 352*id` | 352 | `+0x34/+0x38` listeners, `+0xD0` value set, `+0x128` name hash (lower-case joaat), `+0x12C` index, `+0x158` flags (bit1 = active in context) |
| Value set | record+0xD0 | 0x54 | `+0x4` count, `+0x8` records, `+0x40` scale, `+0x44` frame stamp, `+0x45` enabled, `+0x46` disable request, `+0x48` mask |
| Value record | set.recs + 48*i | 48 | `+0x0` source, `+0x4` value, `+0x8`/`+0xC` previous, `+0x10`/`+0x14` pending (next frame), `+0x1C`/`+0x20`/`+0x28` 64-entry history ring |
| Raw event | queue | 16 | `{u32 slot|src<<8; u32 flags; f32 x; f32 y}` |
| Source catalogue | 0x1465EFE60 | 204 × 12 | `{hash; sourceId; 0}`, parser enum 0x5705A365 (I-102) |

## 3. Sources (what the mapper can bind), I-102

| Ids | Meaning |
|---|---|
| 0x08–0xFE | `KEY_*`, value = Win32 VK (`KEY_A` 0x41, `KEY_LSHIFT` 0xA0, `KEY_SPACE` 0x20) |
| 0x1000–0x1007 | `MOUSE_LEFT`, `RIGHT`, `MIDDLE`, `EXTRABTN1..5` |
| 0x1008/0x1009 | `MOUSE_WHEEL_UP/DOWN` |
| 0x100A/0x100B | `MOUSE_X/Y` |
| 0x2000–0x2003 | mouse axes (I-006; names not cracked) |
| 0x3000–0x300F | `PAD_LUP, LRIGHT, LDOWN, LLEFT, RUP, RRIGHT, RDOWN, RLEFT, L1, L2, L3, R1, R2, R3, SELECT, START` |
| 0x3010–0x3013 | `PAD_LX, PAD_LY, PAD_RX, PAD_RY` |
| 0x4000–0x4009, 0x6000–0x6013, 0xE000/1 | unknown classes (0x60xx has the same count as the pad block) |
| 0xF000 | "no source" |

The GTA V `ioMapperParameter` enum (0xACC0E29B: `IOM_AXIS_*`, `IOM_JOYSTICK_*`, `*_INDEX`) survives only as the
type of `rage::InputCalibration::Data::Parameter` (I-107).

## 4. Mapping, tuning, contexts

- **Bindings** come from streamed definition assets. The list `qword_147451738` holds asset handles, and
  `Mapper_BuildActionsFromDefs` 0x14553C1D0 turns 176-byte definitions into records. There is no binding table
  in the binary, so the "default source" column in §7 cannot be filled statically.
- **Remaps** persist as profile settings `CustomMappingPad`, `CustomMappingPadAS`, `CustomMappingKey` and
  `CustomMappingKeyAS` (`CustomMappingSettingName` 0x142233820). A keyboard remap channel still exists.
- **Dead zone**: device layer (I-010). **Scale**: value-set `+0x40`, applied at read time. **Curves, aim
  assist, fine aim**: consumers (I-205). **Inversion**: `rage::fwControllerSettings` has three fields of enum
  `{Default, Vertical, Horizontal, Both}` (I-107). The mapper itself never inverts, curves or dead-zones a
  value (I-104).
- **Contexts**: 152-byte layers at `g_Control+0x27D8`, count `+0x274C`, applied by `sub_1401D63C0` →
  `sub_1401D6660` (`rec+0x158 |= 8`). An action outside the active context has `+0x158` bit 1 clear, and
  `InputAction_GetValueObj` then returns the null value set `0x1499FF490`.
- **Disable**: value set `+0x46` is a one-frame request. At the next roll, reads without flag 8 get 0 and
  writes are blocked (I-105, medium). The script "DisableInput" is a separate counter (I-209).

## 5. Does a write into an action reach every consumer?

Yes for every **polled** consumer. All 1,088 `InputAction_GetValueObj` sites, the typed accessors, the history
queries and the script natives read only the value set (I-200, I-209). These do **not** see a direct action
write:

- per-action listeners (`rec+0x34/0x38`) and the global listeners `qword_14AB77CA8`, which fire only from the
  binding path;
- raw-event delegates at `g_Control+0x398`;
- anything reading the inert twin.

Listener-only consumers were not enumerated (open).

## 6. Best injection point (I-106)

Hook right after `Mapper_UpdateFrame` 0x1441CB8E0 returns. For each driven action, every frame:

```c
ControlMgr *c = (ControlMgr *)SC_G_CONTROL;
ActionHandle h = c->handles[i];
if (h.id && h.gen == c->curGen) {
    ActionRecord *r = &c->records[h.id];
    if (r->flags & 2) {                                   /* active in current context */
        ActionValueSet *s = &r->values;
        if (s->frameStamp != c->frame) Roll(s, c->frame); /* 0x140A04C00 */
        if (fabsf(v) > fabsf(s->recs[0].value)) {
            Set(s, 0, v, src);                            /* 0x1443A25F0, xmm2 = v */
            r->flags |= 1;
        }
        MarkTouched((char *)c + 0x2C0, &h);               /* 0x145091E40, auto-reset next frame */
    }
}
```

- Keys: write 1.0 or 0.0.
- Mouse look: write `clamp(delta × gain, −1, 1)` to LOOK_LR (6) and LOOK_UD (7).
- WASD: write a normalised vector to MOVE_LR (65) and MOVE_UD (66), since movement is camera-relative (I-203).
- Vehicle triggers: write 0..1 to VEH_ACCELERATE (165) and VEH_BRAKE (166).

The alternative with full listener fidelity is pushing raw events into `g_Control+0x2970` before the update.
It only works for sources that the (data) bindings name.

## 7. Action table

Column notes:
- **Names** are verified when both the lower-case joaat (table 0x146191240) and the case-sensitive joaat
  (parser enum 0xCE566A0F) match (I-101). Unverified indices stay blank.
- **Default source** is not in the binary; bindings are streamed data (I-107).
- **Slot** = byte offset of the handle in `g_Control`.
