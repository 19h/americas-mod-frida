// The PE, class layouts and symbol tables are produced from the evidence at build time.
const {image: PE, layouts, enums, symbols, constants: K, offsets: O} = PROFILE;
const own = (o, k) => Object.prototype.hasOwnProperty.call(o, k);
const hex = n => "0x" + n.toString(16);
const address = p => p && !p.isNull() ? p.toString() : null;
const sequence = (n, fn) => Array.from({length: n}, (_, i) => fn(i));
function integer(n, max = 0xffffffff, min = 0) {
    if (typeof n === "string" && /^(?:0x[\da-f]+|\d+)$/i.test(n)) n = Number(n);
    if (!Number.isSafeInteger(n) || n < min || n > max)
        throw new RangeError("Expected integer in " + min + ".." + max);
    return n;
}
function attempt(fn, fallback = null) {
    try { return fn(); }
    catch (e) {
        if (!/access violation|invalid address|unreadable|stale|invalidated/i.test(e.message)) throw e;
        return fallback;
    }
}
function hash(text, mode = "lower") {
    if (typeof text !== "string" || /[^\x00-\x7f]/.test(text))
        throw new TypeError("Expected ASCII name");
    if (mode === "lower") text = text.toLowerCase();
    else if (mode === "parser") text = text.replace(/::/g, "__");
    else if (mode !== "exact") throw new Error("Use lower, parser or exact");
    let h = 0;
    for (let i = 0; i < text.length; i++) {
        h = (h + text.charCodeAt(i)) | 0;
        h += h << 10;
        h ^= h >>> 6;
    }
    h += h << 3;
    h ^= h >>> 11;
    return (h + (h << 15)) >>> 0;
}
function fmix32(n) {
    n = Math.imul(n ^ (n >>> 16), 0x85ebca6b);
    n = Math.imul(n ^ (n >>> 13), 0xc2b2ae35);
    return (n ^ (n >>> 16)) >>> 0;
}

class ScarlettImage {
    constructor() { this.base = null; }
    variant(p) {
        return attempt(() => Object.keys(PE.variants).find(key => PE.variants[key].every(
            (b, i) => p.add(PE.variantRva + i).readU8() === b)) ?? null);
    }
    matches(p) {
        return attempt(() => {
            if (p.readU16() !== 0x5a4d || p.add(60).readU32() !== PE.pe) return false;
            const nt = p.add(PE.pe);
            if (nt.readU32() !== 0x4550 || nt.add(4).readU16() !== PE.machine ||
                nt.add(8).readU32() !== PE.timestamp || nt.add(80).readU32() !== PE.size)
                return false;
            return !!this.variant(p) && PE.probes.every(([rva, bytes]) => {
                const actual = new Uint8Array(p.add(rva).readByteArray(bytes.length));
                return bytes.every((b, i) => actual[i] === b);
            });
        }, false);
    }
    *candidates() {
        for (const m of Process.enumerateModules())
            if (m.name.toLowerCase() === PE.name) yield m.base;
        // A Linux Frida session on Wine normally lists only ELF modules.
        yield ptr(PE.preferred);
        if (Process.platform === "linux") {
            for (const r of Process.enumerateRanges("r--")) {
                if (r.file && r.file.path.toLowerCase().endsWith("/" + PE.name) && !r.file.offset)
                    yield r.base;
            }
        }
    }
    bind(base) {
        if (Process.pointerSize !== 8 || Process.arch !== "x64") throw new Error("Expected x64");
        const explicit = base != null;
        for (const p of explicit ? [ptr(base)] : this.candidates()) {
            if (this.matches(p)) {
                this.base = p;
                return this.status();
            }
        }
        throw new Error("No matching " + PE.name + " PE. On Wine pass its mapped base to scarlett.bind().");
    }
    status() {
        const verified = !!this.base && this.matches(this.base);
        const variant = verified ? this.variant(this.base) : null;
        if (!verified) this.base = null;
        return {name: PE.name, base: address(this.base), variant,
                expectedSha256: variant === "skip-startup" ? PE.skipSha256 : PE.sha256,
                verified, runtime: Script.runtime};
    }
    at(name) {
        if (!own(symbols, name)) throw new Error("Unknown symbol " + name);
        if (!this.base) throw new Error("No validated image. Call scarlett.bind().");
        return this.base.add(integer(symbols[name] - PE.preferred, PE.size - 1));
    }
}
const game = new ScarlettImage();
const root = name => game.at(name);
const globalPtr = name => root(name).readPointer();
const readers = {
    uint8_t: [1, "readU8"], int8_t: [1, "readS8"], uint16_t: [2, "readU16"],
    int16_t: [2, "readS16"], int32_t: [4, "readS32"], uint32_t: [4, "readU32"],
    float: [4, "readFloat"], double: [8, "readDouble"], ptr: [8, "readPointer"],
    int64_t: [8, "readS64"], uint64_t: [8, "readU64"]
};
function layout(type) {
    if (!own(layouts, type)) throw new Error("Unknown layout " + type);
    return layouts[type];
}
function sizeOf(type) { return own(readers, type) ? readers[type][0] : layout(type).size; }
function field(type, key) {
    const fields = layout(type).fields;
    if (!own(fields, key)) throw new Error(type + " has no field " + key);
    return fields[key];
}
function readAt(p, type) {
    if (!own(readers, type)) return new View(type, p);
    const v = p[readers[type][1]]();
    return type === "uint64_t" ? hex(v) : type === "int64_t" ? v.toString() : v;
}
function serial(v, depth = 3) {
    if (v instanceof View) return depth ? v.snapshot(undefined, depth - 1) : address(v.ptr);
    if (v && typeof v.isNull === "function") return address(v);
    if (Array.isArray(v)) return v.map(item => serial(item, depth));
    return v;
}

// Views borrow a pointer. No native object or pointer survives an RPC boundary.
class View {
    constructor(type, p) {
        this.type = type;
        this.ptr = ptr(p);
        if (this.ptr.isNull()) throw new Error("Unreadable null " + type);
        this.layout = layout(type);
    }
    at(key, i = 0) {
        const [offset, type, ...dims] = field(this.type, key);
        const count = dims.reduce((a, b) => a * b, 1);
        return this.ptr.add(offset + integer(i, count - 1) * sizeOf(type));
    }
    get(key, index = 0) {
        return readAt(this.at(key, index), field(this.type, key)[1]);
    }
    follow(key, type, index = 0) {
        if (field(this.type, key)[1] !== "ptr") throw new Error("Expected pointer field");
        return view(type, this.get(key), index);
    }
    array(key, start = 0, count) {
        const [, , ...dims] = field(this.type, key);
        const n = dims.reduce((a, b) => a * b, 1);
        start = integer(start, n);
        return sequence(integer(count ?? n - start, Math.min(256, n - start)),
                        i => this.get(key, start + i));
    }
    snapshot(keys, depth = 3) {
        const result = {};
        for (const key of keys ?? Object.keys(this.layout.fields)) {
            const [, , ...dims] = field(this.type, key);
            const n = dims.reduce((a, b) => a * b, 1);
            if (n > 32) result[key] = {count: n, address: address(this.at(key))};
            else result[key] = serial(dims.length ? this.array(key) : this.get(key), depth);
        }
        return result;
    }
    toJSON() { return this.snapshot(); }
}
function view(type, p, index = 0) {
    return p && !p.isNull() ? new View(type, p.add(sizeOf(type) * integer(index))) : null;
}
function pointerAt(p, i) { return p.add(integer(i) * Process.pointerSize).readPointer(); }
function vec(p) { return {x: p.readFloat(), y: p.add(4).readFloat(), z: p.add(8).readFloat()}; }
function position(p) {
    const v = vec(p);
    v.x += p.add(12).readS16() * K.WM_SECTOR_SIZE;
    v.y += p.add(14).readS16() * K.WM_SECTOR_SIZE;
    return v;
}
function validPoint(v) { return v && [v.x, v.y, v.z].every(Number.isFinite); }
function delta(a, b) { return {x: a.x - b.x, y: a.y - b.y, z: a.z - b.z}; }
function dot(a, b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
function length(v) { return Math.hypot(v.x, v.y, v.z); }
function heading(v) { return Math.atan2(-v.x, v.y); }
function relative(point, origin, facing = 0) {
    const d = delta(point, origin);
    const yaw = heading(d) - facing;
    return {distance: length(d), yaw: Math.atan2(Math.sin(yaw), Math.cos(yaw)),
            pitch: Math.atan2(d.z, Math.hypot(d.x, d.y))};
}
