# Actor stats and damage — synthesis (workstream A)

Static analysis of `game_scarlett_master.exe` (IDB `db5572009a4f`, image base
`0x140000000`). Every claim cites a ledger entry in `mod/findings.md`; the
ledger has the anchors, provenance and falsification tests. Addresses are
unrebased VAs. The C layouts are in `types/actor_stats.h` (checked with
`gcc -fsyntax-only -std=c11 -Wall -Wextra`).

Confidence: **H** high, **M** medium, **L** low/guess.

## 1. From the player to the data

```
CPed* ped    = *(CPed**)0x14AB56E38;              // g_LocalPlayerPed     D-007/F-022 H
u32   handle = *(u32*)(ped + 0x9C);               // idx:17|type:5|gen:10 E-008  H
// shared component (D-004): rec = 0x14ABBF3B0 + 568*((h>>17)&31)
// ped-typed component (D-005): map 0x14ABBEEB8, slot k, requires (h & 0x3E0000) == 0x60000
```

| Thing | Accessor (handle → ptr) | Where the value is | Ref |
|---|---|---|---|
| CDamageComponent (shared 21) | `Entity_GetDamageComponent` `0x144DB7B80` | `+0x20` → health object X | D-008, A-001 |
| Health pool | `Ped_GetHealthPool` `0x14062DBA0` = `*(X+0x68)` | `pool+0x40` current, `pool+0x38` max | A-001, A-002 |
| Health (any entity) | `Entity_GetHealth(e,&cur,&max)` `0x1402BA4E0` | per-type switch | D-008, F-022 |
| Health ratio | `0x1450DBEA0(handle)` | `cur/max`, 1.0 if no component | A-001 |
| Stamina (ped slot 68) | `Ped_GetStaminaComponent` `0x1450DBE50` | pool inline at `+0x18`; current `+0x58`, max `+0x50` | A-003 |
| Script-data flags (ped slot 64) | `Ped_GetScriptDataComponent` `0x144EF6280` | bytes `+0x53/+0xDF` bit 0x10 (infinite stamina, guess) | A-003 |
| Attribute ranks (ped slot 8) | `Ped_GetAttributeComponent` `0x14525F330` | `+0x528` health, `+0x540/+0x548` stamina (meaning open) | A-004 |
| Special ability: focus / deadeye (slot 65) | `Ped_GetSpecialAbilityComponent` `0x14504FD60` | ability objects at `+0x70`, `+0x78`; meter pool inline at object `+0x08` (§4.1) | A-052, A-053 |
| Breath / oxygen (slot 13) | `Ped_GetBreatheComponent` `0x14124C930`, also `0x1450EA6D0` | not decoded | A-004 |
| Player record (slot 51) | `Ped_GetPlayerComponent` `0x144DA6540` | 13,248-byte record | D-012 |
| Stats | `g_StatsMgr` `*(u64*)0x14A922F98`, map at `+8` | XOR-encoded `CStat+0x18` | A-020..A-025 |
| NPC carried cash (slot 32) | `0x144EDA820` | `u16 +0x54` | A-027 |

## 2. The attribute pool (health and stamina)

Health and stamina use one structure (A-001, A-002, **H** for the layout):

| Pool offset | Meaning |
|---|---|
| `+0x04` u32 | segment count |
| `+0x08` ptr | segments, 68 bytes each |
| `+0x10`, `+0x18` | callback context and "current changed" callback |
| `+0x28` | "max changed" callback |
| `+0x34` float | Σ base max (B) |
| `+0x38` float | effective max: Σ `min(D*B, C)` (Σ `D*B` for uncapped segments) |
| `+0x3C` float | Σ cap |
| `+0x40` float | **current** = Σ A |
| `+0x44` u8 | index of the highest non-empty segment |

Each 68-byte segment keeps its numbers as anti-tamper-encoded (value, key) dword
pairs. The current amount A is `t = ror32(seg[+8],18); A = ~rol32(ror32(t ^ seg[+4],16),(t&15)+2)`.
The other decoders are in A-001 and in the header. `seg+0` is a key; the
sorted table `0x14929BB68` maps it to a tier. The plain floats at `+0x34..+0x44`
are only a cache. `AttrPool_Recompute` (`0x1408DC4A0`) rebuilds them from the
segments after every change, so **writing `pool+0x40` directly does not stick.**

Engine calls that keep the encoding, cache and callbacks consistent (A-002, **H**):

| Call | Effect |
|---|---|
| `AttrPool_ApplyDelta(pool, float delta, u32 key=0)` `0x1408DC3E0` (thunk `0x1408DC3D0`) | Negative delta drains from the top segment down; positive fills from the bottom. |
| `AttrPool_SetValue(pool, float value, u32 key)` `0x14186A850` | Zeroes, then fills to `value`. |
| `AttrPool_RefillAll(pool)` `0x14186A7B0` | Every segment back to max. |

Segments behave like stacked layers: damage drains the last one first, and
flag `0x10` makes a segment uncapped. Reading them as "base health" plus
"bonus/overpower" layers is a guess (**L-M**). It fits the
`{buffactivatenum|overpoweractivatenum, Health|stamina|focus}` stats (A-021).

## 3. Health

- **Read:** `Entity_GetHealth` `0x1402BA4E0`. For a ped (type byte `+0x30 == 3`) it
  takes the damage component's reader lock (`+0x2BE`) and returns
  `pool+0x40` / `pool+0x38` (D-008, A-001, **H**).
- **Dead test:** `sub_144E3FA60(X)` is `pool+0x40 <= 0`; `sub_144E3FA30(handle)` wraps
  it. `sub_144DB7B40(handle)` also treats `X+0xA8 == 4` as dead (A-001, **H** for
  the code, **M** that state 4 is "dying/dead").
- **Write:** use `Ped_SetHealth` `0x14191D9B0` or `Ped_ChangeHealth` `0x142B83BC0`,
  which clamp to the tier window; or call the A-002 pool API directly. See §5.
- Health object X is the ped health handler (A-040). It also holds `+0x78`
  (health cap, read by `sub_140387110`) and `+0x84` (a max fraction used when ≥ 0) (**M**).
- Entities without a CDamageComponent get a temporary pool built from model
  data (`sub_1407BC650`) (A-001).

## 4. Stamina

From A-003, **H** unless marked:

- **Value:** `comp+0x58` (`pool+0x40`).
- **Effective max:** `min(comp+0x50, comp+0x8C * comp+0x54)`. Fraction: `sub_1406CFF70`.
- **Change:** `Stamina_Change(comp, float delta, 0)` `0x141971180` applies the pool
  delta, keeps the spent total at `+0x98`, latches "exhausted" at `+0x78`
  (**M**), and fires `player_staminadepleted` (`0xDABAB33F`) for the local player.
- **Update:** `StaminaComponent_Update` `0x142DB10B0` runs once per game-time
  change (`+0x68` is the last `g_fwTimer_Game` ms) and either regenerates or drains.
  - Multipliers come from `sub_144FA1860(h)+0x3C` (or `comp+0xA0`); the rate is doubled when `comp+0xB8` is set.
  - A timed override uses `+0xA8`/`+0xAC`.
  - Regen is blocked by script-data bits `+0x5F/+0xEB & 8`, and drain is skipped when `+0x5D & 0x20`, `+0xE8 & 0x2000` or player-component byte `+0x1008` is set (bit names **L**).
- **Infinite stamina:** `sub_141971320` returns true when `scriptData[+0x53] & 0x10` or
  `[+0xDF] & 0x10`. The pool is then refilled every update (**M** for the name).
- **Fixed costs:** `sub_142DB2440(comp, i)` subtracts `g_PlayerInfoTuning` pair i
  (`0x14A9AD760`, D-012).
- **Scheduling:** the update is a component "system" node. `sub_1440120E0` creates it (task hash
  `0x8B8474C3`, closure `sub_1440121B0` → bucket loops `sub_144012440`/`sub_1440127D0`
  over pool `qword_1499AB208`). It runs in the task-graph world update (L-014),
  but its exact node position is not resolved.

### 4.1 Special abilities: focus vision and deadeye

The slow-motion modes that let the player pick out NPCs are "special abilities"
(A-052..A-059, IDB `7e991f5f66f3`, **H** unless marked). The component keeps two
ability objects and replaces an object when its id changes, so never cache the pointers.

| Id | What it is | Evidence |
|---|---|---|
| 9 | Focus vision, `CPlayerFocusSpecialAbility`; posts `player_focus` | reflected name |
| 2 | Slow-motion target marking with a per-shot meter cost; posts `combat_focus` | event name; that this is "deadeye" is **M** |

`0x142803550` can end focus and hand over to id 2.

| Object offset | Meaning |
|---|---|
| `+0x08` | inline `AttrPool` meter; with `+0xAC & 0x10` slot 0's pool is used instead |
| `+0x60` / `+0x68` | `CSpecialAbilityData*` / i32 id |
| `+0xA8` / `+0xA9` | slot / flags, bit `0x02` = active |
| `+0xAA` / `+0xAB` | encoded infinite flag / its salt |
| `+0xC0` / `+0xC4` | last end reason / seconds left |
| `+0x108` | owner ped |

- **What ends it.** An ability with a duration (`data+0x98 > 0`) runs on the timer.
  One without a duration drains the meter (A-059). Both use end reasons:
  timer expired `0xFB8C0EF9`, meter empty `0xDCECA4A2`.
- **Infinite switch.** `Ped_SetAbilityInfinite(ped, slot, on)` `0x144515150` is the
  function behind a script native (A-054). It stops the drain, the timer, the activation and
  per-shot costs, and the recharge check (A-055). `IsInfinite` `0x14129D310` reads it.
- **Refill.** `Ped_RefillAbilities(ped)` `0x1428302C0` fills both meters (A-056).
- **Not covered.** Releasing the input, death, ragdoll, vehicle and weapon conditions and
  the script disable bits still end the mode. The focus *trail* has its own countdown at
  `+296`. It recovers while focus is active and runs down while it is off (A-057).
- **Slow motion.** The active object's vtable `+0xB8` supplies time-scale slot 3 (Y-009).

## 5. Damage pipeline, armour, proofs, multipliers

**Health handler (A-040, H).** `DamageComp_CreateHandler` `0x14151A180` stores X
at damage component `+0x20`:

| Class | X size | vtable |
|---|---|---|
| ped | 3,376 B | `0x1466E2430` |
| vehicle | 32 B | `0x146679E20` |

Ped handler fields:
- `+0x78` health cap
- `+0x94` damage-over-time multiplier, `+0x9C` its timestamp
- `+0xA8` state (4 = dead)
- `+0xB0`/`+0xB4` min/max health tier (defaults 0 and 6)

Ped handler vtable slots:
- 2: zero health on a condition
- 9: instant kill with 9999999 damage
- 17: refill when below 1e-6
- 20: damage-over-time tick `0x144BB7F60`
- 23: regen tick `0x14597FE90` (A-049)

**Writers (A-041, H)**

| Function | Path |
|---|---|
| `Ped_SetHealth(ped, v, flags)` `0x14191D9B0` | → `PedHealth_SetValueClamped` `0x14191DA10` → `Ped_ClampHealthToTier` `0x1418F7170` → `AttrPool_SetValue` |
| `Ped_ChangeHealth(ped, delta)` `0x142B83BC0` | → `0x144BBD820` → clamp → `AttrPool_ApplyDelta` |
| Refill | `0x142B83C90` |
| Cap to `X+0x78` | `0x142B83B60` |

The tier window `X+0xB0..+0xB4` stops health from crossing a segment boundary.
It produces scripted "can't die yet" floors without any proof flag.

**Chain, weapon hit (A-043, A-044, A-042; M-H)**

```
DamageStage vtable 0x146335BF0
 slot 2 DamageStage_Compute 0x14172B160      setup, range falloff
   └ Damage_Finalize 0x14172B5C0             reject: source check / proof (A-045) / no damage comp / alive-check
       └ Damage_ApplyModifierChain 0x143BA4E60   ~12 multiplier passes on calc+0x70 (A-044)
 slot 3 DamageStage_ApplyHealth 0x14161DA80
   └ sub_14161DAD0 → DamageResp_Process 0x1426D22A0
       loss = Ped_ComputeHealthLoss 0x1418F70E0 = cur − Clamp(cur − max(0, dmg − reduction))
       fatal if the remainder leaves all valid segments → hitRec+8 |= 4
       otherwise knock-down (0x10) / injured (0x20, raises min tier) checks
       └ DamageResp_ApplyHealth 0x14191D850 → damage tracking → Ped_SetHealth
 post pass sub_141401460 → sub_1426D9FC0 → "player_healthhit" 0x078DD526 (when ev+1396 ≤ 0)
```

Non-weapon damage takes a separate entry point:
`Ped_ApplyScriptedDamage(victim, weapon, amount, inflictor)` `0x144696C20` →
`DamageEvent_Dispatch(&dmg, 0x4200, 1)` `0x141AC9120`. That covers script damage,
damage-over-time and the generic case, and feeds the same event pipeline
(A-047). Fall, vehicle-collision and explosion sources were not separated
statically. Flags `0x10000000` and `0x400000` are candidates.

**Multipliers (A-044, M).** These are applied to `calc+0x70`, in order:
1. Weapon-side scales: player-vs-player, victim-is-player and attacker-is-player variants, plus weapon-info floats `+172..+184`.
2. Attacker ped-extension tunables `ext+8/+12/+16` and the per-damage-type table (only with flag 8).
3. The global float table `unk_149299678`, selected by flag bits.
4. An explicit multiplier argument.
5. ×4 for flag `0x10`, ×2 for flag `0x40000`. Probably headshot or critical zone (L).
6. Per-weapon callbacks.
7. The victim attribute modifier at `attr+0x5B8` (A-005 mechanism).
8. Final pass `0x143BA5D00`. Scaling `*dmg` here is the simplest global damage mod.

The link from these tables to `CPlayerInfo__Tunables` (`0x146CACD98`) and
weapon `HeadShotDamageModifier*` (`0x146AFF308`) is not proven.

**Proofs (A-045, M-H).** `Ped_IsProofAgainstDamageType(h, type)` `0x140FAFFE0`
returns `|*(float*)(*(pedExt+272) + 228 + 12*type)| < 1e-6`.
- `pedExt` = `sub_144EDA820(h)`, ped slot 32 (CPedGameplayComponent per D-005).
- There are 19 damage types; types above 18 read as 1.0.
- The type comes from `weaponInfo+16→+28`, or 2 when event flag 2 is set.
- Zeroing an entry proofs against that type, and the same table also scales the damage. Mapping type ids to names (bullet, fire, …) is open.

**Invincibility (A-046, M).** A ped is invincible when damage component byte
`+0x2B0` has bit 0 and bits 1–2 set (`dc[0x2B0] |= 7`). Both
`Ped_CanAcceptDamageEvent` `0x140541530` and `Entity_CanAcceptDamageEvent`
`0x140540620` reject such events.
- Event flag `ev+6164 & 0x100` bypasses the check (forced damage).
- Events with amounts between 0 and 0.001 are rejected.
- The bits are set from model flags at archetype init (`0x141372130`). No script setter was found.
- The slot-9 instant kill may not respect the flag.

**Death (A-042, A-048).**
- `DamageResp_Process` makes the death decision.
- Dead means health ≤ 0 (`sub_144E3FA60`). Segment drains snap values below 1e-4 to 0. The refill and event paths use 1e-6.
- Weapon hash `0x4C9F3E66` forces a minimum loss of 5.

**Armour (A-050, L-M): unresolved.** No "armour"/"armor" string survives in
the binary. There are three candidates:
- portion 2 of the event at `ev+1396`, summed with `ev+1392` by slot 3;
- an absorb buffer at `v72+3168/+3172` inside `DamageResp_Process`;
- upper tiers of the health pool itself, since damage drains the top segment first (A-002).

`CPickupRewardArmour` (refl stub `0x146B13BD0`, int `Armour` at +16) exists.
Its `vfn[2]` is the place to trace next, in the same way A-027 traced the money
pickup.

**Segment regen (A-048, A-049).** `HealthSeg_TickRegen` `0x143025E70` adds
`rate(+0x24/+0x28) × mult(+0x2C/+0x30) × dt` per segment. The ped handler's
slot 23 writes that multiplier, and slot 20 applies damage-over-time through
`Ped_ApplyScriptedDamage`.

IDB naming note: the damage fork renamed `0x1408DC880`/`0x1408DC730` to
`HealthSeg_SubtractCurrent`/`HealthSeg_AddCurrent` after A-002 had named them
`AttrSeg_Drain`/`AttrSeg_Fill`. Both names refer to the same generic segment
workers, which stamina uses too.

## 6. Survival needs

There is no hunger or thirst system in this build, as far as static evidence
goes (A-004, **M-H**).

- No string or cracked hash for hunger, thirst, starvation, dehydration or
  nutrition appears in code, from a probe over the 52k harvested code hashes.
- The HUD "cores" are health, stamina, deadeye and oxygen (`HudCore_IsActiveByHash`
  `0x1409E2FB0`).
- Eating and drinking exist as actions (`eating`, `drink`, `food` hashes;
  `CTaskEat__Tunables`).
- A fitness layer exists as progression stats: `HealthMax`, `StaminaMax`, `Muscle`,
  `CardIo`, `Weight` and `focus` are qualifiers of `rank`/`Points`/`CurrentLevel`
  stats (A-021), plus a phone fitness app with a nutrition item.

## 7. Player stats and money

- **Manager:** `g_StatsMgr = *(u64*)0x14A922F98` (vtable `0x1463F1B30`), live from
  init level 2 to shutdown level 1 (A-020, **H**).
- **Key:** `{u32 joaat(stat), u32 qualifier, u32 context}`. Five placeholder contexts
  (`CurrentCharacter`, `CurrentMission`, `Disabled` and two unnamed ones) are
  replaced at lookup from `map+100..+116` (A-021, **H** for the layout).
- **Map:** `g_StatsMgr+8` is a SwissTable. `+0x10` is the group count, `+0x18` the
  groups (400 B: 16 control bytes plus 16 × 24-byte slots `{key, pad, CStat*}`)
  (A-022, **H**).
- **Value:** `CStat+0x18`, XOR'd with its own address. Int: `^ (u32)A`; float:
  `^ ((u32)A & ~7)`; 8-byte: `^ A` (A-023, **H**).
- **Read:** `StatMap_GetInt(map,&key)` `0x140CA3740` and `GetFloat` `0x140AFFA10`;
  the other types are in A-024. Pass a copy of the key, because the getter
  rewrites `key[2]`.
- **Write:**
  - `StatMgr_SetData(mgr,&key,&val,size,flags)` `0x145389480`;
  - typed setters, e.g. float `0x1406FE3D0`;
  - increment `Stat_Increment(&key, amount)` `0x141795010`, which saturates and covers every context.

  These keep events, the change ring and the save dirty-set consistent
  (A-025, **H**).
- **Save:** `CBaseStatsSaveStructure` holds per-type arrays of `{key, value}` (A-026).
- **Money (A-027):**
  - No wallet stat exists; money stats are lifetime counters.
  - Player cash pickups and loot become an inventory transaction on item hash `0x64C35A35` (name unknown, **M**).
  - NPC carried cash is `u16` at CPedGameplayComponent (slot 32) `+0x54` (**H**).
  - Reading the player's balance from inventory is open.

## 8. Frame order (what is known)

1. The game timer advances (`g_fwTimer_Game` `0x14ABBEF40`, L-011).
2. The world task graph runs (L-008/L-014/L-015). The stamina system node
   (`0x8B8474C3`) runs from it, and so do the other component systems. The
   per-ped health handler ticks (slot 20 damage-over-time, slot 23 regen; A-049)
   are per-frame hooks. Their driver was not located.
3. Damage events are processed through their stage objects (A-043). Under
   `byte_14A9B1204 == 1` they are deferred to job queues 4/6 via
   `sub_1402E5B80` (A-047). The ordering relative to the stamina system node is unknown.
4. The HUD datamodel task `sub_140386B20` (task hash `0xADE1233C`, created in
   `sub_140148D10`) reads the player's health pool and stamina for the HUD
   (A-004) when `g_LocalPlayerPed` is set.

The exact placement of `sub_140148D10`'s graph relative to CGame_Update (L-005)
was not resolved.

## 9. Mod recipes

```c
CPed *p = *(CPed **)(base + 0x0AB56E38);            // RVA of 0x14AB56E38; base = runtime image base
uint32_t h = *(uint32_t *)((char *)p + 0x9C);
// health
AttrPool *hp = Ped_GetHealthPool(h);                  // 0x14062DBA0
float cur = hp->cur, max = hp->max;
Ped_SetHealth(p, max, 0);                             // 0x14191D9B0: clamps to tier window
// god mode: dc[0x2B0] |= 7 (A-046), or zero the 19 floats at *(pedExt+272)+228 (A-045)
// global damage scale: hook Damage_ApplyModifierChain 0x143BA4E60 / final pass 0x143BA5D00
// stamina
CPedStaminaComponent *st = Ped_GetStaminaComponent(h); // 0x1450DBE50
Stamina_Change(st, +100.0f, 0);                         // 0x141971180
// endless focus/deadeye: both slots, again whenever the game replaces an ability object (A-054)
Ped_SetAbilityInfinite(p, 0, 1);                        // 0x144515150
Ped_SetAbilityInfinite(p, 1, 1);
Ped_RefillAbilities(p);                                 // 0x1428302C0
// stat
StatKey k = { joaat("Kills"), 0, 0 }, kc = k;
int kills = StatMap_GetInt((char *)g_StatsMgr + 8, &kc);  // 0x140CA3740
Stat_Increment(&k, 1);                                    // 0x141795010
```

Call the engine functions on the game's update thread, i.e. from a hook inside
the frame. The health pool's reader lock (`damageComp+0x2BE`) shows that
access from other threads is synchronised.

## 10. Open questions

- Where armour is stored (A-050). Next step: trace `CPickupRewardArmour` `vfn[2]`.
- The mapping from the 19 damage-type ids to names. Separating fall,
  vehicle-collision and explosion sources.
- Linking `unk_149299678` and the ped-extension floats to the reflected tunables types.
- A script-facing invincibility or proof setter.
- The frame position of damage application. Weapon hits run inside the
  damage-event stage objects, with a deferred-job path via `sub_1402E5B80`. The caller in
  the frame loop was not found.
- The segment key → tier table (`0x14929BB68`) contents, and what each tier means.
- The meaning of CPedAttributeComponent `+0x528/+0x540/+0x548` (attribute rank objects?).
- The oxygen value storage (slot 13 component). Deadeye storage is answered in §4.1.
- The class name of ability id 2 (type `0x54FCB5AD`), and the names of ids 0, 1 and 3..8.
- The bit names in CPedScriptDataComponent (`+0x50..`, `+0xDC..` flag blocks).
- Hash `0x64C35A35` (cash item) and the inventory balance read.
- The task-graph positions of node `0x8B8474C3` (stamina) and `0xADE1233C` (HUD).
- Runtime confirmation of everything here: the ledger's "Falsify by" lines are
  the test list.
