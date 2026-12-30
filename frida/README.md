# Scarlett Frida interface

Load [scarlett.js](scarlett.js) directly. It includes the build profile, model classes, search tables and RPC methods. It has no runtime imports. The editable sources are [core.js](core.js), [entities.js](entities.js), [world.js](world.js), [stores.js](stores.js), [commands.js](commands.js), [bank.js](bank.js), [shop.js](shop.js), [gameplay.js](gameplay.js), [combat.js](combat.js), [autopilot.js](autopilot.js), [registration.js](registration.js), [buckme.js](buckme.js), [relationship.js](relationship.js), [mission.js](mission.js), [spawn.js](spawn.js), [saves.js](saves.js), [wine-calls.c](wine-calls.c) and [api.js](api.js).

From `mod/`, attach to the PID of your local title process.

```bash
frida -p "$PID" -l frida/scarlett.js
```

For a remote Gadget session, run this from the directory containing `scarlett.js`.

```bash
frida -R -F -l ./scarlett.js
```

`-F` selects the frontmost target. The separate `-l` option loads the JavaScript file. If `typeof scarlett` returns `"undefined"`, check the load option, path and startup errors. A loaded agent exposes `scarlett` even if it cannot identify the game image. Individual RPC methods are available as `rpc.exports.status()`, for example.

In the Frida REPL, first check the image and the available methods.

```js
scarlett.status()
scarlett.help()
scarlett.search("findings", "D-013")
scarlett.classInfo("CVehicle")
```

The agent looks for the named PE module, the preferred base, then the named file mapping under Wine. It verifies the PE header, code and exception-table samples, PDB GUID and variant marker. `expectedSha256` identifies the corresponding file on disk. A process image contains relocations, so the agent does not hash the live image. If Wine mapped the header anonymously, use `scarlett.bind("0x...")` with that run's PE base from the Wine loader log. A different build fails validation. Static catalogue queries still work when unbound.

## Use entity lists in the REPL

Each list returns a page. Its `items` field is an ordinary JavaScript array. Use `scarlett.now` to read a page immediately, even when you have called `startFrames()` or the game is between frames. Store the result on `globalThis` to reuse it across REPL inputs.

```js
globalThis.page = scarlett.now.listEntitiesInRange(200, {types:["vehicle"]})
page.items.map(v => [v.handle, v.vehicleClass, v.distance])
globalThis.boats = page.items.filter(v => ["BOAT", "CANOE"].includes(v.vehicleClass))
boats[0]?.position
page.originSource
```

`scarlett.now` includes `listEntities`, `listEntitiesInRange`, `nearbyVehicles`, `listPlayers`, `findByClassName` and `findByExactClassName`. Direct reads can race game updates. Treat the returned data as a snapshot and get a new page after respawn. Handles from earlier pages may have expired.

Range queries try the current player on every call. If the registered player has disappeared during respawn, they use the rendered camera until the player returns. Check `page.origin` and `page.originSource` (`"player"`, `"camera"` or `"explicit"`). If both are missing, specify `{origin:{x,y,z}}` or use `scarlett.now.listEntities()` without a radius. Unfiltered lists need no player or camera. Gameplay commands still require the local player.

The normal `scarlett.listEntities*` methods also return pages immediately by default. Only an explicit `scarlett.startFrames()` queues reads. In that mode the CLI can show `{}` for a pending Promise. Use `scarlett.now` for direct access or save the completed frame result with a callback.

```js
scarlett.startFrames()
scarlett.listEntitiesInRange(100).then(p => { globalThis.page = p; console.log(p.items.length) }).catch(console.error)
```

In an async function, `const {items} = await scarlett.listEntities()` works in both modes. `scarlett.cmd` returns the same value or Promise and also prints the eventual result of asynchronous calls. Check `scarlett.status().frameReads` for the read mode. `scarlett.stopFrames()` cancels pending jobs and restores direct reads.

## Gameplay commands

Run these one at a time during unpaused gameplay. The tested CLI rejects top-level `await`. In an async JavaScript function, use `await scarlett.teleport(x, y, z)` to get the return value. Python RPC exposes `teleport`, `teleport_to_entity`, `blow_up_vehicle` and `blow_up_boat`.

Find an unsigned handle first. Vehicles include `vehicleClass`, `handle`, `position` and `distance`. Each vehicle page is sorted by distance. Pass the returned `next` as `cursor` to continue.

```js
scarlett.cmd.player()
scarlett.cmd.nearbyVehicles(150)
scarlett.cmd.nearbyVehicles(300, {boatsOnly:true})
scarlett.cmd.listEntitiesInRange(100, {types:["ped", "object"], limit:20})
```

Replace `x, y, z` with a known clear destination and `handle` with a current handle from the list. Each line is a separate example.

```js
scarlett.cmd.teleport(x, y, z)
scarlett.cmd.teleportToEntity(handle)
scarlett.cmd.teleportToEntity(handle, {x:0, y:0, z:0})
scarlett.cmd.blowUpBoat(handle)
scarlett.cmd.blowUpVehicle(handle)
scarlett.stop()
```

Teleport moves the local ped on foot or the current vehicle when seated. It accepts three world coordinates or a position object. Entity teleport reads the target on the executing frame and adds a world offset of `{x:3, y:0, z:0.5}` by default. A zero offset requests the exact position and can overlap the target. Neither command checks for clear ground, water level or loaded collision. The result includes the position read immediately after the call.

Both teleport commands clear the moved entity's full linear velocity (including fall speed) after the warp and preserve its angular velocity. Check `velocityReset` and `velocity` for the immediate readback. A warp can still complete when the physics component is unavailable. In that case the result includes `velocityReset:false` and `velocityError`. Gravity can accelerate the entity again on the next step. Any separate fall-damage state is unchanged.

`blowUpBoat` accepts BOAT and CANOE. `blowUpVehicle` accepts any vehicle, including the player's own. Both require an explicit handle. A traffic vehicle can have no damage component until an explosion occurs. The command requests the model's effects once, waits up to eight frames for a missing component, and gives a new component three more frames to initialize. It verifies the handle and owner before writing the damage fraction, then checks health two frames later. See [the IDA evidence](command-evidence.md).

Check `damageStatus` and `health` on each result. A value of `no-component` means the game never assigned a damage component during the wait. With `health-restored`, the game overwrote the damage after the write. A live test detected a matching explosion and restored health on the same car. An explosion can leave a vehicle driveable.

Teleport and vehicle commands automatically attach the frame listener and leave the read mode unchanged. They reject stale handles, mismatched code and paused gameplay. Use `scarlett.stop()` to detach listeners and cancel pending jobs. Already executed changes are not undone.

### Wanted levels and doors

Run each example separately. Use `scarlett.cmd` to print delayed results.

```js
scarlett.wanted()
scarlett.cmd.setWantedLevel(3)
scarlett.cmd.clearWanted()
scarlett.cmd.neverWanted(true)
scarlett.cmd.neverWanted(false)
scarlett.cmd.lockWantedLevel(2)
scarlett.cmd.lockWantedLevel(false)
scarlett.listDoors(75)
scarlett.cmd.openDoor(handle)
scarlett.cmd.closeDoor(handle)
scarlett.cmd.openAllDoors()
scarlett.cmd.openAllDoors(75)
scarlett.cmd.doorsAlwaysOpen(true)
scarlett.cmd.doorsAlwaysOpen(false)
scarlett.cmd.openVehicleDoors()
scarlett.cmd.closeVehicleDoors(vehicleHandle)
scarlett.cmd.repairActiveVehicle()
scarlett.cmd.repairActiveVehicle({wash:false, refuel:false})
scarlett.cmd.repairVehicle(vehicleHandle)
```

Levels range from 0 to 6. A one-time set or clear releases the lock. The lock rechecks the local player after respawn. Setting a high level through the game may raise its wanted cap. Check `verified` for the immediate result.

The world scan requests motion for streamed object doors in batches. A target accepted by the controller can still be overridden by a script or blocked by collision. This leaves lock flags alone. Continuous mode scans again as doors stream in. Vehicle commands default to the occupied vehicle and report requested and skipped IDs. Check `scarlett.status()` for `heldDoors`, `wantedLock` and `gameplayError`. Stopping frames clears both continuous modes.

`repairActiveVehicle(options?)` and `repairVehicle(handleOrOptions?, options?)` (Python RPC: `repair_active_vehicle`, `repair_vehicle`) invoke the game's native `CVehicle::Fix` (`0x141D1B1C0`, the same entry point used by `VEHICLE::SET_VEHICLE_FIXED`, shop repairs, and developer vehicle heal) to enqueue the full 5-stage `qword_1499A9F80` ECS repair pipeline (physics/collision deformation, wheels/tires, fire extinguish, bullet holes/decals, body/rotors, broken windows, breakable parts, vehicle indicators, engine health, lights, bones, fragments, suspension, doors, and `CDamageComponentVeh` / `CDamageHandlerVeh` reset). By default (`{wash:true, refuel:true, maxFrames:8}`), they also refill fuel tanks on `CVehicleEngineComponent` (`0x143D2E580`) and wash all weathering/dirt/mud/wetness/dust/grime layers on `CVehicleGraphicsComponent` (`0x140967B90`, `0x140967370`, `0x14506FDA0`, `0x14506FE30`, `0x14506FEA0`), then wait up to `maxFrames` follow-up app frames and report before/after health, wrecked flags, engine health, fuel tanks, and dirt levels alongside `status` (`"repaired"`, `"pending"`, `"vehicle-gone"`, or `"interrupted"`) and `verified`. `repairVehicle()` accepts an explicit vehicle handle, an entity row object (`{handle}`), or an options object (defaulting to the active vehicle); `scarlett.vehicle()` remains the read-only snapshot getter. All call sites, offsets, and Win64 ABI adapters were verified statically against `game_scarlett_master.exe` and exercised in synthetic fixture tests; live in-game verification has not yet been run. See [Vehicle repair](command-evidence.md#vehicle-repair).

### Health, invincibility, detection and ammo

Run each example separately during unpaused gameplay.

```js
// Health, invincibility and stamina
scarlett.getHealth()
scarlett.health()
scarlett.cmd.setHealth(120)
scarlett.cmd.heal()
scarlett.cmd.invincible(true)
scarlett.cmd.invincible(false)
scarlett.cmd.invincible(true, entityHandle)
scarlett.cmd.vehicleInvincible(true)
scarlett.cmd.vehicleInvincible(false)
scarlett.cmd.infiniteStamina(true)
scarlett.cmd.refillStamina()

// Focus vision and deadeye (slow-motion targeting)
scarlett.focusStatus()
scarlett.cmd.infiniteFocus(true)
scarlett.cmd.infiniteFocus(false)
scarlett.cmd.refillFocus()

// Detection, stealth and crime/witness suppression
scarlett.detectionStatus()
scarlett.cmd.disableDetection(true)
scarlett.cmd.disableDetection(false)

// Weapon ammo, reload and freeze
scarlett.ammo()
scarlett.cmd.reloadAmmo()
scarlett.cmd.reloadAmmo(6)
scarlett.cmd.setClipAmmo(15)
scarlett.cmd.setReserveAmmo(120)
scarlett.cmd.setAmmo(150, 15)
scarlett.cmd.ammoFreeze(true)
scarlett.cmd.ammoFreeze(false)
scarlett.cmd.infiniteClip(true)
scarlett.cmd.infiniteAmmo(true)
```

- **Health & invincibility**: `getHealth(handle?)`, `health(handle?)`, `setHealth(value, handle?)` and `heal(handle?)` default to the local player and also support ped, vehicle and object handles. `invincible(enabled = true, handle?)` sets proof bit 4 (`0x10`) in shared component 23 (`SET_ENTITY_CAN_BE_DAMAGED`); omitting `handle` maintains invincibility on the local player across frames and respawns. `vehicleInvincible(enabled = true)` protects whichever vehicle the player occupies and restores the previous vehicle when exiting or disabling. `infiniteStamina(enabled = true)` maintains ped config flag `540` and refills stamina.
- **Focus vision & deadeye**: `infiniteFocus(enabled = true)` sets the game's own infinite flag on both special abilities of the player and refills their meters. The slow motion then has no timer or meter limit, and you start and end it with the normal controls. Death, ragdoll, vehicle and weapon conditions and mission scripts can still end it. The toggle is checked every frame, so it survives respawns and character or ability changes. Turning it off, or calling `scarlett.stop()`, puts back the flag each ability had before. `refillFocus()` fills the meters once. `focusStatus()` lists each ability with `active`, `infinite`, `meter`, `secondsLeft` and `lastEndReason`; `name` is `focus` (id 9), `deadeye` (id 2) or null. A trail followed in focus vision keeps its own countdown while focus is off. This was checked statically and in the fixture tests, not yet in a running game. See [the evidence](command-evidence.md#focus-vision-and-deadeye).
- **Detection & stealth**: `disableDetection(enabled = true)` combines four layers: ped config flag `796` (disables NPC vision and hearing perception), `CPedWantedComponent+0xCC8C` bits `0x02`/`0x80` (everyone and police ignore player), `CPedWantedComponent+20` bit `0x20` (suppresses Law crimes), a reversible `Crime_Submit_maybe` interceptor that drops all crime/witness submissions where the local player is the perpetrator, and an immediate `Wanted_ClearForPed` plus stealth tracker reset. Disabling or calling `scarlett.stop()` detaches the interceptor and restores saved flags.
- **Ammo & reload**: `ammo(handle?)` / `getAmmo(handle?)` reads the active equipped `CWeapon` through `CPedEquipmentComponent` (ped slot 25) and `CObjectWeaponComponent` (object slot 29), along with inventory infinite-clip and infinite-ammo flags. `reloadAmmo(count?)`, `setClipAmmo(amount)`, `setReserveAmmo(amount)` and `setAmmo(total, clip?)` invoke the native weapon routines on an app frame. `ammoFreeze(enabled = true)` sets and maintains both infinite clip (`invObj+1102` bit 0) and global infinite ammo (`invObj+1100..1101`), while `infiniteClip(enabled)` and `infiniteAmmo(enabled)` control each independently. Python RPC exposes `get_health`, `set_health`, `heal`, `invincible`, `vehicle_invincible`, `infinite_stamina`, `refill_stamina`, `infinite_focus`, `refill_focus`, `focus_status`, `detection_status`, `disable_detection`, `ammo`, `get_ammo`, `reload_ammo`, `set_ammo`, `set_clip_ammo`, `set_reserve_ammo`, `ammo_freeze`, `infinite_clip` and `infinite_ammo`. See [the IDA evidence](command-evidence.md#health-detection-and-ammo).

### Vehicle creation

```js
scarlett.cmd.listVehicleModels("", 0, 64)
scarlett.cmd.listVehicleModels("boat")
scarlett.cmd.spawnVehicle("banshee")
scarlett.cmd.spawnVehicle("banshee", {stolen:true})
const model = scarlett.nearbyVehicles().items[0].model
scarlett.cmd.spawnVehicle(model.key)
scarlett.cmd.spawnVehicle(model.key, {x, y, z}, heading)
scarlett.cmd.vehicleOwnershipStatus()
scarlett.cmd.setVehicleStolen(false)
scarlett.cmd.setVehicleStolen(false, vehicleHandle)
```

`listVehicleModels(query, start, limit, budget)` reads each ready `CVehicleTypeData` entry's live `modelName` (`+8`) and `type` (`+560`) and returns `{slot, name, key, vehicleType, vehicleKind, ready}`. `query` matches case-insensitively against model name, vehicle type (`CAR`, `BOAT`, `HELI`, `PLANE`, `BIKE`, etc.) or hex key. `spawnVehicle` accepts a model name string, a ready metadata row, or its full hexadecimal key, plus optional `position`, `heading`, and `{stolen, stripTracker}` options (or a single options object `{position?, heading?, stolen?, stripTracker?}`). A row's slot is a catalogue index. The default destination is seven units ahead and half a unit up. Heading is in radians. Choose clear ground or water. This experimental command queues one native creation at a time and leaves the player in place. It reports a matching new vehicle within ten units for up to 15 seconds. Concurrent traffic can cause a false match. An unobserved request may still complete later.

By default (`stolen: false`, `stripTracker: true`), `spawnVehicle` marks the observed spawned vehicle as not stolen on the matching app frame: it attaches shared component `30` (`CGameOwnershipComponent`) if absent, sets `HAS_BEEN_OWNED_BY_PLAYER` (`0x02`), `CANNOT_BE_STOLEN` (`0x04`), and `SUPPRESS_STOLEN_CHECK` (`0x40`), clears `IS_STOLEN` (`0x08`), `REPORTED_STOLEN` (`0x20`), and any `"Stolen"` ownership-history entry bit (`0x02`), notifies the component's flag-change delegate, and strips any stolen tracker mod in slot `0x8C570222`. Pass `{stolen: true}` to leave ownership/tracker state untouched, or `{stripTracker: false}` to keep an installed tracker. Use `vehicleOwnershipStatus(handle?)` and `setVehicleStolen(stolen = false, handleOrOptions?, options?)` (Python RPC: `vehicle_ownership_status`, `set_vehicle_stolen`) to inspect or toggle stolen status on the active vehicle or an explicit handle/row. All component offsets, bit masks, and Win64 ABI adapters were verified statically against `game_scarlett_master.exe` and exercised in synthetic fixture tests; live in-game verification has not yet been run. See [Vehicle ownership and stolen status](command-evidence.md#vehicle-ownership-and-stolen-status).

### Personal vehicle registration

Register the occupied vehicle (or any explicit vehicle handle / entity row) as a personal vehicle using the game's native shared-inventory transaction, persistent snapshot store, decorator, and `CVehicleInventoryComponent` binding:

```js
scarlett.cmd.vehicleRegistrationStatus()                       // inspect occupied vehicle registration & tracker state
scarlett.cmd.registerActiveVehicle()                           // strip stolen tracker, snapshot, register & set active PV
scarlett.cmd.registerActiveVehicle({setActive:false})          // register without demoting the current active PV
scarlett.cmd.registerActiveVehicle({owner:"lucia"})            // override owner ("jason", "lucia", or uint32 hash)
scarlett.cmd.registerActiveVehicle({force:true})               // override the PvBlocked flag on restricted vehicles
scarlett.cmd.registerVehicle(handleOrRow, {stripTracker:true}) // register any specific vehicle by handle or row object
scarlett.cmd.listRegisteredVehicles()                          // list personal vehicle items in shared inventory
```

`registerActiveVehicle(options?)` and `registerVehicle(handleOrOptions?, options?)` strip any installed stolen tracker in mod slot `0x8C570222` before capturing a `CStoredVehicle` snapshot (enforcing the game's 50-snapshot cap), resolve the destination container slot in `CInventory`, submit an atomic native transaction that clears the active personal-vehicle bit (`0x800`) on prior active vehicles for the same protagonist when `setActive` is true and inserts the new `CVehicleItemUserData` record (`0xDD245B9C`), set integer decorator `0x45EEBD7D`, mark persistence in vehicle slot `38`, and bind shared component `33` (`CVehicleInventoryComponent`, attaching it lazily if absent). Re-running on an already-registered vehicle is idempotent and repairs missing `comp33` binding, decorator, persistence flag, or stolen tracker without duplicating the inventory item. Python RPC exposes `register_active_vehicle`, `register_vehicle`, `vehicle_registration_status`, and `list_registered_vehicles`.

All native call sites, RIP-relative globals, offsets, and Win64 ABI adapters were verified statically against `game_scarlett_master.exe` and exercised in synthetic fixture tests; live in-game verification (including whether `r0046` refreshes map blips immediately or on re-entry/reload) has not yet been run. Back up saves before testing in-game. See [Vehicle registration](command-evidence.md#vehicle-registration).

### Lucia & Jason relationship and temperament

Inspect and modify all `g_pPlayerState` Lucia & Jason relationship parameters and per-character protagonist temperament values through the game's native setters (`scarlett.cmd.relationship.*`, `scarlett.relationship.*`, or flat top-level commands / Python RPC):

```js
scarlett.cmd.relationship.status()                                // full meter, mode, sub-meters, bounds, lock/broken, flags & temperament
scarlett.cmd.relationship.set(85)                                 // shorthand: set relationship meter (0..100) via PlayerState_SetMeter
scarlett.cmd.relationship.set({                                   // atomic multi-parameter update (ordered safely)
    mode: "high", meter: 90, jasonMeter: 20, luciaMeter: 20,
    floor: 0, cap: 100, force: true,
    temperament: { jason: 40, lucia: { score: 50, locked: false } }
})
scarlett.cmd.relationship.setMeter(100, { force: true })          // override lock/broken/bounds if needed
scarlett.cmd.relationship.setMode(2)                              // 0..3 (or "broken"/"low", "default"/"neutral", "high"/"close", "max"/"peak")
scarlett.cmd.relationship.setBounds(0, 100)                       // set [floor, cap] bounds (0..100)
scarlett.cmd.relationship.resetBounds()                           // native ResetMeterFloor + ResetMeterCap ([0, 100])
scarlett.cmd.relationship.setCharacterMeter("jason", 20)          // per-character sub-meter ("jason" or "lucia"; mode 2 threshold-gated unless {force:true})
scarlett.cmd.relationship.setLocked(true)                         // native PlayerState_Lock (false clears lock byte)
scarlett.cmd.relationship.setBroken(false)                        // true calls native PlayerState_Reset (zeroes meter/mode); false clears broken byte
scarlett.cmd.relationship.setFlags(0x01, 0x02)                    // native OrFlags / ClearFlags (or { value: mask } to replace exact bitmask)
scarlett.cmd.relationship.applyDelta(deltaHash, pairHash?)        // native PlayerState_ApplyStatDelta / ApplyStatPairDelta
scarlett.cmd.relationship.temperament()                           // read Jason & Lucia temperament records (score, tier, hudTier, mode, lock, flags)
scarlett.cmd.relationship.setTemperament("lucia", { score: 50, locked: false })
scarlett.snapshot(["player", "playerState"])                      // read-only memory snapshot of g_pPlayerState
```

- All mutations run on an app frame via native `PlayerState_*` routines (`PlayerState_SetMeter`, `PlayerState_SetMode`, `PlayerState_SetMeterForCharacter`, `PlayerState_Lock`, `PlayerState_Reset`, `PlayerState_OrFlags`/`ClearFlags`, `PlayerState_ApplyStatDelta`/`PairDelta`, and the temperament setters), so HUD/system event notifications fire natively when changing meter, locking, or breaking.
- `PlayerState_SetMeter` and `PlayerState_SetMode` refuse updates while `locked` or `broken` is set (and reset both character sub-meters to `0`). Without `{ force: true }`, `setMeter` / `setMode` throw an actionable error if locked or broken; with `{ force: true }`, they clear `broken`/`locked` (and widen `floor`/`cap` if needed) before applying. In `setRelationship({...})`, changes are ordered safely (`unbreak/unlock -> bounds -> mode -> meter -> jasonMeter/luciaMeter -> flags -> temperament -> lock/break`).
- Note that `scarlett.relationships(handle)` remains unchanged for entity ped/vehicle transport edges.
- Python RPC exposes `relationship_status`, `set_relationship`, `set_relationship_meter`, `set_relationship_mode`, `set_relationship_bounds`, `reset_relationship_bounds`, `set_relationship_character_meter`, `set_relationship_locked`, `set_relationship_broken`, `set_relationship_flags`, `apply_relationship_delta`, `temperament_status`, `set_temperament`, and `player_state`.
- All 21 native call sites, the `g_pPlayerState` global reference, struct offsets, and Win64 ABI adapters were verified statically against `game_scarlett_master.exe` and exercised in synthetic fixture tests; live in-game verification has not yet been run. Back up saves before testing in-game. See [Relationship and temperament](command-evidence.md#relationship-and-temperament).

### Game saves

Open the game's **Save Game** or **Load Game** slot menu and wait for the corresponding ready flag in `saveStatus()`. Use one command at a time. Leave the menu open while the game processes the request.

```js
scarlett.saveStatus()
scarlett.listSaves()
scarlett.cmd.saveGame()
scarlett.cmd.saveGame(3)
scarlett.cmd.saveGame(3, {overwrite:true})
scarlett.cmd.loadGame(3)
scarlett.cmd.quickSave()
scarlett.cmd.quickLoad()
```

An omitted slot selects the first empty manual slot. Occupied slots require explicit overwrite. Slot 15 is reserved for autosaves and may be loaded. A load requests a transition and may discard unsaved progress. A timeout leaves the outcome unknown. Check the game before retrying.

The first quicksave uses an empty manual slot. When the game refreshes that row, Scarlett records the slot, timestamp and title in `scarlett-quickslot.json` in the game's working directory. Keep a separate working directory per profile. A changed record blocks automatic overwrite. If `quickRecorded` is false, check the returned slot in the menu and load it explicitly. A missing sidecar makes the next quicksave choose a new empty slot.

Live reads confirmed the model registry and save catalogue. The write paths were exercised with native stand-ins. Back up important saves before testing in-game.

### Temporarily enable locked shop items

Use one controller at a time. From `mod/`, run `python3.12 frida/shops.py --wait` to enable the overrides for one local Gadget session. This can start before gameplay. Leave the helper running. It exits when the game disconnects. Stop it with Ctrl+C or `python3.12 frida/shops.py --stop` from another terminal.

For manual control in a Frida REPL, first stop the helper. Load local gameplay, close the shop menu, reload the bundle with `%reload` and run the following. Reopen the shop so it can refresh its item list.

```js
scarlett.shopUnlocks(true)
```

This affects registered items with an in-game cash offer across shops. It also enables the bank access query when an account exists. If the sole account is the one created below, the last of the shop's four account lookups can find it. The switch raises that account type's 5,000 cash limit to 2,147,483,647 while active. Other scripts using the same queries may see the temporary results. Item-specific mode leaves all bank checks alone. Normal prices, available funds, other inventory limits and separate mission requirements still apply. The game can save purchases normally.

**Keep the switch on through checkout.** Disabling it restores the original limit without reducing your balance. An over-limit balance can make Buy light up while the game rejects payment. Re-enable the switch after restarting or reloading. The helper and the REPL have separate status counters.

Run `scarlett.shopUnlocks()` to see the number of checks and overrides, grouped by source. `last` shows the most recently overridden item key, its original flags and a matching cash price. `bySource.purchase` counts changed purchase checks, not completed sales. To narrow the override to a known item, use its unsigned key or hex string in an array. The example key is a catalogue sample.

```js
scarlett.shopItem(0x663c84)
scarlett.shopUnlocks(true, [0x663c84])
```

Run `scarlett.shopUnlocks(false)` to disable and reopen the menu. `scarlett.stop()`, rebinding and unloading also remove the listeners. Python RPC exposes `shop_unlocks` and `shop_item`. The [live checkout test](command-evidence.md#bank-access-in-shop-scripts) confirmed one 13,455 purchase with the temporary capacity adjustment.

### When a shop says “Requires a bank account”

Close the shop and return to gameplay. After `%reload`, check the shared game inventory.

```js
scarlett.cmd.bankStatus()
```

If `hasAccount` is false, this experimental command requests one in-game account. The game may save the change. It does not move pocket or stash money.

```js
scarlett.cmd.openBankAccount()
```

Wait for `verified:true` or check `bankStatus()` again. If you have exactly one account and want to grant it extra game currency, run the following separately.

```js
scarlett.cmd.addBankCash(5000)
```

This requests 5,000 units. The command accepts 1–100,000 whole units. The game can apply a partial credit at the account limit. Reopen the shop after checking `after.balance`. Each command submits at most once and waits up to 12 frames. If a submission remains unverified, recheck the balance before retrying. Creating an existing account is a no-op. Credits require a single account and both commands reject unfamiliar inventory layouts.

The [account paths and transaction templates](command-evidence.md#in-game-account-inventory) were checked live. Account creation, credit and duplicate handling were tested in a fixture. Verification checks the inventory and balances only. The shop may also require story progress or a particular account type. Python RPC exposes `bank_status`, `open_bank_account` and `add_bank_cash`.

If a native bank credit stops at a cap, check the actual balance again. For a single funded account, `scarlett.cmd.setBankCash(91080, 5000)` sets the balance to 91,080 only if it currently holds exactly 5,000. This is a direct inventory edit and can exceed normal account limits. The game may save or overwrite it. Python RPC exposes `set_bank_cash`.

### BuckMe banking accounts

BuckMe (Fleeca Bank's mobile banking app) stores cash under the shared inventory root `SP_PLAYER` (`0x48C58E62`) in four containers: Checking (`BANK_CHECKING`, `0x33D93B8C`), Family Savings (`BANK_SAVINGS`, `0x3CC125DE`), Frozen Checking (`0xB26AD4A1`), and Pending Payments (`0x72151AC3`). Use `scarlett.cmd.buckme.*` in the Frida REPL (or flat `scarlett.buckmeStatus`, `scarlett.setBuckMeCash`, `scarlett.addBuckMeCash`, `scarlett.openBuckMeAccount`, `scarlett.buckmeUncap`, and Python RPC `buckme_status`, `set_buck_me_cash`, `add_buck_me_cash`, `open_buck_me_account`, `buckme_uncap`):

```js
scarlett.cmd.buckme.status()                                       // inspect Checking, Family Savings, Frozen, Pending, caps, and native sums
scarlett.cmd.buckme.setCash(500000)                                // set BuckMe Checking to $500,000 (works above starter $5,000 cap and even if Family Savings is funded)
scarlett.cmd.buckme.setCash(2000000, "savings")                    // fund empty ($0) or existing BuckMe Family Savings to $2,000,000
scarlett.cmd.buckme.setCash(0, "savings")                          // zero / withdraw from BuckMe Family Savings
scarlett.cmd.buckme.addCash(25000)                                 // add $25,000 to Checking
scarlett.cmd.buckme.addCash(-5000, "checking")                     // subtract $5,000 from Checking
scarlett.cmd.buckme.setCash(100000, { openIfMissing: true })       // open a BuckMe checking account if missing, seed it, and set to $100,000
scarlett.cmd.buckme.setCash(5000, "frozen")                        // edit cash held in the Frozen Checking container (or "pending")
scarlett.cmd.buckme.uncap(true)                                    // raise shopCapacity cash limits to $2,147,483,647 for all BuckMe checking & savings slots
scarlett.cmd.buckme.uncap(false)                                   // restore native BuckMe capacity limits (also detached by scarlett.stop())
```

How it works:
- `buckme.status()` walks `SP_PLAYER`, parses the live `inventoryCatalogue` (`0x14ABB75A0`) for cash slot hashes and per-tier balance caps, and calls `gameCashGroupSum` (`0x140B1EF00`) independently for Checking (`0x545AA73A`) and Family Savings (`0x3CC9BCDC`).
- `buckme.setCash(amount, accountOrOpts)` accepts `0..2,147,483,647` (`0x7FFFFFFF`, matching Story script signed 32-bit balance checks). If a `CURRENCY_CASH` child stack already exists, it updates `stack+24` directly and verifies against `gameCashGroupSum` and `cashTotal`. If the target account is empty (`$0`, no `CURRENCY_CASH` node yet), it submits a native `CInventory` `CAddItemAction` transaction (or reward template `0x42B5AA6A` for single-account checking) to materialize the real stack and then adjusts it to the requested amount if the requested balance exceeds the tier cap.
- `accountOrOpts` accepts `"checking"` (default), `"savings"`, `"frozen"`, `"pending"`, an explicit `accountKey` hex string, an account index, or an options object `{ account, expected, openIfMissing, method, mode, reason }`.
- `buckme.uncap(true)` attaches a reversible `Interceptor` hook on `shopCapacity` (`0x142EB6BB0`) for `CURRENCY_CASH` across every BuckMe checking and savings slot so in-game ATM deposits, mission payouts, and shop checks do not stop at starter tier caps (leaving `0`-cap disabled slots and unlimited `-1` slots untouched).

All call sites, RIP-relative globals, offsets, and hashes are validated against the canonical PE at build time and exercised across synthetic inventory fixtures in QuickJS and V8; live in-game BuckMe UI refresh and save persistence have not been tested against a running game process. See [BuckMe banking accounts](command-evidence.md#buckme-banking-accounts).

### Read and change money

Use `%reload` in a CLI session that already loaded the bundle. During local gameplay, check the balances first.

```js
scarlett.cmd.money()
```

The game's total combines several inventory groups. `groups.pickup` receives cash pickups and is checked by some purchases. `groups.shared` appears to include the stash. `groups.other` covers two additional groups. These names describe the inventory paths. The UI labels and currency scale are unconfirmed. The live test read 0 pickup, 2480 shared and 0 other. The returned stack addresses are for inspection and can change after streaming or respawn.

To request cash for the active character, including when that character starts at zero, try a small amount first.

```js
scarlett.cmd.addCash(100)
```

This submits one pickup reward of 1 to 100,000 units. The command checks up to 12 subsequent frames. `verified:true` means the pickup balance rose by the requested amount while the other groups stayed unchanged. If you see `submitted:true` with `verified:false`, recheck `scarlett.cmd.money()` before repeating the command. The game could still be processing the reward.

For a direct edit, `canSet` identifies groups backed by one verified nonempty stack. Choose a group and optionally pass its expected current balance as the third argument. These are separate examples.

```js
scarlett.cmd.setMoney(500, "pickup", 100)
scarlett.cmd.setMoney(5000, "shared", 2480)
```

Omitting the group selects `pickup`. The command never falls back to shared money. It accepts a positive integer up to 2,147,483,647, writes one quantity and checks the group's native getter immediately. A direct edit skips transaction notifications. The game can overwrite it or save it, and the HUD may lag. Only the balance reader was tested in the live game. Both change commands were tested against synthetic inventory data. Python RPC exposes `money`, `add_cash` and `set_money`. See [the balance evidence](command-evidence.md#local-balance).

### Change the next cash reward

During local gameplay, run the following once. This example replaces the next qualifying reward with 100 inventory units. It leaves the existing balance alone until you collect cash.

```js
scarlett.setNextCashPickup(100)
```

After you see `armed`, collect a fixed cash pickup or loot cash from a ped. Check the result with `scarlett.cashPickupStatus()`. A `replaced` result shows the original quantity, replacement amount and source. Check the change with `scarlett.cmd.money()` before trying larger quantities. The inventory unit conversion, game acceptance and persistence have not been verified in live gameplay. The game may save the reward normally.

Use `scarlett.cancelCashPickup()` to disarm before collection. The listener also detaches on `scarlett.stop()`, rebinding, or a matching cash transaction after the player handle changes. Other inventory items and unrelated rewards leave it armed. The loaded reward template accepts whole amounts from 1 through 100,000. Python RPC exposes `set_next_cash_pickup`, `cash_pickup_status` and `cancel_cash_pickup`. See [the cash call sites](command-evidence.md#local-cash-rewards).

### Multiple vehicles

Pass the first ten rows of the nearby page to one command. This includes your own vehicle if it appears in the selection.

```js
scarlett.cmd.blowUpVehicles(scarlett.now.nearbyVehicles().items.slice(0, 10))
```

Omit `.slice(0, 10)` to use the whole returned page. The command accepts rows or unsigned handles. Python RPC exposes `blow_up_vehicles`. For programmatic access in the REPL, save the completed report.

```js
scarlett.blowUpVehicles(scarlett.now.nearbyVehicles().items).then(r => { globalThis.report = r; console.log(r.failed) }).catch(console.error)
report.items.filter(row => row.error)
```

Each request rechecks its handle when its frame arrives. Calls to `blowUpVehicle`, `blowUpBoat` and `blowUpVehicles` share a backlog of up to 1,000 targets with one job at a time in the frame queue. Check `scarlett.status().vehiclesPending` for progress. `scarlett.stopFrames()` also cancels the backlog. A stalled frame queue times out after five seconds. A failed target has an `error` in the report and does not prevent other targets from being checked.

The REPL may show `{}` before the completed report. `Array.forEach` discards the returned Promises. A batch processes one target at a time, including follow-up frames. Each successful request lists the model's `effectKey` and number of enabled `configuredEffects`. Models with no enabled effect are reported as errors and left unchanged.

| Batch field | What it counts |
| --- | --- |
| `effectsRequested` | Calls to the game's vehicle effect routine |
| `matchingExplosions` | Targets with a new active explosion record of a configured type within 12 metres of the target position |
| `zeroHealth` | Vehicles reading zero health at the follow-up check |
| `failed` | Requests rejected with an `error` |

A matching record is evidence of an in-game explosion. Other nearby explosions can match, short-lived events can be missed, and the check cannot confirm rendering or a permanent wreck. Inspect `items` for `matchingExplosion`, `damageWritten`, `damageStatus`, `framesWaited` and any `damageError`.

### Mission surface, markers and progression

Inspect active missions, objectives/milestones, 3D gameplay markers, radar/map blips, mission GPS routes, and the 145-mission Story Mode catalogue, switch/replay missions, complete individual milestones or entire missions, and teleport to mission markers via `scarlett.cmd.mission.*`, `scarlett.mission.*`, flat commands, or Python RPC:

```js
// Active mission status, objectives, milestones, instanced options & catalogue
scarlett.cmd.mission.status()                            // active mission, objective text, breadcrumbs, QuitInstancedMission state, channels & threads
scarlett.cmd.mission.active()                            // alias for status()
scarlett.cmd.mission.list()                              // all 145 Story Mode missions with live completion status & localized descriptions
scarlett.cmd.mission.list("chase")                       // filter by mission ID, description, chapter or hash
scarlett.cmd.mission.list({ chapter: 1, completed: false })

// Markers, blips (coord / entity / area sources), mission GPS & primary target
scarlett.cmd.mission.markers()                           // 3D gameplay markers, categorized blips with CText::Get labels & BLIP_STYLE_* names, GPS slot 1, primaryTarget
scarlett.cmd.mission.markers({ onlyMission: true })      // filter to mission/objective blips only

// Teleport to the active mission marker / target (safe warp with velocity reset)
scarlett.cmd.mission.teleport()                          // teleports to primaryTarget (+1.0 m Z offset by default)
scarlett.cmd.mission.teleport("objective")               // by category ("objective", "mission_story", "mission_side", "mission_optional", "enemy", "waypoint")
scarlett.cmd.mission.teleport("missionGps")              // mission GPS destination (slot 1) or "marker" (3D marker)
scarlett.cmd.mission.teleport("Getaway", { zOffset: 0 }) // substring match on blip label/style, or numeric blip/marker ID, or {x, y, z}
scarlett.cmd.mission.teleport({ allowWaypoint: true })   // fall back to player waypoint if no mission target is active

// Complete a milestone, complete the full mission, restart or quit
scarlett.cmd.mission.completeMilestone()                 // skip/complete 1 milestone via native script event 0x051155B6 (action 4)
scarlett.cmd.mission.completeMilestone({ count: 2 })     // skip multiple milestones cleanly across frames
scarlett.cmd.mission.skipStage({ method: "uiEvent" })    // optional PAUSE_MENU UI event dispatch fallback
scarlett.cmd.mission.complete()                          // step through remaining milestones until the mission ends (default maxStages: 16)
scarlett.cmd.mission.restartStage()                      // RestartStageForInstancedMission (action 1)
scarlett.cmd.mission.restart()                           // RestartInstancedMission (action 2)
scarlett.cmd.mission.quit()                              // QuitInstancedMission (action 3)

// Switch to / launch / replay any Story Mode mission by name, uniqueIndex or hash
scarlett.cmd.mission.switch("INT_CHASE")                 // quits active instanced mission, launches PROGRESS_MENU, selects mission & confirms FeedAccept
scarlett.cmd.mission.start(3, { closeMenu: true })       // alias for switch(); accepts missionId, uniqueIndex, hash or substring
scarlett.snapshot(["player", "mission"])                 // pure-memory read-only snapshot (no native calls)
```

- **Markers & blips**: `missionMarkers(options?)` reads `*g_GameplayMarkerMgr` (active 3D markers and blip-alpha links), `g_fwuiBlipPool_maybe` (decoding all three blip source vtables — `coord`, `entity`/`objref` sector-encoded world positions, and `area`/`radius` — with localized names via `CText::Get` and 154 `BLIP_STYLE_*` names), `g_GpsMgr` slot `1` (Mission GPS) and slot `0` (Waypoint GPS), and `wmWaypointMgr` slots `0..2`. `scarlett.blips()` also decodes `coord`, `entity`, and `area` blip sources.
- **Objectives & progression**: `completeMissionMilestone` / `skipMissionStage`, `restartMissionStage`, `restartMission`, and `quitMission` dispatch the verified Pause Menu script event (`0x051155B6`, 4-byte `u32` action `1..4`) directly via `gameMissionScriptEvent` (`0x1412CB120`), working even when the Pause Menu is closed. `completeMission` iterates milestone skips across app frames with a safety cap (`maxStages`, `stopOnNoChange`). `switchMission` / `startMission` uses the native Story Mode replay flow (`QuitInstancedMission` if active -> `UIAPPS_REQUEST_LAUNCH_APP(PROGRESS_MENU)` -> `PROGRESS_MENU` `ITEM_SELECTED(missionHash)` -> `Feed` `ITEM_SELECTED(FeedAccept)`), and supports paused frames while `PROGRESS_MENU` is open.
- **Python RPC**: exposes `mission_markers`, `mission_status`, `active_missions`, `list_missions`, `complete_mission_milestone`, `skip_mission_stage`, `complete_mission`, `restart_mission_stage`, `restart_mission`, `quit_mission`, `switch_mission`, `start_mission`, `teleport_to_mission_marker`, `teleport_to_mission_target`, and `mission` (pure-memory snapshot).
- All 8 native call paths, 8 RIP-relative globals, struct offsets, and the 145-entry `common.rpf#267` mission catalogue are validated against the canonical PE/archives at build time and exercised across synthetic fixtures in QuickJS and V8; live in-game verification has not yet been run. Back up saves before testing mission switching or stage skipping in-game. See [Mission surface, markers, objectives and progression](command-evidence.md#mission-surface-markers-objectives-and-progression).

### Autopilot vehicle driving

Start and stop autonomous driving in any occupied ground vehicle or boat from the Frida REPL (`scarlett.cmd.autopilot.*`) or Python RPC (`autopilot_start`, `autopilot_stop`, `autopilot_status`, `autopilot_config`, `autopilot_sense`, `gps_route`, `vehicle_controls`, `set_waypoint`, `clear_waypoint`):

```js
scarlett.cmd.autopilot.start()                             // drives to minimap waypoint, or cruises roads if none set
scarlett.cmd.autopilot.start({x: 1200, y: -450, z: 30})    // sets waypoint & drives to coordinates
scarlett.cmd.autopilot.start({mode: "cruise", style: "fast", speedKmh: 90})
scarlett.cmd.autopilot.start(vehicleHandle, {followDistance: 14}) // follow moving vehicle/ped
scarlett.cmd.autopilot.start({engine: "native"})           // use built-in Scarlett DriveAssist AI task
scarlett.cmd.autopilot.config({speedKmh: 110, takeover: "yield"})
scarlett.cmd.autopilot.status()                            // route, speed, obstacles, nearby vehicles, controls
scarlett.cmd.autopilot.sense()                             // one-shot sensor + WorldProbe lidar readout
scarlett.cmd.autopilot.stop()                              // immediate clean disengage (works even while paused)
```

Options:
- `engine`: `"controller"` (default pure native Frida `CModule` closed-loop engine attached directly to `rage_AppFrame` with **zero JavaScript execution on the game thread**: in-place `CGpsSlot` sliding-window projection, `g_RoadNetwork` A*/speed limits, `EntityPool` nearby vehicles/peds ACC, staggered `WorldProbe` lidar, braking-distance corner anticipation, Pure Pursuit/Stanley steering, and reverse-unstick) or `"native"` (toggles Scarlett's built-in `CPlayerInfo+18128` DriveAssist state machine).
- `style`: `"cautious"`, `"normal"` (default), `"fast"`, or `"sport"`.
- `speed` (m/s), `speedKmh`, `speedMph`, `maxSpeed`: explicit cruise speed override.
- `takeover`: `"stop"` (default: manual steering/brake/throttle disengages cleanly), `"yield"` (temporarily yields then resumes after 1 s idle), or `"lock"` (`flags = 0x20000` absolute control override).
- `raysPerFrame`: `1`..`5` (default `1` — staggered priority sweep giving 30 Hz center-ray frontal detection and 12 Hz full 5-ray coverage with minimal physics overhead).
- `stopAtTarget`, `arrivalRadius`, `followDistance`, `setWaypoint`, `avoidVehicles`, `avoidPeds`, `avoidObstacles`, `useProbes`, `laneOffset`.

See [Autopilot, GPS routing and world probing](command-evidence.md#autopilot-gps-routing-and-world-probing) for the verified native addresses, call sites and offsets.

## Read the world

For live entity and physics queries, use the app-frame listener. It samples after the existing frame returns on the title thread, following B-202, B-204 and B-205. It verifies the mapped code before installing a temporary Frida Interceptor. Loading the agent alone installs no listener. Direct reads can race worker updates. Do not retain native views across frames.

```js
scarlett.startFrames()
scarlett.cmd.snapshot(["app", "player", "vehicle", "camera", "clock", "weather"])
scarlett.cmd.player()
scarlett.cmd.listEntitiesInRange(75, {types:["vehicle", "ped"], limit:20})
scarlett.cmd.handling()
const watchId = scarlett.watch(["player", "vehicle"], 500)
scarlett.unwatch(watchId)
scarlett.stop()
```

After `startFrames()`, live methods return promises in JavaScript. Python's synchronous RPC waits for them. The agent services one queued job per frame, accepts up to 16 jobs and times out after five seconds. Keep scan budgets small to limit frame stalls. `stopFrames()` cancels queued jobs, detaches and returns to direct sampling. `stop()` also clears all watches. Unloading the script releases its listeners.

Player, vehicle and other absent objects return `null`. Entity lookups check pool liveness, generation, type, self-handle and storage identity. Keep unsigned handles and resolve them again when needed. A snapshot includes both frame counters and `crossedFrame`. Matching counters do not guarantee an atomic snapshot.

### Python RPC

```python
import os
from pathlib import Path
import frida

session = frida.attach(int(os.environ["PID"]))
agent = session.create_script(Path("frida/scarlett.js").read_text())
agent.on("message", lambda message, data: print(message))
agent.load()
api = agent.exports_sync
try:
    print(api.status())
    api.start_frames()
    opts = {"types": ["ped", "vehicle"], "budget": 2048, "limit": 50}
    while True:
        page = api.list_entities_in_range(100, opts)
        for row in page["items"]:
            print(row["className"], row["handle"], row["distance"])
        if page["next"] is None:
            break
        opts["cursor"] = page["next"]
finally:
    api.stop()
    agent.unload()
    session.detach()
```

The Python bindings convert `findEntityById` to `find_entity_by_id`, and similarly for the other methods. A watch emits `send` messages with a `scarlett.snapshot` or `scarlett.error` payload. It skips unchanged data by default. Pass `false` as the third argument for every sample.

## Method guide

| Area | Methods and conventions |
| --- | --- |
| Lifecycle | `help()`, `status()`, `bind(base?)`, `startFrames()`, `stopFrames()`, `watch(parts, ms, changesOnly)`, `unwatch(id)`, `stop()`, `snapshot(parts)`, `run(parts)` |
| Entities | `pools()`, `player()`, `vehicle()`, `findEntityById(handle)`, `health(handle?)`, `getHealth(handle?)`, `relationships(handle)`, `handling(vehicleHandle?)`, `repairActiveVehicle(opts?)`, `repairVehicle(handleOrOpts?, opts?)`. Relationships follow the transport component and seat handles. Vehicle speed comes from the rigid body's linear velocity. Kinematic bodies return no motion sample. |
| Combat & stealth | `setHealth(v, h?)`, `heal(h?)`, `invincible(on?, h?)`, `vehicleInvincible(on?)`, `infiniteStamina(on?)`, `refillStamina()`, `infiniteFocus(on?)`, `refillFocus()`, `focusStatus()`, `detectionStatus()`, `disableDetection(on?)`, `ammo(h?)`, `getAmmo(h?)`, `reloadAmmo(n?)`, `setAmmo(total, clip?)`, `setClipAmmo(n)`, `setReserveAmmo(n)`, `ammoFreeze(on?)`, `infiniteClip(on?)`, `infiniteAmmo(on?)`. |
| Search | `listEntities(options)`, `listEntitiesInRange(metres, options)`, `listPlayers(options)`, `findByClassName(substring, options)`, `findByExactClassName(name, options)`. Player candidates have a CPedPlayerComponent. Class names come from pool types. Check `knownVtable` on details for independent corroboration. |
| Components | `components(handle)`, `resolveComponentNameToId(scope, name)`, `getEntityComponentData(handle, scope, idOrName, layout?, fields?)`. Use `shared`, `ped`, `vehicle` or `object`. A supplied layout must fit the component stride. Choosing the correct layout is the caller's responsibility. |
| Time and environment | `app()`, `timers()`, `clock()`, `weather()`, `timecycle(start, count)`, `physics()`, `body(physicsHandle)`. Physics handles use 16-bit slot and generation fields. |
| Camera and renderer | `camera()`, `viewport(includeMatrices)`, `render()`, `project({x,y,z}, {width,height}?)`. Project uses the symmetric vertical FOV with top-left pixel origin. It excludes jitter, lens distortion and occlusion. Behind-camera points return null. Heading, yaw and pitch use radians. |
| Navigation and storage | `focus()`, `waypoint()`, `blips()`, `routes(slot?)`, `roadNode(packedId)`, `garages()`, `storedVehicles()`, `stats()`, `registerActiveVehicle(opts?)`, `registerVehicle(handleOrOpts?, opts?)`, `vehicleRegistrationStatus(handle?)`, `listRegisteredVehicles()`, `missionMarkers(opts?)`, `missionStatus()`, `activeMissions()`, `listMissions(query?, opts?)`, `switchMission(m, opts?)`, `completeMissionMilestone(opts?)`, `completeMission(opts?)`, `restartMissionStage(opts?)`, `restartMission(opts?)`, `quitMission(opts?)`, `teleportToMissionMarker(target?, opts?)`. Blip positions are decoded for coordinate, entity and area sources. Stats expose the three-part key and object metadata. |
| Streaming | `modules()`, `asset(localHandle)`, `shard(number, start?, limit?)`, `models()`, `model(slot)`, `maps()`, `mapData(slot)`, `mapDefinitions(slot, start?, limit?)`. Map links and streamed definitions are separate from live entity handles. |
| Input | `pad(index)`, `action(nameOrIndex)`, `actions(keys)`. Values are the mapper's raw records, including previous and pending samples. Consumer gates and curves may change what gameplay sees. |
| Scripts and events | `threads()`, `events(group = 6, start?, limit?)`, `descriptor(parserNameOrHash)`. Group 6 has the documented 32-slot layout. Other groups report `inferredLayout`. |
| Static evidence | `symbol(name)`, `layout(name)`, `classInfo(name)`, `splitHandle(h)`, `hash(text, mode)`, `search(table, text, limit, offset)`, `reflectedType(nameOrHash, start?, limit?)`. Hash modes are `lower`, `exact` and `parser`. Parser mode replaces `::` with `__`. |

Entity options accept `types` (defaults to peds, vehicles and objects), `model` (numeric ID or hex key), `component: {scope, id}`, `className`, `origin`, `radius`, `heading`, `limit`, `budget` and `cursor`. Range defaults to the local player. Pages follow pool order. Pass `next` back as `cursor` with identical filters, even after an empty page. `unavailable` lists pools that could not be walked. Other paged readers take `start, limit`. Sparse readers also accept a third slot budget. For catalogue searches, pass `next` as the fourth argument. A null `next` ends each traversal.

### Working with the findings

```js
scarlett.search("components", "Transport")
scarlett.search("actions", "MOVE_LR")
scarlett.search("natives", "GetEntityCount")
scarlett.search("tasks", "clock")
scarlett.search("names", "Archetype")
scarlett.reflectedType("rage::fwArchetypeDef")
scarlett.layout("CPedWantedComponent")
```

`help().catalogues` gives the searchable tables and columns. Findings include line numbers in [the ledger](../findings.md). Names retain the source confidence where available. Hash guesses and capitalization are provisional. Model keys and 64-bit masks are hex strings. Native registrations are metadata, with no inferred call signatures.

For JavaScript extensions, `scarlett.entities`, `scarlett.renderedCamera`, `scarlett.controls`, `scarlett.streaming`, `scarlett.classes`, `scarlett.view(type, nativePointer)`, `scarlett.enums` and `scarlett.constants` expose the underlying objects. Low-level views read immediately. A view supports `get`, `at`, `follow`, `array` and `snapshot`. Large arrays are summarized unless explicitly sliced. Native objects remain owned by the game.

## Rebuild and verify

From `mod/frida/`, with Clang, GNU binutils, Python, Node and the local reference executable available, run the following. The Python interpreter for tests must have the Frida bindings installed.

```bash
export TMPDIR="$PWD/../../runtime" TMP="$PWD/../../runtime" TEMP="$PWD/../../runtime"
python3 -B build.py
node --check scarlett.js
node --test frame.test.js
python3.12 -B test.py
SKIP_STARTUP=1 FILE_MAPPING=1 JS_RUNTIME=v8 python3.12 -B test.py
```

The builder verifies the reference SHA-256, compiles the 23 C headers separately for x64 layouts and embeds the local TSV evidence. Corrections include D-013 model keys, T-011/T-016 map contents, P-003 phase fields, F-040 gravity, F-055 collider location, B-018 engine limits and B-203 signed vehicle types. The original reports and headers remain unchanged.

The integration tests attach real Frida to an owned child with a non-executable private PE mapping and synthetic objects. The anonymous fixture intentionally prints an initial image-discovery warning before explicit binding. The file-backed fixture checks automatic discovery. The Node test simulates frame callbacks and checks the alternate frame target when another script already observes the dispatcher. No game code runs in these tests.

The command tests call compiled stand-ins through the bundled Wine adapters. They exercise argument passing, coordinate conversion, vehicle selection, effect metadata, batch scheduling, damage and rejection paths. Only explicit gameplay commands invoke title functions or change gameplay fields. The agent never edits save files directly.
