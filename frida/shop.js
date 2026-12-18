// Temporary local shop queries. Never retain item pointers or edit unlock records.
const shopProfile = PROFILE.commands.shop;
let shopSession = null;

function shopTables() {
    const manager = globalPtr("shopUnlockManager"), prices = globalPtr("shopPrices");
    const [ready, required] = shopProfile.ready;
    if (manager.isNull() || prices.isNull() || (manager.add(ready).readU8() & required) !== required)
        throw new Error("Shop catalogue is not ready");
    const [size, used, array] = shopProfile.table;
    const [records, length] = shopProfile.catalog;
    const capacity = manager.add(size).readU32(), count = manager.add(used).readU32();
    const slots = manager.add(array).readPointer(), list = prices.add(records).readPointer();
    const items = prices.add(length).readU16();
    if (!count || count > capacity || capacity > 0x100000 || (capacity & (capacity - 1)) ||
        !items || slots.isNull() || list.isNull()) throw new Error("Invalid shop tables");
    return {capacity, count, slots, list, items};
}

function shopFlags(t, key) {
    const [,,, stride, value] = shopProfile.table;
    for (let i=0; i<t.capacity; ++i) {
        const row = t.slots.add(((key + i) & (t.capacity - 1)) * stride);
        const id = row.readU32();
        if (!id) break;
        if (id !== key) continue;
        const p = row.add(value).readPointer();
        if (p.isNull()) break;
        const flags = p.readU8();
        if (row.readU32() === key && row.add(value).readPointer().equals(p)) return flags;
        break;
    }
    return null;
}

function shopPrice(t, key) {
    const [,, stride, offers, count] = shopProfile.catalog;
    const [size, payment, length, amount] = shopProfile.offer;
    let low = 0, high = t.items;
    while (low < high) {
        const mid = (low + high) >>> 1, row = t.list.add(mid * stride), id = row.readU32();
        if (id < key) low = mid + 1;
        else if (id > key) high = mid;
        else {
            const first = row.add(offers).readPointer(), n = row.add(count).readU16();
            if (first.isNull() || n > 1024) return null;
            for (let i=0; i<n; ++i) {
                const offer = first.add(i * size);
                if (offer.add(length).readU16() !== 1) continue;
                const cost = offer.add(payment).readPointer();
                if (cost.isNull() || cost.readU32() !== PROFILE.commands.cash.key) continue;
                const price = cost.add(amount).readS32();
                if (price > 0) return price;
            }
            break;
        }
    }
    return null;
}

function shopItem(key) {
    key = integer(key, 0xffffffff, 1);
    if (!game.status().verified) throw new Error("No matching image");
    const t = shopTables(), flags = shopFlags(t, key), cashPrice = shopPrice(t, key);
    return {key:hex(key), flags, cashPrice, eligible:flags !== null && cashPrice !== null};
}

function shopStatus() {
    const session = shopSession;
    if (!session) return {enabled:false};
    return {enabled:true, items:session.keys ? Array.from(session.keys, hex) : "cash-priced",
            checks:session.checks, overrides:session.overrides, bySource:{...session.bySource},
            bank:{...session.bank}, byMask:{...session.byMask},
            last:session.last && {...session.last}, errors:session.errors, lastError:session.lastError};
}

function shopObserver(session, spec) {
    return {
        onEnter() {
            if (session !== shopSession) return;
            try {
                const {rcx, rdx} = this.context;
                let key;
                if (spec.source === "row") {
                    if (rcx.isNull()) return;
                    const [id, visible, hidden] = shopProfile.row;
                    if (spec.mask === 2 && !rcx.add(visible).readU8() && rcx.add(hidden).readU8()) return;
                    key = rcx.add(id).readU32();
                } else {
                    if (spec.source === "purchase" && (!session.callers.has(this.returnAddress.toString()) ||
                        rdx.isNull() || rdx.readU8() !== spec.mask)) return;
                    key = rcx.toUInt32();
                }
                if (!key || (session.keys && !session.keys.has(key))) return;
                if (key === shopProfile.bankKey) {
                    if (session.keys || spec.source !== "script" || spec.mask !== 2 ||
                        !this.returnAddress.equals(game.base.add(shopProfile.bankReturn))) return;
                    ++session.bank.checks;
                    this.bankQuery = true;
                }
                this.shopKey = key;
                ++session.checks;
            } catch (e) { ++session.errors; session.lastError = e.message; }
        },
        onLeave(result) {
            if (!this.shopKey || session !== shopSession || (result.toUInt32() & 0xff)) return;
            try {
                const key = this.shopKey, t = shopTables(), flags = shopFlags(t, key);
                if (flags === null || (flags & spec.mask)) return;
                if (this.bankQuery) {
                    const player = entities.player();
                    if (!player?.alive() || !bankAccounts(player).length) return;
                    result.replace(1);
                    ++session.bank.overrides;
                    ++session.overrides;
                    return;
                }
                const cashPrice = shopPrice(t, key);
                if (cashPrice === null) return;
                result.replace(1);
                ++session.overrides;
                ++session.bySource[spec.source];
                ++session.byMask[spec.mask];
                session.last = {key:hex(key), source:spec.source, mask:spec.mask, flags, cashPrice};
            } catch (e) { ++session.errors; session.lastError = e.message; }
        }
    };
}

function accountObserver(session) {
    return {
        onEnter() {
            if (session !== shopSession || session.keys) return;
            try {
                const c = this.context, types = shopProfile.accounts;
                const [, created, group] = bankProfile.create;
                if (c.rdx.toUInt32() !== group || c.r8.toUInt32() !== types[types.length - 1] ||
                    !this.returnAddress.equals(game.base.add(shopProfile.accountReturn))) return;
                const player = entities.player();
                if (!player?.alive()) return;
                const accounts = bankAccounts(player);
                if (accounts.length !== 1 || accounts[0].key !== hex(created)) return;
                c.r8 = ptr(created);
                this.redirected = true;
                ++session.bank.redirects;
            } catch (e) { ++session.errors; session.lastError = e.message; }
        },
        onLeave(result) {
            if (this.redirected && (result.toUInt32() & 255)) ++session.bank.found;
        }
    };
}

function capacityObserver(session) {
    const slot = new Map(bankProfile.accounts).get(bankProfile.create[1]);
    return {
        onEnter() {
            if (session !== shopSession || session.keys) return;
            const c = this.context;
            if (c.r8.toUInt32() === PROFILE.commands.cash.key)
                this.bankCash = c.rsp.add(shopProfile.slotArg).readU32() === slot;
        },
        onLeave(result) {
            if (!this.bankCash || session !== shopSession || session.keys ||
                !result.equals(ptr(shopProfile.bankLimit))) return;
            result.replace(ptr(0x7fffffff));
            ++session.bank.capacityOverrides;
        }
    };
}

function shopUnlocks(enabled, items) {
    if (enabled === undefined) return shopStatus();
    if (typeof enabled !== "boolean") throw new TypeError("Pass true or false");
    if (!enabled) {
        const previous = shopSession;
        shopSession = null;
        if (previous) for (const listener of previous.listeners) listener.detach();
        return shopStatus();
    }
    if (items !== undefined && (!Array.isArray(items) || !items.length))
        throw new TypeError("Pass a nonempty array of shop item keys");
    const keys = items && new Set(items.map(k => integer(k, 0xffffffff, 1)));
    if (!game.status().verified || !entities.player()?.alive()) throw new Error("Load local gameplay first");
    const t = shopTables();
    if (keys) for (const key of keys)
        if (shopFlags(t, key) === null || shopPrice(t, key) === null)
            throw new Error("No registered cash offer for " + hex(key));
    if (shopSession) {
        shopSession.keys = keys;
        return shopStatus();
    }
    const targets = Object.entries(shopProfile.hooks).map(([name,spec]) => [checkedCode(name),spec]);
    const session = {keys, listeners:[], checks:0, overrides:0, errors:0, last:null, lastError:null,
        callers:new Set(shopProfile.returns.map(rva => game.base.add(rva).toString())),
        bank:{checks:0, overrides:0, redirects:0, found:0, capacityOverrides:0},
        byMask:{2:0,4:0,8:0}, bySource:{script:0, row:0, purchase:0}};
    try {
        session.listeners.push(Interceptor.attach(checkedCode("shopAccount"), accountObserver(session)));
        session.listeners.push(Interceptor.attach(checkedCode("shopCapacity"), capacityObserver(session)));
        for (const [target,spec] of targets)
            session.listeners.push(Interceptor.attach(target, shopObserver(session, spec)));
    } catch (e) {
        for (const listener of session.listeners) listener.detach();
        throw e;
    }
    shopSession = session;
    return shopStatus();
}
