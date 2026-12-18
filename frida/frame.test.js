// Unit test only the frame scheduler. The integration fixture never executes PE code.
const assert = require("node:assert/strict");
const test = require("node:test");
const vm = require("node:vm");
const fs = require("node:fs");
const path = require("node:path");

test("one read per frame, bounded backlog, cancel, detach and restart", async () => {
    let observer, detached = 0;
    const logs = [];
    const context = {
        rpc:{exports:{}}, console:{warn() {}, log:s => logs.push(s), error:s => logs.push(s)}, Script:{runtime:"test"},
        Process:{pointerSize:8, arch:"x64", enumerateModules:() => [],
                 findRangeByAddress:() => ({protection:"r-x"})},
        Interceptor:{attach(target, callbacks) {
            observer = callbacks;
            return {detach() { ++detached; }};
        }},
        setTimeout, clearTimeout, setInterval, clearInterval
    };
    const source = fs.readFileSync(path.join(__dirname, "scarlett.js"), "utf8");
    vm.runInNewContext(source, context);
    const api = context.scarlett;
    const image = JSON.parse(JSON.parse(source.split("\n")[3].slice("const PROFILE = JSON.parse(".length, -2))).image;
    const bytes = image.frameBytes;
    api.game.status = () => ({verified:true});
    api.game.at = name => {
        if (name === "FND_VA_RAGE_APPFRAME") return {add:i => ({readU8:() => bytes[i]})};
        if (name === "ADDR_FRAME_ID") return {readU32:() => 91};
        throw new Error("unexpected " + name);
    };
    assert.equal(api.startFrames(), true);
    assert.equal(api.startFrames(), true);
    const first = api.snapshot([]), second = api.snapshot([]);
    assert.equal(api.status().pending, 2);
    observer.onLeave();
    assert.equal((await first).startFrame, 91);
    assert.equal(api.status().pending, 1);
    api.stopFrames();
    await assert.rejects(second, /stopped/);
    assert.equal(detached, 1);
    assert.equal(api.snapshot([]).startFrame, 91);
    api.startFrames();
    const backlog = Array.from({length:16}, () => api.snapshot([]));
    assert.throws(() => api.snapshot([]), /queue full/);
    api.stop();
    const results = await Promise.allSettled(backlog);
    assert.ok(results.every(item => item.status === "rejected"));
    assert.equal(api.status().pending, 0);
    assert.equal(detached, 2);

    // Simulate a gap in app frames. Commands must wait and may be cancelled.
    // Direct queries must stay usable before the next callback.
    api.entities.list = () => ({items:[{handle:123}], next:null});
    const command = api.teleport(1, 2, 3);
    assert.equal(api.status().frameReads, false);
    assert.equal(api.status().pending, 1);
    assert.equal(api.listEntities().items[0].handle, 123);
    assert.equal(api.cmd.listEntitiesInRange(100).items[0].handle, 123);
    api.startFrames();
    const queued = api.cmd.listEntities();
    assert.equal(api.status().pending, 2);
    assert.equal(api.now.listEntities().items[0].handle, 123);
    assert.equal(api.status().pending, 2);
    api.stopFrames();
    await assert.rejects(command, /stopped/);
    await assert.rejects(queued, /stopped/);
    assert.match(logs.pop(), /listener stopped/);
    assert.equal(api.status().frameReads, false);
    api.startFrames();
    const page = api.cmd.listEntities();
    observer.onLeave();
    assert.equal((await page).items[0].handle, 123);
    assert.equal(JSON.parse(logs.pop()).items[0].handle, 123);
    api.stop();

    // A whole page occupies only one scheduler slot. Stop must not allow the
    // backlog to reattach on the next microtask, even if a new batch starts.
    const batch = api.blowUpVehicles(Array.from({length:100}, (_, i) => i));
    assert.equal(api.status().pending, 1);
    assert.equal(api.status().vehiclesPending, 100);
    assert.throws(() => api.blowUpVehicles(Array(1001).fill(1)), /one page/);
    api.stopFrames();
    const fresh = api.blowUpVehicles([23, 24]);
    const cancelled = await batch;
    assert.equal(cancelled.failed, 100);
    assert.ok(cancelled.items.every(row => /stopped/.test(row.error)));
    assert.equal(api.status().vehiclesPending, 2);
    assert.equal(api.status().pending, 1);
    api.stop();
    assert.equal((await fresh).failed, 2);
    assert.equal(api.status().pending, 0);
    assert.equal(api.status().vehiclesPending, 0);
    assert.equal(api.status().frames, false);

    // A second Gadget script can already be observing the dispatcher.
    // Only the active default implementation with intact code is eligible.
    const fallback = {add:i => ({readU8:() => image.defaultFrameBytes[i]})};
    const original = api.game.at;
    let active = false;
    api.game.at = name => {
        if (name === "FND_VA_APPFRAME_DEFAULT") return fallback;
        if (name === "FND_VA_APPFRAME_FNPTR")
            return {readPointer:() => ({equals:p => active && p === fallback})};
        return original(name);
    };
    bytes[0] ^= 1;
    assert.throws(() => api.startFrames(), /No verified executable/);
    active = true;
    image.defaultFrameBytes[0] ^= 1;
    assert.throws(() => api.startFrames(), /No verified executable/);
    image.defaultFrameBytes[0] ^= 1;
    const attach = context.Interceptor.attach;
    context.Interceptor.attach = (p, callbacks) => {
        assert.equal(p, fallback);
        return attach(p, callbacks);
    };
    assert.equal(api.startFrames(), true);
    const read = api.snapshot([]);
    observer.onLeave();
    assert.equal((await read).endFrame, 91);
    api.stop();
});
