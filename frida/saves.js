// Use the game's populated menu catalogue and its own serializer.
let savePending = null, lastSave = null;
function saveStatus() {
    const read = key => root(key).readU32();
    const [load, save] = gameplay.phases;
    const loadJob = read("loadJob"), saveJob = read("saveJob");
    const loadPhase = read("loadPhase"), savePhase = read("savePhase");
    const writerState = read("writerState"), storage = read("storageOperation");
    return {loadJob, saveJob, loadPhase, savePhase, writerState, storage,
        writerResult:read("writerResult"), pending:savePending, last:lastSave,
        loadReady:loadJob === 1 && loadPhase === load && saveJob !== 1,
        saveReady:saveJob === 1 && savePhase === save && loadJob !== 1 && !writerState && !storage};
}
function listSaves() {
    const [count, stride, time, title, name] = gameplay.slots;
    const base = root("slotCatalogue"), state = saveStatus();
    const items = sequence(count, slot => {
        const row = base.add(slot * stride), stamp = row.add(time).readU32();
        const occupied = !!row.add(name).readU8();
        const id = occupied ? row.add(name).readCString(8) : null;
        const valid = !occupied || (id === "SARC" + String(slot).padStart(4, "0") && stamp > 0);
        const label = occupied ? row.add(title).readUtf16String((name - title)/2).split("\0")[0] : null;
        return {slot, autosave:slot === count-1, occupied, valid, id, stamp, title:label};
    });
    return {items, ready:state.loadReady || state.saveReady};
}
const quickFile = "scarlett-quickslot.json";
function quickRecord() {
    let file;
    try { file = File.readAllText(quickFile); } catch (_) { return null; }
    const record = JSON.parse(file);
    integer(record.slot, gameplay.slots[0]-2);
    return record;
}
function slotMatches(row, record) {
    return row.valid && row.occupied && row.id === record.id && row.stamp === record.stamp &&
        row.title === record.title;
}
async function slotRequest(load, slot, options, quick) {
    if (savePending || spawnPending) throw new Error("Save, load or vehicle creation in progress");
    if (slot !== undefined) slot = integer(slot, gameplay.slots[0] - (load ? 1 : 2));
    if (load && !quick && slot === undefined) throw new Error("Specify a load slot");
    const op = {operation:load ? "load" : "save", quick, submitted:false};
    savePending = op;
    try {
        const record = quick ? quickRecord() : null;
        const overwrite = options?.overwrite === true;
        if (quick && load && !record) throw new Error("No dedicated quicksave");
        const before = await enqueueFrame(() => {
            const status = saveStatus();
            if (!(load ? status.loadReady : status.saveReady))
                throw new Error("Open the " + (load ? "Load" : "Save") + " Game slot menu first");
            const {items} = listSaves();
            const row = record ? items[record.slot] : slot !== undefined ? items[slot] :
                items.find(r => !r.autosave && !r.occupied);
            if (!row?.valid || (load && !row.occupied)) throw new Error("No suitable save slot");
            if (record && !slotMatches(row, record)) throw new Error("Quicksave changed externally");
            if (!load && row.occupied && !record && !overwrite)
                throw new Error("Occupied slot requires {overwrite:true}");
            op.slot = row.slot;
            if (load) { ++worldEpoch; doorCursor = null; }
            gameCall(load ? "gameSlotLoad" : "gameSlotSave", row.slot);
            op.submitted = true;
            if (load ? root("loadPhase").readU32() !== gameplay.phases[0]+1 :
                root("writerState").readU32() !== 1 || root("writerSlot").readU32() !== row.slot)
                throw new Error("Native slot request could not be confirmed");
            return row;
        });
        const deadline = Date.now() + 60000;
        while (Date.now() < deadline) {
            const state = await enqueueFrame(saveStatus);
            const job = load ? state.loadJob : state.saveJob;
            if (job === 1) continue;
            if (job !== 0 || (!load && state.writerResult !== 0))
                throw new Error("Native slot job failed, see saveStatus()");
            if (load) return lastSave = {...op, status:"transition requested"};
            const after = listSaves().items[before.slot];
            const refreshed = after.valid && after.occupied && after.stamp !== before.stamp;
            if (quick && refreshed) File.writeAllText(quickFile, JSON.stringify(after));
            return lastSave = {...op, status:"writer finished", refreshed, quickRecorded:quick && refreshed};
        }
        throw new Error("Slot job timed out, outcome unknown");
    } catch (e) {
        lastSave = {...op, error:e.message};
        throw e;
    } finally { savePending = null; }
}
function saveGame(slot, options) { return slotRequest(false, slot, options, false); }
function loadGame(slot) { return slotRequest(true, slot, null, false); }
function quickSave() { return slotRequest(false, undefined, null, true); }
function quickLoad() { return slotRequest(true, undefined, null, true); }
