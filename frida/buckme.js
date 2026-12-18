// BuckMe banking inspection and cash modification across checking (BANK_CHECKING),
// Family Savings (BANK_SAVINGS), frozen checking (0xB26AD4A1), and pending payments (0x72151AC3).
// See command-evidence.md for verified inventoryCatalogue, gameCashGroupSum and CInventory paths.
const buckmeProfile = PROFILE.commands.buckme;
const [BUCKME_CONT_CHECKING, BUCKME_CONT_SAVINGS, BUCKME_CONT_FROZEN, BUCKME_CONT_PENDING] = buckmeProfile.containers;
const [BUCKME_GRP_CHECKING, BUCKME_GRP_SAVINGS, BUCKME_WILDCARD_STEP] = buckmeProfile.groups;
const [
    CAT_OFF_ITEMS, CAT_OFF_ITEM_COUNT, CAT_OFF_ITEM_STRIDE,
    CAT_OFF_LIMIT_PTR, CAT_OFF_LIMIT_COUNT, CAT_OFF_LIMIT_STRIDE, CAT_OFF_LIMIT_SLOT,
    CAT_OFF_PATHS, CAT_OFF_PATH_COUNT, CAT_OFF_PATH_STRIDE,
    CAT_OFF_GROUPS, CAT_OFF_GROUP_COUNT, CAT_OFF_GROUP_STRIDE,
    CAT_OFF_VEC_PTR, CAT_OFF_VEC_COUNT
] = buckmeProfile.catalogue;
const BUCKME_DEFAULT_LIMIT_SLOT = 0xD7E2CFCA;
const BUCKME_MAX_CASH = 0x7fffffff;

const buckmeContainerKinds = new Map([
    [BUCKME_CONT_CHECKING, "checking"],
    [BUCKME_CONT_SAVINGS, "savings"],
    [BUCKME_CONT_FROZEN, "frozen"],
    [BUCKME_CONT_PENDING, "pending"]
]);
const buckmeKindContainers = new Map([
    ["checking", BUCKME_CONT_CHECKING],
    ["savings", BUCKME_CONT_SAVINGS],
    ["frozen", BUCKME_CONT_FROZEN],
    ["pending", BUCKME_CONT_PENDING]
]);
const buckmeFallbackCheckingSlots = new Map(bankProfile.accounts);

let buckmePending = false;
let buckmeCapSession = null;

function resetBuckMe() {
    buckmePending = false;
}

function buckmeNativeGroupSum(inv, groupHash) {
    const raw = regCall("gameCashGroupSum", inv, PROFILE.commands.cash.key >>> 0, groupHash >>> 0, 0);
    if (raw.isNull()) return 0;
    return integer(uint64(raw.toString()).toNumber(), Number.MAX_SAFE_INTEGER);
}

function buckmeBinarySearch(arr, count, stride, key) {
    if (arr.isNull() || !count) return null;
    const target = key >>> 0;
    let lo = 0, hi = count;
    while (lo < hi) {
        const mid = (lo + hi) >>> 1;
        const row = arr.add(mid * stride);
        const k = row.readU32();
        if (k < target) lo = mid + 1;
        else if (k > target) hi = mid;
        else return row;
    }
    return null;
}

function buckmeReadCatalogue() {
    const limitsBySlot = new Map();
    const slotByKey = new Map();
    const allSlots = new Set(bankProfile.accounts.map(([, slot]) => slot >>> 0));
    const pathsSummary = {checking:[], savings:[]};
    let defaultLimit = null;

    const cat = globalPtr("inventoryCatalogue");
    if (cat.isNull()) {
        return {ready:false, limitsBySlot, defaultLimit, slotByKey, allSlots, pathsSummary};
    }

    // 1. Read CURRENCY_CASH (0x7C407083) capacity limits per slot hash.
    const itemsArr = cat.add(CAT_OFF_ITEMS).readPointer();
    const itemCount = cat.add(CAT_OFF_ITEM_COUNT).readU16();
    const cashRow = buckmeBinarySearch(itemsArr, itemCount, CAT_OFF_ITEM_STRIDE, PROFILE.commands.cash.key);
    if (cashRow) {
        const limArr = cashRow.add(CAT_OFF_LIMIT_PTR).readPointer();
        const limCount = cashRow.add(CAT_OFF_LIMIT_COUNT).readU16();
        if (!limArr.isNull() && limCount <= 256) {
            for (let i = 0; i < limCount; ++i) {
                const rec = limArr.add(i * CAT_OFF_LIMIT_STRIDE);
                const capRaw = rec.readU64();
                const slot = rec.add(CAT_OFF_LIMIT_SLOT).readU32();
                const unlimited = capRaw.equals(uint64("0xffffffffffffffff"));
                const cap = unlimited ? null : Math.min(Number.MAX_SAFE_INTEGER, capRaw.toNumber());
                if (slot === BUCKME_DEFAULT_LIMIT_SLOT) defaultLimit = cap;
                else limitsBySlot.set(slot, cap);
            }
        }
    }

    // 2. Read checking (0x545AA73A) and savings (0x3CC9BCDC) path descriptors.
    const pathsArr = cat.add(CAT_OFF_PATHS).readPointer();
    const pathCount = cat.add(CAT_OFF_PATH_COUNT).readU16();
    const groupsArr = cat.add(CAT_OFF_GROUPS).readPointer();
    const groupCount = cat.add(CAT_OFF_GROUP_COUNT).readU16();

    for (const [kind, grpHash] of [["checking", BUCKME_GRP_CHECKING], ["savings", BUCKME_GRP_SAVINGS]]) {
        const grpRow = buckmeBinarySearch(groupsArr, groupCount, CAT_OFF_GROUP_STRIDE, grpHash);
        if (!grpRow) continue;
        const keyVec = grpRow.add(CAT_OFF_VEC_PTR).readPointer();
        const keyCount = grpRow.add(CAT_OFF_VEC_COUNT).readU16();
        if (keyVec.isNull() || keyCount > 128) continue;
        for (let i = 0; i < keyCount; ++i) {
            const pathKey = keyVec.add(i * 4).readU32();
            const pathRow = buckmeBinarySearch(pathsArr, pathCount, CAT_OFF_PATH_STRIDE, pathKey);
            if (!pathRow) continue;
            const stepsPtr = pathRow.add(CAT_OFF_VEC_PTR).readPointer();
            const stepCount = pathRow.add(CAT_OFF_VEC_COUNT).readU16();
            if (stepsPtr.isNull() || stepCount < 2 || stepCount > 8) continue;
            const steps = [];
            for (let s = 0; s < stepCount; ++s) {
                const st = stepsPtr.add(s * 8);
                steps.push({item:st.readU32(), slot:st.add(4).readU32()});
            }
            const container = steps[1].item;
            const cashSlot = steps[stepCount - 1].slot;
            allSlots.add(cashSlot >>> 0);
            if (stepCount === 2) {
                slotByKey.set(container + ":direct", cashSlot);
            } else {
                const acct = steps[stepCount - 1].item;
                if (acct === BUCKME_WILDCARD_STEP) slotByKey.set(container + ":*", cashSlot);
                else slotByKey.set(container + ":" + acct, cashSlot);
            }
            pathsSummary[kind].push({
                pathKey:hex(pathKey),
                steps:steps.map(x => ({item:hex(x.item), slot:hex(x.slot)})),
                cashSlot:hex(cashSlot),
                limit:limitsBySlot.has(cashSlot) ? limitsBySlot.get(cashSlot) : defaultLimit
            });
        }
    }

    return {ready:true, limitsBySlot, defaultLimit, slotByKey, allSlots, pathsSummary};
}

function buckmeReadAccess() {
    const key = shopProfile.bankKey;
    const flags = attempt(() => {
        const t = shopTables();
        return shopFlags(t, key);
    }, null);
    return {
        key:hex(key),
        flags,
        unlocked:flags !== null ? (flags & 2) !== 0 : null
    };
}

function buckmeScanTree(player, catInfo) {
    const cfg = PROFILE.commands.cash;
    const inv = moneyInventory(player);
    const [stateOff, rootOff] = cfg.roots;
    const [childrenOff, countOff, capOff, qtyOff, parentOff, metaOff, slotOff, keyOff] = cfg.node;
    const guidOff = regProfile.inv[0];
    const [rootKey] = bankProfile.path;
    const shared = inv.add(stateOff).readPointer();
    if (shared.isNull()) throw new Error("Shared inventory unavailable");
    const rootNode = shared.add(rootOff).readPointer();
    if (rootNode.isNull()) throw new Error("Missing shared inventory root");

    const nullGuidBytes = readNullGuidBytes();
    function itemOf(node) {
        if (node.isNull()) throw new Error("Missing inventory node");
        const info = node.add(metaOff).readPointer();
        if (info.isNull()) throw new Error("Missing inventory metadata");
        return info.add(keyOff).readU32();
    }
    function childrenOf(node) {
        const n = node.add(countOff).readU16();
        const cap = node.add(capOff).readU16();
        const list = node.add(childrenOff).readPointer();
        if (n > cap || n > 4096 || (n && list.isNull())) throw new Error("Invalid inventory list");
        return Array.from({length:n}, (_, i) => {
            const child = pointerAt(list, i);
            if (child.isNull() || !child.add(parentOff).readPointer().equals(node))
                throw new Error("Inventory parent changed");
            return {node:child, id:itemOf(child), slot:child.add(slotOff).readU32()};
        });
    }
    function resolveSlot(containerId, accountId, direct, stackSlot) {
        if (stackSlot != null) return stackSlot >>> 0;
        if (direct && catInfo.slotByKey.has(containerId + ":direct"))
            return catInfo.slotByKey.get(containerId + ":direct") >>> 0;
        if (catInfo.slotByKey.has(containerId + ":" + accountId))
            return catInfo.slotByKey.get(containerId + ":" + accountId) >>> 0;
        if (catInfo.slotByKey.has(containerId + ":*"))
            return catInfo.slotByKey.get(containerId + ":*") >>> 0;
        if ((containerId === BUCKME_CONT_CHECKING || containerId === BUCKME_CONT_FROZEN) &&
            buckmeFallbackCheckingSlots.has(accountId))
            return buckmeFallbackCheckingSlots.get(accountId) >>> 0;
        return null;
    }
    function makeRecord(kind, container, acctNode, acctId, acctSlot, direct, stackChild) {
        const stackNode = stackChild ? stackChild.node : null;
        const cashSlot = resolveSlot(container.id, acctId, direct, stackChild ? stackChild.slot : null);
        const balance = stackNode
            ? integer(stackNode.add(qtyOff).readU64().toNumber(), Number.MAX_SAFE_INTEGER)
            : 0;
        const limit = cashSlot !== null && catInfo.limitsBySlot.has(cashSlot)
            ? catInfo.limitsBySlot.get(cashSlot)
            : catInfo.defaultLimit;
        const guidBytes = readGuidBytes(acctNode.add(guidOff));
        const accountGuid = bytesToHex(guidBytes);
        return {
            kind,
            containerKey:hex(container.id),
            containerSlot:hex(container.slot),
            accountKey:hex(acctId),
            accountSlot:acctSlot != null ? hex(acctSlot) : null,
            accountGuid,
            directUnderContainer:direct,
            cashSlot:cashSlot !== null ? hex(cashSlot) : null,
            cashSlotNum:cashSlot,
            limit,
            balance,
            hasCashStack:!!stackNode,
            stackAddress:stackNode ? address(stackNode) : null,
            canDirectSet:!!stackNode,
            canFundNative:cashSlot !== null && !isNullGuidBytes(guidBytes, nullGuidBytes),
            _accountNode:acctNode,
            _stackNode:stackNode
        };
    }

    if (itemOf(rootNode) !== rootKey) throw new Error("Unexpected shared inventory root");

    const accounts = [];
    const containers = {};
    for (const child of childrenOf(rootNode)) {
        const kind = buckmeContainerKinds.get(child.id);
        if (!kind) continue;
        containers[kind] = {key:hex(child.id), slot:hex(child.slot), address:address(child.node)};
        const sub = childrenOf(child.node);
        const directCash = sub.filter(x => x.id === cfg.key);
        const subAccounts = sub.filter(x => x.id !== cfg.key);
        if (directCash.length > 1) throw new Error("Multiple cash stacks directly under BuckMe " + kind);
        if (directCash.length === 1) {
            accounts.push(makeRecord(kind, child, child.node, child.id, child.slot, true, directCash[0]));
        }
        for (const acct of subAccounts) {
            const stacks = childrenOf(acct.node).filter(x => x.id === cfg.key);
            if (stacks.length > 1) throw new Error("Multiple cash stacks under BuckMe account " + hex(acct.id));
            accounts.push(makeRecord(kind, child, acct.node, acct.id, acct.slot, false, stacks[0] ?? null));
        }
        if (!directCash.length && !subAccounts.length) {
            const directSlot = resolveSlot(child.id, child.id, true, null);
            if (directSlot !== null || kind !== "checking") {
                accounts.push(makeRecord(kind, child, child.node, child.id, child.slot, true, null));
            }
        }
    }

    if (!moneyInventory(player).equals(inv) || !inv.add(stateOff).readPointer().equals(shared) ||
        !shared.add(rootOff).readPointer().equals(rootNode)) {
        throw new Error("Shared inventory changed during BuckMe read");
    }
    return {inv, shared, rootNode, containers, accounts};
}

function buckmePublicAccount(a) {
    return {
        kind:a.kind,
        containerKey:a.containerKey,
        containerSlot:a.containerSlot,
        accountKey:a.accountKey,
        accountSlot:a.accountSlot,
        accountGuid:a.accountGuid,
        directUnderContainer:a.directUnderContainer,
        cashSlot:a.cashSlot,
        limit:a.limit,
        balance:a.balance,
        hasCashStack:a.hasCashStack,
        stackAddress:a.stackAddress,
        canDirectSet:a.canDirectSet,
        canFundNative:a.canFundNative
    };
}

function buckmeReadFull(player) {
    const catInfo = buckmeReadCatalogue();
    const scan = buckmeScanTree(player, catInfo);
    const baseMoney = money(player);
    const nativeChecking = buckmeNativeGroupSum(scan.inv, BUCKME_GRP_CHECKING);
    const nativeSavings = buckmeNativeGroupSum(scan.inv, BUCKME_GRP_SAVINGS);
    const sumKind = k => integer(
        scan.accounts.filter(a => a.kind === k).reduce((s, a) => s + a.balance, 0),
        Number.MAX_SAFE_INTEGER
    );
    const checkingBalance = sumKind("checking");
    const savingsBalance = sumKind("savings");
    const frozenBalance = sumKind("frozen");
    const pendingBalance = sumKind("pending");
    const state = {
        handle:baseMoney.handle,
        hasChecking:scan.accounts.some(a => a.kind === "checking"),
        hasSavings:scan.accounts.some(a => a.kind === "savings"),
        hasFrozen:scan.accounts.some(a => a.kind === "frozen"),
        hasPending:scan.accounts.some(a => a.kind === "pending"),
        checkingBalance,
        savingsBalance,
        frozenBalance,
        pendingBalance,
        totalBuckMeBalance:integer(checkingBalance + savingsBalance, Number.MAX_SAFE_INTEGER),
        nativeBalances:{
            checking:nativeChecking,
            savings:nativeSavings,
            other:baseMoney.groups.other,
            pickup:baseMoney.groups.pickup,
            shared:baseMoney.groups.shared,
            total:baseMoney.total
        },
        access:buckmeReadAccess(),
        uncapActive:!!buckmeCapSession,
        containers:scan.containers,
        accounts:scan.accounts.map(buckmePublicAccount),
        catalogueReady:catInfo.ready,
        cataloguePaths:catInfo.pathsSummary
    };
    return {state, scan, catInfo};
}

function buckmeStatus(player) {
    return buckmeReadFull(player).state;
}

function buckmeParseOptions(optionsOrAccount) {
    if (optionsOrAccount == null) return {};
    if (typeof optionsOrAccount === "string" || typeof optionsOrAccount === "number")
        return {account:optionsOrAccount};
    if (typeof optionsOrAccount === "object" && !Array.isArray(optionsOrAccount))
        return optionsOrAccount;
    throw new TypeError("Expected account selector ('checking', 'savings', key) or options object");
}

function buckmeResolveTarget(scan, spec) {
    const list = scan.accounts;
    if (spec == null || spec === "") spec = "checking";
    let matches;
    if (typeof spec === "number") {
        const n = integer(spec);
        if (n < list.length) matches = [list[n]];
        else {
            const keyHex = hex(n);
            matches = list.filter(a => a.accountKey === keyHex || a.containerKey === keyHex);
        }
    } else if (typeof spec === "string") {
        const s = spec.trim().toLowerCase();
        if (buckmeKindContainers.has(s)) {
            matches = list.filter(a => a.kind === s);
        } else if (/^0x[\da-f]+$/i.test(s)) {
            const keyHex = hex(integer(s));
            matches = list.filter(a => a.accountKey === keyHex || a.containerKey === keyHex);
        } else {
            matches = list.filter(a => a.accountGuid.startsWith(s));
        }
    } else {
        throw new TypeError("Invalid BuckMe account selector");
    }
    if (!matches.length) {
        const avail = list.map(a => a.kind + ":" + a.accountKey).join(", ") || "none";
        throw new Error("No BuckMe account matched " + JSON.stringify(spec) + " (available: " + avail + ")");
    }
    if (matches.length > 1) {
        const desc = matches.map(a => a.kind + ":" + a.accountKey).join(", ");
        throw new Error("Multiple BuckMe accounts matched " + JSON.stringify(spec) + " (" + desc + "); pass an explicit accountKey");
    }
    return matches[0];
}

function buckmeFindSameTarget(scan, ref) {
    return scan.accounts.find(a =>
        a.kind === ref.kind && a.accountKey === ref.accountKey && a.accountGuid === ref.accountGuid) ?? null;
}

function buckmeSubmitNativeAddCash(inv, target, qty, reasonHash) {
    if (!target.canFundNative || target.cashSlotNum == null)
        throw new Error("Cannot submit native cash transaction without a resolved cashSlot and account GUID");
    const guidOff = regProfile.inv[0];
    const txCountOff = regProfile.inv[2];
    const actionSize = regProfile.inv[6];
    const destGuidBuf = Memory.alloc(16);
    Memory.copy(destGuidBuf, target._accountNode.add(guidOff), 16);
    const nullGuidPtr = root("nullItemGuid");
    const actionBuf = Memory.alloc(actionSize);
    const argsBuf = Memory.alloc(64);
    const txIdOut = Memory.alloc(4);
    const txPtrOut = Memory.alloc(8);
    const reason = (reasonHash ?? PROFILE.commands.cash.reason) >>> 0;
    const invalidTx = root("invalidTransaction").readU32();
    txIdOut.writeU32(invalidTx);

    const tx = regCall("gameRegTxCreate", inv, reason, 0, 0);
    if (tx.isNull()) throw new Error("Failed to create BuckMe cash inventory transaction");
    let submitted = false;
    try {
        actionBuf.writeByteArray(new Uint8Array(actionSize).buffer);
        regAddActionInit(actionBuf, PROFILE.commands.cash.key >>> 0, qty, destGuidBuf,
            target.cashSlotNum >>> 0, reason, nullGuidPtr, ptr(0), argsBuf);
        const added = (regCall("gameRegTxAddItem", tx, actionBuf, 0).toUInt32() & 0xff) !== 0;
        regCall("gameRegAddActionDestroy", actionBuf, 0);
        if (!added) throw new Error("CInventory transaction rejected BuckMe cash add action");
        if (tx.add(txCountOff).readU32() === 0)
            throw new Error("BuckMe cash transaction has zero queued actions");
        txPtrOut.writePointer(tx);
        regCall("gameRegTxSubmit", inv, txIdOut, txPtrOut);
        submitted = true;
    } finally {
        if (!submitted) {
            const dtor = tx.readPointer().readPointer();
            if (!dtor.isNull()) regRawPtr4(dtor, tx, 1, 0, 0);
        }
    }
    const txId = txIdOut.readU32();
    return {submitted:txId !== invalidTx, transactionId:txId, invalidTransactionId:invalidTx, reason:hex(reason)};
}

function buckmeWriteDirect(player, targetRef, amount) {
    const qtyOff = PROFILE.commands.cash.node[3];
    const {state:before, scan} = buckmeReadFull(player);
    const target = buckmeFindSameTarget(scan, targetRef);
    if (!target || !target._stackNode)
        throw new Error("BuckMe cash stack disappeared before write");
    const prev = target.balance;
    const stackNode = target._stackNode;
    if (stackNode.add(qtyOff).readU64().toNumber() !== prev)
        throw new Error("BuckMe cash stack changed before write");
    const written = amount !== prev;
    if (written) stackNode.add(qtyOff).writeU64(amount);
    const afterFull = buckmeReadFull(player);
    const afterTarget = buckmeFindSameTarget(afterFull.scan, targetRef);
    const delta = amount - prev;
    let verified = !!afterTarget && afterTarget.balance === amount &&
        afterFull.state.nativeBalances.pickup === before.nativeBalances.pickup &&
        afterFull.state.nativeBalances.shared === before.nativeBalances.shared;
    if (target.kind === "checking") {
        verified = verified &&
            afterFull.state.nativeBalances.checking === before.nativeBalances.checking + delta &&
            afterFull.state.nativeBalances.other === before.nativeBalances.other + delta &&
            afterFull.state.nativeBalances.total === before.nativeBalances.total + delta;
    } else if (target.kind === "savings") {
        verified = verified &&
            afterFull.state.nativeBalances.savings === before.nativeBalances.savings + delta &&
            afterFull.state.nativeBalances.other === before.nativeBalances.other + delta &&
            afterFull.state.nativeBalances.total === before.nativeBalances.total + delta;
    }
    return {
        previousBalance:prev,
        requested:amount,
        balance:afterTarget ? afterTarget.balance : null,
        written,
        verified,
        account:afterTarget ? buckmePublicAccount(afterTarget) : buckmePublicAccount(target),
        before,
        after:afterFull.state
    };
}

function buckmeOpenCheckingAsync(player) {
    const before = buckmeStatus(player);
    if (before.hasChecking) return Promise.resolve({submitted:false, alreadyOpen:true, before, after:before, verified:true});
    const id = checkBankTemplate(false, null);
    const res = {...submitReward(player, id, null, null), before};
    if (!res.submitted) return Promise.resolve({...res, verified:false});
    function poll() {
        return enqueueFrame(() => runCommand(current => {
            if (current.handle !== before.handle) throw new Error("Player changed after BuckMe open request");
            ++res.framesWaited;
            const after = res.after = buckmeStatus(current);
            res.verified = after.hasChecking;
            return res.verified || res.framesWaited >= 12 ? res : poll();
        }, []));
    }
    return Promise.resolve().then(poll);
}

function openBuckMeAccount(player) {
    if (buckmePending || bankPending) throw new Error("BuckMe or bank request already pending");
    buckmePending = true;
    return buckmeOpenCheckingAsync(player).finally(() => { buckmePending = false; });
}

function buckmeSeedAndFinish(player, beforeState, targetRef, amount, opts) {
    const method = opts.method ?? "auto";
    const neededDelta = amount - targetRef.balance;
    if (neededDelta < 1) throw new RangeError("Expected positive BuckMe funding delta");
    const checkingCount = beforeState.accounts.filter(a => a.kind === "checking").length;
    const effectiveCap = buckmeCapSession ? null
        : (targetRef.limit != null && targetRef.limit > 0 ? targetRef.limit : null);
    const remainingCap = effectiveCap != null ? Math.max(0, effectiveCap - targetRef.balance) : neededDelta;
    const seedCap = remainingCap >= 1 ? Math.min(neededDelta, remainingCap) : neededDelta;
    const rewardMax = PROFILE.commands.cash.limits[1];
    let useReward = false;
    if (method === "reward" || (method === "auto" && targetRef.kind === "checking" && checkingCount === 1)) {
        const rewardCap = Math.min(seedCap, rewardMax);
        if (rewardCap >= 1) {
            try {
                checkBankTemplate(true, rewardCap);
                useReward = true;
            } catch (_) {
                if (method === "reward") throw _;
            }
        }
    }

    let seedQty, submitRes, seedMethod;
    if (useReward) {
        seedQty = Math.min(seedCap, rewardMax);
        const id = checkBankTemplate(true, seedQty);
        submitRes = submitReward(player, id, bankProfile.credit[2], seedQty);
        seedMethod = "reward";
    } else {
        seedQty = Math.max(1, seedCap);
        const reason = opts.reason != null ? integer(opts.reason) : PROFILE.commands.cash.reason;
        submitRes = buckmeSubmitNativeAddCash(moneyInventory(player), targetRef, seedQty, reason);
        seedMethod = "inventoryTx";
    }
    if (!submitRes.submitted) {
        return Promise.resolve({
            method:seedMethod, submitted:false, transactionId:submitRes.transactionId,
            previousBalance:targetRef.balance, requested:amount, verified:false,
            before:beforeState, after:buckmeStatus(player)
        });
    }

    let framesWaited = 0;
    function poll() {
        return enqueueFrame(() => runCommand(current => {
            if (current.handle !== beforeState.handle)
                throw new Error("Player changed while funding BuckMe account");
            ++framesWaited;
            const cur = buckmeReadFull(current);
            const curTarget = buckmeFindSameTarget(cur.scan, targetRef);
            const materialized = !!curTarget && curTarget.hasCashStack &&
                curTarget.balance >= targetRef.balance + 1;
            if (!materialized) {
                if (framesWaited < 12) return poll();
                return {
                    method:seedMethod, submitted:true, transactionId:submitRes.transactionId,
                    framesWaited, previousBalance:targetRef.balance, requested:amount, seeded:seedQty,
                    verified:false,
                    account:curTarget ? buckmePublicAccount(curTarget) : buckmePublicAccount(targetRef),
                    before:beforeState, after:cur.state
                };
            }
            if (curTarget.balance === amount) {
                const delta = amount - targetRef.balance;
                let verified = cur.state.nativeBalances.pickup === beforeState.nativeBalances.pickup &&
                    cur.state.nativeBalances.shared === beforeState.nativeBalances.shared;
                if (targetRef.kind === "checking")
                    verified = verified && cur.state.nativeBalances.checking === beforeState.nativeBalances.checking + delta;
                else if (targetRef.kind === "savings")
                    verified = verified && cur.state.nativeBalances.savings === beforeState.nativeBalances.savings + delta;
                return {
                    method:seedMethod, submitted:true, transactionId:submitRes.transactionId,
                    framesWaited, previousBalance:targetRef.balance, requested:amount,
                    balance:curTarget.balance, written:true, directAdjusted:false, verified,
                    account:buckmePublicAccount(curTarget),
                    before:beforeState, after:cur.state
                };
            }
            const adj = buckmeWriteDirect(current, curTarget, amount);
            return {
                method:seedMethod + "+direct", submitted:true, transactionId:submitRes.transactionId,
                framesWaited, seeded:seedQty, directAdjusted:true,
                previousBalance:targetRef.balance, requested:amount, balance:adj.balance,
                written:true, verified:adj.verified,
                account:adj.account, before:beforeState, after:adj.after
            };
        }, []));
    }
    return Promise.resolve().then(poll);
}

function setBuckMeCash(player, amount, optionsOrAccount) {
    amount = integer(amount, BUCKME_MAX_CASH, 0);
    const opts = buckmeParseOptions(optionsOrAccount);
    if (buckmePending || bankPending) throw new Error("BuckMe or bank request already pending");
    const accountSpec = opts.account ?? "checking";

    function runOnCurrent(current, openedAccount) {
        const full = buckmeReadFull(current);
        const target = buckmeResolveTarget(full.scan, accountSpec);
        if (opts.expected !== undefined) {
            const exp = integer(opts.expected, Number.MAX_SAFE_INTEGER, 0);
            if (target.balance !== exp)
                throw new Error("BuckMe " + target.kind + " balance is " + target.balance + ", expected " + exp);
        }
        if (target.hasCashStack) {
            const res = buckmeWriteDirect(current, target, amount);
            return {method:"direct", openedAccount, ...res};
        }
        if (amount === 0) {
            return {
                method:"noop", openedAccount, written:false, verified:true,
                previousBalance:0, requested:0, balance:0, account:buckmePublicAccount(target),
                before:full.state, after:full.state
            };
        }
        return buckmeSeedAndFinish(current, full.state, target, amount, opts)
            .then(r => ({...r, openedAccount}));
    }

    const initial = buckmeReadFull(player);
    const wantsOpen = Boolean(opts.openIfMissing) &&
        (typeof accountSpec === "string" && accountSpec.trim().toLowerCase() === "checking") &&
        !initial.state.hasChecking;
    if (!wantsOpen) {
        const target = buckmeResolveTarget(initial.scan, accountSpec);
        if (target.hasCashStack || amount === 0) return runOnCurrent(player, false);
        buckmePending = true;
        return Promise.resolve(runOnCurrent(player, false)).finally(() => { buckmePending = false; });
    }

    buckmePending = true;
    return buckmeOpenCheckingAsync(player).then(openRes => {
        if (!openRes.verified) throw new Error("Failed to open BuckMe checking account before funding");
        return enqueueFrame(() => runCommand(cur => runOnCurrent(cur, !openRes.alreadyOpen), []));
    }).finally(() => { buckmePending = false; });
}

function addBuckMeCash(player, delta, optionsOrAccount) {
    delta = integer(delta, BUCKME_MAX_CASH, -BUCKME_MAX_CASH);
    if (delta === 0) throw new RangeError("Expected a non-zero cash delta");
    const opts = buckmeParseOptions(optionsOrAccount);
    if (buckmePending || bankPending) throw new Error("BuckMe or bank request already pending");
    const accountSpec = opts.account ?? "checking";
    const mode = opts.mode ?? "auto";
    if (!["auto", "native", "direct", "tx", "reward"].includes(mode))
        throw new RangeError("Expected mode 'auto', 'native', 'direct', 'tx', or 'reward'");

    function execute(current, openedAccount) {
        const full = buckmeReadFull(current);
        const target = buckmeResolveTarget(full.scan, accountSpec);
        const desired = target.balance + delta;
        if (desired < 0 || desired > BUCKME_MAX_CASH)
            throw new RangeError("Resulting BuckMe balance " + desired + " out of range 0.." + BUCKME_MAX_CASH);
        if (delta < 0 || mode === "direct") {
            if (!target.hasCashStack)
                throw new Error("Cannot subtract from empty BuckMe " + target.kind + " account");
            const res = buckmeWriteDirect(current, target, desired);
            return {method:"direct", delta, openedAccount, ...res};
        }
        const withinCap = buckmeCapSession != null || target.limit == null || desired <= target.limit;
        if (mode === "native" || mode === "tx" || mode === "reward" || (mode === "auto" && (!target.hasCashStack || withinCap))) {
            const seedOpts = {...opts, method:mode === "native" ? "auto" : mode};
            return buckmeSeedAndFinish(current, full.state, target, desired, seedOpts)
                .then(r => ({...r, delta, openedAccount}));
        }
        const res = buckmeWriteDirect(current, target, desired);
        return {method:"direct", delta, openedAccount, ...res};
    }

    const initial = buckmeReadFull(player);
    const wantsOpen = delta > 0 && Boolean(opts.openIfMissing) &&
        (typeof accountSpec === "string" && accountSpec.trim().toLowerCase() === "checking") &&
        !initial.state.hasChecking;
    if (!wantsOpen) {
        const target = buckmeResolveTarget(initial.scan, accountSpec);
        const desired = target.balance + delta;
        if (desired < 0 || desired > BUCKME_MAX_CASH)
            throw new RangeError("Resulting BuckMe balance " + desired + " out of range 0.." + BUCKME_MAX_CASH);
        if ((delta < 0 || mode === "direct" || (mode === "auto" && target.hasCashStack && !buckmeCapSession && target.limit != null && desired > target.limit))) {
            return execute(player, false);
        }
        buckmePending = true;
        return Promise.resolve(execute(player, false)).finally(() => { buckmePending = false; });
    }

    buckmePending = true;
    return buckmeOpenCheckingAsync(player).then(openRes => {
        if (!openRes.verified) throw new Error("Failed to open BuckMe checking account before crediting");
        return enqueueFrame(() => runCommand(cur => execute(cur, !openRes.alreadyOpen), []));
    }).finally(() => { buckmePending = false; });
}

function buckmeUncapStatus() {
    const s = buckmeCapSession;
    if (!s) return {enabled:false};
    return {
        enabled:true,
        slots:Array.from(s.slots, hex),
        checks:s.checks,
        overrides:s.overrides
    };
}

function buckmeUncap(enabled) {
    if (enabled === undefined) return buckmeUncapStatus();
    if (typeof enabled !== "boolean") throw new TypeError("Pass true or false");
    if (!enabled) {
        const prev = buckmeCapSession;
        buckmeCapSession = null;
        if (prev) prev.listener.detach();
        return buckmeUncapStatus();
    }
    const player = entities.player();
    if (!game.status().verified || !player?.alive())
        throw new Error("Load local gameplay first");
    const cat = buckmeReadCatalogue();
    const slots = new Set(cat.allSlots);
    const liveScan = attempt(() => buckmeScanTree(player, cat), null);
    if (liveScan) {
        for (const a of liveScan.accounts) {
            if (a.cashSlotNum != null) slots.add(a.cashSlotNum >>> 0);
        }
    }
    if (buckmeCapSession) {
        for (const sl of slots) buckmeCapSession.slots.add(sl);
        return buckmeUncapStatus();
    }
    const session = {slots, checks:0, overrides:0, listener:null};
    session.listener = Interceptor.attach(checkedCode("shopCapacity"), {
        onEnter() {
            if (session !== buckmeCapSession) return;
            const c = this.context;
            if (c.r8.toUInt32() === PROFILE.commands.cash.key) {
                const slot = c.rsp.add(shopProfile.slotArg).readU32();
                if (session.slots.has(slot)) {
                    this.buckmeCash = true;
                    ++session.checks;
                }
            }
        },
        onLeave(result) {
            if (!this.buckmeCash || session !== buckmeCapSession) return;
            if (!result.isNull() && result.compare(ptr(BUCKME_MAX_CASH)) < 0) {
                result.replace(ptr(BUCKME_MAX_CASH));
                ++session.overrides;
            }
        }
    });
    buckmeCapSession = session;
    return buckmeUncapStatus();
}
