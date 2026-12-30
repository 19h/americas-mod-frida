// Health, invincibility, stamina, focus/deadeye, detection/stealth, and weapon ammo controls.
// See command-evidence.md for the verified native routines and component offsets.
const combat = PROFILE.commands.combat;

let invincibleLock = false;
let invincibleTrack = null;       // {handle, hadBit}
let vehicleInvincibleLock = false;
let trackedVehicle = null;        // {handle, hadBit}
let staminaLock = false;
let staminaTrack = null;          // {handle, hadBit}
let focusLock = false;
let focusTrack = null;            // {handle, slots:[{address, hadFlag}]}
let detectionLock = false;
let detectionTrack = null;        // {handle, hadFlag, ignoreBits, suppressed}
let crimeListener = null;
let suppressedCrimes = 0;
let clipFreezeLock = false;
let clipTrack = null;             // {handle, hadBit}
let ammoFreezeLock = false;
let ammoTrack = null;             // {handle, hadFlag}
let combatError = null;

function combatActive() {
    return invincibleLock || vehicleInvincibleLock || staminaLock || focusLock ||
        detectionLock || clipFreezeLock || ammoFreezeLock;
}

function combatStatus() {
    return {
        invincibleLock,
        vehicleInvincibleLock,
        infiniteStaminaLock: staminaLock,
        infiniteFocusLock: focusLock,
        detectionDisabled: detectionLock,
        crimeHookActive: !!crimeListener,
        suppressedCrimes,
        ammoFreeze: clipFreezeLock && ammoFreezeLock,
        infiniteClipLock: clipFreezeLock,
        infiniteAmmoLock: ammoFreezeLock,
        combatError
    };
}

// Anti-tamper boolean encoding matching sub_140CDFBB0 / sub_144BE0ED0 / sub_1414F2070.
// Special abilities use the same scheme with other rotations (sub_144515150).
function decodeAntiTamperBool(encoded, salt, saltRotation = 1, rotation = 5) {
    const k = ((salt << saltRotation) | (salt >>> (8 - saltRotation))) & 0xff;
    let x = (encoded ^ k) & 0xff;
    x = ((x << 4) | (x >>> 4)) & 0xff;
    const s = (k & 3) + rotation;
    x = ((x << s) | (x >>> (8 - s))) & 0xff;
    return (x & 1) === 0;
}
function encodeAntiTamperBool(flag, salt, saltRotation = 1, rotation = 5) {
    const k = ((salt << saltRotation) | (salt >>> (8 - saltRotation))) & 0xff;
    const raw = flag ? 0xef : 0xff;
    const s = (k & 3) + rotation;
    const r = ((raw >>> s) | (raw << (8 - s))) & 0xff;
    return (k ^ r) & 0xff;
}

// ---- Ped config flags (CPedScriptDataComponent, ped slot 64) ----
function scriptDataPointer(ped) {
    const [slot, permOff, frameOff, dirtyOff] = combat.scriptData;
    const c = ped.component("ped", slot);
    if (!c || c.stride < dirtyOff + 1 || c.stride < frameOff + 140 || c.stride < permOff + 140) return null;
    return ptr(c.address);
}
function readConfigFlagBits(ped, flagId) {
    const [, permOff, frameOff] = combat.scriptData;
    const p = scriptDataPointer(ped);
    if (!p) return {present:false, permanent:false, frame:false, active:false};
    const wordOff = (flagId >>> 5) * 4, mask = (1 << (flagId & 31)) >>> 0;
    const permanent = (p.add(permOff + wordOff).readU32() & mask) !== 0;
    const frame = (p.add(frameOff + wordOff).readU32() & mask) !== 0;
    return {present:true, permanent, frame, active:permanent || frame};
}
function writePermanentConfigFlag(ped, flagId, enabled, ensureNative) {
    const [, permOff, , dirtyOff] = combat.scriptData;
    let p = scriptDataPointer(ped);
    if (!p && ensureNative) {
        gameCall("gamePedScriptData", ped.ptr);
        p = scriptDataPointer(ped);
    }
    if (!p) return false;
    const wordOff = (flagId >>> 5) * 4, mask = (1 << (flagId & 31)) >>> 0;
    const at = p.add(permOff + wordOff);
    const cur = at.readU32();
    const next = enabled ? ((cur | mask) >>> 0) : ((cur & ~mask) >>> 0);
    if (next !== cur) at.writeU32(next);
    if (enabled) p.add(dirtyOff).writeU8(p.add(dirtyOff).readU8() | 1);
    return true;
}

// ---- Health, invincibility and stamina ----
function resolveOptionalEntity(player, handle) {
    if (handle === undefined || handle === null) {
        if (!player?.alive()) throw new Error("Local player unavailable");
        return player;
    }
    return commandTarget(handle);
}
function readHealth(entity) {
    if (!entity?.alive()) return null;
    const hp = entity.health();
    const proofs = entity.proofs();
    const base = {
        handle:entity.handle,
        type:entity.kind,
        className:entity.className,
        ...(hp ?? (entity instanceof CVehicle
            ? {current:K.VEHICLE_MAX_HEALTH, max:K.VEHICLE_MAX_HEALTH, damageFraction:0}
            : {current:null, max:null})),
        invincible:proofs.invincible,
        proofFlags:proofs.flags,
        proofFrameFlags:proofs.frameFlags
    };
    if (entity instanceof CPed) base.stamina = attempt(() => entity.stamina());
    return base;
}
function getHealth(handle) {
    const entity = handle === undefined || handle === null
        ? entities.player() : entities.resolve(integer(handle));
    return entities.read(entity, e => readHealth(e));
}

function setHealth(player, value, handle) {
    if (typeof value !== "number" || !Number.isFinite(value) || value < 0 || value > 1e6)
        throw new RangeError("Expected finite health in 0..1000000");
    const target = resolveOptionalEntity(player, handle);
    const before = readHealth(target);
    if (target instanceof CPed) {
        gameCall("gamePedSetHealth", target.ptr, value, 0);
    } else if (target instanceof CVehicle) {
        const damage = vehicleDamage(target);
        if (!damage) throw new Error("Vehicle damage component unavailable");
        const fraction = Math.max(0, Math.min(1, 1 - value / K.VEHICLE_MAX_HEALTH));
        damage.at("damageFraction").writeFloat(Math.fround(fraction));
        if (value >= K.VEHICLE_MAX_HEALTH) gameCall("gameVehResetDamage", target.ptr, 0, 0, 0);
    } else {
        const c = target.component("shared", shared.COMP_HEALTH);
        if (!c || c.stride < O.healthBlock + 8) throw new Error("Entity health component unavailable");
        const pool = ptr(c.address).add(O.healthBlock).readPointer();
        if (pool.isNull()) throw new Error("Entity health pool unavailable");
        gameCall("gameAttrPoolSet", pool, value, 0);
    }
    const after = readHealth(target);
    return {
        handle:target.handle,
        type:target.kind,
        className:target.className,
        requested:value,
        before:before?.current ?? null,
        after:after?.current ?? null,
        health:after
    };
}

function heal(player, handle) {
    const target = resolveOptionalEntity(player, handle);
    const before = readHealth(target);
    if (target instanceof CPed) {
        gameCall("gamePedRefillHealth", target.ptr);
    } else if (target instanceof CVehicle) {
        const damage = vehicleDamage(target);
        if (damage) damage.at("damageFraction").writeFloat(0);
        gameCall("gameVehResetDamage", target.ptr, 0, 0, 0);
    } else {
        const c = target.component("shared", shared.COMP_HEALTH);
        if (!c || c.stride < O.healthBlock + 8) throw new Error("Entity health component unavailable");
        const pool = ptr(c.address).add(O.healthBlock).readPointer();
        if (pool.isNull()) throw new Error("Entity health pool unavailable");
        gameCall("gameAttrPoolRefill", pool);
    }
    const after = readHealth(target);
    return {
        handle:target.handle,
        type:target.kind,
        className:target.className,
        before:before?.current ?? null,
        after:after?.current ?? null,
        health:after
    };
}

function setEntityProofBit(entity, enabled) {
    const [, , , bit] = combat.proof;
    gameCall("gameEntityProof", entity.ptr, bit, enabled ? 1 : 0);
    if (enabled && entity instanceof CVehicle) gameCall("gameVehResetDamage", entity.ptr, 0, 0, 0);
}
function restoreProofDirect(entity, hadBit) {
    const [id, permOff, , bit] = combat.proof;
    const mask = (1 << bit) >>> 0;
    const c = entity.component("shared", id);
    if (!c || c.stride < permOff + 4) return;
    const at = ptr(c.address).add(permOff);
    const cur = at.readU32();
    at.writeU32(hadBit ? ((cur | mask) >>> 0) : ((cur & ~mask) >>> 0));
}

function invincible(player, enabled = true, handle) {
    if (typeof enabled !== "boolean") throw new TypeError("Expected boolean");
    if (handle !== undefined && handle !== null) {
        const target = commandTarget(handle);
        setEntityProofBit(target, enabled);
        const proofs = target.proofs();
        return {handle:target.handle, className:target.className, enabled,
                invincible:proofs.invincible, proofFlags:proofs.flags, locked:invincibleLock};
    }
    if (enabled) {
        if (!invincibleTrack || invincibleTrack.handle !== player.handle)
            invincibleTrack = {handle:player.handle, hadBit:player.proofs().invincible};
        invincibleLock = true;
        setEntityProofBit(player, true);
    } else {
        invincibleLock = false;
        invincibleTrack = null;
        setEntityProofBit(player, false);
    }
    const proofs = player.proofs();
    return {handle:player.handle, className:player.className, enabled,
            invincible:proofs.invincible, proofFlags:proofs.flags, locked:invincibleLock};
}

function releaseTrackedVehicle(useNative) {
    if (!trackedVehicle) return;
    const prev = entities.resolve(trackedVehicle.handle);
    const hadBit = trackedVehicle.hadBit;
    trackedVehicle = null;
    if (prev instanceof CVehicle && prev.alive()) {
        if (useNative) setEntityProofBit(prev, hadBit);
        else restoreProofDirect(prev, hadBit);
    }
}
function syncVehicleInvincible(player) {
    const v = player.vehicle();
    if (trackedVehicle && (!v || v.handle !== trackedVehicle.handle)) releaseTrackedVehicle(true);
    if (!v || !v.alive()) return null;
    if (!trackedVehicle) trackedVehicle = {handle:v.handle, hadBit:v.proofs().invincible};
    if (!v.proofs().invincible) setEntityProofBit(v, true);
    return v;
}
function vehicleInvincible(player, enabled = true) {
    if (typeof enabled !== "boolean") throw new TypeError("Expected boolean");
    vehicleInvincibleLock = enabled;
    if (enabled) {
        const v = syncVehicleInvincible(player);
        const proofs = v ? v.proofs() : {flags:0, frameFlags:0, invincible:false};
        return {enabled:true, vehicle:v?.handle ?? null, invincible:proofs.invincible, proofFlags:proofs.flags};
    }
    const current = player.vehicle();
    const hadTracked = trackedVehicle?.handle ?? null;
    releaseTrackedVehicle(true);
    if (current?.alive() && current.handle !== hadTracked) setEntityProofBit(current, false);
    const proofs = current?.alive() ? current.proofs() : {flags:0, frameFlags:0, invincible:false};
    return {enabled:false, vehicle:current?.handle ?? null, invincible:proofs.invincible, proofFlags:proofs.flags};
}

function staminaPoolPointer(ped) {
    const c = ped.componentView("ped", pedSlots.PEDC_STAMINA, "CPedStaminaComponent");
    return c ? c.at("pool") : null;
}
function refillStamina(player) {
    const pool = staminaPoolPointer(player);
    if (!pool) throw new Error("Stamina component unavailable");
    gameCall("gameAttrPoolRefill", pool);
    return {handle:player.handle, stamina:player.stamina()};
}
function infiniteStamina(player, enabled = true) {
    if (typeof enabled !== "boolean") throw new TypeError("Expected boolean");
    const [, , , , staminaFlag] = combat.scriptData;
    if (enabled) {
        if (!staminaTrack || staminaTrack.handle !== player.handle)
            staminaTrack = {handle:player.handle, hadBit:readConfigFlagBits(player, staminaFlag).permanent};
        staminaLock = true;
        gameCall("gamePedConfigFlag", player.ptr, staminaFlag, 1);
        const pool = staminaPoolPointer(player);
        if (pool) gameCall("gameAttrPoolRefill", pool);
    } else {
        staminaLock = false;
        staminaTrack = null;
        gameCall("gamePedConfigFlag", player.ptr, staminaFlag, 0);
    }
    return {
        handle:player.handle,
        enabled,
        locked:staminaLock,
        flagSet:readConfigFlagBits(player, staminaFlag).active,
        stamina:player.stamina()
    };
}

// ---- Special abilities: focus vision (id 9) and deadeye (id 2) ----
const abilityNames = {2:"deadeye", 9:"focus"};
function abilitySlots(ped) {
    const [id, count] = combat.ability;
    const c = ped.componentView("ped", id, "CPedSpecialAbilityComponent");
    return sequence(count, slot => {
        const p = c?.get("abilities", slot);
        if (!p || p.isNull()) return null;
        // The game replaces these objects when a character's ability changes.
        const ability = view("CSpecialAbility", p);
        return ability.get("slot") === slot && ability.get("owner").equals(ped.ptr) ? ability : null;
    });
}
function abilityFlag(ability) {
    const [, , , , , saltRotation, rotation] = combat.ability;
    return decodeAntiTamperBool(ability.get("infinite_enc"), ability.get("infinite_salt"), saltRotation, rotation);
}
function readFocus(ped) {
    const [, , activeBit, sharedBit, dataInfiniteBit] = combat.ability;
    const slots = ped?.alive() ? abilitySlots(ped) : [];
    return {
        handle:ped?.handle ?? null,
        enabled:focusLock,
        abilities:slots.flatMap((ability, slot) => {
            if (!ability) return [];
            const id = ability.get("id"), data = ability.follow("data", "CSpecialAbilityData");
            const meter = ability.get("state_flags") & sharedBit && slots[0] ? slots[0] : ability;
            const {current, max} = attribute(meter.get("pool"));
            return [{
                slot, id, name:abilityNames[id] ?? null,
                active:(ability.get("active_flags") & activeBit) !== 0,
                infinite:abilityFlag(ability) || !!data && (data.get("flags") & dataInfiniteBit) !== 0 ||
                    slot > 0 && !!slots[0] && abilityFlag(slots[0]),
                meter:{current, max},
                secondsLeft:ability.get("seconds_left"),
                lastEndReason:hex(ability.get("end_reason"))
            }];
        })
    };
}
function focusStatus() {
    const player = entities.player();
    return player ? entities.read(player, readFocus) ?? readFocus(null) : readFocus(null);
}
function holdInfiniteFocus(player) {
    if (focusTrack?.handle !== player.handle) {
        // A character switch leaves the previous ped and its abilities alive.
        attempt(restoreFocusDirect);
        focusTrack = {handle:player.handle, slots:[]};
    }
    const {slots} = focusTrack;
    abilitySlots(player).forEach((ability, slot) => {
        if (!ability) return;
        const at = address(ability.ptr), infinite = abilityFlag(ability);
        // A flag the game cleared in the meantime stays cleared on restore.
        if (!infinite || slots[slot]?.address !== at) slots[slot] = {address:at, hadFlag:infinite};
        if (!infinite) gameCall("gameAbilityInfinite", player.ptr, slot, 1);
    });
}
// Runs outside an app frame too, so it writes the encoded byte without a native call.
function restoreFocusDirect() {
    const [, , , , , saltRotation, rotation] = combat.ability;
    const ped = focusTrack && entities.resolve(focusTrack.handle);
    if (!ped?.alive()) return;
    abilitySlots(ped).forEach((ability, slot) => {
        const saved = focusTrack.slots[slot];
        if (!ability || !saved || saved.address !== address(ability.ptr)) return;
        ability.at("infinite_enc").writeU8(encodeAntiTamperBool(
            saved.hadFlag, ability.get("infinite_salt"), saltRotation, rotation));
    });
}
function infiniteFocus(player, enabled = true) {
    if (typeof enabled !== "boolean") throw new TypeError("Expected boolean");
    if (enabled) {
        holdInfiniteFocus(player);
        gameCall("gameAbilityRefill", player.ptr);
        focusLock = true;
    } else {
        const current = focusTrack?.handle === player.handle, saved = current ? focusTrack.slots : [];
        if (!current) attempt(restoreFocusDirect);
        focusLock = false;
        focusTrack = null;
        abilitySlots(player).forEach((ability, slot) => {
            if (!ability) return;
            const keep = saved[slot]?.address === address(ability.ptr) && saved[slot].hadFlag;
            gameCall("gameAbilityInfinite", player.ptr, slot, keep ? 1 : 0);
        });
    }
    return readFocus(player);
}
function refillFocus(player) {
    if (!abilitySlots(player).some(Boolean)) throw new Error("Special ability unavailable");
    gameCall("gameAbilityRefill", player.ptr);
    return readFocus(player);
}

// ---- Detection, stealth, ignore player and crime/witness suppression ----
function wantedPointer(ped) {
    const [, , ignoreOff, , , , floatOff] = combat.detection;
    const c = ped.component("ped", pedSlots.PEDC_WANTED);
    if (!c || c.stride < Math.max(ignoreOff + 1, floatOff + 4)) return null;
    return ptr(c.address);
}
function stealthTrackerPointer(ped) {
    const [ptrOff] = combat.stealth;
    const c = ped.component("ped", pedSlots.PEDC_PLAYER);
    if (!c || c.stride < ptrOff + Process.pointerSize) return null;
    const tracker = ptr(c.address).add(ptrOff).readPointer();
    return tracker.isNull() ? null : tracker;
}
function readDetection(ped) {
    const [, , , , , awarenessFlag] = combat.scriptData;
    const [suppressOff, suppressMask, ignoreOff, everyoneMask, policeMask, activeLevelOff] = combat.detection;
    const [, countOff, detectedOff, alertOff] = combat.stealth;
    if (!ped?.alive()) {
        return {
            handle:null,
            enabled:detectionLock,
            crimeHookActive:!!crimeListener,
            suppressedCrimes,
            ignorePerception:false,
            everyoneIgnore:false,
            policeIgnore:false,
            crimesSuppressed:false,
            wantedLevel:null,
            wantedPoints:null,
            activeWantedLevel:null,
            stealth:null
        };
    }
    const w = wantedPointer(ped);
    const ignoreByte = w ? w.add(ignoreOff).readU8() : 0;
    const suppressDword = w ? w.add(suppressOff).readU32() : 0;
    const wView = ped.wanted();
    const tracker = attempt(() => stealthTrackerPointer(ped));
    const stealth = tracker ? attempt(() => ({
        trackedCount:tracker.add(countOff).readU16(),
        detected:tracker.add(detectedOff).readU8() !== 0,
        alert:tracker.add(alertOff).readU8() !== 0
    })) : null;
    return {
        handle:ped.handle,
        enabled:detectionLock,
        crimeHookActive:!!crimeListener,
        suppressedCrimes,
        ignorePerception:readConfigFlagBits(ped, awarenessFlag).active,
        everyoneIgnore:(ignoreByte & everyoneMask) !== 0,
        policeIgnore:(ignoreByte & policeMask) !== 0,
        crimesSuppressed:(suppressDword & suppressMask) !== 0,
        wantedLevel:wView?.level ?? null,
        wantedPoints:wView?.points ?? null,
        activeWantedLevel:w ? w.add(activeLevelOff).readS32() : null,
        stealth
    };
}
function detectionStatus() {
    const player = entities.player();
    return player ? entities.read(player, p => readDetection(p)) ?? readDetection(null) : readDetection(null);
}

function attachCrimeVeto() {
    if (crimeListener) return;
    const target = checkedCode("gameCrimeSubmit");
    const [typeOff, perpOff] = combat.crime;
    const listener = Interceptor.attach(target, {
        onEnter() {
            if (crimeListener !== listener || !detectionLock) return;
            try {
                const crime = this.context.rcx;
                if (crime.isNull()) return;
                if (crime.add(typeOff).readU32() === 0) return;
                const player = entities.player();
                if (!player?.alive()) return;
                if (crime.add(perpOff).readU32() !== player.handle) return;
                crime.add(typeOff).writeU32(0);
                ++suppressedCrimes;
            } catch (e) { combatError = e.message; }
        }
    });
    crimeListener = listener;
}
function detachCrimeVeto() {
    const listener = crimeListener;
    crimeListener = null;
    listener?.detach();
}
function applyDetectionState(player, clearWantedNow) {
    const [, , , , , awarenessFlag] = combat.scriptData;
    const [suppressOff, suppressMask, ignoreOff, everyoneMask, policeMask] = combat.detection;
    const [, , detectedOff, alertOff] = combat.stealth;
    const ignoreMask = everyoneMask | policeMask;
    const w = wantedPointer(player);
    if (!detectionTrack || detectionTrack.handle !== player.handle) {
        detectionTrack = {
            handle:player.handle,
            hadFlag:readConfigFlagBits(player, awarenessFlag).permanent,
            ignoreBits:w ? (w.add(ignoreOff).readU8() & ignoreMask) : 0,
            suppressed:w ? ((w.add(suppressOff).readU32() & suppressMask) !== 0) : false
        };
    }
    writePermanentConfigFlag(player, awarenessFlag, true, true);
    if (w) {
        const cur = w.add(ignoreOff).readU8();
        if ((cur & ignoreMask) !== ignoreMask) w.add(ignoreOff).writeU8(cur | ignoreMask);
        if ((w.add(suppressOff).readU32() & suppressMask) === 0) gameCall("gameSuppressCrimes", player.ptr, 1);
        const wView = player.wanted();
        if (clearWantedNow || (wView && (wView.level > 0 || wView.points > 0)))
            gameCall("gameWantedClear", w, 1);
    }
    const tracker = attempt(() => stealthTrackerPointer(player));
    if (tracker) {
        if (tracker.add(detectedOff).readU8()) tracker.add(detectedOff).writeU8(0);
        if (tracker.add(alertOff).readU8()) tracker.add(alertOff).writeU8(0);
    }
}
function restoreDetectionState(player, useNative) {
    const [, , , , , awarenessFlag] = combat.scriptData;
    const [suppressOff, suppressMask, ignoreOff, everyoneMask, policeMask] = combat.detection;
    const ignoreMask = everyoneMask | policeMask;
    const saved = detectionTrack && detectionTrack.handle === player.handle ? detectionTrack : null;
    const wantFlag = saved ? saved.hadFlag : false;
    const wantIgnore = saved ? saved.ignoreBits : 0;
    const wantSuppressed = saved ? saved.suppressed : false;
    writePermanentConfigFlag(player, awarenessFlag, wantFlag, false);
    const w = wantedPointer(player);
    if (w) {
        const cur = w.add(ignoreOff).readU8();
        w.add(ignoreOff).writeU8((cur & ~ignoreMask) | wantIgnore);
        if (useNative) {
            gameCall("gameSuppressCrimes", player.ptr, wantSuppressed ? 1 : 0);
        } else {
            const d = w.add(suppressOff).readU32();
            w.add(suppressOff).writeU32(wantSuppressed ? ((d | suppressMask) >>> 0) : ((d & ~suppressMask) >>> 0));
        }
    }
}
function disableDetection(player, enabled = true) {
    if (typeof enabled !== "boolean") throw new TypeError("Expected boolean");
    if (enabled) {
        detectionLock = true;
        try { attachCrimeVeto(); }
        catch (e) { detectionLock = false; throw e; }
        applyDetectionState(player, true);
    } else {
        detectionLock = false;
        detachCrimeVeto();
        restoreDetectionState(player, true);
        detectionTrack = null;
    }
    return readDetection(player);
}

// ---- Weapons, reload and ammo freeze ----
function pedInventoryObject(ped, strictLocal) {
    if (strictLocal) return moneyInventory(ped);
    const [ownerOff, invOff] = PROFILE.commands.cash.component;
    const entry = ped.component("ped", pedSlots.PEDC_INVENTORY);
    if (!entry || entry.stride < invOff + Process.pointerSize) return null;
    const component = ptr(entry.address), inv = component.add(invOff).readPointer();
    if (inv.isNull()) return null;
    const owner = component.add(ownerOff).readPointer().and(ptr("0xfffffffffffffff0"));
    if (!owner.equals(ped.ptr)) return null;
    return inv;
}
function readInventoryAmmoFlags(inv) {
    if (!inv) return {infiniteClip:false, infiniteAmmo:false};
    const [encOff, saltOff, clipOff] = combat.inventoryAmmo;
    const encoded = inv.add(encOff).readU8(), salt = inv.add(saltOff).readU8();
    const infiniteClip = (inv.add(clipOff).readU8() & 1) !== 0;
    const infiniteAmmo = decodeAntiTamperBool(encoded, salt);
    return {infiniteClip, infiniteAmmo};
}
function writeInfiniteClipFlag(inv, enabled) {
    const [, , clipOff] = combat.inventoryAmmo;
    const at = inv.add(clipOff), cur = at.readU8();
    at.writeU8(enabled ? (cur | 1) : (cur & ~1));
}
function writeInfiniteAmmoFlag(inv, enabled) {
    const [encOff, saltOff] = combat.inventoryAmmo;
    const salt = inv.add(saltOff).readU8();
    inv.add(encOff).writeU8(encodeAntiTamperBool(enabled, salt));
}

function equippedWeapon(ped, preferredSlot) {
    const [equipSlotId, arrayBase, holderOff, slotStride, slotCount, objHandleOff, objWeaponSlot, weaponPtrOff] = combat.weapon;
    const comp = ped.component("ped", equipSlotId);
    if (!comp || comp.stride < arrayBase + slotCount * slotStride) return null;
    const base = ptr(comp.address);
    const indices = preferredSlot === undefined
        ? sequence(slotCount, i => i)
        : [integer(preferredSlot, slotCount - 1)];
    for (const i of indices) {
        const holder = base.add(arrayBase + i * slotStride + holderOff).readPointer();
        if (holder.isNull()) continue;
        const objHandle = holder.add(objHandleOff).readU32();
        if (objHandle === 0x1ffff) continue;
        const obj = entities.resolve(objHandle);
        if (!(obj instanceof CObject) || !obj.alive()) continue;
        const wComp = obj.component("object", objWeaponSlot);
        if (!wComp || wComp.stride < weaponPtrOff + Process.pointerSize) continue;
        const weaponPtr = ptr(wComp.address).add(weaponPtrOff).readPointer();
        if (weaponPtr.isNull()) continue;
        return {equipSlot:i, objectHandle:obj.handle, weapon:view("CWeapon", weaponPtr)};
    }
    return null;
}

function readWeaponAmmo(ped, useNative, slot) {
    const inv = attempt(() => pedInventoryObject(ped, false));
    const flags = inv ? attempt(() => readInventoryAmmoFlags(inv)) ?? {infiniteClip:false, infiniteAmmo:false}
        : {infiniteClip:false, infiniteAmmo:false};
    const eq = attempt(() => equippedWeapon(ped, slot));
    const locks = {
        ammoFreeze:clipFreezeLock && ammoFreezeLock,
        clipFreezeLock,
        ammoFreezeLock
    };
    if (!eq) {
        return {
            handle:ped.handle,
            equipped:false,
            equipSlot:null,
            objectHandle:null,
            weaponAddress:null,
            weaponHash:null,
            clip:null,
            clipSize:null,
            reserve:null,
            total:null,
            state:null,
            slotIndex:null,
            ...flags,
            ...locks
        };
    }
    const w = eq.weapon;
    const hasSlots = (w.get("flags", 3) & 2) !== 0;
    const clipSize = w.get("clip_size");
    const state = w.get("state");
    const slotIndex = w.get("ammo_slot_index");
    const slotCount = w.get("ammo_slot_count");
    let clip = 0, storedTotal = 0;
    if (hasSlots) {
        const slots = w.get("ammo_slots");
        if (!slots.isNull() && slotIndex >= 0 && slotIndex < slotCount) {
            const rec = view("WAmmoSlot", slots, slotIndex);
            clip = rec.get("clip_ammo");
            storedTotal = rec.get("cap");
        }
    } else {
        storedTotal = w.get("cap_no_slots");
    }
    let reserve = Math.max(0, storedTotal - clip);
    let total = storedTotal;
    if (useNative) {
        reserve = gameCall("gameWeaponGetReserve", w.ptr, 0xffffffff) | 0;
        total = gameCall("gameWeaponGetTotal", w.ptr, 0xffffffff) | 0;
    }
    const weaponHash = attempt(() => {
        const item = w.get("item");
        if (item.isNull()) return null;
        const item2 = item.add(40).readPointer();
        return item2.isNull() ? null : hex(item2.add(32).readU32());
    });
    return {
        handle:ped.handle,
        equipped:true,
        equipSlot:eq.equipSlot,
        objectHandle:eq.objectHandle,
        weaponAddress:address(w.ptr),
        weaponHash,
        clip,
        clipSize,
        reserve,
        total,
        state,
        slotIndex:hasSlots ? slotIndex : null,
        ...flags,
        ...locks
    };
}

function getAmmo(handle) {
    const entity = handle === undefined || handle === null
        ? entities.player() : entities.resolve(integer(handle));
    if (!(entity instanceof CPed)) return null;
    return entities.read(entity, p => readWeaponAmmo(p, false));
}

function requireEquippedWeapon(player) {
    const eq = equippedWeapon(player);
    if (!eq) throw new Error("No equipped weapon");
    return eq;
}

function reloadAmmo(player, count) {
    const eq = requireEquippedWeapon(player);
    const amount = count === undefined || count === null ? 0xffffffff : integer(count, 0x7fff, 1);
    const before = readWeaponAmmo(player, true, eq.equipSlot);
    const ret = gameCall("gameWeaponReload", eq.weapon.ptr, 0xffffffff, 1, amount);
    const after = readWeaponAmmo(player, true, eq.equipSlot);
    return {
        ...after,
        reloaded:(ret & 0xff) !== 0,
        before:{clip:before.clip, reserve:before.reserve, total:before.total},
        after:{clip:after.clip, reserve:after.reserve, total:after.total}
    };
}

function setClipAmmo(player, amount) {
    amount = integer(amount, 0x7fff, 0);
    const eq = requireEquippedWeapon(player);
    const before = readWeaponAmmo(player, true, eq.equipSlot);
    gameCall("gameWeaponSetClip", eq.weapon.ptr, amount, 0xffffffff);
    const after = readWeaponAmmo(player, true, eq.equipSlot);
    return {...after, requested:amount, before:before.clip, after:after.clip};
}

function setAmmo(player, total, clip) {
    total = integer(total, 0x7fff, 0);
    if (clip !== undefined && clip !== null) clip = integer(clip, 0x7fff, 0);
    const eq = requireEquippedWeapon(player);
    const before = readWeaponAmmo(player, true, eq.equipSlot);
    gameCall("gameWeaponSetTotal", eq.weapon.ptr, total, 0xffffffff);
    if (clip !== undefined && clip !== null)
        gameCall("gameWeaponSetClip", eq.weapon.ptr, clip, 0xffffffff);
    const after = readWeaponAmmo(player, true, eq.equipSlot);
    return {
        ...after,
        requestedTotal:total,
        requestedClip:clip ?? null,
        before:{clip:before.clip, reserve:before.reserve, total:before.total},
        after:{clip:after.clip, reserve:after.reserve, total:after.total}
    };
}

function setReserveAmmo(player, amount) {
    amount = integer(amount, 0x7fff, 0);
    const eq = requireEquippedWeapon(player);
    const w = eq.weapon;
    const before = readWeaponAmmo(player, true, eq.equipSlot);
    const hasSlots = (w.get("flags", 3) & 2) !== 0;
    let storedTotal = before.total ?? 0;
    if (hasSlots) {
        const slots = w.get("ammo_slots"), idx = w.get("ammo_slot_index");
        if (!slots.isNull() && idx >= 0 && idx < w.get("ammo_slot_count"))
            storedTotal = view("WAmmoSlot", slots, idx).get("cap");
    } else {
        storedTotal = w.get("cap_no_slots");
    }
    const otherClips = Math.max(0, storedTotal - (before.total ?? 0));
    const clip = Math.max(0, before.clip ?? 0);
    const desiredTotal = Math.min(0x7fff, clip + amount + otherClips);
    gameCall("gameWeaponSetTotal", eq.weapon.ptr, desiredTotal, 0xffffffff);
    const mid = readWeaponAmmo(player, true, eq.equipSlot);
    if (mid.clip !== clip && clip <= (mid.clipSize ?? clip))
        gameCall("gameWeaponSetClip", eq.weapon.ptr, clip, 0xffffffff);
    const after = readWeaponAmmo(player, true, eq.equipSlot);
    return {
        ...after,
        requestedReserve:amount,
        before:{clip:before.clip, reserve:before.reserve, total:before.total},
        after:{clip:after.clip, reserve:after.reserve, total:after.total}
    };
}

function infiniteClip(player, enabled = true) {
    if (typeof enabled !== "boolean") throw new TypeError("Expected boolean");
    const inv = moneyInventory(player);
    const flags = readInventoryAmmoFlags(inv);
    if (enabled) {
        if (!clipTrack || clipTrack.handle !== player.handle)
            clipTrack = {handle:player.handle, hadBit:flags.infiniteClip};
        clipFreezeLock = true;
        writeInfiniteClipFlag(inv, true);
    } else {
        const restore = clipTrack && clipTrack.handle === player.handle ? clipTrack.hadBit : false;
        clipFreezeLock = false;
        clipTrack = null;
        writeInfiniteClipFlag(inv, restore);
    }
    return readWeaponAmmo(player, false);
}

function infiniteAmmo(player, enabled = true) {
    if (typeof enabled !== "boolean") throw new TypeError("Expected boolean");
    const inv = moneyInventory(player);
    const flags = readInventoryAmmoFlags(inv);
    if (enabled) {
        if (!ammoTrack || ammoTrack.handle !== player.handle)
            ammoTrack = {handle:player.handle, hadFlag:flags.infiniteAmmo};
        ammoFreezeLock = true;
        writeInfiniteAmmoFlag(inv, true);
    } else {
        const restore = ammoTrack && ammoTrack.handle === player.handle ? ammoTrack.hadFlag : false;
        ammoFreezeLock = false;
        ammoTrack = null;
        writeInfiniteAmmoFlag(inv, restore);
    }
    return readWeaponAmmo(player, false);
}

function ammoFreeze(player, enabled = true) {
    if (typeof enabled !== "boolean") throw new TypeError("Expected boolean");
    const inv = moneyInventory(player);
    const flags = readInventoryAmmoFlags(inv);
    if (enabled) {
        if (!clipTrack || clipTrack.handle !== player.handle)
            clipTrack = {handle:player.handle, hadBit:flags.infiniteClip};
        if (!ammoTrack || ammoTrack.handle !== player.handle)
            ammoTrack = {handle:player.handle, hadFlag:flags.infiniteAmmo};
        clipFreezeLock = true;
        ammoFreezeLock = true;
        writeInfiniteClipFlag(inv, true);
        writeInfiniteAmmoFlag(inv, true);
    } else {
        const restoreClip = clipTrack && clipTrack.handle === player.handle ? clipTrack.hadBit : false;
        const restoreAmmo = ammoTrack && ammoTrack.handle === player.handle ? ammoTrack.hadFlag : false;
        clipFreezeLock = false;
        ammoFreezeLock = false;
        clipTrack = null;
        ammoTrack = null;
        writeInfiniteClipFlag(inv, restoreClip);
        writeInfiniteAmmoFlag(inv, restoreAmmo);
    }
    return readWeaponAmmo(player, false);
}

// ---- Per-frame maintenance and clean shutdown ----
function combatTick(player) {
    if (!combatActive()) return;
    try {
        if (invincibleLock) {
            if (!invincibleTrack || invincibleTrack.handle !== player.handle)
                invincibleTrack = {handle:player.handle, hadBit:player.proofs().invincible};
            if (!player.proofs().invincible) setEntityProofBit(player, true);
        }
        if (vehicleInvincibleLock) syncVehicleInvincible(player);
        if (staminaLock) {
            const [, , , , staminaFlag] = combat.scriptData;
            if (!staminaTrack || staminaTrack.handle !== player.handle)
                staminaTrack = {handle:player.handle, hadBit:readConfigFlagBits(player, staminaFlag).permanent};
            if (!readConfigFlagBits(player, staminaFlag).active)
                gameCall("gamePedConfigFlag", player.ptr, staminaFlag, 1);
            const st = player.stamina();
            if (st && st.current < st.max) {
                const pool = staminaPoolPointer(player);
                if (pool) gameCall("gameAttrPoolRefill", pool);
            }
        }
        if (focusLock) holdInfiniteFocus(player);
        if (detectionLock) applyDetectionState(player, false);
        if (clipFreezeLock || ammoFreezeLock) {
            const inv = attempt(() => moneyInventory(player));
            if (inv) {
                const flags = readInventoryAmmoFlags(inv);
                if (clipFreezeLock) {
                    if (!clipTrack || clipTrack.handle !== player.handle)
                        clipTrack = {handle:player.handle, hadBit:flags.infiniteClip};
                    if (!flags.infiniteClip) writeInfiniteClipFlag(inv, true);
                }
                if (ammoFreezeLock) {
                    if (!ammoTrack || ammoTrack.handle !== player.handle)
                        ammoTrack = {handle:player.handle, hadFlag:flags.infiniteAmmo};
                    if (!flags.infiniteAmmo) writeInfiniteAmmoFlag(inv, true);
                }
            }
        }
    } catch (e) { combatError = e.message; }
}

function resetCombat() {
    detachCrimeVeto();
    const wasInv = invincibleLock, wasVehInv = vehicleInvincibleLock, wasStam = staminaLock;
    const wasDet = detectionLock, wasClip = clipFreezeLock, wasAmmo = ammoFreezeLock, wasFocus = focusLock;
    invincibleLock = vehicleInvincibleLock = staminaLock = detectionLock = clipFreezeLock = ammoFreezeLock = false;
    focusLock = false;
    suppressedCrimes = 0;
    combatError = null;
    if ((wasInv || wasVehInv || wasStam || wasFocus || wasDet || wasClip || wasAmmo) && game.status().verified) {
        attempt(() => {
            const player = entities.player();
            if (wasVehInv) releaseTrackedVehicle(false);
            if (wasFocus) attempt(restoreFocusDirect);
            if (player?.alive()) {
                if (wasInv && invincibleTrack?.handle === player.handle)
                    restoreProofDirect(player, invincibleTrack.hadBit);
                if (wasStam && staminaTrack?.handle === player.handle)
                    writePermanentConfigFlag(player, combat.scriptData[4], staminaTrack.hadBit, false);
                if (wasDet) restoreDetectionState(player, false);
                if (wasClip || wasAmmo) {
                    const inv = attempt(() => moneyInventory(player));
                    if (inv) {
                        if (wasClip) writeInfiniteClipFlag(inv, clipTrack?.handle === player.handle ? clipTrack.hadBit : false);
                        if (wasAmmo) writeInfiniteAmmoFlag(inv, ammoTrack?.handle === player.handle ? ammoTrack.hadFlag : false);
                    }
                }
            }
        });
    }
    invincibleTrack = trackedVehicle = staminaTrack = detectionTrack = clipTrack = ammoTrack = null;
    focusTrack = null;
}
