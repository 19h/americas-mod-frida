// Mission surface: 3D markers, blips, mission GPS, active objectives & milestones,
// 145-mission Story Mode catalogue, mission actions (skip/complete/restart/quit),
// mission switching/replay via native UI events, and teleport-to-marker.
// See command-evidence.md for all PE-verified call sites, globals and struct offsets.
const msProfile = PROFILE.commands.mission;
const [
    MS_OBJ_BC_COUNT, MS_OBJ_BC_PTR, MS_OBJ_BC_STATE, MS_OBJ_TEXT, MS_OBJ_TRANSPORT,
    MS_OBJ_TIMER, MS_OBJ_BC_ENABLED, MS_OBJ_SHOW
] = msProfile.objectives;
const [
    MS_CNT_GROUPS_CNT, MS_CNT_GROUPS_PTR, MS_CNT_GROUP_STRIDE, MS_CNT_SLOTS_OFF,
    MS_CNT_SLOT_STRIDE, MS_CNT_WRAP_OFF, MS_CNT_GC_OFF, MS_STR_LEN, MS_STR_FLAGS, MS_STR_DATA
] = msProfile.container;
const [
    MS_Q_VISIBLE, MS_Q_ANY, MS_Q_QUIT_EN, MS_Q_QUIT_TXT, MS_Q_SKIP_EN, MS_Q_SKIP_TXT,
    MS_Q_RST_STG_EN, MS_Q_RST_STG_TXT, MS_Q_RST_MSN_EN, MS_Q_RST_MSN_TXT, MS_Q_HEADER, MS_Q_SUBHEADER
] = msProfile.quitObj;
const [MS_THR_HASH, MS_THR_STATE, MS_THR_ID, MS_THR_PAUSED] = msProfile.thread;
const [
    MS_UI_CB_GCNT, MS_UI_CB_GPTR, MS_UI_CB_GSTRIDE, MS_UI_CB_SLOTS, MS_UI_CB_SSTRIDE,
    MS_UI_Q_GCNT, MS_UI_Q_GPTR, MS_UI_Q_GSTRIDE, MS_UI_Q_SLOTS, MS_UI_Q_SSTRIDE
] = msProfile.uiMgr;
const [MS_CM_ITEMS, MS_CM_COUNT, MS_CM_UIDX, MS_CM_ID, MS_CM_DESC, MS_CM_TEX] = msProfile.cmissions;
const [
    MS_MK_GCNT, MS_MK_GPTR, MS_MK_GSTRIDE, MS_MK_SLOTS, MS_MK_SSTRIDE, MS_MK_CONTENT,
    MS_MK_BBUCKETS, MS_MK_BCOUNT, MS_MK_NALPHA, MS_MK_NNEXT
] = msProfile.markers;
const [
    MS_BL_NAME_PTR, MS_BL_NAME_HASH, MS_BL_OBJ_ENT, MS_BL_AREA_POS, MS_BL_AREA_RAD,
    MS_BL_AREA_ARC, MS_BL_AREA_SHAPE
] = msProfile.blipExt;
const [
    MS_EV_INSTANCED_ACTION, MS_H_QUIT_CONTAINER, MS_CH_PAUSE_MENU, MS_CH_PROGRESS_MENU,
    MS_CH_FEED, MS_H_FEED_ACCEPT, MS_H_ITEM_SELECTED, MS_CH_TASK_LOG, MS_CH_MAP_MENU,
    MS_UI_RESTART_STAGE, MS_UI_RESTART_MISSION, MS_UI_QUIT_MISSION, MS_UI_SKIP_STAGE
] = msProfile.hashes;

const msStyleByHash = new Map(msProfile.blipStyles.map(([h, name]) => [h >>> 0, name]));
const msScriptByHash = new Map(msProfile.scripts.map(([h, name]) => [h >>> 0, name]));
const msChannelNames = new Map([
    [MS_CH_PAUSE_MENU >>> 0, "PAUSE_MENU"],
    [MS_CH_PROGRESS_MENU >>> 0, "PROGRESS_MENU"],
    [MS_CH_FEED >>> 0, "Feed"],
    [MS_CH_TASK_LOG >>> 0, "TASK_LOG"],
    [MS_CH_MAP_MENU >>> 0, "MAP_MENU"]
]);

const msCatalogueList = msProfile.catalogue.map(([uniqueIndex, missionId, missionHash, chapter, descriptionKey, descriptionHash, textureName]) =>
    Object.freeze({
        uniqueIndex,
        missionId,
        missionHash: missionHash >>> 0,
        missionHashHex: hex(missionHash >>> 0),
        chapter,
        descriptionKey,
        descriptionHash: descriptionHash >>> 0,
        descriptionHashHex: hex(descriptionHash >>> 0),
        textureName
    }));
const msCatalogueByHash = new Map(msCatalogueList.map(m => [m.missionHash, m]));
const msCatalogueById = new Map(msCatalogueList.map(m => [m.missionId.toLowerCase(), m]));
const msCatalogueByIndex = new Map(msCatalogueList.map(m => [m.uniqueIndex, m]));

const MS_BREADCRUMB_STATES = Object.freeze({0:"pending", 1:"active", 2:"completed"});
const MS_ACTIONS = Object.freeze({
    1: Object.freeze({code:1, key:"restartStage", uiHash:MS_UI_RESTART_STAGE >>> 0, name:"RestartStageForInstancedMission"}),
    2: Object.freeze({code:2, key:"restartMission", uiHash:MS_UI_RESTART_MISSION >>> 0, name:"RestartInstancedMission"}),
    3: Object.freeze({code:3, key:"quitMission", uiHash:MS_UI_QUIT_MISSION >>> 0, name:"QuitInstancedMission"}),
    4: Object.freeze({code:4, key:"skipStage", uiHash:MS_UI_SKIP_STAGE >>> 0, name:"SkipStageForInstancedMission"})
});

let missionOpPending = null;
let missionEpoch = 0;

function resetMission() {
    ++missionEpoch;
    missionOpPending = null;
}

function msReadCString(p, maxLen = 512) {
    if (!p || p.isNull()) return null;
    return attempt(() => {
        let len = 0;
        while (len < maxLen && p.add(len).readU8() !== 0) ++len;
        if (len === 0) return "";
        return p.readUtf8String(len) ?? p.readCString(len);
    }, null);
}

function msReadScrString(p) {
    if (!p || p.isNull()) return null;
    return attempt(() => {
        const len = p.add(MS_STR_LEN).readU32();
        if (len === 0) return "";
        if (len > 4096) return null;
        const flags = p.add(MS_STR_FLAGS).readU8();
        const dataPtr = (flags & 4) !== 0 ? p.add(MS_STR_DATA).readPointer() : p.add(MS_STR_DATA);
        if (dataPtr.isNull()) return null;
        return msReadCString(dataPtr, Math.min(len, 512));
    }, null);
}

function msResolveText(overridePtr, textHash, allowNative) {
    if (overridePtr && !overridePtr.isNull()) {
        const s = msReadCString(overridePtr, 256);
        if (s) return s;
    }
    const h = textHash >>> 0;
    if (allowNative && h !== 0) {
        const res = attempt(() => regCall("gameMissionTextGet", h, 1), ptr(0));
        if (res && !res.isNull()) {
            const s = msReadCString(res, 512);
            if (s) return s;
        }
    }
    return null;
}

function msReadObjectives() {
    const prov = globalPtr("g_ObjectivesDataProvider");
    if (prov.isNull()) return null;
    const showObjective = prov.add(MS_OBJ_SHOW).readU8() !== 0;
    const breadcrumbsEnabled = prov.add(MS_OBJ_BC_ENABLED).readU8() !== 0;
    const displayTimerMs = prov.add(MS_OBJ_TIMER).readS32();
    const objectiveText = msReadCString(prov.add(MS_OBJ_TEXT), 512) ?? "";
    const transportText = msReadCString(prov.add(MS_OBJ_TRANSPORT), 512) ?? "";
    const bcCount = prov.add(MS_OBJ_BC_COUNT).readU32();
    const bcArr = prov.add(MS_OBJ_BC_PTR).readPointer();
    const breadcrumbs = [];
    if (bcCount > 0 && bcCount <= 64 && !bcArr.isNull()) {
        for (let i = 0; i < bcCount; ++i) {
            const item = pointerAt(bcArr, i);
            if (item.isNull()) continue;
            const state = item.add(MS_OBJ_BC_STATE).readU32();
            breadcrumbs.push({index:i, state, stateName:MS_BREADCRUMB_STATES[state] ?? "unknown"});
        }
    }
    let completedMilestones = 0, pendingMilestones = 0, activeMilestoneIndex = -1;
    for (const b of breadcrumbs) {
        if (b.state === 2) ++completedMilestones;
        else {
            ++pendingMilestones;
            if (b.state === 1 && activeMilestoneIndex < 0) activeMilestoneIndex = b.index;
        }
    }
    return {
        address:address(prov),
        showObjective,
        breadcrumbsEnabled,
        displayTimerMs,
        objectiveText,
        transportText,
        milestoneCount:breadcrumbs.length,
        completedMilestones,
        remainingMilestones:pendingMilestones,
        activeMilestoneIndex:activeMilestoneIndex >= 0 ? activeMilestoneIndex : null,
        breadcrumbs
    };
}

function msReadInstanced(allowNative) {
    const tbl = root("g_ScriptDataContainers");
    const groupCount = tbl.add(MS_CNT_GROUPS_CNT).readU32();
    const groupsPtr = tbl.add(MS_CNT_GROUPS_PTR).readPointer();
    if (groupCount === 0 || groupCount > 4096 || groupsPtr.isNull()) return null;
    let foundWrap = null;
    for (let g = 0; g < groupCount && !foundWrap; ++g) {
        const group = groupsPtr.add(g * MS_CNT_GROUP_STRIDE);
        const ctrl = new Uint8Array(group.readByteArray(16));
        for (let s = 0; s < 16; ++s) {
            if ((ctrl[s] & 0x80) !== 0) continue;
            const slot = group.add(MS_CNT_SLOTS_OFF + s * MS_CNT_SLOT_STRIDE);
            if (slot.readU32() === (MS_H_QUIT_CONTAINER >>> 0)) {
                foundWrap = slot.add(MS_CNT_WRAP_OFF).readPointer();
                break;
            }
        }
    }
    if (!foundWrap || foundWrap.isNull()) return null;
    const gcHandle = foundWrap.add(MS_CNT_GC_OFF).readU32();
    if (!gcHandle) {
        return {found:true, gcHandle:0, resolved:false, optionsVisible:false, anyOptionsEnabled:false};
    }
    if (!allowNative) {
        return {found:true, gcHandle, resolved:false};
    }
    const scrObj = attempt(() => regCall("gameMissionGcResolve", gcHandle >>> 0), ptr(0));
    if (!scrObj || scrObj.isNull()) {
        return {found:true, gcHandle, resolved:false, optionsVisible:false, anyOptionsEnabled:false};
    }
    return {
        found:true,
        gcHandle,
        resolved:true,
        objectAddress:address(scrObj),
        optionsVisible:scrObj.add(MS_Q_VISIBLE).readU8() !== 0,
        anyOptionsEnabled:scrObj.add(MS_Q_ANY).readU8() !== 0,
        header:msReadScrString(scrObj.add(MS_Q_HEADER).readPointer()),
        subHeader:msReadScrString(scrObj.add(MS_Q_SUBHEADER).readPointer()),
        quitMissionEnabled:scrObj.add(MS_Q_QUIT_EN).readU8() !== 0,
        quitMissionText:msReadScrString(scrObj.add(MS_Q_QUIT_TXT).readPointer()),
        skipStageEnabled:scrObj.add(MS_Q_SKIP_EN).readU8() !== 0,
        skipStageText:msReadScrString(scrObj.add(MS_Q_SKIP_TXT).readPointer()),
        restartStageEnabled:scrObj.add(MS_Q_RST_STG_EN).readU8() !== 0,
        restartStageText:msReadScrString(scrObj.add(MS_Q_RST_STG_TXT).readPointer()),
        restartMissionEnabled:scrObj.add(MS_Q_RST_MSN_EN).readU8() !== 0,
        restartMissionText:msReadScrString(scrObj.add(MS_Q_RST_MSN_TXT).readPointer())
    };
}

function msReadUiChannels() {
    const mgr = globalPtr("g_UIScriptEventMgr");
    if (mgr.isNull()) return {available:false, address:null, callbacks:[], activeNames:[], activeHashes:[]};
    const gCount = mgr.add(MS_UI_CB_GCNT).readU32();
    const gPtr = mgr.add(MS_UI_CB_GPTR).readPointer();
    const callbacks = [];
    if (gCount > 0 && gCount <= 4096 && !gPtr.isNull()) {
        for (let g = 0; g < gCount; ++g) {
            const group = gPtr.add(g * MS_UI_CB_GSTRIDE);
            const ctrl = new Uint8Array(group.readByteArray(16));
            for (let s = 0; s < 16; ++s) {
                if ((ctrl[s] & 0x80) !== 0) continue;
                const slot = group.add(MS_UI_CB_SLOTS + s * MS_UI_CB_SSTRIDE);
                const chHash = slot.readU32();
                const gcClosure = slot.add(4).readU32();
                const threadId = slot.add(8).readU32();
                callbacks.push({
                    hash:chHash,
                    hashHex:hex(chHash),
                    name:msChannelNames.get(chHash) ?? null,
                    gcClosure,
                    threadId
                });
            }
        }
    }
    return {
        available:true,
        address:address(mgr),
        callbacks,
        activeNames:callbacks.map(c => c.name).filter(Boolean),
        activeHashes:callbacks.map(c => c.hash)
    };
}

function msReadMissionThreads() {
    const data = globalPtr("threads");
    const count = root("threadCount").readU16();
    if (data.isNull() || count > 2048) return {totalActive:0, items:[]};
    let totalActive = 0;
    const items = [];
    for (let i = 0; i < count; ++i) {
        const t = pointerAt(data, i);
        if (t.isNull()) continue;
        const info = attempt(() => {
            const threadId = t.add(MS_THR_ID).readU32();
            const state = t.add(MS_THR_STATE).readU8();
            if (!threadId || !state) return null;
            const scriptHash = t.add(MS_THR_HASH).readU32();
            const paused = t.add(MS_THR_PAUSED).readU8() !== 0;
            return {index:i, threadId, state, paused, scriptHash, scriptHashHex:hex(scriptHash),
                    name:msScriptByHash.get(scriptHash) ?? msCatalogueByHash.get(scriptHash)?.missionId ?? null};
        }, null);
        if (!info) continue;
        ++totalActive;
        if (info.name) items.push(info);
    }
    return {totalActive, items};
}

function msDecodeBlipSource(blip) {
    const srcPtr = blip.get("source");
    if (srcPtr.isNull()) return {sourceType:"none", position:null};
    const vt = attempt(() => srcPtr.readPointer(), ptr(0));
    if (vt.equals(root("WM_VT_BLIPSRC_COORD"))) {
        const src = view("wmBlipCoordSource", srcPtr);
        const pos = vec(src.at("position"));
        return {sourceType:"coord", position:validPoint(pos) ? pos : null, headingDeg:src.get("headingDeg")};
    }
    if (vt.equals(root("WM_VT_BLIPSRC_OBJREF"))) {
        const entPtr = attempt(() => srcPtr.add(MS_BL_OBJ_ENT).readPointer(), ptr(0));
        if (entPtr.isNull()) return {sourceType:"entity", position:null, entityHandle:null, entityClass:null};
        const pos = attempt(() => position(entPtr.add(K.WM_ENT_POS)), null);
        const handle = attempt(() => view("fwEntity", entPtr).get("handle"), null);
        const ent = handle ? attempt(() => entities.resolve(handle), null) : null;
        return {
            sourceType:"entity",
            position:validPoint(pos) ? pos : null,
            entityHandle:ent?.handle ?? handle,
            entityClass:ent?.className ?? null
        };
    }
    if (vt.equals(root("WM_VT_BLIPSRC_AREA"))) {
        const pos = attempt(() => vec(srcPtr.add(MS_BL_AREA_POS)), null);
        const radius = attempt(() => srcPtr.add(MS_BL_AREA_RAD).readFloat(), null);
        const arcDeg = attempt(() => srcPtr.add(MS_BL_AREA_ARC).readU16(), null);
        const shape = attempt(() => srcPtr.add(MS_BL_AREA_SHAPE).readU8(), null);
        return {sourceType:"area", position:validPoint(pos) ? pos : null, radius, arcDeg, shape};
    }
    return {sourceType:"unknown", sourceVtable:address(vt), position:null};
}

function msLookupMarkerBlipAlpha(mgr, blipId) {
    if (!mgr || mgr.isNull()) return null;
    const buckets = mgr.add(MS_MK_BBUCKETS).readPointer();
    const bCount = mgr.add(MS_MK_BCOUNT).readU32();
    if (buckets.isNull() || bCount === 0 || bCount > 65536) return null;
    let node = pointerAt(buckets, (blipId >>> 0) % bCount);
    for (let steps = 0; steps < 64 && !node.isNull(); ++steps) {
        if (node.readU32() === (blipId >>> 0)) return node.add(MS_MK_NALPHA).readFloat();
        node = node.add(MS_MK_NNEXT).readPointer();
    }
    return null;
}

function msReadWorldMarkers(playerPos) {
    const mgr = globalPtr("g_GameplayMarkerMgr");
    if (mgr.isNull()) return [];
    const gCount = mgr.add(MS_MK_GCNT).readU32();
    const gPtr = mgr.add(MS_MK_GPTR).readPointer();
    if (gCount === 0 || gCount > 4096 || gPtr.isNull()) return [];
    const contentVt = root("WM_VT_MARKER_CONTENT");
    const items = [];
    for (let g = 0; g < gCount; ++g) {
        const group = gPtr.add(g * MS_MK_GSTRIDE);
        const ctrl = new Uint8Array(group.readByteArray(16));
        for (let s = 0; s < 16; ++s) {
            if ((ctrl[s] & 0x80) !== 0) continue;
            const slot = group.add(MS_MK_SLOTS + s * MS_MK_SSTRIDE);
            const id = slot.readU32();
            const markerObj = slot.add(8).readPointer();
            if (markerObj.isNull()) continue;
            const row = attempt(() => {
                const contentPtr = markerObj.add(MS_MK_CONTENT).readPointer();
                if (contentPtr.isNull()) return null;
                const content = view("wmGameplayMarkerContent", contentPtr);
                const vt = content.get("vtable");
                if (!vt.equals(contentVt)) return null;
                const el = content.get("elem", 0);
                const pos = vec(el.at("position"));
                if (!validPoint(pos)) return null;
                const scale = vec(el.at("scale"));
                return {
                    id,
                    typeHash:content.get("typeHash"),
                    typeHashHex:hex(content.get("typeHash")),
                    alpha:content.get("alpha"),
                    position:pos,
                    scale,
                    technique:hex(el.get("technique")),
                    colourHandle:hex(el.get("colourHandle")),
                    distance:playerPos ? length(delta(pos, playerPos)) : null
                };
            }, null);
            if (row) items.push(row);
        }
    }
    if (playerPos) items.sort((a, b) => (a.distance ?? Infinity) - (b.distance ?? Infinity));
    return items;
}

function msClassifyBlip(baseStyleName, styleNames, hasMarkerAlpha, isWaypointBlip) {
    const all = [baseStyleName, ...styleNames].filter(Boolean);
    let category = "other";
    if (all.some(s => s === "BLIP_STYLE_OBJECTIVE" || s === "BLIP_OBJECTIVE")) category = "objective";
    else if (isWaypointBlip || all.some(s => s === "BLIP_STYLE_WAYPOINT")) category = "waypoint";
    else if (all.some(s => s.includes("MISSION_STORY"))) category = "mission_story";
    else if (all.some(s => s.includes("MISSION_SIDE"))) category = "mission_side";
    else if (all.some(s => s.includes("MISSION_OPTIONAL"))) category = "mission_optional";
    else if (all.some(s => s === "BLIP_STYLE_ENEMY")) category = "enemy";
    else if (all.some(s => s.startsWith("BLIP_STYLE_ACTIVITY_") || s.startsWith("BLIP_STYLE_ACT_"))) category = "activity";
    else if (all.some(s => s.startsWith("BLIP_STYLE_SAFEHOUSE"))) category = "safehouse";
    else if (all.some(s => s.includes("VEHICLE"))) category = "vehicle";
    else if (all.some(s => s.includes("STORE_"))) category = "store";
    else if (hasMarkerAlpha) category = "objective";
    const isMission = category === "objective" || category === "mission_story" ||
        category === "mission_side" || category === "mission_optional" || hasMarkerAlpha;
    return {category, isMission};
}

function msReadBlips(playerPos, options = {}) {
    const allowNative = options.allowNative !== false;
    const onlyMission = options.onlyMission === true;
    const categoryFilter = typeof options.category === "string" ? options.category.trim().toLowerCase() : null;
    const queryFilter = typeof options.query === "string" ? options.query.trim().toLowerCase() : null;
    const maxItems = integer(options.limit ?? 256, 1024, 1);
    const pool = view("fwBasePool", globalPtr("g_fwuiBlipPool_maybe"));
    if (!pool || pool.get("elemSize") !== sizeOf("wmFwuiBlip")) return [];
    const mask = pool.get("usedMask"), n = pool.get("capacity");
    const slots = pool.get("slotWords"), data = pool.get("storage");
    if (n > 0x1000000 || !mask || data.isNull() || slots.isNull()) return [];
    const markerMgr = globalPtr("g_GameplayMarkerMgr");
    const wpBlipPtr = attempt(() => view("wmWaypointMgr", root("g_WaypointMgr_maybe")).get("slots", 0).get("blip"), ptr(0));
    const items = [];
    const scanCap = Math.min(n, 4096);
    for (let i = 0; i < scanCap; ++i) {
        const word = slots.add(4 * i), before = word.readU32();
        if ((mask & ~before) !== 0) continue;
        const row = attempt(() => {
            const blip = view("wmFwuiBlip", data, i);
            if (blip.get("pendingDelete") || (blip.get("id") >>> 8) !== i) return null;
            const id = blip.get("id");
            const baseStyle = blip.get("baseStyle");
            const baseStyleName = msStyleByHash.get(baseStyle >>> 0) ?? null;
            const sCount = blip.get("styleCount"), sArr = blip.get("styleStack");
            const styleHashes = [], styleNames = [];
            if (sCount <= 32 && sCount <= blip.get("styleCap") && !sArr.isNull()) {
                for (let j = 0; j < sCount; ++j) {
                    const h = sArr.add(j * 4).readU32();
                    styleHashes.push(hex(h));
                    const nm = msStyleByHash.get(h >>> 0);
                    if (nm) styleNames.push(nm);
                }
            }
            const src = msDecodeBlipSource(blip);
            const nameOverride = blip.ptr.add(MS_BL_NAME_PTR).readPointer();
            const nameHash = blip.ptr.add(MS_BL_NAME_HASH).readU32();
            const label = msResolveText(nameOverride, nameHash, allowNative);
            const markerAlpha = msLookupMarkerBlipAlpha(markerMgr, id);
            const isWaypointBlip = !wpBlipPtr.isNull() && blip.ptr.equals(wpBlipPtr);
            const {category, isMission} = msClassifyBlip(baseStyleName, styleNames, markerAlpha !== null, isWaypointBlip);
            if (word.readU32() !== before || blip.get("id") !== id) return null;
            return {
                id,
                poolIndex:blip.get("poolIndex"),
                priority:blip.get("priority"),
                displayRange:blip.get("displayRange"),
                baseStyle:hex(baseStyle),
                baseStyleName,
                styles:styleHashes,
                styleNames,
                nameHash:nameHash ? hex(nameHash) : null,
                label,
                category,
                isMission,
                markerAlpha,
                ...src,
                distance:playerPos && src.position ? length(delta(src.position, playerPos)) : null
            };
        }, null);
        if (!row) continue;
        if (onlyMission && !row.isMission) continue;
        if (categoryFilter && row.category !== categoryFilter) continue;
        if (queryFilter) {
            const hay = [row.label, row.baseStyleName, row.category, ...row.styleNames].filter(Boolean).join(" ").toLowerCase();
            if (!hay.includes(queryFilter)) continue;
        }
        items.push(row);
    }
    const catRank = {objective:0, mission_story:1, mission_side:2, mission_optional:3, enemy:4, waypoint:5};
    items.sort((a, b) => {
        const ra = own(catRank, a.category) ? catRank[a.category] : 9;
        const rb = own(catRank, b.category) ? catRank[b.category] : 9;
        if (ra !== rb) return ra - rb;
        return (a.distance ?? Infinity) - (b.distance ?? Infinity);
    });
    return items.slice(0, maxItems);
}

function msReadGpsSlot(slotIndex, playerPos) {
    const mgr = globalPtr("g_GpsMgr");
    if (mgr.isNull()) return null;
    const slots = mgr.add(apMeta.gpsSlotsOffset).readPointer();
    if (slots.isNull()) return null;
    const [stride, cntOff, , , , modeOff, enOff, destOff, solverOff, validOff, totalOff] = apMeta.gps;
    const slot = slots.add(slotIndex * stride);
    const pointCount = slot.add(cntOff).readU32();
    const activeMode = slot.add(modeOff).readU8();
    const enabled = slot.add(enOff).readU8() !== 0;
    const solverState = slot.add(solverOff).readU32();
    const validFlags = slot.add(validOff).readU32();
    const totalDistance = slot.add(totalOff).readFloat();
    const destination = vec(slot.add(destOff));
    const hasDest = validPoint(destination) && (destination.x !== 0 || destination.y !== 0 || destination.z !== 0);
    const active = enabled && (activeMode !== 0 || pointCount > 0 || (validFlags & 3) !== 0) && hasDest;
    return {
        slot:slotIndex,
        active,
        enabled,
        activeMode,
        solverState,
        validFlags,
        pointCount:pointCount <= AP_MAX_GPS_POINTS ? pointCount : 0,
        totalDistance:Number.isFinite(totalDistance) ? totalDistance : null,
        destination:hasDest ? destination : null,
        distance:playerPos && hasDest ? length(delta(destination, playerPos)) : null
    };
}

function msReadWaypointSlots() {
    const mgr = view("wmWaypointMgr", root("g_WaypointMgr_maybe"));
    return sequence(3, i => {
        const slot = mgr.get("slots", i);
        const blip = slot.follow("blip", "wmFwuiBlip");
        return {
            slot:i,
            ...slot.snapshot(["x", "y", "state", "pendingSet", "entityHandle", "hasEntity"]),
            set:!!blip || !!slot.get("pendingSet"),
            blipId:blip ? blip.get("id") : null
        };
    });
}

function msSelectPrimaryTarget(worldMarkers, blips, missionGps, waypointGps, allowWaypoint = false) {
    const objectiveBlips = blips.filter(b => b.category === "objective" && validPoint(b.position));
    if (objectiveBlips.length) {
        objectiveBlips.sort((a, b) => {
            const ma = a.markerAlpha !== null ? 0 : 1, mb = b.markerAlpha !== null ? 0 : 1;
            if (ma !== mb) return ma - mb;
            if (b.priority !== a.priority) return b.priority - a.priority;
            return (a.distance ?? Infinity) - (b.distance ?? Infinity);
        });
        const b = objectiveBlips[0];
        return {kind:"blip", id:b.id, category:b.category, label:b.label ?? b.baseStyleName ?? "objective",
                sourceType:b.sourceType, entityHandle:b.entityHandle ?? null, position:b.position, distance:b.distance};
    }
    if (missionGps?.active && validPoint(missionGps.destination)) {
        return {kind:"missionGps", id:1, category:"objective", label:"Mission GPS",
                sourceType:"gps", entityHandle:null, position:missionGps.destination, distance:missionGps.distance};
    }
    const activeMarkers = worldMarkers.filter(m => validPoint(m.position));
    if (activeMarkers.length) {
        const m = activeMarkers.find(x => x.alpha > 0) ?? activeMarkers[0];
        return {kind:"worldMarker", id:m.id, category:"marker", label:"3D Marker " + m.typeHashHex,
                sourceType:"marker", entityHandle:null, position:m.position, distance:m.distance};
    }
    const missionBlip = blips.find(b => b.isMission && validPoint(b.position));
    if (missionBlip) {
        return {kind:"blip", id:missionBlip.id, category:missionBlip.category,
                label:missionBlip.label ?? missionBlip.baseStyleName ?? missionBlip.category,
                sourceType:missionBlip.sourceType, entityHandle:missionBlip.entityHandle ?? null,
                position:missionBlip.position, distance:missionBlip.distance};
    }
    if (allowWaypoint) {
        const wpBlip = blips.find(b => b.category === "waypoint" && validPoint(b.position));
        if (waypointGps?.active && validPoint(waypointGps.destination)) {
            const stale = wpBlip && Math.hypot(wpBlip.position.x - waypointGps.destination.x,
                                               wpBlip.position.y - waypointGps.destination.y) > 25;
            if (!stale) {
                return {kind:"waypointGps", id:0, category:"waypoint", label:"Waypoint GPS",
                        sourceType:"gps", entityHandle:null, position:waypointGps.destination, distance:waypointGps.distance};
            }
        }
        if (wpBlip) {
            return {kind:"blip", id:wpBlip.id, category:"waypoint", label:wpBlip.label ?? "Waypoint",
                    sourceType:wpBlip.sourceType, entityHandle:wpBlip.entityHandle ?? null,
                    position:wpBlip.position, distance:wpBlip.distance};
        }
    }
    return null;
}

function msReadMarkersBundle(options = {}) {
    const allowNative = options.allowNative !== false;
    const playerPos = attempt(() => entities.player()?.position ?? null, null);
    const worldMarkers = attempt(() => msReadWorldMarkers(playerPos), []);
    const blipsList = attempt(() => msReadBlips(playerPos, options), []);
    const missionGps = attempt(() => msReadGpsSlot(1, playerPos), null);
    const waypointGps = attempt(() => msReadGpsSlot(0, playerPos), null);
    const waypointSlots = attempt(msReadWaypointSlots, []);
    const primaryTarget = msSelectPrimaryTarget(worldMarkers, blipsList, missionGps, waypointGps, options.allowWaypoint === true);
    return {
        playerPosition:playerPos,
        primaryTarget,
        worldMarkers,
        blips:blipsList,
        missionBlips:blipsList.filter(b => b.isMission),
        missionGps,
        waypointGps,
        waypointSlots,
        counts:{
            worldMarkers:worldMarkers.length,
            blips:blipsList.length,
            missionBlips:blipsList.filter(b => b.isMission).length
        }
    };
}

function msReadCatalogue(allowNative) {
    const currentHash = allowNative ? (attempt(() => gameCall("gameMissionCurrentStat") >>> 0, 0) >>> 0) : 0;
    const cm = globalPtr("g_CMissions");
    const liveEntries = [];
    let source = "static";
    if (!cm.isNull()) {
        const itemsPtr = cm.add(MS_CM_ITEMS).readPointer();
        const count = cm.add(MS_CM_COUNT).readU16();
        if (!itemsPtr.isNull() && count > 0 && count <= 512) {
            source = "live";
            for (let i = 0; i < count; ++i) {
                const entry = pointerAt(itemsPtr, i);
                if (entry.isNull()) continue;
                const row = attempt(() => {
                    const uniqueIndex = entry.add(MS_CM_UIDX).readU32();
                    const missionHash = entry.add(MS_CM_ID).readU32();
                    const descriptionHash = entry.add(MS_CM_DESC).readU32();
                    const textureHash = entry.add(MS_CM_TEX).readU32();
                    const meta = msCatalogueByHash.get(missionHash) ?? msCatalogueByIndex.get(uniqueIndex) ?? null;
                    const completed = allowNative ? ((gameCall("gameMissionIsUnlocked", 0, missionHash >>> 0) & 0xff) !== 0) : null;
                    const description = msResolveText(null, descriptionHash, allowNative);
                    return {
                        uniqueIndex,
                        missionId:meta?.missionId ?? null,
                        missionHash,
                        missionHashHex:hex(missionHash),
                        chapter:meta?.chapter ?? null,
                        descriptionKey:meta?.descriptionKey ?? null,
                        descriptionHash,
                        descriptionHashHex:hex(descriptionHash),
                        description,
                        textureName:meta?.textureName ?? null,
                        textureHashHex:hex(textureHash),
                        completed,
                        isCurrent:currentHash !== 0 && missionHash === currentHash
                    };
                }, null);
                if (row) liveEntries.push(row);
            }
        }
    }
    const items = liveEntries.length ? liveEntries : msCatalogueList.map(meta => ({
        uniqueIndex:meta.uniqueIndex,
        missionId:meta.missionId,
        missionHash:meta.missionHash,
        missionHashHex:meta.missionHashHex,
        chapter:meta.chapter,
        descriptionKey:meta.descriptionKey,
        descriptionHash:meta.descriptionHash,
        descriptionHashHex:meta.descriptionHashHex,
        description:msResolveText(null, meta.descriptionHash, allowNative),
        textureName:meta.textureName,
        textureHashHex:meta.textureName ? hex(hash(meta.textureName)) : null,
        completed:allowNative ? ((gameCall("gameMissionIsUnlocked", 0, meta.missionHash >>> 0) & 0xff) !== 0) : null,
        isCurrent:currentHash !== 0 && meta.missionHash === currentHash
    }));
    const current = currentHash ? (items.find(m => m.missionHash === currentHash) ?? {
        uniqueIndex:null, missionId:msCatalogueByHash.get(currentHash)?.missionId ?? null,
        missionHash:currentHash, missionHashHex:hex(currentHash)
    }) : null;
    return {source, currentHash, currentHashHex:currentHash ? hex(currentHash) : null, current, total:items.length, items};
}

function msReadStatus(allowNative) {
    const objectives = attempt(msReadObjectives, null);
    const instanced = attempt(() => msReadInstanced(allowNative), null);
    const uiChannels = attempt(msReadUiChannels, {available:false, address:null, callbacks:[], activeNames:[], activeHashes:[]});
    const missionThreads = attempt(msReadMissionThreads, {totalActive:0, items:[]});
    const currentHash = allowNative ? (attempt(() => gameCall("gameMissionCurrentStat") >>> 0, 0) >>> 0) : 0;
    const currentMeta = currentHash ? (msCatalogueByHash.get(currentHash) ?? null) : null;
    const currentUnlocked = allowNative && currentHash ? ((gameCall("gameMissionIsUnlocked", 0, currentHash) & 0xff) !== 0) : null;
    const currentDescription = currentMeta ? msResolveText(null, currentMeta.descriptionHash, allowNative) : null;
    const markers = msReadMarkersBundle({allowNative, onlyMission:false, limit:64});
    const active = !!(
        instanced?.optionsVisible ||
        objectives?.showObjective ||
        (objectives?.objectiveText && objectives.objectiveText.length > 0) ||
        (objectives?.breadcrumbsEnabled && objectives?.remainingMilestones > 0) ||
        markers.missionGps?.active ||
        markers.counts.worldMarkers > 0
    );
    return {
        active,
        busy:!!missionOpPending,
        currentMission:currentHash ? {
            missionHash:currentHash,
            missionHashHex:hex(currentHash),
            missionId:currentMeta?.missionId ?? null,
            uniqueIndex:currentMeta?.uniqueIndex ?? null,
            chapter:currentMeta?.chapter ?? null,
            descriptionKey:currentMeta?.descriptionKey ?? null,
            description:currentDescription,
            completed:currentUnlocked
        } : null,
        objectives,
        instanced,
        primaryTarget:markers.primaryTarget,
        counts:markers.counts,
        missionGps:markers.missionGps,
        uiChannels,
        threads:missionThreads
    };
}

function missionSnapshot() {
    return msReadStatus(false);
}

function msRunFrame(fn, allowPaused = true) {
    return enqueueFrame(() => {
        if (savePending) throw new Error("Save or load in progress");
        if (!game.status().verified) throw new Error("Game image changed");
        const state = app();
        if (state.state !== enums.CAppState.CAPP_RUNGAME)
            throw new Error("Game is not in active gameplay state");
        if (state.systemPaused || (!allowPaused && state.gamePaused))
            throw new Error("Resume gameplay before issuing a mission command");
        return fn(state);
    });
}

async function msWaitFrames(count, epoch) {
    for (let i = 0; i < count; ++i) {
        if (epoch !== missionEpoch) throw new Error("Mission operation interrupted");
        await msRunFrame(() => true, true);
    }
}

function msDispatchActionNow(actionCode, method = "auto", force = false) {
    const def = MS_ACTIONS[actionCode];
    if (!def) throw new RangeError("Unknown instanced mission action " + actionCode);
    if (method !== "auto" && method !== "scriptEvent" && method !== "uiEvent")
        throw new RangeError("Method must be 'auto', 'scriptEvent', or 'uiEvent'");
    if (method === "uiEvent") {
        const uiMgr = globalPtr("g_UIScriptEventMgr");
        if (uiMgr.isNull()) throw new Error("UIScriptEventMgr unavailable");
        const channels = msReadUiChannels();
        if (!force && !channels.activeHashes.includes(MS_CH_PAUSE_MENU >>> 0))
            throw new Error("PAUSE_MENU UI listener is not active (use method: 'scriptEvent' or {force: true})");
        const ev = Memory.alloc(24);
        ev.writeByteArray(new Uint8Array(24).buffer);
        ev.writeU32(MS_H_ITEM_SELECTED >>> 0);
        ev.add(8).writeU32(def.uiHash >>> 0);
        const rc = gameCall("gameMissionUiPostEvent", uiMgr, MS_CH_PAUSE_MENU >>> 0, ev);
        return {method:"uiEvent", action:def.key, actionCode:def.code, uiHash:hex(def.uiHash), postResult:rc >>> 0};
    }
    const payload = Memory.alloc(8);
    payload.writeU32(def.code >>> 0);
    payload.add(4).writeU32(0);
    gameCall("gameMissionScriptEvent", MS_EV_INSTANCED_ACTION >>> 0, payload, 4);
    return {method:"scriptEvent", action:def.key, actionCode:def.code, eventHash:hex(MS_EV_INSTANCED_ACTION >>> 0)};
}

function msPostUiSelectedNow(channelHash, hashParam, intParam = 0) {
    const uiMgr = globalPtr("g_UIScriptEventMgr");
    if (uiMgr.isNull()) throw new Error("UIScriptEventMgr unavailable");
    const ev = Memory.alloc(24);
    ev.writeByteArray(new Uint8Array(24).buffer);
    ev.writeU32(MS_H_ITEM_SELECTED >>> 0);
    ev.add(4).writeU32(intParam >>> 0);
    ev.add(8).writeU32(hashParam >>> 0);
    return gameCall("gameMissionUiPostEvent", uiMgr, channelHash >>> 0, ev) >>> 0;
}

function msResolveMission(query, entries) {
    if (query == null) throw new TypeError("Specify a mission name, unique index, or hash");
    if (typeof query === "object") {
        const inner = query.missionId ?? query.id ?? query.missionHash ?? query.hash ?? query.uniqueIndex ?? query.index;
        if (inner == null) throw new TypeError("Mission object must specify missionId, uniqueIndex, or hash");
        return msResolveMission(inner, entries);
    }
    if (typeof query === "number") {
        const n = integer(query);
        const byIdx = entries.find(m => m.uniqueIndex === n);
        if (byIdx) return byIdx;
        const byHash = entries.find(m => m.missionHash === (n >>> 0));
        if (byHash) return byHash;
        throw new RangeError("Unknown mission index or hash " + query);
    }
    if (typeof query !== "string") throw new TypeError("Expected mission name, unique index, or hash");
    const trimmed = query.trim();
    if (!trimmed) throw new RangeError("Mission name cannot be empty");
    if (/^(?:0x[\da-f]+|\d+)$/i.test(trimmed)) return msResolveMission(Number(trimmed), entries);
    const needle = trimmed.toLowerCase();
    const exactId = entries.find(m => m.missionId && m.missionId.toLowerCase() === needle);
    if (exactId) return exactId;
    const hashed = hash(trimmed);
    const exactHash = entries.find(m => m.missionHash === hashed);
    if (exactHash) return exactHash;
    const matches = entries.filter(m =>
        (m.missionId && m.missionId.toLowerCase().includes(needle)) ||
        (m.descriptionKey && m.descriptionKey.toLowerCase().includes(needle)) ||
        (m.description && m.description.toLowerCase().includes(needle)) ||
        (m.textureName && m.textureName.toLowerCase().includes(needle))
    );
    if (matches.length === 1) return matches[0];
    if (matches.length > 1) {
        const preview = matches.slice(0, 6).map(m => `${m.uniqueIndex}:${m.missionId ?? m.missionHashHex}`).join(", ");
        throw new RangeError(`Ambiguous mission ${JSON.stringify(query)} (${matches.length} matches: ${preview})`);
    }
    throw new RangeError("Unknown mission " + JSON.stringify(query));
}

function msStepChanged(before, after) {
    const bObj = before.objectives, aObj = after.objectives;
    if ((bObj?.completedMilestones ?? 0) !== (aObj?.completedMilestones ?? 0)) return true;
    if ((bObj?.remainingMilestones ?? 0) !== (aObj?.remainingMilestones ?? 0)) return true;
    if ((bObj?.activeMilestoneIndex ?? -1) !== (aObj?.activeMilestoneIndex ?? -1)) return true;
    if ((bObj?.objectiveText ?? "") !== (aObj?.objectiveText ?? "")) return true;
    if ((bObj?.showObjective ?? false) !== (aObj?.showObjective ?? false)) return true;
    if ((before.instanced?.optionsVisible ?? false) !== (after.instanced?.optionsVisible ?? false)) return true;
    if ((before.currentMission?.missionHash ?? 0) !== (after.currentMission?.missionHash ?? 0)) return true;
    return false;
}

// ---- Public Mission API ----

async function missionMarkers(options = {}) {
    if (options != null && typeof options !== "object") throw new TypeError("Expected options object");
    return msRunFrame(() => msReadMarkersBundle({...options, allowNative:true}), true);
}

async function missionStatus() {
    return msRunFrame(() => msReadStatus(true), true);
}
function activeMissions() { return missionStatus(); }

async function listMissions(query, options = {}) {
    if (query && typeof query === "object") { options = query; query = options.query; }
    const needle = query != null ? String(query).trim().toLowerCase() : "";
    const chapter = options?.chapter != null ? integer(options.chapter, 16, 1) : null;
    const onlyCompleted = options?.completed === true ? true : options?.completed === false ? false : null;
    const start = integer(options?.start ?? 0, 1024, 0);
    const limit = integer(options?.limit ?? 200, 512, 1);
    return msRunFrame(() => {
        const cat = msReadCatalogue(true);
        let filtered = cat.items;
        if (chapter !== null) filtered = filtered.filter(m => m.chapter === chapter);
        if (onlyCompleted !== null) filtered = filtered.filter(m => m.completed === onlyCompleted);
        if (needle) {
            filtered = filtered.filter(m =>
                (m.missionId && m.missionId.toLowerCase().includes(needle)) ||
                (m.descriptionKey && m.descriptionKey.toLowerCase().includes(needle)) ||
                (m.description && m.description.toLowerCase().includes(needle)) ||
                (m.textureName && m.textureName.toLowerCase().includes(needle)) ||
                m.missionHashHex.toLowerCase().includes(needle) ||
                String(m.uniqueIndex) === needle
            );
        }
        const slice = filtered.slice(start, start + limit);
        const completedCount = cat.items.filter(m => m.completed === true).length;
        return {
            source:cat.source,
            current:cat.current,
            totalCatalogue:cat.total,
            completedCount,
            matched:filtered.length,
            start,
            next:start + slice.length < filtered.length ? start + slice.length : null,
            items:slice
        };
    }, true);
}

async function msRunSingleAction(actionCode, options = {}) {
    if (options != null && typeof options !== "object") throw new TypeError("Expected options object");
    if (missionOpPending) throw new Error("Mission operation already in progress: " + missionOpPending);
    const method = options?.method ?? "auto";
    const waitFrames = integer(options?.waitFrames ?? 6, 120, 0);
    const force = options?.force === true;
    const epoch = missionEpoch;
    const def = MS_ACTIONS[actionCode];
    missionOpPending = def.key;
    try {
        const {before, dispatch} = await msRunFrame(() => {
            const b = msReadStatus(true);
            const d = msDispatchActionNow(actionCode, method, force);
            return {before:b, dispatch:d};
        }, true);
        let after = before, framesWaited = 0, changed = false;
        for (let f = 0; f < waitFrames; ++f) {
            if (epoch !== missionEpoch) throw new Error("Mission operation interrupted");
            after = await msRunFrame(() => msReadStatus(true), true);
            ++framesWaited;
            if (msStepChanged(before, after)) { changed = true; break; }
        }
        if (waitFrames === 0) after = await msRunFrame(() => msReadStatus(true), true);
        return {...dispatch, changed, framesWaited, before, after};
    } finally {
        if (missionOpPending === def.key) missionOpPending = null;
    }
}

async function completeMissionMilestone(options = {}) {
    if (typeof options === "number") options = {count:options};
    if (options != null && typeof options !== "object") throw new TypeError("Expected count or options object");
    if (missionOpPending) throw new Error("Mission operation already in progress: " + missionOpPending);
    const count = integer(options?.count ?? 1, 32, 1);
    const method = options?.method ?? "auto";
    const settleFrames = integer(options?.settleFrames ?? options?.waitFrames ?? 8, 120, 0);
    const delayFrames = integer(options?.delayFrames ?? 2, 120, 0);
    const force = options?.force === true;
    const epoch = missionEpoch;
    missionOpPending = "completeMilestone";
    try {
        const before = await msRunFrame(() => msReadStatus(true), true);
        const steps = [];
        let current = before;
        for (let k = 1; k <= count; ++k) {
            if (epoch !== missionEpoch) throw new Error("Mission operation interrupted");
            const stepBefore = current;
            const dispatch = await msRunFrame(() => msDispatchActionNow(4, method, force), true);
            let stepAfter = stepBefore, framesWaited = 0, changed = false;
            const pollCap = Math.max(settleFrames, 1);
            for (let f = 0; f < pollCap; ++f) {
                if (epoch !== missionEpoch) throw new Error("Mission operation interrupted");
                stepAfter = await msRunFrame(() => msReadStatus(true), true);
                ++framesWaited;
                if (msStepChanged(stepBefore, stepAfter)) { changed = true; break; }
            }
            steps.push({
                step:k,
                ...dispatch,
                changed,
                framesWaited,
                completedBefore:stepBefore.objectives?.completedMilestones ?? null,
                completedAfter:stepAfter.objectives?.completedMilestones ?? null,
                objectiveBefore:stepBefore.objectives?.objectiveText ?? null,
                objectiveAfter:stepAfter.objectives?.objectiveText ?? null,
                activeAfter:stepAfter.active
            });
            current = stepAfter;
            if (!current.active) break;
            if (k < count && delayFrames > 0) await msWaitFrames(delayFrames, epoch);
        }
        return {
            action:"skipStage",
            requestedSteps:count,
            stepsExecuted:steps.length,
            progressed:steps.some(s => s.changed),
            missionFinished:!current.active,
            steps,
            before,
            after:current
        };
    } finally {
        if (missionOpPending === "completeMilestone") missionOpPending = null;
    }
}
function skipMissionStage(options) { return completeMissionMilestone(options); }

async function completeMission(options = {}) {
    if (options != null && typeof options !== "object") throw new TypeError("Expected options object");
    if (missionOpPending) throw new Error("Mission operation already in progress: " + missionOpPending);
    const maxStages = integer(options?.maxStages ?? 16, 32, 1);
    const settleFrames = integer(options?.settleFrames ?? 8, 120, 1);
    const delayFrames = integer(options?.delayFrames ?? 2, 120, 0);
    const stopOnNoChange = options?.stopOnNoChange !== false;
    const method = options?.method ?? "auto";
    const force = options?.force === true;
    const epoch = missionEpoch;
    missionOpPending = "completeMission";
    try {
        const before = await msRunFrame(() => msReadStatus(true), true);
        let current = before;
        const steps = [];
        let stoppedReason = "completed";
        if (!current.active && !force) {
            return {
                completed:true,
                alreadyInactive:true,
                stepsExecuted:0,
                stoppedReason:"no-active-mission",
                steps,
                before,
                after:current
            };
        }
        for (let k = 1; k <= maxStages; ++k) {
            if (epoch !== missionEpoch) throw new Error("Mission operation interrupted");
            const stepBefore = current;
            const dispatch = await msRunFrame(() => msDispatchActionNow(4, method, force), true);
            let stepAfter = stepBefore, framesWaited = 0, changed = false;
            for (let f = 0; f < settleFrames; ++f) {
                if (epoch !== missionEpoch) throw new Error("Mission operation interrupted");
                stepAfter = await msRunFrame(() => msReadStatus(true), true);
                ++framesWaited;
                if (msStepChanged(stepBefore, stepAfter)) { changed = true; break; }
            }
            steps.push({
                step:k,
                ...dispatch,
                changed,
                framesWaited,
                completedBefore:stepBefore.objectives?.completedMilestones ?? null,
                completedAfter:stepAfter.objectives?.completedMilestones ?? null,
                objectiveBefore:stepBefore.objectives?.objectiveText ?? null,
                objectiveAfter:stepAfter.objectives?.objectiveText ?? null,
                activeAfter:stepAfter.active
            });
            current = stepAfter;
            if (!current.active) { stoppedReason = "mission-inactive"; break; }
            if (stopOnNoChange && !changed) { stoppedReason = "no-state-change"; break; }
            if (k === maxStages) { stoppedReason = "max-stages-reached"; break; }
            if (delayFrames > 0) await msWaitFrames(delayFrames, epoch);
        }
        return {
            completed:!current.active,
            alreadyInactive:false,
            stepsExecuted:steps.length,
            stoppedReason,
            steps,
            before,
            after:current
        };
    } finally {
        if (missionOpPending === "completeMission") missionOpPending = null;
    }
}

function restartMissionStage(options) { return msRunSingleAction(1, options); }
function restartMission(options) { return msRunSingleAction(2, options); }
function quitMission(options) { return msRunSingleAction(3, options); }

async function switchMission(mission, options = {}) {
    if (options != null && typeof options !== "object") throw new TypeError("Expected options object");
    if (missionOpPending) throw new Error("Mission operation already in progress: " + missionOpPending);
    const quitActive = options?.quitActive !== false;
    const launchMenu = options?.launchMenu !== false;
    const confirm = options?.confirm !== false;
    const closeMenu = options?.closeMenu === true;
    const force = options?.force === true;
    const launchWaitFrames = integer(options?.launchWaitFrames ?? 12, 120, 0);
    const confirmDelayFrames = integer(options?.confirmDelayFrames ?? 3, 120, 0);
    const settleFrames = integer(options?.settleFrames ?? 12, 120, 0);
    const epoch = missionEpoch;
    missionOpPending = "switchMission";
    try {
        const init = await msRunFrame(() => {
            const cat = msReadCatalogue(true);
            const target = msResolveMission(mission, cat.items);
            const before = msReadStatus(true);
            return {target, before};
        }, true);
        const {target, before} = init;
        let quitSent = false;
        if (quitActive && before.instanced?.optionsVisible && (before.instanced.quitMissionEnabled || force)) {
            await msRunFrame(() => msDispatchActionNow(3, "scriptEvent", true), true);
            quitSent = true;
            for (let f = 0; f < Math.max(1, settleFrames); ++f) {
                if (epoch !== missionEpoch) throw new Error("Mission operation interrupted");
                const st = await msRunFrame(() => msReadStatus(true), true);
                if (!st.instanced?.optionsVisible) break;
            }
        }
        let menuLaunched = false;
        let progressReady = await msRunFrame(() => msReadUiChannels().activeHashes.includes(MS_CH_PROGRESS_MENU >>> 0), true);
        if (!progressReady && launchMenu) {
            const req = await msRunFrame(() => (gameCall("gameMissionUiLaunchApp", MS_CH_PROGRESS_MENU >>> 0) & 0xff) !== 0, true);
            menuLaunched = req;
            for (let f = 0; f < launchWaitFrames; ++f) {
                if (epoch !== missionEpoch) throw new Error("Mission operation interrupted");
                progressReady = await msRunFrame(() => msReadUiChannels().activeHashes.includes(MS_CH_PROGRESS_MENU >>> 0), true);
                if (progressReady) break;
            }
        }
        if (!progressReady && !force) {
            throw new Error("PROGRESS_MENU listener is not active (pass {force: true} to post event anyway)");
        }
        const selectResult = await msRunFrame(() => msPostUiSelectedNow(MS_CH_PROGRESS_MENU, target.missionHash), true);
        let confirmResult = null;
        if (confirm) {
            for (let f = 0; f < confirmDelayFrames; ++f) {
                if (epoch !== missionEpoch) throw new Error("Mission operation interrupted");
                const hasFeed = await msRunFrame(() => msReadUiChannels().activeHashes.includes(MS_CH_FEED >>> 0), true);
                if (hasFeed) break;
            }
            confirmResult = await msRunFrame(() => msPostUiSelectedNow(MS_CH_FEED, MS_H_FEED_ACCEPT), true);
        }
        let menuClosed = false;
        if (closeMenu) {
            menuClosed = await msRunFrame(() => (gameCall("gameMissionUiCloseApp", MS_CH_PROGRESS_MENU >>> 0, 0) & 0xff) !== 0, true);
        }
        let after = before, framesWaited = 0, verified = false;
        for (let f = 0; f < Math.max(1, settleFrames); ++f) {
            if (epoch !== missionEpoch) throw new Error("Mission operation interrupted");
            after = await msRunFrame(() => msReadStatus(true), true);
            ++framesWaited;
            if (after.currentMission?.missionHash === target.missionHash) { verified = true; break; }
            if (msStepChanged(before, after) && !before.active && after.active) { verified = true; break; }
        }
        return {
            mission:target,
            quitSent,
            menuLaunched,
            progressReady,
            selectResult,
            confirmResult,
            menuClosed,
            verified,
            framesWaited,
            before,
            after
        };
    } finally {
        if (missionOpPending === "switchMission") missionOpPending = null;
    }
}
function startMission(mission, options) { return switchMission(mission, options); }

function msResolveTeleportTarget(bundle, selector, allowWaypoint) {
    if (selector == null || selector === "primary" || selector === "auto") {
        if (bundle.primaryTarget) return bundle.primaryTarget;
        throw new Error("No active mission marker, objective blip, or mission GPS target found" +
            (allowWaypoint ? "" : " (pass {allowWaypoint: true} to fall back to the player waypoint)"));
    }
    if (typeof selector === "object" && validPoint(selector)) {
        return {kind:"coords", id:null, category:"coords", label:"Coordinates", sourceType:"coords",
                entityHandle:null, position:{x:selector.x, y:selector.y, z:selector.z},
                distance:bundle.playerPosition ? length(delta(selector, bundle.playerPosition)) : null};
    }
    if (typeof selector === "number") {
        const id = integer(selector);
        const m = bundle.worldMarkers.find(x => x.id === id);
        if (m) return {kind:"worldMarker", id:m.id, category:"marker", label:"3D Marker " + m.typeHashHex,
                       sourceType:"marker", entityHandle:null, position:m.position, distance:m.distance};
        const b = bundle.blips.find(x => x.id === id && validPoint(x.position));
        if (b) return {kind:"blip", id:b.id, category:b.category, label:b.label ?? b.baseStyleName ?? b.category,
                       sourceType:b.sourceType, entityHandle:b.entityHandle ?? null, position:b.position, distance:b.distance};
        throw new RangeError("No mission marker or blip with id " + id);
    }
    if (typeof selector === "string") {
        const key = selector.trim().toLowerCase();
        if (key === "gps" || key === "missiongps" || key === "mission_gps") {
            if (!bundle.missionGps?.active || !validPoint(bundle.missionGps.destination))
                throw new Error("Mission GPS route is not active");
            return {kind:"missionGps", id:1, category:"objective", label:"Mission GPS", sourceType:"gps",
                    entityHandle:null, position:bundle.missionGps.destination, distance:bundle.missionGps.distance};
        }
        if (key === "waypoint") {
            const wp = bundle.blips.find(b => b.category === "waypoint" && validPoint(b.position));
            if (bundle.waypointGps?.active && validPoint(bundle.waypointGps.destination)) {
                const stale = wp && Math.hypot(wp.position.x - bundle.waypointGps.destination.x,
                                               wp.position.y - bundle.waypointGps.destination.y) > 25;
                if (!stale) {
                    return {kind:"waypointGps", id:0, category:"waypoint", label:"Waypoint GPS", sourceType:"gps",
                            entityHandle:null, position:bundle.waypointGps.destination, distance:bundle.waypointGps.distance};
                }
            }
            if (wp) return {kind:"blip", id:wp.id, category:"waypoint", label:wp.label ?? "Waypoint",
                            sourceType:wp.sourceType, entityHandle:null, position:wp.position, distance:wp.distance};
            throw new Error("No active waypoint target found");
        }
        if (key === "marker" || key === "worldmarker" || key === "3d") {
            const m = bundle.worldMarkers.find(x => validPoint(x.position));
            if (!m) throw new Error("No active 3D gameplay marker found");
            return {kind:"worldMarker", id:m.id, category:"marker", label:"3D Marker " + m.typeHashHex,
                    sourceType:"marker", entityHandle:null, position:m.position, distance:m.distance};
        }
        const byCat = bundle.blips.find(b => b.category === key && validPoint(b.position));
        if (byCat) {
            return {kind:"blip", id:byCat.id, category:byCat.category, label:byCat.label ?? byCat.baseStyleName ?? byCat.category,
                    sourceType:byCat.sourceType, entityHandle:byCat.entityHandle ?? null, position:byCat.position, distance:byCat.distance};
        }
        const byQuery = bundle.blips.find(b => validPoint(b.position) &&
            [b.label, b.baseStyleName, ...b.styleNames].filter(Boolean).some(s => s.toLowerCase().includes(key)));
        if (byQuery) {
            return {kind:"blip", id:byQuery.id, category:byQuery.category,
                    label:byQuery.label ?? byQuery.baseStyleName ?? byQuery.category,
                    sourceType:byQuery.sourceType, entityHandle:byQuery.entityHandle ?? null,
                    position:byQuery.position, distance:byQuery.distance};
        }
        throw new RangeError("No mission target matching " + JSON.stringify(selector));
    }
    throw new TypeError("Expected target selector string, id, coordinates, or options object");
}

function teleportToMissionMarker(player, target, options = {}) {
    if (target && typeof target === "object" && !validPoint(target) && options && Object.keys(options).length === 0) {
        options = target;
        target = options.target ?? options.id ?? options.category ?? options.query ?? options.kind ?? null;
    }
    if (options != null && typeof options !== "object") throw new TypeError("Expected options object");
    const allowWaypoint = options?.allowWaypoint === true;
    const zOffset = options?.zOffset !== undefined ? +options.zOffset : 1.0;
    const offset = options?.offset ?? {x:0, y:0, z:zOffset};
    if (!validPoint(offset)) throw new TypeError("Expected finite offset {x, y, z}");
    const bundle = msReadMarkersBundle({allowNative:true, allowWaypoint, limit:512});
    const resolved = msResolveTeleportTarget(bundle, target, allowWaypoint);
    const dest = {
        x:resolved.position.x + offset.x,
        y:resolved.position.y + offset.y,
        z:resolved.position.z + offset.z
    };
    const moved = movePlayer(player, dest);
    return {missionTarget:resolved, offset, ...moved};
}
function teleportToMissionTarget(player, target, options) {
    return teleportToMissionMarker(player, target, options);
}
