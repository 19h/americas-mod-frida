// Lucia & Jason relationship and protagonist temperament commands.
// See command-evidence.md for verified g_pPlayerState offsets and PE call sites.
const relProfile = PROFILE.commands.relationship;
const [
    REL_OFF_ACTIVE_ID, REL_OFF_TUNABLES, REL_OFF_CHAR_GROUPS, REL_OFF_CHAR_COUNT, REL_OFF_CHAR_PTR,
    REL_OFF_FLAGS, REL_OFF_METER, REL_OFF_JASON_METER, REL_OFF_LUCIA_METER,
    REL_OFF_CAP, REL_OFF_FLOOR, REL_OFF_BROKEN, REL_OFF_LOCKED, REL_OFF_MODE
] = relProfile.state;
const [
    REL_TBL_GROUP_STRIDE, REL_TBL_SLOTS_OFF, REL_TBL_SLOT_STRIDE, REL_TBL_REC_OFF,
    REL_REC_PED_HANDLE, REL_REC_CHAR_HASH, REL_REC_KIND, REL_REC_CHAR_ID,
    REL_REC_TEMP_MODE, REL_REC_TEMP_SCORE, REL_REC_TEMP_LOCK,
    REL_REC_TEMP_FLAG, REL_REC_TEMP_FLAG2, REL_REC_TEMP_FLAG3
] = relProfile.table;
const [REL_HASH_JASON, REL_HASH_LUCIA, REL_HASH_PLAYER_JASON, REL_HASH_PLAYER_LUCIA] = relProfile.chars;
const REL_HUD_TIERS = relProfile.hudTiers;

const relModeAliases = Object.freeze({
    "0":0, broken:0, low:0, stage0:0,
    "1":1, default:1, neutral:1, stage1:1,
    "2":2, high:2, close:2, stage2:2,
    "3":3, max:3, peak:3, stage3:3
});

function relPlayerState(required = true) {
    const p = globalPtr("g_pPlayerState");
    if (p.isNull()) {
        if (required) throw new Error("PlayerState singleton unavailable");
        return null;
    }
    return p;
}

function relHudMode(mode) {
    return mode > 1 ? 2 : mode === 0 ? 0 : 1;
}

function relHudTier(tier) {
    if (tier == null) return null;
    const idx = tier - 2;
    return idx >= 0 && idx < REL_HUD_TIERS.length ? REL_HUD_TIERS[idx] : 4;
}

function relCharNameForHash(h) {
    const u = h >>> 0;
    if (u === REL_HASH_JASON || u === REL_HASH_PLAYER_JASON) return "jason";
    if (u === REL_HASH_LUCIA || u === REL_HASH_PLAYER_LUCIA) return "lucia";
    return null;
}

function relNormalizeCharHash(character) {
    if (typeof character === "number") {
        const h = integer(character);
        if (h === REL_HASH_JASON || h === REL_HASH_PLAYER_JASON) return {name:"jason", hash:REL_HASH_JASON};
        if (h === REL_HASH_LUCIA || h === REL_HASH_PLAYER_LUCIA) return {name:"lucia", hash:REL_HASH_LUCIA};
        throw new RangeError("Expected 'jason', 'lucia', or their character hash");
    }
    if (typeof character !== "string") throw new TypeError("Expected 'jason' or 'lucia'");
    const norm = character.trim().toLowerCase();
    if (norm === "jason" || norm === "player_jason") return {name:"jason", hash:REL_HASH_JASON};
    if (norm === "lucia" || norm === "player_lucia") return {name:"lucia", hash:REL_HASH_LUCIA};
    if (/^0x[\da-f]+$/i.test(norm)) return relNormalizeCharHash(Number(norm));
    throw new RangeError("Unknown character " + JSON.stringify(character) + " (use 'jason' or 'lucia')");
}

function relParseMode(value) {
    if (typeof value === "number") return integer(value, 3, 0);
    if (typeof value === "string") {
        const key = value.trim().toLowerCase();
        if (own(relModeAliases, key)) return relModeAliases[key];
    }
    throw new RangeError("Expected relationship mode 0..3 (or 'broken'/'low', 'default'/'neutral', 'high'/'close', 'max'/'peak')");
}

function relParseHash(value, label) {
    if (value == null) return 0;
    if (typeof value === "number") return integer(value);
    if (typeof value === "string") {
        const s = value.trim();
        if (/^(?:0x[\da-f]+|\d+)$/i.test(s)) return integer(s);
        return hash(s);
    }
    throw new TypeError("Expected hash or ASCII string for " + label);
}

function relReadCharRecords(ps, includeNativeTier) {
    const groupsCount = ps.add(REL_OFF_CHAR_GROUPS).readU32();
    const entryCount = ps.add(REL_OFF_CHAR_COUNT).readU32();
    const groupsPtr = ps.add(REL_OFF_CHAR_PTR).readPointer();
    const characters = [];
    if (groupsCount > 0 && groupsCount <= 4096 && !groupsPtr.isNull()) {
        for (let g = 0; g < groupsCount; ++g) {
            const group = groupsPtr.add(g * REL_TBL_GROUP_STRIDE);
            const ctrl = new Uint8Array(group.readByteArray(16));
            for (let s = 0; s < 16; ++s) {
                if ((ctrl[s] & 0x80) !== 0) continue;
                const slot = group.add(REL_TBL_SLOTS_OFF + s * REL_TBL_SLOT_STRIDE);
                const key = slot.readU32();
                const rec = slot.add(REL_TBL_REC_OFF);
                const pedHandle = rec.add(REL_REC_PED_HANDLE).readU32();
                const charHash = rec.add(REL_REC_CHAR_HASH).readU32();
                const kind = rec.add(REL_REC_KIND).readU32();
                const charId = rec.add(REL_REC_CHAR_ID).readU32();
                const mode = rec.add(REL_REC_TEMP_MODE).readS32();
                const score = rec.add(REL_REC_TEMP_SCORE).readFloat();
                const lock = rec.add(REL_REC_TEMP_LOCK).readS32();
                const flag = rec.add(REL_REC_TEMP_FLAG).readU8() !== 0;
                const flag2 = rec.add(REL_REC_TEMP_FLAG2).readU8() !== 0;
                const flag3 = rec.add(REL_REC_TEMP_FLAG3).readU8() !== 0;
                const name = relCharNameForHash(charHash) ?? relCharNameForHash(key);
                const tier = includeNativeTier ? (gameCall("gameRelGetTempTier", key >>> 0) | 0) : null;
                characters.push({
                    name, key, keyHex:hex(key), charHash, charHashHex:hex(charHash),
                    recordAddress:address(rec),
                    pedHandle:pedHandle === 0x1ffff ? null : pedHandle,
                    kind, charId, score, tier, hudTier:relHudTier(tier),
                    mode, lock, locked:lock === 3, flag, flag2, flag3
                });
            }
        }
    }
    const jason = characters.find(c => c.name === "jason") ?? null;
    const lucia = characters.find(c => c.name === "lucia") ?? null;
    return {groups:groupsCount, count:entryCount, jason, lucia, characters};
}

function relReadState(ps, callNative) {
    const activeCharacterId = ps.add(REL_OFF_ACTIVE_ID).readU32();
    const tunables = ps.add(REL_OFF_TUNABLES).readPointer();
    const flags = ps.add(REL_OFF_FLAGS).readU32();
    const meter = ps.add(REL_OFF_METER).readS32();
    const jasonMeter = ps.add(REL_OFF_JASON_METER).readS32();
    const luciaMeter = ps.add(REL_OFF_LUCIA_METER).readS32();
    const cap = ps.add(REL_OFF_CAP).readS32();
    const floor = ps.add(REL_OFF_FLOOR).readS32();
    const broken = ps.add(REL_OFF_BROKEN).readU8() !== 0;
    const locked = ps.add(REL_OFF_LOCKED).readU8() !== 0;
    const mode = ps.add(REL_OFF_MODE).readS32();
    const threshold = callNative ? (gameCall("gameRelGetThreshold") | 0) : null;
    const isFull = callNative ? ((gameCall("gameRelIsFull") & 0xff) !== 0) : meter >= 100;
    const statusMask = (broken ? 1 : 0) | (locked ? 2 : 0);
    const temperament = relReadCharRecords(ps, callNative);
    return {
        address:address(ps),
        activeCharacterId,
        meter,
        mode,
        hudMode:relHudMode(mode),
        jasonMeter,
        luciaMeter,
        cap,
        floor,
        threshold,
        isFull,
        broken,
        locked,
        statusMask,
        flags,
        flagsHex:hex(flags),
        tunablesReady:!tunables.isNull(),
        temperament
    };
}

function relationshipSnapshot() {
    const ps = relPlayerState(false);
    return ps ? relReadState(ps, false) : null;
}

function relationshipStatus() {
    const ps = relPlayerState(true);
    return relReadState(ps, true);
}

function relResolveTempTargets(ps, character) {
    const table = relReadCharRecords(ps, true);
    if (character == null || (typeof character === "string" && character.trim().toLowerCase() === "both")) {
        const out = [table.jason, table.lucia].filter(Boolean);
        if (!out.length) throw new Error("No Jason or Lucia character records found in PlayerState");
        return out;
    }
    if (typeof character === "number") {
        const key = integer(character);
        const found = table.characters.find(c => c.key === key || c.charHash === key);
        if (found) return [found];
        const rec = regCall("gameRelCharRecord", key >>> 0);
        if (rec.isNull()) throw new Error("No PlayerState character record for key " + hex(key));
        return [{name:relCharNameForHash(key), key, keyHex:hex(key), recordAddress:address(rec)}];
    }
    if (typeof character === "string") {
        const norm = character.trim().toLowerCase();
        if (norm === "jason" || norm === "player_jason") {
            if (!table.jason) throw new Error("Jason character record not found in PlayerState");
            return [table.jason];
        }
        if (norm === "lucia" || norm === "player_lucia") {
            if (!table.lucia) throw new Error("Lucia character record not found in PlayerState");
            return [table.lucia];
        }
        if (/^(?:0x[\da-f]+|\d+)$/i.test(norm)) return relResolveTempTargets(ps, integer(norm));
    }
    throw new RangeError("Unknown character " + JSON.stringify(character) + " (use 'jason', 'lucia', 'both', or a character key)");
}

function temperamentStatus(player, character) {
    const ps = relPlayerState(true);
    if (character == null) return relReadCharRecords(ps, true);
    const targets = relResolveTempTargets(ps, character);
    return targets.length === 1 ? targets[0] : {jason:targets.find(t => t.name === "jason") ?? null,
                                                lucia:targets.find(t => t.name === "lucia") ?? null,
                                                characters:targets};
}

function relApplyTempOne(ps, target, spec) {
    const opts = typeof spec === "number" ? {score:spec} : spec;
    if (!opts || typeof opts !== "object" || Array.isArray(opts))
        throw new TypeError("Expected a numeric score or options object {score, mode, lock, locked, flag}");
    const key = target.key >>> 0;
    const rec = regCall("gameRelCharRecord", key);
    if (rec.isNull()) throw new Error("Character record lookup failed for key " + hex(key));
    const applied = {};
    let verified = true;
    if (opts.score !== undefined) {
        if (typeof opts.score !== "number" || !Number.isFinite(opts.score))
            throw new TypeError("Expected finite temperament score");
        const score = Math.fround(opts.score);
        gameCall("gameRelSetTempScore", ptr(key), score);
        applied.score = score;
        if (Math.abs(rec.add(REL_REC_TEMP_SCORE).readFloat() - score) > 1e-4) verified = false;
    }
    if (opts.mode !== undefined) {
        const mode = integer(opts.mode, 0x7fffffff, -0x80000000);
        gameCall("gameRelSetTempMode", key, mode);
        applied.mode = mode;
        if (rec.add(REL_REC_TEMP_MODE).readS32() !== mode) verified = false;
    }
    if (opts.lock !== undefined && opts.locked !== undefined)
        throw new Error("Specify either lock or locked, not both");
    if (opts.lock !== undefined || opts.locked !== undefined) {
        let lockVal;
        if (opts.locked !== undefined) {
            if (typeof opts.locked !== "boolean") throw new TypeError("Expected boolean for locked");
            lockVal = opts.locked ? 3 : 0;
        } else {
            lockVal = integer(opts.lock, 3, 0);
        }
        gameCall("gameRelSetTempLock", key, lockVal);
        applied.lock = lockVal;
        if (rec.add(REL_REC_TEMP_LOCK).readS32() !== lockVal) verified = false;
    }
    if (opts.flag !== undefined) {
        if (typeof opts.flag !== "boolean" && opts.flag !== 0 && opts.flag !== 1)
            throw new TypeError("Expected boolean for flag");
        const flagVal = opts.flag ? 1 : 0;
        gameCall("gameRelSetTempFlag", key, flagVal);
        applied.flag = flagVal !== 0;
        if ((rec.add(REL_REC_TEMP_FLAG).readU8() !== 0) !== (flagVal !== 0)) verified = false;
    }
    if (!Object.keys(applied).length)
        throw new Error("Specify at least one of score, mode, lock, locked, or flag");
    return {key, applied, verified};
}

function setTemperament(player, character, scoreOrOptions) {
    const ps = relPlayerState(true);
    const before = relReadCharRecords(ps, true);
    const targets = relResolveTempTargets(ps, character);
    const results = [];
    for (const target of targets) results.push(relApplyTempOne(ps, target, scoreOrOptions));
    const after = relReadCharRecords(ps, true);
    const updated = targets.map(t => after.characters.find(c => c.key === t.key) ?? null);
    return {
        before:targets.length === 1 ? targets[0] : before,
        after:targets.length === 1 ? updated[0] : after,
        applied:targets.length === 1 ? results[0].applied : results.map(r => ({key:hex(r.key), ...r.applied})),
        verified:results.every(r => r.verified)
    };
}

function relEnsureMutable(ps, state, force, applied) {
    if (state.broken) {
        if (!force)
            throw new Error("Relationship is broken (pass {force: true} or call setRelationshipBroken(false) first)");
        ps.add(REL_OFF_BROKEN).writeU8(0);
        applied.unbroken = true;
    }
    if (state.locked) {
        if (!force)
            throw new Error("Relationship is locked (pass {force: true} or call setRelationshipLocked(false) first)");
        ps.add(REL_OFF_LOCKED).writeU8(0);
        applied.unlocked = true;
    }
}

function relApplyBounds(ps, floor, cap) {
    const curFloor = ps.add(REL_OFF_FLOOR).readS32();
    const curCap = ps.add(REL_OFF_CAP).readS32();
    const nextFloor = floor === undefined ? curFloor : integer(floor, 100, 0);
    const nextCap = cap === undefined ? curCap : integer(cap, 100, 0);
    if (nextFloor > nextCap) throw new RangeError("Relationship floor (" + nextFloor + ") cannot exceed cap (" + nextCap + ")");
    if (floor !== undefined) gameCall("gameRelSetFloor", nextFloor);
    if (cap !== undefined) gameCall("gameRelSetCap", nextCap);
    return {floor:nextFloor, cap:nextCap};
}

function setRelationshipBounds(player, floorOrOptions, capArg) {
    const ps = relPlayerState(true);
    const before = relReadState(ps, true);
    let floor, cap;
    if (floorOrOptions && typeof floorOrOptions === "object" && !Array.isArray(floorOrOptions)) {
        floor = floorOrOptions.floor;
        cap = floorOrOptions.cap;
    } else {
        floor = floorOrOptions;
        cap = capArg;
    }
    if (floor === undefined && cap === undefined)
        throw new Error("Pass (floor, cap) or {floor, cap}");
    const applied = relApplyBounds(ps, floor, cap);
    const after = relReadState(ps, true);
    return {
        before, after, applied,
        verified:after.floor === applied.floor && after.cap === applied.cap
    };
}

function resetRelationshipBounds() {
    const ps = relPlayerState(true);
    const before = relReadState(ps, true);
    gameCall("gameRelResetFloor");
    gameCall("gameRelResetCap");
    const after = relReadState(ps, true);
    return {
        before, after, applied:{floor:0, cap:100},
        verified:after.floor === 0 && after.cap === 100
    };
}

function setRelationshipMeter(player, value, options) {
    options = options ?? {};
    if (typeof options !== "object" || Array.isArray(options))
        throw new TypeError("Expected options object");
    const ps = relPlayerState(true);
    const meter = integer(value, 100, 0);
    const force = Boolean(options.force);
    const reason = relParseHash(options.reason, "reason");
    const before = relReadState(ps, true);
    const applied = {requested:meter};
    relEnsureMutable(ps, before, force, applied);
    let floor = ps.add(REL_OFF_FLOOR).readS32();
    let cap = ps.add(REL_OFF_CAP).readS32();
    if (force) {
        if (meter < floor) {
            gameCall("gameRelSetFloor", meter);
            floor = meter;
            applied.boundsAdjusted = true;
        }
        if (meter > cap) {
            gameCall("gameRelSetCap", meter);
            cap = meter;
            applied.boundsAdjusted = true;
        }
    }
    const expected = Math.min(Math.min(Math.max(meter, floor), cap), 100);
    gameCall("gameRelSetMeter", meter, reason);
    applied.meter = expected;
    if (expected !== meter) applied.clamped = true;
    if (reason) applied.reason = hex(reason);
    const after = relReadState(ps, true);
    return {before, after, applied, verified:after.meter === expected};
}

function setRelationshipMode(player, modeValue, options) {
    options = options ?? {};
    if (typeof options !== "object" || Array.isArray(options))
        throw new TypeError("Expected options object");
    const ps = relPlayerState(true);
    const mode = relParseMode(modeValue);
    const force = Boolean(options.force);
    const before = relReadState(ps, true);
    const applied = {mode};
    relEnsureMutable(ps, before, force, applied);
    gameCall("gameRelSetMode", mode);
    const after = relReadState(ps, true);
    return {before, after, applied, verified:after.mode === mode};
}

function relApplyCharMeter(ps, charInfo, value, force) {
    const val = integer(value, 100, 0);
    const threshold = gameCall("gameRelGetThreshold") | 0;
    const off = charInfo.name === "jason" ? REL_OFF_JASON_METER : REL_OFF_LUCIA_METER;
    if (force) {
        ps.add(off).writeS32(val);
        return {character:charInfo.name, value:val, expected:val, forced:true, threshold};
    }
    if (val > 0 && threshold <= 0) {
        const curMode = ps.add(REL_OFF_MODE).readS32();
        throw new Error("Character sub-meter threshold is 0 in mode " + curMode +
            " (switch to mode 2 or pass {force: true} to write directly)");
    }
    const expected = Math.max(0, Math.min(val, threshold));
    gameCall("gameRelSetCharMeter", charInfo.hash >>> 0, val);
    return {character:charInfo.name, requested:val, value:expected, expected, clamped:expected !== val, threshold};
}

function setRelationshipCharacterMeter(player, character, value, options) {
    options = options ?? {};
    if (typeof options !== "object" || Array.isArray(options))
        throw new TypeError("Expected options object");
    const ps = relPlayerState(true);
    const charInfo = relNormalizeCharHash(character);
    const before = relReadState(ps, true);
    const applied = relApplyCharMeter(ps, charInfo, value, Boolean(options.force));
    const after = relReadState(ps, true);
    const actual = charInfo.name === "jason" ? after.jasonMeter : after.luciaMeter;
    return {before, after, applied, verified:actual === applied.expected};
}

function setRelationshipLocked(player, locked = true) {
    if (typeof locked !== "boolean") throw new TypeError("Expected boolean");
    const ps = relPlayerState(true);
    const before = relReadState(ps, true);
    if (locked) {
        if (!before.locked) gameCall("gameRelLock");
    } else if (before.locked) {
        ps.add(REL_OFF_LOCKED).writeU8(0);
    }
    const after = relReadState(ps, true);
    return {before, after, applied:{locked}, verified:after.locked === locked};
}

function setRelationshipBroken(player, broken = true) {
    if (typeof broken !== "boolean") throw new TypeError("Expected boolean");
    const ps = relPlayerState(true);
    const before = relReadState(ps, true);
    if (broken) {
        if (!before.broken) gameCall("gameRelBreak");
    } else if (before.broken) {
        ps.add(REL_OFF_BROKEN).writeU8(0);
    }
    const after = relReadState(ps, true);
    return {before, after, applied:{broken}, verified:after.broken === broken};
}

function setRelationshipFlags(player, setOrOptions, clearArg) {
    const ps = relPlayerState(true);
    const before = relReadState(ps, true);
    let setMask = 0, clearMask = 0, replaceValue;
    if (setOrOptions && typeof setOrOptions === "object" && !Array.isArray(setOrOptions)) {
        if (setOrOptions.value !== undefined) replaceValue = integer(setOrOptions.value);
        if (setOrOptions.set !== undefined) setMask = integer(setOrOptions.set);
        if (setOrOptions.clear !== undefined) clearMask = integer(setOrOptions.clear);
    } else {
        if (setOrOptions != null) setMask = integer(setOrOptions);
        if (clearArg != null) clearMask = integer(clearArg);
    }
    let expected;
    if (replaceValue !== undefined) {
        const toSet = (replaceValue & ~before.flags) >>> 0;
        const toClear = (before.flags & ~replaceValue) >>> 0;
        if (toSet) gameCall("gameRelOrFlags", toSet);
        if (toClear) gameCall("gameRelClearFlags", toClear);
        expected = replaceValue >>> 0;
    } else {
        if (!setMask && !clearMask) throw new Error("Specify flags to set, clear, or {value}");
        if (setMask) gameCall("gameRelOrFlags", setMask);
        if (clearMask) gameCall("gameRelClearFlags", clearMask);
        expected = ((before.flags | setMask) & ~clearMask) >>> 0;
    }
    const after = relReadState(ps, true);
    return {
        before, after,
        applied:{set:hex(setMask), clear:hex(clearMask), flags:hex(expected)},
        verified:after.flags === expected
    };
}

function applyRelationshipDelta(player, deltaHash, pairHash) {
    const ps = relPlayerState(true);
    const before = relReadState(ps, true);
    const first = relParseHash(deltaHash, "deltaHash");
    if (!first) throw new RangeError("Expected non-zero delta hash or ASCII name");
    const hasPair = pairHash !== undefined && pairHash !== null;
    const second = hasPair ? relParseHash(pairHash, "pairHash") : 0;
    if (hasPair) gameCall("gameRelApplyPairDelta", first, second);
    else gameCall("gameRelApplyDelta", first);
    const after = relReadState(ps, true);
    return {
        before, after,
        applied:hasPair ? {kind:"pair", hash1:hex(first), hash2:hex(second)} : {kind:"single", hash:hex(first)},
        delta:after.meter - before.meter,
        verified:true
    };
}

function setRelationship(player, meterOrOptions) {
    const opts = typeof meterOrOptions === "number" ? {meter:meterOrOptions} : meterOrOptions;
    if (!opts || typeof opts !== "object" || Array.isArray(opts))
        throw new TypeError("Expected meter (0..100) or options object");
    const ps = relPlayerState(true);
    const before = relReadState(ps, true);
    const force = Boolean(opts.force);
    const applied = {};
    let verified = true;

    const wantsMeterOrMode = opts.meter !== undefined || opts.mode !== undefined;
    // 1. Clear broken / locked first when requested or forced so native SetMode/SetMeter succeed.
    if (opts.broken === false) {
        if (before.broken) {
            ps.add(REL_OFF_BROKEN).writeU8(0);
            applied.unbroken = true;
        }
        applied.broken = false;
    }
    if (opts.locked === false) {
        if (before.locked) {
            ps.add(REL_OFF_LOCKED).writeU8(0);
            applied.unlocked = true;
        }
        applied.locked = false;
    }
    if (wantsMeterOrMode) {
        const curBroken = ps.add(REL_OFF_BROKEN).readU8() !== 0;
        const curLocked = ps.add(REL_OFF_LOCKED).readU8() !== 0;
        relEnsureMutable(ps, {broken:curBroken, locked:curLocked}, force, applied);
    }

    // 2. Bounds (before SetMeter so clamping matches the new floor/cap).
    if (opts.resetBounds) {
        gameCall("gameRelResetFloor");
        gameCall("gameRelResetCap");
        applied.bounds = {floor:0, cap:100, reset:true};
    }
    if (opts.floor !== undefined || opts.cap !== undefined) {
        applied.bounds = relApplyBounds(ps, opts.floor, opts.cap);
    }

    // 3. Mode (before character sub-meters because PlayerState_SetMode zeroes sub-meters).
    let expectedMode = null;
    if (opts.mode !== undefined) {
        expectedMode = relParseMode(opts.mode);
        gameCall("gameRelSetMode", expectedMode);
        applied.mode = expectedMode;
    }

    // 4. Meter (before character sub-meters because PlayerState_SetMeter zeroes sub-meters).
    let expectedMeter = null;
    if (opts.meter !== undefined) {
        const req = integer(opts.meter, 100, 0);
        const reason = relParseHash(opts.reason, "reason");
        let floor = ps.add(REL_OFF_FLOOR).readS32();
        let cap = ps.add(REL_OFF_CAP).readS32();
        if (force && opts.floor === undefined && req < floor) {
            gameCall("gameRelSetFloor", req);
            floor = req;
            applied.boundsAdjusted = true;
        }
        if (force && opts.cap === undefined && req > cap) {
            gameCall("gameRelSetCap", req);
            cap = req;
            applied.boundsAdjusted = true;
        }
        expectedMeter = Math.min(Math.min(Math.max(req, floor), cap), 100);
        gameCall("gameRelSetMeter", req, reason);
        applied.meter = expectedMeter;
        if (expectedMeter !== req) applied.meterClamped = true;
        if (reason) applied.reason = hex(reason);
    }

    // 5. Per-character sub-meters (after SetMode / SetMeter so they aren't zeroed).
    let expectedJason = null, expectedLucia = null;
    if (opts.jasonMeter !== undefined) {
        const res = relApplyCharMeter(ps, {name:"jason", hash:REL_HASH_JASON}, opts.jasonMeter, force);
        expectedJason = res.expected;
        applied.jasonMeter = res.expected;
    }
    if (opts.luciaMeter !== undefined) {
        const res = relApplyCharMeter(ps, {name:"lucia", hash:REL_HASH_LUCIA}, opts.luciaMeter, force);
        expectedLucia = res.expected;
        applied.luciaMeter = res.expected;
    }

    // 6. Flags.
    let expectedFlags = null;
    if (opts.flags !== undefined && (opts.setFlags !== undefined || opts.clearFlags !== undefined))
        throw new Error("Specify either flags or setFlags/clearFlags, not both");
    if (opts.flags !== undefined || opts.setFlags !== undefined || opts.clearFlags !== undefined) {
        const curFlags = ps.add(REL_OFF_FLAGS).readU32();
        if (opts.flags !== undefined) {
            const val = integer(opts.flags);
            const toSet = (val & ~curFlags) >>> 0;
            const toClear = (curFlags & ~val) >>> 0;
            if (toSet) gameCall("gameRelOrFlags", toSet);
            if (toClear) gameCall("gameRelClearFlags", toClear);
            expectedFlags = val >>> 0;
        } else {
            const setM = opts.setFlags != null ? integer(opts.setFlags) : 0;
            const clrM = opts.clearFlags != null ? integer(opts.clearFlags) : 0;
            if (setM) gameCall("gameRelOrFlags", setM);
            if (clrM) gameCall("gameRelClearFlags", clrM);
            expectedFlags = ((curFlags | setM) & ~clrM) >>> 0;
        }
        applied.flags = hex(expectedFlags);
    }

    // 7. Temperament (optional {jason?, lucia?, both?} sub-object).
    if (opts.temperament !== undefined) {
        if (!opts.temperament || typeof opts.temperament !== "object" || Array.isArray(opts.temperament))
            throw new TypeError("Expected temperament object {jason?, lucia?}");
        applied.temperament = {};
        for (const [who, spec] of Object.entries(opts.temperament)) {
            if (spec === undefined) continue;
            const targets = relResolveTempTargets(ps, who);
            for (const target of targets) {
                const res = relApplyTempOne(ps, target, spec);
                applied.temperament[target.name ?? hex(target.key)] = res.applied;
                if (!res.verified) verified = false;
            }
        }
    }

    // 8. Lock / Break applied last so they don't block earlier setters.
    if (opts.locked === true) {
        if (ps.add(REL_OFF_LOCKED).readU8() === 0) gameCall("gameRelLock");
        applied.locked = true;
    }
    if (opts.broken === true) {
        if (ps.add(REL_OFF_BROKEN).readU8() === 0) gameCall("gameRelBreak");
        applied.broken = true;
    }

    if (!Object.keys(applied).length)
        throw new Error("No relationship parameters specified");

    const after = relReadState(ps, true);
    if (opts.broken === true) {
        if (!after.broken || after.meter !== 0 || after.mode !== 0) verified = false;
    } else {
        if (opts.broken === false && after.broken) verified = false;
        if (expectedMode !== null && after.mode !== expectedMode) verified = false;
        if (expectedMeter !== null && after.meter !== expectedMeter) verified = false;
        if (expectedJason !== null && after.jasonMeter !== expectedJason) verified = false;
        if (expectedLucia !== null && after.luciaMeter !== expectedLucia) verified = false;
    }
    if (opts.locked !== undefined && after.locked !== opts.locked) verified = false;
    if (applied.bounds && (after.floor !== applied.bounds.floor || after.cap !== applied.bounds.cap)) verified = false;
    if (expectedFlags !== null && after.flags !== expectedFlags) verified = false;
    return {before, after, applied, verified};
}
