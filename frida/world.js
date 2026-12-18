// World snapshots. Each variable-length table is bounded independently of native counts.
function app() {
    const state = view("fsmMachine", root("g_CApp")).snapshot();
    state.name = Object.keys(enums.CAppState).find(k => enums.CAppState[k] === state.state) ?? null;
    return {...state, frame:root("ADDR_FRAME_ID").readU32(), gamePaused:!!root("ADDR_GAME_PAUSED").readU8(),
            systemPaused:!!root("ADDR_SYSTEM_PAUSED").readU8()};
}
function timers() {
    const timers = {};
    for (const key of Object.keys(symbols)) {
        if (key.startsWith("ADDR_FWTIMER_") && key !== "ADDR_FWTIMER_CACHE")
            timers[key.slice(13)] = view("fwTimerInstance", root(key)).snapshot();
    }
    return {timers, effectiveScale:root("ADDR_TIMESCALE_EFFECTIVE").readFloat(),
            mode:root("ADDR_TIMESCALE_USE_MAX").readU8() ? "max" : "min",
            requesters:view("TimeScaleSlots", root("ADDR_TIMESCALE_SLOTS")).array("slot"),
            lateUpdate:!!root("ADDR_UPDATE_TIMERS_LATE").readU8()};
}
function clock() {
    return {...view("ClockDateTime", root("ADDR_CLOCK_DATETIME")).snapshot(),
        fixed:root("ADDR_CLOCK_MODE").readS32() === 1,
        multiplier:root("ADDR_CLOCK_MULTIPLIER").readFloat(),
        msPerMinute:root("ADDR_CLOCK_MS_PER_MINUTE").readS32(),
        msIntoMinute:root("ADDR_CLOCK_MS_INTO_MINUTE").readS32()};
}
function weather() {
    const b = view("WeatherBlend", root("ADDR_WEATHER_BLEND")).snapshot();
    const count = root("ADDR_WEATHER_COUNTS").readU32(), table = globalPtr("ADDR_WEATHER_TYPES_PTR");
    const name = i => i < count && count <= 4096 && !table.isNull()
        ? hex(view("WeatherType", table, i).get("name_hash")) : null;
    return {...b, previousHash:name(b.prev_type), nextHash:name(b.next_type),
        transition:view("WeatherTransition", root("ADDR_WEATHER_TRANSITION")).snapshot(),
        sun:vec(root("ADDR_SUN_DIRECTION")), moon:vec(root("ADDR_MOON_DIRECTION"))};
}
function timecycle(start = 0, count = 16) {
    start = integer(start, K.TC_NUM_VARS - 1);
    const frame = root("ADDR_TC_FRAME");
    return sequence(integer(count, Math.min(256, K.TC_NUM_VARS - start)), i => frame.add(4 * (start + i)).readFloat());
}
class Camera {
    frame() {
        const p = root("CAM_RENDERED_FRAME_SYM"), stride = sizeOf("vec4");
        const forward = vec(p.add(stride));
        return {position:position(p.add(O.position)), right:vec(p), forward, up:vec(p.add(2 * stride)),
                heading:heading(forward), fov:p.add(O.fov).readFloat(), near:p.add(O.near).readFloat(),
                far:p.add(O.far).readFloat(), cut:p.add(O.cut).readU16()};
    }
    viewport(matrices = false) {
        const p = globalPtr("viewport");
        if (p.isNull()) return null;
        const vp = view("grcViewport", p.add(O.viewport));
        const result = vp.snapshot(["width", "height", "aspect", "nearZ", "farZ", "fovDeg", "reverseNF"]);
        if (matrices) {
            for (const k of ["view", "camWorld", "projMain", "projJittered"])
                result[k] = vp.get(k).array("m");
        }
        return result;
    }
    // Symmetric, unjittered vertical-FOV projection. Returns pixels from the top left.
    project(point, dimensions) {
        const {width, height} = dimensions ?? this.viewport() ?? {};
        if (![width, height].every(x => Number.isFinite(x) && x > 0) || !validPoint(point))
            throw new Error("Provide a world point and positive viewport dimensions");
        const c = this.frame(), v = delta(point, c.position), depth = dot(v, c.forward);
        if (!(depth > 0 && c.fov > 0 && c.fov < 180)) return null;
        const scale = height / (2 * Math.tan(c.fov * Math.PI / 360) * depth);
        const x = width / 2 + dot(v, c.right) * scale, y = height / 2 - dot(v, c.up) * scale;
        return {x, y, depth, inFrame:x >= 0 && x < width && y >= 0 && y < height &&
                depth >= Math.min(c.near, c.far) && depth <= Math.max(c.near, c.far)};
    }
}
const camera = new Camera();
function render() {
    const dl = view("dlDrawListMgr", globalPtr("drawList"));
    const mgr = view("CRenderPhaseMgr", globalPtr("phases"));
    const phases = [];
    if (mgr && mgr.get("count") <= 128 && !mgr.get("phases").isNull()) {
        for (let i = 0; i < mgr.get("count") && i < 128; i++) {
            const item = attempt(() => view("CRenderPhase", pointerAt(mgr.get("phases"), i))
                ?.snapshot(["slot", "id", "disabled", "enabled", "parent"]));
            if (item) phases.push(item);
        }
    }
    return {viewport:camera.viewport(), phases,
            drawList:dl?.snapshot(["seq", "writeIdx", "readIdx", "count"]) ?? null};
}
function physics() {
    const magnitude = root("PH_ADDR_G_GRAVITY_MAG").readFloat(), unit = vec(root("gravityUnit"));
    const level = view("phLevel", globalPtr("PHYS_LEVEL_SYM"));
    return {magnitude, unit, gravity:{x:unit.x*magnitude, y:unit.y*magnitude, z:unit.z*magnitude},
            level:level?.snapshot(["objectCount", "capacity", "maxObjects", "steppedFlag", "slots"]) ?? null};
}
function body(h) {
    h = integer(h);
    const level = view("phLevel", globalPtr("PHYS_LEVEL_SYM")), slot = h & 0xffff;
    if (!level || !h || slot >= level.get("capacity")) return null;
    const record = level.follow("slots", "physics.phLevelSlot", slot);
    if (!record || record.get("generation") !== (h >>> 16)) return null;
    const inst = record.follow("inst", "phInst");
    if (!inst || inst.get("levelHandle") !== h) return null;
    const data = inst.snapshot(["levelHandle", "archetype", "userEntity", "typeFlags", "includeFlags", "instKind"]);
    data.position = position(inst.at("matrix", 3));
    return record.get("inst").equals(inst.ptr) && record.get("generation") === h >>> 16 ? data : null;
}

function waypoint() {
    const slot = view("wmWaypointMgr", root("g_WaypointMgr_maybe")).get("slots", 0);
    const blip = slot.follow("blip", "wmFwuiBlip");
    return {...slot.snapshot(["x", "y", "state", "pendingSet", "entityHandle", "hasEntity"]),
            set:!!blip || !!slot.get("pendingSet"), blip:blip && blipInfo(blip)};
}
function blipInfo(blip) {
    const row = blip.snapshot(["id", "poolIndex", "priority", "baseStyle", "pendingDelete", "displayRange"]);
    const srcPtr = blip.get("source");
    if (!srcPtr.isNull()) {
        const vt = attempt(() => srcPtr.readPointer(), ptr(0));
        if (vt.equals(root("WM_VT_BLIPSRC_COORD"))) {
            const src = view("wmBlipCoordSource", srcPtr);
            row.sourceType = "coord";
            row.position = vec(src.at("position"));
            row.headingDeg = src.get("headingDeg");
        } else if (vt.equals(root("WM_VT_BLIPSRC_OBJREF"))) {
            const entPtr = attempt(() => srcPtr.add(PROFILE.commands.mission.blipExt[2]).readPointer(), ptr(0));
            row.sourceType = "entity";
            if (!entPtr.isNull()) {
                const pos = attempt(() => position(entPtr.add(K.WM_ENT_POS)), null);
                if (validPoint(pos)) row.position = pos;
                row.entityHandle = attempt(() => view("fwEntity", entPtr).get("handle"), null);
            }
        } else if (vt.equals(root("WM_VT_BLIPSRC_AREA"))) {
            const [, , , areaPos, areaRad, areaArc, areaShape] = PROFILE.commands.mission.blipExt;
            const pos = attempt(() => vec(srcPtr.add(areaPos)), null);
            row.sourceType = "area";
            if (validPoint(pos)) row.position = pos;
            row.radius = attempt(() => srcPtr.add(areaRad).readFloat(), null);
            row.arcDeg = attempt(() => srcPtr.add(areaArc).readU16(), null);
            row.shape = attempt(() => srcPtr.add(areaShape).readU8(), null);
        }
    }
    const n = blip.get("styleCount"), styles = blip.get("styleStack");
    if (n <= 32 && n <= blip.get("styleCap") && !styles.isNull())
        row.styles = sequence(n, i => hex(styles.add(i * 4).readU32()));
    return row;
}
function focus() {
    const mgr = view("wmFocusEntityMgr", root("g_FocusEntityMgr"));
    const mode = mgr.get("mode");
    if (mode === 2) return {mode, position:vec(mgr.at("position")), velocity:vec(mgr.at("velocity"))};
    const e = mode === 0 ? entities.player() : mode === 1 ? entities.resolve(mgr.get("entityHandle")) : null;
    return {mode, entity:entities.read(e, x => x.summary())};
}
function routes(index) {
    function route(i) {
        const slot = view("RouteSlot", root("ROUTE_SLOT_BASE"), i);
        const data = slot.snapshot(["owner", "result_flags", "route_id", "path_handle", "result", "point_count", "request_time"]);
        if (index != null && data.owner && data.result === 0)
            data.points = slot.array("points", 0, integer(data.point_count, 128)).map(rec => vec(rec.at("pos")));
        return {index:i, ...data};
    }
    return index == null ? sequence(K.ROUTE_SLOT_COUNT, route) : route(integer(index, K.ROUTE_SLOT_COUNT - 1));
}
function roadNode(id) {
    id = integer(id);
    const region = id & 0xffff, index = id >>> 16;
    const net = view("RoadNetwork", globalPtr("ADDR_g_RoadNetwork"));
    if (!net || region > K.ROAD_REGION_MAX) return null;
    const r = view("RoadRegion", net.get("regions", region));
    if (!r || index >= r.get("node_count")) return null;
    const node = r.follow("nodes", "RoadNode", index);
    if (!node || node.get("self") !== id) return null;
    return node.snapshot();
}
function garages(start = 0, limit = 64) {
    const p = globalPtr("ADDR_GARAGES_DATA"), current = globalPtr("ADDR_GARAGE_PLAYER_INSIDE");
    const count = root("ADDR_GARAGES_COUNT").readU16();
    return page(count, start, limit, i => {
        const g = view("CGarage", p, i);
        return g && {...g.snapshot(), inside:g.ptr.equals(current)};
    });
}
function storedVehicles(start = 0, limit = 64) {
    const a = view("atArrayU32Hdr", root("ADDR_VEH_SNAPSHOT_STORE"));
    const data = a.get("data"), count = a.get("count");
    if (count > a.get("capacity") || count > 65536 || data.isNull()) return null;
    return page(count, start, limit, i => view("CStoredVehicle", pointerAt(data, i))
        ?.snapshot(["id", "mask", "flags8", "modelKey", "modelKey2"]) ?? null);
}
function page(total, start, limit, read) {
    start = integer(start);
    const n = Math.min(integer(limit, 512, 1), Math.max(0, total - start));
    return {total, start, next:start + n < total ? start + n : null,
            items:sequence(n, i => attempt(() => read(start + i)))};
}

class Controls {
    action(key) {
        let id = key;
        if (typeof key === "string" && !/^\d+$/.test(key)) {
            const name = key.toUpperCase();
            id = PROFILE.actions.findIndex(([, n]) => n && (n === name || n === "INPUT_" + name));
        }
        id = integer(id, K.SC_ACTION_COUNT - 1);
        const [nameHash, name] = PROFILE.actions[id];
        const control = view("ControlMgr", root("SC_G_CONTROL"));
        const ref = control.get("handles", id), index = ref.get("id"), gen = ref.get("gen");
        const result = {id, name, hash:hex(nameHash), active:false};
        if (!index || gen !== control.get("curGen")) return result;
        const rec = control.follow("records", "ActionRecord", index);
        if (!rec || !(rec.get("flags") & 2) || rec.get("nameHash") !== nameHash) return result;
        const set = rec.get("values"), n = set.get("count");
        if (n > set.get("cap") || n > 16 || (n && set.get("recs").isNull())) return result;
        const values = sequence(n, i => set.follow("recs", "ActionValueRecord", i)
            .snapshot(["source", "value", "prevSource", "prevValue", "pendingSource", "pendingValue"]));
        if (ref.get("id") !== index || control.get("curGen") !== gen) return result;
        return {...result, active:true, values, ...set.snapshot(["enabled", "mask", "frameStamp", "scale"])};
    }
    pad(i = 0) {
        return view("PadGI", root("ADDR_g_PadGI"), integer(i, 3)).snapshot([
            "connected", "wasConnected", "buttons", "prevButtons", "rawSticks", "rawButtons",
            "leftStickProc", "rightStickProc", "sourceAxes", "sourceL2", "sourceR2"]);
    }
}
const controls = new Controls();

class Streaming {
    modules() {
        const count = root("moduleCount").readU16(), table = globalPtr("g_strStreamingModules");
        if (table.isNull() || count > 1024) return [];
        return sequence(count, i => attempt(() => {
            const m = view("strStreamingModule", pointerAt(table, i));
            return m && {address:address(m.ptr), ...m.snapshot(["moduleIdx", "resourceType", "firstIndex", "capacity"])};
        }));
    }
    shard(id, start = 0, limit = 64) {
        const engine = root("streamEngine"), buffer = engine.add(O.streamBuffer).readU32();
        if (buffer > 1) return null;
        const shard = view("strShard", engine, integer(id, K.STR_NUM_SHARDS - 1));
        const list = shard.get("lists", buffer), n = list.get("count"), data = list.get("items");
        if (n > list.get("cap") || n > 0x100000 || (n && data.isNull())) return null;
        const result = page(n, start, limit, i => {
            const row = view("strInfoEntry", data, i).snapshot();
            row.state = row.prioState >>> 5 & 15;
            return {...row, priority:row.prioState & 31, loaded:row.state === 5, requested:!!(row.flags & 4)};
        });
        return engine.add(O.streamBuffer).readU32() === buffer && list.get("items").equals(data)
            ? {...result, buffer, shard:id} : null;
    }
    asset(handle) {
        handle = integer(handle);
        const slot = handle & K.STR_LOCAL_INVALID, moduleIdx = (handle >>> 22) & 63;
        const m = this.modules()[moduleIdx];
        if (!m || m.moduleIdx !== moduleIdx || slot === K.STR_LOCAL_INVALID || slot >= m.capacity) return null;
        const index = m.firstIndex + slot;
        if (index >= K.STR_INDEX_INVALID) return null;
        return {moduleIdx, resourceType:m.resourceType, slot, index, shard:index % K.STR_NUM_SHARDS,
                row:Math.floor(index / K.STR_NUM_SHARDS)};
    }
}
const streaming = new Streaming();
function threads(start = 0, limit = 64) {
    const data = globalPtr("threads"), count = root("threadCount").readU16();
    return page(count, start, limit, i => {
        if (data.isNull()) return null;
        const t = view("scrThread", pointerAt(data, i));
        return t && {index:i, address:address(t.ptr), ...t.snapshot()};
    });
}
function events(id = 6, start = 0, limit = 32) {
    id = integer(id, 8);
    const p = globalPtr("eventGroup" + id);
    if (p.isNull()) return null;
    // V-007: activeIdx offset = 12 + capacity * (16-byte slot + u16 free index).
    const offset = O["activeIdx" + id], capacity = (offset - 12) / (sizeOf("CEventGroupSlot") + 2);
    const active = p.add(offset), count = active.add(2 * capacity).readS32();
    if (!Number.isInteger(capacity) || count < 0 || count > capacity) return null;
    const slots = p.add(field("CEventGroup32", "slots")[0]);
    return {...page(count, start, limit, i => {
        const index = active.add(2 * i).readU16();
        if (index >= capacity) return null;
        const event = view("CEventGroupSlot", slots, index).follow("ev", "CEvent");
        return event && {index, ...event.snapshot()};
    }), capacity, inferredLayout:id !== 6};
}
function descriptor(key) {
    const h = typeof key === "string" && !/^0x/i.test(key) ? hash(key, "parser") : integer(key);
    const registry = view("parTypeRegistry", globalPtr("g_parTypeRegistry_maybe"));
    if (!registry) return null;
    const n = registry.get("capacity");
    if (!n || n > 0x100000 || (n & (n - 1)) || registry.get("buckets").isNull()) return null;
    for (let i = 0, j = fmix32(h) & (n - 1); i < Math.min(n, 1024); ++i, j = (j + 1) & (n - 1)) {
        const b = registry.follow("buckets", "parRegistryBucket", j);
        if (b.get("desc").isNull()) return null;
        if (b.get("key") === h) {
            const desc = b.follow("desc", "parTypeDescriptor");
            return desc?.get("nameHash") === h ? desc.snapshot() : null;
        }
    }
    return null;
}
