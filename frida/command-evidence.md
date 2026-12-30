# Gameplay command evidence

These are static observations for the two local Scarlett images in B-208. The function names below describe observed behavior. They are not exported symbols.

Cross-checked the movement overrides, vehicle effect routine, caller and model accessor in the open IDA database for `game_scarlett_master.exe` (database ID prefix `0dd11f837992`). Hex-Rays shows the vehicle override copying a 16-byte vector and forwarding three flag values. The effect routine takes just the vehicle and returns void.

Linux Frida 17.17.0 rejected the `win64` ABI in the fixture. The [Frida API reference](https://frida.re/docs/javascript-api/#nativefunction) lists it under Windows x64. For Linux, [wine-calls.c](wine-calls.c) supplies standalone adapters compiled with Clang. Each calls a Microsoft x64 function from a System V entry point. The build rejects code relocations. The test substitutes independently compiled Microsoft x64 callees and checks the received arguments. Windows uses Frida's native `win64` ABI.

## Move the local player

X-005 documents the five-argument SetPosition override. The offline dump of `sub_1452AE150` converts ordinary xyz to the packed sector format internally. Its last three arguments select world, physics and warp updates. The vehicle override first delegates to that function and then handles attached transports, driving and wheels. The build checks the CPed and all four CVehicle vtable entries against the PE. M-002's streaming focus override is global and persists until cleared. Commands leave that focus alone.

## Clear linear velocity

IDA shows the respawn path in `sub_142963850` reading angular and linear vectors separately and passing them in the opposite order to the setter. The two aligned vectors are zeroed when there is no reference entity. The following direct calls are checked in the canonical image at build time.

| Call site | Destination | Role |
| --- | --- | --- |
| 0x14296402F | 0x144FE4920 | Comp46_GetAngularVelocity |
| 0x14296404E | 0x144E40A00 | Comp46_GetVelocity |
| 0x14296407E | 0x145232C20 | Comp46_SetVelocities |
| 0x144A1161C | 0x145232C20 | Comp46_SetVelocities |

The last site in `sub_144A115F0` calls the setter with the result of the D-011 shared component 46 accessor. Its second pointer-sized field holds the tagged owner. The setter passes linear and angular vectors to `sub_140398ED0` for an active physics instance and also calls the component's velocity callbacks. The angular reader uses kinematic vector 9 or collider vector 14, adjacent to the linear reader's vectors 8 and 13 (F-055). Teleport reads the mover's angular velocity after the warp and passes that back with a zero linear vector. Immediate readback cannot establish how the next simulation step or a fall-damage task will react.

## Local cash rewards

A-027 identifies the pickup parameter `0x64C35A35`. The reward copy function at `0x141A2C1C0` copies the 12-byte RDX record into the array in RCX. The subsequent call to `0x141BDFA40` reuses RDX for the output transaction ID. Changing the original record at that later call would miss the copy. At entry to the copy function the fixed pickup keeps the recipient handle in EBP. Loot keeps the recipient ped pointer in RBX and clears EBP. Both callers use the Windows x64 convention on both hosts.

| Source | Stack LEA | Hash store | Quantity store | Copy call |
| --- | --- | --- | --- | --- |
| fixed | 0x14333C984 | 0x14333C9B7 | 0x14333C9BD | 0x14333C9C9 |
| loot | 0x14333CB60 | 0x14333CB8C | 0x14333CB99 | 0x14333CBA5 |

The builder checks both calls, hash and float stores, and stack-relative RDX loads. In the loaded skip-startup image, the transaction catalogue at `0x14ABB81F8` resolves template `0xE9458527` through `sub_140312600`. Its output is item `0x7C407083` in group `0x96F2DE61`. The parameter limits are `1,100000`, default 1, scale 1, bias 0. IDA shows the range check and default substitution in `sub_142ECF1E0`.

The two submission calls at `0x14333CA2D` and `0x14333CC09` pass the local inventory, an output ID, the context and a pointer to a flags byte. The context vtable is `0x14670ED20`, the reason is `0xBC9403C8`, and the invalid transaction ID is stored at `0x14AB3CD80` (sub_144FC2CA0). The context offsets for reason, template, capacity, count and records are `16,24,32,36,40`. Its size and parameter stride are `64,12`. The item hash and float are followed by a zero byte. The flags input is zero. In `sub_141BDFAB0`, the game copies the input records into its own storage before queueing work. The caller retains the original buffers. No pickup entity or synthetic ped is required by that function. The transaction ID alone does not establish that the reward was applied.

## Local balance

The local player getters pass the ped handle to `sub_1450AB0D0`. It reads CPedInventoryComponent (typed slot 38 via `sub_1450AB0F0`). The component owner and inventory offsets are `8,24`. The game calls the following functions before publishing the money event in `sub_140B7C840` and `sub_143325950`.

| Getter | Entry | Meaning |
| --- | --- | --- |
| cashTotal | 0x140B7CA30 | Total from sub_140B7CAA0, including mode-dependent grouping |
| cashPickupGroup | 0x140B7C9E0 | 0x96F2DE61 |
| cashSharedGroup | 0x140B7C990 | 0xA1768710 |
| cashOtherGroups | 0x140B7C910 | 0x545AA73A plus 0x3CC9BCDC |

The cash item key is `0x7C407083`. Getter `sub_140B1EF00` resolves group and path descriptors through `sub_143338D40` and `sub_143338DB0` in the catalogue at `0x14ABB75A0`. The iterator `sub_142EB7690` starts at the active character or shared root. The inventory offsets for shared state and root are `16,112`. The shared root is relative to that state. The character root is relative to the inventory itself. In `sub_142EB6CA0` and `sub_142ECB9F0` the node offsets for children, count, capacity, quantity, parent, metadata, slot and metadata key are `8,16,18,24,48,56,64,8`. The accumulator reads the entire 64-bit quantity.

The following paths are the observed catalogue entries for supported edits. Each pair is an item key followed by its child slot. The final slot contains the cash item. The native getters remain authoritative for all balances, including other paths.

| Group | Root | First pair | Second pair | Cash slot |
| --- | --- | --- | --- | --- |
| pickup | 0x4F31C2D3 | 0x7B78A969 0xC83AE766 | 0xED7F9A66 0x58DD14DA | 0xF8248DC6 |
| pickup | 0x4F31C2D3 | 0x7B78A969 0xC83AE766 | 0x7C2FBA93 0x58DD14DA | 0xCE548CF5 |
| shared | 0x48C58E62 | 0xBAD2E902 0x7802A00F | 0xF03AF3B9 0x58DD14DA | 0xF8248DC6 |

At frame 67832 the native getters returned 2480, 0, 2480 and 0. The final path contained 2480. Two additional cash stacks of 120 and 20 were excluded. Summing all inventory entries of the cash type would overstate the balance. The purchase check in `sub_142F019D0` explicitly reads the pickup group. The shared group is consistent with the user's stash estimate. The UI labels and currency scale are unconfirmed. A direct quantity edit bypasses transaction notifications and may be overwritten or saved by the game.

## In-game account inventory

The shared account container path is `0x48C58E62 0x33D93B8C 0xC83AE766 0x58DD14DA` (root, container, root slot, account slot). The eight paths in group `0x545AA73A` have these account keys and cash slots in the loaded catalogue at 0x14ABB75A0. The native other getter also includes 0x3CC9BCDC, so it alone cannot confirm an account or a credit.

| Account | Key | Cash slot |
| --- | --- | --- |
| account | 0xD087F6E2 | 0x5A709045 |
| account | 0x26457C8E | 0x006854CF |
| account | 0x2A9493CC | 0x937A1270 |
| account | 0x33894998 | 0x81CC2559 |
| account | 0x00FC0216 | 0x9E5F7B71 |
| account | 0xDB44180C | 0x33AFF5CF |
| account | 0x82B8AEE0 | 0x3F3827B5 |
| account | 0x11D299E8 | 0x8CB0EE3F |

In the loaded transaction catalogue, the table pointer, length, stride, payload key, output list, count and remaining list counts are `24,32,112,8,32,40,56,72,88,104` relative to the catalogue and row respectively. IDA sub_140312600 returns the payload. The output group, base quantity, modifier count and pointer are `4,8,36,40`. The two single-output templates 0x83CD50D7 and 0x6E0AD517 each grant one child in group 0x49EA111F with no inputs, parameters or companion items. Use only the first matching path in catalogue group order. The selected creation template, child and group are `0x83CD50D7 0x2A9493CC 0x49EA111F`. Several other templates include additional items or many unrelated outputs.

Story script r0569_cb466d0841607aec compares cash under 0x7B78A969 and 0x33D93B8C at code offsets 0x4108D and 0x410B2. It builds a credit at 0x411F5 and supplies a float parameter at 0x4123A. The credit template, cash group and parameter are `0x42B5AA6A 0x545AA73A 0x5A4BCFC9`. Its sole output in the live catalogue has base quantity one and two modifiers. In sub_142ECF1E0 the modifier's minimum and maximum are `32,36`. Use the loaded range and the pickup command's upper bound. Account creation uses zero parameters, supported by the zero-count branch in sub_141BDFAB0.

The live profile resolved group 0x49EA111F to the shared container above. The credit modifier targets the cash key with scale 1, bias 0 and range 1 through 300000. The separate lower cap is the same as for pickup cash. In sub_141CE8D10 the output base quantity is a signed 32-bit value. The nested output count is at `20`. Both selected outputs have no nested records. The modifier's target pointer, count, scale and bias are `16,24,4,8` (last two relative to the target).

The screenshot's message and the separate paths suggest the missing account explains the shop restriction. Neither a successful inventory change nor a matching price proves that the menu accepts this account type. A script may also require story state. Confirm in the menu after reopening it.

## Local shop item checks

The skeleton registers the unlock manager under 0x426CC533. IDA shows `sub_145B1D950` constructing the manager at `0x14A922F90`. In `sub_14093E950` the unlock map capacity, count, array, stride and value pointer are `0,4,8,16,8`. Keys are u32 with linear probing and zero as the empty key. The value begins with the unlock flags. The ready byte and required bits are `72,12` per `sub_140613290`.

The price catalogue is at `0x14ABB9AA8`. In `sub_142ED26F0` the price table pointer, count, stride, offers and offer count are `48,56,40,24,32`. The table is sorted by unsigned item key. In `sub_142ED29C0` and `sub_14333A5F0` the offer stride, payment pointer, payment count and amount are `48,16,24,4`. An eligible item needs a registered key and at least one offer with a single positive cash price. This identifies catalogue items, not the shop currently open.

| Predicate | Address | Source | Mask |
| --- | --- | --- | --- |
| shopScript2 | 0x141500390 | script | 2 |
| shopScript4 | 0x1444D2510 | script | 4 |
| shopScript8 | 0x1420F4290 | script | 8 |
| shopRow2 | 0x140613230 | row | 2 |
| shopRow4 | 0x142F142F0 | row | 4 |
| shopTransaction | 0x142EC3CA0 | purchase | 8 |

The script predicates receive a key in ECX. Their callers at `0x1444CB896`, `0x1444CB956` and `0x1444CB836` consume AL. The row predicates read their key from RCX. The row key and two additional visibility fields are `16,20,21`. Preserve the early rejection in `sub_140613230`. The script and row predicates are shared queries. A caller outside the menu can also see a temporary result for the same item.

The purchase call sites are `0x142ED24A0,0x142ED2743,0x142ED28D1,0x142ED2909,0x142ED3F1A`. These pass the item key in ECX and a byte pointer in RDX. They check mask 8 before calculating costs. The separate prerequisite check at `0x142ED2A68` passes mask 2 and is excluded. No changes are made to price calculations, the unlock map, achievement records or mission flags. An item without a matching catalogue entry or an independent script restriction can still be unavailable.

### Bank access in shop scripts

The bank access key is `0x35FBEA7B`. Story script r0027_973ba46b8bfc304b at 0x4B9479 checks the bank container and cash, then tests registration and mask 2 on this separate key at 0x4B94A6 and 0x4B94B9. The script calls the mask 2 wrapper at `0x1444CB896` (call instruction inside sub_1444CB870). During browsing the live account held 1080 but this registered, unpriced key had flags zero. Several paired shop keys had flags 132 and failed masks 2 and 8 while passing 4. Mask 1 was false even for enabled items and is left alone. No checkout was attempted.

The account lookup call at `0x143E8B75E` targets `0x143EA4EE0`. EDX selects the group and R8D filters child keys in sub_143EA4FE0. In 72 rounds the shop found cash in the bank group but queried only these account keys in order `0xDB44180C 0x00FC0216 0x33894998 0x26457C8E`. All failed. With only the account created above present, substituting its key on the last query returned actual inventory records on 8 of 8 calls. The user then saw sold out. This affects other scripts using that same query while enabled.

The inventory capacity getter is `0x142EB6BB0`. It receives the item in R8D and the slot at Win64 stack offset `40`. The loaded cash metadata at sub_140B1ED80 result +64 has 24 limit records, 16 bytes each. The creation account cash slot has native capacity `5000`. The checkout failure 0x59CD03F1 at 0x140B9B978 came from sub_140B9B8A0 after sub_1408F79A0 computed available capacity. A direct balance above the cap left negative capacity. For the cash key and that slot only, replace the exact default capacity with the positive signed 32-bit maximum while unrestricted shop mode is enabled. Keep the remaining quantity and payment checks. The user confirmed checkout and bank cash went from 91080 to 77625. Unloading restores the cap but does not reduce a saved balance.

## Gameplay operations

| Game call | Entry | Evidence |
| --- | --- | --- |
| gameWanted | 0x143E952C0 | J-003 script helper taking ped and level, forwards three true flags |
| gameModel | 0x1400BF810 | key to model index, respecting excluded models |
| gameModelHold | 0x143B25440 | temporary model reference in sub_143011D30 |
| gameModelHeld | 0x143B254C0 | checks reference |
| gameModelDrop | 0x1452D56F0 | releases reference |
| gameSpawnInit | 0x145285AB0 | request constructor |
| gameSpawnQueue | 0x1407920B0 | copies callbacks and queues through sub_140792150 |
| gameNoop | 0x140004380 | empty callable used by sub_143011D30 |
| gameSpawnCleanup | 0x1452858A0 | release nested request |
| gameSpawnRelease | 0x145224170 | release optional reference |
| gameSpawnFree | 0x144D9C130 | optional allocation cleanup |
| gameDoor | 0x144C84CD0 | sub_144C84B20 passes object component and normalized float in XMM1 to sub_143AE64C0 |
| gameVehicleOpen | 0x144A9DB30 | sub_144A9DAD0 passes vehicle, door id, loose and instant. Non-instant path uses 1.0 at 0x145FC6ED8 |
| gameVehicleClose | 0x144A9DA10 | sub_144A9D9C0 passes vehicle, door id and instant. Normal path zeros XMM1 |
| gameSlotSave | 0x1428BC010 | sub_1427DE340 through sub_1428BC000. Phase 15 selects a slot and calls sub_1428B82D0 with generated header |
| gameSlotLoad | 0x1428BBF90 | sub_1427DE340 case 2 selects the header and starts the load transition from phase 5 |
| gameEntityProof | 0x14157B6C0 | sub_145DAAB20 passes entity, bit index 4 and enabled ^ 1 to set shared component 23 proof flags via sub_1403DD960 |
| gamePedSetHealth | 0x14191D9B0 | Ped_SetHealth(ped, float value, uint32 flags) lazily creates shared component 21 and clamps via PedHealth_SetValueClamped |
| gamePedRefillHealth | 0x142B83C90 | sub_142B83C90(ped) resolves health AttrPool via sub_141A596C0(ped, 0) and tail-jumps to AttrPool_RefillAll |
| gameAttrPoolSet | 0x14186A850 | AttrPool_SetValue(pool, float value, uint32 flags) writes encoded segment values and recomputes the pool |
| gameAttrPoolRefill | 0x14186A7B0 | AttrPool_RefillAll(pool) refills every segment in a health or stamina AttrPool |
| gameVehResetDamage | 0x141B5D690 | sub_141B5D690(vehicle, 0, 0, 0) clears vehicle engine and wheel damage states when disabling damage |
| gamePedConfigFlag | 0x141267370 | Ped_SetConfigFlag(ped, flagId, value) edits CPedScriptDataComponent permanent bitset; verified allowed for stamina flag 540 |
| gameAbilityInfinite | 0x144515150 | sub_144515150(ped, slot, enabled) encodes the infinite flag of the special ability in component slot 0 or 1; no-op when the component or object is missing |
| gameAbilityRefill | 0x1428302C0 | sub_1428302C0(ped) calls AttrPool_RefillAll on the meter of both special abilities; accepts missing component and objects |
| gamePedScriptData | 0x141267430 | Ped_EnsureScriptDataComponent(ped) lazily creates CPedScriptDataComponent (ped slot 64) and sets dirty byte 536 bit 0 |
| gameSuppressCrimes | 0x143E95710 | sub_143E95710(ped, enabled) sets bit 5 (0x20) at CPedWantedComponent+20 to suppress Law crime reporting |
| gameWantedClear | 0x1423679F0 | Wanted_ClearForPed(wantedComp, full) clears wanted level, points, active crimes, incidents and witness lists |
| gameCrimeSubmit | 0x141DD72B0 | Crime_Submit_maybe(crime, witness) is the universal crime and witness funnel; exits immediately when crime+192 is zero |
| gameWeaponSetClip | 0x140DFA360 | CWeapon_SetClipAmmo(weapon, clip, slot) clamps clip, updates owner ammo interface vtbl+16 and clears out-of-ammo state 5 |
| gameWeaponSetTotal | 0x140DFB290 | CWeapon_SetTotalAmmo(weapon, total, slot) syncs owner inventory via vtbl+8, updates WAmmoSlot+16 and adjusts clip |
| gameWeaponReload | 0x1412E1F80 | CWeapon_Reload(weapon, slot, a3, count) reloads clip up to clip_size capped by reserve unless infinite clip or ammo is set |
| gameWeaponGetTotal | 0x1452DA2D0 | CWeapon_GetTotalAmmo(weapon, slot) returns reserve plus current clip rounds |
| gameWeaponGetReserve | 0x1452DA330 | CWeapon_GetReserveAmmo(weapon, slot) returns reserve rounds available outside loaded clips |
| gameVehCtrlWrite | 0x145299A50 | CVehicleControlComponent_Write(ctrl, hash<<32, &val8, flags, durationMs) submits channel writes through sub_145299CA0 |
| gameVehCtrlThrottle | 0x145415650 | Writes Throttle (0xEA0151DC) float with priority flags via sub_145299A50 |
| gameVehCtrlBrake | 0x145299B70 | Writes Brake (0x0E83633C) float with priority flags via sub_145299A50 |
| gameVehCtrlSteer | 0x145415720 | Writes Steering (0x74D5E091) normalized by 1/maxLock with flags=1 via sub_145299A50 |
| gameVehMaxSteer | 0x144FE3520 | Returns vehicle maximum steering lock angle in radians for (vehHandle, vehKind) |
| gameWorldProbeLine | 0x1440E1080 | Synchronous WorldProbe line raycast (ignoreEntity, &startVec4, &endVec4, &result64) with include mask 0x2084 and exclude 0x40000 |
| gameWaypointSet | 0x1422E0350 | Waypoint_SetImpl_maybe(g_WaypointMgr, &xyzFloat3, 0) sets minimap waypoint and triggers GPS routing |
| gameWaypointClear | 0x1422ADAA0 | Waypoint_Clear(g_WaypointMgr, 0) clears the active minimap waypoint |
| gameRegTxCreate | 0x142EC2410 | CInventory_CreateTransaction(inv, reasonHash, flags, 0) allocates a C++ inventory transaction from pool 0x147ED1608 |
| gameRegResolveDest | 0x1408F8C70 | Resolves destination container GUID, slot hash and capacity in CInventory for an inventory item hash via catalogue default group |
| gameRegAddActionInit | 0x142EBA520 | Initializes a 552-byte CAddItemAction with destination GUID, slot, reason, null GUID, cloned CVehicleItemUserData and default child items |
| gameRegTxAddItem | 0x1415A4F20 | Appends a CAddItemAction to a C++ inventory transaction and updates tx action count at +364 |
| gameRegAddActionDestroy | 0x140BFE920 | Releases temporary buffers owned by a stack/scratch CAddItemAction after appending |
| gameRegTxSubmit | 0x140DAABA0 | Submits a C++ inventory transaction via sub_140DAAC10/sub_140DAAE00, writes transaction ID and takes ownership of txPtr |
| gameRegTxSetUserData | 0x142ED7E60 | Appends a 56-byte CSetUserDataAction (vtable 0x14655D1A0) to update an existing inventory item's cloned UserData |
| gameRegSnapshotCreate | 0x14594B040 | VehSnapshotStore_Create(CVehicle*, mask) captures a CStoredVehicle snapshot into g_VehSnapshotStore (0x14A4B9C28) and returns its u32 ID |
| gameRegSnapshotCount | 0x14586BC00 | Counts persistent (non-temporary) CStoredVehicle snapshots in g_VehSnapshotStore; sub_144ABDC30 enforces a cap of 50 |
| gameRegDecorSetInt | 0x14384F980 | Sets an integer decorator on CEntity* directly, lazily creating the entity decorator extension and entry when registered in 0x1492DF768 |
| gameRegEntityExtFind | 0x144E8F430 | Finds an entity extension by ID on entity+16 (used with decorExtId 0x149DC6254 to inspect decorator 0x45EEBD7D) |
| gameRegVehModRemove | 0x143D1E200 | Removes an installed vehicle mod hash from CVehicleModComponent (vehicle slot 30) to strip stolen trackers |
| gameRegVehInvBind | 0x145DE4A50 | Binds CVehicleInventoryComponent (shared slot 33) +4144/+4152 to (invId, itemGuid) and notifies the vehicle inventory tracker |
| gameRegEntityAddComp | 0x14052A0C0 | Lazily attaches shared component 33 to CVehicle* via entityComponentMgr (0x14AB56E30) as in sub_143E96110 |
| gameRegInvLookup | 0x140B44D50 | Looks up a CInventory* in inventoryManager (0x14A922BD8) by u32 invId |
| gameRegInvPedId | 0x142EC0BE0 | Resolves the active local ped's u32 inventory ID from inventoryManager (0x14A922BD8) |
| gameRegPlayerCharHash | 0x1420F4D80 | Returns the active protagonist character hash (Player_Jason 0x072B3FF4 or Player_Lucia 0xD058819F) for player index 0 |
| gameRegVehFlagTest | 0x1401A2A90 | Tests a vehicle metadata flag hash (e.g. PvBlocked 0xD21F1E31) against CVehicleCoreComponent+1664 |
| gameRelSetMeter | 0x142851BD0 | PlayerState_SetMeter(i32 value, u32 reasonHash) clamps [floor, min(cap, 100)], resets sub-meters and emits HUD/telemetry event when not broken or locked |
| gameRelSetMode | 0x142853590 | PlayerState_SetMode(i32 mode) updates relationship mode (+0x194) and resets Jason/Lucia sub-meters when not broken or locked |
| gameRelSetCap | 0x145F18400 | Sets relationship meter cap (+0x188) on g_pPlayerState |
| gameRelSetFloor | 0x145F18420 | Sets relationship meter floor (+0x18C) on g_pPlayerState |
| gameRelResetCap | 0x142851CA0 | PlayerState_ResetMeterCap() restores relationship meter cap (+0x188) to 100 |
| gameRelResetFloor | 0x142851CC0 | PlayerState_ResetMeterFloor() restores relationship meter floor (+0x18C) to 0 |
| gameRelSetCharMeter | 0x142851E60 | PlayerState_SetMeterForCharacter(u32 charHash, i32 value) sets Jason (0x257E5BAC) or Lucia (0x2FE5AF54) sub-meter clamped to [0, PlayerState_GetMeterThreshold()] |
| gameRelGetThreshold | 0x142851EE0 | PlayerState_GetMeterThreshold() computes the per-character sub-meter threshold in mode 2 from tunables 0xF1ACEF1C, 0x7B63028A and 0x7D37A82D |
| gameRelIsFull | 0x142851F50 | PlayerState_IsMeterFull() returns 1 when relationship meter (+0x17C) >= 100 |
| gameRelBreak | 0x144514DA0 | Script native guard calling PlayerState_Reset (0x142851F70) when broken (+0x190) is 0, setting broken = 1, zeroing meter/sub-meters/mode and emitting RelationshipBroken (0x281B49C9) |
| gameRelLock | 0x144515230 | Script native guard calling PlayerState_Lock (0x142852000) when locked (+0x191) is 0, setting locked = 1 and emitting lock event 0x83E5B5BF |
| gameRelOrFlags | 0x1428535D0 | PlayerState_OrFlags(u32 mask) sets bits in relationship flags (+0x178) |
| gameRelClearFlags | 0x1428535F0 | PlayerState_ClearFlags(u32 mask) clears bits in relationship flags (+0x178) |
| gameRelApplyDelta | 0x142852070 | PlayerState_ApplyStatDelta(u32 deltaHash) applies a tunable relationship delta entry and emits notification |
| gameRelApplyPairDelta | 0x142852360 | PlayerState_ApplyStatPairDelta(u32 hash1, u32 hash2) applies a paired tunable relationship delta or mode-threshold step (0x39465B8F / 0x97458744) |
| gameRelCharRecord | 0x141B36C20 | Looks up a character temperament record (slot+8) by u32 key in g_pPlayerState SwissTable (+0x148/+0x150) |
| gameRelSetTempScore | 0x14450FB70 | Looks up character record via 0x141B36C20 and writes float temperament score at rec+0x144 |
| gameRelSetTempMode | 0x14450FBC0 | Looks up character record via 0x141B36C20 and writes i32 temperament mode at rec+0x140 |
| gameRelSetTempLock | 0x14450FBE0 | Looks up character record via 0x141B36C20 and writes i32 temperament lock state at rec+0x148 (3 = locked) |
| gameRelSetTempFlag | 0x14450FBA0 | Looks up character record via 0x141B36C20 and writes u8 temperament flag at rec+0x14C |
| gameRelGetTempTier | 0x1445162C0 | Looks up character record via 0x141B36C20 and tail-jumps to 0x1451CCC70(score) returning temperament tier 2..7 (default 6 if missing) |
| gameCashGroupSum | 0x140B1EF00 | Sums u64 quantity of itemHash (0x7C407083) across all paths in inventory group groupHash (0x545AA73A checking, 0x3CC9BCDC savings) via sub_143338D40 and sub_142EB7360 |
| gameMissionTextGet | 0x1410FBF80 | CText::Get(u32 textHash, u8 flag=1) resolves localized mission, blip and UI strings from GXT2 text tables via sub_140B85CF0 |
| gameMissionCurrentStat | 0x14289E1E0 | Queries CStatsMgr for the active or most recent Story Mode MissionId hash via stat 0x702D5A0C / 0xD609028B |
| gameMissionIsUnlocked | 0x14238E4C0 | Queries CStatsMgr stat 0x88B7A27F for a MissionId hash in EDX, returning 1 when completed or unlocked for replay |
| gameMissionScriptEvent | 0x1412CB120 | Dispatches a script event (u32 eventTypeHash, const void *payload, u16 payloadSize) directly into Event Queue 4 (qword_149DF7890) |
| gameMissionUiPostEvent | 0x141B96760 | Posts a 24-byte UIScriptEvent to a named channel on UIScriptEventMgr, invoking its registered script callback synchronously or queueing it |
| gameMissionGcResolve | 0x141540FD0 | Resolves a script GC handle (such as the QuitInstancedMission data container handle) to its live scrObject* |
| gameMissionUiLaunchApp | 0x1444D0BF0 | UIAPPS_REQUEST_LAUNCH_APP(u32 appHash) requests launch of a UI app such as PROGRESS_MENU (0x14B6FFAA) |
| gameMissionUiCloseApp | 0x1444D0D80 | UIAPPS_REQUEST_CLOSE_APP(u32 appHash, u8 force) requests closure of a UI app |
| gameVehFix | 0x141D1B1C0 | CVehicle::Fix(CVehicle *veh) stamps CDamageComponentVeh+0x268 and enqueues the full 5-stage qword_1499A9F80 ECS repair pipeline (sub_145B65960) |
| gameVehRefillFuel | 0x143D2E580 | RefillFuelTank(float *tank) reads tank max fuel at +0 and tail-jumps to sub_14004A980 to refill tank+4 and set tank+17 |
| gameVehSetDirtLayer | 0x140967B90 | CVehicleGraphicsComponent::SetDirtLayer(gfx, float level, u32 layer, u8 lock, u8 force, void *shader) updates dirt layer 0 (+164) or 2 (+172) and shader |
| gameVehSetWetness | 0x140967370 | CVehicleGraphicsComponent::SetWetness(gfx, float level, u8 lock, void *shader) writes +176 and dirties shader |
| gameVehSetMud | 0x14506FDA0 | CVehicleGraphicsComponent::SetMud(gfx, float level, u8 lock, void *shader) writes +180 and dirties shader |
| gameVehSetDust | 0x14506FE30 | CVehicleGraphicsComponent::SetDust(gfx, float level, u8 lock, void *shader) writes +184 and dirties shader |
| gameVehSetGrime | 0x14506FEA0 | CVehicleGraphicsComponent::SetGrime(gfx, float level, u8 lock, u8 force, void *shader) writes +188 and dirties shader |

Object door slot, owner, state, target ratio and target mode are `5,8,64,238,256` per sub_144FBBE70 and sub_143AE6570. The normalized target is stored as half precision. Garage handling in sub_142941390 also uses this component. Vehicle door owner, count, array, stride, descriptor, back pointer, flags and id are `8,36,48,192,8,16,88,96` per sub_14099B8C0 and the above vehicle calls. Skip detached and disabled doors as in sub_144A9DA10. Live object and vehicle records matched these owner checks. Vehicle model type and class offset are `5,476` per B-203 and loaded vehicle archetypes.

The slot catalogue at `0x1478B4AD0` has count, stride, timestamp, title and name offsets `16,312,0,8,264`. sub_142895850 formats SARC plus four digits. sub_142894FE0 tests the name byte for emptiness. Manual selection excludes the autosave slot 15 (sub_1428B8330). The live table showed SARC0000 and SARC0015 with the latter titled (Autosave) Prologue. The load job, load phase, save job, save phase, writer state and writer result are at `0x1478CB6E0 0x1478CB764 0x1478CB770 0x1478CB7F4 0x1478CCD78 0x14692CF3C` per sub_1428BC2F0, sub_1428BC350 and sub_14289A590. The load ready, save ready, load end and save end phases are `5,15,9,19`. These paths are based on the native menu flow. Confirm an actual transition before relying on them.

The disabled door descriptor byte is at `24` per sub_144A9DA10.

sub_1428BC2F0 requires job state 1 as well as phase 5 or 15.
Phases 9 and 19 finish deletion only. sub_142899EB0 and sub_14289CB60
cancel waiting jobs outside the menu, so submit only from a ready menu.
Save phase 16 runs sub_14289A590 and load phase 6 runs sub_14289CD50.
sub_1428B82D0 also requires the storage operation at `0x149DF77C4` to
be idle. sub_1428B8330 sets writer state 1 and stores the requested slot
in the writer slot at `0x14692CF38` before returning.

The creation sequence at 0x143011D96 through 0x143011F81 checks at least
five free pool entries. Request size, category, model index, type pair,
matrix, position and three flags are `1840,1840,1584,1588,1616,1664,1681,1683,1760`.
The trailing category word needs two additional bytes. Cleanup tag, nested
object, capacity, count, array, reference, second count and second array
cleanup offsets are `848,640,344,324,328,304,204,208`. The two stateless functors
have a context, invocation, copy and destruction pointer. The third is zero.
Use the game's empty callable for both outcomes to avoid the original
success callback's global vehicle replacement and relocation behavior.
sub_144AB8720 checks horizontal and vertical bounds of 32768 and 2700.
Vehicle metadata keys are enumerated from the same registry as the effect path.
`sub_1432E4A80` constructs each `vehicleMetadata` (`0x14A922F30`) entry via `sub_142011280(entry, data)` (vtable `0x1463DF690`), storing `CVehicleTypeData*` at `entry+16`, `ready = 1` at `entry+25`, and `sub_144F66800(5, *(const char **)(data + 8))` at `entry+32`. `CVehicleTypeData_CopyToInitBlock_maybe` (`0x1420112E0` through `sub_140C1B970` / `sub_144FB5BF0`), entry vtable slot 4 (`sub_1432E56F0`, formatting `"%s_lo"`), and entry unload (`sub_1432E4E20` through `sub_1432E4FA0`) read `*(const char **)(data + 8)` as a live NUL-terminated C string throughout the entry's lifetime. `CVehicleTypeData_CopyToInitBlock_maybe` copies `type` (`int32`, `fnd_VehicleType`) from `+560` to init block `+320`, which `sub_143773790` writes to archetype `+476`. CVehicleTypeData modelName and type offsets are `8,560`.

## Vehicle explosion

The vehicle effect caller has a direct call at `0x1447986CE` to `0x142B88590`. In the canonical PE, the move immediately before the call passes the vehicle in RCX. The following instruction loads its self-handle from the same object. The caller then handles seats separately and eventually makes a further virtual call that can enqueue the vehicle for removal. Neither operation is part of the one-argument effect call.

The callee reads the 64-bit model key from the archetype, resolves vehicle metadata, and reads the explosion info and scale. The metadata roots are `0x14A922F30` and `0x149E4E818`. The table field at offset 328 agrees with CVehicleTypeData.explosionInfo in the reflection catalogue. Each configured effect reads the tag, offset and scale from CVehicleExplosionData, computes its position in the vehicle basis, and submits through `sub_141C581A0` with queue selector 4. That function either dispatches to `sub_142518FE0` or queues a copy. The latter routine registers entries in the same list consumed by `sub_1454D38D0` (ExplosionUpdateST).

The metadata offset base is `0x14AB83EC0` (W-009). In the two lookups in `sub_142B88590`, the manager holds count, offsets, sorted and dirty at `20,24,32,33`. Each entry holds data, ready and key at `16,25,32`. The model key is 64-bit, the explosion key 32-bit. IDA shows `sub_140019DA0` copying the latter unchanged. In the loaded explosion payload the effect array and count are at `16,24`. These are the runtime offsets used by the caller. `sub_14583C460` returns the unsigned 16-bit count and `sub_145ED9980` indexes 80-byte records. The record's byte with hash `571c2f90` selects relative offsets when equal to 1. An explosionTag of -1 skips the record.

For model-relative offsets, `sub_144E25990` looks up shared component 41 (slot remap byte 97 in D-004). The bounds pointer chain from that component uses offsets `24,424,40,48`. The effect path dereferences the chain without a null check. The command checks it only for enabled effects using relative offsets. A model can have no matching effects. This void function gives no emission count.

In IDA the active explosion table is `0x147645500` with `32` pointer slots. The update loop in `sub_1454D38D0` walks them. In `sub_14251A550` the tag and world position are at `0,96`. The command looks for a new record with a configured tag near the vehicle. This is a correlation check. Concurrent explosions can overlap, and a short-lived record may be missed.

The effect call and wreck state are separate. In a live skip-startup session, all 289 traffic vehicles sampled initially had an unassigned shared damage index (65535). A-040 documents lazy creation. Two frames after one command the target gained a component, and the game later overwrote the immediate zero-health result. The command therefore allows time for component creation and initialization, then checks health again after the write. It never writes to a swapped component or a recycled vehicle. C-002 and F-034 establish the zero-health reading. This does not establish permanent destruction, debris or save persistence.

## Health, detection and ammo

Static verification in IDA for `game_scarlett_master.exe` (`5e7ac9810622`) established the entity proof, health, stamina, AI perception/targeting/crime suppression, and weapon ammo call paths. The following direct calls and tail-jumps are checked in the canonical PE at build time.

| Call site | Destination | Role |
| --- | --- | --- |
| 0x145DAAB5F | 0x14157B6C0 | gameEntityProof |
| 0x1417E04D2 | 0x14191D9B0 | gamePedSetHealth |
| 0x1408FBBFE | 0x142B83C90 | gamePedRefillHealth |
| 0x142B83CA7 | 0x14186A7B0 | gameAttrPoolRefill |
| 0x143E918AC | 0x143E95710 | gameSuppressCrimes |
| 0x14236789D | 0x1423679F0 | gameWantedClear |
| 0x140DFA281 | 0x140DFA360 | gameWeaponSetClip |
| 0x140DFA2AA | 0x140DFB290 | gameWeaponSetTotal |
| 0x14053B64F | 0x1412E1F80 | gameWeaponReload |
| 0x1452DA2DB | 0x1452DA330 | gameWeaponGetReserve |
| 0x144503F93 | 0x144515150 | gameAbilityInfinite |
| 0x1421C48F8 | 0x1428302C0 | gameAbilityRefill |

### Invincibility, health and stamina

`SET_ENTITY_CAN_BE_DAMAGED` (`sub_145DAAB20`) calls `sub_14157B6C0(entity, 4, enabled ^ 1)` and, when disabling vehicle damage, calls `sub_141B5D690(vehicle, 0, 0, 0)` to clear engine and wheel damage states. `sub_1403DDB40` and `sub_14157B710` look up `EntityTypeComponents + 79` (`slotOf[23]`, shared component ID 23) and `sub_1403DD960` edits the permanent proof bitset at `+16` (`+20` holds per-frame proof flags). Proof shared component ID, permanent flags, frame flags and invincible bit are `23,16,20,4`.

`Ped_SetHealth` (`0x14191D9B0`) and `AttrPool_SetValue` (`0x14186A850`) both take `(pointer in RCX, float in XMM1, uint32 flags in R8D)` and use the `float_word` Wine adapter. `Ped_RefillHealth` (`0x142B83C90`) resolves the ped health `AttrPool` via `sub_141A596C0(ped, 0)` and jumps to `AttrPool_RefillAll` (`0x14186A7B0`). For objects, `CHealthComponent` (shared component 31) stores an `AttrPool*` at `+16`. For vehicles, `CDamageComponentVeh` (shared component 21) stores `damageFraction` (`0.0` full health = `1000`, `1.0` wrecked = `0`) at `+112`.

`Ped_SetConfigFlag` (`0x141267370`) writes permanent ped config flags into `CPedScriptDataComponent` (ped slot 64, 696 B pool elements) at `+16 + 4*(flag >> 5)` while per-frame flags reside at `+156`. Its guard `sub_141267470` permits infinite stamina flag `540` (checked by `Ped_HasInfiniteStaminaFlag_guess` `0x141971320`) on player peds, while `CPedStaminaComponent` (ped slot 68) embeds its `AttrPool` at `+24`. Script data ped slot, permanent bitset, frame bitset, dirty byte, stamina flag and awareness flag are `64,16,156,536,540,796`.

### Focus vision and deadeye

Findings A-052 to A-059 (IDB `7e991f5f66f3`) describe the slow-motion targeting modes. `CPedSpecialAbilityComponent` holds two ability objects at `+112`. Id 9 is `CPlayerFocusSpecialAbility` (focus vision). Id 2 posts `Combat_Focus`, marks targets and charges its meter per shot; "deadeye" is an inferred label for it. `sub_142803550` can hand over from focus to id 2, so the toggle covers both slots.

Each ability has an encoded infinite flag at `+170` with its salt at `+171`. The script handler `sub_144503F40` passes ped, slot and a boolean to `sub_144515150`, which stores `k ^ ror8(enabled ? 0xEF : 0xFF, (k & 3) + 4)` with `k = rol8(salt, 3)`. `sub_14129D310` (vtable `+32`) returns true when `rol8(rol8(encoded ^ k, 4), (k & 3) + 4)` has bit 0 clear, when the ability data flags contain `0x20000`, or when slot 0's flag is set for an ability in slot 1. These rotations differ from the inventory boolean below. The setter does not range-check the slot, so the command passes only 0 and 1.

An infinite ability skips the meter drain (`sub_14129D230`), the activation cost (`sub_142803C30`), the duration timer (`sub_1428082A0`), the per-shot cost (`sub_142815350`) and the four resource-related end reasons in `sub_1427FD870`. Player input, death, vehicle, weapon and script conditions still end the mode. With state bit `0x10` an ability uses slot 0's meter (`sub_140388C40`).

The builder compares the setter's instructions from `0x144515168` with the header offsets and these rotations. Special ability ped slot, object count, active bit, shared meter bit, data infinite bit, salt rotation and decode rotation are `65,2,2,16,131072,3,4`.

### Detection, stealth and crime suppression

AI vision (`sub_145224A00`) and hearing (`sub_145225F50`) both call `sub_145224AF0` -> `sub_145224B40(targetHandle)` and abort detection when ped config flag `796` (`CPedScriptDataComponent+115` bit `0x10` or `+255` bit `0x10`) is set. Because `sub_144BDFD70(796)` returns 0 when `sub_144E52860` detects a player ped (`CPedPlayerComponent` present), `Ped_SetConfigFlag` refuses flag `796` on players; instead `sub_141267430` (`gamePedScriptData`) lazily creates `CPedScriptDataComponent` and marks dirty byte `+536` bit 0 before the permanent bit is toggled directly.

AI targeting (`sub_1405E4A60`), police combat (`sub_14467C050`) and pursuit (`sub_1449C76D0`) check `CPedWantedComponent+52364` (`0xCC8C`) bit 1 (`0x02`, everyone ignore player) and bit 7 (`0x80`, police ignore player). `sub_143E95710` (`gameSuppressCrimes`) sets bit 5 (`0x20`) at `CPedWantedComponent+20` to suppress Law crime reporting (`sub_1400EA540`). Wanted suppression dword, mask, ignore byte, everyone mask, police mask, active level and detection float are `20,32,52364,2,128,52356,52428`.

`CPedPlayerComponent` (ped slot 51, 13248 B) holds the stealth detection tracker pointer at `+4320`, with tracked count (`uint16`) at `+40` and detected/alert bytes (`uint8`) at `+233` and `+234`. Player stealth tracker pointer, tracked count, detected byte and alert byte are `4320,40,233,234`.

`Crime_Submit_maybe` (`0x141DD72B0`) is the shared crime and witness submission funnel (`CCrime` in `RCX`, witness `CPed*` in `RDX`). It reads perpetrator handle at `+256` and exits without calling `Wanted_ReportCrime_maybe` when crime type at `+192` is zero. Crime type and perpetrator handle offsets are `192,256`.

### Weapons, reload and ammo freeze

`sub_140003730` and `sub_140DFB290` resolve equipped weapons from `CPedEquipmentComponent` (ped slot 25, 464 B elements via `sub_1450E1520`), which stores 6 hand/equip slots starting at `+136` with stride `40` and holder pointer at slot `+8` (`+144` for primary right hand, `+184` for off-hand). Each non-null holder stores an object pool handle at `+24`. `sub_144EAA5A0` / `sub_14523F870` reads `CObjectWeaponComponent` (object slot 29, 8288 B elements) and returns `CWeapon*` at `+7944`. Equipment slot, base, holder offset, stride, count, object handle, weapon object slot and weapon pointer are `25,136,8,40,6,24,29,7944`.

`sub_140DFA050` calls `sub_140DFA9C0` before consuming ammo in `sub_140DFA230` (`CWeapon_SetClipAmmo` + `sub_140DFB290`). `sub_140DFA9C0` skips ammo consumption when `sub_1412E22F0` reads bit 0 of `invObj+1102` (infinite clip) or when `sub_1401EA7D0` / `sub_1414F2070` decodes the global infinite-ammo anti-tamper byte pair at `invObj+1100` (encoded) and `invObj+1101` (salt), where `invObj = *(CPedInventoryComponent+24)` (ped slot 38). `sub_140CDFBB0` and `sub_144BE0ED0` encode `flag` as `k ^ ror8(flag ? 0xEF : 0xFF, (k & 3) + 5)` with `k = rol8(salt, 1)`, and `sub_1414F2070` decodes `(rol8(rol8(encoded ^ k, 4), (k & 3) + 5) & 1) == 0`. Inventory infinite ammo encoded, salt and clip offsets are `1100,1101,1102`.

## Autopilot, GPS routing and world probing

Static verification in IDA and the offline decompilation dump for `game_scarlett_master.exe` (`5e7ac9810622`) established the vehicle control bus, live minimap GPS route array, road-node speed limits, synchronous `WorldProbe` line raycast, and native DriveAssist state machine. The following direct calls are checked in the canonical PE at build time.

| Call site | Destination | Role |
| --- | --- | --- |
| 0x14541579F | 0x145299A50 | gameVehCtrlWrite |
| 0x14047DE01 | 0x145415650 | gameVehCtrlThrottle |
| 0x140476B8E | 0x145299B70 | gameVehCtrlBrake |
| 0x140461E3C | 0x145415720 | gameVehCtrlSteer |
| 0x14028F6BC | 0x144FE3520 | gameVehMaxSteer |
| 0x1440E1017 | 0x1440E1080 | gameWorldProbeLine |
| 0x1422E06F9 | 0x1422E0350 | gameWaypointSet |
| 0x1422B3659 | 0x1422ADAA0 | gameWaypointClear |

### Vehicle control bus

`sub_144EC2D10` resolves `CVehicleControlComponent` at vehicle slot `12` (stride `352` B). `sub_145299A50` (`gameVehCtrlWrite`) forwards `(ctrlComp, (uint64_t)hash32 << 32, &valPair8, flags, durationMs)` to `sub_145299CA0` (swapping `flags` and `durationMs`). `sub_144EC2E30` packs `valPair8` as `{ float value, uint32_t tag = 0 }`. Arbitration in `sub_14529AA10` lets `flags = 0x20000` override every writer and `flags = 1` override player input (`0x400`), AI tasks (`0x800`), and default (`0`). Each simulation frame, `sub_1451D7140` commits pending writes via `sub_1451D7610`, resets pending count at `+92` to zero, and re-enqueues only timed entries (`durationMs > 0`), so `durationMs = 0` auto-clears cleanly on stop. `sub_144EC2E20` and `sub_145299C40` index active (`+28/+32`, stride `16`) and pending (`+92/+96`, stride `24`) channel tables with `hashLo == 0` at `+0`, `hashHi == hash32` at `+4`, and `float value` at `+8`. Vehicle control slot, active count, active array, active stride, pending count, pending array and pending stride are `12,28,32,16,92,96,24`.

`sub_1408ED1C0`, `sub_1408EDD50`, `sub_14047DCA0`, `sub_14047DE40`, `sub_14047DF00`, and `sub_145299B00` establish the channel hashes and sign conventions: `Throttle` (`0xEA0151DC`, positive forward, negative reverse when slow/stopped), `Brake` (`0x0E83633C`, `[0, 1]`), `Steering` (`0x74D5E091`, `[-1, 1]` normalized by `maxLock`, positive = left/CCW, negative = right/CW), `DesiredSteering` (`0x2F9D3562`), and `Handbrake` (`0x281E61A5`, `0` or `1`). Vehicle control hashes for throttle, brake, steering, desired steering and handbrake are `0xEA0151DC 0x0E83633C 0x74D5E091 0x2F9D3562 0x281E61A5`.

### Live GPS route manager and road speed limits

`sub_1409370D0` (`0x1409370D0`) loads the global GPS manager pointer `0x147BC7E88` via `mov rax, cs:qword_147BC7E88`. `sub_142A7AD20`, `sub_142A7B950`, `sub_142A77E90`, `sub_142A77E50`, `sub_142A777E0`, `sub_145421400`, and `sub_14571B8D0` dereference `*(g_GpsMgr + 48)` as four `CGpsSlot` records (slot `0` = player waypoint GPS, slot `1` = mission GPS). GPS manager getter, pointer global and slot array offset are `0x1409370D0 0x147BC7E88 48`. GPS slot stride, point count, points, node addresses, cumulative distance, active mode, enabled byte, destination, solver state, valid flags and total distance are `195472,16,160,41136,64188,194960,194961,194976,195088,195144,195192`.

`sub_144A11890` reads road speed limits from `RoadNode + 36` as an IEEE 754 binary16 half-float (`_mm_cvtph_ps`) in m/s, and `sub_141375CB0` reads `RoadNode + 43` (`kind`, `5` = highway). Road node speed half-float and kind offsets are `36,43`.

### Synchronous WorldProbe line raycast

`sub_1440E1080` (`gameWorldProbeLine`) runs synchronous `sub_1400D0610(desc, 0)` with include flags `0x2084` (map geometry, vehicles, props, and peds) and exclude flags `0x40000`, ignoring `ignoreEntity` (`RCX`). Callers `sub_1440E0FA0` and `sub_1446D0E10` pre-initialize `result64` (`R9`) with zeroed `+0..+31`, `0xFFFFFFFF00000000` at `+32`, and `0xFFFF` at `+40`, and read world `vec4 hitPos` at `+0`, `vec4 hitNormal` at `+16` (checking `nz` to separate driveable slopes from vertical obstacles), and `phLevel` handle at `+32`. World probe result size, hit position, hit normal, handle and part offsets are `64,0,16,32,40`.

### Native DriveAssist state machine

`sub_1449F9F10` resolves `CPedPlayerComponent` (ped slot `51`) -> `*(+4256)` (`CPlayerInfo*`) -> `+18128` (`0x46D0`), an 8-byte DriveAssist control block (`+0` float speed override, `+4` `flags0`, `+5` `flags1`: `0x01` custom speed, `0x04` force engage without cinematic camera, `0x08` absolute m/s speed, `0x10` force stop, `0x20` allow without cinematic cam, `0x40` aggressive/ignore traffic rules). `sub_1449FA040` also tests `CPlayerInfo + 15192`, while `sub_144A11BA0` -> `sub_144F3EA40` -> `sub_144F3EA60` -> `sub_144F3EAA0` and `sub_14381F390` inspect `CVehicleTaskComponent` (vehicle slot `44`) -> `*(+120)` (`CTaskTree*`: `+16` `int32` active priority `-1` if none, `+32 + 8*prio` root `CTask*`; each `CTask` holds signed 11-bit type ID at `+208`, `int32` child count at `+104`, and child `CTask*` array at `+32 + 8*k`) for task `548/549/550` state byte at `+724` (`0` off, `1` standby, `2` active -> spawns `task 474` -> `task 462`). Native DriveAssist player slot, info offset, control offset, gate offset, task slot, task tree offset and state offset are `51,4256,18128,15192,44,120,724`.

## Vehicle registration

Static verification in `game_scarlett_master.exe` (`5e7ac9810622`) and Story Mode scripts `r0046_d2601e252151e04b` (PersonalVehicleManager), `r0027_973ba46b8bfc304b` (shared inventory library), `r0679_23eb42804f0887fa` (Pay 'n' Spray), and `r0264_047e6e6147fa3186` (Mod Shop) established the complete personal-vehicle registration flow. The following direct calls and tail-jumps are checked in the canonical PE at build time.

| Call site | Destination | Role |
| --- | --- | --- |
| 0x142EC4817 | 0x142EC2410 | gameRegTxCreate |
| 0x142EC4860 | 0x1408F8C70 | gameRegResolveDest |
| 0x142EC48E9 | 0x142EBA520 | gameRegAddActionInit |
| 0x142EC48F8 | 0x1415A4F20 | gameRegTxAddItem |
| 0x142EC4900 | 0x140BFE920 | gameRegAddActionDestroy |
| 0x142EC4932 | 0x140DAABA0 | gameRegTxSubmit |
| 0x143EACDB4 | 0x142ED7E60 | gameRegTxSetUserData |
| 0x144ABDC96 | 0x14594B040 | gameRegSnapshotCreate |
| 0x144ABDC6D | 0x14586BC00 | gameRegSnapshotCount |
| 0x143CDAE71 | 0x14384F980 | gameRegDecorSetInt |
| 0x1443E9787 | 0x144E8F430 | gameRegEntityExtFind |
| 0x144AA53A4 | 0x143D1E200 | gameRegVehModRemove |
| 0x143E96205 | 0x145DE4A50 | gameRegVehInvBind |
| 0x143E96245 | 0x14052A0C0 | gameRegEntityAddComp |
| 0x143E961B3 | 0x140B44D50 | gameRegInvLookup |
| 0x141B163E3 | 0x142EC0BE0 | gameRegInvPedId |
| 0x144500AB3 | 0x1420F4D80 | gameRegPlayerCharHash |
| 0x14213D53B | 0x1401A2A90 | gameRegVehFlagTest |

The following RIP-relative global references are checked against the canonical PE at build time.

| Site | Len | Global | Address |
| --- | --- | --- | --- |
| 0x14213C906 | 7 | vehicleVariationMetadata | 0x14A922F20 |
| 0x143E961AA | 7 | inventoryManager | 0x14A922BD8 |
| 0x143E9621B | 7 | entityComponentMgr | 0x14AB56E30 |
| 0x142EC48AE | 8 | nullItemGuid | 0x14ABB6900 |
| 0x140CE0E76 | 7 | vehUserDataVtable | 0x14655D0B0 |
| 0x142EBB779 | 7 | vehItemVtable | 0x146396980 |
| 0x142ED7E86 | 7 | setUserDataActionVtable | 0x14655D1A0 |
| 0x1443E977E | 6 | decorExtId | 0x149DC6254 |

### Vehicle components, variation catalogue and stolen trackers

`sub_144E68150` resolves `CVehicleModComponent` at vehicle slot `30`; `sub_144AB3520` reads the u32 variation key at `+736` and `sub_141244DC0` / `sub_144AB1D70` read the installed mod count and pointer array at `+772` and `+776`, where each entry holds `modInfo*` at `+16` (`slotHash` u32 at `+12`) and `modHash` u32 at `+32`. `sub_14213C900` resolves the variation key in `vehicleVariationMetadata` (`0x14A922F20`, offset base `0x14AB83EC0`, same manager/entry layout as `vehicleMetadata`) and reads the u32 inventory item hash at `data+20` (copied unchanged by `sub_140019DA0`). `sub_144DB6340` resolves `CVehicleCoreComponent` at vehicle slot `13` with the flag bitset tested by `sub_1401A2A90` at `+1664`. `sub_1408A1820` resolves vehicle slot `38`, where `sub_145E8BA40` sets bit 16 (`0x10000`) in the u32 at `+16` to mark persistence. `sub_1450DA490` resolves shared component `33` (`CVehicleInventoryComponent`), where `sub_145DE4A50` stores `invId` (u32) at `+4144` and the 16-byte item GUID at `+4152`; when absent, `sub_143E96110` attaches shared component `33` through `sub_14052A0C0(entityComponentMgr, veh, *(u16*)(veh+192), 33, 1, 1, 1, 1, 5)`. Vehicle registration component slots and offsets for mod, variation, mod count, mod array, mod info, mod slot, mod hash, variation item, core, core flags, persist slot, persist flags, inv slot, invId, invGuid and entity comp flags are `30,736,772,776,16,12,32,20,13,1664,38,16,33,4144,4152,192`.

`sub_14038A330`, `sub_141B32940`, and `r0264 fn_0x369b4` inspect mod slot `0x8C570222` (`Tracker`) for stolen trackers (`BASIC_TRACKER` `0x8BC8BE8D`, `INTEGRATED_TRACKER` `0x3A402C7E`, `ADVANCED_TRACKER` `0xBCD8A25F`, `0x2147FB1C`, `MILITARY_TRACKER` `0x6CFDDD3E`, `AIRCRAFT_TRACKER` `0x499DEBEC`); registered vehicles carry no stolen tracker in slot `0x8C570222`, and `sub_143D1E200(modComp, modHash, 0)` strips an installed tracker mod before snapshot capture.

### Shared inventory registration, CVehicleItemUserData and decorators

In `sub_142EC47E0`, C++ adds an inventory item by creating a transaction (`sub_142EC2410(inv, reasonHash, 0, 0)`), resolving destination container GUID/slot/capacity (`sub_1408F8C70(inv, itemHash, 1, &destList, 0, 0)` with 56-byte entries: GUID at `+0`, capacity i64 at `+32`, slotHash u32 at `+48`), initializing a 552-byte `CAddItemAction` (`sub_142EBA520`, cloning `CVehicleItemUserData*` via vtable `+8` = `sub_140CE0E60` into `+472`, preserved by `sub_141FE5240`), appending via `sub_1415A4F20(tx, action, 0)`, destroying the temporary action via `sub_140BFE920(action, 0)`, verifying `tx+364 > 0`, and submitting via `sub_140DAABA0(inv, &txId, &tx)`. Existing active personal vehicle entries are updated in the same transaction via a 56-byte `CSetUserDataAction` (vtable `0x14655D1A0`, reason at `+16`, flag `1` at `+20`, 16-byte GUID at `+24`, `UserData*` at `+40`) appended through `sub_142ED7E60(tx, action56, 0)`. Each shared inventory node stores its 16-byte GUID at `+32` (`sub_143EABA50`), and `CVehicleInventoryItem` (vtable `0x146396980`, base `CInventoryItem` is 72 B with vtable `0x1463968E0`) embeds the 64-byte `CVehicleItemUserData` inline at `+72` (`sub_142EBB770` stores `0x146396980` at `+0` and `0x14655D0B0` at `+72`; `vtable+56` = `sub_140BC6420` returns `this + 72`, which `sub_1408FA300` clones and `sub_142B23750` reads).

`sub_1419AC230`, `sub_145810040`, `sub_142B23750`, and `r0046` (`fn_0x58fde`, `fn_0x51b3e`, `fn_0x3a1a82`, `fn_0x3b079c`) establish the 64-byte `CVehicleItemUserData` (vtable `0x14655D0B0`, type hash `0xDD245B9C` = `VEHICLE`): state at `+12` (`1`), owner character hash at `+16` (`Player_Jason` `0x072B3FF4` or `Player_Lucia` `0xD058819F` via `sub_1420F4D80(0)`), 32-bit `pvId` at `+20` (matching integer decorator `0x45EEBD7D` read in `sub_1443E9750` -> `sub_142B23750` and set via `sub_14384F980`), persistent `CStoredVehicle` snapshot ID at `+32` (from `sub_14594B040(veh, 0xFFFFFFFF)`, capped at `50` by `sub_144ABDC30` / `sub_14586BC00`), status flags at `+36` (bit `11` `0x800` = active personal vehicle, bit `10` `0x400` = destroyed/impounded, bit `14` `0x4000` cleared on registration), and valid byte `1` at `+56`. Registration inventory offsets for node guid, node userdata, tx count, dest stride, dest cap, dest slot, action size, set action size, userdata size, state, owner, pvId, snapshotId, flags, active byte, decor next, decor key, decor type, decor value and snapshot cap are `32,72,364,56,32,48,552,56,64,12,16,20,32,36,56,8,16,20,24,50`.

Registration hashes for reason, pvDecor, pvBlocked, trackerSlot, jason and lucia are `0x82F1E033 0x45EEBD7D 0xD21F1E31 0x8C570222 0x072B3FF4 0xD058819F`. Stolen tracker hashes in order are `0x8BC8BE8D 0x3A402C7E 0xBCD8A25F 0x2147FB1C 0x6CFDDD3E 0x499DEBEC`.

## Relationship and temperament

Static verification in `game_scarlett_master.exe` (`5e7ac9810622`) established the `g_pPlayerState` (`0x14A94B7A8`, `0x1B8` B allocated in `PlayerState_OnProcessMessage` `0x141DBE7B0`) Lucia & Jason relationship state block and per-character temperament SwissTable. Machine-code disassembly (`objdump`) verified every offset directly against the PE, correcting a 3-byte misalignment present in the offline IDA struct declaration. The following direct calls and tail-jumps are checked in the canonical PE at build time.

| Call site | Destination | Role |
| --- | --- | --- |
| 0x14450FDC0 | 0x142851BD0 | gameRelSetMeter |
| 0x14450FDD0 | 0x142853590 | gameRelSetMode |
| 0x144508923 | 0x145F18400 | gameRelSetCap |
| 0x1445088D3 | 0x145F18420 | gameRelSetFloor |
| 0x14451B670 | 0x142851CA0 | gameRelResetCap |
| 0x14451B680 | 0x142851CC0 | gameRelResetFloor |
| 0x144511A70 | 0x142851E60 | gameRelSetCharMeter |
| 0x1445175E0 | 0x142851EE0 | gameRelGetThreshold |
| 0x144515660 | 0x142851F50 | gameRelIsFull |
| 0x1445043AA | 0x144514DA0 | gameRelBreak |
| 0x144503E7A | 0x144515230 | gameRelLock |
| 0x14451BEA0 | 0x1428535D0 | gameRelOrFlags |
| 0x14450D360 | 0x1428535F0 | gameRelClearFlags |
| 0x14451CE90 | 0x142852070 | gameRelApplyDelta |
| 0x14451CE80 | 0x142852360 | gameRelApplyPairDelta |
| 0x14450FB7E | 0x141B36C20 | gameRelCharRecord |
| 0x144508D78 | 0x14450FB70 | gameRelSetTempScore |
| 0x144508CD6 | 0x14450FBC0 | gameRelSetTempMode |
| 0x144508C86 | 0x14450FBE0 | gameRelSetTempLock |
| 0x144508D2A | 0x14450FBA0 | gameRelSetTempFlag |
| 0x144502023 | 0x1445162C0 | gameRelGetTempTier |

The following RIP-relative global reference is checked against the canonical PE at build time.

| Site | Len | Global | Address |
| --- | --- | --- | --- |
| 0x142851BDE | 7 | g_pPlayerState | 0x14A94B7A8 |

### PlayerState relationship block and character temperament table

In `PlayerState_OnProcessMessage` (`0x141DBE7B0`), `PlayerState_SetMeter` (`0x142851BD0`), `PlayerState_SetMode` (`0x142853590`), `PlayerState_Reset` (`0x142851F70`), `PlayerState_Lock` (`0x142852000`), `PlayerState_Serialize` (`0x142852D90`), and `PlayerState_CopyMeterBlock` (`0x142852BC0`), `g_pPlayerState` stores the active character ID (`u32`) at `+0x138` (`312`), tunables pointer at `+0x140` (`320`), character SwissTable group count (`u32`), entry count (`u32`), and groups pointer at `+0x148/+0x14C/+0x150` (`328,332,336`), and the 32-byte Lucia & Jason relationship block at `+0x178..+0x197`: flags (`u32`) at `+0x178` (`376`), meter (`i32`, `0..100`, initialized to `36`) at `+0x17C` (`380`), Jason's sub-meter (`i32`) at `+0x180` (`384`), Lucia's sub-meter (`i32`) at `+0x184` (`388`), meter cap (`i32`, default `100`) at `+0x188` (`392`), meter floor (`i32`, default `0`) at `+0x18C` (`396`), broken flag (`u8`) at `+0x190` (`400`), locked flag (`u8`) at `+0x191` (`401`), and relationship mode (`i32`, default `1`, modes `0..3` tested by `0x144515690..0x144515730` and `0x142852360`) at `+0x194` (`404`). `sub_140BF0580` and `0x145F184B0` clamp `mode` into HUD range `0..2` (`mode > 1 ? 2 : mode`). `sub_14284A8F0` returns status mask `broken | (locked ? 2 : 0)`. `PlayerState_SetMeter` and `PlayerState_SetMode` bail out while `broken != 0` or `locked != 0`, and reset both `+0x180` and `+0x184` to zero when updating. `PlayerState_SetMeter` uses default reason hash `0xC401B1A5` when `reasonHash == 0` and dispatches the notification event through `qword_14AB7F658`. PlayerState offsets for activeId, tunables, charGroups, charCount, charPtr, flags, meter, jasonMeter, luciaMeter, cap, floor, broken, locked and mode are `312,320,328,332,336,376,380,384,388,392,396,400,401,404`.

`sub_141B36C20`, `sub_1451CCAF0`, `sub_140C18350`, `sub_141DBE9F0`, and `0x14450FB70..0x14450FBE0` traverse the SwissTable at `g_pPlayerState+0x148/+0x150`: each group has stride `5904` (`0x1710`) with 16 signed control bytes at `+0..+15` (occupied when `(ctrl & 0x80) == 0`) followed by 16 slots of stride `368` (`0x170`) starting at `+16`. Each slot stores its `u32` SwissTable lookup key at `+0` and the character record `rec` at `+8`: `pedHandle` (`u32`, `0x1FFFF` invalid) at `rec+0`, character name hash (`u32`, `0x257E5BAC` = `"Jason"`, `0x2FE5AF54` = `"Lucia"` per `sub_144FC2180` / `0x142851DF0` / `0x142851E60`) at `rec+4`, kind (`u32`, `0` named / `1` local player) at `rec+8`, character ID (`u32`) at `rec+12`, temperament mode (`i32`) at `rec+320` (`+0x140`), temperament score (`float`) at `rec+324` (`+0x144`), temperament lock state (`i32`, `3` = locked in `sub_142848910`) at `rec+328` (`+0x148`), temperament flag (`u8`) at `rec+332` (`+0x14C`), secondary flag (`u8`) at `rec+333` (`+0x14D`), and third flag (`u8`) at `rec+340` (`+0x154`). `sub_1451CCC70` maps temperament score to tiers `2..7`, and `sub_140BF0860` maps tiers `2..7` via `dword_1466289F0` (`0,1,2,3,4,4`) into HUD temperament icon slots. Character SwissTable layout for groupStride, slotsOffset, slotStride, recOffset, pedHandle, charHash, kind, charId, tempMode, tempScore, tempLock, tempFlag, tempFlag2 and tempFlag3 are `5904,16,368,8,0,4,8,12,320,324,328,332,333,340`. Relationship character hashes for jason, lucia, playerJason and playerLucia are `0x257E5BAC 0x2FE5AF54 0x072B3FF4 0xD058819F`. Temperament HUD tier map for tiers two through seven is `0,1,2,3,4,4`.

## BuckMe banking accounts

Static verification in `game_scarlett_master.exe` (`5e7ac9810622`), Story Mode scripts `r0027_973ba46b8bfc304b`, `r0069_947d998bd81f7ac1`, `r0046_d2601e252151e04b`, `r0049_2cc10383b818622e`, `r0175_08406376b91986a4`, and `r0569_cb466d0841607aec`, and the localized UI strings in `data.rpf` (`#965`) established that BuckMe is the in-game Fleeca Bank mobile banking system stored under the shared inventory root `SP_PLAYER` (`0x48C58E62`) in four containers: `BANK_CHECKING` (`0x33D93B8C`, cash group `0x545AA73A`, holding up to 8 upgradeable checking tiers), `BANK_SAVINGS` (`0x3CC125DE`, cash group `0x3CC9BCDC`, BuckMe Family Savings), frozen checking (`0xB26AD4A1`, swapped with `BANK_CHECKING` by `r0027` at `0x96F428`/`0x96FCDF` when `BANK_ACCESS` `0x35FBEA7B` toggles), and pending incoming payments (`0x72151AC3`, drained into `BANK_CHECKING` at `0x9C2A3A`). The following direct call and RIP-relative global reference are checked in the canonical PE at build time.

| Call site | Destination | Role |
| --- | --- | --- |
| 0x140B7C959 | 0x140B1EF00 | gameCashGroupSum |

| Site | Len | Global | Address |
| --- | --- | --- | --- |
| 0x143338D41 | 7 | inventoryCatalogue | 0x14ABB75A0 |

### Inventory catalogue, per-group balance sums and native funding

`sub_140B7C940` (`cashOtherGroups`) sums `sub_140B1EF00(inv, 0x7C407083, 0x545AA73A)` (checking) and `sub_140B1EF00(inv, 0x7C407083, 0x3CC9BCDC)` (savings); calling `sub_140B1EF00` directly yields independent authoritative 64-bit native balances for checking and savings even when both hold funds simultaneously.

In `sub_140B1ED80`, `sub_142EB6BB0`, `sub_143338D40`, `sub_143338DB0`, and `sub_142EB7690`, `inventoryCatalogue` (`0x14ABB75A0`) stores three sorted binary-search tables: item metadata at `+88/+96` (stride `104` B, key at `+0`, limit array pointer at `+72`, limit count `u16` at `+80`, each 16-byte limit holding `u64` capacity at `+0` and `u32` slot hash at `+8`, default fallback slot `0xD7E2CFCA`), path descriptors at `+152/+160` (stride `32` B, key at `+0`, `u32[2]` `(itemHash, slotHash)` step array at `+16`, step count `u16` at `+24`, wildcard child item `0x1B3EA79E`), and group descriptors at `+176/+184` (stride `32` B, key at `+0`, `u32` path-key array at `+16`, path count `u16` at `+24`). Walking `SP_PLAYER` alongside the live catalogue discovers every BuckMe checking, savings, frozen, and pending account node, its 16-byte GUID (`node+32`), its cash slot hash, and its native balance cap.

When a `CURRENCY_CASH` (`0x7C407083`) child stack already exists under the target BuckMe account, editing its 64-bit quantity at `stack+24` updates the balance immediately (including values above a starter tier's `$5,000` cap or withdrawing from Family Savings, bounded to `0..0x7FFFFFFF` to avoid signed 32-bit script overflow as in `r0069 fn_88b29`) and verifies against `gameCashGroupSum` and `cashTotal`. When an account is empty (`$0`, no `CURRENCY_CASH` stack yet), `sub_142EBA520` (`gameRegAddActionInit`) accepts `userData = NULL` (`sub_141477510` explicitly checks `a3 != 0`), allowing a native `CInventory` `CAddItemAction` transaction (or reward template `0x42B5AA6A` for single-account checking) to materialize a genuine `CURRENCY_CASH` child node before adjusting it to the requested amount. BuckMe containers for checking, savings, frozen and pending are `0x33D93B8C 0x3CC125DE 0xB26AD4A1 0x72151AC3`. BuckMe cash groups for checking, savings and wildcard step are `0x545AA73A 0x3CC9BCDC 0x1B3EA79E`. Inventory catalogue offsets for items, itemCount, itemStride, limitPtr, limitCount, limitStride, limitSlot, paths, pathCount, pathStride, groups, groupCount, groupStride, vecPtr and vecCount are `88,96,104,72,80,16,8,152,160,32,176,184,32,16,24`.

## Vehicle ownership and stolen status

Static verification and PE disassembly (`objdump`) in `game_scarlett_master.exe` (`5e7ac9810622`) established how spawned vehicles acquire stolen status and how `CGameOwnershipComponent` (shared component slot `30`, pool `0x1499AAED0`, resolved by `sub_144FC0920` / `sub_141967A40` via `ymmword_14ABBF3B0 + 568 * type + 86`, `86 - 56 = 30`) tracks ownership and theft flags.

In `sub_143011D30` (the debug vehicle spawner `spawnVehicle` models), the creation callback `sub_143011FA0` attaches shared component `30` and sets bit `1` (`0x02`, `HAS_BEEN_OWNED_BY_PLAYER`) in the `u32` flags word at `+224` (`+0xE0`). Because `spawn.js` uses `gameNoop` callbacks, spawned vehicles start without `CGameOwnershipComponent` (all ownership flags zero); when the player enters (`sub_141C8D7F0`) or starts (`sub_144ACA380`) the vehicle, `sub_143016560` calls `sub_144FC0DB0` and sets bit `3` (`0x08`, `IS_STOLEN`) plus submits a theft crime, and even when bit `1` alone is set, `sub_1440B0D00` still flags an unowned vehicle entry with bit `1` (`0x02`, `"Stolen"` `0x18A68431` in `sub_1440B3C50`) unless bit `2` (`0x04`, `CANNOT_BE_STOLEN`, toggled inverted by `sub_143C1C010`) is set, after which `sub_141967AB0` mirrors that entry flag back into `+224` bit `3` (`0x08`). In addition, vehicles whose variation metadata includes a tracker mod in `CVehicleModComponent` slot `0x8C570222` (`Tracker`) trigger tracker alerts (`sub_141C39F70` -> `sub_145925330` -> `sub_1440B3B20` / `sub_14038A330`) and mod-shop rejection (`sub_142B23260`) until stripped via `sub_143D1E200` (`gameRegVehModRemove`, which invokes `sub_143818960` -> `sub_1400F7440` and clears `CTransportComponent` `+20` bit `5` `0x20`).

`sub_14213B5B0` (at `0x14213B600..0x14213B637`), `sub_144A9CB40`, and `sub_143016560` synchronously attach `CGameOwnershipComponent` via `sub_14052A0C0(entityComponentMgr, veh, *(u16*)(veh+192), 30, 1, 1, 1, 1, 5)` (`gameRegEntityAddComp`, verified at `0x14213B632` with `r9d = 0x1E` at `0x14213B614`). Across `sub_143011FA0`, `sub_14213B6F0` (`0x12C6863A44A5C057`, `SET_VEHICLE_HAS_BEEN_OWNED_BY_PLAYER`), `sub_143C1C010` (`0x61DEA2C9752A9062`, inverted bit `2` `0x04`), `sub_144A9CFF0` (`0x200DA36593CD037E`, `SET_VEHICLE_IS_STOLEN`, bit `3` `0x08`), `sub_144AA6DE0` (`0x14E9193CDDCCA2CF`, `IS_VEHICLE_STOLEN`, verified at `0x144AA6E19`), `sub_14213B5B0` (`0x02AFE25D3E7BD0BF`, inverted bit `6` `0x40`, checked by police stolen recognition `sub_143018F50`, witness crime `sub_143016C20`, and NPC owner assignment `sub_1440B09A0`), `sub_143BF3500`, and `sub_1406033B0` (`0x1406033FC..0x14060341B`): `CGameOwnershipComponent` stores the masked entity backpointer at `+8`, ownership history count (`u32`) at `+20`, history entry array pointer at `+24` (stride `48` B, entry flags `u8` at `+36` where bit `1` `0x02` is `"Stolen"`), ownership flags (`u32`) at `+224`, and a flag-change delegate at `+232/+248/+256` invoked as `(*(fn)(comp+256))(comp+232, bitIndex)` whenever `(*(u64*)(comp+232) | *(u64*)(comp+248)) != 0`. Vehicle ownership attach call site, slot mov site, stolen getter site and history check site are `0x14213B632 0x14213B614 0x144AA6E19 0x1406033FC`. Vehicle ownership offsets for slot, owner, histCount, histArray, histStride, histFlags, flags, listenerA, listenerB, listenerFn and compFlags are `30,8,20,24,48,36,224,232,248,256,192`.

## Mission surface, markers, objectives and progression

Static verification in `game_scarlett_master.exe` (`5e7ac9810622`), `common.rpf#267` (`CMissions`, 145 Story Mode missions), and Story Mode scripts `r0069_947d998bd81f7ac1` (Pause / Progress / Replay UI), `r0552_0cb4ad0f8360f51b` (Instanced Mission Manager), and `r0027_973ba46b8bfc304b` (shared mission flow / replay launcher) established the active objective/breadcrumb UI provider, instanced mission state container, UI script event bus, direct script event dispatcher, mission catalogue, 3D gameplay marker manager, and polymorphic blip sources. The following direct calls and tail-jumps are checked in the canonical PE at build time.

| Call site | Destination | Role |
| --- | --- | --- |
| 0x14232B941 | 0x1410FBF80 | gameMissionTextGet |
| 0x1428BB591 | 0x14289E1E0 | gameMissionCurrentStat |
| 0x1412CB115 | 0x1412CB120 | gameMissionScriptEvent |
| 0x1427DD347 | 0x141B96760 | gameMissionUiPostEvent |
| 0x141A1B3A8 | 0x141540FD0 | gameMissionGcResolve |
| 0x1444D0C9A | 0x1444D0BF0 | gameMissionUiLaunchApp |
| 0x1444CD37A | 0x1444D0D80 | gameMissionUiCloseApp |

`gameMissionIsUnlocked` (`0x14238E4C0`) is registered through the native table rather than a direct call site; the builder checks its internal `mov edx, 0x88B7A27F` instruction and its two `CStatsMgr` helper calls directly in the PE. Mission unlock check sites for statKeyMov, statKeyHash, initCall, initTarget, testCall and testTarget are `0x14238E4D1 0x88B7A27F 0x14238E4DC 0x1401807D0 0x14238E4E4 0x14332FAD0`.

The following RIP-relative global references are checked against the canonical PE at build time.

| Site | Len | Global | Address |
| --- | --- | --- | --- |
| 0x14026BB00 | 7 | g_ObjectivesDataProvider | 0x149E24DE8 |
| 0x1444D1120 | 7 | g_UIScriptEventMgr | 0x149E249A8 |
| 0x142896F49 | 7 | g_CMissions | 0x147BDBFF0 |
| 0x14224B928 | 7 | g_GameplayMarkerMgr | 0x149AA53B0 |
| 0x142D0E8BC | 7 | g_GameplayMarkerPool | 0x147C30A20 |
| 0x141A1B1D8 | 6 | g_ScriptDataContainers | 0x149E24948 |
| 0x1444F8CAA | 7 | WM_VT_BLIPSRC_AREA | 0x1466247C0 |
| 0x142D13F07 | 7 | WM_VT_MARKER_CONTENT | 0x146354200 |

### Objectives provider, instanced mission container and script threads

`sub_14026BB00`, `sub_141A984E0`, `sub_142396D40`, `sub_141A309E0`, `sub_142396E60`, and `sub_142396E80` read `*g_ObjectivesDataProvider` (`0x149E24DE8`, `uiObjectivesDataProvider`, 1336 B, reflected `0x146877FC8`): breadcrumb count (`u32`) at `+28`, `BreadcrumbItem**` array at `+32` (each 56-byte `BreadcrumbItem`, reflected `0x146877E68`, stores `u32 State` at `+48`: `0` = pending, `1` = active, `2` = completed), `char ObjectiveString[512]` at `+304`, `char TransportString[512]` at `+816`, `s32 displayTimerMs` at `+1328`, `u8 BreadcrumbsEnabled` at `+1332`, and `u8 ShowObjective` at `+1333`. Objectives provider offsets for breadcrumbCount, breadcrumbs, breadcrumbState, objectiveText, transportText, displayTimer, breadcrumbsEnabled and showObjective are `28,32,48,304,816,1328,1332,1333`.

`sub_141A1B1C0`, `sub_1459D4340`, `sub_141CB7F30`, `sub_1406B19E0`, and `sub_143E01410` traverse `g_ScriptDataContainers` (`0x149E24948`, inline SwissTable `{u32 groupCount at +0, void *groups at +8}`, group stride `400` B with 16 control bytes followed by 16 slots at `+16`, slot stride `24` B storing `{u32 nameHash at +0, void *wrapperPlus8 at +8}`). Looking up `0xA8CAC2A0` (`joaat_raw("QuitInstancedMission")`) yields `wrapperPlus8`, whose script GC handle sits at `+1216` (`v7 + 1224` on the outer wrapper) and resolves through `gameMissionGcResolve` (`0x141540FD0`) to the live `QuitInstancedMission` script object populated by `r0552` (`0x1953B..0x19A2C`). Each `scrString*` stores `u32 byteLen` at `+8`, `u8 flags` at `+20`, and either a heap `char*` (when `(flags & 4) != 0`) or inline bytes at `+40`. Script data container offsets for groupCount, groups, groupStride, slotsOffset, slotStride, wrapperOffset, gcHandleOffset, scrStrLen, scrStrFlags and scrStrData are `0,8,400,16,24,8,1216,8,20,40`. QuitInstancedMission object offsets for visible, anyEnabled, quitEnabled, quitText, skipEnabled, skipText, restartStageEnabled, restartStageText, restartMissionEnabled, restartMissionText, header and subHeader are `24,25,26,32,40,48,56,64,72,80,88,96`.

In `scrThread_Reset` (`0x141C18340`) and `GtaThread_Update` (`0x1429D1780`), each `scrThread` in `sm_Threads` stores its `u32` script program hash at `+696` (`+0x2B8`), `u8` state at `+836` (`+0x344`, `1` = running), `u32` thread ID at `+840` (`+0x348`), and `u8` paused byte at `+925` (`+0x39D`). Script thread offsets for scriptHash, state, threadId and paused are `696,836,840,925`.

### UI event channels, instanced mission actions and mission catalogue

`sub_141B96760` (`gameMissionUiPostEvent`) and `sub_144035E90` inspect `*g_UIScriptEventMgr` (`0x149E249A8`): immediate registered script callbacks reside in a SwissTable at `+56/+64` (group stride `208` B, 16 slots at `+16`, slot stride `12` B `{u32 channelHash, u32 gcClosureHandle, u32 threadId}`), while queued channel rings reside at `+40/+48` (group stride `528` B, 16 slots at `+16`, slot stride `32` B). Posting a 24-byte `UIScriptEvent` `{u32 eventTypeHash, u32 intParam, u32 hashParam, u32 pad, u64 pad}` synchronously invokes a registered callback (returning `2` if consumed, `1` if unhandled) or enqueues it. UI script event manager offsets for cbGroupCount, cbGroups, cbGroupStride, cbSlotsOffset, cbSlotStride, qGroupCount, qGroups, qGroupStride, qSlotsOffset and qSlotStride are `56,64,208,16,12,40,48,528,16,32`.

In `r0069` (`0x06B154..0x06B427`) and `r0027` (`sec_30[0x6A12]`), Pause Menu mission actions translate UI `ITEM_SELECTED` (`0xB841988C`) events on `PAUSE_MENU` (`0x01C46AD2`) into a direct native script event dispatched via `sub_1412CB120` (`gameMissionScriptEvent`) with `eventTypeHash = 0x051155B6` and 4-byte `u32` payload: `1` = `RestartStageForInstancedMission` (`0x1BA4EF77`), `2` = `RestartInstancedMission` (`0x686063B4`), `3` = `QuitInstancedMission` (`0xC9738CD6`), and `4` = `SkipStageForInstancedMission` (`0xB0D1F534`). Dispatching `0x051155B6` directly bypasses the Pause Menu UI requirement while remaining identical to the Pause Menu handler. Switching or replaying any of the 145 Story Mode missions in `r0069` (`0x1D78FD..0x1D7A20` -> `0x049E46` -> `r0027::0x7A9C68`) launches `PROGRESS_MENU` (`0x14B6FFAA`) via `gameMissionUiLaunchApp` (`0x1444D0BF0`), posts `ITEM_SELECTED` with `hashParam = missionIdHash` on `PROGRESS_MENU`, and confirms with `ITEM_SELECTED` + `FeedAccept` (`0x98401679`) on `Feed` (`0x6BAD79F2`). Mission event and UI hashes for instancedActionEvent, quitContainer, pauseMenu, progressMenu, feed, feedAccept, itemSelected, taskLog, mapMenu, restartStageUi, restartMissionUi, quitMissionUi and skipStageUi are `0x051155B6 0xA8CAC2A0 0x01C46AD2 0x14B6FFAA 0x6BAD79F2 0x98401679 0xB841988C 0xB7B05AC4 0x7EE5DFB9 0x1BA4EF77 0x686063B4 0xC9738CD6 0xB0D1F534`.

`sub_142896F20`, `sub_141787C50`, and `CMissions` reflection (`0x146997F88`) read `*g_CMissions` (`0x147BDBFF0`): `CMission** items` at `+32` and `u16 count` at `+40`. Each 32-byte `CMission` holds `u32 UniqueMissionIndex` at `+8`, lowercase-JOAAT `u32 MissionId` at `+12`, `u32 DescriptionHash` at `+16`, and `u32 TextureNameHash` at `+24`. CMissions catalogue offsets for items, count, uniqueIndex, missionId, descriptionHash and textureHash are `32,40,8,12,16,24`.

### 3D gameplay markers and polymorphic blip sources

`sub_142D0F010`, `sub_142D0EBB0`, `sub_142D0F530`, and `0x14224B928` traverse `*g_GameplayMarkerMgr` (`0x149AA53B0`, 72 B): active markers reside in a SwissTable at `+0/+8` (group stride `272` B, 16 slots at `+16`, slot stride `16` B `{u32 markerId, markerObj*}`), where each 80-byte `markerObj` from `*g_GameplayMarkerPool` (`0x147C30A20`) stores `wmGameplayMarkerContent*` (vtable `WM_VT_MARKER_CONTENT` `0x146354200`) at `+64`. A chained bucket table at `+48/+56` maps `blipId % bucketCount` nodes `{u32 blipId at +0, float alpha at +4, node *next at +8}` for markers linked to radar blips. Gameplay marker offsets for groupCount, groups, groupStride, slotsOffset, slotStride, markerContent, blipBuckets, blipBucketCount, nodeAlpha and nodeNext are `0,8,272,16,16,64,48,56,4,8`.

`sub_14232B930` and blip source constructors (`WM_VT_BLIPSRC_COORD` `0x1466E0090`, `WM_VT_BLIPSRC_OBJREF` `0x146624F30`, `WM_VT_BLIPSRC_AREA` `0x1466247C0`) establish blip text and extended source fields: `wmFwuiBlip` stores `const char *nameOverride` at `+192` and `u32 nameHash` at `+200` (resolved via `gameMissionTextGet(nameHash, 1)` when `nameOverride` is null); `wmBlipObjRefSource` stores `fwEntity*` at `+32` (world position decoded from sector-packed `entity+0x70`); and `wmBlipAreaSource` (80 B) stores world `vec4 position` at `+32`, `float radius` at `+48`, `u16 arcDeg` at `+64`, and `u8 shape` at `+66`. Blip extension offsets for nameOverride, nameHash, objRefEntity, areaPos, areaRadius, areaArc and areaShape are `192,200,32,32,48,64,66`.

## Vehicle repair

Static verification and PE disassembly in `game_scarlett_master.exe` (`5e7ac9810622`) established the native `CVehicle::Fix` ECS repair pipeline registered on `qword_1499A9F80` (`sub_143910450`, `0x143918286..0x143918750`), fuel tank refill (`sub_1430119E0` -> `sub_143D2E580` -> `sub_14004A980`), and multi-layer vehicle wash (`sub_144AA4B50`). The following direct calls and tail-jumps are checked in the canonical PE at build time.

| Call site | Destination | Role |
| --- | --- | --- |
| 0x144A9D7B0 | 0x141D1B1C0 | gameVehFix |
| 0x143011AD2 | 0x143D2E580 | gameVehRefillFuel |
| 0x144AA4BB5 | 0x140967B90 | gameVehSetDirtLayer |
| 0x144AA4C05 | 0x140967370 | gameVehSetWetness |
| 0x144AA4C17 | 0x14506FDA0 | gameVehSetMud |
| 0x144AA4C29 | 0x14506FE30 | gameVehSetDust |
| 0x144AA4C40 | 0x14506FEA0 | gameVehSetGrime |

### ECS repair pipeline, fuel tank refill and graphics wash

`VEHICLE::SET_VEHICLE_FIXED` (`sub_144A9D780`, script native wrappers `sub_144A8EAB0` and `sub_144A93300`), the player/vehicle heal cheat (`sub_1430119E0`, calling at `0x143011AA0`), network repair (`sub_144C78930`), and shop/mission repair (`sub_145A9E3E0`) all enter `CVehicle::Fix` (`0x141D1B1C0`, `gameVehFix`). When shared slot `21` (`CDamageComponentVeh`) is present, `0x141D1B1C0` stamps `*(u32*)(dmg + 616) = g_GameTimeMs` via `sub_145EF43C0` (`0x145EF43C6`), then tail-jumps to `sub_145B65960`, which safely checks each optional component and lock-free enqueues the vehicle into `qword_1499A9F80` (`sub_144E7C6D0` -> `sub_140054D50`):

- **Stage 0** (`[+0x110]` -> `sub_145DB04C0`, `CVehiclePhysicsComponent` slot `0`): resets physics/collision deformation arrays (`+296/+312`), surface damage bitfields (`+784` via `sub_1407CC4A0`), and fragment transforms.
- **Stage 1** (`[+0x108]` -> `sub_141E1F480`, `CVehiclePhysicsComponent` slot `0`): repairs wheels/tires (`sub_145DB09B0`), extinguishes fires and clears wrecked flag `*(u8*)(veh + 236) &= ~0x80` (`sub_145DAFF80` at `0x145DAFFC1`), clears bullet holes/VFX/decals/deformation (`sub_145BD3C80` + `sub_141B5D690`), resets visual/body/rotor flags (`sub_1458D96D0`), fixes all broken windows (`sub_143D6A780`), repairs breakable/detachable parts (`sub_143D6C7C0`), clears all 11 vehicle status indicators and driver damage (`sub_145B64CC0`), repairs every engine in `CVehicleEngineComponent` (`sub_145B51320`: copies `EngineSimRec+216` max health to `+220`, clears `+224`, `+237`, `+196`, `+204`, `+238`, `+252`), fixes lights (`sub_143D56B30`), control failures (`sub_143D33010`), per-bone panel damage (`sub_1437EDF80`), fragments (`sub_145A01A30`), and suspension/attachments (`sub_143D68110`).
- **Stage 2** (`[+0x118]` -> `sub_145925DD0`, `CVehicleDoorComponent` slot `15`): repairs and reattaches all doors, clears the door-damaged flag on `CDamageComponentVeh`, and zeroes door damage counters.
- **Stage 3** (`[+0x120]` -> `sub_1456F0E80`, `CDamageComponentVeh` slot `21`): clears wrecked bit `*(u8*)(dmg + 16) &= ~1` (`0x1456F0E8E`) and `+687/+688`, then calls `CDamageHandlerVeh::Fix` (`sub_1456F0EB0`) to reset per-part damage, recompute `damageFraction = 0.0`, clear attacker attribution, run vehicle-kind fixups, extinguish fires, and dispatch `VehicleFixed` event `594`.
- **Stage 4** (`[+0x128]` -> `sub_143D52000`, `CVehiclePhysicsComponent` slot `0`): resets physics/collision deformation on the vehicle and attached trailer.

Immediately after calling `CVehicle::Fix`, `sub_1430119E0` (`0x143011AA5..0x143011ADF`) resolves `CVehicleEngineComponent` (vehicle slot `18`, 536 B pool elements per `sub_145B086B0`), reads fuel tank count at `+196` (`+0xC4`) and array pointer at `+200` (`+0xC8`, stride `20` B: `float max` at `+0`, `float current` at `+4`, `u8 refilled` at `+17`), and calls `gameVehRefillFuel` (`0x143D2E580` -> `0x14004A980`) on each tank.

`sub_144AA4B50` washes all weathering/dirt layers on `CVehicleGraphicsComponent` (vehicle slot `22`, 224 B pool elements per `sub_141D251E0`, masked owner at `+8`): calling `gameVehSetDirtLayer(gfx, 0.0f, 0, 0, 1, NULL)` (`+164`) and layer `2` (`+172`), clearing the four lock bytes at `+63..+66` (`sub_143D3B2E0..310`), calling `gameVehSetWetness` (`+176`), `gameVehSetMud` (`+180`), `gameVehSetDust` (`+184`), and `gameVehSetGrime` (`+188`), each marking the vehicle custom shader dirty via `sub_1450B6BD0`. Vehicle repair check sites for vehWrecked, dmgWrecked, dmgLastFixed, fuelCount, fuelArray, engMaxHealth and engHealth are `0x145DAFFC1 0x1456F0E8E 0x145EF43C6 0x143011AB5 0x143011AC0 0x145B5134D 0x145B5135B`. Vehicle repair flag offsets for vehFlags, dmgFlags and dmgLastFixedMs are `236,16,616`. Vehicle repair engine offsets for fuelCount, fuelArray, fuelStride, fuelMax, fuelCur, engCount, engArray, engStride, engMaxHealth, engHealth and engDamaged are `196,200,20,0,4,236,240,288,216,220,237`. Vehicle repair graphics offsets for gfxSlot, gfxMinSize, gfxOwner, lockDust, lockWetness, lockMud, lockGrime, dirt0, dirt2, wetness, mud, dust and grime are `22,224,8,63,64,65,66,164,172,176,180,184,188`.

To reproduce the static analysis from mod/, run the following.

```bash
python3 triage/deep/dumpfn.py --code-only --max 5000 1452AE150 141A57430 1447985C0 142B88590 144E25990 141C581A0 142518FE0
objdump -d -Mintel --start-address=0x1447986cb --stop-address=0x1447986de ../game/game_scarlett_master.exe
```
