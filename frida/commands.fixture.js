// Only prepended by test.py inside a test-only closure. The PE stays non-executable.
// Call Frida-owned callbacks through the requested ABI to verify argument passing.
const host = globalThis.Process;
const Process = {
    pointerSize:host.pointerSize, pageSize:host.pageSize, arch:host.arch, platform:host.platform,
    enumerateModules:() => host.enumerateModules(), enumerateRanges:p => host.enumerateRanges(p),
    findRangeByAddress:() => ({protection:"r-x"})
};
const calls = [];
const gameplayCalls = [];
let acceptSpawn = false;
rpc.exports.testSpawn = () => { acceptSpawn = true; };
rpc.exports.testGameplay = () => gameplayCalls;
let quickText;
const File = {
    readAllText() { if (!quickText) throw new Error("Missing"); return quickText; },
    writeAllText(path, text) { quickText = text; }
};
rpc.exports.testMenu = load => {
    const root = name => globalThis.scarlett.game.at(name);
    root("loadJob").writeU32(load ? 1 : 0);
    root("saveJob").writeU32(load ? 0 : 1);
    root("loadPhase").writeU32(5);
    root("savePhase").writeU32(15);
    root("writerState").writeU32(0);
};
rpc.exports.testCalls = () => calls;
rpc.exports.testLoop = async (all = false) => {
    const scarlett = globalThis.scarlett;
    const value = all
        ? scarlett.nearbyVehicles().items.map(a=>a.handle).forEach(handle => scarlett.blowUpVehicle(handle))
        : scarlett.nearbyVehicles().items.map(a=>a.handle).slice(0, 10).forEach(handle => scarlett.blowUpVehicle(handle));
    const {pending, vehiclesPending} = scarlett.status();
    while (scarlett.status().vehiclesPending) await new Promise(resolve => setTimeout(resolve, 5));
    return {pending, vehiclesPending, returned:typeof value};
};
// Exercise the JS-facing wrappers before Frida RPC can flatten a Promise.
rpc.exports.testLists = async () => {
    const api = globalThis.scarlett;
    const direct = api.listEntities({types:["vehicle"]});
    const viaCmd = api.cmd.listEntitiesInRange(200, {types:["vehicle"]});
    const rows = api.now.nearbyVehicles(200).items;
    return {
        directAsync:typeof direct.then === "function", cmdAsync:typeof viaCmd.then === "function",
        direct:(await direct).items.map(v => v.handle),
        cmd:(await viaCmd).items.map(v => v.handle),
        now:rows.filter(v => v.vehicleClass).map(v => v.handle)
    };
};
let recycleOnDispatch = false;
rpc.exports.testRecycle = () => { recycleOnDispatch = true; };
let lazyDamage = null;
rpc.exports.testLazyDamage = (handle, delay, restoreHealth, [tag, position], preexisting) => {
    const api = globalThis.scarlett, v = api.entities.resolve(handle);
    const id = api.enums.eSharedComponentId.COMP_DAMAGE ?? api.enums.eSharedComponentIdGap5.COMP_DAMAGE;
    const map = new api.classes.ComponentMap(v, "shared");
    const slot = map.map.get("slotOf", id);
    const at = map.indices.add((v.index * map.count + slot) * 2);
    const damage = v.componentView("shared", id, "CDamageComponentVeh").at("damageFraction");
    const record = Memory.alloc(Math.max(tag + 4, position + 16));
    record.add(tag).writeS32(1);
    const pos = v.position;
    [pos.x, pos.y, pos.z].forEach((value,i) => record.add(position + 4*i).writeFloat(value));
    const active = api.game.at("activeExplosions");
    lazyDamage = {at, entry:at.readU16(), damage, original:damage.readFloat(), active,
                  record, delay, restoreHealth, frames:null};
    at.writeU16(65535);
    if (preexisting) active.writePointer(record);
};
rpc.exports.testRestoreDamage = () => {
    const d = lazyDamage;
    d.at.writeU16(d.entry);
    d.damage.writeFloat(d.original);
    d.active.writePointer(ptr(0));
    lazyDamage = null;
};
let cashCallback = null;
rpc.exports.testReward = (source, item, amount, mismatch = "") => {
    const api = globalThis.scarlett, player = api.entities.player();
    const ret = api.game.at("cashReturn_" + source);
    // Decode the caller's LEA independently of the bundled stack offset.
    const lea = Instruction.parse(api.game.at("cashRecord_" + source));
    if (lea.mnemonic !== "lea") throw new Error("Missing reward stack record");
    const rsp = Memory.alloc(256), rdx = rsp.add(host.pointerSize + lea.operands[1].value.disp);
    rdx.writeU32(item);
    rdx.add(4).writeFloat(amount);
    const other = mismatch === "recipient";
    const context = {rcx:rsp, rsp:mismatch === "stack" ? rsp.add(8) : rsp, rdx,
        rbp:ptr(other ? 0 : player.handle), rbx:other ? ptr(0) : player.ptr};
    cashCallback?.call({context, returnAddress:mismatch === "caller" ? ret.add(1) : ret});
    return {amount:rdx.add(4).readFloat(), item:rdx.readU32(), attached:!!cashCallback};
};
const shopCallbacks = new Map();
let crimeCallback = null;
rpc.exports.testCrimeSubmit = (type, perpHandle) => {
    const crime = Memory.alloc(320);
    crime.add(192).writeU32(type);
    crime.add(256).writeU32(perpHandle);
    globalThis.Interceptor.flush();
    const fn = new globalThis.NativeFunction(library.getExportByName("submit_crime"), "uint32", ["pointer", "pointer"]);
    return {returnedType:fn(crime, ptr(0)), storedType:crime.add(192).readU32(), attached:!!crimeCallback};
};
let combatCalls = [];
rpc.exports.testCombatCalls = () => { const out = combatCalls.slice(); combatCalls = []; return out; };
rpc.exports.testResetFlags = () => {
    const api = globalThis.scarlett, player = api.entities.player();
    const proof = player.component("shared", 23);
    if (proof) ptr(proof.address).add(16).writeU32(0);
    const sd = player.component("ped", 64);
    if (sd) { ptr(sd.address).add(16 + (540 >>> 5) * 4).writeU32(0); ptr(sd.address).add(16 + (796 >>> 5) * 4).writeU32(0); }
    const w = player.component("ped", 74);
    if (w) {
        ptr(w.address).add(52364).writeU8(0);
        ptr(w.address).add(20).writeU32(0);
        ptr(w.address).add(0x5f28).writeU32(150);
        ptr(w.address).add(0x5f2c).writeU32(1);
    }
    const pc = player.component("ped", 51);
    if (pc && pc.stride >= 4328) {
        const t = ptr(pc.address).add(4320).readPointer();
        if (!t.isNull()) { t.add(233).writeU8(1); t.add(234).writeU8(1); }
    }
    const st = player.componentView("ped", 68, "CPedStaminaComponent");
    if (st) st.at("pool").add(64).writeFloat(12);
    const invc = player.component("ped", 38);
    if (invc) {
        const inv = ptr(invc.address).add(24).readPointer();
        inv.add(1102).writeU8(0);
        const salt = inv.add(1101).readU8(), k = ((salt << 1) | (salt >>> 7)) & 0xff;
        inv.add(1100).writeU8(k ^ 0xff);
    }
};
// Independent stand-in for sub_144515150 and sub_1428302C0, written from the instructions.
const ror8 = (v, n) => ((v >>> (n & 7)) | (v << (8 - (n & 7)))) & 0xff;
const fixtureAbility = (ped, slot) => {
    const c = ped.component("ped", 65);
    const p = c && ptr(c.address).add(0x70 + slot * 8).readPointer();
    return p && !p.isNull() ? p : null;
};
const fixtureSetInfinite = (ability, enabled) => {
    const k = ror8(ability.add(0xab).readU8(), 5);
    ability.add(0xaa).writeU8(k ^ ror8(((~enabled << 4) | 0xf) & 0xff, k | 4));
};
rpc.exports.testAbilityBytes = handle => {
    const {entities} = globalThis.scarlett;
    const ped = handle ? entities.resolve(handle) : entities.player();
    return [0, 1].map(slot => {
        const p = fixtureAbility(ped, slot);
        return p && [p.add(0xaa).readU8(), p.add(0xab).readU8()];
    });
};
rpc.exports.testAbilitySet = (slot, enabled, meter) => {
    const p = fixtureAbility(globalThis.scarlett.entities.player(), slot);
    fixtureSetInfinite(p, enabled ? 1 : 0);
    if (meter != null) p.add(0x48).writeFloat(meter);
};
let lazySlots = {proof:null, scriptData:null};
rpc.exports.testSetLazyCombat = (pedHandle) => {
    const api = globalThis.scarlett, ped = api.entities.resolve(pedHandle);
    const smap = new api.classes.ComponentMap(ped, "shared");
    const pslot = smap.map.get("slotOf", 23);
    const pat = smap.indices.add((ped.index * smap.count + pslot) * 2);
    const pmap = new api.classes.ComponentMap(ped, "ped");
    const sat = pmap.indices.add((ped.index * pmap.count + 64) * 2);
    lazySlots = {proof:{at:pat, idx:pat.readU16()}, scriptData:{at:sat, idx:sat.readU16()}};
    pat.writeU16(0xffff);
    sat.writeU16(0xffff);
};
rpc.exports.testTickWait = async (ms = 40) => {
    await new Promise(resolve => setTimeout(resolve, ms));
    return true;
};
rpc.exports.testProbeObstacle = (enabled, x, y, r, nz) => {
    library.getExportByName("probe_obs_enabled").writeU32(enabled ? 1 : 0);
    library.getExportByName("probe_obs_x").writeFloat(+(x ?? 0));
    library.getExportByName("probe_obs_y").writeFloat(+(y ?? 0));
    library.getExportByName("probe_obs_r").writeFloat(+(r ?? 2));
    library.getExportByName("probe_obs_nz").writeFloat(+(nz ?? 0));
    return {probeCalls: library.getExportByName("probe_calls").readU32()};
};
rpc.exports.testApAbiStats = () => ({
    ctrlWrites: library.getExportByName("ctrl_write_calls").readU32(),
    lastKey: "0x" + library.getExportByName("last_ctrl_key").readU32().toString(16),
    lastVal: library.getExportByName("last_ctrl_val").readFloat(),
    lastFlags: library.getExportByName("last_ctrl_flags").readU32(),
    lastDur: library.getExportByName("last_ctrl_dur").readU32(),
    steerHandle: library.getExportByName("last_steer_handle").readU32(),
    steerKind: library.getExportByName("last_steer_kind").readU8(),
    probeCalls: library.getExportByName("probe_calls").readU32(),
    wpSetCalls: library.getExportByName("wp_set_calls").readU32(),
    wpClearCalls: library.getExportByName("wp_clear_calls").readU32()
});
rpc.exports.testApNamespace = async (arg) => {
    const sc = globalThis.scarlett;
    const hasNs = typeof sc.autopilot?.start === "function" && typeof sc.autopilot?.stop === "function" &&
        typeof sc.cmd.autopilot?.start === "function" && typeof sc.cmd.autopilot?.stop === "function";
    const started = await sc.autopilot.start(arg);
    const st = sc.autopilot.status();
    const stopped = sc.autopilot.stop();
    return {hasNs, startedActive:started.active, statusState:st.state, stoppedActive:stopped.active};
};
const regPins = [];
const regPin = p => { regPins.push(p); return p; };
const regTxDtorSentinel = regPin(Memory.alloc(16));
const regInvGetIdSentinel = regPin(Memory.alloc(16));
const ownListenerSentinel = regPin(Memory.alloc(16));
const regTxVtable = regPin(Memory.alloc(64));
regTxVtable.add(24).writePointer(regTxDtorSentinel);
const regInvVtable = regPin(Memory.alloc(32));
regInvVtable.add(8).writePointer(regInvGetIdSentinel);
const regState = {
    txDelayFrames: 0,
    pendingCommits: [],
    failAddItem: false,
    failSubmit: false,
    destSlotFull: false,
    destHeapAlloc: false,
    ownerCharHash: 0x072B3FF4,
    pedInvId: 1001,
    validInvId: 1001,
    nextTxId: 700,
    nextSnapId: 500,
    nextGuidSeq: 1,
    txDtorCalls: 0,
    invGetIdFallbackCalls: 0,
    spawnFreeCalls: 0,
    events: [],
    txMap: new Map(),
    actionMap: new Map(),
    decorByEntity: new Map(),
    lazyComp33: null,
    lazyComp30: null,
    ownListenerCalls: [],
};
function regBytesHex(buf) {
    const u = new Uint8Array(buf);
    let s = "";
    for (let i = 0; i < u.length; ++i) s += u[i].toString(16).padStart(2, "0");
    return s;
}
function regApplyTxCommit(tx) {
    const api = globalThis.scarlett;
    const shared = tx.inv.add(16).readPointer();
    const rootNode = shared.add(112).readPointer();
    const vehItemVt = api.game.at("vehItemVtable");
    function updateGuid(node, guidHex, udPtr, depth) {
        if (node.isNull() || depth > 4) return false;
        if (node.readPointer().equals(vehItemVt) && regBytesHex(node.add(32).readByteArray(16)) === guidHex) {
            Memory.copy(node.add(72), udPtr, 64);
            return true;
        }
        const n = node.add(16).readU16(), list = node.add(8).readPointer();
        for (let i = 0; i < n && !list.isNull(); ++i) {
            if (updateGuid(list.add(i * 8).readPointer(), guidHex, udPtr, depth + 1)) return true;
        }
        return false;
    }
    function findByGuid(node, guidHex, depth) {
        if (node.isNull() || depth > 4) return null;
        if (regBytesHex(node.add(32).readByteArray(16)) === guidHex) return node;
        const n = node.add(16).readU16(), list = node.add(8).readPointer();
        for (let i = 0; i < n && !list.isNull(); ++i) {
            const hit = findByGuid(list.add(i * 8).readPointer(), guidHex, depth + 1);
            if (hit) return hit;
        }
        return null;
    }
    for (const sa of tx.setActions) {
        updateGuid(rootNode, sa.guidHex, sa.udClone, 0);
    }
    for (const aa of tx.addActions) {
        if (aa.isCash) {
            const dest = findByGuid(rootNode, aa.destGuidHex, 0);
            if (!dest) throw new Error("Cash tx destination GUID not found: " + aa.destGuidHex);
            const n = dest.add(16).readU16(), oldList = dest.add(8).readPointer();
            let existing = null;
            for (let i = 0; i < n && !oldList.isNull(); ++i) {
                const c = oldList.add(i * 8).readPointer();
                if (c.isNull()) continue;
                const m = c.add(56).readPointer();
                if (!m.isNull() && m.add(8).readU32() === 0x7C407083 && c.add(64).readU32() === (aa.slotHash >>> 0)) {
                    existing = c;
                    break;
                }
            }
            if (existing) {
                existing.add(24).writeU64(existing.add(24).readU64().add(aa.qty));
            } else {
                const node = regPin(Memory.alloc(72));
                node.writeByteArray(new Uint8Array(72).buffer);
                const meta = regPin(Memory.alloc(16));
                meta.writeByteArray(new Uint8Array(16).buffer);
                meta.add(8).writeU32(0x7C407083);
                node.add(24).writeU64(aa.qty);
                node.add(48).writePointer(dest);
                node.add(56).writePointer(meta);
                node.add(64).writeU32(aa.slotHash >>> 0);
                const newList = regPin(Memory.alloc((n + 1) * 8));
                if (n > 0 && !oldList.isNull()) Memory.copy(newList, oldList, n * 8);
                newList.add(n * 8).writePointer(node);
                dest.add(8).writePointer(newList);
                dest.add(16).writeU16(n + 1);
                dest.add(18).writeU16(n + 1);
            }
            regState.events.push("commitCash:" + aa.qty + ":0x" + (aa.slotHash >>> 0).toString(16));
            continue;
        }
        // Real CVehicleInventoryItem is 136 B: vtable 0x146396980 at +0, inline 64-byte CVehicleItemUserData at +72.
        const node = regPin(Memory.alloc(136));
        node.writeByteArray(new Uint8Array(136).buffer);
        const meta = regPin(Memory.alloc(16));
        meta.writeByteArray(new Uint8Array(16).buffer);
        meta.add(8).writeU32(aa.itemHash >>> 0);
        const guid = new Uint8Array(16);
        const seq = regState.nextGuidSeq++;
        for (let i = 0; i < 16; ++i) guid[i] = ((i + 1) * 17 + seq) & 0xff || 1;
        guid[0] = 0x52; guid[1] = 0x45; guid[2] = seq & 0xff; guid[3] = (seq >>> 8) & 0xff;
        guid[8] = 0x99; guid[15] = seq & 0xff || 1;
        node.writePointer(vehItemVt);
        node.add(32).writeByteArray(guid.buffer);
        node.add(48).writePointer(rootNode);
        node.add(56).writePointer(meta);
        node.add(64).writeU32(aa.slotHash >>> 0);
        Memory.copy(node.add(72), aa.udClone, 64);
        const n = rootNode.add(16).readU16();
        const oldList = rootNode.add(8).readPointer();
        const newList = regPin(Memory.alloc((n + 1) * 8));
        if (n > 0 && !oldList.isNull()) Memory.copy(newList, oldList, n * 8);
        newList.add(n * 8).writePointer(node);
        rootNode.add(8).writePointer(newList);
        rootNode.add(16).writeU16(n + 1);
        rootNode.add(18).writeU16(n + 1);
    }
}
rpc.exports.testRegConfig = opts => {
    if (!opts) return;
    if (opts.initInvVtable) {
        const invc = globalThis.scarlett.entities.player().component("ped", 38);
        if (invc) ptr(invc.address).add(24).readPointer().writePointer(regInvVtable);
    }
    if (opts.txDelayFrames !== undefined) regState.txDelayFrames = opts.txDelayFrames | 0;
    if (opts.failAddItem !== undefined) regState.failAddItem = !!opts.failAddItem;
    if (opts.failSubmit !== undefined) regState.failSubmit = !!opts.failSubmit;
    if (opts.destSlotFull !== undefined) regState.destSlotFull = !!opts.destSlotFull;
    if (opts.destHeapAlloc !== undefined) regState.destHeapAlloc = !!opts.destHeapAlloc;
    if (opts.ownerCharHash !== undefined) regState.ownerCharHash = opts.ownerCharHash >>> 0;
    if (opts.pedInvId !== undefined) regState.pedInvId = opts.pedInvId >>> 0;
    if (opts.clearEvents) regState.events = [];
    if (opts.clearOwnListenerCalls) regState.ownListenerCalls = [];
    if (opts.setOwnListenerHandle !== undefined) {
        const v = globalThis.scarlett.entities.resolve(opts.setOwnListenerHandle);
        const c = v.component("shared", 30);
        if (c) {
            ptr(c.address).add(232).writeU64(1);
            ptr(c.address).add(248).writeU64(0);
            ptr(c.address).add(256).writePointer(ownListenerSentinel);
        }
    }
    if (opts.setLazyComp30Handle !== undefined) {
        const api = globalThis.scarlett, v = api.entities.resolve(opts.setLazyComp30Handle);
        const smap = new api.classes.ComponentMap(v, "shared");
        const slot = smap.map.get("slotOf", 30);
        const at = smap.indices.add((v.index * smap.count + slot) * 2);
        regState.lazyComp30 = {at, idx:at.readU16(), vehPtr:v.ptr};
        at.writeU16(0xffff);
    }
    if (opts.clearDecorHandle !== undefined) {
        const v = globalThis.scarlett.entities.resolve(opts.clearDecorHandle);
        regState.decorByEntity.delete(v.ptr.toString());
    }
    if (opts.clearComp33Handle !== undefined) {
        const v = globalThis.scarlett.entities.resolve(opts.clearComp33Handle);
        const c = v.component("shared", 33);
        if (c) {
            ptr(c.address).add(4144).writeU32(0);
            ptr(c.address).add(4152).writeByteArray(new Uint8Array(16).buffer);
        }
    }
    if (opts.setLazyComp33Handle !== undefined) {
        const api = globalThis.scarlett, v = api.entities.resolve(opts.setLazyComp33Handle);
        const smap = new api.classes.ComponentMap(v, "shared");
        const slot = smap.map.get("slotOf", 33);
        const at = smap.indices.add((v.index * smap.count + slot) * 2);
        regState.lazyComp33 = {at, idx:at.readU16(), vehPtr:v.ptr};
        at.writeU16(0xffff);
    }
    if (opts.setSnapCount !== undefined) {
        globalThis.scarlett.game.at("ADDR_VEH_SNAPSHOT_STORE").add(4).writeU32(opts.setSnapCount >>> 0);
    }
    if (opts.addTrackerMod !== undefined) {
        const v = globalThis.scarlett.entities.resolve(opts.addTrackerMod.handle);
        const mc = ptr(v.component("vehicle", 30).address);
        const n = mc.add(772).readU32(), arr = mc.add(776).readPointer();
        const mod = regPin(Memory.alloc(64)), info = regPin(Memory.alloc(32));
        info.add(12).writeU32(0x8C570222);
        mod.add(16).writePointer(info);
        mod.add(32).writeU32(opts.addTrackerMod.hash >>> 0);
        arr.add(n * 8).writePointer(mod);
        mc.add(772).writeU32(n + 1);
    }
};
rpc.exports.testRegStats = () => ({
    events: regState.events.slice(),
    ownListenerCalls: regState.ownListenerCalls.slice(),
    txDtorCalls: regState.txDtorCalls,
    invGetIdFallbackCalls: regState.invGetIdFallbackCalls,
    spawnFreeCalls: regState.spawnFreeCalls,
    abi: {
        ptr4Calls: library.getExportByName("ptr4_calls").readU32(),
        resolveCalls: library.getExportByName("reg_resolve_calls").readU32(),
        resolveNullExtra: library.getExportByName("reg_resolve_null_extra").readU32(),
        resolveQty: library.getExportByName("reg_resolve_qty").readS64().toNumber(),
        addInitCalls: library.getExportByName("reg_add_init_calls").readU32(),
        addInitFlag6: library.getExportByName("reg_add_init_flag6").readU8(),
        addInitFlag10: library.getExportByName("reg_add_init_flag10").readU8(),
        addInitReason: library.getExportByName("reg_add_init_reason").readU32(),
        addCompCalls: library.getExportByName("reg_add_comp_calls").readU32(),
        addCompOk: library.getExportByName("reg_add_comp_ok").readU32(),
        addCompId: library.getExportByName("reg_add_comp_id").readU32(),
        addCompFlags: library.getExportByName("reg_add_comp_flags").readU32(),
        addCompPrio: library.getExportByName("reg_add_comp_prio").readU32(),
    }
});
rpc.exports.testRegJsSummaryObj = async (handle, opts) => {
    const api = globalThis.scarlett;
    const row = api.findEntityById(handle);
    return await api.registerVehicle(row, opts);
};
let apNativeCallback = null;
rpc.exports.testApBench = (iters) => {
    const n = +(iters ?? 2000) | 0;
    if (!apNativeCallback) throw new Error("Native CModule autopilot callback not attached");
    globalThis.scarlett.game.at("ADDR_FWTIMER_GAME").add(12).writeFloat(0.016);
    const t0 = Date.now();
    for (let i = 0; i < n; ++i) apNativeCallback(ptr(0));
    const ms = Date.now() - t0;
    return {iters:n, totalMs:ms, usPerFrame:(ms * 1000) / n};
};
let buckmeLiveTree = false;
function buckmeSumContainer(inv, containerId) {
    const shared = inv.add(16).readPointer();
    if (shared.isNull()) return 0;
    const rootNode = shared.add(112).readPointer();
    if (rootNode.isNull()) return 0;
    function sumCash(node, depth) {
        if (node.isNull() || depth > 4) return 0;
        const meta = node.add(56).readPointer();
        let total = 0;
        if (!meta.isNull() && meta.add(8).readU32() === 0x7C407083)
            total += node.add(24).readU64().toNumber();
        const n = node.add(16).readU16(), list = node.add(8).readPointer();
        for (let i = 0; i < n && !list.isNull(); ++i)
            total += sumCash(list.add(i * 8).readPointer(), depth + 1);
        return total;
    }
    const n = rootNode.add(16).readU16(), list = rootNode.add(8).readPointer();
    let sum = 0;
    for (let i = 0; i < n && !list.isNull(); ++i) {
        const child = list.add(i * 8).readPointer();
        if (child.isNull()) continue;
        const meta = child.add(56).readPointer();
        if (!meta.isNull() && meta.add(8).readU32() === containerId) sum += sumCash(child, 0);
    }
    return sum;
}
function buckmeSyncOtherSum() {
    if (!buckmeLiveTree) return;
    const invc = globalThis.scarlett.entities.player()?.component("ped", 38);
    if (!invc) return;
    const inv = ptr(invc.address).add(24).readPointer();
    if (inv.isNull()) return;
    const sum = buckmeSumContainer(inv, 0x33D93B8C) + buckmeSumContainer(inv, 0x3CC125DE);
    library.getExportByName("buckme_other_override").writeU32(1);
    library.getExportByName("buckme_other_sum").writeU64(sum);
}
rpc.exports.testBuckMeLiveTree = enabled => {
    buckmeLiveTree = !!enabled;
    library.getExportByName("buckme_other_override").writeU32(buckmeLiveTree ? 1 : 0);
    if (buckmeLiveTree) buckmeSyncOtherSum();
    return buckmeLiveTree;
};
rpc.exports.testBuckMeNamespace = async () => {
    const sc = globalThis.scarlett;
    const nsMethods = Object.keys(sc.buckme ?? {});
    const cmdNsMethods = Object.keys(sc.cmd?.buckme ?? {});
    const st1 = await sc.buckme.status();
    const res = await sc.buckme.setCash(123456, "checking");
    const st2 = await sc.cmd.buckme.status();
    const uOn = sc.buckme.uncap(true);
    const uOff = sc.cmd.buckme.uncap(false);
    return {
        nsMethods, cmdNsMethods,
        st1Checking: st1.checkingBalance,
        setChecking: res.balance,
        st2Checking: st2.checkingBalance,
        uncapOn: uOn.enabled,
        uncapOff: uOff.enabled
    };
};
rpc.exports.testCapacity = (item, slot, limit) => {
    const set = shopCallbacks.get("shopCapacity");
    if (!set || !set.size) return limit;
    const asStr = typeof limit === "string";
    let cur = ptr(limit);
    const rsp = Memory.alloc(48);
    rsp.add(40).writeU32(slot);
    const retval = {
        isNull: () => cur.isNull(),
        equals: p => cur.equals(p),
        compare: p => cur.compare(p),
        replace: p => { cur = ptr(p); }
    };
    const list = Array.from(set);
    const invs = list.map(cb => {
        const inv = {context:{r8:ptr(item), rsp}};
        cb.onEnter.call(inv);
        return inv;
    });
    for (let i = list.length - 1; i >= 0; --i) {
        list[i].onLeave.call(invs[i], retval);
    }
    return asStr ? cur.toString() : cur.toUInt32();
};
rpc.exports.testAccount = (group, id, caller) => {
    const callbacks = shopCallbacks.get("shopAccount");
    const invocation = {context:{rdx:ptr(group), r8:ptr(id)}, returnAddress:globalThis.scarlett.game.base.add(caller)};
    callbacks.onEnter.call(invocation);
    callbacks.onLeave.call(invocation, ptr(1));
    return invocation.context.r8.toUInt32();
};
let failedHook = null;
rpc.exports.testShopFail = name => { failedHook = name; return shopCallbacks.size; };
rpc.exports.testShop = (name, key, caller, mask = 8, hidden = false) => {
    if (name === "shopScript8") {
        globalThis.Interceptor.flush();
        return new globalThis.NativeFunction(library.getExportByName("query_item"), "uint32", ["uint32"])(key);
    }
    const callbacks = shopCallbacks.get(name);
    if (!callbacks) return 0;
    const row = Memory.alloc(32), rdx = Memory.alloc(1);
    row.add(16).writeU32(key);
    row.add(21).writeU8(+hidden);
    rdx.writeU8(mask ?? 8);
    const rcx = name.startsWith("shopRow") ? row : ptr(key);
    const invocation = {context:{rcx,rdx}, returnAddress:globalThis.scarlett.game.base.add(caller)};
    let value = 0;
    callbacks.onEnter.call(invocation);
    callbacks.onLeave.call(invocation, {toUInt32:() => value, replace:v => { value = v; }});
    return value;
};
const Interceptor = {
    attach(p, callbacks) {
        const match = ["shopCapacity","shopAccount","shopScript2","shopScript4","shopScript8","shopRow2","shopRow4","shopTransaction"]
            .find(name => p.equals(globalThis.scarlett.game.at(name)));
        if (match) {
            if (match === failedHook) throw new Error("Fixture attachment failure");
            if (match === "shopCapacity") {
                let set = shopCallbacks.get(match);
                if (!set) { set = new Set(); shopCallbacks.set(match, set); }
                set.add(callbacks);
                return {detach() { set.delete(callbacks); if (!set.size) shopCallbacks.delete(match); }};
            }
            if (shopCallbacks.has(match)) throw new Error("Duplicate shop listener");
            const listener = match === "shopScript8" ?
                globalThis.Interceptor.attach(library.getExportByName("simulated_item_query"), callbacks) : null;
            shopCallbacks.set(match, callbacks);
            return {detach() { listener?.detach(); shopCallbacks.delete(match); }};
        }
        if (p.equals(globalThis.scarlett.game.at("copyCashParameter"))) {
            if (cashCallback) throw new Error("Duplicate listener");
            cashCallback = callbacks.onEnter;
            return {detach() { cashCallback = null; }};
        }
        if (p.equals(globalThis.scarlett.game.at("gameCrimeSubmit"))) {
            if (crimeCallback) throw new Error("Duplicate crime listener");
            const listener = globalThis.Interceptor.attach(library.getExportByName("simulated_crime_submit"), callbacks);
            crimeCallback = callbacks;
            return {detach() { listener.detach(); crimeCallback = null; }};
        }
        const isNativeOnLeave = !!(callbacks.onLeave && typeof callbacks.onLeave !== "function");
        const nativeOnLeave = isNativeOnLeave
            ? new globalThis.NativeFunction(callbacks.onLeave, "void", ["pointer"])
            : null;
        if (isNativeOnLeave) apNativeCallback = nativeOnLeave;
        let lastTickMs = Date.now();
        const timer = setInterval(() => {
            if (isNativeOnLeave) {
                const now = Date.now();
                const dt = Math.max(0.002, Math.min(0.05, (now - lastTickMs) / 1000));
                lastTickMs = now;
                globalThis.scarlett.game.at("ADDR_FWTIMER_GAME").add(12).writeFloat(dt);
                nativeOnLeave(ptr(0));
                return;
            }
            const d = lazyDamage;
            if (d && d.frames !== null) {
                if (++d.frames === d.delay) d.at.writeU16(d.entry);
                if (d.restoreHealth && d.damage.readFloat() === 1) d.damage.writeFloat(0);
            }
            if (regState.pendingCommits.length) {
                const remain = [];
                for (const job of regState.pendingCommits) {
                    if (--job.framesLeft <= 0) job.apply();
                    else remain.push(job);
                }
                regState.pendingCommits = remain;
            }
            if (missionState.pendingOps.length) {
                const remain = [];
                for (const job of missionState.pendingOps) {
                    if (--job.framesLeft <= 0) job.apply();
                    else remain.push(job);
                }
                missionState.pendingOps = remain;
            }
            if (repairState.pendingFixes.length) {
                const remain = [];
                for (const job of repairState.pendingFixes) {
                    if (--job.framesLeft <= 0) job.apply();
                    else remain.push(job);
                }
                repairState.pendingFixes = remain;
            }
            callbacks.onLeave();
        }, 5);
        return {detach:() => {
            clearInterval(timer);
            if (isNativeOnLeave && apNativeCallback === nativeOnLeave) apNativeCallback = null;
        }};
    }
};
const library = host.getModuleByName("scarlett-fixture.so");
const apNativeStubs = {
    gameVehCtrlWrite: "simulated_veh_ctrl_write",
    gameVehMaxSteer: "simulated_veh_max_steer",
    gameWorldProbeLine: "simulated_world_probe",
    gameWaypointSet: "simulated_waypoint_set",
    gameWaypointClear: "simulated_waypoint_clear",
    Comp46_GetVelocity: "simulated_linear"
};
globalThis.__SCARLETT_AP_NATIVE__ = (name, target) =>
    apNativeStubs[name] ? library.getExportByName(apNativeStubs[name]) : target;
rpc.exports.testCashMode = mode => {
    library.getExportByName("cash_mode").writeU32(mode);
    return library.getExportByName("cash_calls").readU32();
};
const repairState = {
    delayFrames: 1,
    clockMs: 10000,
    pendingFixes: [],
    events: []
};
rpc.exports.testRepairConfig = (opts = {}) => {
    if (opts.delayFrames !== undefined) repairState.delayFrames = opts.delayFrames;
    if (opts.clear) {
        repairState.pendingFixes = [];
        repairState.events = [];
        library.getExportByName("veh_dirt_calls").writeU32(0);
        library.getExportByName("veh_wash_float_calls").writeU32(0);
        library.getExportByName("veh_wash_grime_calls").writeU32(0);
    }
    return {delayFrames:repairState.delayFrames, pending:repairState.pendingFixes.length};
};
rpc.exports.testRepairStats = () => ({
    events:repairState.events.slice(),
    pending:repairState.pendingFixes.length,
    dirtCalls:library.getExportByName("veh_dirt_calls").readU32(),
    dirtOk:library.getExportByName("veh_dirt_ok").readU32(),
    washFloatCalls:library.getExportByName("veh_wash_float_calls").readU32(),
    washFloatOk:library.getExportByName("veh_wash_float_ok").readU32(),
    washGrimeCalls:library.getExportByName("veh_wash_grime_calls").readU32(),
    washGrimeOk:library.getExportByName("veh_wash_grime_ok").readU32()
});
function repairApplyPipeline(vehPtr) {
    const api = globalThis.scarlett;
    const v = api.entities.fromPointer(vehPtr, 2);
    if (!v || !v.alive()) return;
    // Stage 1 (sub_145DAFF80): clear vehicle wrecked flag +0xEC bit 7
    v.ptr.add(236).writeU8(v.ptr.add(236).readU8() & ~0x80);
    // Stage 1 (sub_145B51320): restore every EngineSimRec health (+220 = +216) and clear damaged (+237)
    const ec = v.component("vehicle", 18);
    if (ec && ec.stride >= 248) {
        const ep = ptr(ec.address);
        const nEng = ep.add(236).readU32(), arr = ep.add(240).readPointer();
        if (nEng <= 16 && !arr.isNull()) {
            for (let i = 0; i < nEng; ++i) {
                const rec = arr.add(i * 288);
                rec.add(220).writeFloat(rec.add(216).readFloat());
                rec.add(237).writeU8(0);
            }
        }
    }
    // Stage 3 (sub_1456F0E80 -> sub_1456F0EB0): clear wrecked bit (+16 &= ~1) and reset damageFraction (+112 = 0)
    const dc = v.component("shared", 21);
    if (dc && dc.stride >= 620) {
        const dp = ptr(dc.address);
        dp.add(16).writeU8(dp.add(16).readU8() & ~1);
        dp.add(112).writeFloat(0);
    }
    repairState.events.push("ecsFixed:" + v.handle);
}

const missionState = {
    currentHash: 0x62131f35,
    completedSet: new Set([0x62131f35]),
    quitObjPtr: ptr(0),
    pendingSwitchHash: 0,
    texts: new Map(),
    events: [],
    pendingOps: [],
    launchDelayFrames: 1,
    actionDelayFrames: 1,
    stallActions: false
};
function missionAllocCString(str) {
    return regPin(Memory.allocUtf8String(str));
}
function missionWriteFixedCString(dest, maxLen, str) {
    const bytes = new Uint8Array(maxLen);
    for (let i = 0; i < str.length && i < maxLen - 1; ++i) bytes[i] = str.charCodeAt(i) & 0x7f;
    dest.writeByteArray(bytes.buffer);
}
function missionApplyAction(actionCode) {
    if (missionState.stallActions) return;
    const api = globalThis.scarlett;
    const prov = api.game.at("g_ObjectivesDataProvider").readPointer();
    const qObj = missionState.quitObjPtr;
    if (prov.isNull()) return;
    const bcCount = prov.add(28).readU32();
    const bcArr = prov.add(32).readPointer();
    if (actionCode === 4) { // SkipStage
        let advanced = false;
        let activeIdx = -1;
        for (let i = 0; i < bcCount && !bcArr.isNull(); ++i) {
            const item = bcArr.add(i * 8).readPointer();
            if (item.add(48).readU32() === 1) { activeIdx = i; break; }
        }
        if (activeIdx < 0) {
            for (let i = 0; i < bcCount && !bcArr.isNull(); ++i) {
                const item = bcArr.add(i * 8).readPointer();
                if (item.add(48).readU32() === 0) { activeIdx = i; break; }
            }
        }
        if (activeIdx >= 0) {
            bcArr.add(activeIdx * 8).readPointer().add(48).writeU32(2);
            advanced = true;
            if (activeIdx + 1 < bcCount) {
                bcArr.add((activeIdx + 1) * 8).readPointer().add(48).writeU32(1);
                missionWriteFixedCString(prov.add(304), 512, "Milestone " + (activeIdx + 2) + " active");
            } else {
                prov.add(1333).writeU8(0);
                missionWriteFixedCString(prov.add(304), 512, "");
                if (!qObj.isNull()) qObj.add(24).writeU8(0);
                const gpsMgr = api.game.at("g_GpsMgr").readPointer();
                if (!gpsMgr.isNull()) {
                    const slots = gpsMgr.add(48).readPointer();
                    if (!slots.isNull()) slots.add(195472 + 194961).writeU8(0);
                }
                const mkMgr = api.game.at("g_GameplayMarkerMgr").readPointer();
                if (!mkMgr.isNull()) mkMgr.writeU32(0);
                if (missionState.currentHash) missionState.completedSet.add(missionState.currentHash >>> 0);
            }
        } else {
            prov.add(1333).writeU8(0);
            missionWriteFixedCString(prov.add(304), 512, "");
            if (!qObj.isNull()) qObj.add(24).writeU8(0);
            const mkMgr = api.game.at("g_GameplayMarkerMgr").readPointer();
            if (!mkMgr.isNull()) mkMgr.writeU32(0);
        }
        missionState.events.push("applied:skipStage:" + (advanced ? "advanced" : "finished"));
    } else if (actionCode === 1) { // RestartStage
        missionWriteFixedCString(prov.add(304), 512, "Stage restarted");
        missionState.events.push("applied:restartStage");
    } else if (actionCode === 2) { // RestartMission
        for (let i = 0; i < bcCount && !bcArr.isNull(); ++i) {
            bcArr.add(i * 8).readPointer().add(48).writeU32(i === 0 ? 1 : 0);
        }
        prov.add(1332).writeU8(1);
        prov.add(1333).writeU8(1);
        missionWriteFixedCString(prov.add(304), 512, "Mission restarted");
        if (!qObj.isNull()) qObj.add(24).writeU8(1);
        missionState.events.push("applied:restartMission");
    } else if (actionCode === 3) { // QuitMission
        prov.add(1332).writeU8(0);
        prov.add(1333).writeU8(0);
        missionWriteFixedCString(prov.add(304), 512, "");
        if (!qObj.isNull()) qObj.add(24).writeU8(0);
        const gpsMgr = api.game.at("g_GpsMgr").readPointer();
        if (!gpsMgr.isNull()) {
            const slots = gpsMgr.add(48).readPointer();
            if (!slots.isNull()) slots.add(195472 + 194961).writeU8(0);
        }
        const mkMgr = api.game.at("g_GameplayMarkerMgr").readPointer();
        if (!mkMgr.isNull()) mkMgr.writeU32(0);
        missionState.events.push("applied:quitMission");
    }
}
function missionSetProgressChannel(enabled) {
    const mgr = globalThis.scarlett.game.at("g_UIScriptEventMgr").readPointer();
    if (mgr.isNull()) return;
    const grp = mgr.add(64).readPointer();
    if (grp.isNull()) return;
    grp.add(2).writeU8(enabled ? 0x2a : 0x80);
    if (enabled) {
        const slot = grp.add(16 + 2 * 12);
        slot.writeU32(0x14B6FFAA);
        slot.add(4).writeU32(0x5555);
        slot.add(8).writeU32(99);
    }
}
function missionApplySwitch(targetHash) {
    const api = globalThis.scarlett;
    missionState.currentHash = targetHash >>> 0;
    const prov = api.game.at("g_ObjectivesDataProvider").readPointer();
    if (!prov.isNull()) {
        const bcCount = prov.add(28).readU32();
        const bcArr = prov.add(32).readPointer();
        for (let i = 0; i < bcCount && !bcArr.isNull(); ++i) {
            bcArr.add(i * 8).readPointer().add(48).writeU32(i === 0 ? 1 : 0);
        }
        prov.add(1332).writeU8(1);
        prov.add(1333).writeU8(1);
        missionWriteFixedCString(prov.add(304), 512, "Switched mission 0x" + (targetHash >>> 0).toString(16));
    }
    if (!missionState.quitObjPtr.isNull()) missionState.quitObjPtr.add(24).writeU8(1);
    missionState.events.push("applied:switch:0x" + (targetHash >>> 0).toString(16));
}
rpc.exports.testMissionInit = opts => {
    missionState.events = [];
    missionState.pendingOps = [];
    missionState.pendingSwitchHash = 0;
    if (opts.currentHash !== undefined) missionState.currentHash = opts.currentHash >>> 0;
    if (opts.completed) missionState.completedSet = new Set(opts.completed.map(x => x >>> 0));
    if (opts.quitObjPtr) missionState.quitObjPtr = ptr(opts.quitObjPtr);
    if (opts.discoverQuitObj) {
        const tbl = globalThis.scarlett.game.at("g_ScriptDataContainers");
        const gcnt = tbl.readU32(), gptr = tbl.add(8).readPointer();
        missionState.quitObjPtr = ptr(0);
        for (let g = 0; g < gcnt && !gptr.isNull(); ++g) {
            const grp = gptr.add(g * 400);
            const ctrl = new Uint8Array(grp.readByteArray(16));
            for (let s = 0; s < 16; ++s) {
                if ((ctrl[s] & 0x80) !== 0) continue;
                const slot = grp.add(16 + s * 24);
                if (slot.readU32() === 0xA8CAC2A0) {
                    const wrap = slot.add(8).readPointer();
                    if (!wrap.isNull()) missionState.quitObjPtr = wrap.add(1224).readPointer();
                }
            }
        }
    }
    if (opts.launchDelayFrames !== undefined) missionState.launchDelayFrames = opts.launchDelayFrames | 0;
    if (opts.actionDelayFrames !== undefined) missionState.actionDelayFrames = opts.actionDelayFrames | 0;
    if (opts.stallActions !== undefined) missionState.stallActions = !!opts.stallActions;
    if (opts.texts) {
        for (const [k, v] of Object.entries(opts.texts)) {
            missionState.texts.set(Number(k) >>> 0, missionAllocCString(String(v)));
        }
    }
    return !missionState.quitObjPtr.isNull();
};
rpc.exports.testMissionStats = () => ({
    currentHash: "0x" + (missionState.currentHash >>> 0).toString(16),
    completed: Array.from(missionState.completedSet).map(x => "0x" + x.toString(16)),
    events: missionState.events.slice()
});
rpc.exports.testMissionNamespace = async () => {
    const sc = globalThis.scarlett;
    const nsMethods = Object.keys(sc.mission);
    const cmdNsMethods = Object.keys(sc.cmd.mission);
    const st = await sc.mission.status();
    const mk = await sc.mission.markers();
    const ls = await sc.mission.list("prolo");
    return {
        nsMethods,
        cmdNsMethods,
        active: st.active,
        markerCount: mk.counts.worldMarkers,
        matchedProlo: ls.matched
    };
};

const relCalls = [];
function relFindCharRecord(ps, key) {
    if (ps.isNull()) return ptr(0);
    const groups = ps.add(0x148).readU32();
    const base = ps.add(0x150).readPointer();
    if (!groups || base.isNull()) return ptr(0);
    const k = key >>> 0;
    for (let g = 0; g < groups; ++g) {
        const grp = base.add(g * 5904);
        const ctrl = new Uint8Array(grp.readByteArray(16));
        for (let s = 0; s < 16; ++s) {
            if ((ctrl[s] & 0x80) !== 0) continue;
            const slot = grp.add(16 + s * 368);
            if (slot.readU32() === k) return slot.add(8);
        }
    }
    return ptr(0);
}
function relScoreToTier(score) {
    if (score < -50) return 2;
    if (score < -25) return 3;
    if (score < 0) return 4;
    if (score < 25) return 5;
    if (score < 50) return 6;
    return 7;
}
rpc.exports.testRelStats = () => ({
    calls:relCalls.slice(),
    keyFloatCalls:library.getExportByName("rel_key_float_calls").readU32(),
    lastKey:library.getExportByName("rel_key_arg").readPointer().toUInt32(),
    lastFloat:library.getExportByName("rel_float_arg").readFloat()
});
rpc.exports.testRelClearStats = () => { relCalls.length = 0; return true; };
rpc.exports.testRelNamespace = async pedHandle => {
    const s = globalThis.scarlett;
    const st1 = await s.relationship.status();
    const setRes = await s.cmd.relationship.setMeter(64);
    const st2 = await s.cmd.relationship.status();
    const temp = await s.relationship.temperament("jason");
    const entityEdges = s.relationships(pedHandle);
    return {
        nsMethods:Object.keys(s.relationship),
        cmdNsMethods:Object.keys(s.cmd.relationship),
        st1Meter:st1.meter,
        setMeter:setRes.after.meter,
        st2Meter:st2.meter,
        tempName:temp.name,
        entityRelHasEdges:Array.isArray(entityEdges?.edges)
    };
};
const velocityStubs = {Comp46_GetVelocity:"simulated_linear", Comp46_GetAngularVelocity:"simulated_angular",
                       Comp46_SetVelocities:"simulated_velocities"};
function NativeFunction(adapter, result, types) {
    const invoke = new globalThis.NativeFunction(adapter, result, types);
    return (p, entity, ...args) => {
        const api = globalThis.scarlett;
        if (p.equals(api.game.at("gameWanted"))) {
            const level = invoke(library.getExportByName("simulated_words"), entity, ...args);
            const player = api.entities.player();
            if (!library.getExportByName("receiver").readPointer().equals(player.ptr) || level > 6)
                throw new Error("Incorrect wanted arguments");
            const state = player.componentView("ped", 74, "CPedWantedComponent");
            state.at("points").writeU32(level * 100);
            state.at("level").writeU32(level);
            return 0;
        }
        if (p.equals(api.game.at("gameSlotSave"))) {
            const slot = entity.toUInt32(), row = api.game.at("slotCatalogue").add(slot*312);
            row.writeU32(row.readU32()+1);
            row.add(264).writeUtf8String("SARC" + String(slot).padStart(4,"0"));
            api.game.at("saveJob").writeU32(0);
            api.game.at("writerSlot").writeU32(slot);
            api.game.at("writerState").writeU32(1);
            api.game.at("writerResult").writeU32(0);
            return 0;
        }
        if (p.equals(api.game.at("gameSlotLoad"))) {
            api.game.at("loadPhase").writeU32(6);
            api.game.at("loadJob").writeU32(0);
            return 0;
        }
        if (p.equals(api.game.at("gameDoor"))) {
            const out = Memory.alloc(4), state = entity.add(64).readPointer();
            invoke(library.getExportByName("simulated_ratio"), out, ...args);
            state.add(238).writeU16(out.readFloat() === 1 ? 0x3c00 : 0);
            state.add(256).writeU8(2);
            return;
        }
        if (p.equals(api.game.at("gameRelSetTempScore"))) {
            invoke(library.getExportByName("simulated_key_float"), entity, ...args);
            const key = library.getExportByName("rel_key_arg").readPointer().toUInt32();
            const val = library.getExportByName("rel_float_arg").readFloat();
            if (!library.getExportByName("receiver").readPointer().equals(entity))
                throw new Error("Wrong key in door_ratio adapter for gameRelSetTempScore");
            const ps = api.game.at("g_pPlayerState").readPointer();
            const rec = relFindCharRecord(ps, key);
            if (!rec.isNull()) rec.add(324).writeFloat(val);
            relCalls.push(["gameRelSetTempScore", key, val]);
            return;
        }
        if (p.equals(api.game.at("gameRelCharRecord"))) {
            const ps = api.game.at("g_pPlayerState").readPointer();
            const rec = relFindCharRecord(ps, entity.toUInt32());
            library.getExportByName("ptr4_ret").writePointer(rec);
            relCalls.push(["gameRelCharRecord", entity.toUInt32()]);
            return invoke(library.getExportByName("simulated_ptr4"), entity, ...args);
        }
        for (const rname of ["gameRelSetMeter", "gameRelSetMode", "gameRelSetCap", "gameRelSetFloor",
            "gameRelResetCap", "gameRelResetFloor", "gameRelSetCharMeter", "gameRelGetThreshold",
            "gameRelIsFull", "gameRelBreak", "gameRelLock", "gameRelOrFlags", "gameRelClearFlags",
            "gameRelApplyDelta", "gameRelApplyPairDelta", "gameRelSetTempMode", "gameRelSetTempLock",
            "gameRelSetTempFlag", "gameRelGetTempTier"]) {
            if (!p.equals(api.game.at(rname))) continue;
            invoke(library.getExportByName("simulated_words4"), entity, ...args);
            if (!library.getExportByName("receiver").readPointer().equals(entity))
                throw new Error("Wrong arg0 in game_words adapter for " + rname);
            const wa = library.getExportByName("word_args");
            const a0 = wa.readU32(), a1 = wa.add(8).readU32();
            const ps = api.game.at("g_pPlayerState").readPointer();
            relCalls.push([rname, a0, a1]);
            if (ps.isNull()) return rname === "gameRelGetTempTier" ? 6 : 0;
            const getThresh = () => (!ps.add(0x140).readPointer().isNull() && ps.add(0x194).readS32() === 2) ? 25 : 0;
            if (rname === "gameRelSetMeter") {
                if (ps.add(0x190).readU8() === 0 && ps.add(0x191).readU8() === 0) {
                    const floor = ps.add(0x18c).readS32(), cap = ps.add(0x188).readS32();
                    const v = Math.min(Math.min(Math.max(a0 | 0, floor), cap), 100);
                    ps.add(0x17c).writeS32(v);
                    ps.add(0x180).writeS32(0);
                    ps.add(0x184).writeS32(0);
                }
                return 0;
            }
            if (rname === "gameRelSetMode") {
                if (ps.add(0x190).readU8() === 0 && ps.add(0x191).readU8() === 0 && ps.add(0x194).readS32() !== (a0 | 0)) {
                    ps.add(0x194).writeS32(a0 | 0);
                    ps.add(0x180).writeS32(0);
                    ps.add(0x184).writeS32(0);
                }
                return 0;
            }
            if (rname === "gameRelSetCap") { ps.add(0x188).writeS32(a0 | 0); return 0; }
            if (rname === "gameRelSetFloor") { ps.add(0x18c).writeS32(a0 | 0); return 0; }
            if (rname === "gameRelResetCap") { ps.add(0x188).writeS32(100); return 0; }
            if (rname === "gameRelResetFloor") { ps.add(0x18c).writeS32(0); return 0; }
            if (rname === "gameRelGetThreshold") return getThresh() >>> 0;
            if (rname === "gameRelIsFull") return ps.add(0x17c).readS32() >= 100 ? 1 : 0;
            if (rname === "gameRelSetCharMeter") {
                const t = getThresh(), clamped = Math.max(0, Math.min(a1 | 0, t));
                if (a0 === 0x257e5bac) ps.add(0x180).writeS32(clamped);
                if (a0 === 0x2fe5af54) ps.add(0x184).writeS32(clamped);
                return 0;
            }
            if (rname === "gameRelBreak") {
                if (ps.add(0x190).readU8() === 0) {
                    ps.add(0x190).writeU8(1);
                    ps.add(0x17c).writeS32(0);
                    ps.add(0x180).writeS32(0);
                    ps.add(0x184).writeS32(0);
                    ps.add(0x194).writeS32(0);
                }
                return 0;
            }
            if (rname === "gameRelLock") {
                if (ps.add(0x191).readU8() === 0) ps.add(0x191).writeU8(1);
                return 0;
            }
            if (rname === "gameRelOrFlags") {
                ps.add(0x178).writeU32((ps.add(0x178).readU32() | a0) >>> 0);
                return 0;
            }
            if (rname === "gameRelClearFlags") {
                ps.add(0x178).writeU32((ps.add(0x178).readU32() & ~a0) >>> 0);
                return 0;
            }
            if (rname === "gameRelApplyDelta" || rname === "gameRelApplyPairDelta") {
                if (ps.add(0x190).readU8() === 0 && ps.add(0x191).readU8() === 0) {
                    const delta = rname === "gameRelApplyDelta" ? (a0 === 0x11111111 ? -5 : 5)
                        : a0 === 0x39465b8f ? 10 : a0 === 0x97458744 ? -10 : 3;
                    const floor = ps.add(0x18c).readS32(), cap = Math.min(ps.add(0x188).readS32(), 100);
                    const next = Math.max(floor, Math.min(cap, ps.add(0x17c).readS32() + delta));
                    ps.add(0x17c).writeS32(next);
                }
                return 0;
            }
            const rec = relFindCharRecord(ps, a0);
            if (rname === "gameRelGetTempTier") return (rec.isNull() ? 6 : relScoreToTier(rec.add(324).readFloat())) >>> 0;
            if (!rec.isNull()) {
                if (rname === "gameRelSetTempMode") rec.add(320).writeS32(a1 | 0);
                if (rname === "gameRelSetTempLock") rec.add(328).writeS32(a1 | 0);
                if (rname === "gameRelSetTempFlag") rec.add(332).writeU8(a1 ? 1 : 0);
            }
            return 0;
        }
        if (p.equals(api.game.at("gameVehCtrlWrite"))) {
            invoke(library.getExportByName("simulated_veh_ctrl_write"), entity, ...args);
            if (!library.getExportByName("receiver").readPointer().equals(entity))
                throw new Error("Wrong receiver in veh_ctrl_write adapter");
            return;
        }
        if (p.equals(api.game.at("gameVehMaxSteer"))) {
            return invoke(library.getExportByName("simulated_veh_max_steer"), entity, ...args);
        }
        if (p.equals(api.game.at("gameWorldProbeLine"))) {
            const hit = invoke(library.getExportByName("simulated_world_probe"), entity, ...args);
            if (!library.getExportByName("receiver").readPointer().equals(entity))
                throw new Error("Wrong receiver in gameWorldProbeLine");
            return hit;
        }
        if (p.equals(api.game.at("gameWaypointSet"))) {
            const r = invoke(library.getExportByName("simulated_waypoint_set"), entity, ...args);
            if (!library.getExportByName("receiver").readPointer().equals(entity))
                throw new Error("Wrong receiver in gameWaypointSet");
            return r;
        }
        if (p.equals(api.game.at("gameWaypointClear"))) {
            const r = invoke(library.getExportByName("simulated_waypoint_clear"), entity, ...args);
            if (!library.getExportByName("receiver").readPointer().equals(entity))
                throw new Error("Wrong receiver in gameWaypointClear");
            return r;
        }
        if (p.equals(api.game.at("gameVehSetDirtLayer"))) {
            invoke(library.getExportByName("simulated_veh_dirt_layer"), entity, ...args);
            if (!library.getExportByName("receiver").readPointer().equals(entity) ||
                library.getExportByName("veh_dirt_ok").readU32() !== 1)
                throw new Error("Wrong ABI args in gameVehSetDirtLayer");
            const level = Math.max(0, Math.min(1, library.getExportByName("veh_dirt_level_arg").readFloat()));
            const layer = library.getExportByName("veh_dirt_layer_arg").readU32();
            entity.add(164 + 4 * layer).writeFloat(level);
            repairState.events.push("dirt:" + layer + "=" + level);
            return;
        }
        for (const [wname, lockOff, valOff] of [
            ["gameVehSetWetness", 64, 176],
            ["gameVehSetMud", 65, 180],
            ["gameVehSetDust", 63, 184]
        ]) {
            if (!p.equals(api.game.at(wname))) continue;
            invoke(library.getExportByName("simulated_veh_wash_float"), entity, ...args);
            if (!library.getExportByName("receiver").readPointer().equals(entity) ||
                library.getExportByName("veh_wash_float_ok").readU32() !== 1)
                throw new Error("Wrong ABI args in " + wname);
            const level = library.getExportByName("veh_wash_float_arg").readFloat();
            if (entity.add(lockOff).readU8() === 0) entity.add(valOff).writeFloat(level);
            repairState.events.push(wname + "=" + level);
            return;
        }
        if (p.equals(api.game.at("gameVehSetGrime"))) {
            invoke(library.getExportByName("simulated_veh_wash_grime"), entity, ...args);
            if (!library.getExportByName("receiver").readPointer().equals(entity) ||
                library.getExportByName("veh_wash_grime_ok").readU32() !== 1)
                throw new Error("Wrong ABI args in gameVehSetGrime");
            const level = library.getExportByName("veh_wash_grime_arg").readFloat();
            entity.add(66).writeU8(0);
            entity.add(188).writeFloat(level);
            repairState.events.push("grime=" + level);
            return;
        }
        if (p.equals(api.game.at("gameVehFix"))) {
            invoke(library.getExportByName("simulated_words4"), entity, ...args);
            if (!library.getExportByName("receiver").readPointer().equals(entity))
                throw new Error("Wrong receiver in gameVehFix");
            const v = api.entities.fromPointer(entity, 2);
            if (!v || !v.alive()) throw new Error("Invalid vehicle pointer in gameVehFix");
            // Synchronous sub_145EF43C0 timestamp on CDamageComponentVeh+0x268 when attached
            const dc = v.component("shared", 21);
            if (dc && dc.stride >= 620) ptr(dc.address).add(616).writeU32(++repairState.clockMs);
            repairState.events.push("fixQueued:" + v.handle);
            repairState.pendingFixes.push({framesLeft:repairState.delayFrames, apply:() => repairApplyPipeline(entity)});
            return 0;
        }
        if (p.equals(api.game.at("gameVehRefillFuel"))) {
            invoke(library.getExportByName("simulated_words4"), entity, ...args);
            if (!library.getExportByName("receiver").readPointer().equals(entity))
                throw new Error("Wrong receiver in gameVehRefillFuel");
            const maxFuel = entity.readFloat();
            const curFuel = entity.add(4).readFloat();
            const clamped = maxFuel < 0 ? 0 : maxFuel;
            entity.add(17).writeU8(clamped > curFuel ? 1 : 0);
            entity.add(4).writeFloat(clamped);
            repairState.events.push("refuel:" + clamped);
            return 0;
        }
        if (p.equals(api.game.at("gamePedSetHealth")) || p.equals(api.game.at("gameAttrPoolSet"))) {
            const isPed = p.equals(api.game.at("gamePedSetHealth"));
            invoke(library.getExportByName("simulated_float_word"), entity, ...args);
            if (!library.getExportByName("receiver").readPointer().equals(entity))
                throw new Error("Wrong receiver in float_word adapter");
            const value = library.getExportByName("float_arg").readFloat();
            const fl = library.getExportByName("word_flag_arg").readU32();
            combatCalls.push([isPed ? "gamePedSetHealth" : "gameAttrPoolSet", value, fl]);
            let pool = entity;
            if (isPed) {
                const ped = api.entities.fromPointer(entity, 3);
                const dmg = ped.componentView("shared", 21, "CDamageComponentHead");
                pool = dmg.follow("health", "HealthObject").follow("pool", "AttrPool").ptr;
            }
            const max = pool.add(56).readFloat();
            pool.add(64).writeFloat(Math.max(0, Math.min(max, value)));
            return;
        }
        for (const cname of ["gameEntityProof", "gamePedRefillHealth", "gameAttrPoolRefill", "gameVehResetDamage",
            "gamePedConfigFlag", "gamePedScriptData", "gameSuppressCrimes", "gameWantedClear",
            "gameAbilityInfinite", "gameAbilityRefill",
            "gameWeaponSetClip", "gameWeaponSetTotal", "gameWeaponReload", "gameWeaponGetTotal", "gameWeaponGetReserve"]) {
            if (!p.equals(api.game.at(cname))) continue;
            invoke(library.getExportByName("simulated_words4"), entity, ...args);
            if (!library.getExportByName("receiver").readPointer().equals(entity))
                throw new Error("Wrong receiver in game_words adapter for " + cname);
            const wa = library.getExportByName("word_args");
            const a1 = wa.add(8).readU32(), a2 = wa.add(16).readU32(), a3 = wa.add(24).readU32();
            combatCalls.push([cname, a1, a2, a3]);
            if (cname === "gameEntityProof") {
                const kind = api.view("fwEntity", entity).get("type");
                const ent = api.entities.fromPointer(entity, kind);
                if (a2 && kind === 3 && lazySlots.proof && !ent.component("shared", 23))
                    lazySlots.proof.at.writeU16(lazySlots.proof.idx);
                const c = ent.component("shared", 23);
                if (c) {
                    const at = ptr(c.address).add(16), mask = (1 << (a1 & 31)) >>> 0;
                    at.writeU32(a2 ? ((at.readU32() | mask) >>> 0) : ((at.readU32() & ~mask) >>> 0));
                }
                return 0;
            }
            if (cname === "gamePedRefillHealth") {
                const ped = api.entities.fromPointer(entity, 3);
                const pool = ped.componentView("shared", 21, "CDamageComponentHead")
                    .follow("health", "HealthObject").follow("pool", "AttrPool").ptr;
                pool.add(64).writeFloat(pool.add(56).readFloat());
                return 0;
            }
            if (cname === "gameAttrPoolRefill") {
                entity.add(64).writeFloat(entity.add(56).readFloat());
                return 0;
            }
            if (cname === "gameVehResetDamage") return 0;
            if (cname === "gameAbilityInfinite") {
                if (a1 > 1) throw new Error("Ability slot out of range");
                const ability = fixtureAbility(api.entities.fromPointer(entity, 3), a1);
                if (ability) fixtureSetInfinite(ability, a2);
                return 0;
            }
            if (cname === "gameAbilityRefill") {
                const ped = api.entities.fromPointer(entity, 3);
                for (const slot of [0, 1]) {
                    const ability = fixtureAbility(ped, slot);
                    if (ability) ability.add(0x48).writeFloat(ability.add(0x40).readFloat());
                }
                return 0;
            }
            if (cname === "gamePedConfigFlag") {
                const ped = api.entities.fromPointer(entity, 3);
                if (lazySlots.scriptData && !ped.component("ped", 64))
                    lazySlots.scriptData.at.writeU16(lazySlots.scriptData.idx);
                const c = ped.component("ped", 64);
                if (c) {
                    const at = ptr(c.address).add(16 + (a1 >>> 5) * 4), mask = (1 << (a1 & 31)) >>> 0;
                    at.writeU32(a2 ? ((at.readU32() | mask) >>> 0) : ((at.readU32() & ~mask) >>> 0));
                }
                return 1;
            }
            if (cname === "gamePedScriptData") {
                const ped = api.entities.fromPointer(entity, 3);
                if (lazySlots.scriptData && !ped.component("ped", 64))
                    lazySlots.scriptData.at.writeU16(lazySlots.scriptData.idx);
                const c = ped.component("ped", 64);
                if (c) ptr(c.address).add(536).writeU8(ptr(c.address).add(536).readU8() | 1);
                return 1;
            }
            if (cname === "gameSuppressCrimes") {
                const ped = api.entities.fromPointer(entity, 3);
                const c = ped.component("ped", 74);
                if (c) {
                    const at = ptr(c.address).add(20), cur = at.readU32();
                    at.writeU32(a1 ? ((cur | 32) >>> 0) : ((cur & ~32) >>> 0));
                }
                return 1;
            }
            if (cname === "gameWantedClear") {
                entity.add(0x5f28).writeU32(0);
                entity.add(0x5f2c).writeU32(0);
                entity.add(52356).writeS32(0);
                return 1;
            }
            if (cname === "gameWeaponGetReserve" || cname === "gameWeaponGetTotal") {
                const w = api.view("CWeapon", entity);
                const rec = api.view("WAmmoSlot", w.get("ammo_slots"), w.get("ammo_slot_index"));
                const clip = rec.get("clip_ammo"), total = rec.get("cap");
                return cname === "gameWeaponGetReserve" ? Math.max(0, total - clip) : total;
            }
            if (cname === "gameWeaponSetClip") {
                const w = api.view("CWeapon", entity);
                const clipSize = w.get("clip_size");
                const clamped = Math.max(0, Math.min(clipSize, a1 | 0));
                const rec = api.view("WAmmoSlot", w.get("ammo_slots"), w.get("ammo_slot_index"));
                rec.at("clip_ammo").writeS32(clamped);
                if (clamped > 0 && w.get("state") === 5) w.at("state").writeU8(0);
                return 0;
            }
            if (cname === "gameWeaponSetTotal") {
                const w = api.view("CWeapon", entity);
                const clamped = Math.max(0, Math.min(0x7fff, a1 | 0));
                const rec = api.view("WAmmoSlot", w.get("ammo_slots"), w.get("ammo_slot_index"));
                rec.at("cap").writeS32(clamped);
                if (rec.get("clip_ammo") > clamped) rec.at("clip_ammo").writeS32(clamped);
                return 1;
            }
            if (cname === "gameWeaponReload") {
                const w = api.view("CWeapon", entity);
                const clipSize = w.get("clip_size");
                const rec = api.view("WAmmoSlot", w.get("ammo_slots"), w.get("ammo_slot_index"));
                const clip = rec.get("clip_ammo"), total = rec.get("cap");
                const reserve = Math.max(0, total - clip);
                const invc = api.entities.player().component("ped", 38);
                const inv = ptr(invc.address).add(24).readPointer();
                const infClip = (inv.add(1102).readU8() & 1) !== 0;
                const salt = inv.add(1101).readU8(), k = ((salt << 1) | (salt >>> 7)) & 0xff;
                let x = (inv.add(1100).readU8() ^ k) & 0xff;
                x = ((x << 4) | (x >>> 4)) & 0xff;
                const s = (k & 3) + 5;
                x = ((x << s) | (x >>> (8 - s))) & 0xff;
                const infAmmo = (x & 1) === 0;
                let needed = clipSize - clip;
                if (a3 !== 0xffffffff && (a3 | 0) < needed) needed = a3 | 0;
                if (!infClip && !infAmmo && needed > reserve) needed = reserve;
                if (needed <= 0) return 0;
                rec.at("clip_ammo").writeS32(clip + needed);
                if ((infClip || infAmmo) && clip + needed > total) rec.at("cap").writeS32(clip + needed);
                w.at("state").writeU8(0);
                return 1;
            }
        }
        if (p.equals(api.game.at("gameRegResolveDest"))) {
            const ok = invoke(library.getExportByName("simulated_inv_resolve_dest"), entity, ...args);
            if (!library.getExportByName("receiver").readPointer().equals(entity) ||
                library.getExportByName("reg_resolve_null_extra").readU32() !== 1)
                throw new Error("Wrong arguments in inv_resolve_dest adapter");
            const outList = library.getExportByName("reg_resolve_out").readPointer();
            const rows = regState.destHeapAlloc ? regPin(Memory.alloc(56 * 2)) : outList.add(16);
            if (regState.destHeapAlloc) outList.add(8).writePointer(rows);
            rows.writeByteArray(new Uint8Array(56).buffer);
            const dguid = new Uint8Array([0x11,0x22,0x33,0x44,0x55,0x66,0x77,0x88,0x99,0xaa,0xbb,0xcc,0xdd,0xee,0xf1,0x02]);
            rows.writeByteArray(dguid.buffer);
            rows.add(32).writeS64(regState.destSlotFull ? 0 : 10);
            rows.add(48).writeU32(0xE4DF46D5);
            outList.add(4).writeU32(1);
            regState.events.push("resolveDest:" + (regState.destSlotFull ? "full" : "ok"));
            return ok;
        }
        if (p.equals(api.game.at("gameRegAddActionInit"))) {
            const ret = invoke(library.getExportByName("simulated_inv_add_action_init"), entity);
            if (library.getExportByName("reg_add_init_flag6").readU8() !== 0 ||
                library.getExportByName("reg_add_init_flag10").readU8() !== 1)
                throw new Error("Wrong flags in inv_add_action_init adapter");
            const actionBuf = library.getExportByName("reg_add_init_action").readPointer();
            const itemHash = library.getExportByName("reg_add_init_item").readU32();
            const slotHash = library.getExportByName("reg_add_init_slot").readU32();
            const qty = library.getExportByName("reg_add_init_qty").readS64().toNumber();
            const reason = library.getExportByName("reg_add_init_reason").readU32();
            const destPtr = library.getExportByName("reg_add_init_dest").readPointer();
            const udPtr = library.getExportByName("reg_add_init_ud").readPointer();
            if (itemHash === 0x7C407083) {
                if (qty < 1 || !udPtr.isNull() || destPtr.isNull() || reason === 0)
                    throw new Error("Wrong cash arguments in inv_add_action_init adapter");
                const destGuidHex = regBytesHex(destPtr.readByteArray(16));
                regState.actionMap.set(actionBuf.toString(), {itemHash, slotHash, qty, destGuidHex, isCash:true});
                regState.events.push("addCashInit:" + qty + ":0x" + slotHash.toString(16));
                return ret;
            }
            if (qty !== 1 || reason !== 0x82F1E033)
                throw new Error("Wrong arguments in inv_add_action_init adapter");
            if (!udPtr.readPointer().equals(api.game.at("vehUserDataVtable")))
                throw new Error("Invalid CVehicleItemUserData vtable in addActionInit");
            const udClone = regPin(Memory.alloc(64));
            Memory.copy(udClone, udPtr, 64);
            actionBuf.add(472).writePointer(udClone);
            regState.actionMap.set(actionBuf.toString(), {itemHash, slotHash, udClone});
            regState.events.push("addActionInit:0x" + itemHash.toString(16));
            return ret;
        }
        if (p.equals(api.game.at("gameRegEntityAddComp"))) {
            const ret = invoke(library.getExportByName("simulated_entity_add_comp33"), entity, ...args);
            if (library.getExportByName("reg_add_comp_ok").readU32() !== 1)
                throw new Error("Wrong arguments in entity_add_comp adapter");
            const vehPtr = library.getExportByName("reg_add_comp_entity").readPointer();
            const compId = library.getExportByName("reg_add_comp_id").readU32();
            if (compId === 33) {
                if (regState.lazyComp33 && regState.lazyComp33.vehPtr.equals(vehPtr)) {
                    regState.lazyComp33.at.writeU16(regState.lazyComp33.idx);
                    regState.lazyComp33 = null;
                }
                regState.events.push("comp33Add");
            } else if (compId === 30) {
                if (regState.lazyComp30 && regState.lazyComp30.vehPtr.equals(vehPtr)) {
                    regState.lazyComp30.at.writeU16(regState.lazyComp30.idx);
                    regState.lazyComp30 = null;
                }
                regState.events.push("comp30Add");
            }
            return ret;
        }
        if (p.equals(ownListenerSentinel)) {
            library.getExportByName("ptr4_ret").writePointer(ptr(0));
            const r = invoke(library.getExportByName("simulated_ptr4"), entity, ...args);
            const pa = library.getExportByName("ptr4_args");
            const bit = pa.add(8).readPointer().toUInt32();
            regState.ownListenerCalls.push([pa.readPointer().toString(), bit]);
            regState.events.push("ownFlagBit:" + bit);
            return r;
        }
        if (p.equals(regTxDtorSentinel) || p.equals(regInvGetIdSentinel)) {
            const retPtr = p.equals(regInvGetIdSentinel) ? ptr(regState.validInvId) : ptr(0);
            library.getExportByName("ptr4_ret").writePointer(retPtr);
            const r = invoke(library.getExportByName("simulated_ptr4"), entity, ...args);
            if (p.equals(regTxDtorSentinel)) {
                ++regState.txDtorCalls;
                regState.events.push("txDtor");
            } else {
                ++regState.invGetIdFallbackCalls;
                regState.events.push("invGetIdFallback");
            }
            return r;
        }
        for (const rname of ["gameRegVehFlagTest", "gameRegVehModRemove", "gameRegSnapshotCount",
            "gameRegSnapshotCreate", "gameRegTxCreate", "gameRegTxSetUserData", "gameRegTxAddItem",
            "gameRegAddActionDestroy", "gameRegTxSubmit", "gameRegEntityExtFind", "gameRegDecorSetInt",
            "gameRegVehInvBind", "gameRegInvPedId", "gameRegInvLookup", "gameRegPlayerCharHash",
            "gameCashGroupSum", "gameMissionTextGet", "gameMissionGcResolve"]) {
            if (!p.equals(api.game.at(rname))) continue;
            const ptr4RetSlot = library.getExportByName("ptr4_ret");
            ptr4RetSlot.writePointer(ptr(0));
            invoke(library.getExportByName("simulated_ptr4"), entity, ...args);
            const pa = library.getExportByName("ptr4_args");
            const a0 = pa.readPointer(), a1 = pa.add(8).readPointer(), a2 = pa.add(16).readPointer(), a3 = pa.add(24).readPointer();
            let retPtr = ptr(0);
            if (rname === "gameRegVehFlagTest") {
                const hash = a1.toUInt32();
                retPtr = ptr(hash === 0xD21F1E31 && (a0.readU32() & 1) !== 0 ? 1 : 0);
            } else if (rname === "gameRegVehModRemove") {
                const modHash = a1.toUInt32();
                const cnt = a0.add(772).readU32(), arr = a0.add(776).readPointer();
                let removed = 0;
                for (let i = 0; i < cnt && !arr.isNull(); ++i) {
                    const mod = arr.add(i * 8).readPointer();
                    if (!mod.isNull() && mod.add(32).readU32() === modHash) {
                        for (let j = i; j + 1 < cnt; ++j)
                            arr.add(j * 8).writePointer(arr.add((j + 1) * 8).readPointer());
                        a0.add(772).writeU32(cnt - 1);
                        removed = 1;
                        regState.events.push("modRemove:0x" + modHash.toString(16));
                        break;
                    }
                }
                retPtr = ptr(removed);
            } else if (rname === "gameRegSnapshotCount") {
                retPtr = ptr(api.game.at("ADDR_VEH_SNAPSHOT_STORE").add(4).readU32());
            } else if (rname === "gameRegSnapshotCreate") {
                if (a1.toUInt32() !== 0xffffffff) throw new Error("Expected mask 0xffffffff in snapshotCreate");
                const store = api.game.at("ADDR_VEH_SNAPSHOT_STORE");
                let cap = store.readU32(), cnt = store.add(4).readU32(), data = store.add(8).readPointer();
                if (cnt >= cap || data.isNull()) {
                    const newCap = Math.max(64, cap * 2);
                    const newData = regPin(Memory.alloc(newCap * 8));
                    if (cnt > 0 && !data.isNull()) Memory.copy(newData, data, cnt * 8);
                    store.writeU32(newCap);
                    store.add(8).writePointer(newData);
                    data = newData;
                }
                const snapId = regState.nextSnapId++;
                const rec = regPin(Memory.alloc(224));
                rec.writeByteArray(new Uint8Array(224).buffer);
                rec.add(16).writeU32(snapId);
                data.add(cnt * 8).writePointer(rec);
                store.add(4).writeU32(cnt + 1);
                regState.events.push("snapshotCreate:" + snapId);
                retPtr = ptr(snapId);
            } else if (rname === "gameRegTxCreate") {
                const reason = a1.toUInt32();
                if ((reason !== 0x82F1E033 && reason !== 0xBC9403C8) || !a2.isNull() || !a3.isNull())
                    throw new Error("Invalid args to gameRegTxCreate");
                const txBuf = regPin(Memory.alloc(400));
                txBuf.writeByteArray(new Uint8Array(400).buffer);
                txBuf.writePointer(regTxVtable);
                regState.txMap.set(txBuf.toString(), {inv:a0, reasonHash:a1.toUInt32(), setActions:[], addActions:[]});
                regState.events.push("txCreate");
                retPtr = txBuf;
            } else if (rname === "gameRegTxSetUserData") {
                const tx = regState.txMap.get(a0.toString());
                if (!tx) throw new Error("Unknown tx in gameRegTxSetUserData");
                if (!a1.readPointer().equals(api.game.at("setUserDataActionVtable")) ||
                    a1.add(16).readU32() !== 0x82F1E033 || a1.add(20).readU8() !== 1)
                    throw new Error("Invalid CSetUserDataAction fields");
                const guidHex = regBytesHex(a1.add(24).readByteArray(16));
                const udPtr = a1.add(40).readPointer();
                if (!udPtr.readPointer().equals(api.game.at("vehUserDataVtable")))
                    throw new Error("Invalid CVehicleItemUserData in CSetUserDataAction");
                const udClone = regPin(Memory.alloc(64));
                Memory.copy(udClone, udPtr, 64);
                tx.setActions.push({guidHex, udClone});
                a0.add(364).writeU32(a0.add(364).readU32() + 1);
                regState.events.push("txSetUserData:" + guidHex.slice(0, 8));
                retPtr = ptr(1);
            } else if (rname === "gameRegTxAddItem") {
                const tx = regState.txMap.get(a0.toString());
                const act = regState.actionMap.get(a1.toString());
                if (!tx || !act) throw new Error("Unknown tx/action in gameRegTxAddItem");
                if (regState.failAddItem) {
                    regState.events.push("txAddItem:rejected");
                    retPtr = ptr(0);
                } else {
                    tx.addActions.push(act);
                    a0.add(364).writeU32(a0.add(364).readU32() + 1);
                    regState.events.push("txAddItem");
                    retPtr = ptr(1);
                }
            } else if (rname === "gameRegAddActionDestroy") {
                regState.actionMap.delete(a0.toString());
                regState.events.push("addActionDestroy");
                retPtr = ptr(0);
            } else if (rname === "gameRegTxSubmit") {
                const txPtr = a2.readPointer();
                const tx = regState.txMap.get(txPtr.toString());
                if (!tx) throw new Error("Unknown tx in gameRegTxSubmit");
                const invalidTx = api.game.at("invalidTransaction").readU32();
                if (regState.failSubmit) {
                    a1.writeU32(invalidTx);
                    a2.writePointer(ptr(0));
                    regState.events.push("txSubmit:failed");
                    retPtr = ptr(invalidTx);
                } else {
                    const txId = regState.nextTxId++;
                    a1.writeU32(txId);
                    regState.events.push("txSubmit:" + txId);
                    if (regState.txDelayFrames > 0) {
                        regState.pendingCommits.push({framesLeft:regState.txDelayFrames, apply:() => regApplyTxCommit(tx)});
                    } else {
                        regApplyTxCommit(tx);
                    }
                    retPtr = ptr(txId);
                }
            } else if (rname === "gameRegEntityExtFind") {
                const vehPtr = a0.sub(16);
                const ext = regState.decorByEntity.get(vehPtr.toString());
                retPtr = ext ? ext.extBuf : ptr(0);
            } else if (rname === "gameRegDecorSetInt") {
                const key = a1.toUInt32(), val = a2.readU32();
                let entry = regState.decorByEntity.get(a0.toString());
                if (!entry) {
                    const extBuf = regPin(Memory.alloc(32));
                    extBuf.writeByteArray(new Uint8Array(32).buffer);
                    entry = {extBuf};
                    regState.decorByEntity.set(a0.toString(), entry);
                }
                let node = entry.extBuf.add(8).readPointer(), found = null;
                while (!node.isNull()) {
                    if (node.add(16).readU32() === key) { found = node; break; }
                    node = node.add(8).readPointer();
                }
                if (!found) {
                    found = regPin(Memory.alloc(32));
                    found.writeByteArray(new Uint8Array(32).buffer);
                    found.add(8).writePointer(entry.extBuf.add(8).readPointer());
                    found.add(16).writeU32(key);
                    found.add(20).writeU8(0x83); // high bit set to verify (type & 0x7f) === 3 decoding
                    entry.extBuf.add(8).writePointer(found);
                }
                found.add(24).writeU32(val);
                regState.events.push("decorSet:" + val);
                retPtr = ptr(1);
            } else if (rname === "gameRegVehInvBind") {
                a0.add(4144).writeU32(a1.toUInt32());
                Memory.copy(a0.add(4152), a2, 16);
                regState.events.push("comp33Bind:" + a1.toUInt32());
                retPtr = ptr(1);
            } else if (rname === "gameRegInvPedId") {
                retPtr = ptr(regState.pedInvId);
            } else if (rname === "gameRegInvLookup") {
                const invId = a1.toUInt32();
                const invc = api.entities.player().component("ped", 38);
                retPtr = (invId === regState.validInvId && invc) ? ptr(invc.address).add(24).readPointer() : ptr(0);
            } else if (rname === "gameRegPlayerCharHash") {
                retPtr = ptr(regState.ownerCharHash);
            } else if (rname === "gameCashGroupSum") {
                if (a1.toUInt32() !== 0x7C407083) throw new Error("Expected CURRENCY_CASH in gameCashGroupSum");
                const grp = a2.toUInt32();
                const sum = grp === 0x545AA73A ? buckmeSumContainer(a0, 0x33D93B8C)
                    : grp === 0x3CC9BCDC ? buckmeSumContainer(a0, 0x3CC125DE) : 0;
                retPtr = ptr(sum);
            } else if (rname === "gameMissionTextGet") {
                const key = a0.toUInt32();
                retPtr = missionState.texts.get(key) ?? ptr(0);
            } else if (rname === "gameMissionGcResolve") {
                const h = a0.toUInt32();
                retPtr = h === 0x77001 ? missionState.quitObjPtr : ptr(0);
            }
            ptr4RetSlot.writePointer(retPtr);
            return invoke(library.getExportByName("simulated_ptr4"), entity, ...args);
        }
        for (const mname of ["gameMissionCurrentStat", "gameMissionIsUnlocked", "gameMissionScriptEvent",
            "gameMissionUiPostEvent", "gameMissionUiLaunchApp", "gameMissionUiCloseApp"]) {
            if (!p.equals(api.game.at(mname))) continue;
            invoke(library.getExportByName("simulated_words4"), entity, ...args);
            const wa = library.getExportByName("word_args");
            const a0 = wa.readPointer(), a1 = wa.add(8).readPointer(), a2 = wa.add(16).readPointer();
            if (mname === "gameMissionCurrentStat") return missionState.currentHash >>> 0;
            if (mname === "gameMissionIsUnlocked") return missionState.completedSet.has(a1.toUInt32()) ? 1 : 0;
            if (mname === "gameMissionScriptEvent") {
                const evHash = a0.toUInt32(), size = a2.toUInt32();
                if (evHash !== 0x051155B6 || size !== 4) throw new Error("Unexpected script event " + evHash.toString(16));
                const actionCode = a1.readU32();
                missionState.events.push("scriptEvent:" + actionCode);
                if (missionState.actionDelayFrames > 0) {
                    missionState.pendingOps.push({framesLeft:missionState.actionDelayFrames, apply:() => missionApplyAction(actionCode)});
                } else {
                    missionApplyAction(actionCode);
                }
                return 0;
            }
            if (mname === "gameMissionUiLaunchApp") {
                const appHash = a0.toUInt32();
                missionState.events.push("uiLaunch:0x" + appHash.toString(16));
                if (appHash === 0x14B6FFAA) {
                    if (missionState.launchDelayFrames > 0) {
                        missionState.pendingOps.push({framesLeft:missionState.launchDelayFrames, apply:() => missionSetProgressChannel(true)});
                    } else {
                        missionSetProgressChannel(true);
                    }
                }
                return 1;
            }
            if (mname === "gameMissionUiCloseApp") {
                const appHash = a0.toUInt32();
                missionState.events.push("uiClose:0x" + appHash.toString(16));
                if (appHash === 0x14B6FFAA) missionSetProgressChannel(false);
                return 1;
            }
            if (mname === "gameMissionUiPostEvent") {
                const ch = a1.toUInt32();
                const evType = a2.readU32();
                const hashParam = a2.add(8).readU32();
                if (evType !== 0xB841988C) throw new Error("Expected ITEM_SELECTED event type");
                missionState.events.push("uiPost:0x" + ch.toString(16) + ":0x" + hashParam.toString(16));
                if (ch === 0x01C46AD2) {
                    const map = {0x1BA4EF77:1, 0x686063B4:2, 0xC9738CD6:3, 0xB0D1F534:4};
                    const code = map[hashParam];
                    if (code) {
                        if (missionState.actionDelayFrames > 0) {
                            missionState.pendingOps.push({framesLeft:missionState.actionDelayFrames, apply:() => missionApplyAction(code)});
                        } else {
                            missionApplyAction(code);
                        }
                        return 2;
                    }
                    return 1;
                }
                if (ch === 0x14B6FFAA) {
                    missionState.pendingSwitchHash = hashParam >>> 0;
                    return 2;
                }
                if (ch === 0x6BAD79F2 && hashParam === 0x98401679 && missionState.pendingSwitchHash) {
                    const target = missionState.pendingSwitchHash;
                    missionState.pendingSwitchHash = 0;
                    missionState.pendingOps.push({framesLeft:1, apply:() => missionApplySwitch(target)});
                    return 2;
                }
                return 1;
            }
        }
        for (const name of ["gameModel", "gameModelHold", "gameModelHeld", "gameSpawnInit", "gameSpawnQueue",
            "gameSpawnCleanup", "gameSpawnRelease", "gameSpawnFree", "gameModelDrop", "gameVehicleOpen", "gameVehicleClose"]) {
            if (!p.equals(api.game.at(name))) continue;
            if (name === "gameSpawnFree") { ++regState.spawnFreeCalls; return 0; }
            gameplayCalls.push(name);
            if (name === "gameModel") args[0].writeU32(42);
            if (name === "gameSpawnQueue") {
                const request = args[1];
                gameplayCalls.push([request.add(1584).readU32(),request.add(1840).readU16(),
                    request.add(1664).readFloat(),request.add(1668).readFloat(),request.add(1672).readFloat(),
                    entity.add(8).readPointer().equals(api.game.at("gameNoop")),args[2].readPointer().isNull()]);
                if (!acceptSpawn) return 0xffffffff;
                acceptSpawn = false;
                const pool = api.classes.EntityPool.open(2), car = api.entities.player().vehicle();
                const copy = car.ptr.add(pool.stride);
                Memory.copy(copy, car.ptr, pool.stride);
                api.view("fwEntity", copy).at("handle").writeU32(car.handle+1);
                pool.slots.add((car.index+1)*4).writeU32(pool.word(car.index));
                return 123;
            }
            return 1;
        }
        if (result === "uint64") {
            const name = ["cashTotal", "cashPickupGroup", "cashSharedGroup", "cashOtherGroups"]
                .find(n => api.game.at(n).equals(p));
            if (!name) throw new Error("Unexpected money getter");
            if (buckmeLiveTree && (name === "cashTotal" || name === "cashOtherGroups")) buckmeSyncOtherSum();
            return invoke(library.getExportByName(name));
        }
        const name = ["CDynamicEntity_SetPosition", "CVehicle_SetPosition", "vehicleExplosionEffects", "inventorySubmit",
                      ...Object.keys(velocityStubs)]
            .find(n => api.game.at(n).equals(p));
        if (!name) throw new Error("Unexpected native");
        const explosion = name === "vehicleExplosionEffects";
        const receiver = library.getExportByName("receiver");
        receiver.writePointer(ptr(0));
        const stub = name === "inventorySubmit" ? "simulated_cash" :
            velocityStubs[name] ?? (explosion ? "simulated_effects" : "simulated_move");
        invoke(library.getExportByName(stub), entity, ...args);
        if (!receiver.readPointer().equals(entity)) throw new Error("Wrong receiver after ABI conversion");
        if (name === "inventorySubmit") {
            if (buckmeLiveTree) {
                const outPtr = args[0], ctxPtr = args[1];
                const tid = ctxPtr.add(24).readU32();
                const creditTid = library.getExportByName("credit_template").readU32();
                if (tid === creditTid && outPtr.readU32() === 44) {
                    const shared = entity.add(16).readPointer();
                    const rootNode = shared.add(112).readPointer();
                    const rn = rootNode.add(16).readU16(), rl = rootNode.add(8).readPointer();
                    for (let i = 0; i < rn && !rl.isNull(); ++i) {
                        const c = rl.add(i * 8).readPointer();
                        const cm = c.add(56).readPointer();
                        if (!cm.isNull() && cm.add(8).readU32() === 0x33D93B8C) {
                            const an = c.add(16).readU16(), al = c.add(8).readPointer();
                            if (an === 1 && !al.isNull()) {
                                const acct = al.readPointer();
                                if (acct.add(16).readU16() === 0 && !acct.add(8).readPointer().isNull()) {
                                    acct.add(16).writeU16(1);
                                    acct.add(18).writeU16(1);
                                }
                            }
                        }
                    }
                }
            }
            return;
        }
        if (velocityStubs[name]) {
            calls.push(name);
            return;
        }
        const e = api.view("fwEntity", entity);
        if (e.get("type") !== (name === "CDynamicEntity_SetPosition" ? 3 : 2))
            throw new Error("Wrong receiver");
        calls.push(name);
        if (explosion) {
            if (lazyDamage) {
                lazyDamage.active.writePointer(lazyDamage.record);
                lazyDamage.frames = 0;
            }
            if (recycleOnDispatch) e.at("handle").writeU32(0xffffffff);
            return;
        }
        const dest = library.getExportByName("destination");
        if (library.getExportByName("flags").readU32() !== 0x010101 ||
            dest.add(12).readFloat() !== 1) throw new Error("Invalid warp arguments");
        const out = e.at("posPacked"), size = api.constants.WM_SECTOR_SIZE;
        for (let i = 0; i < 2; ++i) {
            const n = dest.add(4 * i).readFloat(), sector = Math.trunc(n / size);
            out.add(4 * i).writeFloat(n - sector * size);
            out.add(12 + i * 2).writeS16(sector);
        }
        out.add(8).writeFloat(dest.add(8).readFloat());
    };
}
