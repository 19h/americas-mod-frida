// Personal vehicle registration via native inventory transactions, snapshots,
// decorators and CVehicleInventoryComponent binding. See command-evidence.md.
const regProfile = PROFILE.commands.registration;
const regRoutines = new Map();
let regPending = false;

const regTrackerNames = new Map([
    [regProfile.trackers[0], "BASIC_TRACKER"],
    [regProfile.trackers[1], "INTEGRATED_TRACKER"],
    [regProfile.trackers[2], "ADVANCED_TRACKER"],
    [regProfile.trackers[3], "LAW_ENFORCEMENT_TRACKER"],
    [regProfile.trackers[4], "MILITARY_TRACKER"],
    [regProfile.trackers[5], "AIRCRAFT_TRACKER"],
]);
const regStolenTrackers = new Set(regProfile.trackers);

function regWineAdapter(key, resultType, linuxTypes) {
    if (!regRoutines.has(key)) {
        const code = Memory.alloc(Process.pageSize);
        code.writeByteArray(PROFILE.commands.wine[key]);
        if (!Memory.protect(code, Process.pageSize, "r-x"))
            throw new Error("Wine adapter unavailable for " + key);
        regRoutines.set(key, {code, fn:new NativeFunction(code, resultType, ["pointer", ...linuxTypes])});
    }
    return regRoutines.get(key).fn;
}

function regRawPtr4(target, a = 0, b = 0, c = 0, d = 0) {
    const args = [a, b, c, d].map(v => v instanceof NativePointer ? v : ptr((v ?? 0) >>> 0));
    if (Process.platform === "windows") {
        return new NativeFunction(target, "pointer", ["pointer", "pointer", "pointer", "pointer"], {abi:"win64"})(...args);
    }
    if (Process.platform !== "linux") throw new Error("Unsupported platform");
    return regWineAdapter("game_ptr4", "pointer", ["pointer", "pointer", "pointer", "pointer"])(target, ...args);
}

function regCall(name, a = 0, b = 0, c = 0, d = 0) {
    return regRawPtr4(checkedCode(name), a, b, c, d);
}

function regResolveDest(inv, itemHash, qty, outList) {
    const target = checkedCode("gameRegResolveDest");
    if (Process.platform === "windows") {
        const fn = new NativeFunction(target, "uint32",
            ["pointer", "uint32", "int64", "pointer", "pointer", "pointer"], {abi:"win64"});
        return (fn(inv, itemHash >>> 0, qty, outList, ptr(0), ptr(0)) & 0xff) !== 0;
    }
    if (Process.platform !== "linux") throw new Error("Unsupported platform");
    const fn = regWineAdapter("inv_resolve_dest", "uint32", ["pointer", "uint32", "int64", "pointer"]);
    return (fn(target, inv, itemHash >>> 0, qty, outList) & 0xff) !== 0;
}

function regAddActionInit(actionBuf, itemHash, qty, destGuid, slotHash, reasonHash, nullGuid, userData, argsBuf) {
    const target = checkedCode("gameRegAddActionInit");
    if (Process.platform === "windows") {
        const fn = new NativeFunction(target, "pointer",
            ["pointer", "uint32", "int64", "pointer", "uint32", "uint8", "uint32", "pointer", "pointer", "uint8"],
            {abi:"win64"});
        return fn(actionBuf, itemHash >>> 0, qty, destGuid, slotHash >>> 0, 0, reasonHash >>> 0, nullGuid, userData, 1);
    }
    if (Process.platform !== "linux") throw new Error("Unsupported platform");
    argsBuf.writePointer(actionBuf);
    argsBuf.add(8).writePointer(destGuid);
    argsBuf.add(16).writePointer(nullGuid);
    argsBuf.add(24).writePointer(userData);
    argsBuf.add(32).writeS64(qty);
    argsBuf.add(40).writeU32(itemHash >>> 0);
    argsBuf.add(44).writeU32(slotHash >>> 0);
    argsBuf.add(48).writeU32(reasonHash >>> 0);
    argsBuf.add(52).writeU32(0);
    return regWineAdapter("inv_add_action_init", "pointer", ["pointer"])(target, argsBuf);
}

function regEntityAddComp33(mgr, entityPtr, compFlags) {
    const target = checkedCode("gameRegEntityAddComp");
    if (Process.platform === "windows") {
        const fn = new NativeFunction(target, "pointer",
            ["pointer", "pointer", "uint32", "uint32", "uint8", "uint8", "uint8", "uint8", "uint32"], {abi:"win64"});
        return fn(mgr, entityPtr, compFlags >>> 0, 33, 1, 1, 1, 1, 5);
    }
    if (Process.platform !== "linux") throw new Error("Unsupported platform");
    return regWineAdapter("entity_add_comp33", "pointer", ["pointer", "pointer", "uint32"])(
        target, mgr, entityPtr, compFlags >>> 0);
}

function regEntityAddComp(mgr, entityPtr, compFlags, compId) {
    const target = checkedCode("gameRegEntityAddComp");
    if (Process.platform === "windows") {
        const fn = new NativeFunction(target, "pointer",
            ["pointer", "pointer", "uint32", "uint32", "uint8", "uint8", "uint8", "uint8", "uint32"], {abi:"win64"});
        return fn(mgr, entityPtr, compFlags >>> 0, compId >>> 0, 1, 1, 1, 1, 5);
    }
    if (Process.platform !== "linux") throw new Error("Unsupported platform");
    return regWineAdapter("entity_add_comp", "pointer", ["pointer", "pointer", "uint32", "uint32"])(
        target, mgr, entityPtr, compFlags >>> 0, compId >>> 0);
}

function resetRegistration() {
    regPending = false;
}

function readGuidBytes(p) {
    return new Uint8Array(p.readByteArray(16));
}

function bytesToHex(bytes) {
    let out = "";
    for (let i = 0; i < bytes.length; ++i) out += bytes[i].toString(16).padStart(2, "0");
    return out;
}

function isNullGuidBytes(bytes, nullBytes) {
    let allZero = true, sameNull = true;
    for (let i = 0; i < 16; ++i) {
        if (bytes[i] !== 0) allZero = false;
        if (nullBytes && bytes[i] !== nullBytes[i]) sameNull = false;
    }
    return allZero || (!!nullBytes && sameNull);
}

function readNullGuidBytes() {
    return readGuidBytes(root("nullItemGuid"));
}

function resolveTargetVehicle(player, handle) {
    const v = handle == null ? player.vehicle(true) : entities.resolve(integer(handle));
    if (!(v instanceof CVehicle) || !v.alive())
        throw new Error(handle == null ? "Enter a vehicle or pass a vehicle handle" : "Invalid or stale vehicle handle");
    checkedVtable(v);
    return v;
}

function vehicleVariationItemHash(variationKey) {
    if (!variationKey) return null;
    const data = attempt(() => vehicleRecord("vehicleVariationMetadata", variationKey >>> 0, false));
    if (!data) return null;
    const itemOffset = regProfile.veh[7];
    const itemHash = data.add(itemOffset).readU32();
    return itemHash && itemHash !== 0xffffffff ? itemHash : null;
}

function readVehicleModInfo(vehicle) {
    const [modSlot, varOff, countOff, arrayOff, infoOff, slotOff, hashOff] = regProfile.veh;
    const trackerSlot = regProfile.hashes[3];
    const entry = vehicle.component("vehicle", modSlot);
    if (!entry || entry.stride < arrayOff + Process.pointerSize)
        return {comp:null, variationKey:null, modCount:0, tracker:null};
    const comp = ptr(entry.address);
    const variationKey = comp.add(varOff).readU32() || null;
    const modCount = comp.add(countOff).readU32();
    const arr = comp.add(arrayOff).readPointer();
    let tracker = null;
    if (modCount > 0 && modCount <= 256 && !arr.isNull()) {
        for (let i = 0; i < modCount; ++i) {
            const mod = pointerAt(arr, i);
            if (mod.isNull()) continue;
            const info = mod.add(infoOff).readPointer();
            if (info.isNull()) continue;
            if (info.add(slotOff).readU32() !== trackerSlot) continue;
            const modHash = mod.add(hashOff).readU32();
            tracker = {
                hash:hex(modHash),
                rawHash:modHash,
                name:regTrackerNames.get(modHash) ?? null,
                stolen:regStolenTrackers.has(modHash),
            };
            break;
        }
    }
    return {comp, variationKey, modCount, tracker};
}

function readVehiclePvBlocked(vehicle) {
    const coreSlot = regProfile.veh[8], coreFlagsOff = regProfile.veh[9];
    const pvBlockedHash = regProfile.hashes[2];
    const entry = vehicle.component("vehicle", coreSlot);
    if (!entry || entry.stride < coreFlagsOff + 4) return false;
    const comp = ptr(entry.address);
    return (regCall("gameRegVehFlagTest", comp.add(coreFlagsOff), pvBlockedHash).toUInt32() & 0xff) !== 0;
}

function readVehiclePersistent(vehicle) {
    const persistSlot = regProfile.veh[10], persistFlagsOff = regProfile.veh[11];
    const entry = vehicle.component("vehicle", persistSlot);
    if (!entry || entry.stride < persistFlagsOff + 4) return {comp:null, persistent:false};
    const comp = ptr(entry.address);
    return {comp, persistent:(comp.add(persistFlagsOff).readU32() & 0x10000) !== 0};
}

function readVehicleDecorInt(vehicle, decorHash) {
    const [,,,,,,,,,,,,,,, nextOff, keyOff, typeOff, valOff] = regProfile.inv;
    const extId = root("decorExtId").readU32();
    if (!extId) return null;
    const ext = regCall("gameRegEntityExtFind", vehicle.ptr.add(16), extId);
    if (ext.isNull()) return null;
    let node = ext.add(nextOff).readPointer(), steps = 0;
    while (!node.isNull() && steps++ < 256) {
        if (node.add(keyOff).readU32() === (decorHash >>> 0)) {
            const kind = node.add(typeOff).readU8() & 0x7f;
            return kind === 3 ? node.add(valOff).readU32() : null;
        }
        node = node.add(nextOff).readPointer();
    }
    return null;
}

function readComp33Binding(vehicle) {
    const invSlot = regProfile.veh[12], invIdOff = regProfile.veh[13], invGuidOff = regProfile.veh[14];
    const entry = vehicle.component("shared", invSlot);
    if (!entry || entry.stride < invGuidOff + 16) return null;
    const comp = ptr(entry.address);
    if (!comp.add(8).readPointer().and(ptr("0xfffffffffffffff0")).equals(vehicle.ptr)) return null;
    const invId = comp.add(invIdOff).readU32();
    const guidBytes = readGuidBytes(comp.add(invGuidOff));
    const nullBytes = readNullGuidBytes();
    const valid = invId !== 0 && invId !== 0xffffffff && !isNullGuidBytes(guidBytes, nullBytes);
    return {comp, invId, guid:valid ? bytesToHex(guidBytes) : null, guidBytes, valid};
}

function decodeVehicleUserData(udPtr) {
    const [,,,,,,,,, stateOff, ownerOff, pvIdOff, snapOff, flagsOff, activeByteOff] = regProfile.inv;
    const flags = udPtr.add(flagsOff).readU32();
    return {
        ptr:udPtr,
        state:udPtr.add(stateOff).readU32(),
        ownerId:udPtr.add(ownerOff).readU32(),
        pvId:udPtr.add(pvIdOff).readU32(),
        snapshotId:udPtr.add(snapOff).readU32(),
        flags,
        active:(flags & 0x800) !== 0,
        destroyed:(flags & 0x400) !== 0,
        registeredByte:udPtr.add(activeByteOff).readU8(),
    };
}

function readSharedVehicleItems(player) {
    const cfg = PROFILE.commands.cash, inv = moneyInventory(player);
    const [stateOff, rootOff] = cfg.roots;
    const [childrenOff, countOff, capOff, , parentOff, metaOff, slotOff, keyOff] = cfg.node;
    const [guidOff, userDataOff] = regProfile.inv;
    const shared = inv.add(stateOff).readPointer();
    if (shared.isNull()) throw new Error("Shared inventory unavailable");
    const rootNode = shared.add(rootOff).readPointer();
    if (rootNode.isNull()) throw new Error("Missing shared inventory root");
    const itemVtable = root("vehItemVtable"), udVtable = root("vehUserDataVtable"), nullBytes = readNullGuidBytes();
    const found = [], seen = new Set();
    let visited = 0;

    function walk(node, depth) {
        if (node.isNull() || depth > 12 || ++visited > 16384) return;
        const tag = address(node);
        if (seen.has(tag)) return;
        seen.add(tag);

        // CVehicleInventoryItem (vtable 0x146396980) embeds CVehicleItemUserData inline at +72 (sub_140BC6420).
        // Base CInventoryItem is only 72 bytes, so check the node vtable before reading +72.
        if (node.readPointer().equals(itemVtable)) {
            const udPtr = node.add(userDataOff);
            if (udPtr.readPointer().equals(udVtable)) {
                const info = node.add(metaOff).readPointer();
                const itemHash = info.isNull() ? 0 : info.add(keyOff).readU32();
                const parent = node.add(parentOff).readPointer();
                const guidBytes = readGuidBytes(node.add(guidOff));
                const ud = decodeVehicleUserData(udPtr);
                found.push({
                    node,
                    itemHash,
                    itemHashHex:hex(itemHash),
                    slot:hex(node.add(slotOff).readU32()),
                    parentSlot:parent.isNull() ? null : hex(parent.add(slotOff).readU32()),
                    guid:isNullGuidBytes(guidBytes, nullBytes) ? null : bytesToHex(guidBytes),
                    guidBytes,
                    ...ud,
                });
            }
        }
        const n = node.add(countOff).readU16(), cap = node.add(capOff).readU16();
        const list = node.add(childrenOff).readPointer();
        if (!n || n > cap || n > 4096 || list.isNull()) return;
        for (let i = 0; i < n; ++i) {
            const child = pointerAt(list, i);
            if (child.isNull() || !child.add(parentOff).readPointer().equals(node)) continue;
            walk(child, depth + 1);
        }
    }
    walk(rootNode, 0);
    if (!moneyInventory(player).equals(inv) || !inv.add(stateOff).readPointer().equals(shared))
        throw new Error("Shared inventory changed during scan");
    return found;
}

function summarizeVehicleItem(item) {
    if (!item) return null;
    return {
        guid:item.guid,
        itemHash:item.itemHashHex,
        slot:item.slot,
        parentSlot:item.parentSlot ?? null,
        ownerId:hex(item.ownerId),
        pvId:item.pvId,
        snapshotId:item.snapshotId,
        flags:hex(item.flags),
        active:item.active,
        destroyed:item.destroyed,
        registeredByte:item.registeredByte,
    };
}

function resolvePlayerInvId(player, inv) {
    const mgr = globalPtr("inventoryManager");
    if (mgr.isNull()) throw new Error("Inventory manager unavailable");
    let invId = regCall("gameRegInvPedId", mgr, player.ptr).toUInt32();
    if (invId !== 0 && invId !== 0xc0000001 && invId !== 0xffffffff) {
        const resolved = regCall("gameRegInvLookup", mgr, invId);
        if (resolved.equals(inv)) return invId;
    }
    // Fallback to CInventory::GetInventoryId (vtable slot 1), still verified via lookup.
    const vtbl = inv.readPointer();
    if (!vtbl.isNull()) {
        const getId = vtbl.add(Process.pointerSize).readPointer();
        if (!getId.isNull()) {
            const candidate = regRawPtr4(getId, inv).toUInt32();
            if (candidate !== 0 && candidate !== 0xc0000001 && candidate !== 0xffffffff &&
                regCall("gameRegInvLookup", mgr, candidate).equals(inv)) {
                return candidate;
            }
        }
    }
    throw new Error("Unable to resolve verified player inventory ID");
}

function resolveOwnerHash(ownerOption) {
    const [,,,, jasonHash, luciaHash] = regProfile.hashes;
    if (ownerOption === undefined || ownerOption === null) {
        const detected = regCall("gameRegPlayerCharHash", 0).toUInt32();
        return detected || 0;
    }
    if (typeof ownerOption === "string") {
        const lower = ownerOption.trim().toLowerCase();
        if (lower === "jason" || lower === "player_jason") return jasonHash;
        if (lower === "lucia" || lower === "player_lucia") return luciaHash;
        if (/^0x[0-9a-f]{1,8}$/i.test(lower)) return integer(lower, 0xffffffff, 0);
        throw new Error("Expected owner 'jason', 'lucia', or a uint32 character hash");
    }
    return integer(ownerOption, 0xffffffff, 0);
}

function snapshotExistsInStore(snapshotId) {
    if (!snapshotId) return false;
    const store = view("atArrayU32Hdr", root("ADDR_VEH_SNAPSHOT_STORE"));
    const data = store.get("data"), count = store.get("count");
    if (!count || count > store.get("capacity") || count > 65536 || data.isNull()) return false;
    for (let i = 0; i < count; ++i) {
        const rec = pointerAt(data, i);
        if (!rec.isNull() && view("CStoredVehicle", rec).get("id") === (snapshotId >>> 0)) return true;
    }
    return false;
}

function pickUniquePvId(existingPvId, items, vehicle) {
    const used = new Set(items.map(x => x.pvId).filter(Boolean));
    if (existingPvId && !used.has(existingPvId)) return existingPvId >>> 0;
    const frame = root("ADDR_FRAME_ID").readU32();
    let candidate = ((vehicle.handle ^ (frame * 2654435761) ^ 0x5ee1b1d4) >>> 0) || 1;
    while (!candidate || candidate === 0xffffffff || used.has(candidate))
        candidate = ((candidate + 1) >>> 0) || 1;
    return candidate;
}

function vehicleRegistrationStatus(player, handle) {
    const vehicle = resolveTargetVehicle(player, handle);
    const pvDecorHash = regProfile.hashes[1];
    const modInfo = readVehicleModInfo(vehicle);
    const itemHash = vehicleVariationItemHash(modInfo.variationKey);
    const pvBlocked = readVehiclePvBlocked(vehicle);
    const decorPvId = readVehicleDecorInt(vehicle, pvDecorHash);
    const {persistent} = readVehiclePersistent(vehicle);
    const binding = readComp33Binding(vehicle);
    const items = readSharedVehicleItems(player);
    let match = null;
    if (binding?.valid) match = items.find(x => x.guid === binding.guid) ?? null;
    if (!match && decorPvId)
        match = items.find(x => x.pvId === decorPvId && (!itemHash || x.itemHash === itemHash)) ?? null;
    const modelKey = vehicle.model?.get("modelKey") ?? "0x0";
    const modelName = vehicleModelName(modelKey);
    const snapshotCount = regCall("gameRegSnapshotCount").toUInt32();
    const registered = !!match && match.registeredByte === 1;
    const bound = !!binding?.valid && !!match && binding.guid === match.guid;
    return {
        handle:vehicle.handle,
        modelKey,
        modelName,
        variationKey:modInfo.variationKey ? hex(modInfo.variationKey) : null,
        inventoryItemHash:itemHash ? hex(itemHash) : null,
        pvBlocked,
        tracker:modInfo.tracker ? {hash:modInfo.tracker.hash, name:modInfo.tracker.name, stolen:modInfo.tracker.stolen} : null,
        decoratorPvId:decorPvId,
        persistent,
        binding:binding ? {invId:binding.invId, guid:binding.guid, valid:binding.valid} : null,
        inventoryMatch:summarizeVehicleItem(match),
        snapshotFound:match ? snapshotExistsInStore(match.snapshotId) : false,
        registered,
        bound,
        storedSnapshots:snapshotCount,
    };
}

function listRegisteredVehicles(player) {
    const items = readSharedVehicleItems(player).map(summarizeVehicleItem);
    const snapshotCount = regCall("gameRegSnapshotCount").toUInt32();
    return {count:items.length, storedSnapshots:snapshotCount, snapshotCap:regProfile.inv[19], items};
}

function bindLiveVehicle(vehicle, invId, guidBytes) {
    const invSlot = regProfile.veh[12], compFlagsOff = regProfile.veh[15];
    let entry = vehicle.component("shared", invSlot);
    if (!entry) {
        const compMgr = globalPtr("entityComponentMgr");
        if (compMgr.isNull()) throw new Error("Entity component manager unavailable");
        const compFlags = vehicle.ptr.add(compFlagsOff).readU16();
        regEntityAddComp33(compMgr, vehicle.ptr, compFlags);
        entry = vehicle.component("shared", invSlot);
    }
    if (!entry || entry.stride < regProfile.veh[14] + 16)
        throw new Error("Unable to attach vehicle inventory component");
    const comp = ptr(entry.address);
    if (!comp.add(8).readPointer().and(ptr("0xfffffffffffffff0")).equals(vehicle.ptr))
        throw new Error("Vehicle inventory component owner mismatch");
    const guidBuf = Memory.alloc(Process.pageSize);
    guidBuf.writeByteArray(guidBytes.buffer);
    regCall("gameRegVehInvBind", comp, invId, guidBuf);
    const after = readComp33Binding(vehicle);
    return !!after?.valid && after.invId === (invId >>> 0) && after.guid === bytesToHex(guidBytes);
}

function markVehiclePersistent(vehicle) {
    const persistFlagsOff = regProfile.veh[11];
    const {comp, persistent} = readVehiclePersistent(vehicle);
    if (!comp) return false;
    if (!persistent) comp.add(persistFlagsOff).writeU32((comp.add(persistFlagsOff).readU32() | 0x10000) >>> 0);
    return (comp.add(persistFlagsOff).readU32() & 0x10000) !== 0;
}

function setVehicleDecorPvId(vehicle, pvId) {
    const pvDecorHash = regProfile.hashes[1];
    const valBuf = Memory.alloc(8);
    valBuf.writeU32(pvId >>> 0);
    return (regCall("gameRegDecorSetInt", vehicle.ptr, pvDecorHash, valBuf).toUInt32() & 0xff) !== 0;
}

function writeVehicleUserData(buf, fields) {
    const [,,,,,,,, udSize, stateOff, ownerOff, pvIdOff, snapOff, flagsOff, activeByteOff] = regProfile.inv;
    buf.writeByteArray(new Uint8Array(udSize).buffer);
    buf.writePointer(root("vehUserDataVtable"));
    buf.add(stateOff).writeU32((fields.state ?? 1) >>> 0);
    buf.add(ownerOff).writeU32((fields.ownerId ?? 0) >>> 0);
    buf.add(pvIdOff).writeU32((fields.pvId ?? 0) >>> 0);
    buf.add(snapOff).writeU32((fields.snapshotId ?? 0) >>> 0);
    buf.add(flagsOff).writeU32((fields.flags ?? 0) >>> 0);
    buf.add(activeByteOff).writeU8(fields.registeredByte ?? 1);
}

function registerVehicle(player, handleOrOptions, maybeOptions) {
    if (regPending) throw new Error("Vehicle registration already pending");
    let handle = handleOrOptions, options = maybeOptions;
    if (handleOrOptions && typeof handleOrOptions === "object") {
        if (own(handleOrOptions, "handle") && handleOrOptions.handle != null) {
            handle = handleOrOptions.handle;
            options = maybeOptions ?? (
                own(handleOrOptions, "setActive") || own(handleOrOptions, "stripTracker") ||
                own(handleOrOptions, "force") || own(handleOrOptions, "owner") ? handleOrOptions : undefined
            );
        } else {
            handle = undefined;
            options = handleOrOptions;
        }
    }
    if (options !== undefined && (typeof options !== "object" || options === null || Array.isArray(options)))
        throw new TypeError("Expected an options object");
    const setActive = options?.setActive ?? true;
    const stripTracker = options?.stripTracker ?? true;
    const force = options?.force ?? false;
    if (typeof setActive !== "boolean" || typeof stripTracker !== "boolean" || typeof force !== "boolean")
        throw new TypeError("setActive, stripTracker and force must be booleans");

    const vehicle = resolveTargetVehicle(player, handle);
    const before = vehicleRegistrationStatus(player, vehicle.handle);
    const inv = moneyInventory(player);
    const invId = resolvePlayerInvId(player, inv);
    const ownerHash = resolveOwnerHash(options?.owner);

    const modInfo = readVehicleModInfo(vehicle);
    function maybeStripTracker() {
        if (!stripTracker || !modInfo.comp || !modInfo.tracker?.stolen) return null;
        const ok = (regCall("gameRegVehModRemove", modInfo.comp, modInfo.tracker.rawHash, 0).toUInt32() & 0xff) !== 0;
        return ok ? {hash:modInfo.tracker.hash, name:modInfo.tracker.name} : null;
    }

    // Idempotent repair path if the vehicle is already present in shared inventory.
    if (before.registered && before.inventoryMatch) {
        const trackerRemoved = maybeStripTracker();
        const items = readSharedVehicleItems(player);
        const existing = items.find(x => x.guid === before.inventoryMatch.guid);
        let repaired = false;
        if (existing) {
            if (!before.bound && existing.guidBytes) {
                if (bindLiveVehicle(vehicle, invId, existing.guidBytes)) repaired = true;
            }
            if (before.decoratorPvId !== existing.pvId && existing.pvId) {
                if (setVehicleDecorPvId(vehicle, existing.pvId)) repaired = true;
            }
            if (!before.persistent && markVehiclePersistent(vehicle)) repaired = true;
        }
        const after = vehicleRegistrationStatus(player, vehicle.handle);
        return {
            handle:vehicle.handle,
            alreadyRegistered:true,
            submitted:false,
            repaired,
            trackerRemoved,
            bound:after.bound,
            verified:after.registered && after.bound,
            framesWaited:0,
            before,
            after,
        };
    }

    if (before.pvBlocked && !force)
        throw new Error("Vehicle has PvBlocked flag; pass {force: true} to override");
    const itemHash = vehicleVariationItemHash(modInfo.variationKey);
    if (!itemHash)
        throw new Error("Vehicle has no catalogue inventory item hash (variation " + (before.variationKey ?? "none") + ")");

    const [,, txCountOff, destStride, destCapOff, destSlotOff, actionSize, setActionSize, udSize,,,,,,,,,, , snapCap] = regProfile.inv;
    const reasonHash = regProfile.hashes[0];
    const snapCount = regCall("gameRegSnapshotCount").toUInt32();
    if (snapCount >= snapCap)
        throw new Error("Persistent vehicle snapshot store is full (" + snapCount + "/" + snapCap + ")");

    const existingItems = readSharedVehicleItems(player);
    const pvId = pickUniquePvId(before.decoratorPvId, existingItems, vehicle);

    // Single page scratch holds all 16-byte-aligned native structures for the transaction call.
    const scratch = Memory.alloc(Process.pageSize);
    const destList = scratch;                       // +0    (240 B: cap, count, ptr, 4*56 inline)
    const destGuidBuf = scratch.add(256);           // +256  (16 B, 16-byte aligned)
    const nullGuidBuf = scratch.add(272);           // +272  (16 B, 16-byte aligned)
    const userDataBuf = scratch.add(288);           // +288  (64 B, 16-byte aligned)
    const oldUserDataBuf = scratch.add(352);        // +352  (64 B, 16-byte aligned)
    const setActionBuf = scratch.add(416);          // +416  (56 B, 16-byte aligned)
    const argsBuf = scratch.add(480);               // +480  (64 B, 16-byte aligned)
    const outTxIdBuf = scratch.add(544);            // +544  (4 B)
    const txPtrSlot = scratch.add(560);             // +560  (8 B)
    const actionBuf = scratch.add(576);             // +576  (552 B, 16-byte aligned; ends at 1128 < 4096)

    if (576 + actionSize > Process.pageSize || setActionSize > 64 || udSize > 64)
        throw new Error("Registration scratch buffer overflow");

    const nullBytes = readNullGuidBytes();
    nullGuidBuf.writeByteArray(nullBytes.buffer);

    // Resolve destination container GUID + slot hash BEFORE capturing a persistent snapshot so a full slot never leaks one.
    destList.writeU32(4);
    destList.add(4).writeU32(0);
    destList.add(8).writePointer(destList.add(16));
    let destSlotHash = 0;
    const seenSlots = [];
    try {
        const ok = regResolveDest(inv, itemHash, 1, destList);
        const count = destList.add(4).readU32();
        const data = destList.add(8).readPointer();
        if (!ok || !count || count > 1024 || data.isNull())
            throw new Error("No destination inventory slot available for vehicle item " + hex(itemHash));
        for (let i = 0; i < count; ++i) {
            const row = data.add(i * destStride);
            const slot = row.add(destSlotOff).readU32();
            const cap = row.add(destCapOff).readS64().toNumber();
            const gBytes = readGuidBytes(row);
            seenSlots.push(hex(slot) + " cap=" + cap);
            if (slot !== 0 && cap > 0 && !isNullGuidBytes(gBytes, nullBytes)) {
                destGuidBuf.writeByteArray(gBytes.buffer);
                destSlotHash = slot;
                break;
            }
        }
        if (!destSlotHash)
            throw new Error("All destination vehicle inventory slots are full for item " + hex(itemHash) +
                " (" + seenSlots.join(", ") + "; " + existingItems.length + " registered vehicle(s) in inventory)");
    } finally {
        const data = destList.add(8).readPointer();
        if (!data.isNull() && !data.equals(destList.add(16)))
            gameCall("gameSpawnFree", data, 0, 0, 0);
    }

    // Strip any stolen tracker and capture persistent snapshot AFTER verifying destination capacity.
    const trackerRemoved = maybeStripTracker();
    const snapshotId = regCall("gameRegSnapshotCreate", vehicle.ptr, 0xffffffff).toUInt32();
    if (!snapshotId) throw new Error("Failed to capture persistent vehicle snapshot");

    // Build and submit atomic C++ inventory transaction.
    const txPtr = regCall("gameRegTxCreate", inv, reasonHash, 0, 0);
    if (txPtr.isNull()) throw new Error("Failed to create inventory transaction");
    const invalidTx = root("invalidTransaction").readU32();
    let txSubmitted = false, txId = invalidTx;
    try {
        // Mirror r0046 fn_0x51b3e: clear active bit (0x800) on previous active PVs of the same protagonist.
        if (setActive && ownerHash) {
            for (const prev of existingItems) {
                if (prev.ownerId !== ownerHash || !prev.active || prev.pvId === pvId || !prev.guidBytes) continue;
                oldUserDataBuf.writeByteArray(prev.ptr.readByteArray(udSize));
                oldUserDataBuf.writePointer(root("vehUserDataVtable"));
                oldUserDataBuf.add(regProfile.inv[13]).writeU32((prev.flags & ~0x800) >>> 0);
                setActionBuf.writeByteArray(new Uint8Array(setActionSize).buffer);
                setActionBuf.writePointer(root("setUserDataActionVtable"));
                setActionBuf.add(16).writeU32(reasonHash >>> 0);
                setActionBuf.add(20).writeU8(1);
                setActionBuf.add(24).writeByteArray(prev.guidBytes.buffer);
                setActionBuf.add(40).writePointer(oldUserDataBuf);
                regCall("gameRegTxSetUserData", txPtr, setActionBuf, 0);
            }
        }

        writeVehicleUserData(userDataBuf, {
            state:1,
            ownerId:ownerHash,
            pvId,
            snapshotId,
            flags:setActive ? 0x800 : 0,
            registeredByte:1,
        });

        regAddActionInit(actionBuf, itemHash, 1, destGuidBuf, destSlotHash, reasonHash, nullGuidBuf, userDataBuf, argsBuf);
        let added = false;
        try {
            added = (regCall("gameRegTxAddItem", txPtr, actionBuf, 0).toUInt32() & 0xff) !== 0;
        } finally {
            regCall("gameRegAddActionDestroy", actionBuf, 0);
        }
        if (!added || txPtr.add(txCountOff).readU32() === 0)
            throw new Error("Inventory transaction rejected vehicle registration action");

        outTxIdBuf.writeU32(invalidTx);
        txPtrSlot.writePointer(txPtr);
        txSubmitted = true;
        regCall("gameRegTxSubmit", inv, outTxIdBuf, txPtrSlot);
        txId = outTxIdBuf.readU32();
    } finally {
        if (!txSubmitted) {
            const vtbl = txPtr.readPointer();
            if (!vtbl.isNull()) {
                const dtor = vtbl.add(3 * Process.pointerSize).readPointer();
                if (!dtor.isNull()) regRawPtr4(dtor, txPtr, 1);
            }
        }
    }

    const submitted = txId !== invalidTx;
    const decorSet = submitted ? setVehicleDecorPvId(vehicle, pvId) : false;
    const persisted = submitted ? markVehiclePersistent(vehicle) : false;

    const result = {
        handle:vehicle.handle,
        modelKey:before.modelKey,
        modelName:before.modelName,
        inventoryItemHash:hex(itemHash),
        ownerId:hex(ownerHash),
        pvId,
        snapshotId,
        setActive,
        trackerRemoved,
        decorSet,
        persisted,
        transaction:txId,
        submitted,
        alreadyRegistered:false,
        bound:false,
        verified:false,
        framesWaited:0,
        before,
        after:null,
    };
    if (!submitted) return result;

    const vehAddr = address(vehicle.ptr), vehModel = before.modelKey, epoch = worldEpoch, ownerHandle = player.handle;

    function checkAndBind(current) {
        if (epoch !== worldEpoch || current.handle !== ownerHandle)
            throw new Error("World or player changed during vehicle registration");
        const live = entities.resolve(result.handle);
        if (!(live instanceof CVehicle) || !live.alive() ||
            address(live.ptr) !== vehAddr || (live.model?.get("modelKey") ?? "0x0") !== vehModel)
            throw new Error("Vehicle changed or despawned during registration");
        const items = readSharedVehicleItems(current);
        const match = items.find(x => x.pvId === pvId && x.itemHash === itemHash && x.guidBytes);
        if (match) {
            result.bound = bindLiveVehicle(live, invId, match.guidBytes);
            result.after = vehicleRegistrationStatus(current, live.handle);
            result.verified = result.after.registered && result.after.bound;
            return true;
        }
        return false;
    }

    // Many local transactions commit synchronously inside sub_140DAABA0.
    if (checkAndBind(player)) return result;

    regPending = true;
    function poll() {
        return enqueueFrame(() => runCommand(current => {
            ++result.framesWaited;
            if (checkAndBind(current)) return result;
            if (result.framesWaited >= 12) {
                result.after = attempt(() => vehicleRegistrationStatus(current, result.handle));
                return result;
            }
            return poll();
        }, []));
    }
    return Promise.resolve().then(poll).catch(e => ({...result, error:e.message}))
        .finally(() => { regPending = false; });
}

function registerActiveVehicle(player, options) {
    return registerVehicle(player, undefined, options);
}
