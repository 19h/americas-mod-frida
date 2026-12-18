// Gameplay operations. See command-evidence.md for the verified call paths.
function runCommand(fn, args) {
    if (savePending) throw new Error("Save or load in progress");
    if (!game.status().verified) throw new Error("Game image changed");
    const state = app();
    if (state.state !== enums.CAppState.CAPP_RUNGAME || state.gamePaused || state.systemPaused)
        throw new Error("Resume gameplay before issuing a command");
    const player = entities.player();
    if (!player?.alive()) throw new Error("Local player unavailable");
    return fn(player, ...args);
}

const wineCalls = new Map();
const callAdapters = {
    inventorySubmit:["submit_cash", 4],
    cashTotal:["read_money", 0], cashPickupGroup:["read_money", 0],
    cashSharedGroup:["read_money", 0], cashOtherGroups:["read_money", 0],
    CDynamicEntity_SetPosition:["move_player", 2],
    CVehicle_SetPosition:["move_player", 2],
    vehicleExplosionEffects:["vehicle_effects", 1],
    Comp46_GetVelocity:["read_velocity", 2],
    Comp46_GetAngularVelocity:["read_velocity", 2],
    Comp46_SetVelocities:["set_velocities", 3]
};
function checkedCode(name) {
    const p = root(name), signature = PROFILE.commands.signatures[name];
    if (!signature || !Process.findRangeByAddress(p)?.protection.includes("x") ||
        !signature.every((b, i) => p.add(i).readU8() === b))
        throw new Error("Unexpected or non-executable " + name);
    return p;
}
function commandNative(name) {
    const p = checkedCode(name);
    const [key, count] = callAdapters[name];
    const result = key === "read_money" ? "uint64" : "void";
    if (Process.platform === "windows") {
        const move = key === "move_player";
        const types = move ? ["pointer", "pointer", "uint32", "uint8", "uint8"] : Array(count).fill("pointer");
        const fn = new NativeFunction(p, result, types, {abi:"win64"});
        return move ? (entity, dest) => fn(entity, dest, 1, 1, 1) : fn;
    }
    if (Process.platform !== "linux") throw new Error("Unsupported platform");
    if (!wineCalls.has(key)) {
        const code = Memory.alloc(Process.pageSize);
        code.writeByteArray(PROFILE.commands.wine[key]);
        if (!Memory.protect(code, Process.pageSize, "r-x")) throw new Error("Cannot prepare Wine adapter");
        const types = Array(count + 1).fill("pointer");
        wineCalls.set(key, {code, fn:new NativeFunction(code, result, types)});
    }
    const {fn} = wineCalls.get(key);
    return (...args) => fn(p, ...args);
}

function checkedVtable(e) {
    const vt = e.get("vtbl");
    if (!e.alive() || !classInfo(e.className)?.vtables.some(t => t.address === address(vt)))
        throw new Error("Stale or unrecognized " + e.className);
    return vt;
}

function commandTarget(handle) {
    const e = entities.resolve(integer(handle));
    if (!e?.alive()) throw new Error("Invalid or stale entity handle");
    return e;
}

// The game counts specific paths, not all nodes with the same item hash.
// Use its own getters for totals. Only edit a group with one verified stack.
function moneyInventory(player) {
    const [owner, inventory] = PROFILE.commands.cash.component;
    const entry = player.component("ped", pedSlots.PEDC_INVENTORY);
    if (!entry || entry.stride < inventory + Process.pointerSize)
        throw new Error("Missing ped inventory");
    const component = ptr(entry.address), inv = component.add(inventory).readPointer();
    if (inv.isNull() || !component.add(owner).readPointer().equals(player.ptr) ||
        !player.alive() || !globalPtr("g_LocalPlayerPed").equals(player.ptr))
        throw new Error("Local inventory owner changed");
    return inv;
}
function cashStack(inv, path) {
    const [state, rootOffset] = PROFILE.commands.cash.roots;
    const [children, count, capacity, quantity, parent, metadata, slot, key] = PROFILE.commands.cash.node;
    const container = path.group === "shared" ? inv.add(state).readPointer() : inv;
    if (container.isNull()) return null;
    let node = container.add(rootOffset).readPointer();
    const item = p => {
        const info = p.add(metadata).readPointer();
        return info.isNull() ? null : info.add(key).readU32();
    };
    if (node.isNull() || item(node) !== path.root) return null;
    for (const [wanted, where] of path.steps) {
        const n = node.add(count).readU16(), list = node.add(children).readPointer();
        if (!n || list.isNull() || n > node.add(capacity).readU16()) return null;
        let next = null;
        for (let i=0; i<n; ++i) {
            const child = pointerAt(list, i);
            if (child.isNull() || child.add(slot).readU32() !== where || item(child) !== wanted) continue;
            if (next || !child.add(parent).readPointer().equals(node)) return null;
            next = child;
        }
        if (!next) return null;
        node = next;
    }
    return node.add(quantity);
}
function money(player) {
    const inv = moneyInventory(player);
    const read = name => integer(commandNative(name)().toNumber(), Number.MAX_SAFE_INTEGER);
    const total = read("cashTotal"), pickup = read("cashPickupGroup"),
          shared = read("cashSharedGroup"), other = read("cashOtherGroups");
    const groups = {pickup, shared, other};
    const stacks = [];
    for (const path of PROFILE.commands.cash.paths) {
        const at = attempt(() => cashStack(inv, path));
        if (at) stacks.push({group:path.group, address:address(at),
                            amount:integer(at.readU64().toNumber(), Number.MAX_SAFE_INTEGER)});
    }
    if (!inv.equals(moneyInventory(player))) throw new Error("Inventory changed during balance read");
    const canSet = {};
    for (const group of ["pickup", "shared"]) {
        const found = stacks.filter(x => x.group === group && x.amount > 0);
        canSet[group] = found.length === 1 && found[0].amount === groups[group] &&
                        total === pickup + shared + other;
    }
    return {handle:player.handle, total, groups, stacks, canSet};
}
function setMoney(player, amount, group = "pickup", expected) {
    if (group !== "pickup" && group !== "shared") throw new Error("Choose pickup or shared");
    amount = integer(amount, 0x7fffffff, 1);
    const before = money(player);
    const previous = before.groups[group];
    if (expected !== undefined && previous !== integer(expected, Number.MAX_SAFE_INTEGER))
        throw new Error("Balance changed. Current " + group + " balance is " + previous);
    if (!before.canSet[group]) throw new Error("No single verified " + group + " stack. Use addCash for pickup cash.");
    const stack = before.stacks.find(x => x.group === group && x.amount > 0);
    const inv = moneyInventory(player);
    const at = PROFILE.commands.cash.paths.filter(p => p.group === stack.group)
        .map(p => cashStack(inv, p)).find(p => address(p) === stack.address);
    if (!at || at.readU64().toNumber() !== previous || !inv.equals(moneyInventory(player)))
        throw new Error("Cash stack changed before write");
    if (amount === previous) return {group, before:previous, requested:amount, written:false, ...before};
    at.writeU64(amount);
    const result = {group, before:previous, requested:amount, written:true, verified:false};
    try {
        const after = money(player);
        return {...result, ...after, verified:after.groups[group] === amount && after.total === before.total + amount - previous};
    } catch (e) { return {...result, error:e.message}; }
}

// The engine copies the context before returning. A parameterless grant
// has no record storage, unlike a scaled cash reward.
function submitReward(player, templateId, parameter, amount) {
    const cfg = PROFILE.commands.cash;
    const [reason, template, capacity, count, records] = cfg.context;
    const [size, stride] = cfg.sizes;
    // Keep the embedded record alive for the entire native call.
    const context = Memory.alloc(size + stride), record = context.add(size);
    const out = Memory.alloc(4), flags = Memory.alloc(1);
    const invalid = root("invalidTransaction").readU32();
    out.writeU32(invalid);
    flags.writeU8(0);
    context.writePointer(root("cashContextVtable"));
    context.add(reason).writeU32(cfg.reason);
    context.add(template).writeU32(templateId);
    if (parameter !== null) {
        record.writeU32(parameter);
        record.add(cfg.sources.fixed.quantity).writeFloat(amount);
        context.add(capacity).writeU32(1);
        context.add(count).writeU32(1);
        context.add(records).writePointer(record);
    }
    const submit = commandNative("inventorySubmit");
    submit(moneyInventory(player), out, context, flags);
    const id = out.readU32();
    return {transaction:id, submitted:id !== invalid, verified:false, framesWaited:0};
}
function addCash(player, amount) {
    const cfg = PROFILE.commands.cash;
    amount = integer(amount, cfg.limits[1], cfg.limits[0]);
    const before = money(player);
    const result = {requested:amount, before:before.groups, ...submitReward(player, cfg.template, cfg.item, amount)};
    if (!result.submitted) return result;
    return checkCashReward(before.handle, result);
}
function checkCashReward(handle, result) {
    return enqueueFrame(() => runCommand(current => {
        if (current.handle !== handle) throw new Error("Player changed after submission");
        ++result.framesWaited;
        const after = money(current);
        result.after = after.groups;
        result.verified = after.groups.pickup === result.before.pickup + result.requested &&
                          after.groups.shared === result.before.shared && after.groups.other === result.before.other;
        if (result.verified || result.framesWaited >= 12) return result;
        return checkCashReward(handle, result);
    }, [])).catch(e => ({...result, error:e.message}));
}

// A-027. Change just the stack-local quantity before it is copied.
// Retain no game object across calls and never manufacture an inventory context.
let cashListener = null;
let cashResult = {state:"idle"};
function cashPickupStatus() { return {...cashResult}; }
function finishCashPickup(state, fields = {}) {
    const listener = cashListener;
    cashListener = null;
    cashResult = {...cashResult, state, ...fields};
    listener?.detach();
    return cashPickupStatus();
}
function cancelCashPickup() {
    return cashListener ? finishCashPickup("cancelled") : cashPickupStatus();
}
function setNextCashPickup(amount) {
    const [min, max] = PROFILE.commands.cash.limits;
    amount = integer(amount, max, min);
    if (cashListener) throw new Error("Cash reward already armed. Call cancelCashPickup() first.");
    return runCommand(player => {
        checkedVtable(player);
        const handle = player.handle, config = PROFILE.commands.cash;
        const target = checkedCode("copyCashParameter");
        const callers = new Map();
        for (const [source, spec] of Object.entries(config.sources)) {
            const ret = root(spec.symbol), code = ret.sub(spec.code.length);
            if (!spec.code.every((v,i) => code.add(i).readU8() === v))
                throw new Error("Unexpected cash reward caller " + source);
            callers.set(ret.toString(), {source, ...spec});
        }
        const listener = Interceptor.attach(target, {
            onEnter() {
                if (cashListener !== listener) return;
                const spec = callers.get(this.returnAddress.toString());
                if (!spec) return;
                try {
                    // This is a Win64 callee even on a Linux Wine host.
                    const {rcx, rdx, rsp, rbp, rbx} = this.context;
                    if (rcx.isNull() || !rdx.equals(rsp.add(spec.stack)) || rdx.readU32() !== config.item) return;
                    const current = entities.player();
                    if (!current?.alive() || current.handle !== handle)
                        return finishCashPickup("player-changed");
                    if (spec.source === "fixed" ? rbp.toUInt32() !== handle : !rbx.equals(current.ptr)) return;
                    const quantity = rdx.add(spec.quantity), original = quantity.readFloat();
                    if (!Number.isInteger(original) || original <= 0) return;
                    quantity.writeFloat(amount);
                    finishCashPickup("replaced", {source:spec.source, original});
                } catch (e) {
                    finishCashPickup("error", {error:e.message});
                }
            }
        });
        cashListener = listener;
        cashResult = {state:"armed", handle, amount};
        return cashPickupStatus();
    }, []);
}

function motionComponent(mover) {
    if (!mover.alive()) return null;
    const c = mover.component("shared", shared.COMP_VELOCITY_SRC_46);
    if (!c || c.stride < 2 * Process.pointerSize) return null;
    const p = ptr(c.address), vt = p.readPointer();
    if (vt.compare(game.base) < 0 || vt.compare(game.base.add(PE.size)) >= 0 ||
        !pointerAt(p, 1).and(ptr("0xfffffffffffffff0")).equals(mover.ptr)) return null;
    return p;
}

function resetLinearVelocity(mover, calls, scratch) {
    // Reacquire the physics component after SetPosition. The paired setter
    // expects two aligned vec4s. Pass through the mover's current rotation.
    const motion = motionComponent(mover);
    if (!motion) throw new Error("Physics component unavailable");
    const linear = scratch.add(sizeOf("vec4")), angular = linear.add(sizeOf("vec4"));
    // Reuse the now-consumed destination at the head of the aligned page.
    // A getter that leaves its output untouched must not imply a zero reading.
    const out = scratch;
    for (let i = 0; i < 3; i++) {
        angular.add(i * 4).writeFloat(NaN);
        out.add(i * 4).writeFloat(NaN);
    }
    linear.writeByteArray(new Uint8Array(sizeOf("vec4")).buffer);
    calls.angular(motion, angular);
    if (!validPoint(vec(angular))) throw new Error("Invalid angular velocity");
    if (!motionComponent(mover)?.equals(motion)) throw new Error("Physics component changed");
    calls.set(motion, linear, angular);
    if (!motionComponent(mover)?.equals(motion)) throw new Error("Physics component changed during reset");
    calls.linear(motion, out);
    const velocity = vec(out);
    if (!validPoint(velocity)) throw new Error("Linear velocity readback unavailable");
    return {velocity, velocityReset:length(velocity) === 0};
}

function movePlayer(player, point, target) {
    if (!validPoint(point)) throw new TypeError("Expected finite x, y and z coordinates");
    const xyz = [point.x, point.y, point.z].map(Math.fround);
    if (!xyz.every(Number.isFinite) || xyz.slice(0, 2).some(n => {
        const sector = Math.trunc(n / K.WM_SECTOR_SIZE);
        return sector < -32768 || sector > 32767;
    })) throw new RangeError("Destination outside the packed world coordinate range");
    const mover = player.vehicle(true) ?? player;
    if (target && (target.handle === mover.handle || target.handle === player.handle))
        throw new Error("Choose an entity other than the player or their current vehicle");
    const name = mover instanceof CVehicle ? "CVehicle_SetPosition" : "CDynamicEntity_SetPosition";
    const slot = checkedVtable(mover).add(K.ENT_VFN_SET_POSITION);
    if (!slot.readPointer().equals(root(name))) throw new Error("Unexpected SetPosition override");
    const setPosition = commandNative(name);
    const velocityCalls = {linear:commandNative("Comp46_GetVelocity"),
        angular:commandNative("Comp46_GetAngularVelocity"), set:commandNative("Comp46_SetVelocities")};
    // Full-page allocations are aligned for the override's SIMD loads.
    const dest = Memory.alloc(Process.pageSize);
    [...xyz, 1].forEach((value, i) => dest.add(i * 4).writeFloat(value));
    const before = mover.position;
    if (!player.alive() || !mover.alive() || (target && !target.alive()))
        throw new Error("Entity changed before teleport");
    setPosition(mover.ptr, dest);
    let motion;
    try { motion = resetLinearVelocity(mover, velocityCalls, dest); }
    catch (e) {
        // The warp has already occurred. Report partial completion explicitly.
        motion = {velocity:null, velocityReset:false, velocityError:e.message};
    }
    return {handle:mover.handle, target:target?.handle ?? null, before,
            destination:{x:xyz[0], y:xyz[1], z:xyz[2]}, position:entities.read(mover, e => e.position), ...motion};
}

function teleport(player, x, y, z) {
    return movePlayer(player, typeof x === "object" ? x : {x, y, z});
}

function teleportToEntity(player, handle, offset = {x:3, y:0, z:0.5}) {
    const target = commandTarget(handle), p = target.position;
    if (!validPoint(offset)) throw new TypeError("Expected a world offset with finite x, y and z");
    return movePlayer(player, {x:p.x + offset.x, y:p.y + offset.y, z:p.z + offset.z}, target);
}

// Mirror the two registry lookups in the effect routine. The first uses a
// full uint64 model key, the second a uint32 effect hash.
function vehicleRecord(name, key, wide) {
    const r = PROFILE.commands.registry, [countAt, offsetsAt, sortedAt, dirtyAt] = r.manager;
    const [dataAt, readyAt, keyAt] = r.entry;
    const manager = globalPtr(name), base = globalPtr("vehicleMetadataBase");
    if (manager.isNull() || base.isNull()) throw new Error(name + " unavailable");
    const count = manager.add(countAt).readU32(), table = manager.add(offsetsAt).readPointer();
    if (count > 131072 || !count || table.isNull()) throw new Error(name + " table unavailable");
    const sorted = manager.add(sortedAt).readU8() === 1 && manager.add(dirtyAt).readU8() !== 1;
    let lo = 0, hi = count;
    while (lo < hi) {
        const i = sorted ? (lo + hi) >>> 1 : lo;
        const offset = table.add(i * 4).readU32();
        if (!offset) throw new Error(name + " contains a null entry");
        const entry = base.add(offset), field = entry.add(keyAt);
        const cmp = wide ? field.readU64().compare(key) : field.readU32() - key;
        if (cmp === 0) {
            const data = entry.add(dataAt).readPointer();
            if (entry.add(readyAt).readU8() !== 1 || data.isNull()) throw new Error(name + " entry not ready");
            return data;
        }
        if (sorted && cmp > 0) hi = i;
        else lo = i + 1;
    }
    return null;
}

function checkExplosionBounds(vehicle) {
    const component = vehicle.component("shared", shared.COMP_MODEL);
    const offsets = PROFILE.commands.bounds;
    if (!component || component.stride < offsets[0] + Process.pointerSize)
        throw new Error("Vehicle model component unavailable");
    let bounds = ptr(component.address);
    for (const offset of offsets) {
        bounds = bounds.add(offset).readPointer();
        if (bounds.isNull()) throw new Error("Vehicle model bounds unavailable");
    }
    bounds.add(2 * sizeOf("vec4")).readByteArray(2 * sizeOf("vec4"));
}

function explosionConfig(vehicle) {
    const model = vehicle.model, r = PROFILE.commands.registry;
    if (!model || model.get("modelKey") === "0x0") throw new Error("Vehicle model unavailable");
    const data = vehicleRecord("vehicleMetadata", model.at("modelKey").readU64(), true);
    if (!data) throw new Error("No vehicle metadata for model " + model.get("modelKey"));
    const key = data.add(r.info).readU32();
    const info = key && vehicleRecord("vehicleExplosionMetadata", key, false);
    if (!info) throw new Error("No configured explosion for model " + model.get("modelKey"));
    const records = info.add(r.array[0]).readPointer(), count = info.add(r.array[1]).readU16();
    if (!count) throw new Error("No explosion effects configured for model " + model.get("modelKey"));
    if (records.isNull() || count > 1024) throw new Error("Invalid vehicle explosion array");
    const tags = [];
    let relative = false;
    for (let i = 0; i < count; ++i) {
        const record = records.add(r.stride * i);
        const tag = record.add(r.tag).readS32();
        if (tag === -1) continue;
        tags.push(tag);
        if (record.add(r.relative).readU8() === 1) relative = true;
    }
    if (!tags.length) throw new Error("No enabled explosion effects for model " + model.get("modelKey"));
    if (relative) checkExplosionBounds(vehicle);
    return {effectKey:hex(key), configuredEffects:tags.length, tags};
}

function nearbyExplosionRecords(position, tags) {
    const r = PROFILE.commands.registry, table = root("activeExplosions");
    const records = [];
    for (let i = 0; i < r.slots; ++i) {
        const p = pointerAt(table, i);
        if (p.isNull()) continue;
        const tag = p.add(r.active[0]).readS32();
        if (!tags.includes(tag)) continue;
        const pos = vec(p.add(r.active[1]));
        if (length(delta(pos, position)) <= 12) records.push(address(p));
    }
    return records;
}

function vehicleDamage(vehicle) {
    const component = vehicle.component("shared", shared.COMP_DAMAGE);
    // D-004: traffic can have a valid slot remap but no assigned damage
    // instance. The game's model effect routine takes just the vehicle.
    if (!component) return null;
    if (component.stride < sizeOf("CDamageComponentVeh"))
        throw new Error("Unexpected vehicle damage component stride " + component.stride);
    const damage = view("CDamageComponentVeh", ptr(component.address));
    if (!damage.get("owner").and(ptr("0xfffffffffffffff0")).equals(vehicle.ptr))
        throw new Error("Vehicle damage component owner mismatch");
    return damage;
}

function requestExplosion(handle, boatsOnly) {
    const vehicle = commandTarget(handle);
    if (!(vehicle instanceof CVehicle)) throw new Error("Expected a vehicle handle");
    checkedVtable(vehicle);
    if (boatsOnly && !vehicle.isBoat) throw new Error("Expected a boat or canoe");
    const damage = vehicleDamage(vehicle);
    if (damage) {
        const fraction = damage.get("damageFraction");
        if (!Number.isFinite(fraction) || fraction < 0) throw new Error("Invalid vehicle damage fraction");
        if (fraction >= 1) throw new Error("Vehicle is already wrecked");
    }
    const config = explosionConfig(vehicle);
    const effects = commandNative("vehicleExplosionEffects");
    const identity = {address:address(vehicle.ptr), model:vehicle.model.get("modelKey"),
                      damage:damage ? address(damage.ptr) : null, position:vehicle.position};
    identity.previous = attempt(() => nearbyExplosionRecords(identity.position, config.tags));
    if (!vehicle.alive()) throw new Error("Vehicle changed before explosion");
    effects(vehicle.ptr);

    const result = {handle:vehicle.handle, ...config, effectsRequested:true, damageWritten:false,
                    damageStatus:"vehicle-gone", health:null, framesWaited:0, matchingExplosion:false};
    return finishVehicleDamage(identity, result);
}

// Traffic vehicles may get component 21 only in a later damage update.
// Retain scalar identity only. Each retry runs after a new app frame, never
// replays the explosion, and is cancelled along with the other frame jobs.
function nextDamageFrame(identity, result) {
    return enqueueFrame(() => {
        ++result.framesWaited;
        return runCommand(() => finishVehicleDamage(identity, result), []);
    }).catch(e => ({...result, damageStatus:"interrupted", damageError:e.message}));
}
function finishVehicleDamage(identity, result) {
    try {
        if (!result.matchingExplosion && identity.previous) {
            const nearby = attempt(() => nearbyExplosionRecords(identity.position, result.tags));
            result.matchingExplosion = nearby?.some(p => !identity.previous.includes(p)) ?? false;
        }
        const current = entities.resolve(result.handle);
        if (!(current instanceof CVehicle) || address(current.ptr) !== identity.address ||
            current.model?.get("modelKey") !== identity.model || !current.alive())
            return {...result, damageStatus:"vehicle-gone"};
        checkedVtable(current);
        const fresh = vehicleDamage(current);
        if (!identity.damage) {
            if (!fresh && result.framesWaited < 8) return nextDamageFrame(identity, result);
            if (fresh) {
                identity.damage = address(fresh.ptr);
                identity.ready = result.framesWaited + 3;
            }
        }
        if (!fresh) result.damageStatus = identity.damage ? "component-removed" : "no-component";
        else if (address(fresh.ptr) !== identity.damage) result.damageStatus = "component-changed";
        else if (result.framesWaited < identity.ready) return nextDamageFrame(identity, result);
        else {
            const value = fresh.get("damageFraction");
            if (!Number.isFinite(value) || value < 0) throw new Error("Invalid damage after effect");
            if (!current.alive()) return result;
            if (!result.damageWritten && value < 1) {
                fresh.at("damageFraction").writeFloat(1);
                result.damageWritten = true;
                identity.ready = result.framesWaited + 2;
                return nextDamageFrame(identity, result);
            }
            result.damageStatus = !result.damageWritten ? "already-wrecked" :
                value >= 1 ? "written" : "health-restored";
        }
        if (fresh && address(fresh.ptr) === identity.damage)
            result.health = entities.read(current, v => v.health());
    } catch (e) {
        result.damageStatus = "unverified";
        result.damageError = e.message;
    }
    return result;
}

function blowUpVehicle(player, handle) { return requestExplosion(handle, false); }
function blowUpBoat(player, handle) { return requestExplosion(handle, true); }
