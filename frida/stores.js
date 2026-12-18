// T-004 / T-010: asset stores use a bit per occupied slot, unlike entity pools.
// Cursor and budget count physical slots. Empty or changing pages do not stall scans.
function sparsePage(capacity, read, start = 0, limit = 64, budget = 4096) {
    start = integer(start);
    limit = integer(limit, 512, 1);
    const end = Math.min(capacity, start + integer(budget, 16384, 1));
    const items = [];
    let i = start;
    for (; i < end && items.length < limit; ++i) {
        const value = attempt(() => read(i));
        if (value) items.push(value);
    }
    return {capacity, next:i < capacity ? i : null, items, scanned:i - start};
}
class AssetStore extends View {
    constructor(p) {
        super("fwAssetStore", p);
        this.capacity = this.get("base").get("capacity");
        this.bits = this.get("usedBitmap");
        this.data = this.get("slots");
        this.stride = this.get("elemSize");
        if (this.capacity > K.STR_LOCAL_INVALID + 1 || this.bits.isNull() ||
            this.data.isNull() || !this.stride || this.stride > 65536) this.capacity = 0;
    }
    static archetypes() {
        return new AssetStore(root("g_ArchetypePool").sub(field("fwAssetStore", "slots")[0]));
    }
    read(slot, minSize, fn) {
        slot = integer(slot, K.STR_LOCAL_INVALID);
        if (slot >= this.capacity || this.stride < minSize) return null;
        const byte = this.bits.add(slot >>> 3), mask = 1 << (slot & 7);
        if (!(byte.readU8() & mask)) return null;
        const value = fn(this.data.add(this.stride * slot));
        return (byte.readU8() & mask) && this.data.equals(this.get("slots")) ? value : null;
    }
    model(slot, details = true) {
        return this.read(slot, Process.pointerSize, p => {
            const a = p.readPointer();
            if (a.isNull()) return null;
            const arch = new Archetype(a);
            const result = arch.summary();
            if ((result.id & K.STR_LOCAL_INVALID) !== slot) return null;
            if (details) result.bounds = arch.bounds();
            return p.readPointer().equals(a) ? result : null;
        });
    }
    map(slot, details = false) {
        return this.read(slot, sizeOf("fwMapDataDef"), p => {
            const d = view("fwMapDataDef", p);
            const row = d.snapshot(["key", "state", "contentFlags", "linkCount"]);
            const c = d.follow("contents", "CMapDataContentsView");
            const result = {slot, ...row, loaded:!!c, permanent:!!(row.state & K.MAPSTATE_PERMANENT)};
            if (!details) return result;
            const flags = d.get("linkDesc"), links = d.get("links");
            if (row.linkCount <= d.get("linkCap") && row.linkCount <= 4096 && !links.isNull()) {
                const slice = (offset, n) => n === 0 ? [] : offset + n > row.linkCount ? null
                    : sequence(n, j => links.add(4 * (offset + j)).readU32());
                result.parent = (flags & 1) && row.linkCount ? links.readU32() : null;
                result.dependencies = slice(flags >>> 9 & 15, flags >>> 13 & 31);
                result.mapTypes = slice(flags >>> 18 & 127, flags >>> 25 & 31);
            }
            if (c) {
                const m = c.follow("mapData", "CMapDataView");
                result.contents = c.snapshot(["entitySetCount", "aabbMin", "aabbMax"]);
                result.map = m?.snapshot(["name", "parent", "flags", "entities", "entitySets",
                    "streamingExtentsMin", "streamingExtentsMax", "carGenerators"]) ?? null;
                if (!c.ptr.equals(d.get("contents"))) return null;
            }
            return result;
        });
    }
    definitions(slot, start = 0, limit = 32) {
        return this.read(slot, sizeOf("fwMapDataDef"), p => {
            const d = view("fwMapDataDef", p), c = d.follow("contents", "CMapDataContentsView");
            const m = c?.follow("mapData", "CMapDataView");
            if (!m) return null;
            const a = m.get("entities"), count = a.get("count"), data = a.get("data");
            if (count > a.get("capacity") || (count && data.isNull())) return null;
            const defs = page(count, start, limit, i => {
                const def = view("CEntityDefView", pointerAt(data, i));
                return def?.snapshot(["id", "archetypeKey", "archetypeName", "position", "rotation",
                    "scaleXY", "scaleZ", "flags", "parentIndex", "numChildren", "lodDist", "lodLevel"]) ?? null;
            });
            return d.get("contents").equals(c.ptr) && a.get("data").equals(data) ? defs : null;
        });
    }
}
function models(start, limit, budget) {
    const store = AssetStore.archetypes();
    return sparsePage(store.capacity, i => store.model(i, false), start, limit, budget);
}
function maps(start, limit, budget) {
    const store = new AssetStore(root("mapStore"));
    return sparsePage(store.capacity, i => store.map(i), start, limit, budget);
}
function blips(start, limit, budget) {
    const pool = view("fwBasePool", globalPtr("g_fwuiBlipPool_maybe"));
    if (!pool || pool.get("elemSize") !== sizeOf("wmFwuiBlip")) return null;
    const mask = pool.get("usedMask"), n = pool.get("capacity");
    const slots = pool.get("slotWords"), data = pool.get("storage");
    if (n > 0x1000000 || !mask || data.isNull() || slots.isNull()) return null;
    return sparsePage(n, i => {
        const word = slots.add(4 * i), before = word.readU32();
        if ((mask & ~before) !== 0) return null;
        const blip = view("wmFwuiBlip", data, i);
        if (blip.get("pendingDelete") || (blip.get("id") >>> 8) !== i) return null;
        const info = blipInfo(blip);
        return word.readU32() === before && blip.get("id") === info.id ? info : null;
    }, start, limit, budget);
}

// A-020..023. Only the key and metadata are unambiguous across every stat subclass.
function stats(start, limit, budget) {
    const mgr = globalPtr("AS_VA_g_StatsMgr");
    if (mgr.isNull()) return null;
    const map = view("StatMap", mgr.add(O.stats));
    const n = map.get("group_count"), groups = map.get("groups");
    if (map.get("locked") || n > 0x100000 || groups.isNull() || (n & (n - 1))) return null;
    const result = sparsePage(n * 16, i => {
        const g = view("StatMapGroup", groups, i >>> 4), j = i & 15;
        if (g.get("ctrl", j) >= 128) return null;
        const slot = g.get("slot", j), stat = slot.follow("stat", "CStat");
        if (!stat) return null;
        const key = slot.get("key").snapshot();
        const value = {key, flags:stat.get("flags"), vtable:address(stat.get("vtbl"))};
        return slot.get("stat").equals(stat.ptr) ? value : null;
    }, start, limit, budget);
    return !map.get("locked") && groups.equals(map.get("groups")) ? {...result, count:map.get("elem_count")} : null;
}
