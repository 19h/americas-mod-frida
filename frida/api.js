// Column order matches build.py. Decode large tables only on the first query.
const columns = {
    findings:"id title line", hashes:"name hash category confidence", tasks:"seq hash label entry target deps access",
    natives:"name methodHash typeHash impl confidence registrar signature a5 a6",
    types:"name hash stub size align members base status", members:"stub offset hash name kind index",
    names:"name va confidence evidence", actions:"index name hash", symbols:"name va", layouts:"name size source",
    components:"scope id name", enums:"enum name value"
};
const tables = Object.create(null);
function table(name) {
    if (!own(columns, name)) throw new Error("Unknown catalogue " + name);
    if (!own(tables, name)) {
        switch (name) {
        case "actions": tables[name] = PROFILE.actions.map(([h, s], i) => [i, s, hex(h)]); break;
        case "names": tables[name] = PROFILE.names; break;
        case "symbols": tables[name] = Object.entries(symbols).map(([k, v]) => [k, hex(v)]); break;
        case "layouts": tables[name] = Object.entries(layouts).map(([k, v]) => [k, v.size, v.source]); break;
        case "components": tables[name] = Object.entries(PROFILE.components).flatMap(([scope, xs]) =>
            sequence(slotCounts[scope], id => [scope, id, xs[id] ?? ""])); break;
        case "enums": tables[name] = Object.entries(enums).flatMap(([group, values]) =>
            Object.entries(values).map(([k, v]) => [group, k, v])); break;
        default: tables[name] = JSON.parse(DATA[name]); break;
        }
    }
    return tables[name];
}
function search(name, query = "", limit = 30, offset = 0) {
    const rows = table(name), keys = columns[name].split(" ");
    const needle = String(query).toLowerCase().replace(/^0x/, "");
    const items = [];
    let i = integer(offset);
    limit = integer(limit, 512, 1);
    while (i < rows.length && items.length < limit) {
        const row = rows[i++];
        if (!needle || row.some(cell => String(cell).toLowerCase().includes(needle)))
            items.push(Object.fromEntries(keys.map((k, j) => [k, row[j]])));
    }
    return {items, next:i < rows.length ? i : null};
}
function reflectedType(key, start = 0, limit = 100) {
    const name = String(key).replace(/::/g, "__"), bare = name.toLowerCase().replace(/^0x/, "");
    const h = typeof key === "number" ? integer(key).toString(16).padStart(8, "0")
        : /^[a-f0-9]{8}$/i.test(bare) ? bare : hash(name, "parser").toString(16).padStart(8, "0");
    const rows = table("types").filter(r => r[2] === bare || r[1] === h || (name && r[0] === name));
    return rows.slice(0, 16).map(([type, hash, stub, size, align, members, base, status]) => {
        const fields = table("members").filter(r => r[0] === stub);
        return {name:type, hash, stub, size:+size, align:+align, members:+members, base, status,
            fields:page(fields.length, start, limit, i => {
                const [, offset, hash, name, kind, index] = fields[i];
                return {index:+index, offset:+offset, hash, name, kind:+kind};
            })};
    });
}

const snapshots = {
    app, timers, clock, weather, physics, focus, waypoint, render, routes,
    camera:() => camera.frame(), viewport:() => camera.viewport(),
    player:() => entities.read(entities.player()),
    vehicle:() => entities.read(entities.player()?.vehicle()),
    pools:() => entities.pools(), modules:() => streaming.modules(), pad:() => controls.pad(),
    playerState:relationshipSnapshot, mission:missionSnapshot
};
function snapshot(parts = ["app", "player", "vehicle", "camera", "clock", "weather"]) {
    if (!Array.isArray(parts) || parts.length > 20) throw new Error("Expected an array of snapshot names");
    const startFrame = root("ADDR_FRAME_ID").readU32(), data = {};
    for (const part of new Set(parts)) {
        if (!own(snapshots, part)) throw new Error("Unknown snapshot " + part);
        data[part] = attempt(snapshots[part]);
    }
    const endFrame = root("ADDR_FRAME_ID").readU32();
    return {startFrame, endFrame, crossedFrame:startFrame !== endFrame, data};
}
// B-202, Q-008: service one job after the graph has joined. Never hold the
// game thread while waiting for RPC.
let frameListener = null;
let frameReads = false;
const pending = new Set();
function ensureFrameListener() {
    if (frameListener) return true;
    const target = resolveFrameTarget();
    frameListener = Interceptor.attach(target, {
        onLeave() {
            gameplayTick();
            const job = pending.values().next().value;
            if (!job) return;
            pending.delete(job);
            clearTimeout(job.timer);
            try { job.resolve(job.read()); }
            catch (e) { job.reject(e); }
        }
    });
    return true;
}
// A command needs the listener, but must never change how a subsequent read
// returns its result. Only an explicit startFrames() opts reads into the queue.
function startFrames() {
    ensureFrameListener();
    frameReads = true;
    return true;
}
function afterFrame(read) {
    return frameReads ? enqueueFrame(read) : read();
}
function enqueueFrame(read) {
    ensureFrameListener();
    if (pending.size >= 16) throw new Error("Frame queue full");
    return new Promise((resolve, reject) => {
        const job = {read, resolve, reject};
        job.timer = setTimeout(() => {
            pending.delete(job);
            reject(new Error("Timed out waiting for an app frame"));
        }, 5000);
        pending.add(job);
    });
}
function stopFrames() {
    resetGameplay();
    frameReads = false;
    // Abandon unscheduled vehicle work too. A later listener starts fresh.
    vehicleLane = null;
    frameListener?.detach();
    frameListener = null;
    for (const job of pending) {
        clearTimeout(job.timer);
        job.reject(new Error("Frame listener stopped"));
    }
    pending.clear();
}
const watches = new Map();
let watchId = 0;
function unwatch(id) {
    const token = watches.get(id);
    if (token === undefined) return false;
    clearInterval(token);
    watches.delete(id);
    return true;
}
function stop() { autopilotStop(); shopUnlocks(false); buckmeUncap(false); cancelCashPickup(); for (const id of watches.keys()) unwatch(id); stopFrames(); }
function watch(parts = ["player", "vehicle"], intervalMs = 500, changesOnly = true) {
    if (watches.size >= 8) throw new Error("At most eight active watches");
    intervalMs = integer(intervalMs, 60000, 50);
    const id = ++watchId;
    let previous = null;
    let busy = false;
    const publish = async () => {
        if (busy) return;
        busy = true;
        try {
            const sample = await afterFrame(() => snapshot(parts));
            if (!watches.has(id)) return;
            const encoded = changesOnly ? JSON.stringify(sample.data) : null;
            if (!changesOnly || previous !== encoded) send({kind:"scarlett.snapshot", id, ...sample});
            previous = encoded;
        } catch (e) {
            if (unwatch(id)) send({kind:"scarlett.error", id, message:e.message});
        } finally { busy = false; }
    };
    watches.set(id, setInterval(publish, intervalMs));
    publish();
    return id;
}
// Vehicle loops can submit a whole entity page synchronously. Keep only the
// current request in the frame queue so the timeout starts when it is due.
let vehicleLane = null;
const vehicleLimit = 1000; // same upper bound as one entity page
async function drainVehicles(lane) {
    try {
        while (lane.length) {
            if (vehicleLane !== lane) throw new Error("Frame listener stopped");
            const job = lane[0];
            const outcome = await enqueueFrame(() => {
                try { return {value:runCommand(job.fn, [job.handle])}; }
                catch (error) { return {error}; }
            });
            if (outcome.error) job.reject(outcome.error);
            else job.resolve(await outcome.value);
            lane.shift();
        }
    } catch (e) {
        // A scheduler failure (including stop/bind) ends the entire backlog.
        for (const job of lane) job.reject(e);
    } finally {
        if (vehicleLane === lane) vehicleLane = null;
    }
}
function enqueueVehicle(fn, handle) {
    handle = integer(handle);
    if (vehicleLane?.length >= vehicleLimit) throw new Error("Vehicle backlog full");
    const lane = vehicleLane ??= [];
    return new Promise((resolve, reject) => {
        lane.push({fn, handle, resolve, reject});
        if (lane.length === 1) drainVehicles(lane);
    });
}
function blowUpVehicles(values) {
    if (!Array.isArray(values)) throw new TypeError("Pass an array of vehicle handles or vehicle rows");
    if (values.length > vehicleLimit) throw new RangeError("Pass at most one page of vehicles");
    const handles = Array.from(values, item => integer(item?.handle ?? item));
    if (handles.length + (vehicleLane?.length ?? 0) > vehicleLimit) throw new Error("Vehicle backlog full");
    return Promise.all(handles.map(handle => enqueueVehicle(blowUpVehicle, handle).catch(e =>
        ({handle, error:e.message})))).then(items => ({
            total:items.length, effectsRequested:items.filter(i => i.effectsRequested).length,
            matchingExplosions:items.filter(i => i.matchingExplosion).length,
            zeroHealth:items.filter(i => i.health?.current === 0).length,
            failed:items.filter(i => i.error).length, items
        }));
}
const commands = {teleport, teleportToEntity, blowUpVehicle, blowUpBoat, blowUpVehicles,
                  setWantedLevel, clearWanted, neverWanted, lockWantedLevel, spawnVehicle,
                  repairActiveVehicle, repairVehicle,
                  vehicleOwnershipStatus, setVehicleStolen,
                  registerActiveVehicle, registerVehicle, vehicleRegistrationStatus, listRegisteredVehicles,
                  relationshipStatus, setRelationship, setRelationshipMeter, setRelationshipMode,
                  setRelationshipBounds, resetRelationshipBounds, setRelationshipCharacterMeter,
                  setRelationshipLocked, setRelationshipBroken, setRelationshipFlags, applyRelationshipDelta,
                  temperamentStatus, setTemperament,
                  openDoor, closeDoor, openAllDoors, doorsAlwaysOpen, openVehicleDoors, closeVehicleDoors,
                  setHealth, heal, invincible, vehicleInvincible, infiniteStamina, refillStamina,
                  infiniteFocus, refillFocus,
                  disableDetection, reloadAmmo, setAmmo, setClipAmmo, setReserveAmmo,
                  ammoFreeze, infiniteClip, infiniteAmmo,
                  autopilotStart, autopilotConfig, autopilotSense, setWaypoint, clearWaypoint,
                  saveGame, loadGame, quickSave, quickLoad,
                  money, setMoney, addCash, bankStatus, openBankAccount, addBankCash, setBankCash,
                  buckmeStatus, setBuckMeCash, addBuckMeCash, openBuckMeAccount, buckmeUncap,
                  missionMarkers, missionStatus, activeMissions, listMissions,
                  completeMissionMilestone, skipMissionStage, completeMission,
                  restartMissionStage, restartMission, quitMission,
                  switchMission, startMission, teleportToMissionMarker, teleportToMissionTarget,
                  setNextCashPickup, shopUnlocks};
// Same page shape in the REPL, in scripts and over RPC. The JS-only "now"
// namespace stays synchronous even when frame sampling was explicitly enabled.
const now = Object.freeze({
    listEntities:options => entities.list(options),
    listEntitiesInRange:(radius = 100, options = {}) => entities.list({...options, radius}),
    nearbyVehicles:(radius = 150, options = {}) => {
        const result = entities.list({...options, types:["vehicle"], radius});
        result.items.sort((a, b) => a.distance - b.distance);
        return result;
    },
    findByClassName:(className, options = {}) => entities.list({types:Object.keys(classes), ...options, className}),
    findByExactClassName:(name, options = {}) => entities.list({...options, types:[typeNumber(name)]}),
    listPlayers:(options = {}) => entities.list({...options, types:["ped"],
        component:{scope:"ped", id:pedSlots.PEDC_PLAYER}}),
});
const rpcApi = {
    ...commands,
    autopilotStop, autopilotStatus, gpsRoute, vehicleControls,
    wanted:() => wanted(entities.player()), detectionStatus, focusStatus, getHealth, ammo:getAmmo, getAmmo,
    listDoors, listVehicleModels, saveStatus, listSaves,
    help:() => ({methods:Object.keys(rpcApi), commands:Object.keys(commands), snapshots:Object.keys(snapshots), catalogues:columns}),
    bind:base => { stop(); return game.bind(base); },
    status:() => ({...game.status(), frames:!!frameListener, frameReads, pending:pending.size,
        vehiclesPending:vehicleLane?.length ?? 0, watches:watches.size, wantedLock, heldDoors, gameplayError,
        autopilotActive:autopilotActive(), autopilotState:autopilotStateName(), autopilotNativeHook:!!apListener,
        ...combatStatus()}),
    startFrames, stopFrames, cashPickupStatus, cancelCashPickup, shopItem,
    hash, splitHandle, search, reflectedType, layout, classInfo,
    symbol:name => ({address:address(root(name)), va:hex(symbols[name])}),
    ...snapshots, run:snapshot, snapshot, watch, unwatch, stop,
    viewport:matrices => camera.viewport(matrices), project:(p, dims) => camera.project(p, dims),
    findEntityById:h => entities.read(entities.resolve(h)),
    ...now,
    components:h => entities.read(entities.resolve(h), e => e.components()),
    resolveComponentNameToId:componentId,
    getEntityComponentData:(h, scope, id, type, fields) => entities.read(entities.resolve(h), e => {
        const c = e.component(scope, id);
        if (!c || !type) return c;
        if (sizeOf(type) > c.stride) throw new Error("Layout exceeds component stride");
        return {...c, data:view(type, ptr(c.address)).snapshot(fields)};
    }),
    health:h => entities.read(h == null ? entities.player() : entities.resolve(h),
                              e => { const hp = e.health(); return hp && {...hp, invincible:e.proofs().invincible}; }),
    handling:h => entities.read(h == null ? entities.player()?.vehicle() : entities.resolve(h),
                               e => e instanceof CVehicle ? e.handling() : null),
    relationships:h => entities.read(entities.resolve(h), e => {
        const edges = [];
        if (e instanceof CPed) {
            const v = e.vehicle();
            if (v) edges.push({relation:"vehicle", ...v.summary()});
        } else if (e instanceof CVehicle) {
            for (const {seat, handle} of e.seats()?.occupants ?? [])
                edges.push({relation:"occupant", seat, ...entities.read(entities.resolve(handle), p => p.summary())});
        }
        return {entity:e.summary(), edges};
    }),
    action:key => controls.action(key), actions:keys => {
        if (!Array.isArray(keys) || keys.length > 128) throw new Error("Expected up to 128 action names or indices");
        return keys.map(k => attempt(() => controls.action(k)));
    },
    pad:i => controls.pad(i), body, timecycle, roadNode, garages, storedVehicles, threads, events, descriptor,
    blips, models, model:id => AssetStore.archetypes().model(integer(id, K.STR_LOCAL_INVALID)),
    stats, maps, mapData:slot => new AssetStore(root("mapStore")).map(slot, true),
    mapDefinitions:(slot, start, limit) => new AssetStore(root("mapStore")).definitions(slot, start, limit),
    shard:(id, start, limit) => streaming.shard(id, start, limit), asset:h => streaming.asset(h)
};
const api = {};
const immediate = new Set(["help", "bind", "status", "hash", "splitHandle", "search", "reflectedType",
    "layout", "symbol", "classInfo", "resolveComponentNameToId", "watch", "unwatch", "stop", "startFrames", "stopFrames",
    "autopilotStop", "autopilotStatus"]);
for (const [name, fn] of Object.entries(rpcApi)) {
    api[name] = (...args) => {
        if (fn === autopilotStop) return fn(...args);
        if ([autopilotStart, autopilotConfig, autopilotSense, setWaypoint, clearWaypoint].includes(fn))
            return fn(...args);
        if (fn === shopUnlocks || fn === shopItem || fn === buckmeUncap) return fn(...args);
        if (fn === setNextCashPickup || fn === cashPickupStatus || fn === cancelCashPickup) return fn(...args);
        if (fn === blowUpVehicles) return fn(...args);
        if ([saveGame, loadGame, quickSave, quickLoad].includes(fn)) return fn(...args);
        if ([missionMarkers, missionStatus, activeMissions, listMissions,
             completeMissionMilestone, skipMissionStage, completeMission,
             restartMissionStage, restartMission, quitMission,
             switchMission, startMission].includes(fn)) return fn(...args);
        if (fn === blowUpVehicle || fn === blowUpBoat) return enqueueVehicle(fn, args[0]);
        if (own(commands, name)) return enqueueFrame(() => runCommand(fn, args));
        const read = () => attempt(() => fn(...args));
        return immediate.has(name) ? read() : afterFrame(read);
    };
}
// Frida appends the optional binary payload (null for ordinary JSON calls).
for (const [name, fn] of Object.entries(api)) {
    rpc.exports[name] = (...args) => {
        if (args[args.length - 1] === null) args.pop();
        return fn(...args);
    };
}
// The CLI renders synchronous results itself. Print delayed results when they
// settle, while returning the original Promise so a caller can chain or await it.
const cmdBase = Object.fromEntries(Object.entries(api).map(([name, fn]) => [
    name, (...args) => {
        const result = fn(...args);
        if (result && typeof result.then === "function") {
            result.then(value => {
                if (value !== undefined) console.log(JSON.stringify(value, null, 2));
            }).catch(e => console.error("[scarlett." + name + "] " + e.message));
        }
        return result;
    }
]));
const makeAutopilotNamespace = target => Object.freeze({
    start: (...args) => target.autopilotStart(...args),
    stop: (...args) => target.autopilotStop(...args),
    status: () => target.autopilotStatus(),
    config: (...args) => target.autopilotConfig(...args),
    sense: (...args) => target.autopilotSense(...args),
    gpsRoute: (...args) => target.gpsRoute(...args),
    controls: (...args) => target.vehicleControls(...args),
    setWaypoint: (...args) => target.setWaypoint(...args),
    clearWaypoint: () => target.clearWaypoint()
});
const autopilotApi = makeAutopilotNamespace(api);
const makeRelationshipNamespace = target => Object.freeze({
    status: () => target.relationshipStatus(),
    set: (...args) => target.setRelationship(...args),
    setMeter: (...args) => target.setRelationshipMeter(...args),
    setMode: (...args) => target.setRelationshipMode(...args),
    setBounds: (...args) => target.setRelationshipBounds(...args),
    resetBounds: () => target.resetRelationshipBounds(),
    setCharacterMeter: (...args) => target.setRelationshipCharacterMeter(...args),
    setLocked: (...args) => target.setRelationshipLocked(...args),
    setBroken: (...args) => target.setRelationshipBroken(...args),
    setFlags: (...args) => target.setRelationshipFlags(...args),
    applyDelta: (...args) => target.applyRelationshipDelta(...args),
    temperament: (...args) => target.temperamentStatus(...args),
    setTemperament: (...args) => target.setTemperament(...args)
});
const relationshipApi = makeRelationshipNamespace(api);
const makeBuckMeNamespace = target => Object.freeze({
    status: () => target.buckmeStatus(),
    setCash: (...args) => target.setBuckMeCash(...args),
    addCash: (...args) => target.addBuckMeCash(...args),
    openAccount: () => target.openBuckMeAccount(),
    uncap: (...args) => target.buckmeUncap(...args)
});
const buckmeApi = makeBuckMeNamespace(api);
const makeMissionNamespace = target => Object.freeze({
    status: () => target.missionStatus(),
    active: () => target.activeMissions(),
    markers: (...args) => target.missionMarkers(...args),
    list: (...args) => target.listMissions(...args),
    switch: (...args) => target.switchMission(...args),
    start: (...args) => target.startMission(...args),
    completeMilestone: (...args) => target.completeMissionMilestone(...args),
    skipStage: (...args) => target.skipMissionStage(...args),
    complete: (...args) => target.completeMission(...args),
    restartStage: (...args) => target.restartMissionStage(...args),
    restart: (...args) => target.restartMission(...args),
    quit: (...args) => target.quitMission(...args),
    teleport: (...args) => target.teleportToMissionMarker(...args),
    teleportToMarker: (...args) => target.teleportToMissionMarker(...args)
});
const missionApi = makeMissionNamespace(api);
const cmd = Object.freeze({...cmdBase, autopilot:makeAutopilotNamespace(cmdBase), relationship:makeRelationshipNamespace(cmdBase), buckme:makeBuckMeNamespace(cmdBase), mission:makeMissionNamespace(cmdBase)});
globalThis.scarlett = Object.freeze({...api, autopilot:autopilotApi, relationship:relationshipApi, buckme:buckmeApi, mission:missionApi, cmd, now, game, entities, controls, streaming,
    renderedCamera:camera, view, enums, constants:K, classes:{View, EntityPool, ComponentMap, CEntity,
        CPed, CVehicle, CObject, Archetype, EntitySystem, Camera, Streaming, Controls, AssetStore}});
try { game.bind(); }
catch (e) { console.warn("[scarlett] " + e.message); }
