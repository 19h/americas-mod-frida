// All native mutations run on an app frame, including follow-up work.
const gameplay = PROFILE.commands.gameplay;
const repairProfile = PROFILE.commands.repair;
const gameRoutines = new Map();
const floatWordCalls = new Set(["gamePedSetHealth", "gameAttrPoolSet", "gameVehCtrlThrottle", "gameVehCtrlBrake"]);
const doorRatioCalls = new Set(["gameDoor", "gameVehCtrlSteer", "gameRelSetTempScore"]);
const vehWashFloatCalls = new Set(["gameVehSetWetness", "gameVehSetMud", "gameVehSetDust"]);
function gameCall(name, ...args) {
    const target = checkedCode(name);
    const key = doorRatioCalls.has(name) ? "door_ratio"
        : floatWordCalls.has(name) ? "float_word"
        : name === "gameVehCtrlWrite" ? "veh_ctrl_write"
        : name === "gameVehMaxSteer" ? "veh_max_steer"
        : name === "gameVehSetDirtLayer" ? "veh_dirt_layer"
        : vehWashFloatCalls.has(name) ? "veh_wash_float"
        : name === "gameVehSetGrime" ? "veh_wash_grime"
        : "game_words";
    const winTypes = key === "door_ratio" ? ["pointer","float"]
        : key === "float_word" ? ["pointer","float","uint32"]
        : key === "veh_ctrl_write" ? ["pointer","uint64","pointer","uint32","uint32"]
        : key === "veh_max_steer" ? ["uint32","uint8"]
        : key === "veh_dirt_layer" ? ["pointer","float","uint32","uint8","uint8","pointer"]
        : key === "veh_wash_float" ? ["pointer","float","uint8","pointer"]
        : key === "veh_wash_grime" ? ["pointer","float","uint8","uint8","pointer"]
        : Array(4).fill("pointer");
    const linuxTypes = key === "veh_ctrl_write" ? ["pointer","uint32","pointer","uint32","uint32"]
        : key === "veh_dirt_layer" ? ["pointer","float","uint32"]
        : key === "veh_wash_float" || key === "veh_wash_grime" ? ["pointer","float"]
        : winTypes;
    const result = key === "game_words" ? "uint32" : key === "veh_max_steer" ? "float" : "void";
    const makeWords = windows => key === "door_ratio" ? [args[0], Math.fround(args[1])]
        : key === "float_word" ? [args[0], Math.fround(args[1]), integer(args[2] ?? 0)]
        : key === "veh_ctrl_write" ? [args[0], windows ? uint64(integer(args[1])).shl(32) : integer(args[1]),
            args[2], integer(args[3]), integer(args[4] ?? 0)]
        : key === "veh_max_steer" ? [integer(args[0]), integer(args[1], 255)]
        : key === "veh_dirt_layer" ? (windows
            ? [args[0], Math.fround(args[1]), integer(args[2] ?? 0), 0, 1, ptr(0)]
            : [args[0], Math.fround(args[1]), integer(args[2] ?? 0)])
        : key === "veh_wash_float" ? (windows
            ? [args[0], Math.fround(args[1]), 0, ptr(0)]
            : [args[0], Math.fround(args[1])])
        : key === "veh_wash_grime" ? (windows
            ? [args[0], Math.fround(args[1]), 0, 1, ptr(0)]
            : [args[0], Math.fround(args[1])])
        : winTypes.map((_, i) => args[i] && typeof args[i] === "object" ? args[i] : ptr((args[i] ?? 0) >>> 0));
    if (Process.platform === "windows") {
        const fn = new NativeFunction(target, result, winTypes, {abi:"win64"});
        return fn(...makeWords(true));
    }
    if (Process.platform !== "linux") throw new Error("Unsupported platform");
    if (!gameRoutines.has(key)) {
        const code = Memory.alloc(Process.pageSize);
        code.writeByteArray(PROFILE.commands.wine[key]);
        if (!Memory.protect(code, Process.pageSize, "r-x")) throw new Error("Wine adapter unavailable");
        gameRoutines.set(key, {code, fn:new NativeFunction(code, result, ["pointer", ...linuxTypes])});
    }
    return gameRoutines.get(key).fn(target, ...makeWords(false));
}

let wantedLock = null, wantedDelay = 0, heldDoors = false, doorCursor = null, doorDelay = 0;
let gameplayError = null, worldEpoch = 0;
function resetGameplay() {
    ++worldEpoch;
    wantedLock = doorCursor = gameplayError = null;
    heldDoors = false;
    doorDelay = wantedDelay = 0;
    resetCombat();
    resetAutopilot();
    resetRegistration();
    resetBuckMe();
    resetMission();
}
function wanted(player) {
    const state = player.wanted();
    if (!state) throw new Error("Wanted component unavailable");
    return {handle:player.handle, ...state, lock:wantedLock};
}
function requestStars(player, level) {
    const before = wanted(player);
    if (before.level !== level || (!level && before.points))
        gameCall("gameWanted", player.ptr, level);
    const after = wanted(player);
    return {...after, requested:level, previous:before.level, verified:after.level === level && (level > 0 || !after.points)};
}
function setWantedLevel(player, value) {
    const level = integer(value, 6);
    wantedLock = null;
    return requestStars(player, level);
}
function clearWanted(player) { return setWantedLevel(player, 0); }
function lockWantedLevel(player, value) {
    if (value === false) { wantedLock = null; return wanted(player); }
    const level = integer(value, 6);
    const result = requestStars(player, level);
    wantedLock = level;
    wantedDelay = 15;
    return {...result, lock:level};
}
function neverWanted(player, enabled = true) {
    if (typeof enabled !== "boolean") throw new TypeError("Expected boolean");
    return lockWantedLevel(player, enabled ? 0 : false);
}

function doorParts(entity) {
    const [slot, owner, state, target, mode] = gameplay.door;
    if (!(entity instanceof CObject) || !entity.alive()) throw new Error("Stale object handle");
    const entry = entity.component("object", slot);
    if (!entry || entry.stride < state + Process.pointerSize) throw new Error("Missing door component");
    const component = ptr(entry.address), data = component.add(state).readPointer();
    if (data.isNull() || !component.add(owner).readPointer().equals(entity.ptr))
        throw new Error("Door is not initialized");
    return {component, data, target:data.add(target).readU16(), mode:data.add(mode).readU8()};
}
function listDoors(radius, cursor, limit = 100) {
    const page = entities.list({types:[4], component:{scope:"object", id:gameplay.door[0]},
                                radius, cursor, limit, budget:4096});
    return {...page, items:page.items.map(row => {
        try {
            const d = doorParts(entities.resolve(row.handle));
            return {...row, ready:true, targetOpen:d.mode === 2 && d.target === 0x3c00};
        } catch (e) { return {...row, ready:false, error:e.message}; }
    })};
}
function moveDoor(handle, open) {
    handle = integer(handle);
    const entity = entities.resolve(handle), door = doorParts(entity);
    gameCall("gameDoor", door.component, open ? 1 : 0);
    const after = doorParts(entity);
    return {handle, open, targetAccepted:after.mode === 2 && after.target === (open ? 0x3c00 : 0)};
}
function openDoor(player, handle) { return moveDoor(handle, true); }
function closeDoor(player, handle) { return moveDoor(handle, false); }
function doorBatch(player, radius, apply) {
    const epoch = worldEpoch, owner = player.handle;
    const result = {total:0, accepted:0, unavailable:0, failed:0, items:[]};
    function step(current, cursor) {
        if (epoch !== worldEpoch || current.handle !== owner) throw new Error("World or player changed");
        const page = listDoors(radius, cursor, 12);
        for (const row of page.items) {
            ++result.total;
            if (!row.ready) { ++result.unavailable; continue; }
            try {
                const item = apply(row.handle);
                result.items.push(item);
                if (item.targetAccepted) ++result.accepted;
                else ++result.failed;
            } catch (e) { ++result.failed; result.items.push({handle:row.handle,error:e.message}); }
        }
        return page.next ? enqueueFrame(() => runCommand(step, [page.next])) : result;
    }
    return step(player);
}
function openAllDoors(player, radius) { return doorBatch(player, radius, h => moveDoor(h, true)); }
function doorsAlwaysOpen(player, enabled = true) {
    if (typeof enabled !== "boolean") throw new TypeError("Expected boolean");
    heldDoors = enabled;
    doorCursor = null;
    doorDelay = 0;
    return {enabled};
}
function vehicleDoors(player, handle, open) {
    const v = handle === undefined ? player.vehicle(true) : entities.resolve(integer(handle));
    if (!(v instanceof CVehicle) || !v.alive()) throw new Error("No active vehicle");
    const [owner,count,array,stride,desc,parent,flags,id] = gameplay.vehicle;
    const entry = v.component("vehicle", vehSlots.VEHC_DOOR);
    if (!entry || entry.stride < array + Process.pointerSize) throw new Error("Vehicle has no door component");
    const c = ptr(entry.address), n = c.add(count).readU32(), first = c.add(array).readPointer();
    if (!c.add(owner).readPointer().equals(v.ptr) || n > 64 || (n && first.isNull()))
        throw new Error("Invalid vehicle door table");
    const requested = [], skipped = [];
    for (let i=0; i<n; ++i) {
        if (!v.alive() || !c.add(array).readPointer().equals(first) || c.add(count).readU32() !== n)
            throw new Error("Vehicle doors changed");
        const row = first.add(i * stride), key = row.add(id).readU32(), info = row.add(desc).readPointer();
        if (!row.add(parent).readPointer().equals(v.ptr) || info.isNull() ||
            (info.add(gameplay.doorDisabled).readU8() & 1) || (row.add(flags).readU32() & 0x40000)) {
            skipped.push(key);
            continue;
        }
        gameCall(open ? "gameVehicleOpen" : "gameVehicleClose", v.ptr, key, 0, 0);
        requested.push(key);
    }
    return {handle:v.handle, open, requested, skipped};
}
function openVehicleDoors(player, handle) { return vehicleDoors(player, handle, true); }
function closeVehicleDoors(player, handle) { return vehicleDoors(player, handle, false); }

function parseRepairOptions(options) {
    if (options === undefined || options === null) return {wash:true, refuel:true, maxFrames:8};
    if (typeof options !== "object" || Array.isArray(options))
        throw new TypeError("Expected an options object");
    const wash = options.wash ?? true;
    const refuel = options.refuel ?? true;
    const maxFrames = options.maxFrames === undefined ? 8 : integer(options.maxFrames, 30, 1);
    if (typeof wash !== "boolean" || typeof refuel !== "boolean")
        throw new TypeError("wash and refuel must be booleans");
    return {wash, refuel, maxFrames};
}
function vehicleEnginePtr(v) {
    const [, , , , , , engArrayOff] = repairProfile.engine;
    const c = v.component("vehicle", vehSlots.VEHC_ENGINE);
    if (!c || c.stride < engArrayOff + Process.pointerSize) return null;
    const p = ptr(c.address);
    const owner = p.add(8).readPointer().and(ptr("0xfffffffffffffff0"));
    if (!owner.equals(v.ptr)) return null;
    return p;
}
function vehicleGraphicsPtr(v) {
    const [gfxSlot, gfxMinSize, gfxOwner] = repairProfile.gfx;
    const c = v.component("vehicle", gfxSlot);
    if (!c || c.stride < gfxMinSize) return null;
    const p = ptr(c.address);
    if (!p.add(gfxOwner).readPointer().and(ptr("0xfffffffffffffff0")).equals(v.ptr)) return null;
    return p;
}
function readVehicleRepairState(v) {
    const [vehFlagsOff, dmgFlagsOff, dmgLastFixedOff] = repairProfile.flags;
    const [fuelCountOff, fuelArrayOff, fuelStride, fuelMaxOff, fuelCurOff,
           engCountOff, engArrayOff, engStride, engMaxOff, engCurOff, engDmgOff] = repairProfile.engine;
    const [, , , , , , , dirt0Off, dirt2Off, wetOff, mudOff, dustOff, grimeOff] = repairProfile.gfx;
    const dmg = vehicleDamage(v);
    const health = dmg ? v.health() : null;
    const damageWrecked = dmg ? (dmg.ptr.add(dmgFlagsOff).readU8() & 1) !== 0 : false;
    const lastFixedTimeMs = dmg ? dmg.ptr.add(dmgLastFixedOff).readU32() : null;
    const vehicleWrecked = (v.ptr.add(vehFlagsOff).readU8() & 0x80) !== 0;
    const eng = vehicleEnginePtr(v);
    const engines = [];
    const fuelTanks = [];
    if (eng) {
        const nEng = eng.add(engCountOff).readU32(), eArr = eng.add(engArrayOff).readPointer();
        if (nEng <= 16 && !eArr.isNull()) {
            for (let i = 0; i < nEng; ++i) {
                const rec = eArr.add(i * engStride);
                engines.push({
                    health:rec.add(engCurOff).readFloat(),
                    maxHealth:rec.add(engMaxOff).readFloat(),
                    damaged:rec.add(engDmgOff).readU8() !== 0
                });
            }
        }
        const nFuel = eng.add(fuelCountOff).readU32(), fArr = eng.add(fuelArrayOff).readPointer();
        if (nFuel <= 16 && !fArr.isNull()) {
            for (let i = 0; i < nFuel; ++i) {
                const tank = fArr.add(i * fuelStride);
                fuelTanks.push({
                    current:tank.add(fuelCurOff).readFloat(),
                    max:tank.add(fuelMaxOff).readFloat()
                });
            }
        }
    }
    const gfx = vehicleGraphicsPtr(v);
    const dirt = gfx ? {
        dirt:gfx.add(dirt0Off).readFloat(),
        dirtLayer2:gfx.add(dirt2Off).readFloat(),
        wetness:gfx.add(wetOff).readFloat(),
        mud:gfx.add(mudOff).readFloat(),
        dust:gfx.add(dustOff).readFloat(),
        grime:gfx.add(grimeOff).readFloat()
    } : null;
    return {health, damageWrecked, vehicleWrecked, lastFixedTimeMs, engines, fuelTanks, dirt};
}
function isVehicleRepaired(state, opts) {
    if (state.vehicleWrecked || state.damageWrecked) return false;
    if (state.health && (!Number.isFinite(state.health.damageFraction) || state.health.damageFraction > 1e-4))
        return false;
    for (const e of state.engines) {
        if (e.damaged) return false;
        if (Number.isFinite(e.maxHealth) && e.maxHealth > 0 &&
            (!Number.isFinite(e.health) || e.health < e.maxHealth - 1e-2)) return false;
    }
    if (opts.refuel) {
        for (const t of state.fuelTanks) {
            if (Number.isFinite(t.max) && t.max > 0 &&
                (!Number.isFinite(t.current) || t.current < t.max - 1e-2)) return false;
        }
    }
    if (opts.wash && state.dirt) {
        for (const val of Object.values(state.dirt)) {
            if (!Number.isFinite(val) || val > 1e-4) return false;
        }
    }
    return true;
}
function refillVehicleFuel(v) {
    const eng = vehicleEnginePtr(v);
    if (!eng) return 0;
    const [fuelCountOff, fuelArrayOff, fuelStride] = repairProfile.engine;
    const count = eng.add(fuelCountOff).readU32(), arr = eng.add(fuelArrayOff).readPointer();
    if (!count || count > 16 || arr.isNull()) return 0;
    for (let i = 0; i < count; ++i) {
        if (!v.alive() || !eng.add(fuelArrayOff).readPointer().equals(arr) ||
            eng.add(fuelCountOff).readU32() !== count)
            throw new Error("Vehicle fuel tanks changed");
        gameCall("gameVehRefillFuel", arr.add(i * fuelStride));
    }
    return count;
}
function washVehicleGraphics(v) {
    const gfx = vehicleGraphicsPtr(v);
    if (!gfx) return false;
    const [, , , lockDust, lockWet, lockMud, lockGrime] = repairProfile.gfx;
    gameCall("gameVehSetDirtLayer", gfx, 0, 0);
    gameCall("gameVehSetDirtLayer", gfx, 0, 2);
    gfx.add(lockDust).writeU8(0);
    gfx.add(lockWet).writeU8(0);
    gfx.add(lockMud).writeU8(0);
    gfx.add(lockGrime).writeU8(0);
    gameCall("gameVehSetWetness", gfx, 0);
    gameCall("gameVehSetMud", gfx, 0);
    gameCall("gameVehSetDust", gfx, 0);
    gameCall("gameVehSetGrime", gfx, 0);
    return true;
}
function finishVehicleRepair(identity, opts, result) {
    return enqueueFrame(() => {
        ++result.framesWaited;
        return runCommand(() => {
            if (worldEpoch !== identity.epoch) return {...result, status:"interrupted", verified:false, error:"World changed"};
            const current = entities.resolve(identity.handle);
            if (!(current instanceof CVehicle) || address(current.ptr) !== identity.address ||
                (current.model?.get("modelKey") ?? null) !== identity.model || !current.alive())
                return {...result, status:"vehicle-gone", verified:false};
            checkedVtable(current);
            const after = readVehicleRepairState(current);
            result.after = after;
            result.health = after.health;
            const ok = isVehicleRepaired(after, opts);
            if (ok || result.framesWaited >= opts.maxFrames) {
                result.verified = ok;
                result.status = ok ? "repaired" : "pending";
                return result;
            }
            return finishVehicleRepair(identity, opts, result);
        }, []);
    }).catch(e => ({...result, status:"interrupted", verified:false, error:e.message}));
}
function repairVehicleCore(player, targetHandle, options) {
    const opts = parseRepairOptions(options);
    let v;
    if (targetHandle === undefined || targetHandle === null) {
        v = player.vehicle(true);
        if (!(v instanceof CVehicle) || !v.alive()) throw new Error("No active vehicle");
    } else {
        const raw = typeof targetHandle === "object" && targetHandle !== null && "handle" in targetHandle
            ? targetHandle.handle : targetHandle;
        v = commandTarget(raw);
        if (!(v instanceof CVehicle)) throw new Error("Expected a vehicle handle");
    }
    checkedVtable(v);
    const summary = v.summary();
    const before = readVehicleRepairState(v);
    const identity = {
        handle:v.handle,
        address:address(v.ptr),
        model:v.model?.get("modelKey") ?? null,
        epoch:worldEpoch
    };
    if (!v.alive()) throw new Error("Vehicle changed before repair");
    gameCall("gameVehFix", v.ptr);
    const tanksRefilled = opts.refuel ? refillVehicleFuel(v) : 0;
    const washed = opts.wash ? washVehicleGraphics(v) : false;
    const result = {
        handle:v.handle,
        modelName:summary.modelName,
        vehicleKind:summary.vehicleKind,
        vehicleClass:summary.vehicleClass,
        requested:opts,
        fixQueued:true,
        tanksRefilled,
        washed,
        framesWaited:0,
        status:"pending",
        verified:false,
        health:before.health,
        before,
        after:null
    };
    return finishVehicleRepair(identity, opts, result);
}
function repairActiveVehicle(player, options) {
    return repairVehicleCore(player, undefined, options);
}
function repairVehicle(player, handleOrOptions, options) {
    if (handleOrOptions !== undefined && handleOrOptions !== null &&
        typeof handleOrOptions === "object" && !Array.isArray(handleOrOptions) && !("handle" in handleOrOptions))
        return repairVehicleCore(player, undefined, handleOrOptions);
    return repairVehicleCore(player, handleOrOptions, options);
}

function gameplayTick() {
    if (savePending || (wantedLock === null && !heldDoors && !combatActive())) return;
    try {
        const state = app();
        if (state.state !== enums.CAppState.CAPP_RUNGAME || state.gamePaused || state.systemPaused) return;
        const player = entities.player();
        if (!player?.alive()) return;
        combatTick(player);
        if (wantedLock !== null && wantedDelay-- <= 0) {
            wantedDelay = 15;
            const now = wanted(player);
            if (now.level !== wantedLock || (!wantedLock && now.points)) requestStars(player, wantedLock);
            else wantedDelay = 0;
        }
        if (heldDoors && doorDelay-- <= 0) {
            const page = listDoors(undefined, doorCursor ?? undefined, 8);
            doorCursor = page.next;
            doorDelay = doorCursor ? 1 : 30;
            for (const row of page.items)
                if (row.ready && !row.targetOpen) moveDoor(row.handle, true);
        }
    } catch (e) { gameplayError = e.message; doorDelay = wantedDelay = 30; }
}
