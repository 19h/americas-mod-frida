// Native CModule-backed autonomous vehicle driving system.
// All per-frame sensing, routing, lidar, PID control, and actuation execute in
// compiled native C (autopilot-engine.c) attached directly via
// Interceptor.attach(frameTarget, { onLeave: cmod.ap_on_frame }) — zero JS on the game thread!
const apMeta = PROFILE.commands.autopilot;

const AP_STYLE_LIST = ["cautious", "normal", "fast", "sport"];
const AP_STYLES = Object.freeze({
    cautious: Object.freeze({id:0, speedScale:0.72, maxSpeed:24, aLatMax:4.5, aComfort:3.2, headway:1.8,  minGap:8.0, passThreshold:0.45}),
    normal:   Object.freeze({id:1, speedScale:1.00, maxSpeed:36, aLatMax:6.5, aComfort:4.5, headway:1.35, minGap:6.5, passThreshold:0.60}),
    fast:     Object.freeze({id:2, speedScale:1.35, maxSpeed:50, aLatMax:8.8, aComfort:6.0, headway:1.00, minGap:5.5, passThreshold:0.72}),
    sport:    Object.freeze({id:3, speedScale:1.75, maxSpeed:68, aLatMax:11.0, aComfort:7.5, headway:0.85, minGap:5.0, passThreshold:0.80})
});

const AP_STATE_NAMES  = ["idle", "driving", "reversing", "yielding", "arrived", "stuck", "native"];
const AP_ENGINE_NAMES = ["controller", "native"];
const AP_MODE_NAMES   = ["auto", "waypoint", "coords", "entity", "cruise"];
const AP_ROUTE_NAMES  = [null, "gps", "road-astar", "direct", "entity", "cruise", "native-gps"];
const AP_ERR_MESSAGES = {
    1: "Local player unavailable",
    2: "Player must be inside an active vehicle",
    3: "Unsupported vehicle type for road/water autopilot",
    4: "Vehicle has no CVehicleControlComponent",
    5: "CPlayerInfo DriveAssist block unavailable",
    10: "Vehicle wrecked",
    11: "Lost CVehicleControlComponent",
    12: "Target entity lost",
    13: "Vehicle stuck after 3 recovery attempts"
};

const AP_CMD_START    = 1;
const AP_CMD_STOP     = 2;
const AP_CMD_SENSE    = 3;
const AP_CMD_SET_WP   = 4;
const AP_CMD_CLEAR_WP = 5;
const AP_CMD_CONFIG   = 6;
const AP_MAX_GPS_POINTS = 2558;

// ---- Native CModule runtime state ----
let apCMod = null;
let apCModBase = null;
let apEnvMem = null;
let apStateBacking = null;
let apStateMem = null;
let apAstarMem = null;
let apListener = null;
let apDetachTimer = null;
let apCmdSeq = 0;
let apLastConfig = null;
let apLastError = null;
let verifiedFrameTarget = null;
let verifiedFrameBase = null;
const apTrampolines = new Map();

function apWriteField(type, basePtr, key, value) {
    const [offset, ty] = field(type, key);
    const p = basePtr.add(offset);
    switch (ty) {
    case "ptr":      p.writePointer(value ? ptr(value) : ptr(0)); break;
    case "float":    p.writeFloat(Math.fround(value)); break;
    case "int32_t":  p.writeS32(value | 0); break;
    case "uint32_t": p.writeU32(value >>> 0); break;
    default: throw new Error("Unsupported Ap field type " + ty);
    }
}
function apReadField(type, basePtr, key) {
    return view(type, basePtr).get(key);
}

function apWineAdapterCode(key) {
    if (Process.platform === "windows") return ptr(0);
    if (Process.platform !== "linux") throw new Error("Unsupported platform");
    if (!apTrampolines.has(key)) {
        const code = Memory.alloc(Process.pageSize);
        code.writeByteArray(PROFILE.commands.wine[key]);
        if (!Memory.protect(code, Process.pageSize, "r-x")) throw new Error("Wine adapter unavailable");
        apTrampolines.set(key, code);
    }
    return apTrampolines.get(key);
}

function apResolveNativeTarget(name) {
    const target = checkedCode(name);
    return typeof globalThis.__SCARLETT_AP_NATIVE__ === "function"
        ? globalThis.__SCARLETT_AP_NATIVE__(name, target)
        : target;
}

function resolveFrameTarget() {
    if (!game.status().verified) throw new Error("No matching image");
    if (verifiedFrameTarget && verifiedFrameBase?.equals(game.base) && (apListener || frameListener))
        return verifiedFrameTarget;
    const matches = (p, bytes) => Process.findRangeByAddress(p)?.protection.includes("x") &&
        bytes.every((v, i) => p.add(i).readU8() === v);
    let target = root("FND_VA_RAGE_APPFRAME");
    if (!matches(target, PE.frameBytes)) {
        // B-202: another Gadget script may already observe the dispatcher.
        // Use the independently verified active frame implementation in that case.
        target = root("FND_VA_APPFRAME_DEFAULT");
        if (!globalPtr("FND_VA_APPFRAME_FNPTR").equals(target) || !matches(target, PE.defaultFrameBytes))
            throw new Error("No verified executable app-frame target");
    }
    verifiedFrameTarget = target;
    verifiedFrameBase = game.base;
    return target;
}

function apActionHash(id) {
    return (PROFILE.actions[id]?.[0] ?? 0) >>> 0;
}

function ensureApEngine() {
    if (!game.status().verified) throw new Error("No matching image");
    if (apCMod && apCModBase && apCModBase.equals(game.base)) return apCMod;
    detachApListener();

    const envSize = sizeOf("ApEnv"), stateSize = sizeOf("ApState"), astarSize = sizeOf("ApAStarScratch");
    apEnvMem = Memory.alloc(envSize);
    // Guarantee 16-byte alignment for SIMD scratch buffers at ApState+0.
    apStateBacking = Memory.alloc(stateSize + 16);
    const misalign = apStateBacking.and(15).toInt32();
    apStateMem = misalign ? apStateBacking.add(16 - misalign) : apStateBacking;
    apAstarMem = Memory.alloc(astarSize);
    for (let o = 0; o < envSize; o += 4) apEnvMem.add(o).writeU32(0);
    for (let o = 0; o < stateSize; o += 4) apStateMem.add(o).writeU32(0);

    const W = (k, v) => apWriteField("ApEnv", apEnvMem, k, v);
    W("g_capp", root("g_CApp"));
    W("game_paused", root("ADDR_GAME_PAUSED"));
    W("sys_paused", root("ADDR_SYSTEM_PAUSED"));
    W("fw_timer_game", root("ADDR_FWTIMER_GAME"));
    W("g_local_player_ped", root("g_LocalPlayerPed"));
    W("g_entity_pools", root("g_EntityPoolsByType"));
    W("g_entity_type_comps", root("g_EntityTypeComponents"));
    W("g_ped_comp_map", root("g_PedComponentMap"));
    W("g_veh_comp_map", root("g_VehicleComponentMap"));
    W("g_gps_mgr_ptr", root("g_GpsMgr"));
    W("g_road_net_ptr", root("ADDR_g_RoadNetwork"));
    W("g_waypoint_mgr", root("g_WaypointMgr_maybe"));
    W("wm_vt_blipsrc_coord", root("WM_VT_BLIPSRC_COORD"));
    W("g_control", root("SC_G_CONTROL"));

    W("fn_ctrl_write", apResolveNativeTarget("gameVehCtrlWrite"));
    W("fn_max_steer", apResolveNativeTarget("gameVehMaxSteer"));
    W("fn_world_probe", apResolveNativeTarget("gameWorldProbeLine"));
    W("fn_waypoint_set", apResolveNativeTarget("gameWaypointSet"));
    W("fn_waypoint_clear", apResolveNativeTarget("gameWaypointClear"));
    W("fn_get_velocity", apResolveNativeTarget("Comp46_GetVelocity"));

    const isWin = Process.platform === "windows" ? 1 : 0;
    W("is_windows", isWin);
    W("tr_ctrl_write", isWin ? ptr(0) : apWineAdapterCode("veh_ctrl_write"));
    W("tr_max_steer", isWin ? ptr(0) : apWineAdapterCode("veh_max_steer"));
    W("tr_words", isWin ? ptr(0) : apWineAdapterCode("game_words"));
    W("tr_read_vel", isWin ? ptr(0) : apWineAdapterCode("read_velocity"));

    const [hThr, hBrk, hStr, hDStr, hHBrk] = apMeta.hashes;
    W("h_throttle", hThr); W("h_brake", hBrk); W("h_steer", hStr);
    W("h_desired_steer", hDStr); W("h_handbrake", hHBrk);

    const [cSlot, cActCnt, cActArr, cActStr, cPendCnt, cPendArr, cPendStr] = apMeta.ctrl;
    W("ctrl_slot", cSlot);
    W("ctrl_act_cnt", cActCnt); W("ctrl_act_arr", cActArr); W("ctrl_act_stride", cActStr);
    W("ctrl_pend_cnt", cPendCnt); W("ctrl_pend_arr", cPendArr); W("ctrl_pend_stride", cPendStr);

    W("gps_slots_off", apMeta.gpsSlotsOffset);
    const [gStr, gCnt, gPts, gNod, gCum, gAct, gEna, gDst, gSt, gVal, gTot] = apMeta.gps;
    W("gps_stride", gStr); W("gps_cnt_off", gCnt); W("gps_pts_off", gPts);
    W("gps_nodes_off", gNod); W("gps_cum_off", gCum);
    W("gps_active_off", gAct); W("gps_enabled_off", gEna); W("gps_dest_off", gDst);
    W("gps_state_off", gSt); W("gps_valid_off", gVal); W("gps_total_off", gTot);

    W("road_speed_off", apMeta.road[0]); W("road_kind_off", apMeta.road[1]);
    const [pSz, pPos, pNorm, pHdl, pPart] = apMeta.probe;
    W("probe_size", pSz); W("probe_pos_off", pPos); W("probe_norm_off", pNorm);
    W("probe_handle_off", pHdl); W("probe_part_off", pPart);

    const [ndPS, ndInfo, ndCtrl, ndGate, ndTS, ndTree, ndSt] = apMeta.nativeDrive;
    W("nd_player_slot", ndPS); W("nd_info_off", ndInfo); W("nd_ctrl_off", ndCtrl); W("nd_gate_off", ndGate);
    W("nd_task_slot", ndTS); W("nd_tree_off", ndTree); W("nd_state_off", ndSt);

    W("off_collider", K.Collider); W("off_kinematic", K.Kinematic); W("off_velocity", K.Velocity);
    W("off_seats", O.seats);
    W("comp_damage", shared.COMP_DAMAGE);
    W("comp_transport", shared.COMP_TRANSPORT);
    W("comp_physics", shared.COMP_PHYSICS);
    W("ped_slot_transport", pedSlots.PEDC_TRANSPORTUSER);

    W("act_steer_car", 154); W("act_steer_car2", 290); W("act_steer_boat", 274);
    W("act_accel_car", 293); W("act_accel_bike", 165); W("act_accel_boat", 277);
    W("act_brake_car", 294); W("act_brake_bike", 166); W("act_brake_boat", 280);
    W("act_handbrake", 170);
    W("act_hash_steer_car", apActionHash(154)); W("act_hash_steer_car2", apActionHash(290)); W("act_hash_steer_boat", apActionHash(274));
    W("act_hash_accel_car", apActionHash(293)); W("act_hash_accel_bike", apActionHash(165)); W("act_hash_accel_boat", apActionHash(277));
    W("act_hash_brake_car", apActionHash(294)); W("act_hash_brake_bike", apActionHash(166)); W("act_hash_brake_boat", apActionHash(280));
    W("act_hash_handbrake", apActionHash(170));

    apCMod = new CModule(apMeta.source, {ap_env_sym:apEnvMem, ap_state_sym:apStateMem, ap_astar_sym:apAstarMem});
    const wpOff = field("ApState", "buf_wp_vec")[0];
    apStateMem.add(wpOff).writeFloat(120);
    apStateMem.add(wpOff + 4).writeFloat(120);
    const selftest = new globalThis.NativeFunction(apCMod.ap_selftest, "uint32", ["uint32"]);
    const got = selftest(hThr >>> 0) >>> 0;
    apStateMem.add(wpOff).writeFloat(0);
    apStateMem.add(wpOff + 4).writeFloat(0);
    const want = (envSize ^ (stateSize << 16)) >>> 0;
    if (got !== want) {
        apCMod = null;
        throw new Error("Autopilot CModule self-test failed (" + hex(got) + " != " + hex(want) + ")");
    }
    apCModBase = game.base;
    apCmdSeq = 0;
    return apCMod;
}

function ensureApListener() {
    if (apDetachTimer) { clearTimeout(apDetachTimer); apDetachTimer = null; }
    const cm = ensureApEngine();
    if (!apListener) {
        const target = resolveFrameTarget();
        apListener = Interceptor.attach(target, {onLeave:cm.ap_on_frame});
    }
    return cm;
}

function detachApListener() {
    if (apDetachTimer) { clearTimeout(apDetachTimer); apDetachTimer = null; }
    apListener?.detach();
    apListener = null;
}

function scheduleApDetachIfIdle() {
    if (apDetachTimer) clearTimeout(apDetachTimer);
    apDetachTimer = setTimeout(() => {
        apDetachTimer = null;
        if (!apStateMem || !apListener) return;
        if (apReadField("ApState", apStateMem, "active") === 0 &&
            apReadField("ApState", apStateMem, "cmd") === 0 &&
            apReadField("ApState", apStateMem, "pending_release_handle") === 0)
            detachApListener();
    }, 60);
}

function autopilotActive() {
    return !!apStateMem && apReadField("ApState", apStateMem, "active") !== 0;
}

function autopilotStateName() {
    if (!apStateMem) return "idle";
    return AP_STATE_NAMES[apReadField("ApState", apStateMem, "state")] ?? "idle";
}

// Submit a command to the pure native C on_frame hook without attaching the JS frameListener!
function submitApCommand(cmdCode, detachIfIdle = false) {
    if (savePending) throw new Error("Save or load in progress");
    const state = app();
    if (cmdCode !== AP_CMD_STOP && (state.state !== enums.CAppState.CAPP_RUNGAME || state.gamePaused || state.systemPaused))
        throw new Error("Resume gameplay before issuing a command");
    ensureApListener();
    const seq = (++apCmdSeq) >>> 0;
    apWriteField("ApState", apStateMem, "cmd_err", 0);
    apWriteField("ApState", apStateMem, "cmd_seq", seq);
    apWriteField("ApState", apStateMem, "cmd", cmdCode);

    return new Promise((resolve, reject) => {
        const deadline = Date.now() + 5000;
        const timer = setInterval(() => {
            if (!apStateMem || !apListener) {
                clearInterval(timer);
                reject(new Error("Autopilot listener stopped"));
                return;
            }
            if (apReadField("ApState", apStateMem, "cmd_ack") === seq) {
                clearInterval(timer);
                const err = apReadField("ApState", apStateMem, "cmd_err");
                if (detachIfIdle && !autopilotActive() && apReadField("ApState", apStateMem, "pending_release_handle") === 0)
                    detachApListener();
                if (err) {
                    apLastError = AP_ERR_MESSAGES[err] ?? ("Autopilot error " + err);
                    reject(new Error(apLastError));
                } else {
                    resolve();
                }
                return;
            }
            if (Date.now() > deadline) {
                clearInterval(timer);
                apWriteField("ApState", apStateMem, "cmd", 0);
                if (detachIfIdle && !autopilotActive()) detachApListener();
                reject(new Error("Timed out waiting for an app frame"));
            }
        }, 4);
    });
}

// ---- Read-only inspection helpers (on-demand only, never per-frame) ----
function vehicleControlPtr(vehicle) {
    const [slot, , , , pendingCountOff] = apMeta.ctrl;
    const entry = vehicle.component("vehicle", slot);
    if (!entry || entry.stride < pendingCountOff + 16) return null;
    const p = ptr(entry.address);
    const owner = p.add(8).readPointer().and(ptr("0xfffffffffffffff0"));
    if (!owner.isNull() && !owner.equals(vehicle.ptr)) return null;
    return p;
}

function readVehicleControlChannel(ctrlPtr, hash32) {
    const [, actCountOff, actArrOff, actStride, pendCountOff, pendArrOff, pendStride] = apMeta.ctrl;
    const h = hash32 >>> 0;
    const pendCount = ctrlPtr.add(pendCountOff).readU32();
    const pendArr = ctrlPtr.add(pendArrOff).readPointer();
    if (pendCount > 0 && pendCount <= 128 && !pendArr.isNull()) {
        for (let i = 0; i < pendCount; ++i) {
            const row = pendArr.add(i * pendStride);
            if (row.readU32() === 0 && row.add(4).readU32() === h && row.add(12).readU32() === 0)
                return row.add(8).readFloat();
        }
    }
    const actCount = ctrlPtr.add(actCountOff).readU32();
    const actArr = ctrlPtr.add(actArrOff).readPointer();
    if (actCount > 0 && actCount <= 128 && !actArr.isNull()) {
        for (let i = 0; i < actCount; ++i) {
            const row = actArr.add(i * actStride);
            if (row.readU32() === 0 && row.add(4).readU32() === h && (row.add(14).readU8() & 3) !== 0)
                return row.add(8).readFloat();
        }
    }
    return 0;
}

function readVehicleControls(vehicle) {
    const ctrl = vehicleControlPtr(vehicle);
    if (!ctrl) return null;
    const [, actCountOff, , , pendCountOff] = apMeta.ctrl;
    const [hThrottle, hBrake, hSteer, hDesiredSteer, hHandbrake] = apMeta.hashes;
    return {
        handle: vehicle.handle,
        component: address(ctrl),
        throttle: readVehicleControlChannel(ctrl, hThrottle),
        brake: readVehicleControlChannel(ctrl, hBrake),
        steering: readVehicleControlChannel(ctrl, hSteer),
        desiredSteering: readVehicleControlChannel(ctrl, hDesiredSteer),
        handbrake: readVehicleControlChannel(ctrl, hHandbrake),
        activeCount: ctrl.add(actCountOff).readU32(),
        pendingCount: ctrl.add(pendCountOff).readU32()
    };
}

function vehicleControls(handle) {
    const v = handle === undefined || handle === null
        ? entities.player()?.vehicle() : entities.resolve(integer(handle));
    if (!(v instanceof CVehicle)) return null;
    return entities.read(v, veh => readVehicleControls(veh));
}

function gpsRoute(slotIndex = 0, maxPoints = 256) {
    slotIndex = integer(slotIndex, 3);
    const [stride, countOff, ptsOff, nodesOff, cumOff, activeOff, enabledOff, destOff, stateOff, validOff, totalOff] = apMeta.gps;
    const mgr = globalPtr("g_GpsMgr");
    if (mgr.isNull()) return {slot:slotIndex, available:false, active:false, pointCount:0, points:[]};
    const slots = mgr.add(apMeta.gpsSlotsOffset).readPointer();
    if (slots.isNull()) return {slot:slotIndex, available:false, active:false, pointCount:0, points:[]};
    const slot = slots.add(slotIndex * stride);
    const pointCount = slot.add(countOff).readS32();
    const activeMode = slot.add(activeOff).readU8();
    const enabled = slot.add(enabledOff).readU8();
    const solverState = slot.add(stateOff).readU8();
    const validFlags = slot.add(validOff).readU8();
    const totalDistance = slot.add(totalOff).readFloat();
    const dest = vec(slot.add(destOff));
    const ready = activeMode !== 0 && enabled !== 0 && (validFlags & 1) !== 0 &&
        solverState === 2 && pointCount >= 1 && pointCount <= AP_MAX_GPS_POINTS;
    const points = [], nodeAddrs = [], cumDist = [];
    if (ready) {
        const limit = Math.min(pointCount, integer(maxPoints, 2560, 2));
        const step = pointCount <= limit ? 1 : (pointCount - 1) / (limit - 1);
        let prevIdx = -1;
        for (let k = 0; k < limit; ++k) {
            const idx = k === limit - 1 ? pointCount - 1 : Math.round(k * step);
            if (idx === prevIdx || idx < 0 || idx >= pointCount) continue;
            prevIdx = idx;
            const p = vec(slot.add(ptsOff + idx * 16));
            if (!validPoint(p)) continue;
            points.push(p);
            nodeAddrs.push(slot.add(nodesOff + idx * 4).readU32());
            cumDist.push(slot.add(cumOff + idx * 4).readFloat());
        }
    }
    return {
        slot: slotIndex, available: true, active: ready && points.length > 0,
        activeMode, enabled: !!enabled, solverState, validFlags,
        pointCount: ready ? pointCount : 0,
        totalDistance: Number.isFinite(totalDistance) ? totalDistance : 0,
        destination: validPoint(dest) ? dest : null,
        points, nodeAddrs, cumDist
    };
}

// ---- Option parsing & C state synchronization ----
function parseSpeedOption(opts) {
    if (opts.speed != null) {
        const s = Number(opts.speed);
        if (!Number.isFinite(s) || s < 1 || s > 120) throw new RangeError("speed (m/s) must be in [1, 120]");
        return s;
    }
    if (opts.speedKmh != null) {
        const s = Number(opts.speedKmh) / 3.6;
        if (!Number.isFinite(s) || s < 1 || s > 120) throw new RangeError("speedKmh must be in [3.6, 432]");
        return s;
    }
    if (opts.speedMph != null) {
        const s = Number(opts.speedMph) * 0.44704;
        if (!Number.isFinite(s) || s < 1 || s > 120) throw new RangeError("speedMph must be in [2.3, 268]");
        return s;
    }
    return null;
}

function normalizeAutopilotConfig(targetOrOptions, extraOptions, baseConfig) {
    let opts = {};
    if (typeof targetOrOptions === "number") {
        opts = {...(extraOptions ?? {}), mode:"entity", entity:targetOrOptions};
    } else if (typeof targetOrOptions === "string") {
        opts = {...(extraOptions ?? {}), mode:targetOrOptions};
    } else if (Array.isArray(targetOrOptions)) {
        opts = {...(extraOptions ?? {}), mode:"coords", target:{x:+targetOrOptions[0], y:+targetOrOptions[1], z:+(targetOrOptions[2] ?? 0)}};
    } else if (targetOrOptions && typeof targetOrOptions === "object") {
        if ("x" in targetOrOptions && "y" in targetOrOptions) {
            opts = {...targetOrOptions, ...(extraOptions ?? {}),
                mode: targetOrOptions.mode ?? extraOptions?.mode ?? "coords",
                target: {x:+targetOrOptions.x, y:+targetOrOptions.y, z:+(targetOrOptions.z ?? 0)}};
        } else {
            opts = {...targetOrOptions, ...(extraOptions ?? {})};
        }
    } else if (extraOptions && typeof extraOptions === "object") {
        opts = {...extraOptions};
    }

    const base = baseConfig ?? {
        engine: "controller",
        mode: "auto",
        style: "normal",
        speed: null,
        maxSpeed: null,
        stopAtTarget: true,
        arrivalRadius: 8,
        followDistance: 12,
        takeover: "stop",
        setWaypoint: true,
        avoidVehicles: true,
        avoidPeds: true,
        avoidObstacles: true,
        useProbes: true,
        raysPerFrame: 1,
        laneOffset: 0.5,
        allowUnsupported: false
    };

    const cfg = {...base};
    if (opts.engine !== undefined) {
        if (opts.engine !== "controller" && opts.engine !== "native")
            throw new RangeError("engine must be 'controller' or 'native'");
        cfg.engine = opts.engine;
    }
    if (opts.style !== undefined) {
        if (!own(AP_STYLES, opts.style)) throw new RangeError("style must be cautious, normal, fast or sport");
        cfg.style = opts.style;
    }
    if (opts.takeover !== undefined) {
        if (!["stop", "yield", "lock"].includes(opts.takeover))
            throw new RangeError("takeover must be 'stop', 'yield' or 'lock'");
        cfg.takeover = opts.takeover;
    }
    if (opts.mode !== undefined) {
        if (!["auto", "waypoint", "coords", "entity", "cruise"].includes(opts.mode))
            throw new RangeError("mode must be auto, waypoint, coords, entity or cruise");
        cfg.mode = opts.mode;
    }
    const parsedSpeed = parseSpeedOption(opts);
    if (parsedSpeed !== null) cfg.speed = parsedSpeed;
    else if (opts.speed === null || opts.speedKmh === null || opts.speedMph === null) cfg.speed = null;

    if (opts.maxSpeed !== undefined) {
        if (opts.maxSpeed === null) cfg.maxSpeed = null;
        else {
            const ms = Number(opts.maxSpeed);
            if (!Number.isFinite(ms) || ms < 2 || ms > 130) throw new RangeError("maxSpeed must be in [2, 130]");
            cfg.maxSpeed = ms;
        }
    }
    if (opts.arrivalRadius !== undefined) {
        const r = Number(opts.arrivalRadius);
        if (!Number.isFinite(r) || r < 2 || r > 100) throw new RangeError("arrivalRadius must be in [2, 100]");
        cfg.arrivalRadius = r;
    }
    if (opts.followDistance !== undefined) {
        const d = Number(opts.followDistance);
        if (!Number.isFinite(d) || d < 4 || d > 150) throw new RangeError("followDistance must be in [4, 150]");
        cfg.followDistance = d;
    }
    if (opts.laneOffset !== undefined) {
        const f = Number(opts.laneOffset);
        if (!Number.isFinite(f) || f < 0 || f > 1) throw new RangeError("laneOffset must be in [0, 1]");
        cfg.laneOffset = f;
    }
    if (opts.raysPerFrame !== undefined) {
        cfg.raysPerFrame = integer(opts.raysPerFrame, 5, 1);
    }
    for (const flag of ["stopAtTarget", "setWaypoint", "avoidVehicles", "avoidPeds", "avoidObstacles", "useProbes", "allowUnsupported"]) {
        if (opts[flag] !== undefined) {
            if (typeof opts[flag] !== "boolean") throw new TypeError(flag + " must be boolean");
            cfg[flag] = opts[flag];
        }
    }

    let target = opts.target !== undefined ? opts.target : undefined;
    if (Array.isArray(target)) target = {x:+target[0], y:+target[1], z:+(target[2] ?? 0)};
    if (target !== undefined && target !== null) {
        if (!validPoint(target)) throw new TypeError("Invalid target coordinates");
        target = {x:+target.x, y:+target.y, z:+(target.z ?? 0)};
        if (opts.mode === undefined) cfg.mode = "coords";
    }
    let entityHandle = opts.entity !== undefined ? integer(opts.entity) : undefined;
    if (entityHandle !== undefined && opts.mode === undefined) cfg.mode = "entity";
    if (cfg.mode === "entity" && opts.stopAtTarget === undefined) cfg.stopAtTarget = false;
    return {cfg, target, entityHandle};
}

function writeConfigToCState(cfg, resolvedMode, autoMode, target, entityHandle) {
    const W = (k, v) => apWriteField("ApState", apStateMem, k, v);
    const st = AP_STYLES[cfg.style];
    W("engine", cfg.engine === "native" ? 1 : 0);
    W("mode", AP_MODE_NAMES.indexOf(resolvedMode));
    W("auto_mode", autoMode ? 1 : 0);
    W("style_id", st.id);
    W("takeover", ["stop", "yield", "lock"].indexOf(cfg.takeover));
    W("stop_at_target", cfg.stopAtTarget ? 1 : 0);
    W("set_waypoint", cfg.setWaypoint ? 1 : 0);
    W("avoid_vehicles", cfg.avoidVehicles ? 1 : 0);
    W("avoid_peds", cfg.avoidPeds ? 1 : 0);
    W("avoid_obstacles", cfg.avoidObstacles ? 1 : 0);
    W("use_probes", cfg.useProbes ? 1 : 0);
    W("allow_unsupported", cfg.allowUnsupported ? 1 : 0);
    W("rays_per_frame", cfg.raysPerFrame);
    W("has_speed_override", cfg.speed !== null ? 1 : 0);
    W("speed_override", cfg.speed ?? 0);
    W("has_max_speed", cfg.maxSpeed !== null ? 1 : 0);
    W("max_speed", cfg.maxSpeed ?? 0);
    W("arrival_radius", cfg.arrivalRadius);
    W("follow_distance", cfg.followDistance);
    W("lane_offset", cfg.laneOffset);
    W("style_speed_scale", st.speedScale);
    W("style_max_speed", st.maxSpeed);
    W("style_a_lat_max", st.aLatMax);
    W("style_a_comfort", st.aComfort);
    W("style_headway", st.headway);
    W("style_min_gap", st.minGap);
    W("style_pass_thresh", st.passThreshold);
    if (target) {
        W("has_target", 1);
        W("target_x", target.x); W("target_y", target.y); W("target_z", target.z);
    } else if (target === null) {
        W("has_target", 0);
    }
    if (entityHandle !== undefined) W("entity_handle", entityHandle ?? 0);
}

function resolveActiveWaypointTarget() {
    const wp = attempt(waypoint);
    if (!wp?.set) return null;
    const pos = wp.blip?.position ?? {x:wp.x, y:wp.y, z:0};
    return validPoint(pos) ? {x:pos.x, y:pos.y, z:pos.z ?? 0} : null;
}

// ---- Public API commands (zero JS per-frame!) ----
function setWaypoint(x, y, z = 0) {
    const point = typeof x === "object" && x !== null
        ? (Array.isArray(x) ? {x:+x[0], y:+x[1], z:+(x[2] ?? 0)} : {x:+x.x, y:+x.y, z:+(x.z ?? 0)})
        : {x:+x, y:+y, z:+z};
    if (!validPoint(point)) throw new TypeError("Expected finite {x, y, z} coordinates");
    ensureApEngine();
    apWriteField("ApState", apStateMem, "wp_cmd_x", point.x);
    apWriteField("ApState", apStateMem, "wp_cmd_y", point.y);
    apWriteField("ApState", apStateMem, "wp_cmd_z", point.z);
    return submitApCommand(AP_CMD_SET_WP, true).then(() => ({target:point, waypoint:attempt(waypoint)}));
}

function clearWaypoint() {
    ensureApEngine();
    return submitApCommand(AP_CMD_CLEAR_WP, true).then(() => ({cleared:true, waypoint:attempt(waypoint)}));
}

function autopilotStart(targetOrOptions, extraOptions) {
    const {cfg, target, entityHandle} = normalizeAutopilotConfig(targetOrOptions, extraOptions, null);
    const player = entities.player();
    if (!player?.alive()) throw new Error("Local player unavailable");
    const vehicle = player.vehicle(true);
    if (!(vehicle instanceof CVehicle) || !vehicle.alive())
        throw new Error("Player must be inside an active vehicle");
    const vt = enums.fnd_VehicleType;
    const unsupported = [vt.FND_VT_PLANE, vt.FND_VT_HELI, vt.FND_VT_BLIMP, vt.FND_VT_TRAIN];
    if (!cfg.allowUnsupported && unsupported.includes(vehicle.vehicleKind))
        throw new Error("Unsupported vehicle type (" + (vehicleTypeName(vehicle.vehicleKind) ?? vehicle.vehicleKind) + ") for road/water autopilot");
    if (cfg.engine === "controller" && !vehicleControlPtr(vehicle))
        throw new Error("Vehicle has no CVehicleControlComponent");

    let mode = cfg.mode;
    let resolvedTarget = target ?? null;
    let resolvedEntity = entityHandle ?? null;
    if (mode === "entity") {
        const targetEnt = resolvedEntity != null ? entities.resolve(resolvedEntity) : null;
        if (!targetEnt?.alive()) throw new Error("Target entity unavailable");
        if (targetEnt.handle === vehicle.handle || targetEnt.handle === player.handle)
            throw new Error("Cannot follow own vehicle or player");
        resolvedTarget = targetEnt.position;
    } else if (mode === "coords") {
        if (!resolvedTarget) throw new Error("Provide {x, y, z} coordinates for coords mode");
    } else if (mode === "waypoint") {
        resolvedTarget = resolveActiveWaypointTarget();
        if (!resolvedTarget) throw new Error("No active minimap waypoint");
    } else if (mode === "auto") {
        const wpTarget = resolveActiveWaypointTarget();
        if (wpTarget) { mode = "waypoint"; resolvedTarget = wpTarget; }
        else { mode = "cruise"; resolvedTarget = null; }
    }

    ensureApEngine();
    apLastError = null;
    apLastConfig = {...cfg, mode};
    writeConfigToCState(cfg, mode, cfg.mode === "auto", resolvedTarget, resolvedEntity ?? 0);
    return submitApCommand(AP_CMD_START, false).then(() => autopilotStatus());
}

function restoreNativeDriveAssistImmediate() {
    if (!apStateMem || !apReadField("ApState", apStateMem, "native_saved")) return;
    apWriteField("ApState", apStateMem, "native_saved", 0);
    try {
        const p = entities.player();
        const [playerSlot, infoOff, ctrlOff] = apMeta.nativeDrive;
        const comp = p?.component("ped", playerSlot);
        if (!comp || comp.stride < infoOff + Process.pointerSize) return;
        const info = ptr(comp.address).add(infoOff).readPointer();
        if (info.isNull()) return;
        const blk = info.add(ctrlOff);
        blk.writeFloat(Math.fround(apReadField("ApState", apStateMem, "native_orig_speed")));
        blk.add(4).writeU8(apReadField("ApState", apStateMem, "native_orig_f0") & 0xff);
        blk.add(5).writeU8(apReadField("ApState", apStateMem, "native_orig_f1") & ~0x04 & 0xff);
    } catch (_) {}
}

function autopilotStop() {
    const wasActive = autopilotActive();
    if (apStateMem) {
        const prevVeh = apReadField("ApState", apStateMem, "vehicle_handle");
        const wasCtrl = wasActive && apReadField("ApState", apStateMem, "engine") === 0;
        restoreNativeDriveAssistImmediate();
        apWriteField("ApState", apStateMem, "active", 0);
        apWriteField("ApState", apStateMem, "auto_mode", 0);
        apWriteField("ApState", apStateMem, "state", 0);
        apWriteField("ApState", apStateMem, "cmd", 0);
        if (wasCtrl && prevVeh) apWriteField("ApState", apStateMem, "pending_release_handle", prevVeh);
        scheduleApDetachIfIdle();
    }
    return {stopped:true, wasActive, ...autopilotStatus()};
}

function resetAutopilot() {
    restoreNativeDriveAssistImmediate();
    if (apStateMem) {
        apWriteField("ApState", apStateMem, "active", 0);
        apWriteField("ApState", apStateMem, "auto_mode", 0);
        apWriteField("ApState", apStateMem, "state", 0);
        apWriteField("ApState", apStateMem, "cmd", 0);
        apWriteField("ApState", apStateMem, "pending_release_handle", 0);
    }
    detachApListener();
    verifiedFrameTarget = null;
    verifiedFrameBase = null;
    apCMod = null;
    apCModBase = null;
}

function autopilotConfig(patch) {
    if (!autopilotActive() || !apLastConfig) throw new Error("Autopilot is not active");
    if (!patch || typeof patch !== "object") throw new TypeError("Expected config patch object");
    const {cfg, target, entityHandle} = normalizeAutopilotConfig(patch, null, apLastConfig);
    let mode = cfg.mode;
    if (target !== undefined) mode = "coords";
    if (entityHandle !== undefined) mode = "entity";
    apLastConfig = {...cfg, mode};
    writeConfigToCState(cfg, mode, false, target, entityHandle);
    if (target !== undefined || entityHandle !== undefined) {
        apWriteField("ApState", apStateMem, "route_count", 0);
        apWriteField("ApState", apStateMem, "last_replan_sec", -10);
    }
    return submitApCommand(AP_CMD_CONFIG, false).then(() => autopilotStatus());
}

// ---- Snapshot readers from C ApState (on-demand only!) ----
function readApRays(s) {
    const n = s.get("probe_active_count");
    const rays = [];
    const base = s.at("rays", 0);
    const rStride = sizeOf("ApRay");
    for (let i = 0; i < n && i < 5; ++i) {
        const rv = view("ApRay", base.add(i * rStride));
        rays.push({
            angleDeg: rv.get("angle_deg"),
            range: rv.get("range"),
            hit: rv.get("hit") !== 0,
            rawHit: rv.get("raw_hit") !== 0,
            isSlope: rv.get("is_slope") !== 0,
            distance: rv.get("distance"),
            normalZ: rv.get("raw_hit") ? rv.get("normal_z") : null
        });
    }
    const minD = s.get("probe_min_dist");
    return {
        enabled: n > 0 || (s.get("avoid_obstacles") !== 0 && s.get("use_probes") !== 0),
        probeCount: n,
        minDistance: minD >= 0 ? minD : null,
        blocked: s.get("probe_blocked") !== 0,
        rays
    };
}

function readApNearby(s) {
    const lead = s.get("has_lead_veh") ? {
        handle: s.get("lead_handle"),
        distance: s.get("lead_dist"),
        gap: s.get("lead_gap"),
        lateralOffset: s.get("lead_lat"),
        speedMps: s.get("lead_speed"),
        closingSpeed: s.get("lead_closing"),
        ttc: s.get("lead_ttc") >= 0 ? s.get("lead_ttc") : null,
        halfW: s.get("lead_half_w")
    } : null;
    const cross = s.get("has_cross_veh") ? {
        handle: s.get("cross_handle"),
        gap: s.get("cross_gap"),
        lateralOffset: s.get("cross_lat"),
        ttc: s.get("cross_ttc")
    } : null;
    const ped = s.get("has_closest_ped") ? {
        handle: s.get("ped_handle"),
        distance: s.get("ped_dist"),
        gap: s.get("ped_gap"),
        lateralOffset: s.get("ped_lat"),
        ttc: s.get("ped_ttc") >= 0 ? s.get("ped_ttc") : null
    } : null;
    return {
        vehiclesCount: s.get("nearby_veh_count"),
        pedsCount: s.get("nearby_ped_count"),
        leadVehicle: lead,
        crossVehicle: cross,
        closestPed: ped,
        leftLaneClear: s.get("left_lane_clear") !== 0,
        rightLaneClear: s.get("right_lane_clear") !== 0
    };
}

function readApEgoSnapshot(s) {
    const vFwd = s.get("ego_v_fwd"), speedMps = s.get("ego_speed_mps");
    return {
        handle: s.get("ego_handle"),
        vehicleKind: s.get("ego_veh_kind"),
        isBoat: s.get("ego_is_boat") !== 0,
        position: {x:s.get("ego_x"), y:s.get("ego_y"), z:s.get("ego_z")},
        forward: {x:s.get("ego_fx"), y:s.get("ego_fy"), z:s.get("ego_fz")},
        right: {x:s.get("ego_rx"), y:s.get("ego_ry"), z:s.get("ego_rz")},
        up: {x:s.get("ego_ux"), y:s.get("ego_uy"), z:s.get("ego_uz")},
        heading: s.get("ego_heading"),
        velocity: {x:s.get("ego_vx"), y:s.get("ego_vy"), z:s.get("ego_vz")},
        vFwd, vLat: s.get("ego_v_lat"), speedMps, speedKmh: speedMps * 3.6,
        halfW: s.get("ego_half_w"), halfL: s.get("ego_half_l"), halfH: s.get("ego_half_h"),
        wheelbase: s.get("ego_wheelbase"),
        damageFraction: s.get("ego_damage_frac"),
        maxSteerRad: s.get("ego_max_steer")
    };
}

function readApCtrlReadback(s) {
    if (!s.get("ctrl_valid")) return null;
    return {
        handle: s.get("ego_handle"),
        throttle: s.get("rb_throttle"),
        brake: s.get("rb_brake"),
        steering: s.get("rb_steer"),
        desiredSteering: s.get("rb_desired_steer"),
        handbrake: s.get("rb_handbrake"),
        activeCount: s.get("rb_act_cnt"),
        pendingCount: s.get("rb_pend_cnt")
    };
}

function readApNativeSnapshot(s) {
    if (!s.get("native_valid")) return null;
    const ts = s.get("native_task_state");
    return {
        speed: s.get("native_speed"),
        flags0: s.get("native_f0"),
        flags1: s.get("native_f1"),
        gateFlags: s.get("native_gate"),
        taskState: ts >= 0 ? ts : null
    };
}

function autopilotStatus() {
    if (!apStateMem) {
        return {
            active: false, nativeCModule: false, state: "idle", engine: "controller", mode: "auto",
            vehicleHandle: null, target: null, entityHandle: null, config: null, ticks: 0,
            recovery: {stuckTimer:0, reverseTimer:0, attempts:0},
            speed: null, road: null, route: null, controls: null, obstacles: null, nearby: null,
            native: null, lastError: apLastError
        };
    }
    const s = view("ApState", apStateMem);
    const active = s.get("active") !== 0;
    const ticks = s.get("ticks");
    const errCode = s.get("cmd_err");
    const lastError = errCode ? (AP_ERR_MESSAGES[errCode] ?? ("Autopilot error " + errCode)) : apLastError;
    const rem = s.get("route_remaining");
    const eta = s.get("route_eta");
    const roadLim = s.get("road_speed_limit");
    const vFwd = s.get("ego_v_fwd"), vTgt = s.get("spd_target");
    const rSrc = AP_ROUTE_NAMES[s.get("route_source")] ?? null;
    const hasTgt = s.get("has_target") !== 0;
    const entH = s.get("entity_handle");

    return {
        active,
        nativeCModule: !!apCMod,
        nativeHookAttached: !!apListener,
        state: AP_STATE_NAMES[s.get("state")] ?? "idle",
        engine: AP_ENGINE_NAMES[s.get("engine")] ?? "controller",
        mode: AP_MODE_NAMES[s.get("mode")] ?? "auto",
        vehicleHandle: s.get("vehicle_handle") || null,
        target: hasTgt ? {x:s.get("target_x"), y:s.get("target_y"), z:s.get("target_z")} : null,
        entityHandle: entH || null,
        config: apLastConfig,
        ticks,
        dt: s.get("last_dt"),
        recovery: {stuckTimer:s.get("stuck_timer"), reverseTimer:s.get("reverse_timer"), attempts:s.get("recovery_count")},
        speed: ticks ? {
            currentMps: vFwd, currentKmh: vFwd * 3.6,
            targetMps: vTgt, targetKmh: vTgt * 3.6,
            limits: {
                base: s.get("spd_lim_base"), curve: s.get("spd_lim_curve"),
                arrival: s.get("spd_lim_arrival"), acc: s.get("spd_lim_acc"), obstacle: s.get("spd_lim_obs")
            }
        } : null,
        road: ticks ? {
            speedLimitMps: roadLim, speedLimitKmh: roadLim * 3.6,
            corridor: {leftMeters: s.get("road_lat_left"), rightMeters: s.get("road_lat_right")},
            avoidOffset: s.get("avoid_lat_offset"),
            passDir: s.get("pass_dir")
        } : null,
        route: ticks ? {
            source: rSrc,
            pointCount: s.get("route_count"),
            currentIndex: s.get("route_index"),
            crossTrackError: s.get("route_cte"),
            lookaheadMeters: s.get("route_lookahead"),
            remainingMeters: rem >= 0 ? rem : null,
            totalMeters: s.get("route_total_dist"),
            etaSeconds: eta >= 0 ? eta : null,
            maxTurnDeg: s.get("route_max_turn_deg"),
            maxCurvature: s.get("route_max_kappa")
        } : null,
        controls: ticks ? {
            throttle: s.get("last_throttle"),
            brake: s.get("last_brake"),
            steering: s.get("last_steer_norm"),
            desiredSteering: s.get("last_desired_steer"),
            handbrake: s.get("last_handbrake"),
            readback: readApCtrlReadback(s)
        } : null,
        obstacles: ticks ? readApRays(s) : null,
        nearby: ticks ? readApNearby(s) : null,
        native: readApNativeSnapshot(s),
        lastError
    };
}

function autopilotSense(useProbes = true) {
    ensureApEngine();
    const wantProbes = useProbes !== false;
    const prevUseProbes = apReadField("ApState", apStateMem, "use_probes");
    apWriteField("ApState", apStateMem, "use_probes", wantProbes ? 1 : 0);
    return submitApCommand(AP_CMD_SENSE, true).then(() => {
        if (autopilotActive()) apWriteField("ApState", apStateMem, "use_probes", prevUseProbes);
        const s = view("ApState", apStateMem);
        const rnAddr = s.get("road_nearest_addr");
        const roadLim = s.get("road_speed_limit");
        return {
            nativeCModule: true,
            vehicle: readApEgoSnapshot(s),
            controls: readApCtrlReadback(s),
            manual: {
                active: s.get("manual_active") !== 0,
                steer: s.get("manual_steer"),
                accel: s.get("manual_accel"),
                brake: s.get("manual_brake"),
                handbrake: s.get("manual_handbrake")
            },
            waypoint: attempt(waypoint),
            gps: attempt(() => gpsRoute(0, 64)),
            nearestRoad: rnAddr !== 0xffffffff ? {
                addr: rnAddr,
                x: s.get("road_nearest_x"), y: s.get("road_nearest_y"), z: s.get("road_nearest_z"),
                distance: s.get("road_nearest_dist"),
                speedLimitMps: roadLim, speedLimitKmh: roadLim * 3.6,
                kind: s.get("road_nearest_kind"),
                linkCount: s.get("road_nearest_links")
            } : null,
            nearby: readApNearby(s),
            obstacles: readApRays(s),
            nativeDriveAssist: readApNativeSnapshot(s)
        };
    });
}
