function readBoundedCString(p, maxLen = 128) {
    if (!p || p.isNull() || p.compare(ptr(0x10000)) < 0) return null;
    return attempt(() => {
        let out = "";
        for (let i = 0; i < maxLen; ++i) {
            const b = p.add(i).readU8();
            if (b === 0) return out.length ? out : null;
            if (b < 0x20 || b > 0x7e) return null;
            out += String.fromCharCode(b);
        }
        return null;
    });
}
function vehicleTypeName(kind) {
    const k = Object.keys(enums.fnd_VehicleType).find(name => enums.fnd_VehicleType[name] === kind);
    return k ? k.slice(7) : null;
}
function readVehicleModelName(dataPtr) {
    if (!dataPtr || dataPtr.isNull()) return null;
    return attempt(() => readBoundedCString(dataPtr.add(PROFILE.commands.registry.modelName).readPointer()));
}
function vehicleModelName(key) {
    if (!key || key === "0x0") return null;
    return attempt(() => {
        const r = PROFILE.commands.registry, [countAt, offsetsAt, sortedAt, dirtyAt] = r.manager;
        const [dataAt, readyAt, keyAt] = r.entry;
        const manager = globalPtr("vehicleMetadata"), base = globalPtr("vehicleMetadataBase");
        if (manager.isNull() || base.isNull()) return null;
        const count = manager.add(countAt).readU32(), table = manager.add(offsetsAt).readPointer();
        if (!count || count > 131072 || table.isNull()) return null;
        const wanted = uint64(key);
        const sorted = manager.add(sortedAt).readU8() === 1 && manager.add(dirtyAt).readU8() !== 1;
        let lo = 0, hi = count;
        while (lo < hi) {
            const i = sorted ? (lo + hi) >>> 1 : lo;
            const offset = table.add(i * 4).readU32();
            if (!offset) { if (sorted) return null; lo = i + 1; continue; }
            const entry = base.add(offset);
            const cmp = entry.add(keyAt).readU64().compare(wanted);
            if (cmp === 0) {
                if (entry.add(readyAt).readU8() !== 1) return null;
                return readVehicleModelName(entry.add(dataAt).readPointer());
            }
            if (sorted && cmp > 0) hi = i;
            else lo = i + 1;
        }
        return null;
    });
}
function resolveVehicleModel(model) {
    const raw = model && typeof model === "object" ? (model.key ?? model.name) : model;
    if (typeof raw !== "string" || !raw.trim()) throw new Error("Expected a vehicle model name or key");
    const input = raw.trim();
    if (/^0x[0-9a-f]{1,16}$/i.test(input)) {
        const key = uint64(input), data = vehicleRecord("vehicleMetadata", key, true);
        if (!data) throw new Error("Expected a vehicle model key");
        return {key:hex(key), name:readVehicleModelName(data)};
    }
    const r = PROFILE.commands.registry;
    const {manager:[countOff, offsetsOff], entry:[dataOff, readyOff, keyOff]} = r;
    const registry = globalPtr("vehicleMetadata"), base = globalPtr("vehicleMetadataBase");
    if (registry.isNull() || base.isNull()) throw new Error("Vehicle metadata unavailable");
    const n = registry.add(countOff).readU32(), table = registry.add(offsetsOff).readPointer();
    if (n > 131072 || table.isNull()) throw new Error("Invalid vehicle registry");
    const target = input.toLowerCase();
    let match = null;
    for (let i = 0; i < n; ++i) {
        const offset = table.add(i * 4).readU32();
        if (!offset) continue;
        const entry = base.add(offset);
        if (entry.add(readyOff).readU8() !== 1) continue;
        const dataPtr = entry.add(dataOff).readPointer();
        const name = readVehicleModelName(dataPtr);
        if (name && name.toLowerCase() === target) {
            if (match) throw new Error("Ambiguous vehicle model name " + input);
            match = {key:hex(entry.add(keyOff).readU64()), name};
        }
    }
    if (!match) throw new Error("Unknown vehicle model " + input);
    return match;
}

function listVehicleModels(query = "", start = 0, limit = 64, budget = 4096) {
    const r = PROFILE.commands.registry;
    const {manager:[count, offsets], entry:[data, ready, key]} = r;
    const registry = globalPtr("vehicleMetadata"), base = globalPtr("vehicleMetadataBase");
    if (registry.isNull() || base.isNull()) throw new Error("Vehicle metadata unavailable");
    const n = registry.add(count).readU32(), table = registry.add(offsets).readPointer();
    if (n > 131072 || table.isNull()) throw new Error("Invalid vehicle registry");
    const needle = query == null ? "" : String(query).toLowerCase();
    return sparsePage(n, slot => {
        const offset = table.add(slot*4).readU32();
        if (!offset) return null;
        const entry = base.add(offset), modelKey = hex(entry.add(key).readU64());
        const dataPtr = entry.add(data).readPointer();
        const isReady = entry.add(ready).readU8() === 1 && !dataPtr.isNull();
        const name = isReady ? readVehicleModelName(dataPtr) : null;
        const vehicleKind = isReady ? attempt(() => dataPtr.add(r.vehicleType).readS32()) : null;
        const vehicleType = vehicleKind != null ? vehicleTypeName(vehicleKind) : null;
        if (needle && !modelKey.includes(needle) &&
            !(name && name.toLowerCase().includes(needle)) &&
            !(vehicleType && vehicleType.toLowerCase().includes(needle))) return null;
        return {slot, name, key:modelKey, vehicleType, vehicleKind, ready:isReady};
    }, start, limit, budget);
}

function releaseSpawn(p) {
    const [tag, nested, capacity, count, array, ref, count2, array2] = gameplay.cleanup;
    p.add(tag).writeU64(22);
    gameCall("gameSpawnCleanup", p.add(nested));
    p.add(capacity).writeU64(16);
    p.add(count).writeU32(0);
    const first = p.add(array).readPointer();
    if (!first.isNull()) gameCall("gameSpawnFree", first);
    p.add(array).writePointer(ptr(0));
    p.add(count-4).writeU32(0);
    gameCall("gameSpawnRelease", p.add(ref).readPointer());
    p.add(count2).writeU32(0);
    const second = p.add(array2).readPointer();
    if (!second.isNull()) gameCall("gameSpawnFree", second);
}

function submitSpawn(key, point, heading) {
    for (const name of ["gameSpawnInit","gameSpawnQueue","gameSpawnCleanup","gameSpawnRelease",
        "gameSpawnFree","gameModelHold","gameModelHeld","gameModelDrop","gameNoop"]) checkedCode(name);
    const [size, category, model, pair, matrix, position, flag, flags, kind] = gameplay.spawn;
    // A whole page provides the alignment required by the AVX request copies.
    if (size+160 > Process.pageSize) throw new Error("Creation request exceeds page size");
    const p = Memory.alloc(Process.pageSize), callbacks = p.add(size+32);
    const index = callbacks.add(112), hold = callbacks.add(120);
    index.writeU32(K.STR_LOCAL_INVALID);
    gameCall("gameModel", ptr(key), index, 0);
    const id = index.readU32();
    if ((id & K.STR_LOCAL_INVALID) === K.STR_LOCAL_INVALID) throw new Error("Model unavailable");
    gameCall("gameModelHold", hold, id);
    try {
        if (!(gameCall("gameModelHeld", hold) & 255)) throw new Error("Model reference unavailable");
        gameCall("gameSpawnInit", p);
        try {
            p.add(category).writeU16(16);
            p.add(model).writeU32(id);
            p.add(pair).writeU32(4);
            p.add(pair+4).writeU32(5);
            const c = Math.cos(heading), s = Math.sin(heading);
            [c,s,0,0,-s,c,0,0,0,0,1,0].forEach((value,i) => p.add(matrix+4*i).writeFloat(value));
            [point.x,point.y,point.z,0].forEach((value,i) => p.add(position+4*i).writeFloat(value));
            p.add(flag).writeU8(1);
            p.add(flags).writeU16(257);
            p.add(kind).writeU8(9);
            for (const start of [0,32]) {
                callbacks.add(start).writePointer(callbacks.add(96));
                for (const i of [8,16,24]) callbacks.add(start+i).writePointer(root("gameNoop"));
            }
            const request = gameCall("gameSpawnQueue", callbacks, callbacks.add(32), p, callbacks.add(64));
            if (request === 0xffffffff) throw new Error("Vehicle queue rejected creation");
            return {request, id, key, position:point, heading};
        } finally { releaseSpawn(p); }
    } finally { gameCall("gameModelDrop", hold); }
}

function readOwnershipComp(vehicle) {
    const [slot, ownerOff, , , , , , , , listFnOff] = gameplay.ownership;
    const entry = vehicle.component("shared", slot);
    if (!entry || entry.stride < listFnOff + Process.pointerSize) return null;
    const comp = ptr(entry.address);
    const back = comp.add(ownerOff).readPointer().and(ptr("0xfffffffffffffff0"));
    if (!back.equals(vehicle.ptr)) return null;
    return comp;
}

function readVehicleOwnership(vehicle) {
    const [, , histCountOff, histArrOff, histStride, histFlagsOff, flagsOff] = gameplay.ownership;
    const comp = readOwnershipComp(vehicle);
    const modInfo = attempt(() => readVehicleModInfo(vehicle)) ?? {tracker:null};
    let flags = 0, historyCount = 0, historyStolen = false;
    if (comp) {
        flags = comp.add(flagsOff).readU32();
        historyCount = comp.add(histCountOff).readU32();
        const histArr = comp.add(histArrOff).readPointer();
        if (historyCount > 0 && historyCount <= 64 && !histArr.isNull()) {
            for (let i = 0; i < historyCount; ++i) {
                if ((histArr.add(i * histStride + histFlagsOff).readU8() & 0x02) !== 0) {
                    historyStolen = true;
                    break;
                }
            }
        }
    }
    return {
        handle:vehicle.handle,
        attached:!!comp,
        flags,
        hasBeenOwnedByPlayer:(flags & 0x02) !== 0,
        cannotBeStolen:(flags & 0x04) !== 0,
        isStolen:(flags & 0x08) !== 0,
        reportedStolen:(flags & 0x20) !== 0,
        suppressStolenCheck:(flags & 0x40) !== 0,
        historyCount,
        historyStolen,
        tracker:modInfo.tracker ? {hash:modInfo.tracker.hash, name:modInfo.tracker.name, stolen:modInfo.tracker.stolen} : null,
    };
}

function applyVehicleStolenState(vehicle, stolen, stripTracker = !stolen) {
    const [slot, , histCountOff, histArrOff, histStride, histFlagsOff, flagsOff,
        listAOff, listBOff, listFnOff, compFlagsOff] = gameplay.ownership;
    let comp = readOwnershipComp(vehicle), attachedNow = false;
    if (!comp) {
        const mgr = globalPtr("entityComponentMgr");
        if (!mgr.isNull()) {
            const compFlags = vehicle.ptr.add(compFlagsOff).readU16();
            regEntityAddComp(mgr, vehicle.ptr, compFlags, slot);
            comp = readOwnershipComp(vehicle);
            attachedNow = !!comp;
        }
    }
    const changedBits = [];
    let historyCleared = 0, trackerRemoved = null;
    if (comp) {
        const updates = stolen ? [[2, 0], [3, 1], [6, 0]] : [[1, 1], [2, 1], [3, 0], [5, 0], [6, 1]];
        let flags = comp.add(flagsOff).readU32();
        for (const [bit, want] of updates) {
            const mask = 1 << bit;
            if (((flags & mask) !== 0 ? 1 : 0) === want) continue;
            flags = want ? (flags | mask) : (flags & ~mask);
            comp.add(flagsOff).writeU32(flags >>> 0);
            changedBits.push(bit);
            const a = comp.add(listAOff).readU64(), b = comp.add(listBOff).readU64();
            if (!a.or(b).equals(0)) {
                const fn = comp.add(listFnOff).readPointer();
                if (!fn.isNull() && fn.compare(ptr(0x10000)) >= 0) regRawPtr4(fn, comp.add(listAOff), bit);
            }
        }
        if (!stolen) {
            const histCount = comp.add(histCountOff).readU32();
            const histArr = comp.add(histArrOff).readPointer();
            if (histCount > 0 && histCount <= 64 && !histArr.isNull()) {
                for (let i = 0; i < histCount; ++i) {
                    const fPtr = histArr.add(i * histStride + histFlagsOff);
                    const f = fPtr.readU8();
                    if ((f & 0x02) !== 0) {
                        fPtr.writeU8(f & ~0x02);
                        ++historyCleared;
                    }
                }
            }
        }
    }
    if (!stolen && stripTracker) {
        const modInfo = attempt(() => readVehicleModInfo(vehicle));
        if (modInfo?.comp && modInfo.tracker?.stolen) {
            const ok = (regCall("gameRegVehModRemove", modInfo.comp, modInfo.tracker.rawHash, 0).toUInt32() & 0xff) !== 0;
            if (ok) trackerRemoved = {hash:modInfo.tracker.hash, name:modInfo.tracker.name};
        }
    }
    return {
        ...readVehicleOwnership(vehicle),
        applied:!!comp || !!trackerRemoved,
        attachedNow,
        changedBits,
        historyCleared,
        trackerRemoved,
    };
}

function vehicleOwnershipStatus(player, handle) {
    return readVehicleOwnership(resolveTargetVehicle(player, handle?.handle ?? handle));
}

function setVehicleStolen(player, stolen = false, handleOrOptions, maybeOptions) {
    if (typeof stolen !== "boolean") throw new TypeError("stolen must be a boolean");
    let handle = handleOrOptions, options = maybeOptions;
    if (handleOrOptions && typeof handleOrOptions === "object") {
        if (own(handleOrOptions, "handle") && handleOrOptions.handle != null) {
            handle = handleOrOptions.handle;
            options = maybeOptions ?? (own(handleOrOptions, "stripTracker") ? handleOrOptions : undefined);
        } else {
            handle = undefined;
            options = handleOrOptions;
        }
    }
    if (options !== undefined && (typeof options !== "object" || options === null || Array.isArray(options)))
        throw new TypeError("Expected an options object");
    const stripTracker = options?.stripTracker ?? !stolen;
    if (typeof stripTracker !== "boolean") throw new TypeError("stripTracker must be a boolean");
    return applyVehicleStolenState(resolveTargetVehicle(player, handle), stolen, stripTracker);
}

let spawnPending = false;
async function spawnVehicle(player, model, position, direction, options) {
    if (spawnPending) throw new Error("Vehicle creation in progress");
    if (options === undefined && direction && typeof direction === "object") {
        options = direction;
        direction = undefined;
    } else if (options === undefined && direction === undefined && position && typeof position === "object" &&
        !own(position, "x") && !own(position, "y") && !own(position, "z") &&
        (own(position, "stolen") || own(position, "stripTracker") ||
         own(position, "position") || own(position, "heading") || own(position, "direction"))) {
        options = position;
        position = options.position;
        direction = options.heading ?? options.direction;
    }
    if (options !== undefined && (typeof options !== "object" || options === null || Array.isArray(options)))
        throw new TypeError("Expected an options object");
    const stolen = options?.stolen ?? false;
    const stripTracker = options?.stripTracker ?? !stolen;
    if (typeof stolen !== "boolean" || typeof stripTracker !== "boolean")
        throw new TypeError("stolen and stripTracker must be booleans");
    const resolved = resolveVehicleModel(model);
    const origin = player.position, heading = direction ?? player.heading;
    const point = position == null ? {x:origin.x-7*Math.sin(heading), y:origin.y+7*Math.cos(heading), z:origin.z+0.5}
        : {x:position.x, y:position.y, z:position.z};
    if (!Number.isFinite(heading) || !validPoint(point) || Math.abs(point.x)>=32768 ||
        Math.abs(point.y)>=32768 || Math.abs(point.z)>=2700) throw new Error("Invalid spawn transform");
    const pool = EntityPool.open(2);
    if (!pool?.ready || pool.capacity - pool.get("usedCount") < 5) throw new Error("Vehicle pool unavailable or full");
    const before = new Set(pool.handles()), epoch = worldEpoch;
    spawnPending = true;
    try {
        const result = {...submitSpawn(resolved.key, point, heading), name:resolved.name};
        const deadline = Date.now()+15000;
        while (Date.now() < deadline) {
            const match = await enqueueFrame(() => runCommand(current => {
                if (epoch !== worldEpoch || current.handle !== player.handle) throw new Error("World or player changed");
                const live = EntityPool.open(2);
                if (!live?.ready) return null;
                for (const handle of live.handles()) {
                    if (before.has(handle)) continue;
                    const v = live.resolve(handle);
                    if (v?.model?.summary().key === result.key && length(delta(v.position,point)) <= 10) {
                        const ownership = stolen ? readVehicleOwnership(v) : applyVehicleStolenState(v, false, stripTracker);
                        return {vehicle:v.summary(), ownership};
                    }
                }
                return null;
            }, []));
            if (match) return {...result, observed:true, handle:match.vehicle.handle, vehicle:match.vehicle, ownership:match.ownership};
        }
        return {...result, observed:false, handle:null};
    } finally { spawnPending = false; }
}
