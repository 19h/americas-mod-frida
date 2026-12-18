// E-008/009, D-001..015. Entity handles are unsigned even when bit 31 is set.
const classes = {1:"CBuilding", 2:"CVehicle", 3:"CPed", 4:"CObject", 5:"CPortalInst",
    6:"CInteriorInst", 8:"CPtFxSortedEntity", 9:"CLightEntity", 12:"CEntityBatch", 13:"CGrassBatch",
    14:"CVehicleGlassComponentEntity"};
function classInfo(name) {
    const cls = Object.keys(PROFILE.classes).find(k => k.toLowerCase() === String(name).toLowerCase());
    if (!cls) return null;
    const {hash, vtables} = PROFILE.classes[cls];
    return {name:cls, hash, vtables:vtables.map(va => ({
        va:hex(va), address:game.base ? address(game.base.add(va - PE.preferred)) : null
    }))};
}
const scopes = {2:"vehicle", 3:"ped", 4:"object"};
const slotCounts = {ped:77, vehicle:51, object:31, shared:field("EntityTypeComponents", "slotOf")[2]};
const shared = {...enums.eSharedComponentId, ...enums.eSharedComponentIdGap5};
const pedSlots = enums.ePedComponentSlot, vehSlots = enums.VehicleComponentSlot;
function splitHandle(h) {
    h = integer(h);
    return {index: h & 0x1ffff, type: (h >>> 17) & 31, generation: h >>> 22};
}
function typeNumber(t) {
    if (typeof t === "string" && !/^\d+$/.test(t)) {
        const name = t.toLowerCase();
        for (const [id, cls] of Object.entries(classes))
            if ([cls.toLowerCase(), cls.slice(1).toLowerCase()].includes(name)) return +id;
        throw new Error("Unknown entity type " + t);
    }
    return integer(t, 14);
}
function componentId(scope, key) {
    if (!own(slotCounts, scope)) throw new Error("Unknown component scope");
    if (typeof key === "string" && !/^\d+$/.test(key)) {
        const query = key.toLowerCase();
        for (const [id, label] of Object.entries(PROFILE.components[scope])) {
            const full = label.toLowerCase();
            const short = full.replace(/component$/, "").replace(/^(?:cped|cvehicle|cobject|fw|c)(?=.+)/, "");
            if (query === full || query === short || query === full.replace(/component$/, "")) return +id;
        }
        throw new Error("Unknown " + scope + " component " + key);
    }
    return integer(key, slotCounts[scope] - 1);
}
class EntityPool extends View {
    static open(type) {
        type = typeNumber(type);
        const p = pointerAt(root("g_EntityPoolsByType"), type);
        if (p.isNull()) return null;
        return new EntityPool(p, type);
    }
    constructor(p, type) {
        super("fwBasePool", p);
        this.id = type;
        this.slots = this.get("slotWords");
        this.storage = this.get("storage");
        this.capacity = this.get("capacity");
        this.stride = this.get("elemSize");
        this.mask = this.get("usedMask");
        this.ready = !this.slots.isNull() && !this.storage.isNull() && this.capacity > 0 &&
            this.capacity <= 0x20000 && this.mask === 0x1ffff &&
            this.stride >= sizeOf("fwEntityHead") && this.stride <= 0x100000;
    }
    info() {
        return {type:this.id, className:classes[this.id], address:address(this.ptr),
            capacity:this.capacity, used:this.get("usedCount"), stride:this.stride,
            paged:!this.get("pagedBitmap").isNull(), ready:this.ready};
    }
    word(i) { return this.slots.add(4 * i).readU32(); }
    captures(h) {
        const {index, type, generation} = splitHandle(h);
        if (!this.ready || type !== this.id || index >= this.capacity || index === 0x1ffff) return false;
        const word = this.word(index);
        return (word & this.mask) === this.mask && ((word >>> 17) & 1023) === generation;
    }
    resolve(h) {
        if (!this.captures(h)) return null;
        const {index, type} = splitHandle(h);
        const p = this.storage.add(index * this.stride);
        const Class = ({2:CVehicle, 3:CPed, 4:CObject})[type] ?? CEntity;
        const e = new Class(p, this, h);
        return e.sameSlot() ? e : null;
    }
    // Read the occupancy table in one call, then revalidate each selected live slot.
    *handles(start = 0, end = this.capacity) {
        if (!this.ready) return;
        end = Math.min(end, this.capacity);
        if (start >= end) return;
        const words = new Uint32Array(this.slots.add(start * 4).readByteArray((end - start) * 4));
        for (let j = 0; j < words.length; ++j) {
            const word = words[j];
            if ((word & this.mask) === this.mask)
                yield ((start + j) | (this.id << 17) | ((word >>> 17 & 1023) << 22)) >>> 0;
        }
    }
}

class ComponentMap {
    constructor(entity, scope) {
        this.entity = entity;
        this.scope = scope;
        const kind = entity.kind;
        if (scope !== "shared" && scope !== scopes[kind]) throw new Error("Component scope mismatch");
        this.shared = scope === "shared";
        const base = this.shared ? root("g_EntityTypeComponents").add(kind * sizeOf("EntityTypeComponents"))
            : root("g_" + scope[0].toUpperCase() + scope.slice(1) + "ComponentMap");
        this.map = view("EntityTypeComponents", base);
        this.count = this.map.get("numSlots");
        this.indices = this.map.get("indexMap");
        this.pools = this.map.get("pools");
    }
    lookup(key) {
        const id = componentId(this.scope, key);
        if (!this.count || this.count > 256 || this.indices.isNull() || this.pools.isNull()) return null;
        const slot = this.shared ? this.map.get("slotOf", id) : id;
        if (slot === 255 || slot >= this.count) return null;
        const at = this.indices.add((this.entity.index * this.count + slot) * 2);
        const index = at.readU16();
        if (index === 0xffff) return null;
        const ref = view("CompPoolRef", this.pools, slot);
        const base = ref.get("base"), stride = Number(ref.get("stride"));
        if (base.isNull() || !Number.isSafeInteger(stride) || stride <= 0 || stride > 0x1000000) return null;
        const p = base.add(stride * index);
        if (at.readU16() !== index) return null;
        return {scope:this.scope, id, name:PROFILE.components[this.scope][id] ?? null, slot,
                index, stride, address:address(p)};
    }
    list() {
        return sequence(slotCounts[this.scope], id => this.lookup(id)).filter(Boolean);
    }
}

class Archetype extends View {
    constructor(p) { super("fwArchetype", p); }
    summary() {
        return {address:address(this.ptr), id:this.get("modelIndex"), key:this.get("modelKey"),
                storeKind:this.get("storeFlags") & 7, modelType:this.get("flags99") & 7};
    }
    bounds() {
        return {min:vec(this.at("bbMin")), max:vec(this.at("bbMax")), centre:vec(this.at("bsCentre")),
                radius:this.get("bsCentre").get("w"), lod:this.get("bbMin").get("w")};
    }
}

class CEntity extends View {
    constructor(p, pool, h) {
        super("fwEntity", p);
        this.pool = pool;
        this.kind = pool.id;
        this.handle = h;
        this.index = splitHandle(h).index;
    }
    sameSlot() {
        return this.get("type") === this.kind && this.get("handle") === this.handle;
    }
    alive() {
        return this.sameSlot() && this.pool.captures(this.handle) &&
            pointerAt(root("g_EntityPoolsByType"), this.kind).equals(this.pool.ptr) &&
            this.pool.get("storage").equals(this.pool.storage) &&
            this.pool.get("slotWords").equals(this.pool.slots);
    }
    get className() { return classes[this.kind] ?? "fwEntity"; }
    get position() { return position(this.at("posPacked")); }
    get heading() { return heading(vec(this.at("forward"))); }
    get model() {
        const p = this.get("archetype");
        return p.isNull() ? null : new Archetype(p);
    }
    transform() {
        return {position:this.position, right:vec(this.at("right")), forward:vec(this.at("forward")),
                up:vec(this.at("up")), heading:this.heading};
    }
    component(scope, key) { return new ComponentMap(this, scope).lookup(key); }
    components() {
        const maps = ["shared"];
        if (scopes[this.kind]) maps.push(scopes[this.kind]);
        return maps.flatMap(scope => new ComponentMap(this, scope).list());
    }
    componentView(scope, key, type) {
        const c = this.component(scope, key);
        if (!c || sizeOf(type) > c.stride) return null;
        return view(type, ptr(c.address));
    }
    proofs() {
        const [id, permOff, frameOff, bit] = PROFILE.commands.combat.proof;
        const mask = (1 << bit) >>> 0;
        const c = this.component("shared", id);
        if (!c || c.stride < frameOff + 4) return {flags:0, frameFlags:0, invincible:false};
        const p = ptr(c.address), flags = p.add(permOff).readU32(), frameFlags = p.add(frameOff).readU32();
        return {flags, frameFlags, invincible:((flags | frameFlags) & mask) !== 0};
    }
    health() {
        const c = this.component("shared", shared.COMP_HEALTH);
        if (!c || c.stride < O.healthBlock + 8) return null;
        const block = view("HealthBlock", ptr(c.address).add(O.healthBlock).readPointer());
        return block && {current:block.get("health"), max:block.get("maxHealth")};
    }
    physics() {
        const inst = this.follow("physInst", "phInst");
        if (!inst || !inst.get("userEntity").equals(this.ptr)) return null;
        const a = inst.follow("archetype", "phArchetype");
        const bound = a?.follow("bound", "phBound");
        return {address:address(inst.ptr), handle:inst.get("levelHandle"),
            position:position(inst.at("matrix", 3)), flags:inst.get("typeFlags"),
            include:inst.get("includeFlags"), cgOffset:bound?.array("cgOffset") ?? null};
    }
    summary() {
        return {handle:this.handle, address:address(this.ptr), className:this.className, type:this.kind,
                position:this.position, heading:this.heading, model:attempt(() => this.model?.summary() ?? null)};
    }
    details() {
        const vtable = address(this.get("vtbl"));
        return {...this.summary(), ...this.transform(), vtable,
            knownVtable:classInfo(this.className)?.vtables.some(v => v.address === vtable) ?? false,
            classIdCandidate:hex(this.get("classId")), flags:this.get("flags34"), sceneNode:this.get("sceneNode"),
            bounds:attempt(() => this.model?.bounds() ?? null), health:attempt(() => this.health()),
            physics:attempt(() => this.physics())};
    }
}
class CObject extends CEntity {}
function attribute(pool) {
    return pool && {current:pool.get("cur"), max:pool.get("max"), baseMax:pool.get("base_max"),
                    cap:pool.get("cap"), segments:pool.get("seg_count")};
}
class CPed extends CEntity {
    health() {
        const damage = this.componentView("shared", shared.COMP_DAMAGE, "CDamageComponentHead");
        const handler = damage?.follow("health", "HealthObject");
        if (!handler) return null;
        const hp = attribute(handler.follow("pool", "AttrPool"));
        return hp && {...hp, state:handler.get("state")};
    }
    stamina() {
        const c = this.componentView("ped", pedSlots.PEDC_STAMINA, "CPedStaminaComponent");
        return c && {...attribute(c.get("pool")), spent:c.get("spent_total"),
                     lastUpdateMs:c.get("last_update_ms")};
    }
    wanted() {
        const c = this.componentView("ped", pedSlots.PEDC_WANTED, "CPedWantedComponent");
        return c && c.snapshot(["points", "level", "flags", "difficulty", "crime_chain_id"]);
    }
    vehicle(strict = false) {
        const c = this.componentView("ped", pedSlots.PEDC_TRANSPORTUSER, "CPedTransportUserComponent");
        if (!c || !(c.get("flags") & 0x20)) return null;
        const vehicle = entities.fromPointer(c.get("vehicle"), 2);
        if (strict && !vehicle) throw new Error("Seated vehicle could not be resolved");
        return vehicle;
    }
    details() {
        return {...super.details(), stamina:attempt(() => this.stamina()), wanted:attempt(() => this.wanted()),
                vehicle:attempt(() => this.vehicle()?.handle ?? null),
                playerComponent:attempt(() => this.component("ped", pedSlots.PEDC_PLAYER))};
    }
}
class CVehicle extends CEntity {
    health() {
        const c = this.componentView("shared", shared.COMP_DAMAGE, "CDamageComponentVeh");
        if (!c) return null;
        const damageFraction = c.get("damageFraction");
        return {current:(1 - damageFraction) * K.VEHICLE_MAX_HEALTH, max:K.VEHICLE_MAX_HEALTH, damageFraction};
    }
    seats() {
        const c = this.component("shared", shared.COMP_TRANSPORT);
        if (!c || c.stride < O.seats + sizeOf("TransportSeats")) return null;
        const seats = view("TransportSeats", ptr(c.address).add(O.seats));
        const occupants = [];
        seats.array("pedHandle").forEach((h, seat) => {
            if (splitHandle(h).type === 3 && entities.resolve(h)) occupants.push({seat, handle:h});
        });
        return {driverSeat:seats.get("driverSeat"), occupants};
    }
    engine() {
        const e = this.componentView("vehicle", vehSlots.VEHC_ENGINE, "CVehicleEngineComponent");
        if (!e) return null;
        const result = e.snapshot(["flags", "valueA4", "valueA8", "countC4", "countEC"]);
        const records = e.get("arrayF0");
        if (result.countEC <= 16 && !records.isNull()) {
            result.engines = sequence(result.countEC, i => {
                const r = view("EngineSimRec", records, i).snapshot();
                return {...r, rpm:r.omega * 60 / (2 * Math.PI)};
            });
        }
        return result;
    }
    handling() {
        const c = this.componentView("vehicle", vehSlots.VEHC_HANDLINGDATA, "CVehicleHandlingDataComponent");
        if (!c) return null;
        const count = c.get("groupCount"), objects = c.get("objects"), groups = c.get("groups");
        if (count > 128 || (count & (count - 1)) || objects.isNull() || groups.isNull()) return null;
        const result = [];
        for (let i = 0; i < count; ++i) {
            const g = view("HandlingMapGroup", groups, i);
            for (let j = 0; j < 16; ++j) {
                if (g.get("ctrl", j) < 0) continue;
                const entry = g.get("slot", j), key = entry.get("typeHash"), index = entry.get("index");
                if (index >= count * 16) continue;
                const p = pointerAt(objects, index);
                if (p.isNull()) continue;
                const label = Object.keys(K).find(k => k.startsWith("HANDLING_T_") && K[k] === key);
                const type = ({BODY:"HandlingBody", DAMAGE:"HandlingDamage", PETROL:"HandlingPetrol"})[label?.slice(11)];
                const values = type ? view(type, p).snapshot() : {};
                if (key === K.HANDLING_T_DRIVE || key === K.HANDLING_T_SUSPENSION) {
                    const offsets = key === K.HANDLING_T_DRIVE ? enums.HandlingDriveOff : enums.HandlingSuspensionOff;
                    for (const [name, offset] of Object.entries(offsets))
                        if (name.includes("_f")) values[name.split("_")[1]] = p.add(offset).readFloat();
                }
                result.push({typeHash:hex(key), name:label ?? null, address:address(p), values});
            }
        }
        return result;
    }
    motion() {
        const inst = this.follow("physInst", "phInst");
        if (!inst || !inst.get("userEntity").equals(this.ptr) || !inst.get("kinematic").isNull()) return null;
        const p = inst.get("collider");
        if (p.isNull()) return null;
        const velocity = vec(p.add(K.Velocity));
        return validPoint(velocity) ? {velocity, speedMps:length(velocity), speedKph:length(velocity)*3.6} : null;
    }
    get vehicleKind() { return view("CVehicleShell", this.ptr).get("vehicleKind"); }
    get isBoat() {
        const t = enums.fnd_VehicleType;
        return [t.FND_VT_BOAT, t.FND_VT_CANOE].includes(this.vehicleKind);
    }
    summary() {
        const vehicleKind = this.vehicleKind;
        const base = super.summary();
        const modelName = base.model?.key ? vehicleModelName(base.model.key) : null;
        return {...base, modelName, vehicleKind, vehicleClass:vehicleTypeName(vehicleKind)};
    }
    details() {
        return {...super.details(),
                seats:attempt(() => this.seats()), engine:attempt(() => this.engine()), motion:attempt(() => this.motion())};
    }
}

class EntitySystem {
    pools() {
        return sequence(15, i => attempt(() => EntityPool.open(i)?.info())).filter(Boolean);
    }
    resolve(handle) {
        const h = integer(handle), {type} = splitHandle(h);
        return type >= 15 ? null : attempt(() => EntityPool.open(type)?.resolve(h) ?? null);
    }
    fromPointer(p, type) {
        if (p.isNull()) return null;
        const head = view("fwEntity", p);
        if (head.get("type") !== type) return null;
        const e = this.resolve(head.get("handle"));
        return e && e.ptr.equals(p) ? e : null;
    }
    player() { return attempt(() => this.fromPointer(globalPtr("g_LocalPlayerPed"), 3)); }
    read(e, fn = obj => obj.details()) {
        if (!e) return null;
        return attempt(() => {
            if (!e.alive()) return null;
            const result = fn(e);
            return e.alive() ? result : null;
        });
    }
    // The registered ped can disappear between death and respawn. Resolve it
    // anew for each page. The camera is only a fallback for distance queries.
    listOrigin(origin, radius) {
        if (radius != null && (!Number.isFinite(radius) || radius < 0))
            throw new RangeError("Expected a finite nonnegative radius");
        if (origin != null) {
            if (!validPoint(origin)) throw new TypeError("Invalid origin");
            return {origin:{x:origin.x, y:origin.y, z:origin.z}, originSource:"explicit"};
        }
        if (radius == null) return {origin:null, originSource:null};
        const player = this.read(this.player(), e => e.position);
        if (validPoint(player)) return {origin:player, originSource:"player"};
        const frame = attempt(() => camera.frame());
        if (validPoint(frame?.position) && validPoint(frame.forward) && length(frame.forward) > 0)
            return {origin:frame.position, originSource:"camera"};
        throw new Error("Player and camera unavailable. Pass {origin:{x,y,z}} or use listEntities() without a radius");
    }
    // Cursor = [index in requested type list, first unconsumed pool slot].
    list(options = {}) {
        const {types = [3, 2, 4], cursor = [0, 0], radius, model, component, className} = options;
        if (component && component.scope && component.scope !== "shared" && !own(slotCounts, component.scope))
            throw new Error("Unknown component scope");
        const kinds = [...new Set(types.map(typeNumber))];
        const limit = integer(options.limit ?? 100, 1000, 1);
        let budget = integer(options.budget ?? 8192, 131072, 1);
        let t = integer(cursor[0], kinds.length), start = integer(cursor[1], 0x20000);
        const {origin, originSource} = this.listOrigin(options.origin, radius);
        const items = [], unavailable = [];
        let scanned = 0, skipped = 0;
        const page = next => ({items, next, scanned, skipped, unavailable, origin, originSource});
        for (; t < kinds.length; ++t, start = 0) {
            const kind = kinds[t];
            if (component?.scope && component.scope !== "shared" && component.scope !== scopes[kind]) continue;
            if (className && !(classes[kind] ?? "fwEntity").toLowerCase().includes(className.toLowerCase())) continue;
            const pool = attempt(() => EntityPool.open(kind));
            if (!pool?.ready) { unavailable.push(kind); continue; }
            const end = Math.min(start + budget, pool.capacity);
            if (start >= pool.capacity) continue;
            const handles = attempt(() => [...pool.handles(start, end)]);
            if (!handles) { unavailable.push(kind); continue; }
            for (const h of handles) {
                const e = attempt(() => pool.resolve(h));
                if (!e) { ++skipped; continue; }
                const row = this.read(e, obj => {
                    if (options.boatsOnly && !obj.isBoat) return null;
                    const a = origin && relative(obj.position, origin, options.heading ?? 0);
                    if (a && (!Number.isFinite(a.distance) || (radius != null && a.distance > radius))) return null;
                    if (component && !obj.component(component.scope ?? "shared", component.id)) return null;
                    const item = obj.summary();
                    if (model != null && item.model?.id !== model && item.model?.key !== String(model).toLowerCase() &&
                        item.modelName?.toLowerCase() !== String(model).toLowerCase()) return null;
                    return {...item, ...a};
                });
                if (row) items.push(row);
                if (items.length === limit) {
                    scanned += e.index + 1 - start;
                    return page([t, e.index + 1]);
                }
            }
            scanned += end - start;
            budget -= end - start;
            if (end < pool.capacity) return page([t, end]);
        }
        return page(null);
    }
}
const entities = new EntitySystem();
