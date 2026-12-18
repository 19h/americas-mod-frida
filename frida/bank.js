// Shared, local game inventory. Re-resolve the tree on each frame, including
// empty accounts, which may have no currency node yet.
const bankProfile = PROFILE.commands.cash.bank;
let bankPending = false;

function bankAccounts(player) {
    const cfg = PROFILE.commands.cash, inv = moneyInventory(player);
    const [state, rootOffset] = cfg.roots;
    const [children, count, capacity, quantity, parent, metadata, slot, key] = cfg.node;
    const [rootKey, folderKey, folderSlot, accountSlot] = bankProfile.path;
    const shared = inv.add(state).readPointer();
    if (shared.isNull()) throw new Error("Shared inventory unavailable");
    const rootNode = shared.add(rootOffset).readPointer();
    function item(node) {
        if (node.isNull()) throw new Error("Missing inventory node");
        const info = node.add(metadata).readPointer();
        if (info.isNull()) throw new Error("Missing inventory metadata");
        return info.add(key).readU32();
    }
    function entries(node) {
        const n = node.add(count).readU16(), list = node.add(children).readPointer();
        if (n > node.add(capacity).readU16() || n > 4096 || (n && list.isNull()))
            throw new Error("Invalid inventory list");
        return Array.from({length:n}, (_, i) => {
            const child = pointerAt(list, i), id = item(child);
            if (!child.add(parent).readPointer().equals(node)) throw new Error("Inventory parent changed");
            return {node:child, id, slot:child.add(slot).readU32()};
        });
    }
    if (item(rootNode) !== rootKey) throw new Error("Unexpected shared inventory root");
    const folders = entries(rootNode).filter(c => c.id === folderKey && c.slot === folderSlot);
    if (folders.length !== 1) throw new Error("Missing or ambiguous bank container");
    const accounts = entries(folders[0].node).map(c => {
        const path = bankProfile.accounts.find(([id]) => id === c.id);
        if (!path || c.slot !== accountSlot) throw new Error("Unrecognized bank entry");
        const stacks = entries(c.node).filter(x => x.id === cfg.key);
        if (stacks.length > 1 || (stacks.length && stacks[0].slot !== path[1]))
            throw new Error("Unexpected account cash path");
        const balance = stacks.length ? integer(stacks[0].node.add(quantity).readU64().toNumber(), Number.MAX_SAFE_INTEGER) : 0;
        return {key:hex(c.id), balance};
    });
    if (!moneyInventory(player).equals(inv) || !inv.add(state).readPointer().equals(shared) ||
        !shared.add(rootOffset).readPointer().equals(rootNode)) throw new Error("Shared inventory changed");
    return accounts;
}
function bankStatus(player) {
    const accounts = bankAccounts(player);
    const {handle, groups} = money(player);
    const balance = integer(accounts.reduce((sum, a) => sum + a.balance, 0), Number.MAX_SAFE_INTEGER);
    if (balance > groups.other) throw new Error("Bank balance disagrees with game");
    return {handle, hasAccount:accounts.length > 0, accounts, balance, groups};
}

// Check the loaded transaction catalogue before submitting either grant.
function checkBankTemplate(credit, amount) {
    const cfg = bankProfile, catalogue = globalPtr("transactionCatalogue");
    const [list, count, stride, payload, outputs, length, ...extra] = cfg.table;
    const [group, quantity, modifiers, array] = cfg.output;
    const [id, item, destination] = credit
        ? [cfg.credit[0], PROFILE.commands.cash.key, cfg.credit[1]] : cfg.create;
    if (catalogue.isNull()) throw new Error("Transaction catalogue unavailable");
    const rows = catalogue.add(list).readPointer();
    let lo = 0, hi = catalogue.add(count).readU16();
    if (rows.isNull()) throw new Error("Missing transaction table");
    while (lo < hi) {
        const mid = (lo + hi) >>> 1, row = rows.add(mid * stride), k = row.readU32();
        if (k < id) { lo = mid + 1; continue; }
        if (k > id) { hi = mid; continue; }
        const out = row.add(outputs).readPointer();
        if (row.add(payload).readU32() !== id || row.add(length).readU16() !== 1 || out.isNull() ||
            extra.some((off, i) => row.add(off).readU16() !== (credit && i === extra.length - 1 ? 2 : 0)) ||
            out.readU32() !== item || out.add(group).readU32() !== destination ||
            out.add(quantity).readS32() !== 1 || out.add(cfg.nested).readU32() ||
            out.add(modifiers).readU32() !== (credit ? 2 : 0)) break;
        if (!credit) return id;
        const data = out.add(array).readPointer(), [min, max] = cfg.limits;
        if (data.isNull()) break;
        for (let i=0; i<2; ++i) {
            const p = pointerAt(data, i);
            if (p.isNull() || p.readU32() !== cfg.credit[2]) continue;
            const [pointer, n, scale, bias] = cfg.target, target = p.add(pointer).readPointer();
            if (p.add(n).readU16() !== 1 || target.isNull() || target.readU32() !== item ||
                target.add(scale).readFloat() !== 1 || target.add(bias).readFloat() !== 0) break;
            if (amount >= p.add(min).readFloat() && amount <= p.add(max).readFloat()) return id;
            throw new Error("Amount outside the loaded bank credit range");
        }
        break;
    }
    throw new Error("Missing or unexpected bank transaction template");
}

function bankReward(player, amount) {
    if (bankPending) throw new Error("Bank request already pending");
    const before = bankStatus(player), credit = amount !== null;
    if (credit && before.accounts.length !== 1) throw new Error("Bank credit requires exactly one account");
    if (!credit && before.hasAccount) return {submitted:false, alreadyOpen:true, before};
    const id = checkBankTemplate(credit, amount);
    const result = {...submitReward(player, id, credit ? bankProfile.credit[2] : null, amount), before};
    if (credit) result.requested = amount;
    if (!result.submitted) return result;
    bankPending = true;
    const expected = credit ? before.accounts[0].key : hex(bankProfile.create[1]);
    function poll() {
        return enqueueFrame(() => runCommand(current => {
            if (current.handle !== before.handle) throw new Error("Player changed after bank request");
            ++result.framesWaited;
            const after = result.after = bankStatus(current);
            result.verified = after.accounts.length === 1 && after.accounts[0].key === expected &&
                after.balance === before.balance + (amount ?? 0) &&
                after.groups.other === before.groups.other + (amount ?? 0) &&
                after.groups.pickup === before.groups.pickup && after.groups.shared === before.groups.shared;
            return result.verified || result.framesWaited >= 12 ? result : poll();
        }, []));
    }
    return Promise.resolve().then(poll).catch(e => ({...result, error:e.message}))
        .finally(() => { bankPending = false; });
}
function openBankAccount(player) { return bankReward(player, null); }
// A native credit can stop at an account-specific cap. Require the caller
// to confirm the previous balance before directly changing an existing stack.
function setBankCash(player, amount, expected) {
    amount = integer(amount, 0x7fffffff, 1);
    expected = integer(expected, Number.MAX_SAFE_INTEGER, 1);
    if (bankPending) throw new Error("Bank request already pending");
    const before = bankStatus(player);
    if (before.accounts.length !== 1 || before.balance !== expected || before.groups.other !== expected)
        throw new Error("Expected one funded account matching the supplied balance and native getter");
    const [root, folder, slot, accountSlot] = bankProfile.path;
    const child = integer(before.accounts[0].key), cashSlot = new Map(bankProfile.accounts).get(child);
    const inv = moneyInventory(player);
    const at = cashStack(inv, {group:"shared", root, steps:[
        [folder,slot], [child,accountSlot], [PROFILE.commands.cash.key,cashSlot]
    ]});
    if (!at || at.readU64().toNumber() !== expected || !inv.equals(moneyInventory(player)))
        throw new Error("Bank stack changed before write");
    if (amount !== expected) at.writeU64(amount);
    const result = {before, requested:amount, written:amount !== expected, verified:false};
    try {
        const after = result.after = bankStatus(player);
        result.verified = after.balance === amount && after.groups.other === amount &&
            after.groups.pickup === before.groups.pickup && after.groups.shared === before.groups.shared;
    } catch (e) { result.error = e.message; }
    return result;
}
function addBankCash(player, amount) {
    return bankReward(player, integer(amount, PROFILE.commands.cash.limits[1], 1));
}
