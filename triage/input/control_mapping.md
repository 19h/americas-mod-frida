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

Coverage: 546 of 858 indices named (index 857 is the `INPUT_COUNT` sentinel).

| Index | Slot | lc-joaat | cs-joaat | Name | Confidence | Default source |
|---:|---|---|---|---|---|---|
| 0 | 0x2A50 | 2417f471 | 36b345a1 | `UNDEFINED_INPUT` | verified (2 hashes) | data (I-107) |
| 1 | 0x2A54 | 7f8d09b8 | d15de145 | `INPUT_NEXT_CAMERA` | verified (2 hashes) | data (I-107) |
| 2 | 0x2A58 | 098c0832 | 04ee4cd5 | `INPUT_PREV_CAMERA` | verified (2 hashes) | data (I-107) |
| 3 | 0x2A5C | 9efb5650 | d16498ec | `INPUT_SWITCH_CAMERA` | verified (2 hashes) | data (I-107) |
| 4 | 0x2A60 | b354ed77 | 105c9e43 | `INPUT_ENABLE_CAMERA_SWITCH` | verified (2 hashes) | data (I-107) |
| 5 | 0x2A64 | 9e9c0ee4 | 6fe282f2 | `INPUT_OPEN_PHOTO_MODE` | verified (2 hashes) | data (I-107) |
| 6 | 0x2A68 | a987235f | 84acc8c7 | `INPUT_LOOK_LR` | verified (2 hashes) | data (I-107) |
| 7 | 0x2A6C | d2047988 | b42c1d35 | `INPUT_LOOK_UD` | verified (2 hashes) | data (I-107) |
| 8 | 0x2A70 | c0651d40 | a77f9773 | `INPUT_LOOK_UP_ONLY` | verified (2 hashes) | data (I-107) |
| 9 | 0x2A74 | 8ed92e16 | a5f3a46e | `INPUT_LOOK_DOWN_ONLY` | verified (2 hashes) | data (I-107) |
| 10 | 0x2A78 | 08f8bc6d | bc0d35f8 | `INPUT_LOOK_LEFT_ONLY` | verified (2 hashes) | data (I-107) |
| 11 | 0x2A7C | a1eb1353 | 7ca1871d | `INPUT_LOOK_RIGHT_ONLY` | verified (2 hashes) | data (I-107) |
| 12 | 0x2A80 | 7a9093de | bc37bd4b | `INPUT_CINEMATIC_SLOWMO` | verified (2 hashes) | data (I-107) |
| 13 | 0x2A84 | ba60039f | cc1a0f7c |  | unnamed | data (I-107) |
| 14 | 0x2A88 | 390948dc | 1ad16aed |  | unnamed | data (I-107) |
| 15 | 0x2A8C | e71f89b8 | 47c9b54b |  | unnamed | data (I-107) |
| 16 | 0x2A90 | 93d6723f | 89d9e8c6 |  | unnamed | data (I-107) |
| 17 | 0x2A94 | 9e6a9358 | 2a48885a |  | unnamed | data (I-107) |
| 18 | 0x2A98 | d33b28be | 68463fc5 |  | unnamed | data (I-107) |
| 19 | 0x2A9C | 1508b2ac | 63feb5c8 |  | unnamed | data (I-107) |
| 20 | 0x2AA0 | 832d9210 | b11c7005 |  | unnamed | data (I-107) |
| 21 | 0x2AA4 | 4fa794df | a1162e59 |  | unnamed | data (I-107) |
| 22 | 0x2AA8 | b2869d28 | 012e18d1 |  | unnamed | data (I-107) |
| 23 | 0x2AAC | 6333af34 | 32d65ae0 | `INPUT_RADIAL_MENU_SPECIAL` | verified (2 hashes) | data (I-107) |
| 24 | 0x2AB0 | 77e56fb3 | 7948cd10 | `INPUT_SELECT_NEXT_WHEEL` | verified (2 hashes) | data (I-107) |
| 25 | 0x2AB4 | 1f6d95e5 | 7727d92a | `INPUT_SELECT_ITEM_WHEEL` | verified (2 hashes) | data (I-107) |
| 26 | 0x2AB8 | f09866f3 | 0c9f8769 | `INPUT_QUICK_SELECT_INSPECT` | verified (2 hashes) | data (I-107) |
| 27 | 0x2ABC | d45ec04f | d6e636e6 |  | unnamed | data (I-107) |
| 28 | 0x2AC0 | 9cc7a1a4 | 5283c422 |  | unnamed | data (I-107) |
| 29 | 0x2AC4 | f1421cf5 | 0251d28b |  | unnamed | data (I-107) |
| 30 | 0x2AC8 | d9f9f017 | 501ea306 |  | unnamed | data (I-107) |
| 31 | 0x2ACC | fa0b29cd | 57d6e9a4 |  | unnamed | data (I-107) |
| 32 | 0x2AD0 | 253fec09 | 131b85c6 |  | unnamed | data (I-107) |
| 33 | 0x2AD4 | a835261b | 61359023 |  | unnamed | data (I-107) |
| 34 | 0x2AD8 | 7e75f4dc | 58657502 |  | unnamed | data (I-107) |
| 35 | 0x2ADC | cbb12f87 | 99547dc8 |  | unnamed | data (I-107) |
| 36 | 0x2AE0 | d0842edf | fe73b562 | `INPUT_SELECT_NEXT_WEAPON` | verified (2 hashes) | data (I-107) |
| 37 | 0x2AE4 | f78d7337 | 5451efcd | `INPUT_SELECT_PREV_WEAPON` | verified (2 hashes) | data (I-107) |
| 38 | 0x2AE8 | 1257e930 | 4291c002 | `INPUT_SKIP_SEQUENCE` | verified (2 hashes) | data (I-107) |
| 39 | 0x2AEC | cdc4e4e9 | a7651488 | `INPUT_SKIP_CUTSCENE` | verified (2 hashes) | data (I-107) |
| 40 | 0x2AF0 | 972f8d1e | 799a5b50 | `INPUT_CHARACTER_WHEEL` | verified (2 hashes) | data (I-107) |
| 41 | 0x2AF4 | 970eed9e | a081cced | `INPUT_SWITCH_CHARACTER` | verified (2 hashes) | data (I-107) |
| 42 | 0x2AF8 | f72f6de8 | 31191c49 | `INPUT_SHOW_SWITCH_CHARACTER` | verified (2 hashes) | data (I-107) |
| 43 | 0x2AFC | 4cb3bbdf | 6a5be888 | `INPUT_SWITCH_CHARACTER_ALT` | verified (2 hashes) | data (I-107) |
| 44 | 0x2B00 | 9fb6cb2d | 68266afb |  | unnamed | data (I-107) |
| 45 | 0x2B04 | e8342ff2 | 52e9fd59 | `INPUT_MULTIPLAYER_INFO` | verified (2 hashes) | data (I-107) |
| 46 | 0x2B08 | 5e2d66cd | c4b7c5e7 |  | unnamed | data (I-107) |
| 47 | 0x2B0C | 1f65ae1c | 5cc6e615 |  | unnamed | data (I-107) |
| 48 | 0x2B10 | 8ffc75d6 | 053fd77b | `INPUT_SPRINT` | verified (2 hashes) | data (I-107) |
| 49 | 0x2B14 | d9d0e1c0 | 500ced29 | `INPUT_JUMP` | verified (2 hashes) | data (I-107) |
| 50 | 0x2B18 | cefd9220 | bb0d948d | `INPUT_ENTER` | verified (2 hashes) | data (I-107) |
| 51 | 0x2B1C | 07ce1e61 | 619a9482 | `INPUT_ATTACK` | verified (2 hashes) | data (I-107) |
| 52 | 0x2B20 | f84fa74f | 7a43fd8a | `INPUT_AIM` | verified (2 hashes) | data (I-107) |
| 53 | 0x2B24 | 9469be68 | d5f18b03 | `INPUT_DRAW_WEAPON` | verified (2 hashes) | data (I-107) |
| 54 | 0x2B28 | 36423803 | 113be3f6 |  | unnamed | data (I-107) |
| 55 | 0x2B2C | 9959a6f0 | 54095694 | `INPUT_LOOK_BEHIND` | verified (2 hashes) | data (I-107) |
| 56 | 0x2B30 | 4cf871d0 | 25418315 | `INPUT_PHONE` | verified (2 hashes) | data (I-107) |
| 57 | 0x2B34 | 59e9dc49 | b215e802 |  | unnamed | data (I-107) |
| 58 | 0x2B38 | 360f061b | f0ec37ee | `INPUT_PHONE_CAMERA_TAP` | verified (2 hashes) | data (I-107) |
| 59 | 0x2B3C | cee12b50 | 6ed1217c | `INPUT_SPECIAL_ABILITY` | verified (2 hashes) | data (I-107) |
| 60 | 0x2B40 | 1eca87d4 | 6481af93 | `INPUT_SPECIAL_ABILITY_ACTION` | verified (2 hashes) | data (I-107) |
| 61 | 0x2B44 | 465e9946 | 65de0e6a | `INPUT_AMBIENT_INSPECT` | verified (2 hashes) | data (I-107) |
| 62 | 0x2B48 | 16639d00 | 051b8844 | `INPUT_PING` | verified (2 hashes) | data (I-107) |
| 63 | 0x2B4C | 094a0d55 | de9f33a4 | `INPUT_PING_SP` | verified (2 hashes) | data (I-107) |
| 64 | 0x2B50 | 6340fada | fb046f77 |  | unnamed | data (I-107) |
| 65 | 0x2B54 | 4d8fb4c1 | bed1209c | `INPUT_MOVE_LR` | verified (2 hashes) | data (I-107) |
| 66 | 0x2B58 | fda83190 | 44bf3682 | `INPUT_MOVE_UD` | verified (2 hashes) | data (I-107) |
| 67 | 0x2B5C | 8fd015d8 | 13a178ba | `INPUT_MOVE_UP_ONLY` | verified (2 hashes) | data (I-107) |
| 68 | 0x2B60 | d27782e3 | 1dcebcc0 | `INPUT_MOVE_DOWN_ONLY` | verified (2 hashes) | data (I-107) |
| 69 | 0x2B64 | 7065027d | 4a9ad56d | `INPUT_MOVE_LEFT_ONLY` | verified (2 hashes) | data (I-107) |
| 70 | 0x2B68 | b4e465b4 | e5a34d74 | `INPUT_MOVE_RIGHT_ONLY` | verified (2 hashes) | data (I-107) |
| 71 | 0x2B6C | db096b85 | 18314dd7 | `INPUT_DUCK` | verified (2 hashes) | data (I-107) |
| 72 | 0x2B70 | b238fe0b | 37044494 | `INPUT_TOGGLE_HOLSTER` | verified (2 hashes) | data (I-107) |
| 73 | 0x2B74 | 09add391 | 5754a5d7 | `INPUT_VEH_TOGGLE_HOLSTER` | verified (2 hashes) | data (I-107) |
| 74 | 0x2B78 | ac4bd4f1 | 584ccc0e | `INPUT_OPEN_WHEEL_MENU` | verified (2 hashes) | data (I-107) |
| 75 | 0x2B7C | 16b3b441 | 1fe815e0 |  | unnamed | data (I-107) |
| 76 | 0x2B80 | 55b98c7d | f8b2963f | `INPUT_QUICK_SWAP_WEAPON` | verified (2 hashes) | data (I-107) |
| 77 | 0x2B84 | e6360a8e | 82c94b0c | `INPUT_PICKUP` | verified (2 hashes) | data (I-107) |
| 78 | 0x2B88 | c75c27b0 | fcb98eb3 |  | unnamed | data (I-107) |
| 79 | 0x2B8C | 7abc6a66 | 316d6d3b | `INPUT_SNIPER_ZOOM` | verified (2 hashes) | data (I-107) |
| 80 | 0x2B90 | a5bdcd3c | 423edf7f | `INPUT_SNIPER_ZOOM_IN_ONLY` | verified (2 hashes) | data (I-107) |
| 81 | 0x2B94 | 430593aa | d3b2c54d | `INPUT_SNIPER_ZOOM_OUT_ONLY` | verified (2 hashes) | data (I-107) |
| 82 | 0x2B98 | 6be9c207 | 8912502d | `INPUT_SNIPER_ZOOM_IN_SECONDARY` | verified (2 hashes) | data (I-107) |
| 83 | 0x2B9C | 8a7b8833 | b838b414 | `INPUT_SNIPER_ZOOM_OUT_SECONDARY` | verified (2 hashes) | data (I-107) |
| 84 | 0x2BA0 | 3076e97c | c24b711e | `INPUT_TOGGLE_WEAPON_SCOPE` | verified (2 hashes) | data (I-107) |
| 85 | 0x2BA4 | 953b1c10 | 5196f8ba | `INPUT_TAG_TARGET` | verified (2 hashes) | data (I-107) |
| 86 | 0x2BA8 | de794e3e | 95ad3548 | `INPUT_COVER` | verified (2 hashes) | data (I-107) |
| 87 | 0x2BAC | 16f0c00f | cb4ebd27 | `INPUT_COVER_AIM` | verified (2 hashes) | data (I-107) |
| 88 | 0x2BB0 | 750c8010 | 4eacffa2 | `INPUT_COVER_TRANSITION` | verified (2 hashes) | data (I-107) |
| 89 | 0x2BB4 | e30cd707 | 34bdcf1f | `INPUT_RELOAD` | verified (2 hashes) | data (I-107) |
| 90 | 0x2BB8 | 7dca9c75 | c0ee5f9e | `INPUT_TALK` | verified (2 hashes) | data (I-107) |
| 91 | 0x2BBC | 73846677 | ad6654ad | `INPUT_DETONATE` | verified (2 hashes) | data (I-107) |
| 92 | 0x2BC0 | 580c4473 | 2c471341 | `INPUT_HUD_SPECIAL` | verified (2 hashes) | data (I-107) |
| 93 | 0x2BC4 | a4f1006b | 25c4eb6e | `INPUT_ARREST` | verified (2 hashes) | data (I-107) |
| 94 | 0x2BC8 | a7df1d3f | 4c2884fd |  | unnamed | data (I-107) |
| 95 | 0x2BCC | 406adfae | 474b1512 | `INPUT_ACCURATE_AIM` | verified (2 hashes) | data (I-107) |
| 96 | 0x2BD0 | 827e9ee8 | 4a302773 |  | unnamed | data (I-107) |
| 97 | 0x2BD4 | 3a87b2d8 | f11e5439 | `INPUT_ITEM_HAND_SWAP` | verified (2 hashes) | data (I-107) |
| 98 | 0x2BD8 | 841240a9 | 37885f06 |  | unnamed | data (I-107) |
| 99 | 0x2BDC | d8f73058 | 6d33c7d7 | `INPUT_AIM_IN_AIR` | verified (2 hashes) | data (I-107) |
| 100 | 0x2BE0 | eed15f18 | bb3ee43a | `INPUT_SWITCH_FIRING_MODE` | verified (2 hashes) | data (I-107) |
| 101 | 0x2BE4 | b73bca77 | a9e6b03f | `INPUT_CONTEXT` | verified (2 hashes) | data (I-107) |
| 102 | 0x2BE8 | f19be385 | fd4be5a4 | `INPUT_CONTEXT_SECONDARY` | verified (2 hashes) | data (I-107) |
| 103 | 0x2BEC | 733901f3 | ae031eb5 | `INPUT_WEAPON_SPECIAL` | verified (2 hashes) | data (I-107) |
| 104 | 0x2BF0 | 50ba1a77 | ff17074b | `INPUT_WEAPON_SPECIAL_TWO` | verified (2 hashes) | data (I-107) |
| 105 | 0x2BF4 | 06052d11 | 3fe02468 | `INPUT_DIVE` | verified (2 hashes) | data (I-107) |
| 106 | 0x2BF8 | 7dbcd016 | 686333f0 | `INPUT_DROP_WEAPON` | verified (2 hashes) | data (I-107) |
| 107 | 0x2BFC | 4e42696e | 6cd33810 | `INPUT_DROP_AMMO` | verified (2 hashes) | data (I-107) |
| 108 | 0x2C00 | 2b3cb3d5 | 0f7a7519 | `INPUT_WEAPON_SUB_ACTION` | verified (2 hashes) | data (I-107) |
| 109 | 0x2C04 | 6f59b6c1 | c26c7341 | `INPUT_QUICK_THROW` | verified (2 hashes) | data (I-107) |
| 110 | 0x2C08 | 2becbdec | c1e11bde | `INPUT_QUICK_THROW_AIM` | verified (2 hashes) | data (I-107) |
| 111 | 0x2C0C | 83809060 | 3f49e3fc | `INPUT_THROW_CANCEL` | verified (2 hashes) | data (I-107) |
| 112 | 0x2C10 | e72b43f4 | 6c8f9c57 | `INPUT_FOCUS_CAM` | verified (2 hashes) | data (I-107) |
| 113 | 0x2C14 | 0b7bf12d | dcb85a6e | `INPUT_FOCUS_CAM_HOLD` | verified (2 hashes) | data (I-107) |
| 114 | 0x2C18 | 53296b75 | f20f6e1d | `INPUT_INSPECT_ZOOM` | verified (2 hashes) | data (I-107) |
| 115 | 0x2C1C | 779197fd | aead0ae1 | `INPUT_ITEM_INSPECT_ZOOM` | verified (2 hashes) | data (I-107) |
| 116 | 0x2C20 | 1788c283 | 4757e5dd | `INPUT_INSPECT_LR` | verified (2 hashes) | data (I-107) |
| 117 | 0x2C24 | f9781997 | bb3c5a90 | `INPUT_INSPECT_UD` | verified (2 hashes) | data (I-107) |
| 118 | 0x2C28 | cfd5fc77 | 5e1ab415 |  | unnamed | data (I-107) |
| 119 | 0x2C2C | 3f6367b0 | 2d52fb85 |  | unnamed | data (I-107) |
| 120 | 0x2C30 | 6b4b1347 | d10a003f |  | unnamed | data (I-107) |
| 121 | 0x2C34 | 0ae69619 | fb9d4f0a |  | unnamed | data (I-107) |
| 122 | 0x2C38 | 2eab0795 | 8e7f9eab | `INPUT_DYNAMIC_SCENARIO` | verified (2 hashes) | data (I-107) |
| 123 | 0x2C3C | f1142fe4 | fda036a5 | `INPUT_DYNAMIC_REST_SCENARIO` | verified (2 hashes) | data (I-107) |
| 124 | 0x2C40 | 80f28e95 | 30e79a61 | `INPUT_PLAYER_MENU` | verified (2 hashes) | data (I-107) |
| 125 | 0x2C44 | 8a4f8936 | 9f4c2605 |  | unnamed | data (I-107) |
| 126 | 0x2C48 | e2b557a3 | 883807d6 | `INPUT_OPEN_EMOTE_WHEEL` | verified (2 hashes) | data (I-107) |
| 127 | 0x2C4C | 1c826362 | a4e69e3e | `INPUT_EMOTE_GROUP_LINK` | verified (2 hashes) | data (I-107) |
| 128 | 0x2C50 | 4fd1c57b | 0a8e5f76 |  | unnamed | data (I-107) |
| 129 | 0x2C54 | cf8a4eca | 80804290 |  | unnamed | data (I-107) |
| 130 | 0x2C58 | 0f39b3d4 | 2cfce3f4 | `INPUT_SELECT_RADAR_MODE` | verified (2 hashes) | data (I-107) |
| 131 | 0x2C5C | 548b5c3f | 00d8f8ab |  | unnamed | data (I-107) |
| 132 | 0x2C60 | 5fef1b6d | 403bcd45 | `INPUT_SIMPLE_RADAR` | verified (2 hashes) | data (I-107) |
| 133 | 0x2C64 | cf0b11de | a0129522 | `INPUT_EXPAND_RADAR` | verified (2 hashes) | data (I-107) |
| 134 | 0x2C68 | 51aa7a35 | 3647f503 |  | unnamed | data (I-107) |
| 135 | 0x2C6C | 462cdb2c | d17f02ac | `INPUT_TOGGLE_HAND_HOLD` | verified (2 hashes) | data (I-107) |
| 136 | 0x2C70 | db8d69b8 | a2ca4697 | `INPUT_SURRENDER` | verified (2 hashes) | data (I-107) |
| 137 | 0x2C74 | 7914a3dd | 211131cb | `INPUT_STOP_LEADING_ANIMAL` | verified (2 hashes) | data (I-107) |
| 138 | 0x2C78 | 620a6c5e | afcb30c2 | `INPUT_CINEMATIC_CAM` | verified (2 hashes) | data (I-107) |
| 139 | 0x2C7C | 293bf09c | 9337fd77 | `INPUT_CINEMATIC_CAM_EXIT` | verified (2 hashes) | data (I-107) |
| 140 | 0x2C80 | d7e7b375 | 8993f442 | `INPUT_CINEMATIC_CAM_HOLD` | verified (2 hashes) | data (I-107) |
| 141 | 0x2C84 | a6c67243 | 42ab771e |  | unnamed | data (I-107) |
| 142 | 0x2C88 | 84574ae8 | 88b5b0f0 | `INPUT_CINEMATIC_CAM_UD` | verified (2 hashes) | data (I-107) |
| 143 | 0x2C8C | efcfe6b7 | e8a56328 | `INPUT_CINEMATIC_CAM_UP_ONLY` | verified (2 hashes) | data (I-107) |
| 144 | 0x2C90 | 23ae34a2 | 38af78ac | `INPUT_CINEMATIC_CAM_DOWN_ONLY` | verified (2 hashes) | data (I-107) |
| 145 | 0x2C94 | 6bc904fc | 30c6e860 | `INPUT_CINEMATIC_CAM_LR` | verified (2 hashes) | data (I-107) |
| 146 | 0x2C98 | 81639bee | 5b79b132 | `INPUT_ANIMAL_PLAY_DEAD` | verified (2 hashes) | data (I-107) |
| 147 | 0x2C9C | 5181713d | 52fbdc96 | `INPUT_CONTEXT_A` | verified (2 hashes) | data (I-107) |
| 148 | 0x2CA0 | 3b24c470 | 60c6782b |  | unnamed | data (I-107) |
| 149 | 0x2CA4 | e3bf959b | d3425d21 | `INPUT_CONTEXT_X` | verified (2 hashes) | data (I-107) |
| 150 | 0x2CA8 | d51b784f | e29efbda | `INPUT_CONTEXT_Y` | verified (2 hashes) | data (I-107) |
| 151 | 0x2CAC | c13a6564 | 9e904270 | `INPUT_CONTEXT_LT` | verified (2 hashes) | data (I-107) |
| 152 | 0x2CB0 | 07b8beaf | 9f545861 | `INPUT_CONTEXT_RT` | verified (2 hashes) | data (I-107) |
| 153 | 0x2CB4 | b28318c0 | 98d605f8 | `INPUT_CONTEXT_ACTION` | verified (2 hashes) | data (I-107) |
| 154 | 0x2CB8 | f1e2852c | daf95689 | `INPUT_VEH_MOVE_LR` | verified (2 hashes) | data (I-107) |
| 155 | 0x2CBC | 8a81c00c | b0d8f621 | `INPUT_VEH_MOVE_UD` | verified (2 hashes) | data (I-107) |
| 156 | 0x2CC0 | debd7ef6 | bfd21a04 | `INPUT_VEH_MOVE_UP_ONLY` | verified (2 hashes) | data (I-107) |
| 157 | 0x2CC4 | 16d73e1d | 53128e46 | `INPUT_VEH_MOVE_DOWN_ONLY` | verified (2 hashes) | data (I-107) |
| 158 | 0x2CC8 | 9df54706 | 6fcd55c5 | `INPUT_VEH_MOVE_LEFT_ONLY` | verified (2 hashes) | data (I-107) |
| 159 | 0x2CCC | 97a8fd98 | 2599e3fb | `INPUT_VEH_MOVE_RIGHT_ONLY` | verified (2 hashes) | data (I-107) |
| 160 | 0x2CD0 | b6f3e4fe | e5de24fc | `INPUT_VEH_GUN_LR` | verified (2 hashes) | data (I-107) |
| 161 | 0x2CD4 | 482560ee | 9c9f7b0c | `INPUT_VEH_GUN_UD` | verified (2 hashes) | data (I-107) |
| 162 | 0x2CD8 | d7cafcef | 038e014d | `INPUT_VEH_AIM` | verified (2 hashes) | data (I-107) |
| 163 | 0x2CDC | f4330038 | bb42f4f3 | `INPUT_VEH_ATTACK` | verified (2 hashes) | data (I-107) |
| 164 | 0x2CE0 | e3b41dae | 5e8d4512 | `INPUT_VEH_RELOAD` | verified (2 hashes) | data (I-107) |
| 165 | 0x2CE4 | 5b9fd4e2 | 02dc27ec | `INPUT_VEH_ACCELERATE` | verified (2 hashes) | data (I-107) |
| 166 | 0x2CE8 | 6e1f639b | 3217e4bd | `INPUT_VEH_BRAKE` | verified (2 hashes) | data (I-107) |
| 167 | 0x2CEC | 5b3690f2 | ccc1e6b0 | `INPUT_VEH_DUCK` | verified (2 hashes) | data (I-107) |
| 168 | 0x2CF0 | f1301666 | f3465611 | `INPUT_VEH_HEADLIGHT` | verified (2 hashes) | data (I-107) |
| 169 | 0x2CF4 | fefab9b4 | a7d54ebc | `INPUT_VEH_EXIT` | verified (2 hashes) | data (I-107) |
| 170 | 0x2CF8 | 65d24c98 | 0c1c2a6c | `INPUT_VEH_HANDBRAKE` | verified (2 hashes) | data (I-107) |
| 171 | 0x2CFC | ce668fed | ac4b1d5c | `INPUT_VEH_HANDBRAKE_ALT` | verified (2 hashes) | data (I-107) |
| 172 | 0x2D00 | 3d028483 | 19936674 |  | unnamed | data (I-107) |
| 173 | 0x2D04 | 22e0f7e7 | bcd964d1 | `INPUT_VEH_NEXT_RADIO` | verified (2 hashes) | data (I-107) |
| 174 | 0x2D08 | 9785ce13 | 7a538f44 | `INPUT_VEH_PREV_RADIO` | verified (2 hashes) | data (I-107) |
| 175 | 0x2D0C | f7fa2ddc | db48a429 | `INPUT_VEH_NEXT_RADIO_TRACK` | verified (2 hashes) | data (I-107) |
| 176 | 0x2D10 | 0a94c4ff | 7d40a0d3 | `INPUT_VEH_PREV_RADIO_TRACK` | verified (2 hashes) | data (I-107) |
| 177 | 0x2D14 | 63a0d258 | 7a6fc52a | `INPUT_VEH_HORN` | verified (2 hashes) | data (I-107) |
| 178 | 0x2D18 | 7232bab3 | ce160df3 | `INPUT_VEH_FLY_THROTTLE_UP` | verified (2 hashes) | data (I-107) |
| 179 | 0x2D1C | 084dff95 | 07bfd1b1 | `INPUT_VEH_FLY_THROTTLE_DOWN` | verified (2 hashes) | data (I-107) |
| 180 | 0x2D20 | 0a51c67e | 65e3ba73 | `INPUT_VEH_PLANE_THROTTLE_UP` | verified (2 hashes) | data (I-107) |
| 181 | 0x2D24 | 658c5d4e | c133ef82 | `INPUT_VEH_PLANE_THROTTLE_DOWN` | verified (2 hashes) | data (I-107) |
| 182 | 0x2D28 | 31589ad1 | 303dd789 | `INPUT_VEH_FLY_YAW_LEFT` | verified (2 hashes) | data (I-107) |
| 183 | 0x2D2C | bd143fc6 | 3e5eab6f | `INPUT_VEH_FLY_YAW_RIGHT` | verified (2 hashes) | data (I-107) |
| 184 | 0x2D30 | a8d423c5 | b4902293 | `INPUT_VEH_PLANE_YAW_LEFT` | verified (2 hashes) | data (I-107) |
| 185 | 0x2D34 | 74906321 | cac733cc | `INPUT_VEH_PLANE_YAW_RIGHT` | verified (2 hashes) | data (I-107) |
| 186 | 0x2D38 | ee2804d0 | fa25879e | `INPUT_VEH_PASSENGER_AIM` | verified (2 hashes) | data (I-107) |
| 187 | 0x2D3C | 27ad4433 | cf479906 | `INPUT_VEH_PASSENGER_ATTACK` | verified (2 hashes) | data (I-107) |
| 188 | 0x2D40 | 4aa1560e | 86242677 | `INPUT_VEH_STUNT_UD` | verified (2 hashes) | data (I-107) |
| 189 | 0x2D44 | 889a626f | 69fffb64 | `INPUT_VEH_SELECT_NEXT_WEAPON` | verified (2 hashes) | data (I-107) |
| 190 | 0x2D48 | 0c97bac7 | 4d248f3a | `INPUT_VEH_SELECT_PREV_WEAPON` | verified (2 hashes) | data (I-107) |
| 191 | 0x2D4C | 3e7cf9a4 | b3f46c6a | `INPUT_VEH_ROOF` | verified (2 hashes) | data (I-107) |
| 192 | 0x2D50 | aa56b926 | 646b85a8 | `INPUT_VEH_JUMP` | verified (2 hashes) | data (I-107) |
| 193 | 0x2D54 | b985aa5e | 9c473da9 | `INPUT_VEH_GRAPPLING_HOOK` | verified (2 hashes) | data (I-107) |
| 194 | 0x2D58 | c7083798 | 99b377b8 | `INPUT_VEH_SHUFFLE` | verified (2 hashes) | data (I-107) |
| 195 | 0x2D5C | 739d6261 | b214a557 |  | unnamed | data (I-107) |
| 196 | 0x2D60 | c2b9058a | f276ae25 | `INPUT_VEH_TRANSITION` | verified (2 hashes) | data (I-107) |
| 197 | 0x2D64 | 7d7cf35a | 99325642 | `INPUT_VEH_TOGGLE_EXTERIOR` | verified (2 hashes) | data (I-107) |
| 198 | 0x2D68 | c61611e6 | 7b909e6d | `INPUT_VEH_DROP_PROJECTILE` | verified (2 hashes) | data (I-107) |
| 199 | 0x2D6C | 39ccabd5 | 5b700ddb | `INPUT_VEH_MOUSE_CONTROL_OVERRIDE` | verified (2 hashes) | data (I-107) |
| 200 | 0x2D70 | 3e6aacf1 | 550d4665 | `INPUT_VEH_QUICK_ABILITY_TAP` | verified (2 hashes) | data (I-107) |
| 201 | 0x2D74 | 5e46365b | 0928c5c5 | `INPUT_VEH_QUICK_ABILITY_HOLD` | verified (2 hashes) | data (I-107) |
| 202 | 0x2D78 | e288acc5 | 434ff11e |  | unnamed | data (I-107) |
| 203 | 0x2D7C | 419eb3f7 | 663f7e8c |  | unnamed | data (I-107) |
| 204 | 0x2D80 | 107eb417 | c0595aa0 | `INPUT_VEHICLE_MENU_RUP` | verified (2 hashes) | data (I-107) |
| 205 | 0x2D84 | 043aa3b7 | 88c50553 | `INPUT_VEHICLE_MENU_RDOWN` | verified (2 hashes) | data (I-107) |
| 206 | 0x2D88 | 83bf2f8d | 6bb27e05 | `INPUT_VEHICLE_MENU_RLEFT` | verified (2 hashes) | data (I-107) |
| 207 | 0x2D8C | da1c059e | f77785f6 | `INPUT_VEHICLE_MENU_RRIGHT` | verified (2 hashes) | data (I-107) |
| 208 | 0x2D90 | 3e99917e | d09a3bc3 | `INPUT_VEHICLE_MELEE` | verified (2 hashes) | data (I-107) |
| 209 | 0x2D94 | b006f331 | 3cb43c2b | `INPUT_VEH_DETACH` | verified (2 hashes) | data (I-107) |
| 210 | 0x2D98 | 5d1bfa76 | 7cc73646 |  | unnamed | data (I-107) |
| 211 | 0x2D9C | 7b247722 | 0461adcc | `INPUT_VEH_SMASH_WINDOW` | verified (2 hashes) | data (I-107) |
| 212 | 0x2DA0 | b872a5b8 | 6f213d7d |  | unnamed | data (I-107) |
| 213 | 0x2DA4 | f3c8c00a | 8714721b | `INPUT_VEH_RAPPEL` | verified (2 hashes) | data (I-107) |
| 214 | 0x2DA8 | 9f64627b | 8131c5ab | `INPUT_VEH_ABORT` | verified (2 hashes) | data (I-107) |
| 215 | 0x2DAC | 41e80497 | 457c8969 |  | unnamed | data (I-107) |
| 216 | 0x2DB0 | bd4d8186 | 82bbf809 |  | unnamed | data (I-107) |
| 217 | 0x2DB4 | 1fea780a | 0844599f |  | unnamed | data (I-107) |
| 218 | 0x2DB8 | 3c8ab570 | 6d5945f2 | `INPUT_VEH_FLY_ROLL_LR` | verified (2 hashes) | data (I-107) |
| 219 | 0x2DBC | 56f84ea0 | 0491f21e | `INPUT_VEH_FLY_ROLL_LEFT_ONLY` | verified (2 hashes) | data (I-107) |
| 220 | 0x2DC0 | 876b3361 | ab365f9d | `INPUT_VEH_FLY_ROLL_RIGHT_ONLY` | verified (2 hashes) | data (I-107) |
| 221 | 0x2DC4 | f8e0f3be | 7953fd65 | `INPUT_VEH_PLANE_ROLL_LR` | verified (2 hashes) | data (I-107) |
| 222 | 0x2DC8 | b18d5f69 | e9d720d4 |  | unnamed | data (I-107) |
| 223 | 0x2DCC | 09225611 | 71ffa862 |  | unnamed | data (I-107) |
| 224 | 0x2DD0 | e67e1e57 | 53a4bc3d | `INPUT_VEH_FLY_PITCH_UD` | verified (2 hashes) | data (I-107) |
| 225 | 0x2DD4 | 6280ba1a | d92a1726 | `INPUT_VEH_FLY_PITCH_UP_ONLY` | verified (2 hashes) | data (I-107) |
| 226 | 0x2DD8 | 0f4e369f | a514122d | `INPUT_VEH_FLY_PITCH_DOWN_ONLY` | verified (2 hashes) | data (I-107) |
| 227 | 0x2DDC | 236f4a70 | 17231f4e | `INPUT_VEH_PLANE_PITCH_UD` | verified (2 hashes) | data (I-107) |
| 228 | 0x2DE0 | 6a924faf | f79c59f4 |  | unnamed | data (I-107) |
| 229 | 0x2DE4 | 2b48ac23 | 53540ac4 |  | unnamed | data (I-107) |
| 230 | 0x2DE8 | 1d71d7aa | f2baa246 | `INPUT_VEH_FLY_ATTACK` | verified (2 hashes) | data (I-107) |
| 231 | 0x2DEC | 14543465 | fbc1a798 | `INPUT_VEH_PLANE_AIM` | verified (2 hashes) | data (I-107) |
| 232 | 0x2DF0 | e61edb7c | 36bb7364 | `INPUT_VEH_PLANE_ATTACK` | verified (2 hashes) | data (I-107) |
| 233 | 0x2DF4 | 24e94299 | 11688409 | `INPUT_VEH_FLY_SELECT_NEXT_WEAPON` | verified (2 hashes) | data (I-107) |
| 234 | 0x2DF8 | c0d874e5 | be5c3737 | `INPUT_VEH_FLY_SELECT_PREV_WEAPON` | verified (2 hashes) | data (I-107) |
| 235 | 0x2DFC | 307fc4c1 | 1856545c | `INPUT_VEH_FLY_SELECT_TARGET_LEFT` | verified (2 hashes) | data (I-107) |
| 236 | 0x2E00 | 52f25c96 | 35857dfe | `INPUT_VEH_FLY_SELECT_TARGET_RIGHT` | verified (2 hashes) | data (I-107) |
| 237 | 0x2E04 | e3238029 | cec6ea42 | `INPUT_VEH_FLY_VERTICAL_FLIGHT_MODE` | verified (2 hashes) | data (I-107) |
| 238 | 0x2E08 | 2fba3f0b | bf5f4f07 | `INPUT_VEH_FLY_ATTACK_CAMERA` | verified (2 hashes) | data (I-107) |
| 239 | 0x2E0C | 6c9810a5 | 16c1b222 | `INPUT_VEH_FLY_MOUSE_CONTROL_OVERRIDE` | verified (2 hashes) | data (I-107) |
| 240 | 0x2E10 | 2caf327e | 420e90d4 | `INPUT_VEH_SUB_MOUSE_CONTROL_OVERRIDE` | verified (2 hashes) | data (I-107) |
| 241 | 0x2E14 | 5dba410b | d5bf01ae | `INPUT_VEH_HELI_AIM` | verified (2 hashes) | data (I-107) |
| 242 | 0x2E18 | 4e6dcd13 | 634cd832 | `INPUT_VEH_HELI_STRAFE` | verified (2 hashes) | data (I-107) |
| 243 | 0x2E1C | 627c4619 | 094345c2 | `INPUT_VEH_SUB_TURN_LR` | verified (2 hashes) | data (I-107) |
| 244 | 0x2E20 | 44e7e093 | 4dc7647a | `INPUT_VEH_SUB_TURN_LEFT_ONLY` | verified (2 hashes) | data (I-107) |
| 245 | 0x2E24 | e78a5a3c | aeb8c55c | `INPUT_VEH_SUB_TURN_RIGHT_ONLY` | verified (2 hashes) | data (I-107) |
| 246 | 0x2E28 | 469ce271 | 5c634145 | `INPUT_VEH_SUB_PITCH_UD` | verified (2 hashes) | data (I-107) |
| 247 | 0x2E2C | f9ef072a | 23359cd8 | `INPUT_VEH_SUB_PITCH_UP_ONLY` | verified (2 hashes) | data (I-107) |
| 248 | 0x2E30 | ba2d22aa | 6b4c33f2 | `INPUT_VEH_SUB_PITCH_DOWN_ONLY` | verified (2 hashes) | data (I-107) |
| 249 | 0x2E34 | d28c446f | b354d918 | `INPUT_VEH_SUB_THROTTLE_UP` | verified (2 hashes) | data (I-107) |
| 250 | 0x2E38 | f5b2cefb | 75bb1860 | `INPUT_VEH_SUB_THROTTLE_DOWN` | verified (2 hashes) | data (I-107) |
| 251 | 0x2E3C | d7991f74 | ad0a3f8d | `INPUT_VEH_SUB_ASCEND` | verified (2 hashes) | data (I-107) |
| 252 | 0x2E40 | 7d51de24 | 5c2a95f7 | `INPUT_VEH_SUB_DESCEND` | verified (2 hashes) | data (I-107) |
| 253 | 0x2E44 | 64214d49 | ffd53270 | `INPUT_VEH_SUB_TURN_HARD_LEFT` | verified (2 hashes) | data (I-107) |
| 254 | 0x2E48 | a44c0f83 | 58d206b9 | `INPUT_VEH_SUB_TURN_HARD_RIGHT` | verified (2 hashes) | data (I-107) |
| 255 | 0x2E4C | fd8d64a7 | ec08277b | `INPUT_VEH_PUSHBIKE_PEDAL` | verified (2 hashes) | data (I-107) |
| 256 | 0x2E50 | 54a852aa | 3e3ffa14 | `INPUT_VEH_PUSHBIKE_PEDAL_ALT` | verified (2 hashes) | data (I-107) |
| 257 | 0x2E54 | f03ee151 | d89997c6 | `INPUT_VEH_PUSHBIKE_SPRINT` | verified (2 hashes) | data (I-107) |
| 258 | 0x2E58 | 37cdd50f | 5317aca1 | `INPUT_VEH_PUSHBIKE_SPRINT_ALT` | verified (2 hashes) | data (I-107) |
| 259 | 0x2E5C | 585e942d | 1d6daaf0 | `INPUT_VEH_PUSHBIKE_FRONT_BRAKE` | verified (2 hashes) | data (I-107) |
| 260 | 0x2E60 | f8cbafb5 | 81404ca6 | `INPUT_VEH_PUSHBIKE_REAR_BRAKE` | verified (2 hashes) | data (I-107) |
| 261 | 0x2E64 | a77008c5 | af6c7a14 |  | unnamed | data (I-107) |
| 262 | 0x2E68 | 904922cb | 8f301115 | `INPUT_VEH_PUSHBIKE_JUMP` | verified (2 hashes) | data (I-107) |
| 263 | 0x2E6C | 23595cea | 380de55a |  | unnamed | data (I-107) |
| 264 | 0x2E70 | a7dfae8a | 8f0869cf |  | unnamed | data (I-107) |
| 265 | 0x2E74 | 29a5e51e | 00d92e21 |  | unnamed | data (I-107) |
| 266 | 0x2E78 | 25493eb3 | c97a44bc |  | unnamed | data (I-107) |
| 267 | 0x2E7C | 198afc64 | 9ab1c8db |  | unnamed | data (I-107) |
| 268 | 0x2E80 | 5e371ea7 | a74bcafc |  | unnamed | data (I-107) |
| 269 | 0x2E84 | e99d2b05 | c785067c | `INPUT_VEH_DRAFT_ACCELERATE` | verified (2 hashes) | data (I-107) |
| 270 | 0x2E88 | d648e48d | 3b09f9c0 | `INPUT_VEH_DRAFT_BRAKE` | verified (2 hashes) | data (I-107) |
| 271 | 0x2E8C | bdd5830d | eaca87ae | `INPUT_VEH_DRAFT_AIM` | verified (2 hashes) | data (I-107) |
| 272 | 0x2E90 | f40ab198 | 4aa5b711 | `INPUT_VEH_DRAFT_ATTACK` | verified (2 hashes) | data (I-107) |
| 273 | 0x2E94 | 70b87844 | 64d3b92e |  | unnamed | data (I-107) |
| 274 | 0x2E98 | d8dfcab3 | 1fe453ad | `INPUT_VEH_BOAT_TURN_LR` | verified (2 hashes) | data (I-107) |
| 275 | 0x2E9C | 5bed7c91 | 19f5db25 |  | unnamed | data (I-107) |
| 276 | 0x2EA0 | f9780dfb | 3b802397 |  | unnamed | data (I-107) |
| 277 | 0x2EA4 | b341e812 | 42e13e42 | `INPUT_VEH_BOAT_ACCELERATE` | verified (2 hashes) | data (I-107) |
| 278 | 0x2EA8 | abe6ca70 | 3f238dc2 |  | unnamed | data (I-107) |
| 279 | 0x2EAC | 4989fc43 | dc02d2c7 |  | unnamed | data (I-107) |
| 280 | 0x2EB0 | 428d5f39 | dad0a6b3 | `INPUT_VEH_BOAT_BRAKE` | verified (2 hashes) | data (I-107) |
| 281 | 0x2EB4 | 92f5f01e | b00b7b2b | `INPUT_VEH_BOAT_AIM` | verified (2 hashes) | data (I-107) |
| 282 | 0x2EB8 | 6866fa3a | 63e71c84 | `INPUT_VEH_BOAT_ATTACK` | verified (2 hashes) | data (I-107) |
| 283 | 0x2EBC | 5e38baeb | 6231b73f |  | unnamed | data (I-107) |
| 284 | 0x2EC0 | 18d32fbe | b3ae2c23 |  | unnamed | data (I-107) |
| 285 | 0x2EC4 | 16c4fd80 | 431e19af |  | unnamed | data (I-107) |
| 286 | 0x2EC8 | 377fa74f | 29a2f73c |  | unnamed | data (I-107) |
| 287 | 0x2ECC | 74e9074b | f3573c6d | `INPUT_VEH_BOAT_STRAFE` | verified (2 hashes) | data (I-107) |
| 288 | 0x2ED0 | 8a97c7ef | 3a97aac8 |  | unnamed | data (I-107) |
| 289 | 0x2ED4 | 12aff52c | efc2bcf9 |  | unnamed | data (I-107) |
| 290 | 0x2ED8 | 3bd38d43 | f1b31fd6 | `INPUT_VEH_CAR_TURN_LR` | verified (2 hashes) | data (I-107) |
| 291 | 0x2EDC | 07d1654c | 31a60304 |  | unnamed | data (I-107) |
| 292 | 0x2EE0 | 6e3c3649 | 0b000cda |  | unnamed | data (I-107) |
| 293 | 0x2EE4 | b9f544b0 | 42ce067b | `INPUT_VEH_CAR_ACCELERATE` | verified (2 hashes) | data (I-107) |
| 294 | 0x2EE8 | d1887b3f | 370a6a72 | `INPUT_VEH_CAR_BRAKE` | verified (2 hashes) | data (I-107) |
| 295 | 0x2EEC | 6777b840 | 76c81a86 | `INPUT_VEH_CAR_AIM` | verified (2 hashes) | data (I-107) |
| 296 | 0x2EF0 | 5572f386 | 20a879d8 | `INPUT_VEH_CAR_ATTACK` | verified (2 hashes) | data (I-107) |
| 297 | 0x2EF4 | 31cbd5fd | 1f75908b | `INPUT_VEH_CAR_BOOST` | verified (2 hashes) | data (I-107) |
| 298 | 0x2EF8 | 9046260a | adf1a488 | `INPUT_VEH_DRIVE_ASSIST` | verified (2 hashes) | data (I-107) |
| 299 | 0x2EFC | ab8c1145 | 3f3cc1d0 | `INPUT_VEH_COUNTER_JACKING` | verified (2 hashes) | data (I-107) |
| 300 | 0x2F00 | ff3626fc | 7871305a |  | unnamed | data (I-107) |
| 301 | 0x2F04 | 2d79d80a | 9f86e3a6 |  | unnamed | data (I-107) |
| 302 | 0x2F08 | 413686d7 | e9ce3974 |  | unnamed | data (I-107) |
| 303 | 0x2F0C | ea6052c6 | 3e8fd7c6 |  | unnamed | data (I-107) |
| 304 | 0x2F10 | eadf6a33 | fd80fc83 |  | unnamed | data (I-107) |
| 305 | 0x2F14 | da3b1676 | 782ee21d |  | unnamed | data (I-107) |
| 306 | 0x2F18 | 231477f0 | 06a861b3 |  | unnamed | data (I-107) |
| 307 | 0x2F1C | c2159568 | 31eee779 | `INPUT_MELEE_STRAFE` | verified (2 hashes) | data (I-107) |
| 308 | 0x2F20 | c70bfbb8 | 4eea9a6a | `INPUT_MELEE_ATTACK_HOLD_ON` | verified (2 hashes) | data (I-107) |
| 309 | 0x2F24 | b2f377e8 | 87c93409 | `INPUT_MELEE_ATTACK` | verified (2 hashes) | data (I-107) |
| 310 | 0x2F28 | 215bd5f2 | 9e7621f2 | `INPUT_MELEE_ATTACK_LIGHT` | verified (2 hashes) | data (I-107) |
| 311 | 0x2F2C | 72c288e6 | 9c211c10 | `INPUT_MELEE_ATTACK_HEAVY` | verified (2 hashes) | data (I-107) |
| 312 | 0x2F30 | d5d78128 | ed71cdf7 |  | unnamed | data (I-107) |
| 313 | 0x2F34 | 80c76958 | 96c692fd | `INPUT_MELEE_FIRE` | verified (2 hashes) | data (I-107) |
| 314 | 0x2F38 | c64f875d | fef8af96 | `INPUT_MELEE_FIRE_HOLD_ON` | verified (2 hashes) | data (I-107) |
| 315 | 0x2F3C | b5eeefb7 | 0e34dd4a | `INPUT_MELEE_BLOCK` | verified (2 hashes) | data (I-107) |
| 316 | 0x2F40 | ef3a81b7 | 6f30995e | `INPUT_MELEE_COUNTER` | verified (2 hashes) | data (I-107) |
| 317 | 0x2F44 | 2277fae9 | 318826cc | `INPUT_MELEE_GRAPPLE` | verified (2 hashes) | data (I-107) |
| 318 | 0x2F48 | dc348a49 | d71454df | `INPUT_MELEE_GRAPPLE_RELEASE` | verified (2 hashes) | data (I-107) |
| 319 | 0x2F4C | 931f4d4d | 8af4d345 | `INPUT_MELEE_GRAPPLE_AUTO_GRAB` | verified (2 hashes) | data (I-107) |
| 320 | 0x2F50 | 8440eeed | 64840596 | `INPUT_MELEE_GRAPPLE_HOLD_ON` | verified (2 hashes) | data (I-107) |
| 321 | 0x2F54 | adeaf48c | a3c7a7b7 | `INPUT_MELEE_GRAPPLE_ATTACK` | verified (2 hashes) | data (I-107) |
| 322 | 0x2F58 | 4d437b2c | 4e729e8e |  | unnamed | data (I-107) |
| 323 | 0x2F5C | 98f5e04c | d8352c32 | `INPUT_MELEE_GRAPPLE_ATTACK_LIGHT` | verified (2 hashes) | data (I-107) |
| 324 | 0x2F60 | e7172434 | c1e4a87c | `INPUT_MELEE_GRAPPLE_ATTACK_HEAVY` | verified (2 hashes) | data (I-107) |
| 325 | 0x2F64 | 74dbafdd | f3415d18 | `INPUT_MELEE_GRAPPLE_TURN` | verified (2 hashes) | data (I-107) |
| 326 | 0x2F68 | aff26b4e | 9b017b9a | `INPUT_MELEE_GRAPPLE_MOVE_UP` | verified (2 hashes) | data (I-107) |
| 327 | 0x2F6C | 0527d704 | 2cce7503 | `INPUT_MELEE_GRAPPLE_MOVE_DOWN` | verified (2 hashes) | data (I-107) |
| 328 | 0x2F70 | 29069856 | 7ca53b95 | `INPUT_MELEE_GRAPPLE_MOVE_LEFT` | verified (2 hashes) | data (I-107) |
| 329 | 0x2F74 | eec350bb | a7d1110c | `INPUT_MELEE_GRAPPLE_MOVE_RIGHT` | verified (2 hashes) | data (I-107) |
| 330 | 0x2F78 | f6ffa20a | ad450e25 |  | unnamed | data (I-107) |
| 331 | 0x2F7C | 5a0d179f | 69a0d7ae |  | unnamed | data (I-107) |
| 332 | 0x2F80 | d085019c | 5b73bd06 |  | unnamed | data (I-107) |
| 333 | 0x2F84 | aaa3b5de | ebdaddbe |  | unnamed | data (I-107) |
| 334 | 0x2F88 | e45628f2 | 7ab8ed9b |  | unnamed | data (I-107) |
| 335 | 0x2F8C | ebf53058 | a32a8527 | `INPUT_PARACHUTE_DEPLOY` | verified (2 hashes) | data (I-107) |
| 336 | 0x2F90 | ffbff139 | 2653e8d5 | `INPUT_PARACHUTE_DETACH` | verified (2 hashes) | data (I-107) |
| 337 | 0x2F94 | 8ec920bf | 65ebcdc7 | `INPUT_PARACHUTE_TURN_LR` | verified (2 hashes) | data (I-107) |
| 338 | 0x2F98 | c4cf3322 | 2c4a4180 | `INPUT_PARACHUTE_TURN_LEFT_ONLY` | verified (2 hashes) | data (I-107) |
| 339 | 0x2F9C | 2bdba378 | 328b86c5 | `INPUT_PARACHUTE_TURN_RIGHT_ONLY` | verified (2 hashes) | data (I-107) |
| 340 | 0x2FA0 | f0526228 | 783753ff | `INPUT_PARACHUTE_PITCH_UD` | verified (2 hashes) | data (I-107) |
| 341 | 0x2FA4 | 08bfea69 | 45e20d48 | `INPUT_PARACHUTE_PITCH_UP_ONLY` | verified (2 hashes) | data (I-107) |
| 342 | 0x2FA8 | 7c3a4352 | 973e86af | `INPUT_PARACHUTE_PITCH_DOWN_ONLY` | verified (2 hashes) | data (I-107) |
| 343 | 0x2FAC | 272bd8ba | 9b74a5ec | `INPUT_PARACHUTE_BRAKE_LEFT` | verified (2 hashes) | data (I-107) |
| 344 | 0x2FB0 | 948b3ea7 | 757d5cb5 | `INPUT_PARACHUTE_BRAKE_RIGHT` | verified (2 hashes) | data (I-107) |
| 345 | 0x2FB4 | 2574fab0 | d40c0517 | `INPUT_PARACHUTE_SMOKE` | verified (2 hashes) | data (I-107) |
| 346 | 0x2FB8 | c675b8bd | 45127e89 | `INPUT_PARACHUTE_PRECISION_LANDING` | verified (2 hashes) | data (I-107) |
| 347 | 0x2FBC | 03dd9998 | f0d61cbf | `INPUT_PARACHUTE_TOGGLE_HOLSTER` | verified (2 hashes) | data (I-107) |
| 348 | 0x2FC0 | 66ab9127 | 306ece1b | `INPUT_PARACHUTE_ATTACK` | verified (2 hashes) | data (I-107) |
| 349 | 0x2FC4 | f13835fb | 7108ff6d | `INPUT_WINGSUIT_THROTTLE_UP` | verified (2 hashes) | data (I-107) |
| 350 | 0x2FC8 | 24f7989f | 7a018da2 | `INPUT_WINGSUIT_THROTTLE_DOWN` | verified (2 hashes) | data (I-107) |
| 351 | 0x2FCC | f742c141 | 2d25896d | `INPUT_LOCKPICK_LEFT_LR` | verified (2 hashes) | data (I-107) |
| 352 | 0x2FD0 | d155cccb | de5620b9 | `INPUT_LOCKPICK_LEFT_UD` | verified (2 hashes) | data (I-107) |
| 353 | 0x2FD4 | bd2044f6 | a86a1415 | `INPUT_LOCKPICK_RIGHT_LR` | verified (2 hashes) | data (I-107) |
| 354 | 0x2FD8 | 1aaae62a | 3b1db1a6 | `INPUT_LOCKPICK_RIGHT_UD` | verified (2 hashes) | data (I-107) |
| 355 | 0x2FDC | 7e30d44e | 94e0775a |  | unnamed | data (I-107) |
| 356 | 0x2FE0 | 88a0eb6e | a30facb0 |  | unnamed | data (I-107) |
| 357 | 0x2FE4 | 91b52a34 | 38af6983 |  | unnamed | data (I-107) |
| 358 | 0x2FE8 | 2732ade4 | 878d1139 |  | unnamed | data (I-107) |
| 359 | 0x2FEC | 6c1d0dca | 9fb102b8 |  | unnamed | data (I-107) |
| 360 | 0x2FF0 | 0dfbe25b | d4278768 | `INPUT_STUNT_JUMP_AUTO_START` | verified (2 hashes) | data (I-107) |
| 361 | 0x2FF4 | a5b72e59 | fbd28303 |  | unnamed | data (I-107) |
| 362 | 0x2FF8 | e31c6a41 | 37c136ab | `INPUT_MAP` | verified (2 hashes) | data (I-107) |
| 363 | 0x2FFC | 744aedd7 | 547804b4 | `INPUT_NEXT_CAMERA_ALT` | verified (2 hashes) | data (I-107) |
| 364 | 0x3000 | 1f6eeb0f | 6d1d0f38 | `INPUT_SELECT_WEAPON_UNARMED` | verified (2 hashes) | data (I-107) |
| 365 | 0x3004 | 109e6852 | 231d5b89 | `INPUT_SELECT_WEAPON_MELEE` | verified (2 hashes) | data (I-107) |
| 366 | 0x3008 | 184960e3 | 0a158d64 | `INPUT_SELECT_WEAPON_HANDGUN` | verified (2 hashes) | data (I-107) |
| 367 | 0x300C | 76d3ea05 | bc40209b | `INPUT_SELECT_WEAPON_SHOTGUN` | verified (2 hashes) | data (I-107) |
| 368 | 0x3010 | cef1bb48 | ff048f1c | `INPUT_SELECT_WEAPON_SMG` | verified (2 hashes) | data (I-107) |
| 369 | 0x3014 | 05eea9d0 | 3033384e | `INPUT_SELECT_WEAPON_AUTO_RIFLE` | verified (2 hashes) | data (I-107) |
| 370 | 0x3018 | 96c61fdf | 8bc33db0 | `INPUT_SELECT_WEAPON_SNIPER` | verified (2 hashes) | data (I-107) |
| 371 | 0x301C | 3d1675c3 | ffcfe3ba | `INPUT_SELECT_WEAPON_HEAVY` | verified (2 hashes) | data (I-107) |
| 372 | 0x3020 | c41ecef8 | 447af0bc | `INPUT_SELECT_WEAPON_SPECIAL` | verified (2 hashes) | data (I-107) |
| 373 | 0x3024 | 5b3af9e3 | a1297d59 | `INPUT_SAVE_REPLAY_CLIP` | verified (2 hashes) | data (I-107) |
| 374 | 0x3028 | 52e60a8b | ddb90cf0 | `INPUT_SPECIAL_ABILITY_PC` | verified (2 hashes) | data (I-107) |
| 375 | 0x302C | dd833287 | 43d3b373 | `INPUT_CELLPHONE_CANCEL` | verified (2 hashes) | data (I-107) |
| 376 | 0x3030 | cbbcb0cb | 2e22a3f8 | `INPUT_SHOP_MENU_LEFT` | verified (2 hashes) | data (I-107) |
| 377 | 0x3034 | 69723d06 | a6547922 | `INPUT_SHOP_MENU_RIGHT` | verified (2 hashes) | data (I-107) |
| 378 | 0x3038 | 31dd5833 | fc4e4f79 | `INPUT_SHOP_MENU_STICK_LEFT` | verified (2 hashes) | data (I-107) |
| 379 | 0x303C | 3f8d1351 | f431023a | `INPUT_SHOP_MENU_STICK_RIGHT` | verified (2 hashes) | data (I-107) |
| 380 | 0x3040 | 05ca7c52 | 80a6c1b3 | `INPUT_FRONTEND_DOWN` | verified (2 hashes) | data (I-107) |
| 381 | 0x3044 | 6319db71 | e38afc21 | `INPUT_FRONTEND_UP` | verified (2 hashes) | data (I-107) |
| 382 | 0x3048 | a65ebab4 | 3178e7fd | `INPUT_FRONTEND_LEFT` | verified (2 hashes) | data (I-107) |
| 383 | 0x304C | deb34313 | 6879971c | `INPUT_FRONTEND_RIGHT` | verified (2 hashes) | data (I-107) |
| 384 | 0x3050 | 5734a944 | eaef1cb9 | `INPUT_FRONTEND_RDOWN` | verified (2 hashes) | data (I-107) |
| 385 | 0x3054 | d7de6b1e | 13a2467f | `INPUT_FRONTEND_RUP` | verified (2 hashes) | data (I-107) |
| 386 | 0x3058 | 39336a4f | f78c4e9d | `INPUT_FRONTEND_RLEFT` | verified (2 hashes) | data (I-107) |
| 387 | 0x305C | 5b48f938 | 8e0eaff9 | `INPUT_FRONTEND_RRIGHT` | verified (2 hashes) | data (I-107) |
| 388 | 0x3060 | fb56dd5b | 971ee225 | `INPUT_FRONTEND_AXIS_X` | verified (2 hashes) | data (I-107) |
| 389 | 0x3064 | 091178d0 | 4bca4b79 | `INPUT_FRONTEND_AXIS_Y` | verified (2 hashes) | data (I-107) |
| 390 | 0x3068 | 3224bc55 | 0f2a48a6 | `INPUT_FRONTEND_SCROLL_AXIS_X` | verified (2 hashes) | data (I-107) |
| 391 | 0x306C | 21651ad6 | c0762b43 | `INPUT_FRONTEND_SCROLL_AXIS_Y` | verified (2 hashes) | data (I-107) |
| 392 | 0x3070 | 3d23549a | a8ba16e0 | `INPUT_FRONTEND_RIGHT_AXIS_X` | verified (2 hashes) | data (I-107) |
| 393 | 0x3074 | eb4130df | c1fb4962 | `INPUT_FRONTEND_RIGHT_AXIS_Y` | verified (2 hashes) | data (I-107) |
| 394 | 0x3078 | d82e0bd2 | 60c2a664 | `INPUT_FRONTEND_PAUSE` | verified (2 hashes) | data (I-107) |
| 395 | 0x307C | 4a903c11 | 040b2702 | `INPUT_FRONTEND_PAUSE_ALTERNATE` | verified (2 hashes) | data (I-107) |
| 396 | 0x3080 | c7b5340a | 7fcf6103 | `INPUT_FRONTEND_ACCEPT` | verified (2 hashes) | data (I-107) |
| 397 | 0x3084 | 156f7119 | fd731565 | `INPUT_FRONTEND_CANCEL` | verified (2 hashes) | data (I-107) |
| 398 | 0x3088 | 6db8c62f | 18eb1c1f | `INPUT_FRONTEND_X` | verified (2 hashes) | data (I-107) |
| 399 | 0x308C | 7c0162c0 | 46ddf804 | `INPUT_FRONTEND_Y` | verified (2 hashes) | data (I-107) |
| 400 | 0x3090 | e885ef16 | c7f64f50 | `INPUT_FRONTEND_LB` | verified (2 hashes) | data (I-107) |
| 401 | 0x3094 | 17bec168 | aa9288fd | `INPUT_FRONTEND_RB` | verified (2 hashes) | data (I-107) |
| 402 | 0x3098 | 51104035 | 373dadf5 | `INPUT_FRONTEND_LT` | verified (2 hashes) | data (I-107) |
| 403 | 0x309C | 6fed71bc | a1e5f7a4 | `INPUT_FRONTEND_RT` | verified (2 hashes) | data (I-107) |
| 404 | 0x30A0 | 43cda5b0 | b50a297c | `INPUT_FRONTEND_LS` | verified (2 hashes) | data (I-107) |
| 405 | 0x30A4 | 7da48d2a | 57aae32f | `INPUT_FRONTEND_RS` | verified (2 hashes) | data (I-107) |
| 406 | 0x30A8 | 9edc8d65 | 92784cda | `INPUT_FRONTEND_LEADERBOARD` | verified (2 hashes) | data (I-107) |
| 407 | 0x30AC | 064d1698 | d0d591f0 | `INPUT_FRONTEND_SOCIAL_CLUB` | verified (2 hashes) | data (I-107) |
| 408 | 0x30B0 | bdb8d6f3 | 7ced7347 | `INPUT_FRONTEND_SOCIAL_CLUB_SECONDARY` | verified (2 hashes) | data (I-107) |
| 409 | 0x30B4 | 4af4d473 | 5cba1c99 | `INPUT_FRONTEND_DELETE` | verified (2 hashes) | data (I-107) |
| 410 | 0x30B8 | 3e32fcee | 0afb57c3 | `INPUT_FRONTEND_ENDSCREEN_ACCEPT` | verified (2 hashes) | data (I-107) |
| 411 | 0x30BC | c79bde9f | 6f59d6f7 | `INPUT_FRONTEND_ENDSCREEN_EXPAND` | verified (2 hashes) | data (I-107) |
| 412 | 0x30C0 | 171910dc | 506a03c6 | `INPUT_FRONTEND_SELECT` | verified (2 hashes) | data (I-107) |
| 413 | 0x30C4 | 44cd301b | 2c5f169b | `INPUT_FRONTEND_PHOTO_MODE` | verified (2 hashes) | data (I-107) |
| 414 | 0x30C8 | 8cffe0a1 | 5d251849 | `INPUT_FRONTEND_NAV_UP` | verified (2 hashes) | data (I-107) |
| 415 | 0x30CC | 78114ab3 | 6ceb5c5d | `INPUT_FRONTEND_NAV_DOWN` | verified (2 hashes) | data (I-107) |
| 416 | 0x30D0 | 877f1027 | e010c74a | `INPUT_FRONTEND_NAV_LEFT` | verified (2 hashes) | data (I-107) |
| 417 | 0x30D4 | 08bd758c | 8f4cfb27 | `INPUT_FRONTEND_NAV_RIGHT` | verified (2 hashes) | data (I-107) |
| 418 | 0x30D8 | 125a70e5 | 1bbaf467 |  | unnamed | data (I-107) |
| 419 | 0x30DC | f8480eed | 8b086f66 |  | unnamed | data (I-107) |
| 420 | 0x30E0 | e0d75b00 | b26bdde3 |  | unnamed | data (I-107) |
| 421 | 0x30E4 | 28725e5d | 6fc4a0df |  | unnamed | data (I-107) |
| 422 | 0x30E8 | 6b359a27 | 561322aa | `INPUT_FRONTEND_MAP_ZOOM` | verified (2 hashes) | data (I-107) |
| 423 | 0x30EC | 45302126 | 02511076 |  | unnamed | data (I-107) |
| 424 | 0x30F0 | 91b043f1 | d1b8b55e |  | unnamed | data (I-107) |
| 425 | 0x30F4 | 43dbf61f | d4f9fd94 | `INPUT_GAME_MENU_ACCEPT` | verified (2 hashes) | data (I-107) |
| 426 | 0x30F8 | 308588e6 | e536e036 | `INPUT_GAME_MENU_CANCEL` | verified (2 hashes) | data (I-107) |
| 427 | 0x30FC | fbd7b3e6 | b1e2a493 | `INPUT_GAME_MENU_OPTION` | verified (2 hashes) | data (I-107) |
| 428 | 0x3100 | d596cfb0 | 1db4a334 | `INPUT_GAME_MENU_EXTRA_OPTION` | verified (2 hashes) | data (I-107) |
| 429 | 0x3104 | 911cb09e | ee5dbaec | `INPUT_GAME_MENU_UP` | verified (2 hashes) | data (I-107) |
| 430 | 0x3108 | 4403f97f | be7d90bf | `INPUT_GAME_MENU_DOWN` | verified (2 hashes) | data (I-107) |
| 431 | 0x310C | ad7fcc5b | 9fb881b8 | `INPUT_GAME_MENU_LEFT` | verified (2 hashes) | data (I-107) |
| 432 | 0x3110 | 65f9ec5b | 855cdf7d | `INPUT_GAME_MENU_RIGHT` | verified (2 hashes) | data (I-107) |
| 433 | 0x3114 | cbd5b26e | c7a2e8f1 | `INPUT_GAME_MENU_TAB_LEFT` | verified (2 hashes) | data (I-107) |
| 434 | 0x3118 | 110ad1d2 | effbe4b8 | `INPUT_GAME_MENU_TAB_RIGHT` | verified (2 hashes) | data (I-107) |
| 435 | 0x311C | 26e9dc00 | f39bfa23 | `INPUT_GAME_MENU_TAB_LEFT_SECONDARY` | verified (2 hashes) | data (I-107) |
| 436 | 0x3120 | 8cc9cd42 | e8e06586 | `INPUT_GAME_MENU_TAB_RIGHT_SECONDARY` | verified (2 hashes) | data (I-107) |
| 437 | 0x3124 | 81457a1a | 66a48417 | `INPUT_GAME_MENU_SCROLL_FORWARD` | verified (2 hashes) | data (I-107) |
| 438 | 0x3128 | 9da42644 | c29741d5 | `INPUT_GAME_MENU_SCROLL_BACKWARD` | verified (2 hashes) | data (I-107) |
| 439 | 0x312C | 9ca97399 | e6768103 | `INPUT_GAME_MENU_STICK_UP` | verified (2 hashes) | data (I-107) |
| 440 | 0x3130 | 63898d36 | a8ec2a74 | `INPUT_GAME_MENU_STICK_DOWN` | verified (2 hashes) | data (I-107) |
| 441 | 0x3134 | 06c089d4 | 5a387c38 | `INPUT_GAME_MENU_STICK_LEFT` | verified (2 hashes) | data (I-107) |
| 442 | 0x3138 | 5bdbe841 | 4c11708e | `INPUT_GAME_MENU_STICK_RIGHT` | verified (2 hashes) | data (I-107) |
| 443 | 0x313C | f0232a03 | acf13146 |  | unnamed | data (I-107) |
| 444 | 0x3140 | adb78673 | 1c2050f1 |  | unnamed | data (I-107) |
| 445 | 0x3144 | 71e38966 | d23d5949 |  | unnamed | data (I-107) |
| 446 | 0x3148 | e1cece4b | 2fb58d01 |  | unnamed | data (I-107) |
| 447 | 0x314C | a8f6de66 | eb0b3c7f | `INPUT_GAME_MENU_LS` | verified (2 hashes) | data (I-107) |
| 448 | 0x3150 | 89ea3fa5 | c0566de2 | `INPUT_GAME_MENU_RS` | verified (2 hashes) | data (I-107) |
| 449 | 0x3154 | 4685aa33 | 87ceb1c2 |  | unnamed | data (I-107) |
| 450 | 0x3158 | 60c65eb4 | 798d153f | `INPUT_GAME_MENU_RIGHT_AXIS_Y` | verified (2 hashes) | data (I-107) |
| 451 | 0x315C | f431d57a | ea18575d | `INPUT_GAME_MENU_LEFT_AXIS_X` | verified (2 hashes) | data (I-107) |
| 452 | 0x3160 | 226eb1ef | f6daf0e2 | `INPUT_GAME_MENU_LEFT_AXIS_Y` | verified (2 hashes) | data (I-107) |
| 453 | 0x3164 | 56b16645 | 4625d699 |  | unnamed | data (I-107) |
| 454 | 0x3168 | e4530f9e | 5c5ec23c |  | unnamed | data (I-107) |
| 455 | 0x316C | 85397eb5 | 314e921d | `INPUT_GAME_MENU_SELECT` | verified (2 hashes) | data (I-107) |
| 456 | 0x3170 | 5909b64b | ec4b8879 |  | unnamed | data (I-107) |
| 457 | 0x3174 | b67162ed | cac61da8 |  | unnamed | data (I-107) |
| 458 | 0x3178 | cd8e8a8e | f1708244 | `INPUT_GAME_MENU_INCREASE_SLIDER` | verified (2 hashes) | data (I-107) |
| 459 | 0x317C | 1560354b | e5ce251f | `INPUT_GAME_MENU_DECREASE_SLIDER` | verified (2 hashes) | data (I-107) |
| 460 | 0x3180 | 8e90c7bb | ddeaf024 |  | unnamed | data (I-107) |
| 461 | 0x3184 | c97792b7 | ab2e216b |  | unnamed | data (I-107) |
| 462 | 0x3188 | 20190ab4 | 204ac704 |  | unnamed | data (I-107) |
| 463 | 0x318C | ac70f311 | 5571406e |  | unnamed | data (I-107) |
| 464 | 0x3190 | 3d0c19ec | f2f544d4 |  | unnamed | data (I-107) |
| 465 | 0x3194 | d72f3e29 | 04220f8a |  | unnamed | data (I-107) |
| 466 | 0x3198 | cc1075a7 | b40cd1db | `INPUT_PREV_WEAPON` | verified (2 hashes) | data (I-107) |
| 467 | 0x319C | fd0f0c2c | 66fbe868 | `INPUT_NEXT_WEAPON` | verified (2 hashes) | data (I-107) |
| 468 | 0x31A0 | e4568aa1 | 2fa17cc3 | `INPUT_SNIPER_ZOOM_IN` | verified (2 hashes) | data (I-107) |
| 469 | 0x31A4 | e40ce39e | 47c39b18 | `INPUT_SNIPER_ZOOM_OUT` | verified (2 hashes) | data (I-107) |
| 470 | 0x31A8 | 3a9897c1 | 9d83806f | `INPUT_SNIPER_ZOOM_IN_ALTERNATE` | verified (2 hashes) | data (I-107) |
| 471 | 0x31AC | bc820489 | 5836819d | `INPUT_SNIPER_ZOOM_OUT_ALTERNATE` | verified (2 hashes) | data (I-107) |
| 472 | 0x31B0 | dca6978e | f0b1f908 | `INPUT_REPLAY_START_STOP_RECORDING` | verified (2 hashes) | data (I-107) |
| 473 | 0x31B4 | 8991a70b | ba560f35 | `INPUT_REPLAY_START_STOP_RECORDING_SECONDARY` | verified (2 hashes) | data (I-107) |
| 474 | 0x31B8 | c7d2c51b | ff2550e4 | `INPUT_REPLAY_MARKER_DELETE` | verified (2 hashes) | data (I-107) |
| 475 | 0x31BC | f6734e42 | c7fc8e0f | `INPUT_REPLAY_CLIP_DELETE` | verified (2 hashes) | data (I-107) |
| 476 | 0x31C0 | 083137b2 | 86d780b3 | `INPUT_REPLAY_PAUSE` | verified (2 hashes) | data (I-107) |
| 477 | 0x31C4 | c1339a31 | 6326334f | `INPUT_REPLAY_REWIND` | verified (2 hashes) | data (I-107) |
| 478 | 0x31C8 | 609a27e8 | 0ac2dd29 | `INPUT_REPLAY_FFWD` | verified (2 hashes) | data (I-107) |
| 479 | 0x31CC | f7c6da28 | 37263f75 | `INPUT_REPLAY_NEWMARKER` | verified (2 hashes) | data (I-107) |
| 480 | 0x31D0 | ad9a9c7c | 256e5845 | `INPUT_REPLAY_RECORD` | verified (2 hashes) | data (I-107) |
| 481 | 0x31D4 | 567faf34 | efa59fb0 | `INPUT_REPLAY_SCREENSHOT` | verified (2 hashes) | data (I-107) |
| 482 | 0x31D8 | 7e479c7b | 20a757a4 | `INPUT_REPLAY_HIDEHUD` | verified (2 hashes) | data (I-107) |
| 483 | 0x31DC | 5dafaccf | cbb7523a | `INPUT_REPLAY_STARTPOINT` | verified (2 hashes) | data (I-107) |
| 484 | 0x31E0 | 4ef75bbd | a0140a19 | `INPUT_REPLAY_ENDPOINT` | verified (2 hashes) | data (I-107) |
| 485 | 0x31E4 | 323aa450 | e06209e5 | `INPUT_REPLAY_ADVANCE` | verified (2 hashes) | data (I-107) |
| 486 | 0x31E8 | 088c7cd4 | b9f5bbaa | `INPUT_REPLAY_BACK` | verified (2 hashes) | data (I-107) |
| 487 | 0x31EC | 561a3387 | a6c17ce4 | `INPUT_REPLAY_TOOLS` | verified (2 hashes) | data (I-107) |
| 488 | 0x31F0 | 81b8bc9d | 1e448ea9 | `INPUT_REPLAY_RESTART` | verified (2 hashes) | data (I-107) |
| 489 | 0x31F4 | eba2a41e | b8957677 | `INPUT_REPLAY_SHOWHOTKEY` | verified (2 hashes) | data (I-107) |
| 490 | 0x31F8 | 5c220959 | 84b3dac5 | `INPUT_REPLAY_CYCLEMARKERLEFT` | verified (2 hashes) | data (I-107) |
| 491 | 0x31FC | c69ae799 | 25a6637f | `INPUT_REPLAY_CYCLEMARKERRIGHT` | verified (2 hashes) | data (I-107) |
| 492 | 0x3200 | 5925a10d | 7d5b077b | `INPUT_REPLAY_FOVINCREASE` | verified (2 hashes) | data (I-107) |
| 493 | 0x3204 | 2b88d701 | 523db78e | `INPUT_REPLAY_FOVDECREASE` | verified (2 hashes) | data (I-107) |
| 494 | 0x3208 | 749eff0c | aa32bd93 | `INPUT_REPLAY_CAMERAUP` | verified (2 hashes) | data (I-107) |
| 495 | 0x320C | a1fe9e2a | 2e4bf9aa | `INPUT_REPLAY_CAMERADOWN` | verified (2 hashes) | data (I-107) |
| 496 | 0x3210 | ebc60685 | 0495549e | `INPUT_REPLAY_SAVE` | verified (2 hashes) | data (I-107) |
| 497 | 0x3214 | e3fb91b3 | 7c3d6c3e | `INPUT_REPLAY_TOGGLETIME` | verified (2 hashes) | data (I-107) |
| 498 | 0x3218 | c8a1de20 | e5c793e0 | `INPUT_REPLAY_TOGGLETIPS` | verified (2 hashes) | data (I-107) |
| 499 | 0x321C | 58ac1355 | 19bf6fe3 | `INPUT_REPLAY_PREVIEW` | verified (2 hashes) | data (I-107) |
| 500 | 0x3220 | f8629909 | 2acb6bbe | `INPUT_REPLAY_TOGGLE_TIMELINE` | verified (2 hashes) | data (I-107) |
| 501 | 0x3224 | d2454f90 | bc820bc9 | `INPUT_REPLAY_TIMELINE_PICKUP_CLIP` | verified (2 hashes) | data (I-107) |
| 502 | 0x3228 | 4146a033 | 72ca5c34 | `INPUT_REPLAY_TIMELINE_DUPLICATE_CLIP` | verified (2 hashes) | data (I-107) |
| 503 | 0x322C | 60726f50 | befd8217 | `INPUT_REPLAY_TIMELINE_PLACE_CLIP` | verified (2 hashes) | data (I-107) |
| 504 | 0x3230 | d88b47e7 | 84bf06e1 | `INPUT_REPLAY_CTRL` | verified (2 hashes) | data (I-107) |
| 505 | 0x3234 | 65d70e9d | b429d3fc | `INPUT_REPLAY_TIMELINE_SAVE` | verified (2 hashes) | data (I-107) |
| 506 | 0x3238 | 79022218 | adf24642 | `INPUT_REPLAY_PREVIEW_AUDIO` | verified (2 hashes) | data (I-107) |
| 507 | 0x323C | d9961107 | 31d411b5 | `INPUT_REPLAY_ACTION_REPLAY_START` | verified (2 hashes) | data (I-107) |
| 508 | 0x3240 | 93776cae | d250955a | `INPUT_REPLAY_ACTION_REPLAY_CANCEL` | verified (2 hashes) | data (I-107) |
| 509 | 0x3244 | fd28d0f4 | 1281a99c | `INPUT_REPLAY_RECORDING_START` | verified (2 hashes) | data (I-107) |
| 510 | 0x3248 | db16e702 | 76a58cdc | `INPUT_REPLAY_RECORDING_STOP` | verified (2 hashes) | data (I-107) |
| 511 | 0x324C | efec8fde | e57dc9e3 |  | unnamed | data (I-107) |
| 512 | 0x3250 | a2117c9a | 9ef47b1d | `INPUT_VEH_DRIVE_LOOK` | verified (2 hashes) | data (I-107) |
| 513 | 0x3254 | 55ac04e5 | d875cbee | `INPUT_VEH_DRIVE_LOOK2` | verified (2 hashes) | data (I-107) |
| 514 | 0x3258 | f1f9cd26 | 73d3f239 | `INPUT_VEH_SLOWMO_UD` | verified (2 hashes) | data (I-107) |
| 515 | 0x325C | 2b981f4f | 90acf149 | `INPUT_VEH_SLOWMO_UP_ONLY` | verified (2 hashes) | data (I-107) |
| 516 | 0x3260 | 642de054 | a18f630e | `INPUT_VEH_SLOWMO_DOWN_ONLY` | verified (2 hashes) | data (I-107) |
| 517 | 0x3264 | 8dddc16e | 440fc6d8 | `INPUT_MAP_MENU_ACCEPT` | verified (2 hashes) | data (I-107) |
| 518 | 0x3268 | b28245d7 | b224fbae | `INPUT_MAP_MENU_CANCEL` | verified (2 hashes) | data (I-107) |
| 519 | 0x326C | 65678015 | ed4b589e | `INPUT_MAP_MENU_OPTION` | verified (2 hashes) | data (I-107) |
| 520 | 0x3270 | f88f25be | ce35323f | `INPUT_MAP_MENU_EXTRA_OPTION` | verified (2 hashes) | data (I-107) |
| 521 | 0x3274 | d0910414 | d6957a06 | `INPUT_MAP_MENU_LEFT` | verified (2 hashes) | data (I-107) |
| 522 | 0x3278 | 4ce9b3cb | 5b11c4c2 | `INPUT_MAP_MENU_RIGHT` | verified (2 hashes) | data (I-107) |
| 523 | 0x327C | e4fbd04e | 680a4c8d | `INPUT_MAP_MENU_LS` | verified (2 hashes) | data (I-107) |
| 524 | 0x3280 | 11e590f1 | 756ef91f | `INPUT_MAP_MENU_RS` | verified (2 hashes) | data (I-107) |
| 525 | 0x3284 | 701de7c4 | 1cadc9c3 | `INPUT_MAP_MENU_SELECT` | verified (2 hashes) | data (I-107) |
| 526 | 0x3288 | 9bee9213 | 9c62f08c | `INPUT_MAP_POI` | verified (2 hashes) | data (I-107) |
| 527 | 0x328C | ea083a83 | 55f0d59f |  | unnamed | data (I-107) |
| 528 | 0x3290 | f8982f00 | f3cbfb17 | `INPUT_INTERACT_LOCKON` | verified (2 hashes) | data (I-107) |
| 529 | 0x3294 | 2c94f83e | f0fa7bd6 | `INPUT_INTERACT_LOCKON_TOGGLE` | verified (2 hashes) | data (I-107) |
| 530 | 0x3298 | c8a381c5 | 2ad9351a |  | unnamed | data (I-107) |
| 531 | 0x329C | 468911ee | d7bcd12b | `INPUT_INTERACT_LOCKON_VEH` | verified (2 hashes) | data (I-107) |
| 532 | 0x32A0 | 26a18f47 | fb9fb228 | `INPUT_INTERACT_LOCKON_NEG` | verified (2 hashes) | data (I-107) |
| 533 | 0x32A4 | f63a17f9 | 51a1b4dc | `INPUT_INTERACT_LOCKON_POS` | verified (2 hashes) | data (I-107) |
| 534 | 0x32A8 | cc849f51 | 6082fd74 |  | unnamed | data (I-107) |
| 535 | 0x32AC | 1b52e5fd | 741b3404 |  | unnamed | data (I-107) |
| 536 | 0x32B0 | 9fa5ad07 | 8aea02ce | `INPUT_INTERACT_LOCKON_ROB` | verified (2 hashes) | data (I-107) |
| 537 | 0x32B4 | 09a92b8b | 871f6d9c | `INPUT_INTERACT_LOCKON_Y` | verified (2 hashes) | data (I-107) |
| 538 | 0x32B8 | d10a3a36 | 2bc436df |  | unnamed | data (I-107) |
| 539 | 0x32BC | 1ab89562 | 6035023b |  | unnamed | data (I-107) |
| 540 | 0x32C0 | e0c80020 | cc3472a6 |  | unnamed | data (I-107) |
| 541 | 0x32C4 | 424bd2d2 | 2c3633a2 | `INPUT_INTERACT_NEG` | verified (2 hashes) | data (I-107) |
| 542 | 0x32C8 | f6bb7378 | b75201e9 | `INPUT_INTERACT_POS` | verified (2 hashes) | data (I-107) |
| 543 | 0x32CC | 760a9c6f | c9ce56db |  | unnamed | data (I-107) |
| 544 | 0x32D0 | 84543902 | d78bf256 |  | unnamed | data (I-107) |
| 545 | 0x32D4 | e2473bf0 | de844b23 |  | unnamed | data (I-107) |
| 546 | 0x32D8 | 31219490 | c5692b1e |  | unnamed | data (I-107) |
| 547 | 0x32DC | b3f388bc | 07b36f4a |  | unnamed | data (I-107) |
| 548 | 0x32E0 | 89f3d2e0 | a4b60fb2 |  | unnamed | data (I-107) |
| 549 | 0x32E4 | 0ea7f792 | 90356051 |  | unnamed | data (I-107) |
| 550 | 0x32E8 | 13c42bb2 | 3f7dc9af | `INPUT_EMOTE_ACTION` | verified (2 hashes) | data (I-107) |
| 551 | 0x32EC | 470dc190 | 10e53671 | `INPUT_EMOTE_TAUNT` | verified (2 hashes) | data (I-107) |
| 552 | 0x32F0 | 72bad5aa | e9274840 | `INPUT_EMOTE_GREET` | verified (2 hashes) | data (I-107) |
| 553 | 0x32F4 | 661857b3 | e30b8d9f |  | unnamed | data (I-107) |
| 554 | 0x32F8 | f311100c | 89a8d2ec | `INPUT_EMOTE_DANCE` | verified (2 hashes) | data (I-107) |
| 555 | 0x32FC | 04fb8191 | a63a4d92 |  | unnamed | data (I-107) |
| 556 | 0x3300 | 6990bddf | 92d1ab73 |  | unnamed | data (I-107) |
| 557 | 0x3304 | 52d29063 | 85140ff8 |  | unnamed | data (I-107) |
| 558 | 0x3308 | bc2ae312 | ee66e29c |  | unnamed | data (I-107) |
| 559 | 0x330C | ae69478f | dda24113 |  | unnamed | data (I-107) |
| 560 | 0x3310 | 6070d032 | fb91fbcf | `INPUT_QUICK_EQUIP_ITEM` | verified (2 hashes) | data (I-107) |
| 561 | 0x3314 | 3da2ec10 | ef55314c |  | unnamed | data (I-107) |
| 562 | 0x3318 | 37e37fb3 | fe49ea9f |  | unnamed | data (I-107) |
| 563 | 0x331C | 1c559f2e | 9170907b |  | unnamed | data (I-107) |
| 564 | 0x3320 | e474f150 | 788da3c3 | `INPUT_CURSOR_ACCEPT_HOLD` | verified (2 hashes) | data (I-107) |
| 565 | 0x3324 | 9d2aea88 | f1466cb7 | `INPUT_CURSOR_ACCEPT` | verified (2 hashes) | data (I-107) |
| 566 | 0x3328 | 27568539 | 4c82a839 | `INPUT_CURSOR_CANCEL` | verified (2 hashes) | data (I-107) |
| 567 | 0x332C | 9cb4ecce | 83691390 |  | unnamed | data (I-107) |
| 568 | 0x3330 | d7f70f36 | 6a4782d6 | `INPUT_CURSOR_CANCEL_HOLD` | verified (2 hashes) | data (I-107) |
| 569 | 0x3334 | d6c4ecdc | 6b28ddf2 | `INPUT_CURSOR_X` | verified (2 hashes) | data (I-107) |
| 570 | 0x3338 | e4130778 | 54e2b166 | `INPUT_CURSOR_Y` | verified (2 hashes) | data (I-107) |
| 571 | 0x333C | 62800c92 | a0066ce8 | `INPUT_CURSOR_SCROLL_UP` | verified (2 hashes) | data (I-107) |
| 572 | 0x3340 | 8bde7443 | 42938595 | `INPUT_CURSOR_SCROLL_DOWN` | verified (2 hashes) | data (I-107) |
| 573 | 0x3344 | 6aa8a71b | f01427bf | `INPUT_CURSOR_SCROLL_CLICK` | verified (2 hashes) | data (I-107) |
| 574 | 0x3348 | e1b6ed6d | 439f8adc |  | unnamed | data (I-107) |
| 575 | 0x334C | 5484dbdd | 9fe90315 | `INPUT_CURSOR_SCROLL_HOLD` | verified (2 hashes) | data (I-107) |
| 576 | 0x3350 | 11dbbab9 | b2510027 | `INPUT_CURSOR_FORWARD_CLICK` | verified (2 hashes) | data (I-107) |
| 577 | 0x3354 | 9805d715 | 661ea8d5 |  | unnamed | data (I-107) |
| 578 | 0x3358 | 7630c9a1 | 6a7a4ae5 | `INPUT_CURSOR_FORWARD_HOLD` | verified (2 hashes) | data (I-107) |
| 579 | 0x335C | 9af38793 | 76711c34 | `INPUT_CURSOR_BACKWARD_CLICK` | verified (2 hashes) | data (I-107) |
| 580 | 0x3360 | a14ba1fc | 3f298e4b |  | unnamed | data (I-107) |
| 581 | 0x3364 | 01aa9fa1 | fb62ff22 | `INPUT_CURSOR_BACKWARD_HOLD` | verified (2 hashes) | data (I-107) |
| 582 | 0x3368 | 7bf65ac8 | 2ea84805 | `INPUT_ENTER_CHEAT_CODE` | verified (2 hashes) | data (I-107) |
| 583 | 0x336C | 9720fcee | 1858e774 | `INPUT_MP_TEXT_CHAT_ALL` | verified (2 hashes) | data (I-107) |
| 584 | 0x3370 | 9098ad9d | ae8e89a1 | `INPUT_MP_TEXT_CHAT_TEAM` | verified (2 hashes) | data (I-107) |
| 585 | 0x3374 | 7098ac73 | 26c66b40 | `INPUT_MP_TEXT_CHAT_FRIENDS` | verified (2 hashes) | data (I-107) |
| 586 | 0x3378 | 8142fa92 | 7f41246a | `INPUT_MP_TEXT_CHAT_CREW` | verified (2 hashes) | data (I-107) |
| 587 | 0x337C | 4bc9dabb | 751ebad0 | `INPUT_PUSH_TO_TALK` | verified (2 hashes) | data (I-107) |
| 588 | 0x3380 | d2928083 | d3862f5d | `INPUT_DROP` | verified (2 hashes) | data (I-107) |
| 589 | 0x3384 | eb2ac491 | c8106e05 | `INPUT_PICKUP_CARRIABLE` | verified (2 hashes) | data (I-107) |
| 590 | 0x3388 | be8593af | b78e118e |  | unnamed | data (I-107) |
| 591 | 0x338C | 7d326951 | 75e8e064 |  | unnamed | data (I-107) |
| 592 | 0x3390 | a1202c7b | 9597c446 |  | unnamed | data (I-107) |
| 593 | 0x3394 | 956c2a0e | 0e14c7ca |  | unnamed | data (I-107) |
| 594 | 0x3398 | 43f2959c | 97416da8 |  | unnamed | data (I-107) |
| 595 | 0x339C | d9c50532 | 37533a0d | `INPUT_HOGTIE` | verified (2 hashes) | data (I-107) |
| 596 | 0x33A0 | 6e9734e8 | cdef58dc |  | unnamed | data (I-107) |
| 597 | 0x33A4 | 295175bf | 9105be74 | `INPUT_CARRIABLE_BREAK_FREE` | verified (2 hashes) | data (I-107) |
| 598 | 0x33A8 | 0522b243 | 9871c8cf | `INPUT_INTERACT_HIT_CARRIABLE` | verified (2 hashes) | data (I-107) |
| 599 | 0x33AC | 41ac83d1 | 72043ae5 | `INPUT_LOOT` | verified (2 hashes) | data (I-107) |
| 600 | 0x33B0 | 399c6619 | 07711f85 |  | unnamed | data (I-107) |
| 601 | 0x33B4 | 27d1c284 | a701dea4 |  | unnamed | data (I-107) |
| 602 | 0x33B8 | c23d7b9e | d11003f5 | `INPUT_LOOT_AMMO` | verified (2 hashes) | data (I-107) |
| 603 | 0x33BC | ff8109d8 | 30b8296d | `INPUT_LOOT_ALIVE_COMPONENT` | verified (2 hashes) | data (I-107) |
| 604 | 0x33C0 | a8e3f467 | 0a83b87c | `INPUT_FEED_INTERACT` | verified (2 hashes) | data (I-107) |
| 605 | 0x33C4 | dff812f9 | 0cab748a | `INPUT_SHOP_BUY` | verified (2 hashes) | data (I-107) |
| 606 | 0x33C8 | 6d1319be | b02096f6 | `INPUT_SHOP_SELL` | verified (2 hashes) | data (I-107) |
| 607 | 0x33CC | ea150e72 | abd03f49 | `INPUT_SHOP_SPECIAL` | verified (2 hashes) | data (I-107) |
| 608 | 0x33D0 | d3ecf82f | e7bace32 | `INPUT_SHOP_BOUNTY` | verified (2 hashes) | data (I-107) |
| 609 | 0x33D4 | 5e723d8c | eca2be1b | `INPUT_SHOP_INSPECT` | verified (2 hashes) | data (I-107) |
| 610 | 0x33D8 | 90fa19ab | edef339f |  | unnamed | data (I-107) |
| 611 | 0x33DC | c1989f95 | f9b3afe5 | `INPUT_QUICK_USE_ITEM` | verified (2 hashes) | data (I-107) |
| 612 | 0x33E0 | 540b2c5c | 24d0cc8f | `INPUT_QUICK_USE_ITEM_ALT` | verified (2 hashes) | data (I-107) |
| 613 | 0x33E4 | 8cf90a9d | 8b704419 | `INPUT_PROMPT_PAGE_NEXT` | verified (2 hashes) | data (I-107) |
| 614 | 0x33E8 | f45318fb | c429f275 |  | unnamed | data (I-107) |
| 615 | 0x33EC | e7f89c38 | e1a5cfc1 |  | unnamed | data (I-107) |
| 616 | 0x33F0 | 16661ad0 | b5e3f9b1 |  | unnamed | data (I-107) |
| 617 | 0x33F4 | 253db87f | 832c9443 |  | unnamed | data (I-107) |
| 618 | 0x33F8 | ec93548e | b625f96c |  | unnamed | data (I-107) |
| 619 | 0x33FC | 9ac130eb | 5bf5450c |  | unnamed | data (I-107) |
| 620 | 0x3400 | c10e180a | 16a88e9e |  | unnamed | data (I-107) |
| 621 | 0x3404 | cf4b3484 | 00f6633a |  | unnamed | data (I-107) |
| 622 | 0x3408 | 1661fab0 | 8f5d1a5e |  | unnamed | data (I-107) |
| 623 | 0x340C | 96e87bbf | c11bfddb |  | unnamed | data (I-107) |
| 624 | 0x3410 | 0ff17f1d | 5cf17c57 |  | unnamed | data (I-107) |
| 625 | 0x3414 | 398ed257 | 2dd79e24 |  | unnamed | data (I-107) |
| 626 | 0x3418 | 0b71d439 | 36e5124e |  | unnamed | data (I-107) |
| 627 | 0x341C | 19ca70ea | 4908b695 |  | unnamed | data (I-107) |
| 628 | 0x3420 | e3b30955 | 350f27d2 |  | unnamed | data (I-107) |
| 629 | 0x3424 | bdff3dea | 71149fdc |  | unnamed | data (I-107) |
| 630 | 0x3428 | 2545b0de | c4ae114c |  | unnamed | data (I-107) |
| 631 | 0x342C | d43d0ece | 7e580441 |  | unnamed | data (I-107) |
| 632 | 0x3430 | eab68397 | 728670fe |  | unnamed | data (I-107) |
| 633 | 0x3434 | 675b7ce3 | 4444947b |  | unnamed | data (I-107) |
| 634 | 0x3438 | 9c68ce34 | 46edd099 | `INPUT_MULTIPLAYER_INFO_PLAYERS` | verified (2 hashes) | data (I-107) |
| 635 | 0x343C | 18987353 | ff1c3bb9 | `INPUT_MULTIPLAYER_DEAD_RESPAWN` | verified (2 hashes) | data (I-107) |
| 636 | 0x3440 | b4f298ba | 8e941148 |  | unnamed | data (I-107) |
| 637 | 0x3444 | 014ca044 | 34012900 | `INPUT_MULTIPLAYER_RACE_RESPAWN` | verified (2 hashes) | data (I-107) |
| 638 | 0x3448 | 5184d4de | b5862b98 |  | unnamed | data (I-107) |
| 639 | 0x344C | a917d24b | 40a01a2b | `INPUT_MULTIPLAYER_LEADERBOARD_SCROLL_UD` | verified (2 hashes) | data (I-107) |
| 640 | 0x3450 | 84b63514 | b4b42a10 |  | unnamed | data (I-107) |
| 641 | 0x3454 | f3b879f1 | 1772aa75 |  | unnamed | data (I-107) |
| 642 | 0x3458 | 53391c87 | ae098f53 |  | unnamed | data (I-107) |
| 643 | 0x345C | efd855c7 | bc372bae |  | unnamed | data (I-107) |
| 644 | 0x3460 | 00c27653 | 696865b2 |  | unnamed | data (I-107) |
| 645 | 0x3464 | cf0b92e6 | 3aa20826 |  | unnamed | data (I-107) |
| 646 | 0x3468 | 52be9169 | 1496c410 |  | unnamed | data (I-107) |
| 647 | 0x346C | 7851fb31 | 7c5d6e7c |  | unnamed | data (I-107) |
| 648 | 0x3470 | 1007c9c5 | 05d516a5 | `INPUT_CATCH` | verified (2 hashes) | data (I-107) |
| 649 | 0x3474 | 0a59034e | e9515558 | `INPUT_CATCH_HOLD` | verified (2 hashes) | data (I-107) |
| 650 | 0x3478 | e9094ba0 | c95bcd80 |  | unnamed | data (I-107) |
| 651 | 0x347C | cc3e622d | 0e93e4f6 |  | unnamed | data (I-107) |
| 652 | 0x3480 | b40a9bdb | 32170acb | `INPUT_MINIGAME_FISHING_RESET_CAST` | verified (2 hashes) | data (I-107) |
| 653 | 0x3484 | f14fd435 | ecbcd6ce |  | unnamed | data (I-107) |
| 654 | 0x3488 | 52c5c34a | c609d130 |  | unnamed | data (I-107) |
| 655 | 0x348C | a1cd103a | aa999e3a | `INPUT_MINIGAME_FISHING_HOOK` | verified (2 hashes) | data (I-107) |
| 656 | 0x3490 | 69b10623 | b82f3a96 |  | unnamed | data (I-107) |
| 657 | 0x3494 | 09bf4645 | 06dcd7f0 |  | unnamed | data (I-107) |
| 658 | 0x3498 | 4fd4e558 | 7eff64dd |  | unnamed | data (I-107) |
| 659 | 0x349C | 95f2f193 | 6d8fc1fe |  | unnamed | data (I-107) |
| 660 | 0x34A0 | 64d04418 | b5217f70 |  | unnamed | data (I-107) |
| 661 | 0x34A4 | 0d4c3aba | a7a0c141 |  | unnamed | data (I-107) |
| 662 | 0x34A8 | 05074a9b | 4222a797 |  | unnamed | data (I-107) |
| 663 | 0x34AC | 25f525cd | 5273f949 | `INPUT_MINIGAME_FISHING_QUICK_EQUIP` | verified (2 hashes) | data (I-107) |
| 664 | 0x34B0 | 2fa915f5 | 2386761b |  | unnamed | data (I-107) |
| 665 | 0x34B4 | d7af56a0 | a6b0aed0 |  | unnamed | data (I-107) |
| 666 | 0x34B8 | 49c73cb2 | fd2ab6b7 |  | unnamed | data (I-107) |
| 667 | 0x34BC | a303f462 | 68ac3560 |  | unnamed | data (I-107) |
| 668 | 0x34C0 | 33b2a8cc | fb191c9d |  | unnamed | data (I-107) |
| 669 | 0x34C4 | e66974e6 | c4682071 |  | unnamed | data (I-107) |
| 670 | 0x34C8 | 79767699 | 8faaf931 | `INPUT_FEED_MESSAGE_ACCEPT` | verified (2 hashes) | data (I-107) |
| 671 | 0x34CC | e7d49e21 | b9419294 | `INPUT_FEED_MESSAGE_BACK` | verified (2 hashes) | data (I-107) |
| 672 | 0x34D0 | ffd753fb | 124e2708 | `INPUT_FEED_MESSAGE_X` | verified (2 hashes) | data (I-107) |
| 673 | 0x34D4 | 15147e75 | 6c7adb60 | `INPUT_FEED_MESSAGE_Y` | verified (2 hashes) | data (I-107) |
| 674 | 0x34D8 | fa29aeaf | 7f344576 | `INPUT_FEED_MESSAGE_START` | verified (2 hashes) | data (I-107) |
| 675 | 0x34DC | 8aaa0ad4 | 4f9a7e29 | `INPUT_PC_FREE_LOOK` | verified (2 hashes) | data (I-107) |
| 676 | 0x34E0 | 3e89055a | f8a142a9 |  | unnamed | data (I-107) |
| 677 | 0x34E4 | f2bb78bb | 850ff359 |  | unnamed | data (I-107) |
| 678 | 0x34E8 | 4dadd5c3 | 999a6096 |  | unnamed | data (I-107) |
| 679 | 0x34EC | 71d60860 | d0d1395d |  | unnamed | data (I-107) |
| 680 | 0x34F0 | f4d1b1f8 | 6b8ef482 |  | unnamed | data (I-107) |
| 681 | 0x34F4 | 841ef93b | 4666efce |  | unnamed | data (I-107) |
| 682 | 0x34F8 | 11263883 | fd3e90fb |  | unnamed | data (I-107) |
| 683 | 0x34FC | a9f2f468 | b0d8b4a3 |  | unnamed | data (I-107) |
| 684 | 0x3500 | 37d1e1cc | 8ad9ca2a |  | unnamed | data (I-107) |
| 685 | 0x3504 | 2d184891 | c79ce6d8 |  | unnamed | data (I-107) |
| 686 | 0x3508 | dd4d5a04 | e370224b |  | unnamed | data (I-107) |
| 687 | 0x350C | b2336a91 | 41d0e94b |  | unnamed | data (I-107) |
| 688 | 0x3510 | 60d39471 | ffee8b17 |  | unnamed | data (I-107) |
| 689 | 0x3514 | 0d1cac3e | e3237dee |  | unnamed | data (I-107) |
| 690 | 0x3518 | ce432e49 | 3719f8ef |  | unnamed | data (I-107) |
| 691 | 0x351C | d2c95f49 | dc86fe69 |  | unnamed | data (I-107) |
| 692 | 0x3520 | 7e29e406 | 186e7b56 |  | unnamed | data (I-107) |
| 693 | 0x3524 | b3faec5a | 8a89b5a0 |  | unnamed | data (I-107) |
| 694 | 0x3528 | 47496305 | 3cc779ec |  | unnamed | data (I-107) |
| 695 | 0x352C | 28ca46bf | fbc0410d |  | unnamed | data (I-107) |
| 696 | 0x3530 | c231bb0f | 279261f5 |  | unnamed | data (I-107) |
| 697 | 0x3534 | 1f8eef84 | 769f5c6f | `INPUT_SCRIPT_LEFT_AXIS_X` | verified (2 hashes) | data (I-107) |
| 698 | 0x3538 | 5418d8ab | 8485f83c | `INPUT_SCRIPT_LEFT_AXIS_Y` | verified (2 hashes) | data (I-107) |
| 699 | 0x353C | a6b769e9 | 3368f112 | `INPUT_SCRIPT_RIGHT_AXIS_X` | verified (2 hashes) | data (I-107) |
| 700 | 0x3540 | 27a5ebc0 | 26b157bf | `INPUT_SCRIPT_RIGHT_AXIS_Y` | verified (2 hashes) | data (I-107) |
| 701 | 0x3544 | 771d6e13 | 181702e1 | `INPUT_SCRIPT_RUP` | verified (2 hashes) | data (I-107) |
| 702 | 0x3548 | 37933367 | 380868ff | `INPUT_SCRIPT_RDOWN` | verified (2 hashes) | data (I-107) |
| 703 | 0x354C | a4db0458 | f2ab307c | `INPUT_SCRIPT_RLEFT` | verified (2 hashes) | data (I-107) |
| 704 | 0x3550 | 22a3b800 | 143094ce | `INPUT_SCRIPT_RRIGHT` | verified (2 hashes) | data (I-107) |
| 705 | 0x3554 | e624c062 | dea1f41d | `INPUT_SCRIPT_LB` | verified (2 hashes) | data (I-107) |
| 706 | 0x3558 | 91e9231c | 9fae7cf3 | `INPUT_SCRIPT_RB` | verified (2 hashes) | data (I-107) |
| 707 | 0x355C | 2b314a1e | e18a79da | `INPUT_SCRIPT_LT` | verified (2 hashes) | data (I-107) |
| 708 | 0x3560 | 26e9cd17 | c642ca27 | `INPUT_SCRIPT_RT` | verified (2 hashes) | data (I-107) |
| 709 | 0x3564 | aaddc975 | cec85456 | `INPUT_SCRIPT_LS` | verified (2 hashes) | data (I-107) |
| 710 | 0x3568 | d04e9fe2 | fd0837b1 | `INPUT_SCRIPT_RS` | verified (2 hashes) | data (I-107) |
| 711 | 0x356C | 0dc15add | 97d2628c | `INPUT_SCRIPT_PAD_UP` | verified (2 hashes) | data (I-107) |
| 712 | 0x3570 | b1da5574 | 990ce3d9 | `INPUT_SCRIPT_PAD_DOWN` | verified (2 hashes) | data (I-107) |
| 713 | 0x3574 | 1af81d9e | eca6a565 | `INPUT_SCRIPT_PAD_LEFT` | verified (2 hashes) | data (I-107) |
| 714 | 0x3578 | 82a9b758 | 68a953eb | `INPUT_SCRIPT_PAD_RIGHT` | verified (2 hashes) | data (I-107) |
| 715 | 0x357C | c8722109 | e3074129 | `INPUT_SCRIPT_SELECT` | verified (2 hashes) | data (I-107) |
| 716 | 0x3580 | aeb4b1de | 668e82c0 | `INPUT_SCRIPTED_FLY_UD` | verified (2 hashes) | data (I-107) |
| 717 | 0x3584 | f1111e4a | e462f487 | `INPUT_SCRIPTED_FLY_LR` | verified (2 hashes) | data (I-107) |
| 718 | 0x3588 | 639b9fc9 | bad74936 | `INPUT_SCRIPTED_FLY_ZUP` | verified (2 hashes) | data (I-107) |
| 719 | 0x358C | 9c5e030c | 1596ffca | `INPUT_SCRIPTED_FLY_ZDOWN` | verified (2 hashes) | data (I-107) |
| 720 | 0x3590 | 35fe20e3 | 266acfed |  | unnamed | data (I-107) |
| 721 | 0x3594 | 6951805b | f43476bc |  | unnamed | data (I-107) |
| 722 | 0x3598 | 3c99ca5c | 34073afc |  | unnamed | data (I-107) |
| 723 | 0x359C | 23b3bdba | df01d475 |  | unnamed | data (I-107) |
| 724 | 0x35A0 | 1a0d4342 | a709f935 | `INPUT_DIVE_ASCEND` | verified (2 hashes) | data (I-107) |
| 725 | 0x35A4 | 2f342465 | 1a3c6263 | `INPUT_DANCE` | verified (2 hashes) | data (I-107) |
| 726 | 0x35A8 | 1533935d | c81e393e | `INPUT_DANCE_STRAFE` | verified (2 hashes) | data (I-107) |
| 727 | 0x35AC | c1b5a276 | 9db0c3b8 | `INPUT_DANCE_LOCK_STATE` | verified (2 hashes) | data (I-107) |
| 728 | 0x35B0 | d4506299 | d7a64c32 |  | unnamed | data (I-107) |
| 729 | 0x35B4 | 207c4592 | 47105da8 |  | unnamed | data (I-107) |
| 730 | 0x35B8 | b4e49505 | 4dcd9f6e |  | unnamed | data (I-107) |
| 731 | 0x35BC | c708394c | 1e474062 |  | unnamed | data (I-107) |
| 732 | 0x35C0 | cbcf42da | 5e04bfe4 |  | unnamed | data (I-107) |
| 733 | 0x35C4 | e98d7e56 | 2e1c6014 |  | unnamed | data (I-107) |
| 734 | 0x35C8 | 702c0b91 | 787274bf |  | unnamed | data (I-107) |
| 735 | 0x35CC | fec1f0c6 | d904cd59 |  | unnamed | data (I-107) |
| 736 | 0x35D0 | 760be640 | 3cd20e52 |  | unnamed | data (I-107) |
| 737 | 0x35D4 | 5422a26e | ca0ca875 |  | unnamed | data (I-107) |
| 738 | 0x35D8 | e0d4b4ec | 41741e2a |  | unnamed | data (I-107) |
| 739 | 0x35DC | 4a0a61b0 | c6b09fe1 | `INPUT_HUD_SHOW_CONTROLS` | verified (2 hashes) | data (I-107) |
| 740 | 0x35E0 | 64e3d093 | 06aff6c6 |  | unnamed | data (I-107) |
| 741 | 0x35E4 | 685697d7 | 31df71c7 |  | unnamed | data (I-107) |
| 742 | 0x35E8 | 208e9128 | 3cbf361c |  | unnamed | data (I-107) |
| 743 | 0x35EC | 16746b2c | 16efa1cd |  | unnamed | data (I-107) |
| 744 | 0x35F0 | 296afcea | 21051979 | `INPUT_MINIGAME_LEFT_ACTION` | verified (2 hashes) | data (I-107) |
| 745 | 0x35F4 | d08eaf2e | 2c3f947a | `INPUT_MINIGAME_RIGHT_ACTION` | verified (2 hashes) | data (I-107) |
| 746 | 0x35F8 | 39112e5d | 4773d447 |  | unnamed | data (I-107) |
| 747 | 0x35FC | 13f461bb | 8c0d2e95 |  | unnamed | data (I-107) |
| 748 | 0x3600 | 61490738 | f1d30f94 |  | unnamed | data (I-107) |
| 749 | 0x3604 | 1cec45da | 3d83fc5f |  | unnamed | data (I-107) |
| 750 | 0x3608 | 17da4117 | 3a60d71e |  | unnamed | data (I-107) |
| 751 | 0x360C | 8eae0b66 | ffa224cc |  | unnamed | data (I-107) |
| 752 | 0x3610 | d0d80fbd | ed678057 |  | unnamed | data (I-107) |
| 753 | 0x3614 | 1ab24365 | 787eaa7f |  | unnamed | data (I-107) |
| 754 | 0x3618 | 096672b2 | be5e33fa |  | unnamed | data (I-107) |
| 755 | 0x361C | 0722e90e | 010d9920 |  | unnamed | data (I-107) |
| 756 | 0x3620 | c02d8eb5 | b097f7bf |  | unnamed | data (I-107) |
| 757 | 0x3624 | 0541fa94 | 09304dfb |  | unnamed | data (I-107) |
| 758 | 0x3628 | b2915fe0 | d223be2b | `INPUT_MINIGAME_MOVE_LR` | verified (2 hashes) | data (I-107) |
| 759 | 0x362C | 597c337f | 07361f3e | `INPUT_MINIGAME_MOVE_UD` | verified (2 hashes) | data (I-107) |
| 760 | 0x3630 | 83a3cd53 | 401620c1 |  | unnamed | data (I-107) |
| 761 | 0x3634 | 72e56985 | 0e1c47e2 |  | unnamed | data (I-107) |
| 762 | 0x3638 | 378d778f | e011317a |  | unnamed | data (I-107) |
| 763 | 0x363C | b3781bbe | 6eee502d |  | unnamed | data (I-107) |
| 764 | 0x3640 | 1bc42a84 | 6cf4f711 |  | unnamed | data (I-107) |
| 765 | 0x3644 | a1fdbcc0 | 941e4c92 | `INPUT_VEHICLE_RESET` | verified (2 hashes) | data (I-107) |
| 766 | 0x3648 | 4f754720 | b1a0a60e |  | unnamed | data (I-107) |
| 767 | 0x364C | b2f45b72 | b0fc1304 |  | unnamed | data (I-107) |
| 768 | 0x3650 | 0a44dca3 | 0b21041d | `INPUT_MINIGAME_POOL_SHOOT_UD` | verified (2 hashes) | data (I-107) |
| 769 | 0x3654 | 5737d14a | ba99fd51 |  | unnamed | data (I-107) |
| 770 | 0x3658 | eafad9ba | c09f9a3f |  | unnamed | data (I-107) |
| 771 | 0x365C | bc588e2d | 2379e350 |  | unnamed | data (I-107) |
| 772 | 0x3660 | 4ae7569e | 4d793a1f |  | unnamed | data (I-107) |
| 773 | 0x3664 | c3f35f77 | f1d511a2 |  | unnamed | data (I-107) |
| 774 | 0x3668 | d234fbfa | ff222c3c |  | unnamed | data (I-107) |
| 775 | 0x366C | 7bf44e8b | 91bd5bbd | `INPUT_HUD_QUICK_SELECT_NEXT_WHEEL` | verified (2 hashes) | data (I-107) |
| 776 | 0x3670 | 1dfc62af | 748cf234 | `INPUT_HUD_QUICK_SELECT_NEXT_ITEM` | verified (2 hashes) | data (I-107) |
| 777 | 0x3674 | 038ac8cf | 73a15619 | `INPUT_HUD_QUICK_SELECT_PREV_ITEM` | verified (2 hashes) | data (I-107) |
| 778 | 0x3678 | 2401939b | f575e67a | `INPUT_HUD_QUICK_SELECT_QUICK_USE_PRIMARY` | verified (2 hashes) | data (I-107) |
| 779 | 0x367C | e356f3e4 | fe199f35 | `INPUT_HUD_QUICK_SELECT_QUICK_USE_SECONDARY` | verified (2 hashes) | data (I-107) |
| 780 | 0x3680 | ca856cec | ca6604e4 | `INPUT_HUD_QUICK_SELECT_QUICK_USE_RDOWN` | verified (2 hashes) | data (I-107) |
| 781 | 0x3684 | 0907dc75 | 7307ff00 | `INPUT_HUD_QUICK_SELECT_QUICK_USE_RRIGHT` | verified (2 hashes) | data (I-107) |
| 782 | 0x3688 | 9b995ae2 | 8363a542 |  | unnamed | data (I-107) |
| 783 | 0x368C | a5ec10d8 | d9ef5992 |  | unnamed | data (I-107) |
| 784 | 0x3690 | ea422238 | 73c198f7 |  | unnamed | data (I-107) |
| 785 | 0x3694 | 2c66ca1f | 11cbca75 |  | unnamed | data (I-107) |
| 786 | 0x3698 | 3e3510f9 | 76068df0 |  | unnamed | data (I-107) |
| 787 | 0x369C | 9352939d | e0597a60 |  | unnamed | data (I-107) |
| 788 | 0x36A0 | ff9d2e42 | 2eaa67c6 |  | unnamed | data (I-107) |
| 789 | 0x36A4 | 148f6fd6 | 54f1a36f |  | unnamed | data (I-107) |
| 790 | 0x36A8 | a3c6d24e | c6ca62f3 |  | unnamed | data (I-107) |
| 791 | 0x36AC | 532dc05e | 12ea2276 |  | unnamed | data (I-107) |
| 792 | 0x36B0 | 619669d1 | 6cee176d |  | unnamed | data (I-107) |
| 793 | 0x36B4 | 7043ca3e | 3a4fa3c0 |  | unnamed | data (I-107) |
| 794 | 0x36B8 | 2ceb131b | e6c4d64c |  | unnamed | data (I-107) |
| 795 | 0x36BC | 69cf4b1f | 5f7166eb |  | unnamed | data (I-107) |
| 796 | 0x36C0 | 7e8db55c | 442c73ce |  | unnamed | data (I-107) |
| 797 | 0x36C4 | aabdb7de | c4ce956e | `INPUT_MINIGAME_ACTION` | verified (2 hashes) | data (I-107) |
| 798 | 0x36C8 | e5840c9c | c26fb9ce |  | unnamed | data (I-107) |
| 799 | 0x36CC | cb73efb9 | efef9fab |  | unnamed | data (I-107) |
| 800 | 0x36D0 | 57260f88 | b5d27dc4 |  | unnamed | data (I-107) |
| 801 | 0x36D4 | bc0ca4da | a8d49560 |  | unnamed | data (I-107) |
| 802 | 0x36D8 | b0141808 | ab75476d |  | unnamed | data (I-107) |
| 803 | 0x36DC | 1c698089 | b7fcfb7f | `INPUT_GAME_MENU_LEFT_ALT` | verified (2 hashes) | data (I-107) |
| 804 | 0x36E0 | 8e0362ed | 7175643a | `INPUT_GAME_MENU_RIGHT_ALT` | verified (2 hashes) | data (I-107) |
| 805 | 0x36E4 | 5641487b | bf7da932 | `INPUT_GAME_MENU_UP_ALT` | verified (2 hashes) | data (I-107) |
| 806 | 0x36E8 | 29502fe5 | 93eebb0e | `INPUT_GAME_MENU_DOWN_ALT` | verified (2 hashes) | data (I-107) |
| 807 | 0x36EC | 81d9d978 | 205108cf |  | unnamed | data (I-107) |
| 808 | 0x36F0 | 9d7e7661 | 43bf65bd |  | unnamed | data (I-107) |
| 809 | 0x36F4 | 1cfae93b | 96bf7d46 |  | unnamed | data (I-107) |
| 810 | 0x36F8 | 09f2184e | fa3b05f5 | `INPUT_MINIGAME_ARCADE_PAUSE` | verified (2 hashes) | data (I-107) |
| 811 | 0x36FC | cd5e4ff4 | 17643229 | `INPUT_VEH_RADIO_ON_OFF` | verified (2 hashes) | data (I-107) |
| 812 | 0x3700 | a5904329 | 603f9b0c |  | unnamed | data (I-107) |
| 813 | 0x3704 | 5b52aeaf | 91f77e7b |  | unnamed | data (I-107) |
| 814 | 0x3708 | 39ce21f8 | 8b77f257 |  | unnamed | data (I-107) |
| 815 | 0x370C | 4b91c57f | 5dad16c2 |  | unnamed | data (I-107) |
| 816 | 0x3710 | 3117b2c4 | 45d277b7 |  | unnamed | data (I-107) |
| 817 | 0x3714 | 51b5b887 | 41c36e41 |  | unnamed | data (I-107) |
| 818 | 0x3718 | a09d7e9b | bcdfd6fc | `INPUT_AMBIENT_INFO_INSPECT` | verified (2 hashes) | data (I-107) |
| 819 | 0x371C | cba22a8f | bd041670 |  | unnamed | data (I-107) |
| 820 | 0x3720 | 914437c7 | 11f39a49 |  | unnamed | data (I-107) |
| 821 | 0x3724 | d1acdf77 | 8289f110 |  | unnamed | data (I-107) |
| 822 | 0x3728 | aea8cf77 | cda0b5cf | `INPUT_FRONTEND_MAP_MOVE_UD` | verified (2 hashes) | data (I-107) |
| 823 | 0x372C | 6140af6c | 85b089e0 | `INPUT_FRONTEND_MAP_MOVE_LR` | verified (2 hashes) | data (I-107) |
| 824 | 0x3730 | 2a0d44d3 | 58103898 | `INPUT_HUD_QUICK_SELECT_TOGGLE_STATS_ALT` | verified (2 hashes) | data (I-107) |
| 825 | 0x3734 | 04f86f46 | 41d7beea |  | unnamed | data (I-107) |
| 826 | 0x3738 | 034f3142 | d6eb4f18 |  | unnamed | data (I-107) |
| 827 | 0x373C | 663c539b | 49f2a0f9 | `INPUT_HUD_QUICK_SELECT_AUDIO_VOLUME_CYCLE` | verified (2 hashes) | data (I-107) |
| 828 | 0x3740 | b8cf12de | 5dee2381 | `INPUT_HUD_QUICK_SELECT_AUDIO_SELECTION_PREV` | verified (2 hashes) | data (I-107) |
| 829 | 0x3744 | 46493f28 | d9089642 | `INPUT_HUD_QUICK_SELECT_AUDIO_SELECTION_NEXT` | verified (2 hashes) | data (I-107) |
| 830 | 0x3748 | a5fd8ec5 | 85f33c08 | `INPUT_RACE_RESPAWN` | verified (2 hashes) | data (I-107) |
| 831 | 0x374C | d6d48982 | fc0ddb40 |  | unnamed | data (I-107) |
| 832 | 0x3750 | 5482c195 | 6b196754 | `INPUT_CONTEXT_ACTION_ALT` | verified (2 hashes) | data (I-107) |
| 833 | 0x3754 | 20a15217 | f6f42888 | `INPUT_LADDER_SLIDE` | verified (2 hashes) | data (I-107) |
| 834 | 0x3758 | 1c69712e | 4e7245b0 |  | unnamed | data (I-107) |
| 835 | 0x375C | 73ae2036 | 94e47a0a |  | unnamed | data (I-107) |
| 836 | 0x3760 | fedbb790 | 5bb51f11 | `INPUT_SHOVE` | verified (2 hashes) | data (I-107) |
| 837 | 0x3764 | f2b5002a | b7f1c7f2 |  | unnamed | data (I-107) |
| 838 | 0x3768 | 085e9ac1 | b193a98d |  | unnamed | data (I-107) |
| 839 | 0x376C | ed3bb0ff | b73d655d |  | unnamed | data (I-107) |
| 840 | 0x3770 | 8ca2e22a | 2f6a42b0 |  | unnamed | data (I-107) |
| 841 | 0x3774 | bba2a415 | 0025eb1c |  | unnamed | data (I-107) |
| 842 | 0x3778 | 69e6224a | a5b95e33 |  | unnamed | data (I-107) |
| 843 | 0x377C | b81a7688 | e026c84e |  | unnamed | data (I-107) |
| 844 | 0x3780 | 654e0f5e | 9e38453e |  | unnamed | data (I-107) |
| 845 | 0x3784 | 23a58864 | acedf83b | `INPUT_ROBBERY_INSPECT` | verified (2 hashes) | data (I-107) |
| 846 | 0x3788 | 514cdf47 | 0bc900dd | `INPUT_ROBBERY_INSPECT_EXIT` | verified (2 hashes) | data (I-107) |
| 847 | 0x378C | 2589efaa | 049e4bf4 | `INPUT_HUD_QUICK_SELECT_AUDIO_TRACK_SKIP` | verified (2 hashes) | data (I-107) |
| 848 | 0x3790 | c0ef1871 | 797a600a | `INPUT_HUD_QUICK_SELECT_AUDIO_TRACK_REVERSE` | verified (2 hashes) | data (I-107) |
| 849 | 0x3794 | 1036a436 | 95ef2ab4 | `INPUT_VEH_INDICATOR_LEFT` | verified (2 hashes) | data (I-107) |
| 850 | 0x3798 | c870b7ed | a9deb12c | `INPUT_VEH_INDICATOR_RIGHT` | verified (2 hashes) | data (I-107) |
| 851 | 0x379C | de54e22b | c72f5a3b | `INPUT_VEH_HEADLIGHT_NEXT` | verified (2 hashes) | data (I-107) |
| 852 | 0x37A0 | b727b129 | ffd9b56e |  | unnamed | data (I-107) |
| 853 | 0x37A4 | e4fba92e | e21b95d2 |  | unnamed | data (I-107) |
| 854 | 0x37A8 | 7358e790 | 8b67dee7 | `INPUT_POI_CYCLE_NEXT` | verified (2 hashes) | data (I-107) |
| 855 | 0x37AC | 088cf0eb | 87be8ea0 | `INPUT_POI_CYCLE_PREV` | verified (2 hashes) | data (I-107) |
| 856 | 0x37B0 | c1d24f92 | 0da25995 |  | unnamed | data (I-107) |
| 857 | 0x37B4 | 8edffb30 | 84a0d8ee | `INPUT_COUNT` | verified (2 hashes) | data (I-107) |
