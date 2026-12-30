"""Exercise the actual bundle in Frida against private, non-executable PE data."""
import ctypes
import json
import mmap
import os
import struct
import subprocess
import sys
import threading
import tempfile
from pathlib import Path
import build

HERE = Path(__file__).resolve().parent
PED = 1 | (3 << 17) | (900 << 22)
RESPAWNED = PED + (1 << 22)
OTHER_PED = 2 | (3 << 17) | (7 << 22)
CAR = 2 | (2 << 17) | (5 << 22)
TRAFFIC = 25


def fixture():
    # Copy the PE headers and sections as data. No loader, entry point or Wine session.
    p = build.profile()
    fixtures = tempfile.TemporaryDirectory(dir=build.MOD.parent / "runtime")
    library = Path(fixtures.name) / "scarlett-fixture.so"
    subprocess.run(["clang", "-O2", "-shared", "-fPIC", HERE / "commands.fixture.c", "-o", library], check=True)
    callbacks = ctypes.CDLL(str(library))
    pe = p["image"]
    if os.getenv("FILE_MAPPING"):
        scratch = tempfile.TemporaryDirectory(dir=build.MOD.parent / "runtime")
        mapped = (Path(scratch.name) / pe["name"]).open("w+b")
        mapped.truncate(pe["size"] + 0x300000)
        buf = mmap.mmap(mapped.fileno(), 0, access=mmap.ACCESS_COPY)
    else:
        buf = mmap.mmap(-1, pe["size"] + 0x300000, prot=mmap.PROT_READ | mmap.PROT_WRITE)
    base = ctypes.addressof(ctypes.c_ubyte.from_buffer(buf))
    exe = build.EXE
    if os.getenv("SKIP_STARTUP"):
        exe = build.MOD.parent / "runtime/title_skip_startup" / exe.name
        assert build.hashlib.sha256(exe.read_bytes()).hexdigest() == pe["skipSha256"]
    with exe.open("rb") as f:
        data = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
        nt = pe["pe"]
        first = nt + 24 + struct.unpack_from("<H", data, nt + 20)[0]
        buf[:1024] = data[:1024]
        for i in range(struct.unpack_from("<H", data, nt + 6)[0]):
            va, length, off = struct.unpack_from("<III", data, first + i*40 + 12)
            buf[va:va+length] = data[off:off+length]
        data.close()
    frame = p["symbols"]["FND_VA_RAGE_APPFRAME"] - pe["preferred"]
    assert buf[frame:frame+27] == bytes(pe["frameBytes"])
    cursor = pe["size"]

    def alloc(size):
        nonlocal cursor
        offset = cursor
        cursor += (size + 15) & ~15
        return offset

    def put(off, fmt, *values):
        struct.pack_into("<" + fmt, buf, off, *values)

    def pointer(off, target):
        put(off, "Q", target + base)

    def root(name):
        return p["symbols"][name] - pe["preferred"]

    def pool(kind, handle, index):
        capacity = TRAFFIC+2 if kind == 2 else 4
        header, storage, words = alloc(56), alloc(capacity*0x110), alloc(capacity*4)
        pointer(root("g_EntityPoolsByType") + 8*kind, header)
        pointer(header, storage)
        put(header+8, "III", 0x110, capacity, 1)
        pointer(header+40, words)
        put(header+48, "I", 0x1ffff)
        put(words+index*4, "I", ((handle >> 22) << 17) | 0x1ffff)
        entity = storage + 0x110*index
        cls = {2:"CVehicle", 3:"CPed", 4:"CObject"}[kind]
        vt = p["classes"][cls]["vtables"][0] - pe["preferred"]
        pointer(entity, vt)
        pointer(vt + p["constants"]["ENT_VFN_SET_POSITION"],
                root("CVehicle_SetPosition" if kind == 2 else "CDynamicEntity_SetPosition"))
        put(entity+0x30, "B", kind)
        put(entity+0x9c, "I", handle)
        put(entity+0x50, "fff", 0, 1, 0)
        put(entity+0x70, "fffhh", 1, 2, 3, -2, index)
        arch = alloc(256)
        pointer(entity+32, arch)
        put(arch+0x5c, "IQ", index, 0xfedcba9876543210)
        put(arch+0x99, "B", 3+kind)
        return entity, words+index*4

    def components(kind, index, slots, typed=False):
        if typed:
            name = {3:"g_PedComponentMap", 2:"g_VehicleComponentMap", 4:"g_ObjectComponentMap"}[kind]
            rec, count = root(name), {3:77, 2:51, 4:31}[kind]
        else:
            rec, count = root("g_EntityTypeComponents") + kind*0x238, len(slots)
            buf[rec+56:rec+56+68] = b"\xff"*68
        size = 2 * (TRAFFIC+2 if kind == 2 else 4) * count
        indices, pools = alloc(size), alloc(16*count)
        buf[indices:indices+size] = b"\xff"*size
        put(rec+20, "I", count)
        pointer(rec+32, indices)
        pointer(rec+48, pools)
        for i, (key, (target, stride)) in enumerate(slots.items()):
            slot = key if typed else i
            if not typed:
                put(rec+56+key, "B", slot)
            put(indices+2*(index*count+slot), "H", 1)
            pointer(pools+16*slot, target-stride)
            put(pools+16*slot+8, "Q", stride)
        return indices, count

    ped, word = pool(3, PED, 1)
    car, car_word = pool(2, CAR, 2)
    pointer(root("g_LocalPlayerPed"), ped)
    manager, catalogue, buckets, products = alloc(160), alloc(96), alloc(16*16), alloc(6*40)
    pointer(root("shopUnlockManager"), manager)
    pointer(root("shopPrices"), catalogue)
    put(manager, "II", 16, 6)
    bank_key = p["commands"]["shop"]["bankKey"]
    bank_bucket = buckets + 16*(bank_key & 15)
    put(bank_bucket, "I", bank_key)
    pointer(bank_bucket+8, alloc(8))
    pointer(manager+8, buckets)
    put(manager+72, "B", 12)
    pointer(catalogue+48, products)
    put(catalogue+56, "H", 6)
    # Include a collision, a high-bit key, a missing entry and non-cash offers.
    for i, key in enumerate([1, 2, 4, 5, 15, 0x80000001]):
        if key != 5:
            bucket = buckets + 16*(3 if i == 5 else key)
            entry = alloc(8)
            put(bucket, "I", key)
            pointer(bucket+8, entry)
            put(entry, "B", 142 if key == 15 else 0)
        row, offer, payment = products+i*40, alloc(48), alloc(8)
        put(row, "I", key)
        pointer(row+24, offer)
        put(row+32, "H", 1)
        pointer(offer+16, payment)
        put(offer+24, "H", 1)
        put(payment, "Ii", p["commands"]["cash"]["key"] if key != 2 else 123, 0 if key == 4 else 75)
    transport, stamina, wanted = alloc(0x900), alloc(512), alloc(0xd000)
    put(transport+16, "I", 32)
    pointer(transport+0x898, car)
    put(stamina+0x50, "fff", 100, 100, 27)
    put(wanted+0x5f28, "II", 300, 2)
    inventory_component, inventory, state = alloc(176), alloc(0x500), alloc(160)
    put(inventory+1100, "BBB", 0x4b, 0x5a, 0)
    pointer(inventory_component+8, ped)
    pointer(inventory_component+24, inventory)
    pointer(inventory+16, state)
    def cash_node(key, slot, parent=None):
        node, metadata = alloc(72), alloc(16)
        pointer(node+56, metadata)
        put(metadata+8, "I", key)
        put(node+64, "I", slot)
        if parent is not None:
            pointer(node+48, parent)
            array = alloc(8)
            pointer(parent+8, array)
            put(parent+16, "HH", 1, 1)
            pointer(array, node)
        return node
    amounts = {}
    for path in p["commands"]["cash"]["paths"]:
        group = path["group"]
        if group in amounts:
            continue
        node = cash_node(path["root"], 0)
        pointer((inventory if group == "pickup" else state)+112, node)
        for key, slot in path["steps"]:
            node = cash_node(key, slot, node)
        amounts[group] = node+24
        ctypes.c_void_p.in_dll(callbacks, group+"_cash").value = base+node+24
    put(amounts["shared"], "Q", 2480)
    bank = p["commands"]["cash"]["bank"]
    _, folder_key, folder_slot, account_slot = bank["path"]
    create, child, destination = bank["create"]
    credit, group_id, parameter = bank["credit"]
    shared_root = struct.unpack_from("<Q", buf, state+112)[0] - base
    old_list = struct.unpack_from("<Q", buf, shared_root+8)[0] - base
    folder, new_list = cash_node(folder_key, folder_slot), alloc(16)
    pointer(folder+48, shared_root)
    pointer(shared_root+8, new_list)
    put(shared_root+16, "HH", 2, 2)
    put(new_list, "Q", struct.unpack_from("<Q", buf, old_list)[0])
    pointer(new_list+8, folder)
    account = cash_node(child, account_slot, folder)
    put(folder+16, "H", 0)
    cash_key = p["commands"]["cash"]["key"]
    bank_stack = cash_node(cash_key, dict(bank["accounts"])[child], account)
    ctypes.c_void_p.in_dll(callbacks, "account_count").value = base+folder+16
    ctypes.c_void_p.in_dll(callbacks, "bank_cash").value = base+bank_stack+24
    for symbol, value in [("create_template", create), ("credit_template", credit), ("credit_parameter", parameter)]:
        ctypes.c_uint32.in_dll(callbacks, symbol).value = value
    catalogue, transactions = alloc(64), alloc(224)
    pointer(root("transactionCatalogue"), catalogue)
    pointer(catalogue+24, transactions)
    put(catalogue+32, "H", 2)
    for i, (tid, product, dest) in enumerate(sorted([(create, child, destination), (credit, cash_key, group_id)])):
        row, output = transactions+112*i, alloc(48)
        put(row, "I", tid)
        put(row+8, "I", tid)
        pointer(row+32, output)
        put(row+40, "H", 1)
        put(output, "IIQ", product, dest, 1)
        if tid == credit:
            mods, modifier = alloc(16), alloc(48)
            put(row+104, "H", 2)
            put(output+36, "I", 2)
            pointer(output+40, mods)
            pointer(mods+8, modifier)
            put(modifier, "I", parameter)
            target = alloc(12)
            pointer(modifier+16, target)
            put(modifier+24, "H", 1)
            put(target, "Iff", cash_key, 1, 0)
            put(modifier+32, "ff", 1, 300000)
        else:
            create_row = row
    player_comp, stealth_tracker = alloc(13248), alloc(256)
    pointer(player_comp+4320, stealth_tracker)
    put(stealth_tracker+40, "H", 2)
    put(stealth_tracker+233, "BB", 1, 1)
    components(3, 1, {71:(transport, 0x900), 68:(stamina, 512), 74:(wanted, 0xd000),
                       38:(inventory_component, 176), 51:(player_comp, 13248)}, True)
    damage, handler, hp = alloc(0x900), alloc(0x100), alloc(0x50)
    pointer(damage+32, handler)
    pointer(handler+104, hp)
    put(hp+56, "fff", 120, 110, 98)
    def motion(entity, linear):
        body = alloc(48)
        put(body, "Q", struct.unpack_from("<Q", buf, entity)[0])
        pointer(body+8, entity+3)
        pointer(body+16, linear)
        put(body+24, "ffff", 0.125, -0.75, 2, 0)
        return body, 48

    ped_linear = alloc(16)
    put(ped_linear, "ffff", 3, 6, -64, 0)
    ped_motion = motion(ped, ped_linear)
    components(3, 1, {21:(damage, 0x900), 46:ped_motion})
    dmg, seats = alloc(TRAFFIC*0x900), alloc(0x200)
    put(dmg+112, "f", 0.25)
    put(seats+0x40+0x44, "I", PED)
    pointer(dmg+8, car+3)
    model_component = alloc(512)
    link = model_component
    for offset in p["commands"]["bounds"]:
        next_link = alloc(512)
        pointer(link+offset, next_link)
        link = next_link
    metadata = alloc(256)
    pointer(root("vehicleMetadataBase"), metadata)
    def cstr(text):
        raw = text.encode("ascii") + b"\0"
        off = alloc(len(raw))
        buf[off:off+len(raw)] = raw
        return off
    def registry(name, entries, fmt, sorted_table):
        manager, table = alloc(64), alloc(4*len(entries))
        pointer(root(name), manager)
        put(manager+20, "I", len(entries))
        pointer(manager+24, table)
        put(manager+32, "B", sorted_table)
        payload = None
        for i, spec in enumerate(entries):
            key, ready, vname, vtype = spec if isinstance(spec, tuple) else (spec, 1, None, None)
            entry = alloc(48)
            put(table+4*i, "I", entry-metadata)
            if ready:
                payload = alloc(1152)
                if vname is not None:
                    pointer(payload+8, cstr(vname))
                if vtype is not None:
                    put(payload+560, "i", vtype)
                pointer(entry+16, payload)
            put(entry+25, "B", ready)
            put(entry+32, fmt, key)
        return payload
    data = registry("vehicleMetadata", [
        (1, 1, "speeder", p["enums"]["fnd_VehicleType"]["FND_VT_BOAT"]),
        (2, 0, None, None),
        (3, 1, None, p["enums"]["fnd_VehicleType"]["FND_VT_HELI"]),
        (0xfedcba9876543210, 1, "testcar", p["enums"]["fnd_VehicleType"]["FND_VT_CAR"]),
    ], "Q", True)
    info = registry("vehicleExplosionMetadata", [0x55555555, 0x12345678], "I", False)
    put(data+328, "I", 0x12345678)
    effects = alloc(160)
    pointer(info+16, effects)
    put(info+24, "H", 2)
    put(effects, "i", -1)
    put(effects+5, "B", 1)
    put(effects+80, "i", 1)
    put(effects+85, "B", 1)
    inst, collider = alloc(0x180), alloc(0x100)
    vehicle_indices, vehicle_count = components(2, 2, {
        21:(dmg, 0x900), 63:(seats, 0x200), 41:(model_component, 512), 46:motion(car, collider+208)})
    handling, group, objects, body = alloc(192), alloc(144), alloc(8), alloc(208)
    engine, simulation = alloc(256), alloc(288)
    put(engine+236, "I", 1)
    pointer(engine+240, simulation)
    put(simulation+52, "f", 100)
    put(simulation+208, "f", 1.1)
    doors, row, desc = alloc(1376), alloc(192), alloc(32)
    pointer(doors+8, car)
    put(doors+36, "I", 1)
    pointer(doors+48, row)
    pointer(row+8, desc)
    pointer(row+16, car)
    put(row+96, "I", 12)
    components(2, 2, {23:(handling, 192), 18:(engine, 256), 15:(doors, 1376)}, True)
    pointer(handling+40, objects)
    put(handling+48, "I", 1)
    pointer(handling+56, group)
    buf[group:group+16] = b"\xff"*15+b"\x01"
    put(group+16+15*8, "II", 0xB4E0F8B0, 0)
    pointer(objects, body)
    put(body+8, "f", 1550)
    pointer(car+56, inst)
    pointer(inst+72, car)
    pointer(inst+32, collider)
    put(collider+208, "fff", 3, 4, 0)
    level, slots = alloc(82360), alloc(32)
    pointer(root("PHYS_LEVEL_SYM"), level)
    put(level+32, "I", 2)
    pointer(level+40, slots)
    pointer(slots+16, inst)
    put(slots+24, "H", 3)
    put(inst+16, "I", 0x30001)
    put(root("gravityUnit"), "fff", 0, 0, -1)
    cam = root("CAM_RENDERED_FRAME_SYM")
    for i in range(3):
        put(cam+16*i+4*i, "f", 1)
    put(cam+48, "fffhh", 1, 2, 3, -2, 1)
    put(cam+80, "fff", 90, 0.1, 500)
    viewport = alloc(0x800)
    pointer(root("viewport"), viewport)
    put(viewport+16+0x720, "ff", 1920, 1080)
    control, records, values = root("SC_G_CONTROL"), alloc(704), alloc(48)
    pointer(control+0x308, records)
    put(control+0x2a45, "B", 4)
    put(control+0x2a50+4*65, "HB", 1, 4)
    put(records+352+0x158, "B", 2)
    put(records+352+0x128, "I", p["actions"][65][0])
    put(records+352+208, "II", 1, 1)
    pointer(records+352+216, values)
    put(values, "If", 32, -0.5)
    put(root("g_WaypointMgr_maybe")+46, "B", 1)
    put(root("ADDR_FRAME_ID"), "I", 42)
    put(root("g_CApp")+16, "h", 3)
    put(root("ADDR_GAME_PAUSED"), "B", 0)
    put(root("ADDR_SYSTEM_PAUSED"), "B", 0)
    put(root("ROUTE_SLOT_BASE"), "I", 1)
    put(root("ROUTE_SLOT_BASE")+23748, "I", 1)
    put(root("ROUTE_SLOT_BASE")+23760, "fff", 4, 5, 6)
    group, event = alloc(1400), alloc(48)
    pointer(root("eventGroup6"), group)
    put(group+0x28c, "I", 1)
    put(group+0x24c, "H", 3)
    pointer(group+8+3*16+8, event)
    put(event+16, "I", 0xabcdef)
    # Asset stores, map contents and reflected entity definitions (T-004/010/011).
    def store(at, stride):
        blob, bits = alloc(4*stride), alloc(4)
        pointer(at+56, blob)
        put(at+16, "I", 4)
        put(at+64, "I", stride)
        pointer(at+96, bits)
        put(bits, "I", 2)
        return blob+stride
    model = store(root("g_ArchetypePool")-56, 8)
    put(model, "Q", struct.unpack_from("<Q", buf, ped+32)[0])
    area = store(root("mapStore"), 48)
    contents, map_data, defs, definition, links = alloc(304), alloc(1120), alloc(8), alloc(144), alloc(12)
    pointer(area, contents)
    put(area+8, "II", 3, 3)
    pointer(area+16, links)
    put(links, "III", 7, 8, 9)
    put(area+32, "I", 1 | (1 << 9) | (1 << 13) | (2 << 18) | (1 << 25))
    pointer(contents+32, map_data)
    pointer(map_data+208, defs)
    put(map_data+216, "HH", 1, 1)
    pointer(defs, definition)
    put(definition+32, "Q", 0xfedcba9876543210)
    table = alloc(8)
    pointer(root("g_strStreamingModules"), table)
    pointer(table, root("mapStore"))
    put(root("moduleCount"), "H", 1)
    put(root("mapStore")+8, "I", 502)
    entries = alloc(28)
    put(root("streamEngine")+32, "II", 1, 1)
    pointer(root("streamEngine")+40, entries)
    put(entries, "I", 503)
    put(entries+26, "H", 5 << 5)
    mgr, groups, stat = alloc(160), alloc(400), alloc(32)
    pointer(root("AS_VA_g_StatsMgr"), mgr)
    put(mgr+24, "II", 1, 1)
    pointer(mgr+32, groups)
    put(groups+16, "III", 12, 34, 56)
    pointer(groups+32, stat)
    bp, blip, words, src = alloc(56), alloc(336), alloc(4), alloc(32)
    pointer(root("g_fwuiBlipPool_maybe"), bp)
    pointer(bp, blip)
    put(bp+8, "II", 336, 1)
    pointer(bp+40, words)
    put(bp+48, "I", 0x1ffff)
    put(words, "I", 0x1ffff)
    pointer(blip+176, src)
    pointer(src, root("WM_VT_BLIPSRC_COORD"))
    put(src+16, "fff", 20, -40, 100)
    print(hex(base), flush=True)
    for line in sys.stdin:
        if line.strip() == "door":
            obj, door_word = pool(4, (4 << 17) | 1, 1)
            door, door_data = alloc(128), alloc(288)
            pointer(door+8, obj)
            pointer(door+64, door_data)
            components(4, 1, {5:(door, 128)}, True)
        elif line.strip() == "no-door":
            put(door_word, "I", 0)
        elif line.strip() == "recycle":
            put(word, "I", 0x1ffff)
            put(control+0x2a45, "B", 5)
        elif line.strip() in ("splitcash", "singlecash"):
            put(amounts["pickup"], "Q", 123 if line.strip() == "splitcash" else 0)
        elif line.strip() in ("badscale", "goodscale"):
            put(target+4, "f", 2 if line.strip() == "badscale" else 1)
        elif line.strip() in ("badbank", "goodbank"):
            put(create_row+40, "H", 2 if line.strip() == "badbank" else 1)
        elif line.strip() in ("badcash", "goodcash"):
            pointer(inventory_component+8, car if line.strip() == "badcash" else ped)
        elif line.strip() == "death":
            put(root("g_LocalPlayerPed"), "Q", 0)
            put(word, "I", 0)
        elif line.strip() == "camera_off":
            put(cam+16, "fff", 0, 0, 0)
        elif line.strip() == "respawn":
            put(cam+16, "fff", 0, 1, 0)
            put(word, "I", ((RESPAWNED >> 22) << 17) | 0x1ffff)
            put(ped+0x9c, "I", RESPAWNED)
            put(ped+0x70, "fffhh", 5, 6, 7, 0, 0)
            pointer(root("g_LocalPlayerPed"), ped)
        elif line.strip() == "corrupt":
            put(4096, "B", 0)
        elif line.strip() == "foot":
            put(transport+16, "I", 0)
        elif line.strip() == "fall":
            put(ped_linear, "ffff", 4, -7, -50, 0)
        elif line.strip() == "fallcar":
            put(collider+208, "ffff", -9, 3, -45, 0)
        elif line.strip() == "wrongmotion":
            pointer(ped_motion[0]+8, car)
        elif line.strip() == "restoremotion":
            pointer(ped_motion[0]+8, ped+3)
        elif line.strip() in ("pause", "resume"):
            put(root("ADDR_GAME_PAUSED"), "B", line.strip() == "pause")
        elif line.strip() in ("readyshop", "loadshop"):
            put(manager+72, "B", 12 if line.strip() == "readyshop" else 0)
        elif line.strip() == "boat":
            put(car+p["layouts"]["CVehicleShell"]["fields"]["vehicleKind"][0], "b",
                p["enums"]["fnd_VehicleType"]["FND_VT_BOAT"])
            put(dmg+112, "f", 0.25)
        elif line.strip() == "restore":
            put(car+0x9c, "I", CAR)
        elif line.strip() == "missingbounds":
            put(model_component+24, "Q", 0)
        elif line.strip() == "absolute":
            put(effects+85, "B", 0)
        elif line.strip() == "disabled":
            put(effects+80, "i", -1)
        elif line.strip() == "enabled":
            put(effects+80, "i", 1)
        elif line.strip() == "remove-spawn":
            put(car_word+4, "I", 0)
        elif line.strip() in ("traffic", "cleartraffic"):
            for i in range(TRAFFIC):
                ent = car + 0x110*i
                buf[ent:ent+0x110] = buf[car:car+0x110]
                put(ent+0x9c, "I", CAR+i)
                put(ent+0x70, "fffhh", 1+i, 2, 3, -2, 1)
                live = i == 0 or line.strip() == "traffic"
                put(car_word+4*i, "I", ((CAR >> 22) << 17) | 0x1ffff if live else 0)
                put(vehicle_indices+2*(i+2)*vehicle_count, "HHH", 1+i, 0xffff, 1)
                pointer(dmg+i*0x900+8, ent+3)
                put(dmg+i*0x900+112, "f", 0.25)
        elif line.strip() in ("badowner", "goodowner"):
            pointer(dmg+8, ped if line.strip() == "badowner" else car+3)
        elif line.strip() in ("invalidcode", "validcode"):
            name = "CVehicle_SetPosition"
            put(root(name), "B", p["commands"]["signatures"][name][0] ^ (line.strip() == "invalidcode"))
        elif line.strip() == "combat-setup":
            # Seat player back in CAR, restore health/stamina/wanted/stealth, attach proof/script/equip & test objects.
            put(transport+16, "I", 32)
            put(hp+56, "fff", 120, 110, 98)
            put(stamina+0x50, "fff", 100, 100, 27)
            put(dmg+112, "f", 0.25)
            put(wanted+20, "I", 0)
            put(wanted+0x5f28, "II", 300, 2)
            put(wanted+52356, "i", 2)
            put(wanted+52364, "B", 0)
            put(stealth_tracker+40, "H", 2)
            put(stealth_tracker+233, "BB", 1, 1)
            put(inventory+1100, "BBB", 0x4b, 0x5a, 0)
            ped_proof, car_proof, obj_proof = alloc(32), alloc(32), alloc(32)
            script_data, equip_comp, ability_comp = alloc(696), alloc(464), alloc(256)
            def ability(slot, kind, salt, infinite=False, shared=False, data_flags=0, who=0):
                # Offsets are literal so the fixture also checks the header layout.
                obj, data = alloc(784), alloc(240)
                k = (salt << 3 | salt >> 5) & 255
                turn = (k & 3) + 4
                raw = 0xef if infinite else 0xff
                put(obj+0x40, "f", 112)
                put(obj+0x48, "f", 30 - 10*slot)
                pointer(obj+0x60, data)
                put(obj+0x68, "i", kind)
                put(obj+0xa8, "BBBBB", slot, 2 if slot == 0 else 0,
                    k ^ ((raw >> turn | raw << (8 - turn)) & 255), salt, 0x10 if shared else 0)
                put(obj+0xc0, "If", 0xdceca4a2, 4.5)
                pointer(obj+0x108, ped + 0x110*who)
                put(data+0xd8, "I", data_flags)
                pointer(ability_comp+128*who+0x70+8*slot, obj)
                return obj
            ability(0, 9, 0x5a)
            ability(1, 2, 0xc7, shared=True)
            components(3, 1, {21:(damage, 0x900), 46:ped_motion, 23:(ped_proof, 32)})
            components(2, 2, {21:(dmg, 0x900), 63:(seats, 0x200), 41:(model_component, 512),
                              46:motion(car, collider+208), 23:(car_proof, 32)})
            ped_slots, ped_count = components(3, 1, {
                71:(transport, 0x900), 68:(stamina, 512), 74:(wanted, 0xd000),
                38:(inventory_component, 176), 51:(player_comp, 13248),
                64:(script_data, 696), 25:(equip_comp, 464), 65:(ability_comp, 128)}, True)
            prop_handle = 1 | (4 << 17) | (1 << 22)
            weap_handle = 2 | (4 << 17) | (1 << 22)
            prop_obj, _ = pool(4, prop_handle, 1)
            obj_pool_hdr = struct.unpack_from("<Q", buf, root("g_EntityPoolsByType") + 8*4)[0] - base
            obj_storage = struct.unpack_from("<Q", buf, obj_pool_hdr)[0] - base
            obj_words = struct.unpack_from("<Q", buf, obj_pool_hdr + 40)[0] - base
            put(obj_words + 2*4, "I", ((weap_handle >> 22) << 17) | 0x1ffff)
            weap_obj = obj_storage + 0x110 * 2
            buf[weap_obj:weap_obj+0x110] = buf[prop_obj:prop_obj+0x110]
            put(weap_obj+0x9c, "I", weap_handle)
            obj_hcomp, obj_hpool = alloc(56), alloc(0x50)
            pointer(obj_hcomp+16, obj_hpool)
            put(obj_hpool+56, "fff", 100, 100, 50)
            components(4, 1, {31:(obj_hcomp, 56), 23:(obj_proof, 32)})
            wcomp, weapon, wslots = alloc(8288), alloc(4560), alloc(32)
            witem, witem2, wholder = alloc(64), alloc(64), alloc(32)
            pointer(wcomp+7944, weapon)
            pointer(weapon+40, witem)
            pointer(witem+40, witem2)
            put(witem2+32, "I", 0x1b06d571)
            pointer(weapon+808, wslots)
            put(weapon+816, "H", 1)
            put(weapon+824, "i", 0)
            put(wslots+12, "ii", 7, 37)
            put(weapon+4184, "B", 0)
            put(weapon+4512, "i", 15)
            put(weapon+4555, "B", 2)
            put(wholder+24, "I", weap_handle)
            components(4, 2, {29:(wcomp, 8288)}, True)
        elif line.strip() == "ability-switch":
            # The other protagonist takes over while the first ped stays alive.
            other = ped + 0x110
            buf[other:other+0x110] = buf[ped:ped+0x110]
            put(other+0x9c, "I", OTHER_PED)
            put(word+4, "I", ((OTHER_PED >> 22) << 17) | 0x1ffff)
            put(ped_slots + 2*(2*ped_count+65), "H", 2)
            ability(0, 9, 0x77, who=1)
            ability(1, 2, 0x12, infinite=True, who=1)
            pointer(root("g_LocalPlayerPed"), other)
        elif line.strip() == "ability-switch-back":
            pointer(root("g_LocalPlayerPed"), ped)
        elif line.strip() == "ability-remove-other":
            put(word+4, "I", 0)
        elif line.strip() == "ability-replace":
            ability(1, 2, 0x31)
        elif line.strip() == "ability-native":
            # Slot 0 set by the game itself, slot 1 infinite through its data flags.
            ability(0, 6, 0xe4, infinite=True)
            ability(1, 2, 0x31, data_flags=0x20000)
        elif line.strip() == "ability-foreign":
            pointer(ability(0, 9, 0x5a)+0x108, car)
            put(ability_comp+0x78, "Q", 0)
        elif line.strip() == "combat-weapon":
            pointer(equip_comp+144, wholder)
        elif line.strip() == "combat-unarm":
            put(equip_comp+144, "Q", 0)
        elif line.strip() == "autopilot-setup":
            # Seat player in CAR at origin (0, 0, 10) facing North (+Y), full orthonormal basis & bounds.
            put(transport+16, "I", 32)
            put(car+p["layouts"]["CVehicleShell"]["fields"]["vehicleKind"][0], "b",
                p["enums"]["fnd_VehicleType"]["FND_VT_CAR"])
            put(dmg+112, "f", 0.0)
            put(car+0x40, "ffff", 1, 0, 0, 0)
            put(car+0x50, "ffff", 0, 1, 0, 0)
            put(car+0x60, "ffff", 0, 0, 1, 0)
            put(car+0x70, "fffhh", 0, 0, 10, 0, 0)
            put(collider+208, "ffff", 0, 10, 0, 0)  # moving 10 m/s North
            car_arch = struct.unpack_from("<Q", buf, car+32)[0] - base
            put(car_arch+0x10, "ffff", -1.0, -2.3, -0.8, 0)
            put(car_arch+0x20, "ffff", 1.0, 2.3, 0.8, 0)
            # CVehicleControlComponent (slot 12, 352 B) + CVehicleTaskComponent (slot 44, 192 B)
            vctrl, vctrl_act, vctrl_pend = alloc(352), alloc(16*16), alloc(32*24)
            pointer(vctrl+8, car)
            put(vctrl+28, "I", 0)
            pointer(vctrl+32, vctrl_act)
            put(vctrl+92, "I", 0)
            pointer(vctrl+96, vctrl_pend)
            vtask, vtree, task_root, task548 = alloc(192), alloc(160), alloc(256), alloc(800)
            pointer(vtask+120, vtree)
            # Real CTaskTree layout (sub_144F3EA40/144F3EA60/144F3EAA0):
            # +16 = int32 activePriority (1 -> non-pointer!), +32+8*prio = root CTask*
            put(vtree+16, "i", 1)
            pointer(vtree+32+8*1, task_root)
            put(task_root+208, "I", 10)
            put(task_root+104, "i", 1)
            pointer(task_root+32, task548)
            put(task548+208, "I", 548)
            put(task548+104, "i", 0)
            put(task548+724, "B", 2)
            components(2, 2, {23:(handling, 192), 18:(engine, 256), 15:(doors, 1376),
                              12:(vctrl, 352), 44:(vtask, 192)}, True)
            # CPlayerInfo DriveAssist block at player_comp+4256 -> +18128
            player_info = alloc(19000)
            pointer(player_comp+4256, player_info)
            put(player_info+15192, "I", 0xC00)
            put(player_info+18128, "fBB", 0.0, 0, 0)
            # Live GPS manager (g_GpsMgr -> +48 -> 2 x 195472 B CGpsSlot)
            gps_mgr, gps_slots = alloc(64), alloc(195472 * 2)
            pointer(root("g_GpsMgr"), gps_mgr)
            pointer(gps_mgr+48, gps_slots)
            # RoadNetwork with 6-node L+branch graph in region (30, 40) = 2430
            road_net = alloc(3120 + 4800 * 8)
            pointer(root("ADDR_g_RoadNetwork"), road_net)
            reg_id = 30 + 60 * 40
            reg, rnodes, rlinks = alloc(128), alloc(8 * 52), alloc(16 * 32)
            pointer(road_net + 3120 + 8 * reg_id, reg)
            pointer(reg, rnodes)
            put(reg+8, "H", 8)
            pointer(reg+16, rlinks)
            put(reg+0x48, "H", 8)
            node_specs = [
                (0, 0, 10, 0x4D00, 0, 2, 8, 1),      # 0 -> [1 (paved), 7 (footpath lanes_b=0)]
                (0, 60, 10, 0x4D00, 2, 2, 8, 1),     # 1 -> [2, 5] (20 m/s)
                (0, 120, 10, 0x4A00, 4, 1, 8, 1),    # 2 -> [3] (12 m/s, 90 deg right turn)
                (60, 120, 10, 0x4D00, 5, 1, 8, 1),   # 3 -> [4] (20 m/s)
                (120, 120, 10, 0x4D00, 6, 0, 8, 1),  # 4 (goal East)
                (-60, 60, 10, 0x4A00, 6, 0, 8, 1),   # 5 (goal West)
                (0, 1, 10, 0x4800, 6, 1, 8, 3),      # 6: trap park/ped node (kind=3) right next to origin!
                (30, 30, 10, 0x4800, 7, 0, 0x18, 1), # 7: trap off-road node (flags0c & 0x10)!
            ]
            for idx, (nx, ny, nz, spd16, fl, lc, f0c, kind) in enumerate(node_specs):
                np = rnodes + idx * 52
                put(np, "fff", nx, ny, nz)
                put(np+12, "B", f0c)
                put(np+16, "H", 0)
                put(np+20, "I", reg_id | (idx << 16))
                put(np+36, "H", spd16)
                put(np+38, "H", fl)
                put(np+43, "BB", kind, lc)
            # (target_idx, flags, lanes_a, lanes_b)
            link_specs = [
                (1, 0, 1, 1),  # 0 -> 1 paved 2-lane street
                (7, 0, 0, 0),  # 0 -> 7 footpath into park (lanes_b=0 -> MUST BE IGNORED!)
                (2, 0, 1, 1),  # 1 -> 2 paved
                (5, 0, 1, 1),  # 1 -> 5 paved
                (3, 0, 1, 1),  # 2 -> 3 paved
                (4, 0, 1, 1),  # 3 -> 4 paved
                (7, 0, 1, 1),  # 6 -> 7 trap park link
            ]
            for li, (tgt_idx, lf, la, lb) in enumerate(link_specs):
                lp = rlinks + li * 32
                put(lp+4, "I", reg_id | (tgt_idx << 16))
                put(lp+8, "ff", 3.6, 0.4)
                put(lp+20, "B", lf)
                put(lp+26, "BB", la, lb)
            # Wire manual steer action 154 (INPUT_VEH_MOVE_LR) in SC_G_CONTROL
            ap_ctl_recs, ap_ctl_vals = alloc(1056), alloc(48)
            buf[ap_ctl_recs:ap_ctl_recs+704] = buf[records:records+704]
            pointer(control+0x308, ap_ctl_recs)
            put(control+0x2a50+4*154, "HB", 2, 4)
            put(ap_ctl_recs+2*352+0x158, "B", 2)
            put(ap_ctl_recs+2*352+0x128, "I", p["actions"][154][0])
            put(ap_ctl_recs+2*352+208, "II", 1, 1)
            pointer(ap_ctl_recs+2*352+216, ap_ctl_vals)
            put(ap_ctl_vals, "If", 32, 0.0)
            # Prepare extra vehicle (slot 3, CAR+1) and extra ped (slot 2) buffers
            ap_lead_inst, ap_lead_col = alloc(0x180), alloc(0x100)
            ap_lead_ent = car + 0x110
            buf[ap_lead_ent:ap_lead_ent+0x110] = buf[car:car+0x110]
            put(ap_lead_ent+0x9c, "I", CAR+1)
            pointer(ap_lead_ent+56, ap_lead_inst)
            pointer(ap_lead_inst+72, ap_lead_ent)
            pointer(ap_lead_inst+32, ap_lead_col)
            ped_pool_hdr = struct.unpack_from("<Q", buf, root("g_EntityPoolsByType") + 8*3)[0] - base
            ped_storage = struct.unpack_from("<Q", buf, ped_pool_hdr)[0] - base
            ped_words = struct.unpack_from("<Q", buf, ped_pool_hdr + 40)[0] - base
            ap_ped_ent = ped_storage + 0x110 * 2
            buf[ap_ped_ent:ap_ped_ent+0x110] = buf[ped:ped+0x110]
            ap_ped_handle = 2 | (3 << 17) | (900 << 22)
            put(ap_ped_ent+0x9c, "I", ap_ped_handle)
            # Reset waypoint
            put(root("g_WaypointMgr_maybe")+8, "Q", 0)
            put(root("g_WaypointMgr_maybe")+46, "B", 0)
        elif line.strip() == "ap-gps-right":
            # Populate CGpsSlot[0] turning right at (0,120)->(60,120)->(120,120)
            pts = [(0,0,10), (0,40,10), (0,80,10), (0,120,10), (60,120,10), (120,120,10)]
            reg_id = 30 + 60 * 40
            nids = [reg_id|(0<<16), reg_id|(0<<16), reg_id|(1<<16), reg_id|(2<<16), reg_id|(3<<16), reg_id|(4<<16)]
            put(gps_slots+16, "i", len(pts))
            cum = 0.0
            for i, (px, py, pz) in enumerate(pts):
                if i > 0: cum += ((px-pts[i-1][0])**2 + (py-pts[i-1][1])**2) ** 0.5
                put(gps_slots+160+16*i, "ffff", px, py, pz, 0)
                put(gps_slots+41136+4*i, "I", nids[i])
                put(gps_slots+64188+4*i, "f", cum)
            put(gps_slots+194960, "BB", 1, 1)
            put(gps_slots+194976, "ffff", 120, 120, 10, 0)
            put(gps_slots+195088, "B", 2)
            put(gps_slots+195144, "B", 1)
            put(gps_slots+195192, "f", cum)
            put(root("g_WaypointMgr_maybe")+20, "ff", 120, 120)
            put(root("g_WaypointMgr_maybe")+46, "B", 1)
        elif line.strip() == "ap-gps-left":
            # Point directly left of car: (0,0)->(-25, 18)->(-60, 40)
            pts = [(0,0,10), (-20, 18, 10), (-60, 40, 10)]
            put(gps_slots+16, "i", len(pts))
            for i, (px, py, pz) in enumerate(pts):
                put(gps_slots+160+16*i, "ffff", px, py, pz, 0)
                put(gps_slots+41136+4*i, "I", 0xffffffff)
            put(gps_slots+194960, "BB", 1, 1)
            put(gps_slots+194976, "ffff", -60, 40, 10, 0)
            put(gps_slots+195088, "B", 2)
            put(gps_slots+195144, "B", 1)
            put(gps_slots+195192, "f", 75.0)
            put(root("g_WaypointMgr_maybe")+20, "ff", -60, 40)
            put(root("g_WaypointMgr_maybe")+46, "B", 1)
        elif line.strip() == "ap-gps-clear":
            put(gps_slots+16, "i", 0)
            put(gps_slots+194960, "BB", 0, 0)
            put(gps_slots+195144, "B", 0)
            put(root("g_WaypointMgr_maybe")+46, "B", 0)
            put(root("g_WaypointMgr_maybe")+8, "Q", 0)
        elif line.strip() == "ap-car-sharp":
            # Place car at (0, 110, 10) going 22 m/s approaching 90 deg right turn at (0, 120)
            put(car+0x70, "fffhh", 0, 14, 10, 0, 3)  # 3*32 + 14 = 110 -> (0, 110, 10)
            put(collider+208, "ffff", 0, 22, 0, 0)
        elif line.strip() == "ap-car-origin":
            put(car+0x70, "fffhh", 0, 0, 10, 0, 0)
            put(collider+208, "ffff", 0, 10, 0, 0)
        elif line.strip() == "ap-car-stopped":
            put(car+0x70, "fffhh", 0, 0, 10, 0, 0)
            put(collider+208, "ffff", 0, 0, 0, 0)
        elif line.strip() == "ap-car-at-goal":
            put(car+0x70, "fffhh", 24, 24, 10, 3, 3)  # 3*32+24 = 120 -> (120, 120, 10)
            put(collider+208, "ffff", 0, 0.2, 0, 0)
        elif line.strip() == "ap-lead-car":
            # Stopped lead car 8 m ahead at (0, 8, 10)
            put(ap_lead_ent+0x70, "fffhh", 0, 8, 10, 0, 0)
            put(ap_lead_col+208, "ffff", 0, 0, 0, 0)
            put(car_word+4, "I", ((CAR >> 22) << 17) | 0x1ffff)
        elif line.strip() == "ap-pass-car":
            # Slow lead car 16 m ahead in our lane at (0, 16, 10) going 2 m/s North (clear left lane for passing!)
            put(ap_lead_ent+0x70, "fffhh", 0, 16, 10, 0, 0)
            put(ap_lead_col+208, "ffff", 0, 2, 0, 0)
            put(car_word+4, "I", ((CAR >> 22) << 17) | 0x1ffff)
        elif line.strip() == "ap-oncoming-left":
            # Fast oncoming car 35 m ahead in the left lane at (-3.2, 35, 10) going -15 m/s South!
            put(ap_lead_ent+0x70, "fffhh", -3.2, 35, 10, 0, 0)
            put(ap_lead_col+208, "ffff", 0, -15, 0, 0)
            put(car_word+4, "I", ((CAR >> 22) << 17) | 0x1ffff)
        elif line.strip() == "ap-follow-car":
            # Moving lead car 30 m ahead at (12, 30, 10) going 8 m/s North
            put(ap_lead_ent+0x70, "fffhh", 12, 30, 10, 0, 0)
            put(ap_lead_col+208, "ffff", 0, 8, 0, 0)
            put(car_word+4, "I", ((CAR >> 22) << 17) | 0x1ffff)
        elif line.strip() == "ap-clear-lead":
            put(car_word+4, "I", 0)
        elif line.strip() == "ap-ped-ahead":
            put(ap_ped_ent+0x70, "fffhh", 0, 6, 10, 0, 0)
            put(ped_words+2*4, "I", ((ap_ped_handle >> 22) << 17) | 0x1ffff)
        elif line.strip() == "ap-clear-ped":
            put(ped_words+2*4, "I", 0)
        elif line.strip() == "ap-manual-steer":
            put(ap_ctl_vals+4, "f", 0.85)
        elif line.strip() == "ap-manual-clear":
            put(ap_ctl_vals+4, "f", 0.0)
        elif line.strip() == "ap-heli":
            put(car+p["layouts"]["CVehicleShell"]["fields"]["vehicleKind"][0], "b",
                p["enums"]["fnd_VehicleType"]["FND_VT_HELI"])
        elif line.strip() == "ap-boat":
            put(car+p["layouts"]["CVehicleShell"]["fields"]["vehicleKind"][0], "b",
                p["enums"]["fnd_VehicleType"]["FND_VT_BOAT"])
        elif line.strip() == "ap-car-kind":
            put(car+p["layouts"]["CVehicleShell"]["fields"]["vehicleKind"][0], "b",
                p["enums"]["fnd_VehicleType"]["FND_VT_CAR"])
        elif line.strip() == "reg-setup":
            # Seat player back in CAR, activate CAR+1, seed variation catalogue, components & existing active PV.
            put(transport+16, "I", 32)
            put(car+192, "H", 0x41)
            put(ap_lead_ent+192, "H", 0x42)
            put(car_word+4, "I", ((CAR >> 22) << 17) | 0x1ffff)
            inv_mgr, ent_comp_mgr = alloc(64), alloc(64)
            pointer(root("inventoryManager"), inv_mgr)
            pointer(root("entityComponentMgr"), ent_comp_mgr)
            put(root("decorExtId"), "I", 7)
            # Variation metadata registry (same manager/entry layout as vehicleMetadata, base = vehicleMetadataBase)
            vvar_mgr, vvar_tbl = alloc(64), alloc(8)
            pointer(root("vehicleVariationMetadata"), vvar_mgr)
            put(vvar_mgr+20, "I", 2)
            pointer(vvar_mgr+24, vvar_tbl)
            put(vvar_mgr+32, "B", 1)
            for vi, (vkey, ihash) in enumerate([(0x11223344, 0xAA112233), (0x22334455, 0xBB223344)]):
                ventry, vpay = alloc(48), alloc(64)
                put(vvar_tbl + 4*vi, "I", ventry - metadata)
                pointer(ventry+16, vpay)
                put(ventry+25, "B", 1)
                put(ventry+32, "I", vkey)
                put(vpay+20, "I", ihash)
            # Snapshot store with 1 pre-existing CStoredVehicle (id=499) for Jason's prior active PV
            snap_arr, old_snap = alloc(64 * 8), alloc(224)
            put(old_snap+16, "I", 499)
            pointer(snap_arr, old_snap)
            put(root("ADDR_VEH_SNAPSHOT_STORE"), "II", 64, 1)
            pointer(root("ADDR_VEH_SNAPSHOT_STORE")+8, snap_arr)
            # Vehicle registration components for CAR (index 2 -> elem 1) & CAR+1 (index 3 -> elem 2)
            reg_mod = alloc(2 * 1024)
            reg_core = alloc(2 * 1700)
            reg_persist = alloc(2 * 64)
            reg_comp33 = alloc(2 * 4208)
            pointer(reg_comp33+8, car)
            pointer(reg_comp33+4208+8, ap_lead_ent)
            # CAR mods: [0] non-tracker mod, [1] stolen INTEGRATED_TRACKER (0x3A402C7E in slot 0x8C570222)
            mod_arr1, mod_arr2 = alloc(8 * 8), alloc(8 * 8)
            m0, mi0, m1, mi1 = alloc(64), alloc(32), alloc(64), alloc(32)
            put(mi0+12, "I", 0x11111111)
            pointer(m0+16, mi0)
            put(m0+32, "I", 0x22222222)
            put(mi1+12, "I", 0x8C570222)
            pointer(m1+16, mi1)
            put(m1+32, "I", 0x3A402C7E)
            pointer(mod_arr1, m0)
            pointer(mod_arr1+8, m1)
            put(reg_mod+736, "I", 0x11223344)
            put(reg_mod+772, "I", 2)
            pointer(reg_mod+776, mod_arr1)
            put(reg_mod+1024+736, "I", 0x22334455)
            put(reg_mod+1024+772, "I", 0)
            pointer(reg_mod+1024+776, mod_arr2)
            sh_idx, sh_cnt = components(2, 2, {
                21:(dmg, 0x900), 63:(seats, 0x200), 41:(model_component, 512),
                46:motion(car, collider+208), 23:(car_proof, 32), 33:(reg_comp33, 4208)})
            c33_slot = buf[root("g_EntityTypeComponents") + 2*0x238 + 56 + 33]
            put(sh_idx + 2*(3*sh_cnt + c33_slot), "H", 2)
            vh_idx, vh_cnt = components(2, 2, {
                23:(handling, 192), 18:(engine, 256), 15:(doors, 1376),
                12:(vctrl, 352), 44:(vtask, 192),
                30:(reg_mod, 1024), 13:(reg_core, 1700), 38:(reg_persist, 64)}, True)
            for k in (30, 13, 38):
                put(vh_idx + 2*(3*vh_cnt + k), "H", 2)
            # Pre-existing active PV for Jason (0x072B3FF4) under shared_root (real 136 B inline CVehicleInventoryItem)
            old_pv, old_pv_meta = alloc(136), alloc(16)
            pointer(old_pv, root("vehItemVtable"))
            buf[old_pv+32:old_pv+48] = bytes([0xde,0xad,0xbe,0xef,1,2,3,4,0x11,0x22,0x33,0x44,0x55,0x66,0x77,0x88])
            pointer(old_pv+48, shared_root)
            pointer(old_pv+56, old_pv_meta)
            put(old_pv_meta+8, "I", 0xCC998877)
            put(old_pv+64, "I", 0xE4DF46D5)
            pointer(old_pv+72, root("vehUserDataVtable"))
            put(old_pv+72+12, "III", 1, 0x072B3FF4, 9001)
            put(old_pv+72+32, "II", 499, 0x800)
            put(old_pv+72+56, "B", 1)
            old_n = struct.unpack_from("<H", buf, shared_root+16)[0]
            old_arr = struct.unpack_from("<Q", buf, shared_root+8)[0] - base
            new_arr = alloc((old_n + 1) * 8)
            buf[new_arr:new_arr + old_n*8] = buf[old_arr:old_arr + old_n*8]
            pointer(new_arr + old_n*8, old_pv)
            pointer(shared_root+8, new_arr)
            put(shared_root+16, "HH", old_n + 1, old_n + 1)
        elif line.strip() == "reg-pv-blocked":
            put(reg_core+1664, "I", 1)
        elif line.strip() == "reg-pv-unblocked":
            put(reg_core+1664, "I", 0)
        elif line.strip() == "reg-car2-blocked":
            put(reg_core+1700+1664, "I", 1)
        elif line.strip() == "reg-bad-var":
            put(reg_mod+736, "I", 0x99999999)
        elif line.strip() == "reg-good-var":
            put(reg_mod+736, "I", 0x11223344)
        elif line.strip() == "rel-null":
            put(root("g_pPlayerState"), "Q", 0)
        elif line.strip() == "rel-setup":
            ps = alloc(0x1B8)
            rel_tun = alloc(256)
            rel_grp = alloc(5904)
            buf[rel_grp:rel_grp+16] = b"\x80" * 16
            # Slot 2: Jason (key = 0x257E5BAC, charHash = 0x257E5BAC, local player kind=1)
            buf[rel_grp+2] = 0x2c
            s_jason = rel_grp + 16 + 2 * 368
            put(s_jason, "I", 0x257E5BAC)
            r_jason = s_jason + 8
            put(r_jason, "IIII", PED, 0x257E5BAC, 1, 101)
            put(r_jason+320, "ifiBBB", 1, 12.5, 0, 0, 0, 0)
            put(r_jason+340, "B", 0)
            # Slot 5: Lucia (intentionally key = 0xD058819F != charHash = 0x2FE5AF54 to verify live key discovery)
            buf[rel_grp+5] = 0x54
            s_lucia = rel_grp + 16 + 5 * 368
            put(s_lucia, "I", 0xD058819F)
            r_lucia = s_lucia + 8
            put(r_lucia, "IIII", 0x1FFFF, 0x2FE5AF54, 0, 102)
            put(r_lucia+320, "ifiBBB", 2, -35.0, 3, 1, 0, 0)
            put(r_lucia+340, "B", 1)
            put(ps+0x138, "I", 101)
            pointer(ps+0x140, rel_tun)
            put(ps+0x148, "II", 1, 2)
            pointer(ps+0x150, rel_grp)
            put(ps+0x178, "IiiiiiBB", 0, 36, 0, 0, 100, 0, 0, 0)
            put(ps+0x194, "i", 1)
            pointer(root("g_pPlayerState"), ps)
        elif line.strip() == "buckme-setup":
            # Give existing checking account a real non-null 16-byte GUID
            buf[account+32:account+48] = bytes([0xba,0x01,1,2,3,4,5,6,7,8,9,10,11,12,13,14])
            checking_slot = dict(bank["accounts"])[child]
            savings_slot = 0xAABBCC01
            frozen_acct_key = bank["accounts"][1][0]
            frozen_cash_slot = bank["accounts"][1][1]
            # Create BANK_SAVINGS (empty $0), frozen checking (with funded tier), and pending payments
            sav_cont = cash_node(0x3CC125DE, 0x11223301)
            pointer(sav_cont+48, shared_root)
            buf[sav_cont+32:sav_cont+48] = bytes([0xba,0x02,1,2,3,4,5,6,7,8,9,10,11,12,13,14])
            frz_cont = cash_node(0xB26AD4A1, 0x11223302)
            pointer(frz_cont+48, shared_root)
            buf[frz_cont+32:frz_cont+48] = bytes([0xba,0x03,1,2,3,4,5,6,7,8,9,10,11,12,13,14])
            frz_acct = cash_node(frozen_acct_key, account_slot, frz_cont)
            buf[frz_acct+32:frz_acct+48] = bytes([0xba,0x33,1,2,3,4,5,6,7,8,9,10,11,12,13,14])
            frz_stack = cash_node(cash_key, frozen_cash_slot, frz_acct)
            put(frz_stack+24, "Q", 1250)
            pnd_cont = cash_node(0x72151AC3, 0x11223303)
            pointer(pnd_cont+48, shared_root)
            buf[pnd_cont+32:pnd_cont+48] = bytes([0xba,0x04,1,2,3,4,5,6,7,8,9,10,11,12,13,14])
            pnd_stack = cash_node(cash_key, 0x55AA66BB, pnd_cont)
            put(pnd_stack+24, "Q", 750)
            # Append all three BuckMe containers to shared_root's existing children
            cur_n = struct.unpack_from("<H", buf, shared_root+16)[0]
            cur_arr_addr = struct.unpack_from("<Q", buf, shared_root+8)[0]
            bm_arr = alloc((cur_n + 3) * 8)
            buf[bm_arr:bm_arr + cur_n*8] = ctypes.string_at(cur_arr_addr, cur_n * 8)
            pointer(bm_arr + cur_n*8, sav_cont)
            pointer(bm_arr + (cur_n + 1)*8, frz_cont)
            pointer(bm_arr + (cur_n + 2)*8, pnd_cont)
            pointer(shared_root+8, bm_arr)
            put(shared_root+16, "HH", cur_n + 3, cur_n + 3)
            # Populate inventoryCatalogue (0x14ABB75A0) with CURRENCY_CASH limits, paths, and groups
            inv_cat = alloc(256)
            pointer(root("inventoryCatalogue"), inv_cat)
            item_rows, lim_rows = alloc(104), alloc(3 * 16)
            put(item_rows, "I", cash_key)
            pointer(item_rows + 72, lim_rows)
            put(item_rows + 80, "H", 3)
            for idx, (cap_val, sl_val) in enumerate([(5000, checking_slot), (2000000, savings_slot), (50000, 0xD7E2CFCA)]):
                put(lim_rows + idx*16, "QI", cap_val, sl_val)
            pointer(inv_cat + 88, item_rows)
            put(inv_cat + 96, "H", 1)
            path_rows = alloc(2 * 32)
            p0_steps = alloc(3 * 8)
            put(p0_steps, "II", bank["path"][0], 0)
            put(p0_steps + 8, "II", folder_key, folder_slot)
            put(p0_steps + 16, "II", child, checking_slot)
            put(path_rows, "I", 0x11111111)
            pointer(path_rows + 16, p0_steps)
            put(path_rows + 24, "H", 3)
            p1_steps = alloc(2 * 8)
            put(p1_steps, "II", bank["path"][0], 0)
            put(p1_steps + 8, "II", 0x3CC125DE, savings_slot)
            put(path_rows + 32, "I", 0x22222222)
            pointer(path_rows + 32 + 16, p1_steps)
            put(path_rows + 32 + 24, "H", 2)
            pointer(inv_cat + 152, path_rows)
            put(inv_cat + 160, "H", 2)
            grp_rows = alloc(2 * 32)
            g0_keys, g1_keys = alloc(4), alloc(4)
            put(g0_keys, "I", 0x22222222)
            put(g1_keys, "I", 0x11111111)
            # Sorted by u32 group key: 0x3CC9BCDC (savings) < 0x545AA73A (checking)
            put(grp_rows, "I", 0x3CC9BCDC)
            pointer(grp_rows + 16, g0_keys)
            put(grp_rows + 24, "H", 1)
            put(grp_rows + 32, "I", 0x545AA73A)
            pointer(grp_rows + 32 + 16, g1_keys)
            put(grp_rows + 32 + 24, "H", 1)
            pointer(inv_cat + 176, grp_rows)
            put(inv_cat + 184, "H", 2)
        elif line.strip() == "buckme-empty-checking":
            put(folder+16, "H", 0)
            put(account+16, "H", 0)
            put(bank_stack+24, "Q", 0)
        elif line.strip() == "spawn-ownership-setup":
            # Seat player in CAR, activate CAR+1, attach shared component 30 (CGameOwnershipComponent)
            put(transport+16, "I", 32)
            put(car+192, "H", 0x41)
            put(car_word+4, "I", ((CAR >> 22) << 17) | 0x1ffff)
            own_comp = alloc(2 * 384)
            own_hist1, own_hist2 = alloc(48), alloc(48)
            pointer(own_comp+8, car+3)
            put(own_comp+20, "I", 1)
            pointer(own_comp+24, own_hist1)
            put(own_hist1+36, "B", 0x03)
            put(own_comp+224, "I", 0x28)
            pointer(own_comp+384+8, ap_lead_ent+1)
            put(own_comp+384+20, "I", 1)
            pointer(own_comp+384+24, own_hist2)
            put(own_hist2+36, "B", 0x02)
            put(own_comp+384+224, "I", 0x28)
            sh_idx, sh_cnt = components(2, 2, {
                21:(dmg, 0x900), 63:(seats, 0x200), 41:(model_component, 512),
                46:motion(car, collider+208), 23:(car_proof, 32), 33:(reg_comp33, 4208),
                30:(own_comp, 384)})
            c33_slot = buf[root("g_EntityTypeComponents") + 2*0x238 + 56 + 33]
            put(sh_idx + 2*(3*sh_cnt + c33_slot), "H", 2)
            c30_slot = buf[root("g_EntityTypeComponents") + 2*0x238 + 56 + 30]
            put(sh_idx + 2*(3*sh_cnt + c30_slot), "H", 2)
            put(reg_mod+1024+772, "I", 0)
        elif line.strip() == "spawn-ownership-reseed-car2":
            put(own_comp+384+224, "I", 0x28)
            put(own_hist2+36, "B", 0x02)
            put(reg_mod+1024+772, "I", 0)
        elif line.strip() == "mission-null":
            put(root("g_ObjectivesDataProvider"), "Q", 0)
            put(root("g_UIScriptEventMgr"), "Q", 0)
            put(root("g_CMissions"), "Q", 0)
            put(root("g_GameplayMarkerMgr"), "Q", 0)
            put(root("g_GameplayMarkerPool"), "Q", 0)
            put(root("g_ScriptDataContainers"), "I", 0)
            put(root("g_ScriptDataContainers")+8, "Q", 0)
        elif line.strip() == "mission-setup":
            def make_scr_string(text, heap=False):
                raw = text.encode("ascii") + b"\0"
                obj = alloc(96)
                put(obj+8, "I", len(text))
                put(obj+20, "B", 4 if heap else 0)
                if heap:
                    hp_buf = alloc(len(raw))
                    buf[hp_buf:hp_buf+len(raw)] = raw
                    pointer(obj+40, hp_buf)
                else:
                    buf[obj+40:obj+40+len(raw)] = raw
                return obj
            # 1. uiObjectivesDataProvider (1336 B) with 3 breadcrumbs: completed, active, pending
            obj_prov = alloc(1344)
            bc_arr = alloc(3 * 8)
            for bi, st in enumerate([2, 1, 0]):
                bc_item = alloc(56)
                put(bc_item+48, "I", st)
                pointer(bc_arr + bi * 8, bc_item)
            put(obj_prov+28, "I", 3)
            pointer(obj_prov+32, bc_arr)
            ob_txt = b"Drive to the marina getaway car\0"
            tr_txt = b"Get in a fast vehicle\0"
            buf[obj_prov+304:obj_prov+304+len(ob_txt)] = ob_txt
            buf[obj_prov+816:obj_prov+816+len(tr_txt)] = tr_txt
            put(obj_prov+1328, "iBB", 5000, 1, 1)
            pointer(root("g_ObjectivesDataProvider"), obj_prov)
            # 2. g_ScriptDataContainers SwissTable + QuitInstancedMission scrObj (inline & heap scrStrings)
            sdc_grp = alloc(400)
            buf[sdc_grp:sdc_grp+16] = b"\x80" * 16
            buf[sdc_grp+3] = 0x20
            sdc_wrap = alloc(1240)
            q_obj = alloc(128)
            put(q_obj+24, "BBB", 1, 1, 1)
            pointer(q_obj+32, make_scr_string("Quit Mission", False))
            put(q_obj+40, "B", 1)
            pointer(q_obj+48, make_scr_string("Skip Stage", True))
            put(q_obj+56, "B", 1)
            pointer(q_obj+64, make_scr_string("Restart Stage", False))
            put(q_obj+72, "B", 1)
            pointer(q_obj+80, make_scr_string("Restart Mission", False))
            pointer(q_obj+88, make_scr_string("INT_PROLO", False))
            pointer(q_obj+96, make_scr_string("Chapter 1: Prologue", True))
            put(sdc_wrap+1216, "I", 0x77001)
            pointer(sdc_wrap+1224, q_obj)  # test-only pointer read by testMissionInit({discoverQuitObj:true})
            put(sdc_grp + 16 + 3 * 24, "I", 0xA8CAC2A0)
            pointer(sdc_grp + 16 + 3 * 24 + 8, sdc_wrap)
            put(root("g_ScriptDataContainers"), "I", 1)
            pointer(root("g_ScriptDataContainers")+8, sdc_grp)
            # 3. UIScriptEventMgr with PAUSE_MENU (slot 1) and Feed (slot 4) active; PROGRESS_MENU initially absent
            ui_mgr, ui_grp = alloc(128), alloc(208)
            buf[ui_grp:ui_grp+16] = b"\x80" * 16
            buf[ui_grp+1] = 0x11
            put(ui_grp + 16 + 1 * 12, "III", 0x01C46AD2, 0x1001, 41)
            buf[ui_grp+4] = 0x44
            put(ui_grp + 16 + 4 * 12, "III", 0x6BAD79F2, 0x1004, 42)
            put(ui_mgr+56, "I", 1)
            pointer(ui_mgr+64, ui_grp)
            pointer(root("g_UIScriptEventMgr"), ui_mgr)
            # 4. Live CMissions table with first 3 Story Mode missions
            cm_mgr, cm_arr = alloc(64), alloc(3 * 8)
            for ci, entry in enumerate(p["commands"]["mission"]["catalogue"][:3]):
                uidx, _mid, mhash, _ch, _dkey, dhash, _tex = entry
                cmo = alloc(32)
                put(cmo+8, "III", uidx, mhash, dhash)
                put(cmo+24, "I", 0x77770000 + ci)
                pointer(cm_arr + ci * 8, cmo)
            pointer(cm_mgr+32, cm_arr)
            put(cm_mgr+40, "H", 3)
            pointer(root("g_CMissions"), cm_mgr)
            # 5. GameplayMarkerMgr (3D marker id=501 at (210, 320, 15) + blip-alpha link for blip id=257)
            mk_mgr, mk_grp, mk_obj, mk_content = alloc(72), alloc(272), alloc(80), alloc(352)
            buf[mk_grp:mk_grp+16] = b"\x80" * 16
            buf[mk_grp+2] = 0x15
            put(mk_grp + 16 + 2 * 16, "I", 501)
            pointer(mk_grp + 16 + 2 * 16 + 8, mk_obj)
            pointer(mk_obj+64, mk_content)
            pointer(mk_content, root("WM_VT_MARKER_CONTENT"))
            put(mk_content+8, "If", 0x33402F32, 0.85)
            put(mk_content+16, "ffff", 210.0, 320.0, 15.0, 1.0)
            put(mk_content+16+0x30, "ffff", 1.5, 1.5, 2.0, 1.0)
            put(mk_content+16+0x50, "II", 0xEC0349DD, 0x22334455)
            mk_buckets, mk_bnode = alloc(8 * 8), alloc(16)
            put(mk_bnode, "If", 257, 0.9)
            pointer(mk_bnode+8, 0)
            put(mk_bnode+8, "Q", 0)
            pointer(mk_buckets + (257 % 8) * 8, mk_bnode)
            put(mk_mgr, "I", 1)
            pointer(mk_mgr+8, mk_grp)
            pointer(mk_mgr+48, mk_buckets)
            put(mk_mgr+56, "I", 8)
            pointer(root("g_GameplayMarkerMgr"), mk_mgr)
            # 6. g_fwuiBlipPool_maybe expanded to 4 blips covering ALL 3 source vtables + styles + names
            # Place CAR at (140, 80, 11) (sector (4, 2) + local (12, 16, 11)) for entity blip decoding!
            put(car+0x70, "fffhh", 12.0, 16.0, 11.0, 4, 2)
            mbp, mblips, mwords = alloc(56), alloc(4 * 336), alloc(4 * 4)
            pointer(root("g_fwuiBlipPool_maybe"), mbp)
            pointer(mbp, mblips)
            put(mbp+8, "II", 336, 4)
            pointer(mbp+40, mwords)
            put(mbp+48, "I", 0x1ffff)
            style_map = {name: h for h, name in p["commands"]["mission"]["blipStyles"]}
            # Blip 0 (id=1): coord waypoint
            b0, s0 = mblips + 0 * 336, alloc(32)
            put(mwords+0, "I", 0x1ffff)
            put(b0+0x88, "I", style_map["BLIP_STYLE_WAYPOINT"])
            pointer(b0+0xb0, s0)
            pointer(b0+192, cstr("Custom Waypoint"))
            put(b0+0x11b, "B", 3)
            put(b0+0x140, "II", 1, 0)
            pointer(s0, root("WM_VT_BLIPSRC_COORD"))
            put(s0+8, "h", 90)
            put(s0+16, "fff", 10.0, -40.0, 5.0)
            # Blip 1 (id=257): coord objective blip with CText hash 0x11112222 + markerAlpha 0.9
            b1, s1 = mblips + 1 * 336, alloc(32)
            put(mwords+4, "I", 0x1ffff)
            put(b1+0x88, "I", style_map["BLIP_STYLE_OBJECTIVE"])
            pointer(b1+0xb0, s1)
            put(b1+200, "I", 0x11112222)
            put(b1+0x11b, "B", 10)
            put(b1+0x140, "II", (1 << 8) | 1, 1)
            pointer(s1, root("WM_VT_BLIPSRC_COORD"))
            put(s1+8, "h", 180)
            put(s1+16, "fff", 210.0, 320.0, 15.0)
            # Blip 2 (id=513): entity (objref) blip pointing at CAR with story-mission style stack
            b2, s2, s2_stack = mblips + 2 * 336, alloc(48), alloc(8)
            put(mwords+8, "I", 0x1ffff)
            put(b2+0x40, "II", 2, 1)
            pointer(b2+0x48, s2_stack)
            put(s2_stack, "I", style_map["BLIP_STYLE_PICKER_MISSION_STORY"])
            put(b2+0x88, "I", style_map["BLIP_STYLE_PERSONAL_VEHICLE"])
            pointer(b2+0xb0, s2)
            pointer(b2+192, cstr("Getaway Car"))
            put(b2+0x11b, "B", 7)
            put(b2+0x140, "II", (2 << 8) | 1, 2)
            pointer(s2, root("WM_VT_BLIPSRC_OBJREF"))
            pointer(s2+32, car)
            # Blip 3 (id=769): area/radius blip with side-mission style + CText hash 0x33334444
            b3, s3 = mblips + 3 * 336, alloc(80)
            put(mwords+12, "I", 0x1ffff)
            put(b3+0x88, "I", style_map["BLIP_STYLE_SAFEHOUSE_MISSION_SIDE"])
            pointer(b3+0xb0, s3)
            put(b3+200, "I", 0x33334444)
            put(b3+0x11b, "B", 5)
            put(b3+0x140, "II", (3 << 8) | 1, 3)
            pointer(s3, root("WM_VT_BLIPSRC_AREA"))
            put(s3+32, "ffff", 500.0, -100.0, 12.0, 1.0)
            put(s3+48, "f", 45.0)
            put(s3+64, "HB", 360, 1)
            # Link waypoint slot 0 to Blip 0
            pointer(root("g_WaypointMgr_maybe")+8, b0)
            put(root("g_WaypointMgr_maybe")+20, "ff", 10.0, -40.0)
            put(root("g_WaypointMgr_maybe")+46, "B", 1)
            # 7. Clear stale waypoint GPS slot 0 and populate Mission GPS slot 1 in g_GpsMgr
            put(gps_slots+194960, "BB", 0, 0)
            ms_gps = gps_slots + 195472
            put(ms_gps+16, "i", 3)
            put(ms_gps+194960, "BB", 2, 1)
            put(ms_gps+194976, "ffff", 210.0, 320.0, 15.0, 0.0)
            put(ms_gps+195088, "I", 2)
            put(ms_gps+195144, "I", 1)
            put(ms_gps+195192, "f", 420.5)
            # 8. Active Story Mode mission threads in sm_Threads
            thr_arr = alloc(3 * 8)
            for ti, (tid, shash) in enumerate([(101, 0x17ca1d94), (102, 0xbab1b2fb), (103, 0xb5ddd565)]):
                tobj = alloc(1400)
                put(tobj+696, "I", shash)
                put(tobj+836, "B", 1)
                put(tobj+840, "I", tid)
                put(tobj+925, "B", 0)
                pointer(thr_arr + ti * 8, tobj)
            pointer(root("threads"), thr_arr)
            put(root("threadCount"), "H", 3)
        elif line.strip() == "mission-clear-targets":
            put(mk_mgr, "I", 0)
            put(ms_gps+194961, "B", 0)
            for wi in (1, 2, 3):
                put(mwords + wi * 4, "I", 0)
        elif line.strip() == "repair-setup":
            # Seat player in CAR, populate engine owner/health/fuel tanks, graphics wash component (slot 22), and wrecked flags.
            put(transport+16, "I", 32)
            pointer(engine+8, car+2)
            rep_tanks = alloc(2 * 20)
            put(rep_tanks+0, "ff", 65.0, 12.5)
            put(rep_tanks+17, "B", 0)
            put(rep_tanks+20, "ff", 20.0, 0.0)
            put(rep_tanks+37, "B", 0)
            put(engine+196, "I", 2)
            pointer(engine+200, rep_tanks)
            put(simulation+216, "ff", 1000.0, 125.0)
            put(simulation+237, "B", 1)
            rep_gfx = alloc(224)
            pointer(rep_gfx+8, car+3)
            put(rep_gfx+63, "BBBB", 1, 1, 1, 1)
            put(rep_gfx+164, "f", 0.85)
            put(rep_gfx+172, "f", 0.60)
            put(rep_gfx+176, "f", 0.75)
            put(rep_gfx+180, "f", 0.50)
            put(rep_gfx+184, "f", 0.90)
            put(rep_gfx+188, "f", 0.40)
            put(dmg+16, "B", 0x01)
            put(dmg+112, "f", 1.0)
            put(dmg+616, "I", 0)
            put(car+236, "B", 0x80)
            put(ap_lead_ent+236, "B", 0x80)
            vh_idx, vh_cnt = components(2, 2, {
                23:(handling, 192), 18:(engine, 256), 15:(doors, 1376),
                12:(vctrl, 352), 44:(vtask, 192),
                30:(reg_mod, 1024), 13:(reg_core, 1700), 38:(reg_persist, 64),
                22:(rep_gfx, 224)}, True)
            for k in (30, 13, 38):
                put(vh_idx + 2*(3*vh_cnt + k), "H", 2)
        elif line.strip() == "repair-damage-car":
            put(dmg+16, "B", 0x01)
            put(dmg+112, "f", 0.65)
            put(car+236, "B", 0x80)
            put(simulation+220, "f", 250.0)
            put(simulation+237, "B", 1)
            put(rep_tanks+4, "f", 10.0)
            put(rep_tanks+24, "f", 5.0)
            put(rep_gfx+63, "BBBB", 1, 1, 1, 1)
            put(rep_gfx+164, "f", 0.90)
            put(rep_gfx+172, "f", 0.70)
            put(rep_gfx+176, "f", 0.50)
            put(rep_gfx+180, "f", 0.40)
            put(rep_gfx+184, "f", 0.80)
            put(rep_gfx+188, "f", 0.60)
        elif line.strip() == "repair-onfoot":
            put(transport+16, "I", 0)
        elif line.strip() == "repair-invehicle":
            put(transport+16, "I", 32)
        print("done", flush=True)


def check(child):
    import frida
    base = child.stdout.readline().strip()
    assert base and int(base, 16) != build.image()["preferred"]
    session = frida.attach(child.pid)
    messages, arrived = [], threading.Event()
    try:
        source = (HERE/"scarlett.js").read_text()
        runtime = os.getenv("JS_RUNTIME", "qjs")
        agent = session.create_script(source, runtime=runtime)
        def message(m, data):
            messages.append(m)
            arrived.set()
        agent.on("message", message)
        agent.load()
        rpc = agent.exports_sync
        assert rpc.status()["verified"] == bool(os.getenv("FILE_MAPPING")), rpc.status()
        assert rpc.bind(base)["variant"] == ("skip-startup" if os.getenv("SKIP_STARTUP") else "canonical")
        assert rpc.app()["name"] == "CAPP_RUNGAME"
        assert rpc.hash("INPUT_MOVE_LR") == rpc.hash("input_move_lr")
        assert rpc.hash("rage::fwArchetypeDef", "parser") == 0x6cf9ab52
        assert rpc.split_handle(PED) == {"index":1, "type":3, "generation":900}
        assert rpc.layout("fwEntity")["fields"]["handle"][0] == 156
        assert rpc.search("findings", "K-014b")["items"]
        assert rpc.search("natives", "ActivateContext")["items"]
        assert rpc.reflected_type("rage::fwArchetypeDef")[0]["fields"]["total"] == 25
        for key in rpc.help()["catalogues"]:
            assert rpc.search(key, "", 1)["items"], key
        for part in rpc.help()["snapshots"]:
            sample = rpc.snapshot([part])
            assert sample["startFrame"] == 42 and not sample["crossedFrame"], part
        assert rpc.pools()[0]["ready"] and len(rpc.pools()) == 2
        player = rpc.player()
        assert player["knownVtable"] and rpc.class_info("CPed")["vtables"][0]["address"] == player["vtable"]
        assert len(rpc.class_info("CVehicle")["vtables"]) == 4
        assert rpc.find_by_exact_class_name("CPed")["items"][0]["handle"] == PED
        assert player["position"] == {"x":-63, "y":34, "z":3}, player
        assert player["model"]["key"] == "0xfedcba9876543210"
        assert player["health"]["current"] == 98 and player["health"]["max"] == 120
        assert player["stamina"]["current"] == 27 and player["wanted"]["level"] == 2
        assert player["vehicle"] == CAR and rpc.find_entity_by_id(PED) == player
        assert rpc.find_entity_by_id(PED ^ (1 << 22)) is None
        assert rpc.find_entity_by_id(0xffffffff) is None
        assert rpc.vehicle()["health"]["current"] == 750
        assert rpc.vehicle()["vehicleClass"] == "CAR"
        assert rpc.vehicle()["modelName"] == "testcar"
        assert abs(rpc.vehicle()["engine"]["engines"][0]["rpm"] - 954.93) < 0.01
        assert rpc.vehicle()["motion"]["speedKph"] == 18
        assert rpc.vehicle()["seats"]["occupants"] == [{"seat":0, "handle":PED}]
        assert rpc.handling()[0]["values"]["fMass"] == 1550
        assert rpc.relationships(CAR)["edges"][0]["handle"] == PED
        assert rpc.body(0x30001)["userEntity"] == rpc.vehicle()["address"]
        assert rpc.body(0x20001) is None
        assert abs(rpc.physics()["gravity"]["z"]+9.8) < 0.001
        assert rpc.project({"x":-63, "y":66, "z":3})["x"] == 960
        assert rpc.project({"x":-63, "y":0, "z":3}) is None
        assert rpc.waypoint()["set"]
        assert rpc.routes(0)["points"] == [{"x":4, "y":5, "z":6}]
        assert rpc.events()["items"][0]["typeHash"] == 0xabcdef
        assert len(rpc.timers()["timers"]) == 9
        assert rpc.action("MOVE_LR")["values"][0]["value"] == -0.5
        assert rpc.list_players()["items"][0]["handle"] == PED
        assert rpc.find_by_class_name("vehicle")["items"][0]["handle"] == CAR
        assert rpc.list_entities({"types":["vehicle"], "model":"testcar"})["items"][0]["handle"] == CAR
        assert rpc.list_entities_in_range(30)["items"] == [rpc.list_entities_in_range(0)["items"][0]]
        options, handles = {"limit":1, "budget":1}, []
        for _ in range(TRAFFIC + 20):
            page = rpc.list_entities(options)
            handles.extend(e["handle"] for e in page["items"])
            if not page["next"]:
                break
            options["cursor"] = page["next"]
        assert handles == [PED, CAR] and page["next"] is None
        assert len(rpc.components(PED)) == 7
        assert rpc.get_entity_component_data(PED, "ped", "Stamina", "CPedStaminaComponent",
                                            ["pool"])["data"]["pool"]["cur"] == 27
        assert rpc.resolve_component_name_to_id("shared", "Damage") == 21
        assert rpc.shard(0)["items"][0]["loaded"] and rpc.asset(1)["index"] == 503
        assert rpc.asset(4) is None
        assert rpc.models()["items"] == [player["model"]]
        assert rpc.model(1)["key"] == player["model"]["key"] and rpc.model(2) is None
        assert rpc.maps()["items"][0]["loaded"]
        assert rpc.map_data(1)["dependencies"] == [8] and rpc.map_data(1)["mapTypes"] == [9]
        assert rpc.map_definitions(1)["items"][0]["archetypeKey"] == player["model"]["key"]
        assert rpc.stats()["items"][0]["key"]["context"] == 56
        assert rpc.blips()["items"][0]["position"]["y"] == -40
        assert rpc.threads()["total"] == 0 and rpc.garages()["items"] == []
        assert rpc.descriptor("Missing") is None
        def rejects(fn):
            try:
                fn()
            except frida.core.RPCException:
                return
            raise AssertionError("invalid input accepted")
        rejects(lambda: rpc.action(857))
        rejects(rpc.start_frames)  # intentionally non-executable mapping
        rejects(lambda: rpc.teleport(1, 2, 3))
        rejects(lambda: rpc.blow_up_vehicle(CAR))
        rejects(lambda: rpc.set_next_cash_pickup(100))
        rejects(lambda: rpc.list_entities({"limit":-1}))
        rejects(lambda: rpc.get_entity_component_data(PED, "ped", 51, "phLevel"))
        rejects(lambda: rpc.bind(hex(int(base, 16)+1)))
        assert rpc.status()["verified"]
        def change(state):
            child.stdin.write(state+"\n")
            child.stdin.flush()
            assert child.stdout.readline().strip() == "done"

        # A separate script substitutes a timer and known test callbacks only.
        harness = (HERE/"commands.fixture.js").read_text()
        sim = session.create_script("(() => {\n"+harness+"\n"+source+"\n})();", runtime=runtime)
        sim.on("message", message)
        sim.load()
        cmd = sim.exports_sync
        assert cmd.bind(base)["verified"]
        all_models = cmd.list_vehicle_models()["items"]
        assert [(m["name"], m["vehicleType"], m["ready"]) for m in all_models] == [
            ("speeder", "BOAT", True), (None, None, False), (None, "HELI", True), ("testcar", "CAR", True)
        ], all_models
        assert cmd.list_vehicle_models("fedc")["items"][0] == {
            "slot":3, "name":"testcar", "key":"0xfedcba9876543210",
            "vehicleType":"CAR", "vehicleKind":0, "ready":True
        }
        assert cmd.list_vehicle_models("TESTCAR")["items"][0]["key"] == "0xfedcba9876543210"
        assert [m["name"] for m in cmd.list_vehicle_models("boat")["items"]] == ["speeder"]
        assert [m["key"] for m in cmd.list_vehicle_models("heli")["items"]] == ["0x3"]
        rejects(lambda: cmd.spawn_vehicle("0xdead"))
        rejects(lambda: cmd.spawn_vehicle("0x2"))
        rejects(lambda: cmd.spawn_vehicle("nosuchcar"))
        rejects(lambda: cmd.spawn_vehicle("0xfedcba9876543210", dict(x=1,y=2,z=3)))
        assert cmd.test_gameplay() == ["gameModel", "gameModelHold", "gameModelHeld", "gameSpawnInit",
            "gameSpawnQueue", [42,16,1,2,3,True,True], "gameSpawnCleanup", "gameSpawnRelease",
            "gameModelDrop"], cmd.test_gameplay()
        cmd.test_spawn()
        spawned = cmd.spawn_vehicle("0xfedcba9876543210", cmd.nearby_vehicles()["items"][0]["position"])
        assert spawned["request"] == 123 and spawned["observed"] and spawned["handle"] == CAR+1 and spawned["name"] == "testcar"
        change("remove-spawn")
        cmd.test_spawn()
        spawned_by_name = cmd.spawn_vehicle("TESTCAR", cmd.nearby_vehicles()["items"][0]["position"])
        assert spawned_by_name["request"] == 123 and spawned_by_name["observed"] and spawned_by_name["handle"] == CAR+1 and spawned_by_name["name"] == "testcar"
        change("remove-spawn")
        assert cmd.open_vehicle_doors()["requested"] == [12]
        assert cmd.close_vehicle_doors(CAR)["requested"] == [12]
        assert cmd.wanted()["level"] == 2
        rejects(lambda: cmd.set_wanted_level(7))
        assert cmd.never_wanted()["verified"] and cmd.wanted()["lock"] == 0
        assert cmd.lock_wanted_level(4)["level"] == 4
        assert cmd.set_wanted_level(2)["lock"] is None
        assert cmd.doors_always_open()["enabled"]
        assert not cmd.doors_always_open(False)["enabled"]
        rejects(lambda: cmd.open_door(CAR))
        assert cmd.open_all_doors()["total"] == 0
        change("door")
        door = cmd.list_doors()["items"][0]
        assert door["ready"] and not door["targetOpen"]
        assert cmd.open_all_doors()["accepted"] == 1
        assert cmd.close_door(door["handle"])["targetAccepted"]
        change("no-door")
        assert len(cmd.list_saves()["items"]) == 16
        rejects(lambda: cmd.save_game(15))
        rejects(lambda: cmd.save_game(0))
        cmd.test_menu(False)
        assert cmd.quick_save()["quickRecorded"]
        cmd.test_menu(True)
        assert cmd.quick_load()["slot"] == 0
        cmd.test_menu(False)
        rejects(lambda: cmd.save_game(0))
        assert cmd.save_game(0, {"overwrite":True})["refreshed"]
        cmd.test_menu(True)
        rejects(lambda: cmd.quick_load())
        assert cmd.load_game(0)["submitted"]
        assert cmd.nearby_vehicles()["items"][0]["vehicleClass"] == "CAR"
        assert not cmd.nearby_vehicles(200, {"boatsOnly":True})["items"]
        change("pause")
        rejects(lambda: cmd.teleport(1, 2, 3))
        rejects(lambda: cmd.set_next_cash_pickup(100))
        rejects(lambda: cmd.set_money(500))
        change("resume")
        balance = cmd.money()
        assert balance["canSet"] == dict(shared=True, pickup=False) and balance["total"] == 2480, balance
        assert balance["groups"] == dict(shared=2480, pickup=0, other=0)
        rejects(lambda: cmd.set_money(500))
        rejects(lambda: cmd.set_money(500, "shared", 2479))
        rejects(lambda: cmd.set_money(500, "unknown"))
        for invalid in [0, -1, 3.5, 2**31]:
            rejects(lambda: cmd.set_money(invalid))
        assert cmd.money() == balance
        changed = cmd.set_money(50000, "shared", 2480)
        assert changed["written"] and changed["verified"] and changed["total"] == 50000, changed
        assert not cmd.set_money(50000, "shared")["written"]
        change("splitcash")
        assert cmd.money()["total"] == 50123 and cmd.money()["canSet"]["pickup"]
        assert cmd.set_money(444)["groups"] == dict(shared=50000, pickup=444, other=0)
        change("badcash")
        rejects(lambda: cmd.set_money(444))
        change("goodcash")
        change("singlecash")
        assert cmd.money()["total"] == 50000
        assert cmd.set_money(2480, "shared")["verified"]
        for invalid in [0, -1, 1.5, 100001]:
            rejects(lambda: cmd.add_cash(invalid))
        assert cmd.test_cash_mode(1) == 0
        assert not cmd.add_cash(100)["submitted"]
        assert cmd.test_cash_mode(2) == 1
        unchanged = cmd.add_cash(100)
        assert unchanged["submitted"] and not unchanged["verified"] and unchanged["framesWaited"] == 12
        assert cmd.test_cash_mode(0) == 2
        reward = cmd.add_cash(100)
        assert reward["verified"] and reward["transaction"] == 42 and reward["framesWaited"] == 1, reward
        assert reward["after"] == dict(shared=2480, pickup=100, other=0)
        assert cmd.test_cash_mode(0) == 3
        assert not cmd.bank_status()["hasAccount"]
        shop = build.profile()["commands"]["shop"]
        def bank_query():
            return cmd.test_shop("shopScript2", shop["bankKey"], shop["bankReturn"])
        cmd.shop_unlocks(True)
        assert bank_query() == 0
        cmd.shop_unlocks(False)
        rejects(lambda: cmd.add_bank_cash(5000))
        change("badbank")
        rejects(cmd.open_bank_account)
        change("goodbank")
        assert cmd.test_cash_mode(1) == 3
        assert not cmd.open_bank_account()["submitted"]
        assert cmd.test_cash_mode(2) == 4
        delayed = cmd.open_bank_account()
        assert delayed["submitted"] and not delayed["verified"] and delayed["framesWaited"] == 12
        assert cmd.test_cash_mode(0) == 5
        opened = cmd.open_bank_account()
        assert opened["verified"] and opened["after"]["hasAccount"] and opened["after"]["balance"] == 0
        assert cmd.open_bank_account()["alreadyOpen"]
        change("badscale")
        rejects(lambda: cmd.add_bank_cash(5000))
        change("goodscale")
        for invalid in [0, -1, 1.5, 100001]:
            rejects(lambda: cmd.add_bank_cash(invalid))
        assert cmd.test_cash_mode(0) == 6
        credited = cmd.add_bank_cash(5000)
        assert credited["verified"] and credited["after"]["balance"] == 5000, credited
        assert cmd.bank_status()["groups"] == dict(shared=2480, pickup=100, other=5000)
        rejects(lambda: cmd.set_bank_cash(91080, 4900))
        rejects(lambda: cmd.set_bank_cash(91080))
        assert cmd.set_bank_cash(91080, 5000)["verified"]
        assert cmd.bank_status()["groups"] == dict(shared=2480, pickup=100, other=91080)
        assert not cmd.set_bank_cash(91080, 91080)["written"]
        assert cmd.test_cash_mode(0) == 7
        command_data = build.profile()["commands"]
        caller = command_data["shop"]["returns"][0]
        assert cmd.shop_unlocks() == {"enabled":False}
        assert cmd.shop_item(1) == dict(key="0x1", flags=0, eligible=True, cashPrice=75)
        assert cmd.shop_item(0x80000001)["eligible"]
        for key in [2, 4, 5, 10]:
            assert not cmd.shop_item(key)["eligible"]
            rejects(lambda: cmd.shop_unlocks(True, [key]))
        rejects(lambda: cmd.shop_unlocks(True, []))
        change("loadshop")
        rejects(lambda: cmd.shop_unlocks(True))
        change("readyshop")
        assert cmd.test_shop_fail("shopRow4") == 0
        rejects(lambda: cmd.shop_unlocks(True))
        assert cmd.test_shop_fail("") == 0
        assert cmd.test_shop("shopScript8", 1, 0) == 0
        assert cmd.shop_unlocks(True)["enabled"]
        assert cmd.test_shop_fail("") == 8
        for name in command_data["shop"]["hooks"]:
            assert cmd.test_shop(name, 1, caller) == 1, name
            for key in [2, 4, 5, 10]:
                assert cmd.test_shop(name, key, caller) == 0
        assert cmd.test_shop("shopScript8", 15, 0) == 1
        assert cmd.test_shop("shopTransaction", 1, caller+1) == 0
        assert cmd.test_shop("shopTransaction", 1, caller, 2) == 0
        assert cmd.test_shop("shopRow2", 1, 0, 2, True) == 0
        status = cmd.shop_unlocks()
        assert status["overrides"] == 6 and status["errors"] == 0, status
        assert status["bySource"] == {"row":2, "script":3, "purchase":1}
        assert status["byMask"] == {"2":2, "4":2, "8":2}
        assert cmd.test_shop("shopScript2", shop["bankKey"], caller) == 0
        assert bank_query() == 1
        _, created, group = command_data["cash"]["bank"]["create"]
        last = shop["accounts"][-1]
        assert cmd.test_account(group, last, caller) == last
        assert cmd.test_account(group, last, shop["accountReturn"]) == created
        key = command_data["cash"]["key"]
        slot = dict(command_data["cash"]["bank"]["accounts"])[created]
        assert cmd.test_capacity(key, slot, 5000) == 0x7fffffff
        assert cmd.test_capacity(key ^ 1, slot, 5000) == 5000
        assert cmd.test_capacity(key, slot ^ 1, 5000) == 5000
        assert cmd.test_capacity(key, slot, 15000) == 15000
        assert cmd.shop_unlocks()["bank"] == {"checks":1, "overrides":1, "redirects":1, "found":1, "capacityOverrides":1}
        assert cmd.shop_item(1)["flags"] == 0
        assert cmd.shop_unlocks(True, [0x80000001])["items"] == ["0x80000001"]
        assert bank_query() == 0
        assert cmd.test_account(group, last, shop["accountReturn"]) == last
        assert cmd.test_capacity(key, slot, 5000) == 5000
        assert cmd.test_shop("shopScript8", 1, 0) == 0
        assert cmd.test_shop("shopScript8", 0x80000001, 0) == 1
        assert cmd.shop_unlocks(False) == {"enabled":False}
        assert cmd.test_capacity(key, slot, 5000) == 5000
        assert cmd.test_shop("shopScript8", 0x80000001, 0) == 0
        assert cmd.test_shop_fail("") == 0
        cash = command_data["cash"]["item"]
        assert cmd.cash_pickup_status() == {"state":"idle"}
        for invalid in [0, -1, 1.5, 100001]:
            rejects(lambda: cmd.set_next_cash_pickup(invalid))
        for source in ["fixed", "loot"]:
            armed = cmd.set_next_cash_pickup(1000)
            assert armed == {"state":"armed", "amount":1000, "handle":PED}
            rejects(lambda: cmd.set_next_cash_pickup(500))
            for mismatch in ["recipient", "stack", "caller"]:
                assert cmd.test_reward(source, cash, 5, mismatch) == dict(item=cash, amount=5, attached=True)
            for item, amount in [(cash ^ 1, 5), (cash, 0), (cash, -5)]:
                assert cmd.test_reward(source, item, amount) == dict(item=item, amount=amount, attached=True)
            assert cmd.cash_pickup_status() == armed
            assert cmd.test_reward(source, cash, 5) == dict(item=cash, amount=1000, attached=False)
            assert cmd.cash_pickup_status() == dict(armed, state="replaced", source=source, original=5)
            assert cmd.test_reward(source, cash, 5)["amount"] == 5
        cmd.set_next_cash_pickup(10)
        assert cmd.cancel_cash_pickup()["state"] == "cancelled"
        assert not cmd.test_reward("fixed", cash, 1)["attached"]
        rejects(lambda: cmd.teleport(2**30, 0, 0))
        rejects(lambda: cmd.teleport_to_entity(CAR))
        rejects(lambda: cmd.teleport_to_entity(PED))
        rejects(lambda: cmd.teleport_to_entity(CAR ^ (1 << 22)))
        rejects(lambda: cmd.blow_up_vehicle(PED))
        rejects(lambda: cmd.blow_up_boat(CAR))
        change("badowner")
        rejects(lambda: cmd.blow_up_vehicle(CAR))
        change("goodowner")
        change("invalidcode")
        rejects(lambda: cmd.teleport(1, 2, 3))
        change("validcode")
        assert cmd.health(CAR)["current"] == 750
        change("fallcar")
        seat = cmd.teleport(-111.5, 65.25, 30)
        assert seat["handle"] == CAR and seat["position"] == {"x":-111.5, "y":65.25, "z":30}, seat
        zero = {"x":0, "y":0, "z":0}
        assert seat["velocityReset"] and seat["velocity"] == zero, seat
        assert cmd.vehicle()["motion"]["velocity"] == zero
        assert cmd.status()["frames"] and cmd.player()["position"] == player["position"]
        change("foot")
        dest = cmd.teleport_to_entity(hex(CAR))
        assert dest["handle"] == PED and dest["position"] == {"x":-108.5, "y":65.25, "z":30.5}, dest
        assert dest["velocityReset"] and dest["velocity"] == zero, dest
        exact = cmd.teleport_to_entity(CAR, {"x":0, "y":0, "z":0})
        assert exact["position"] == seat["position"]
        change("fall")
        foot = cmd.teleport(player["position"])
        assert foot["position"] == player["position"] and foot["velocityReset"], foot
        hit = cmd.blow_up_vehicle(CAR)
        assert hit["effectsRequested"] and hit["damageWritten"] and hit["health"]["current"] == 0
        rejects(lambda: cmd.blow_up_vehicle(CAR))
        change("boat")
        assert cmd.nearby_vehicles(200, {"boatsOnly":True})["items"][0]["handle"] == CAR
        assert cmd.blow_up_boat(CAR)["health"]["current"] == 0
        reset = ["Comp46_GetAngularVelocity", "Comp46_SetVelocities", "Comp46_GetVelocity"]
        assert cmd.test_calls() == (["CVehicle_SetPosition"] + reset +
            (["CDynamicEntity_SetPosition"] + reset)*3 + ["vehicleExplosionEffects"]*2)
        change("wrongmotion")
        partial = cmd.teleport(player["position"])
        assert not partial["velocityReset"] and "unavailable" in partial["velocityError"], partial
        assert cmd.test_calls()[-1] == "CDynamicEntity_SetPosition"
        change("restoremotion")
        change("boat")
        change("missingbounds")
        rejects(lambda: cmd.blow_up_vehicle(CAR))
        change("absolute")
        change("disabled")
        assert "No enabled" in cmd.blow_up_vehicles([CAR])["items"][0]["error"]
        assert cmd.health(CAR)["current"] == 750
        change("enabled")
        change("traffic")
        assert cmd.test_loop() == {"pending":1, "vehiclesPending":10, "returned":"undefined"}
        assert all(cmd.health(CAR+i)["current"] == 0 for i in range(10))
        assert cmd.health(CAR+10)["current"] == 750
        change("traffic")
        assert cmd.test_loop(True) == {"pending":1, "vehiclesPending":TRAFFIC, "returned":"undefined"}
        assert all(cmd.health(CAR+i)["current"] == 0 for i in range(TRAFFIC))
        change("traffic")
        vehicles = cmd.nearby_vehicles()["items"]
        result = cmd.blow_up_vehicles(vehicles[:4] + [PED, CAR ^ (1 << 22)] + vehicles[4:])
        assert result["total"] == TRAFFIC+2 and result["failed"] == 2, result
        assert result["zeroHealth"] == result["effectsRequested"] == TRAFFIC
        assert result["items"][0]["configuredEffects"] == 1
        assert result["items"][0]["effectKey"] == "0x12345678"
        assert "vehicle handle" in result["items"][4]["error"]
        assert "stale" in result["items"][5]["error"]
        assert result["items"][-1]["handle"] == CAR+TRAFFIC-1
        assert cmd.blow_up_vehicles([])["total"] == 0
        rejects(lambda: cmd.blow_up_vehicles([CAR, None]))
        change("cleartraffic")
        change("boat")
        layout = command_data["registry"]["active"]
        for delay, restore, old_event, status, frames in [
                (2, False, False, "written", 7),
                (2, True, False, "health-restored", 7),
                (-1, False, False, "no-component", 8),
                (-1, False, True, "no-component", 8)]:
            cmd.test_lazy_damage(CAR, delay, restore, layout, old_event)
            before = len(cmd.test_calls())
            batch = cmd.blow_up_vehicles([CAR])
            row = batch["items"][0]
            assert batch["effectsRequested"] == 1 and batch["failed"] == 0, batch
            assert batch["matchingExplosions"] == int(not old_event), batch
            assert batch["zeroHealth"] == int(status == "written"), batch
            assert row["damageStatus"] == status and row["framesWaited"] == frames, row
            assert row["damageWritten"] == (delay > 0), row
            assert cmd.test_calls()[before:] == ["vehicleExplosionEffects"]
            cmd.test_restore_damage()
        cmd.test_recycle()
        gone = cmd.blow_up_boat(CAR)
        assert gone["effectsRequested"] and not gone["damageWritten"] and gone["health"] is None
        change("restore")
        assert cmd.health(CAR)["current"] == 750
        # A previous command may have attached the listener. It must not
        # change direct JavaScript pages to promises behind the user's back.
        assert cmd.status()["frames"] and not cmd.status()["frameReads"]
        rows = {"direct":[CAR], "cmd":[CAR], "now":[CAR]}
        assert cmd.test_lists() == dict(rows, directAsync=False, cmdAsync=False)
        cmd.set_next_cash_pickup(10)
        change("death")
        assert cmd.player() is None
        assert [e["handle"] for e in cmd.list_entities()["items"]] == [CAR]
        fallback = cmd.nearby_vehicles(200)
        assert fallback["originSource"] == "camera" and fallback["origin"] == player["position"]
        assert fallback["items"][0]["handle"] == CAR
        rejects(lambda: cmd.teleport(1, 2, 3))
        cmd.start_frames()
        assert cmd.status()["frameReads"]
        assert cmd.test_lists() == dict(rows, directAsync=True, cmdAsync=True)
        change("camera_off")
        rejects(lambda: cmd.list_entities_in_range(200))
        manual = cmd.nearby_vehicles(200, {"origin":player["position"]})
        assert manual["originSource"] == "explicit" and manual["items"][0]["handle"] == CAR
        assert cmd.list_entities()["items"][0]["handle"] == CAR
        change("respawn")
        assert cmd.player()["handle"] == RESPAWNED and cmd.find_entity_by_id(PED) is None
        assert cmd.test_reward("fixed", cash, 5) == dict(item=cash, amount=5, attached=False)
        assert cmd.cash_pickup_status()["state"] == "player-changed"
        page = cmd.list_entities_in_range(0)
        assert page["originSource"] == "player" and page["origin"] == {"x":5, "y":6, "z":7}
        assert [e["handle"] for e in page["items"]] == [RESPAWNED]
        assert cmd.list_players()["items"][0]["handle"] == RESPAWNED
        cmd.stop_frames()
        assert cmd.test_lists() == dict(rows, directAsync=False, cmdAsync=False)
        cmd.set_next_cash_pickup(10)
        cmd.shop_unlocks(True)
        cmd.stop()
        assert not cmd.shop_unlocks()["enabled"] and cmd.test_shop_fail("") == 0
        assert cmd.cash_pickup_status()["state"] == "cancelled"

        # Exercise health, invincibility, stamina, detection/stealth, crime veto, weapon ammo & freeze.
        change("combat-setup")
        prop_obj = 1 | (4 << 17) | (1 << 22)
        cur_ped = cmd.player()["handle"]
        assert cur_ped == RESPAWNED
        # Default health() and getHealth() for local player, vehicle and object
        assert cmd.health()["current"] == 98 and cmd.health()["invincible"] is False
        hp = cmd.get_health()
        assert hp["handle"] == cur_ped and hp["current"] == 98 and hp["max"] == 120
        assert hp["invincible"] is False and hp["stamina"]["current"] == 27
        assert cmd.get_health(CAR)["current"] == 750 and cmd.get_health(prop_obj)["current"] == 50
        # setHealth & heal for ped, vehicle and object (verifying float_word Win64 adapter)
        for bad_hp in [-1, "100", 10**7]:
            rejects(lambda: cmd.set_health(bad_hp))
        sh = cmd.set_health(75.5)
        assert sh["before"] == 98 and sh["after"] == 75.5 and cmd.get_health()["current"] == 75.5
        healed = cmd.heal()
        assert healed["before"] == 75.5 and healed["after"] == 120
        assert cmd.set_health(500, CAR)["after"] == 500
        assert cmd.heal(CAR)["after"] == 1000
        assert cmd.set_health(42, prop_obj)["after"] == 42
        assert cmd.heal(prop_obj)["after"] == 100
        # Lazy proof & script-data component creation + invincibility + vehicleInvincible + stamina
        cmd.test_set_lazy_combat(cur_ped)
        assert cmd.get_health()["invincible"] is False
        inv_on = cmd.invincible(True)
        assert inv_on["invincible"] is True and inv_on["locked"] is True and inv_on["proofFlags"] == 16
        assert cmd.health()["invincible"] is True
        # One-shot invincibility on object leaves player lock intact
        assert cmd.invincible(True, prop_obj)["invincible"] is True and cmd.get_health(prop_obj)["invincible"] is True
        assert cmd.invincible(False, prop_obj)["invincible"] is False
        assert cmd.status()["invincibleLock"] is True
        # Vehicle invincibility protects occupied car, restores on foot exit and disable
        vi = cmd.vehicle_invincible(True)
        assert vi["enabled"] is True and vi["vehicle"] == CAR and vi["invincible"] is True
        assert cmd.get_health(CAR)["invincible"] is True
        change("foot")
        cmd.test_tick_wait(40)
        assert cmd.get_health(CAR)["invincible"] is False
        assert cmd.vehicle_invincible(False)["enabled"] is False
        # Infinite stamina (lazy CPedScriptDataComponent) and refillStamina
        st_on = cmd.infinite_stamina(True)
        assert st_on["enabled"] is True and st_on["flagSet"] is True and st_on["stamina"]["current"] == 100
        # Detection status + disableDetection (4 layers + real Crime_Submit_maybe interceptor)
        det0 = cmd.detection_status()
        assert det0["enabled"] is False and det0["ignorePerception"] is False
        assert det0["everyoneIgnore"] is False and det0["policeIgnore"] is False
        assert det0["wantedLevel"] == 2 and det0["stealth"] == {"trackedCount":2, "detected":True, "alert":True}
        assert cmd.test_crime_submit(77, cur_ped) == {"returnedType":77, "storedType":77, "attached":False}
        det_on = cmd.disable_detection(True)
        assert det_on["enabled"] is True and det_on["ignorePerception"] is True
        assert det_on["everyoneIgnore"] is True and det_on["policeIgnore"] is True
        assert det_on["crimesSuppressed"] is True and det_on["crimeHookActive"] is True
        assert det_on["wantedLevel"] == 0 and det_on["wantedPoints"] == 0
        assert det_on["stealth"]["detected"] is False and det_on["stealth"]["alert"] is False
        # Real Frida Interceptor vetoes local player crimes and passes NPC crimes through
        assert cmd.test_crime_submit(77, cur_ped) == {"returnedType":0, "storedType":0, "attached":True}
        assert cmd.test_crime_submit(77, PED) == {"returnedType":77, "storedType":77, "attached":True}
        assert cmd.detection_status()["suppressedCrimes"] == 1
        # Weapons & ammo: unarmed first, then armed
        unarmed = cmd.ammo()
        assert unarmed["equipped"] is False and unarmed["infiniteClip"] is False and unarmed["infiniteAmmo"] is False
        rejects(cmd.reload_ammo)
        rejects(lambda: cmd.set_clip_ammo(5))
        rejects(lambda: cmd.set_ammo(50))
        rejects(lambda: cmd.set_reserve_ammo(50))
        change("combat-weapon")
        am = cmd.get_ammo()
        assert am["equipped"] is True and am["equipSlot"] == 0 and am["weaponHash"] == "0x1b06d571"
        assert am["clip"] == 7 and am["clipSize"] == 15 and am["reserve"] == 30 and am["total"] == 37
        rel = cmd.reload_ammo()
        assert rel["reloaded"] is True and rel["clip"] == 15 and rel["reserve"] == 22 and rel["total"] == 37
        sc = cmd.set_clip_ammo(4)
        assert sc["clip"] == 4 and sc["reserve"] == 33 and sc["total"] == 37
        rel5 = cmd.reload_ammo(5)
        assert rel5["reloaded"] is True and rel5["clip"] == 9 and rel5["reserve"] == 28 and rel5["total"] == 37
        sa = cmd.set_ammo(200, 12)
        assert sa["total"] == 200 and sa["clip"] == 12 and sa["reserve"] == 188
        sr = cmd.set_reserve_ammo(60)
        assert sr["clip"] == 12 and sr["reserve"] == 60 and sr["total"] == 72
        for bad_ammo in [-1, 0x8000, 1.5]:
            rejects(lambda: cmd.set_ammo(bad_ammo))
            rejects(lambda: cmd.set_clip_ammo(bad_ammo))
            rejects(lambda: cmd.set_reserve_ammo(bad_ammo))
        # Independent infiniteClip & infiniteAmmo toggles, then combined ammoFreeze
        assert cmd.infinite_clip(True)["infiniteClip"] is True and cmd.ammo()["infiniteAmmo"] is False
        assert cmd.infinite_clip(False)["infiniteClip"] is False
        assert cmd.infinite_ammo(True)["infiniteAmmo"] is True and cmd.ammo()["infiniteClip"] is False
        assert cmd.infinite_ammo(False)["infiniteAmmo"] is False
        frz = cmd.ammo_freeze(True)
        assert frz["infiniteClip"] is True and frz["infiniteAmmo"] is True and frz["ammoFreeze"] is True
        # Reload works even from zero reserve while ammoFreeze is active
        cmd.set_ammo(0, 0)
        rel_inf = cmd.reload_ammo()
        assert rel_inf["reloaded"] is True and rel_inf["clip"] == 15
        # Verify combatTick re-applies all active locks if game/scripts reset them
        cmd.test_reset_flags()
        cmd.test_tick_wait(40)
        assert cmd.get_health()["invincible"] is True
        assert cmd.get_health()["stamina"]["current"] == 100
        det_re = cmd.detection_status()
        assert det_re["ignorePerception"] is True and det_re["everyoneIgnore"] is True and det_re["policeIgnore"] is True
        assert det_re["crimesSuppressed"] is True and det_re["wantedLevel"] == 0 and det_re["stealth"]["detected"] is False
        am_re = cmd.ammo()
        assert am_re["infiniteClip"] is True and am_re["infiniteAmmo"] is True
        # Explicit disable & stop() clean restoration
        cmd.stop()
        st_after = cmd.status()
        assert not st_after["invincibleLock"] and not st_after["detectionDisabled"]
        assert not st_after["crimeHookActive"] and not st_after["ammoFreeze"]
        assert not st_after["infiniteStaminaLock"] and not st_after["vehicleInvincibleLock"]
        assert cmd.get_health()["invincible"] is False
        det_off = cmd.detection_status()
        assert det_off["ignorePerception"] is False and det_off["everyoneIgnore"] is False
        assert det_off["policeIgnore"] is False and det_off["crimesSuppressed"] is False
        assert cmd.test_crime_submit(77, cur_ped) == {"returnedType":77, "storedType":77, "attached":False}
        am_off = cmd.ammo()
        assert am_off["infiniteClip"] is False and am_off["infiniteAmmo"] is False and am_off["ammoFreeze"] is False
        # Also test explicit disable commands on app frame
        cmd.invincible(True)
        assert cmd.invincible(False)["invincible"] is False
        cmd.infinite_stamina(True)
        assert cmd.infinite_stamina(False)["flagSet"] is False
        cmd.disable_detection(True)
        det_explicit = cmd.disable_detection(False)
        assert det_explicit["enabled"] is False and det_explicit["ignorePerception"] is False and det_explicit["crimeHookActive"] is False
        assert cmd.test_crime_submit(77, cur_ped) == {"returnedType":77, "storedType":77, "attached":False}
        cmd.ammo_freeze(True)
        assert cmd.ammo_freeze(False)["ammoFreeze"] is False
        cmd.refill_stamina()
        cmd.stop()

        # Infinite focus/deadeye: both slots, frame upkeep, object replacement and exact restore.
        def infinite():
            return [a["infinite"] for a in cmd.focus_status()["abilities"]]
        fs = cmd.focus_status()
        assert fs["handle"] == cur_ped and fs["enabled"] is False
        assert [(a["slot"], a["id"], a["name"], a["active"], a["infinite"]) for a in fs["abilities"]] == [
            (0, 9, "focus", True, False), (1, 2, "deadeye", False, False)]
        # Slot 1 uses slot 0's meter when its shared bit is set.
        assert [a["meter"] for a in fs["abilities"]] == [{"current":30, "max":112}] * 2
        assert fs["abilities"][0]["secondsLeft"] == 4.5 and fs["abilities"][0]["lastEndReason"] == "0xdceca4a2"
        original = cmd.test_ability_bytes()
        for bad in [1, "yes", None]:
            rejects(lambda: cmd.infinite_focus(bad))
        assert cmd.test_ability_bytes() == original
        cmd.test_combat_calls()
        on = cmd.infinite_focus(True)
        assert on["enabled"] is True and [a["infinite"] for a in on["abilities"]] == [True, True]
        assert on["abilities"][0]["meter"]["current"] == 112 and cmd.status()["infiniteFocusLock"] is True
        assert [c[:3] for c in cmd.test_combat_calls()] == [
            ["gameAbilityInfinite", 0, 1], ["gameAbilityInfinite", 1, 1], ["gameAbilityRefill", 0, 0]]
        assert [b[1] for b in cmd.test_ability_bytes()] == [b[1] for b in original]
        # A steady lock makes no further native calls.
        cmd.test_tick_wait(40)
        assert cmd.test_combat_calls() == []
        # Scripts clearing the flag and replaced objects are both picked up on the next frame.
        cmd.test_ability_set(0, False)
        change("ability-replace")
        cmd.test_tick_wait(40)
        assert infinite() == [True, True]
        off = cmd.infinite_focus(False)
        assert off["enabled"] is False and [a["infinite"] for a in off["abilities"]] == [False, False]
        assert cmd.test_ability_bytes()[0] == original[0]
        cmd.test_tick_wait(40)
        assert infinite() == [False, False]
        # stop() restores without a native call.
        cmd.infinite_focus(True)
        cmd.test_combat_calls()
        cmd.stop()
        assert cmd.test_combat_calls() == [] and cmd.status()["infiniteFocusLock"] is False
        assert infinite() == [False, False] and cmd.test_ability_bytes()[0] == original[0]
        cmd.test_ability_set(0, False, 5)
        assert cmd.refill_focus()["abilities"][0]["meter"]["current"] == 112 and infinite() == [False, False]
        # A flag the game had already set survives both ways of turning the toggle off.
        change("ability-native")
        native = cmd.test_ability_bytes()
        assert infinite() == [True, True]
        cmd.infinite_focus(True)
        assert cmd.test_ability_bytes()[1] != native[1]
        cmd.infinite_focus(False)
        assert cmd.test_ability_bytes() == native
        cmd.infinite_focus(True)
        cmd.stop()
        assert cmd.test_ability_bytes() == native
        # A flag cleared by the game while the toggle is on is not brought back.
        cmd.infinite_focus(True)
        cmd.test_ability_set(0, False)
        cleared = cmd.test_ability_bytes()[0]
        cmd.test_tick_wait(40)
        assert cmd.test_ability_bytes()[0] == native[0]
        cmd.stop()
        assert cmd.test_ability_bytes() == [cleared, native[1]]
        cmd.test_ability_set(0, True)
        # Without a tracked value an explicit off clears a leftover flag.
        cmd.infinite_focus(False)
        assert cmd.test_ability_bytes()[0] != native[0]
        # Switching character moves the toggle and restores the ped left behind.
        first = cmd.test_ability_bytes()
        cmd.infinite_focus(True)
        assert cmd.test_ability_bytes() != first
        change("ability-switch")
        other = cmd.test_ability_bytes()
        cmd.test_tick_wait(40)
        assert cmd.focus_status()["handle"] == OTHER_PED and infinite() == [True, True]
        assert cmd.test_ability_bytes(cur_ped) == first
        change("ability-switch-back")
        cmd.test_tick_wait(40)
        assert infinite() == [True, True] and cmd.test_ability_bytes(OTHER_PED) == other
        cmd.stop()
        assert cmd.test_ability_bytes() == first and cmd.test_ability_bytes(OTHER_PED) == other
        change("ability-remove-other")
        # Objects owned by another entity, and empty slots, are ignored.
        change("ability-foreign")
        foreign = cmd.test_ability_bytes()
        assert cmd.focus_status()["abilities"] == []
        rejects(cmd.refill_focus)
        cmd.test_combat_calls()
        assert cmd.infinite_focus(True)["abilities"] == [] and cmd.test_ability_bytes() == foreign
        assert [c[0] for c in cmd.test_combat_calls()] == ["gameAbilityRefill"]
        cmd.stop()
        change("pause")
        rejects(lambda: cmd.infinite_focus(True))
        change("resume")
        assert cmd.status()["infiniteFocusLock"] is False
        cmd.stop()

        # Exercise autopilot vehicle driving system across controller & native modes.
        change("autopilot-setup")
        # Unsupported aircraft rejected by default
        change("ap-heli")
        rejects(lambda: cmd.autopilot_start())
        change("ap-car-kind")
        # 1. Native waypoint set/clear + GPS route reader + vehicleControls + one-shot sense()
        wp_res = cmd.set_waypoint(120, 120, 10)
        assert wp_res["target"] == {"x":120, "y":120, "z":10} and wp_res["waypoint"]["set"] is True
        change("ap-gps-right")
        gr = cmd.gps_route(0)
        assert gr["active"] is True and gr["pointCount"] == 6 and gr["destination"] == {"x":120, "y":120, "z":10}
        sense0 = cmd.autopilot_sense(True)
        assert sense0["vehicle"]["handle"] == CAR and abs(sense0["vehicle"]["vFwd"] - 10) < 0.01
        assert sense0["nearestRoad"]["speedLimitMps"] == 20 and sense0["obstacles"]["probeCount"] == 5
        assert cmd.test_ap_abi_stats()["probeCalls"] >= 5
        # 2. JS convenience namespace scarlett.autopilot / scarlett.cmd.autopilot
        ns = cmd.test_ap_namespace({"mode":"waypoint"})
        assert ns == {"hasNs":True, "startedActive":True, "statusState":"driving", "stoppedActive":False}
        # 3. Closed-loop GPS waypoint driving (pure native CModule, ZERO JS frame hook!)
        st = cmd.autopilot_start()
        assert st["active"] is True and st["nativeCModule"] is True and st["nativeHookAttached"] is True
        assert st["mode"] == "waypoint" and st["route"]["source"] == "gps"
        assert cmd.status()["frames"] is False and cmd.status()["autopilotNativeHook"] is True
        assert st["road"]["speedLimitMps"] == 20 and st["controls"]["throttle"] > 0 and st["controls"]["brake"] == 0
        vc = cmd.vehicle_controls()
        assert abs(vc["throttle"] - st["controls"]["throttle"]) < 1e-4 and vc["pendingCount"] >= 5
        abi = cmd.test_ap_abi_stats()
        assert abi["ctrlWrites"] >= 5 and abi["lastDur"] == 0 and abi["steerHandle"] == CAR and abi["steerKind"] == 0
        bench = cmd.test_ap_bench(2000)
        assert bench["usPerFrame"] < 250, bench
        # 4. Curvature braking + RIGHT steer sign (< 0) approaching 90 deg right turn at (0, 120)
        change("ap-car-sharp")
        cmd.test_tick_wait(60)
        st_turn = cmd.autopilot_status()
        assert st_turn["route"]["maxTurnDeg"] > 75 and st_turn["speed"]["limits"]["curve"] < 15
        assert st_turn["controls"]["brake"] > 0 and st_turn["controls"]["steering"] < -0.05
        # 5. LEFT steer sign (> 0) when GPS route turns left
        cmd.autopilot_stop()
        change("ap-car-origin")
        change("ap-gps-left")
        cmd.autopilot_start()
        cmd.test_tick_wait(60)
        st_left = cmd.autopilot_status()
        assert st_left["controls"]["steering"] > 0.05, st_left["controls"]
        cmd.autopilot_stop()
        # 6. Arrival deceleration & auto-stop at destination
        change("ap-gps-right")
        change("ap-car-at-goal")
        cmd.autopilot_start()
        cmd.test_tick_wait(520)
        st_arr = cmd.autopilot_status()
        assert st_arr["active"] is False and st_arr["state"] == "arrived", st_arr
        # 7. RoadNetwork A* fallback when CGpsSlot is inactive, plus zero-arg auto-cruise mode
        change("ap-gps-clear")
        change("ap-car-origin")
        st_astar = cmd.autopilot_start({"x":120, "y":120, "z":10, "setWaypoint":False})
        assert st_astar["active"] is True and st_astar["route"]["source"] == "road-astar"
        assert st_astar["route"]["pointCount"] >= 4
        cmd.autopilot_stop()
        st_cruise = cmd.autopilot_start()
        assert st_cruise["active"] is True and st_cruise["mode"] == "cruise" and st_cruise["route"]["source"] == "cruise"
        # Trap park/footpath nodes (kind=3, flags0c&0x10, lanes_b=0) must be ignored & right curb tightly bounded!
        assert st_cruise["road"]["speedLimitMps"] == 20 and st_cruise["road"]["corridor"]["rightMeters"] < 1.0
        assert st_cruise["road"]["corridor"]["leftMeters"] >= 3.0
        # Dropping a waypoint mid-cruise auto-upgrades to waypoint mode
        change("ap-gps-right")
        cmd.test_tick_wait(40)
        assert cmd.autopilot_status()["mode"] == "waypoint"
        cmd.autopilot_stop()
        # 8. Nearby vehicle ACC, road-bounded overtaking, oncoming guard & pedestrian emergency braking
        change("ap-car-origin")
        change("ap-gps-right")
        change("ap-pass-car")
        cmd.autopilot_start()
        cmd.test_tick_wait(180)
        st_pass = cmd.autopilot_status()
        assert st_pass["road"]["passDir"] == -1 and st_pass["road"]["avoidOffset"] < -1.0, st_pass["road"]
        change("ap-oncoming-left")
        cmd.test_tick_wait(40)
        assert cmd.autopilot_status()["nearby"]["leftLaneClear"] is False
        change("ap-lead-car")
        cmd.test_tick_wait(40)
        st_acc = cmd.autopilot_status()
        assert st_acc["nearby"]["leadVehicle"] is not None and st_acc["nearby"]["leadVehicle"]["gap"] < 6
        assert st_acc["speed"]["limits"]["acc"] < 5 and st_acc["controls"]["brake"] > 0
        change("ap-clear-lead")
        change("ap-ped-ahead")
        cmd.test_tick_wait(40)
        st_ped = cmd.autopilot_status()
        assert st_ped["nearby"]["closestPed"] is not None and st_ped["speed"]["limits"]["obstacle"] == 0
        assert st_ped["controls"]["brake"] > 0
        change("ap-clear-ped")
        # 9. WorldProbe lidar obstacle braking + slope filter (nz=0.92 ignored) + reverse-unstick
        cmd.test_probe_obstacle(True, 0, 8, 2.5, 0.92)  # uphill slope -> ignored!
        cmd.test_tick_wait(40)
        st_slope = cmd.autopilot_status()
        assert st_slope["obstacles"]["rays"][2]["isSlope"] is True and st_slope["obstacles"]["rays"][2]["hit"] is False
        cmd.test_probe_obstacle(True, 0, 5.5, 2.0, 0.0)  # solid vertical wall right ahead!
        change("ap-car-stopped")
        cmd.test_tick_wait(40)
        st_wall = cmd.autopilot_status()
        assert st_wall["obstacles"]["rays"][2]["hit"] is True and st_wall["speed"]["limits"]["obstacle"] == 0
        # Hold blocked state > 1.6 s to verify stuck detection -> REVERSING maneuver with negative throttle
        cmd.test_tick_wait(1800)
        st_rev = cmd.autopilot_status()
        assert st_rev["state"] == "reversing" and st_rev["controls"]["throttle"] < 0
        assert st_rev["obstacles"]["probeCount"] == 2
        cmd.test_probe_obstacle(False)
        cmd.autopilot_stop()
        # 10. Entity follow mode + live config() + takeover modes (stop / yield / lock) + boat mode
        change("ap-car-origin")
        change("ap-follow-car")
        st_fol = cmd.autopilot_start(CAR+1, {"followDistance":10, "style":"fast"})
        assert st_fol["active"] is True and st_fol["mode"] == "entity" and st_fol["entityHandle"] == CAR+1
        st_cfg = cmd.autopilot_config({"speedKmh":108, "takeover":"lock"})
        assert abs(st_cfg["config"]["speed"] - 30) < 0.01 and st_cfg["config"]["takeover"] == "lock"
        change("ap-manual-steer")
        cmd.test_tick_wait(40)
        assert cmd.autopilot_status()["active"] is True and cmd.test_ap_abi_stats()["lastFlags"] == 0x20000
        cmd.autopilot_config({"takeover":"yield"})
        cmd.test_tick_wait(40)
        assert cmd.autopilot_status()["state"] == "yielding"
        change("ap-manual-clear")
        cmd.test_tick_wait(1150)
        assert cmd.autopilot_status()["state"] == "driving"
        cmd.autopilot_config({"takeover":"stop"})
        change("ap-manual-steer")
        cmd.test_tick_wait(40)
        assert cmd.autopilot_status()["active"] is False and cmd.autopilot_status()["state"] == "idle"
        change("ap-manual-clear")
        change("ap-clear-lead")
        # Boat mode (water guidance without road snapping)
        change("ap-boat")
        st_boat = cmd.autopilot_start({"x":120, "y":120, "z":10, "setWaypoint":False})
        assert st_boat["active"] is True and st_boat["route"]["source"] == "direct"
        assert cmd.test_ap_abi_stats()["steerKind"] == 9  # FND_VT_BOAT
        cmd.autopilot_stop()
        change("ap-car-kind")
        # 11. Native DriveAssist mode (CPlayerInfo+18128 flags & restore on stop)
        st_nat = cmd.autopilot_start({"engine":"native", "speedKmh":90, "style":"fast"})
        assert st_nat["active"] is True and st_nat["engine"] == "native" and st_nat["state"] == "native"
        cmd.test_tick_wait(40)
        st_nat2 = cmd.autopilot_status()
        assert st_nat2["native"]["flags1"] == (0x04 | 0x20 | 0x01 | 0x08 | 0x40)
        assert abs(st_nat2["native"]["speed"] - 25.0) < 0.01 and st_nat2["native"]["taskState"] == 2
        cmd.autopilot_stop()
        assert cmd.autopilot_sense(False)["nativeDriveAssist"]["flags1"] == 0
        # 12. Safety teardown: stop works while paused, and vehicle exit auto-stops
        cmd.autopilot_start()
        change("pause")
        assert cmd.autopilot_stop()["active"] is False
        change("resume")
        cmd.autopilot_start()
        change("foot")
        cmd.test_tick_wait(40)
        assert cmd.autopilot_status()["active"] is False
        assert cmd.clear_waypoint()["cleared"] is True
        cmd.stop()

        # Exercise native personal vehicle registration pipeline & all 4 new Wine ABI adapters.
        # 1. While still on foot, active-vehicle registration & status reject cleanly
        rejects(cmd.register_active_vehicle)
        rejects(cmd.vehicle_registration_status)
        change("reg-setup")
        # 2. Pre-registration inspection & pre-existing active PV list
        lst0 = cmd.list_registered_vehicles()
        assert lst0["count"] == 1 and lst0["storedSnapshots"] == 1 and lst0["snapshotCap"] == 50
        assert lst0["items"][0]["pvId"] == 9001 and lst0["items"][0]["active"] is True
        assert lst0["items"][0]["ownerId"] == "0x72b3ff4" and lst0["items"][0]["snapshotId"] == 499
        st0 = cmd.vehicle_registration_status()
        assert st0["handle"] == CAR and st0["variationKey"] == "0x11223344" and st0["inventoryItemHash"] == "0xaa112233"
        assert st0["pvBlocked"] is False and st0["registered"] is False and st0["bound"] is False
        assert st0["persistent"] is False and st0["decoratorPvId"] is None
        assert st0["tracker"] == {"hash":"0x3a402c7e", "name":"INTEGRATED_TRACKER", "stolen":True}
        # 3. PvBlocked rejection, bad variation, snapshot cap, dest-slot-full heap free, & tx rejection cleanup
        change("reg-pv-blocked")
        assert cmd.vehicle_registration_status()["pvBlocked"] is True
        rejects(cmd.register_active_vehicle)
        change("reg-pv-unblocked")
        change("reg-bad-var")
        assert cmd.vehicle_registration_status()["inventoryItemHash"] is None
        rejects(cmd.register_active_vehicle)
        change("reg-good-var")
        cmd.test_reg_config({"initInvVtable":True, "setSnapCount":50})
        rejects(cmd.register_active_vehicle)
        cmd.test_reg_config({"setSnapCount":1, "destSlotFull":True, "destHeapAlloc":True})
        rejects(cmd.register_active_vehicle)
        assert cmd.test_reg_stats()["spawnFreeCalls"] == 1
        # Full-slot rejection must NOT leak a snapshot or strip the tracker prematurely!
        st_unmutated = cmd.vehicle_registration_status()
        assert st_unmutated["storedSnapshots"] == 1
        assert st_unmutated["tracker"] == {"hash":"0x3a402c7e", "name":"INTEGRATED_TRACKER", "stolen":True}
        cmd.test_reg_config({"destSlotFull":False, "destHeapAlloc":False, "failAddItem":True})
        rejects(cmd.register_active_vehicle)
        assert cmd.test_reg_stats()["txDtorCalls"] == 1
        cmd.test_reg_config({"failAddItem":False})
        # Reset snapshot count back to 1 (failed addItem already captured a snapshot before tx rejection)
        cmd.test_reg_config({"setSnapCount":1, "addTrackerMod":{"handle":CAR, "hash":0x3A402C7E}})
        # 4. Full registerActiveVehicle: lazy comp33 + inv->vtable[1] fallback + 2-frame async commit
        cmd.test_reg_config({"pedInvId":0, "txDelayFrames":2, "setLazyComp33Handle":CAR, "clearEvents":True})
        reg1 = cmd.register_active_vehicle()
        assert reg1["verified"] is True and reg1["submitted"] is True and reg1["bound"] is True
        assert reg1["alreadyRegistered"] is False and reg1["framesWaited"] == 2
        assert reg1["inventoryItemHash"] == "0xaa112233" and reg1["ownerId"] == "0x72b3ff4"
        assert reg1["trackerRemoved"] == {"hash":"0x3a402c7e", "name":"INTEGRATED_TRACKER"}
        assert reg1["decorSet"] is True and reg1["persisted"] is True and reg1["setActive"] is True
        assert reg1["after"]["registered"] is True and reg1["after"]["bound"] is True
        assert reg1["after"]["tracker"] is None and reg1["after"]["persistent"] is True
        assert reg1["after"]["decoratorPvId"] == reg1["pvId"] and reg1["after"]["snapshotFound"] is True
        stats1 = cmd.test_reg_stats()
        assert stats1["invGetIdFallbackCalls"] >= 1
        ev = stats1["events"]
        i_rem = next(i for i, e in enumerate(ev) if e.startswith("modRemove:0x3a402c7e"))
        i_snap = next(i for i, e in enumerate(ev) if e.startswith("snapshotCreate:"))
        assert i_rem < i_snap, ev
        assert "comp33Add" in ev and "comp33Bind:1001" in ev
        # Previous active PV for Jason must have been demoted (active=False) atomically in the same tx!
        lst1 = cmd.list_registered_vehicles()
        assert lst1["count"] == 2
        by_pv = {x["pvId"]: x for x in lst1["items"]}
        assert by_pv[9001]["active"] is False and by_pv[reg1["pvId"]]["active"] is True
        # 5. Idempotent re-registration + drift repair (comp33 cleared + stolen tracker, then decor cleared)
        reg_dup = cmd.register_active_vehicle()
        assert reg_dup["alreadyRegistered"] is True and reg_dup["submitted"] is False
        assert reg_dup["repaired"] is False and reg_dup["verified"] is True
        assert cmd.list_registered_vehicles()["count"] == 2
        cmd.test_reg_config({"clearComp33Handle":CAR, "addTrackerMod":{"handle":CAR, "hash":0xBCD8A25F}})
        reg_rep1 = cmd.register_active_vehicle()
        assert reg_rep1["alreadyRegistered"] is True and reg_rep1["repaired"] is True and reg_rep1["verified"] is True
        assert reg_rep1["trackerRemoved"] == {"hash":"0xbcd8a25f", "name":"ADVANCED_TRACKER"}
        assert reg_rep1["after"]["bound"] is True and reg_rep1["after"]["tracker"] is None
        cmd.test_reg_config({"clearDecorHandle":CAR})
        reg_rep2 = cmd.register_active_vehicle()
        assert reg_rep2["alreadyRegistered"] is True and reg_rep2["repaired"] is True
        assert reg_rep2["after"]["decoratorPvId"] == reg1["pvId"]
        # 6. Second vehicle (CAR+1) via JS summary object, owner='lucia', setActive=False, force=True on PvBlocked, sync commit
        change("reg-car2-blocked")
        rejects(lambda: cmd.register_vehicle(CAR+1))
        cmd.test_reg_config({"pedInvId":1001, "txDelayFrames":0})
        reg2 = cmd.test_reg_js_summary_obj(CAR+1, {"owner":"lucia", "setActive":False, "force":True})
        assert reg2["verified"] is True and reg2["submitted"] is True and reg2["framesWaited"] == 0
        assert reg2["ownerId"] == "0xd058819f" and reg2["setActive"] is False
        assert reg2["after"]["inventoryMatch"]["active"] is False and reg2["after"]["bound"] is True
        lst2 = cmd.list_registered_vehicles()
        assert lst2["count"] == 3
        assert {x["pvId"]: x["active"] for x in lst2["items"]}[reg1["pvId"]] is True
        # 7. Verify all 4 compiled Wine ABI adapters ran with exact MS-ABI arguments
        rabi = cmd.test_reg_stats()["abi"]
        assert rabi["ptr4Calls"] > 0
        assert rabi["resolveCalls"] >= 2 and rabi["resolveNullExtra"] == 1 and rabi["resolveQty"] == 1
        assert rabi["addInitCalls"] >= 2 and rabi["addInitFlag6"] == 0 and rabi["addInitFlag10"] == 1
        assert rabi["addInitReason"] == 0x82F1E033
        assert rabi["addCompCalls"] >= 1 and rabi["addCompOk"] == 1 and rabi["addCompId"] == 33 and rabi["addCompPrio"] == 5

        # Exercise Lucia & Jason relationship and temperament APIs through compiled Wine MS-ABI adapters.
        # 1. Null g_pPlayerState handling
        change("rel-null")
        assert cmd.snapshot(["playerState"])["data"]["playerState"] is None
        rejects(cmd.relationship_status)
        rejects(lambda: cmd.set_relationship(50))
        # 2. Initial PlayerState readback + memory-only playerState snapshot
        change("rel-setup")
        snap_ps = cmd.snapshot(["playerState"])["data"]["playerState"]
        assert snap_ps["meter"] == 36 and snap_ps["mode"] == 1 and snap_ps["threshold"] is None
        assert snap_ps["temperament"]["jason"]["score"] == 12.5 and snap_ps["temperament"]["lucia"]["locked"] is True
        rs0 = cmd.relationship_status()
        assert rs0["activeCharacterId"] == 101 and rs0["meter"] == 36 and rs0["mode"] == 1 and rs0["hudMode"] == 1
        assert rs0["jasonMeter"] == 0 and rs0["luciaMeter"] == 0 and rs0["cap"] == 100 and rs0["floor"] == 0
        assert rs0["threshold"] == 0 and rs0["isFull"] is False and rs0["broken"] is False and rs0["locked"] is False
        assert rs0["statusMask"] == 0 and rs0["flags"] == 0 and rs0["tunablesReady"] is True
        assert rs0["temperament"]["jason"]["tier"] == 5 and rs0["temperament"]["jason"]["hudTier"] == 3
        assert rs0["temperament"]["lucia"]["keyHex"] == "0xd058819f" and rs0["temperament"]["lucia"]["charHashHex"] == "0x2fe5af54"
        assert rs0["temperament"]["lucia"]["tier"] == 3 and rs0["temperament"]["lucia"]["hudTier"] == 1
        assert rs0["temperament"]["lucia"]["flag"] is True and rs0["temperament"]["lucia"]["flag3"] is True
        # 3. Meter & bounds clamping + force widening + resetBounds
        cmd.test_rel_clear_stats()
        r_m1 = cmd.set_relationship_meter(80, {"reason":"story_test"})
        assert r_m1["verified"] is True and r_m1["after"]["meter"] == 80 and r_m1["after"]["isFull"] is False
        r_m2 = cmd.set_relationship_meter(100)
        assert r_m2["verified"] is True and r_m2["after"]["meter"] == 100 and r_m2["after"]["isFull"] is True
        rejects(lambda: cmd.set_relationship_meter(101))
        rejects(lambda: cmd.set_relationship_bounds(70, 50))
        r_b1 = cmd.set_relationship_bounds(20, 60)
        assert r_b1["verified"] is True and r_b1["after"]["floor"] == 20 and r_b1["after"]["cap"] == 60
        r_cl = cmd.set_relationship_meter(90)
        assert r_cl["verified"] is True and r_cl["applied"]["clamped"] is True and r_cl["after"]["meter"] == 60
        r_fw = cmd.set_relationship_meter(90, {"force":True})
        assert r_fw["verified"] is True and r_fw["applied"]["boundsAdjusted"] is True
        assert r_fw["after"]["cap"] == 90 and r_fw["after"]["meter"] == 90
        r_rb = cmd.reset_relationship_bounds()
        assert r_rb["verified"] is True and r_rb["after"]["floor"] == 0 and r_rb["after"]["cap"] == 100
        # 4. Relationship modes (0..3 and aliases) + HUD mode mapping + per-character sub-meters
        r_mode1 = cmd.set_relationship_mode("peak")
        assert r_mode1["verified"] is True and r_mode1["after"]["mode"] == 3 and r_mode1["after"]["hudMode"] == 2
        rejects(lambda: cmd.set_relationship_character_meter("jason", 15))  # threshold is 0 outside mode 2
        r_cf = cmd.set_relationship_character_meter("jason", 15, {"force":True})
        assert r_cf["verified"] is True and r_cf["after"]["jasonMeter"] == 15
        r_mode2 = cmd.set_relationship_mode("high")
        assert r_mode2["verified"] is True and r_mode2["after"]["mode"] == 2 and r_mode2["after"]["threshold"] == 25
        assert r_mode2["after"]["jasonMeter"] == 0  # native SetMode zeroes sub-meters
        r_cj = cmd.set_relationship_character_meter("jason", 30)
        assert r_cj["verified"] is True and r_cj["applied"]["clamped"] is True and r_cj["after"]["jasonMeter"] == 25
        r_cluc = cmd.set_relationship_character_meter("lucia", 18)
        assert r_cluc["verified"] is True and r_cluc["after"]["luciaMeter"] == 18
        # 5. Lock & Break gating + force override
        r_lk = cmd.set_relationship_locked(True)
        assert r_lk["verified"] is True and r_lk["after"]["locked"] is True and r_lk["after"]["statusMask"] == 2
        rejects(lambda: cmd.set_relationship_meter(50))
        rejects(lambda: cmd.set_relationship_mode(1))
        r_lkf = cmd.set_relationship_meter(55, {"force":True})
        assert r_lkf["verified"] is True and r_lkf["applied"]["unlocked"] is True and r_lkf["after"]["locked"] is False
        assert r_lkf["after"]["meter"] == 55 and r_lkf["after"]["jasonMeter"] == 0 and r_lkf["after"]["luciaMeter"] == 0
        r_bk = cmd.set_relationship_broken(True)
        assert r_bk["verified"] is True and r_bk["after"]["broken"] is True and r_bk["after"]["statusMask"] == 1
        assert r_bk["after"]["meter"] == 0 and r_bk["after"]["mode"] == 0
        rejects(lambda: cmd.set_relationship_meter(40))
        r_ubk = cmd.set_relationship_broken(False)
        assert r_ubk["verified"] is True and r_ubk["after"]["broken"] is False
        # 6. Flags (OR, clear, exact replace) + tunable stat deltas (single & pair)
        r_f1 = cmd.set_relationship_flags(0x05)
        assert r_f1["verified"] is True and r_f1["after"]["flags"] == 0x05
        r_f2 = cmd.set_relationship_flags(0, 0x01)
        assert r_f2["verified"] is True and r_f2["after"]["flags"] == 0x04
        r_f3 = cmd.set_relationship_flags({"value":0x12})
        assert r_f3["verified"] is True and r_f3["after"]["flags"] == 0x12
        cmd.set_relationship_meter(40)
        r_d1 = cmd.apply_relationship_delta(0x12345678)
        assert r_d1["delta"] == 5 and r_d1["after"]["meter"] == 45
        r_d2 = cmd.apply_relationship_delta(0x39465b8f, 0xabcdef01)
        assert r_d2["delta"] == 10 and r_d2["after"]["meter"] == 55
        r_d3 = cmd.apply_relationship_delta(0x97458744, 0)
        assert r_d3["delta"] == -10 and r_d3["after"]["meter"] == 45
        # 7. Temperament getters & setters (Jason, Lucia with distinct slot key 0xD058819F, and both)
        t_j = cmd.set_temperament("jason", 65.5)
        assert t_j["verified"] is True and abs(t_j["after"]["score"] - 65.5) < 1e-3
        assert t_j["after"]["tier"] == 7 and t_j["after"]["hudTier"] == 4
        t_l = cmd.set_temperament("lucia", {"score":-60.0, "mode":4, "locked":False, "flag":False})
        assert t_l["verified"] is True and abs(t_l["after"]["score"] - (-60.0)) < 1e-3
        assert t_l["after"]["tier"] == 2 and t_l["after"]["hudTier"] == 0
        assert t_l["after"]["mode"] == 4 and t_l["after"]["lock"] == 0 and t_l["after"]["locked"] is False and t_l["after"]["flag"] is False
        t_both = cmd.set_temperament("both", {"score":10.0, "lock":1})
        assert t_both["verified"] is True and t_both["after"]["jason"]["lock"] == 1 and t_both["after"]["lucia"]["lock"] == 1
        assert cmd.temperament_status("lucia")["keyHex"] == "0xd058819f"
        # 8. Unified setRelationship (numeric shorthand + full atomic options object ordering)
        r_short = cmd.set_relationship(72)
        assert r_short["verified"] is True and r_short["after"]["meter"] == 72
        cmd.set_relationship_broken(True)
        cmd.set_relationship_locked(True)
        r_all = cmd.set_relationship({
            "mode":"high", "meter":88, "jasonMeter":20, "luciaMeter":18,
            "floor":10, "cap":95, "flags":0x0a,
            "temperament":{"jason":40.0, "lucia":{"score":55.0, "locked":True}},
            "locked":True, "force":True
        })
        assert r_all["verified"] is True and r_all["applied"]["unbroken"] is True and r_all["applied"]["unlocked"] is True
        a = r_all["after"]
        assert a["broken"] is False and a["locked"] is True and a["mode"] == 2 and a["meter"] == 88
        assert a["jasonMeter"] == 20 and a["luciaMeter"] == 18 and a["floor"] == 10 and a["cap"] == 95
        assert a["flags"] == 0x0a and abs(a["temperament"]["jason"]["score"] - 40.0) < 1e-3
        assert abs(a["temperament"]["lucia"]["score"] - 55.0) < 1e-3 and a["temperament"]["lucia"]["locked"] is True
        # 9. Verify scarlett.relationship / scarlett.cmd.relationship namespaces & untouched scarlett.relationships(RESPAWNED)
        cmd.set_relationship_locked(False)
        r_idem = cmd.set_relationship({"locked":False, "broken":False})
        assert r_idem["verified"] is True and r_idem["after"]["locked"] is False and r_idem["after"]["broken"] is False
        ns = cmd.test_rel_namespace(RESPAWNED)
        assert "set" in ns["nsMethods"] and "setTemperament" in ns["cmdNsMethods"]
        assert ns["st1Meter"] == 88 and ns["setMeter"] == 64 and ns["st2Meter"] == 64
        assert ns["tempName"] == "jason" and ns["entityRelHasEdges"] is True
        rstats = cmd.test_rel_stats()
        assert rstats["keyFloatCalls"] >= 6

        # Exercise BuckMe banking inspection, multi-account cash modification (Checking, Family Savings,
        # Frozen Checking, Pending Payments), empty-account native funding, and capacity uncapping.
        change("buckme-setup")
        assert cmd.test_buck_me_live_tree(True) is True
        cmd.test_reg_config({"txDelayFrames":1, "clearEvents":True})
        bm0 = cmd.buckme_status()
        assert bm0["catalogueReady"] is True and bm0["hasChecking"] is True and bm0["hasSavings"] is True
        assert bm0["hasFrozen"] is True and bm0["hasPending"] is True
        assert bm0["checkingBalance"] == 91080 and bm0["savingsBalance"] == 0
        assert bm0["frozenBalance"] == 1250 and bm0["pendingBalance"] == 750
        assert bm0["nativeBalances"]["checking"] == 91080 and bm0["nativeBalances"]["savings"] == 0
        assert bm0["nativeBalances"]["other"] == 91080 and bm0["uncapActive"] is False
        bm_accts = {a["kind"]: a for a in bm0["accounts"]}
        assert bm_accts["checking"]["limit"] == 5000 and bm_accts["checking"]["canDirectSet"] is True
        assert bm_accts["savings"]["limit"] == 2000000 and bm_accts["savings"]["hasCashStack"] is False
        assert bm_accts["savings"]["canFundNative"] is True and bm_accts["savings"]["cashSlot"] == "0xaabbcc01"
        # 1. Fund empty ($0) BuckMe Family Savings via native CInventory transaction (userData = NULL)
        bm_noop = cmd.set_buck_me_cash(0, "savings")
        assert bm_noop["method"] == "noop" and bm_noop["written"] is False and bm_noop["verified"] is True
        bm_sav1 = cmd.set_buck_me_cash(2000000, "savings")
        assert bm_sav1["method"] == "inventoryTx" and bm_sav1["submitted"] is True and bm_sav1["verified"] is True
        assert bm_sav1["framesWaited"] == 1 and bm_sav1["balance"] == 2000000
        assert bm_sav1["after"]["nativeBalances"]["savings"] == 2000000
        assert bm_sav1["after"]["nativeBalances"]["other"] == 2091080
        # 2. Direct edit above Family Savings $2M cap AND edit Checking while Savings is non-zero
        bm_sav2 = cmd.set_buck_me_cash(5000000, "savings")
        assert bm_sav2["method"] == "direct" and bm_sav2["verified"] is True and bm_sav2["balance"] == 5000000
        assert bm_sav2["previousBalance"] == 2000000 and bm_sav2["after"]["nativeBalances"]["savings"] == 5000000
        bm_chk1 = cmd.set_buck_me_cash(500000)
        assert bm_chk1["method"] == "direct" and bm_chk1["verified"] is True and bm_chk1["balance"] == 500000
        assert bm_chk1["after"]["nativeBalances"]["checking"] == 500000
        assert bm_chk1["after"]["nativeBalances"]["savings"] == 5000000
        assert bm_chk1["after"]["nativeBalances"]["other"] == 5500000
        # 3. Expected-balance guard and zeroing/withdrawing from Family Savings
        rejects(lambda: cmd.set_buck_me_cash(100, {"account":"savings", "expected":123}))
        bm_sav0 = cmd.set_buck_me_cash(0, {"account":"savings", "expected":5000000})
        assert bm_sav0["verified"] is True and bm_sav0["balance"] == 0 and bm_sav0["after"]["nativeBalances"]["savings"] == 0
        # 4. addBuckMeCash: native within-cap delta on already-materialized stack, over-cap direct, negative withdrawal
        bm_add1 = cmd.add_buck_me_cash(1500, "savings")
        assert bm_add1["method"] == "inventoryTx" and bm_add1["verified"] is True and bm_add1["balance"] == 1500
        bm_add2 = cmd.add_buck_me_cash(2500, "savings")
        assert bm_add2["method"] == "inventoryTx" and bm_add2["verified"] is True and bm_add2["balance"] == 4000
        bm_add3 = cmd.add_buck_me_cash(50000, "checking")
        assert bm_add3["method"] == "direct" and bm_add3["verified"] is True and bm_add3["balance"] == 550000
        bm_sub1 = cmd.add_buck_me_cash(-25000, "checking")
        assert bm_sub1["method"] == "direct" and bm_sub1["verified"] is True and bm_sub1["balance"] == 525000
        rejects(lambda: cmd.add_buck_me_cash(-600000, "checking"))
        rejects(lambda: cmd.add_buck_me_cash(0, "checking"))
        rejects(lambda: cmd.set_buck_me_cash(2**31, "checking"))
        # 5. Frozen Checking and Pending Payments containers
        bm_frz = cmd.set_buck_me_cash(7777, "frozen")
        assert bm_frz["method"] == "direct" and bm_frz["verified"] is True and bm_frz["after"]["frozenBalance"] == 7777
        bm_pnd = cmd.set_buck_me_cash(3333, "pending")
        assert bm_pnd["method"] == "direct" and bm_pnd["verified"] is True and bm_pnd["after"]["pendingBalance"] == 3333
        # 6. Empty checking account: openIfMissing -> reward seed ($5,000 cap) -> direct raise to $100,000
        change("buckme-empty-checking")
        assert cmd.buckme_status()["hasChecking"] is False
        rejects(lambda: cmd.set_buck_me_cash(100000))
        bm_of = cmd.set_buck_me_cash(100000, {"openIfMissing":True})
        assert bm_of["openedAccount"] is True and bm_of["method"] == "reward+direct"
        assert bm_of["seeded"] == 5000 and bm_of["directAdjusted"] is True
        assert bm_of["verified"] is True and bm_of["balance"] == 100000
        assert bm_of["after"]["nativeBalances"]["checking"] == 100000
        assert cmd.open_buck_me_account()["alreadyOpen"] is True
        # 7. buckmeUncap(true/false) via shopCapacity hook across checking + savings slots
        bm_key = command_data["cash"]["key"]
        bm_chk_slot = dict(command_data["cash"]["bank"]["accounts"])[command_data["cash"]["bank"]["create"][1]]
        assert cmd.buckme_uncap() == {"enabled":False}
        u_on = cmd.buckme_uncap(True)
        assert u_on["enabled"] is True and "0xaabbcc01" in u_on["slots"]
        assert cmd.test_capacity(bm_key, bm_chk_slot, 5000) == 0x7fffffff
        assert cmd.test_capacity(bm_key, 0xAABBCC01, 2000000) == 0x7fffffff
        assert cmd.test_capacity(bm_key, bm_chk_slot, 0) == 0
        assert cmd.test_capacity(bm_key, bm_chk_slot, "0xffffffffffffffff") == "0xffffffffffffffff"
        assert cmd.test_capacity(bm_key ^ 1, bm_chk_slot, 5000) == 5000
        u_st = cmd.buckme_uncap()
        assert u_st["checks"] == 4 and u_st["overrides"] == 2, u_st
        assert cmd.buckme_uncap(False) == {"enabled":False}
        assert cmd.test_capacity(bm_key, bm_chk_slot, 5000) == 5000
        # 8. Verify scarlett.buckme / scarlett.cmd.buckme JS namespaces + stop() cleanup
        bns = cmd.test_buck_me_namespace()
        assert set(bns["nsMethods"]) == {"status", "setCash", "addCash", "openAccount", "uncap"}
        assert set(bns["cmdNsMethods"]) == {"status", "setCash", "addCash", "openAccount", "uncap"}
        assert bns["st1Checking"] == 100000 and bns["setChecking"] == 123456 and bns["st2Checking"] == 123456
        assert bns["uncapOn"] is True and bns["uncapOff"] is False
        assert cmd.buckme_uncap(True)["enabled"] is True
        cmd.stop()
        assert cmd.buckme_uncap() == {"enabled":False}

        # Exercise spawnVehicle non-stolen ownership clearing, lazy comp30 attach,
        # delegate callbacks, tracker stripping, opt-out, and vehicleOwnershipStatus / setVehicleStolen.
        change("spawn-ownership-setup")
        cmd.test_reg_config({"setOwnListenerHandle":CAR})
        cmd.test_reg_config({
            "setOwnListenerHandle":CAR+1,
            "addTrackerMod":{"handle":CAR+1, "hash":0x3A402C7E},
            "setLazyComp30Handle":CAR+1,
            "clearEvents":True,
            "clearOwnListenerCalls":True,
        })
        change("remove-spawn")
        car_pos = cmd.find_entity_by_id(CAR)["position"]
        # 1. Default spawnVehicle marks the spawned vehicle as not stolen, lazily attaches comp30,
        # clears history Stolen flag, fires delegate bits, and strips any stolen tracker mod.
        cmd.test_spawn()
        sp_clean = cmd.spawn_vehicle("TESTCAR", car_pos)
        assert sp_clean["observed"] is True and sp_clean["handle"] == CAR+1 and sp_clean["name"] == "testcar"
        own1 = sp_clean["ownership"]
        assert own1["attached"] is True and own1["attachedNow"] is True and own1["applied"] is True
        assert own1["flags"] == 0x46
        assert own1["hasBeenOwnedByPlayer"] is True and own1["cannotBeStolen"] is True and own1["suppressStolenCheck"] is True
        assert own1["isStolen"] is False and own1["reportedStolen"] is False
        assert own1["historyCount"] == 1 and own1["historyCleared"] == 1 and own1["historyStolen"] is False
        assert own1["changedBits"] == [1, 2, 3, 5, 6]
        assert own1["trackerRemoved"] == {"hash":"0x3a402c7e", "name":"INTEGRATED_TRACKER"}
        assert own1["tracker"] is None
        ost1 = cmd.test_reg_stats()
        assert "comp30Add" in ost1["events"] and "modRemove:0x3a402c7e" in ost1["events"]
        assert [b for _, b in ost1["ownListenerCalls"]] == [1, 2, 3, 5, 6]
        assert len({p for p, _ in ost1["ownListenerCalls"]}) == 1
        assert ost1["abi"]["addCompId"] == 30 and ost1["abi"]["addCompOk"] == 1
        assert ost1["abi"]["addCompFlags"] == 0x41 and ost1["abi"]["addCompPrio"] == 5
        # 2. Opt-out via {stolen: True} leaves comp30 unattached and keeps tracker untouched.
        change("spawn-ownership-reseed-car2")
        cmd.test_reg_config({
            "addTrackerMod":{"handle":CAR+1, "hash":0x3A402C7E},
            "setLazyComp30Handle":CAR+1,
            "clearEvents":True,
            "clearOwnListenerCalls":True,
        })
        change("remove-spawn")
        cmd.test_spawn()
        sp_stolen = cmd.spawn_vehicle("TESTCAR", car_pos, {"stolen":True})
        assert sp_stolen["observed"] is True and sp_stolen["handle"] == CAR+1
        assert sp_stolen["ownership"]["attached"] is False
        assert sp_stolen["ownership"]["tracker"] == {"hash":"0x3a402c7e", "name":"INTEGRATED_TRACKER", "stolen":True}
        ost2 = cmd.test_reg_stats()
        assert "comp30Add" not in ost2["events"] and ost2["ownListenerCalls"] == []
        # 3. Options-as-second-arg shorthand with stripTracker: False marks not stolen but keeps tracker.
        change("remove-spawn")
        cmd.test_spawn()
        sp_keep_trk = cmd.spawn_vehicle("TESTCAR", {"position":car_pos, "heading":0.5, "stripTracker":False})
        assert sp_keep_trk["observed"] is True and abs(sp_keep_trk["heading"] - 0.5) < 1e-6
        assert sp_keep_trk["ownership"]["attached"] is True and sp_keep_trk["ownership"]["attachedNow"] is True
        assert sp_keep_trk["ownership"]["flags"] == 0x46 and sp_keep_trk["ownership"]["isStolen"] is False
        assert sp_keep_trk["ownership"]["trackerRemoved"] is None
        assert sp_keep_trk["ownership"]["tracker"] == {"hash":"0x3a402c7e", "name":"INTEGRATED_TRACKER", "stolen":True}
        # 4. vehicleOwnershipStatus & setVehicleStolen on active vehicle (CAR) and explicit handle/options.
        vo0 = cmd.vehicle_ownership_status()
        assert vo0["handle"] == CAR and vo0["attached"] is True and vo0["flags"] == 0x28
        assert vo0["isStolen"] is True and vo0["reportedStolen"] is True and vo0["historyStolen"] is True
        assert vo0["hasBeenOwnedByPlayer"] is False and vo0["cannotBeStolen"] is False and vo0["suppressStolenCheck"] is False
        cmd.test_reg_config({"addTrackerMod":{"handle":CAR, "hash":0xBCD8A25F}, "clearOwnListenerCalls":True})
        vs_clean = cmd.set_vehicle_stolen(False)
        assert vs_clean["applied"] is True and vs_clean["attachedNow"] is False and vs_clean["flags"] == 0x46
        assert vs_clean["isStolen"] is False and vs_clean["reportedStolen"] is False
        assert vs_clean["hasBeenOwnedByPlayer"] is True and vs_clean["cannotBeStolen"] is True and vs_clean["suppressStolenCheck"] is True
        assert vs_clean["historyCleared"] == 1 and vs_clean["historyStolen"] is False
        assert vs_clean["changedBits"] == [1, 2, 3, 5, 6]
        assert vs_clean["trackerRemoved"] == {"hash":"0xbcd8a25f", "name":"ADVANCED_TRACKER"} and vs_clean["tracker"] is None
        assert [b for _, b in cmd.test_reg_stats()["ownListenerCalls"]] == [1, 2, 3, 5, 6]
        cmd.test_reg_config({"clearOwnListenerCalls":True})
        vs_mark = cmd.set_vehicle_stolen(True, CAR)
        assert vs_mark["flags"] == 0x0A and vs_mark["isStolen"] is True
        assert vs_mark["cannotBeStolen"] is False and vs_mark["suppressStolenCheck"] is False
        assert vs_mark["changedBits"] == [2, 3, 6]
        assert [b for _, b in cmd.test_reg_stats()["ownListenerCalls"]] == [2, 3, 6]
        vs_obj = cmd.set_vehicle_stolen(False, {"handle":CAR, "stripTracker":False})
        assert vs_obj["flags"] == 0x46 and vs_obj["isStolen"] is False and vs_obj["changedBits"] == [2, 3, 6]
        vs_idem = cmd.set_vehicle_stolen(False, CAR)
        assert vs_idem["flags"] == 0x46 and vs_idem["changedBits"] == [] and vs_idem["historyCleared"] == 0
        rejects(lambda: cmd.set_vehicle_stolen("yes"))
        rejects(lambda: cmd.set_vehicle_stolen(False, {"stripTracker":1}))
        rejects(lambda: cmd.spawn_vehicle("TESTCAR", {"stolen":"no"}))
        rejects(lambda: cmd.spawn_vehicle("TESTCAR", {"stripTracker":0}))

        # Exercise Mission Surface API: markers, blips (all 3 sources), mission GPS, active objectives &
        # milestones, QuitInstancedMission container, 145-mission catalogue, skip/complete/restart/quit,
        # switchMission (including while paused), teleportToMissionMarker, and scarlett.mission namespaces.
        # 1. Null-state snapshot & static 145-mission catalogue fallback
        change("mission-null")
        cat_static = cmd.list_missions()
        assert cat_static["source"] == "static" and cat_static["totalCatalogue"] == 145 and len(cat_static["items"]) == 145
        cat_ch1 = cmd.list_missions({"chapter":1, "limit":10})
        assert cat_ch1["matched"] > 0 and all(m["chapter"] == 1 for m in cat_ch1["items"])
        assert cmd.snapshot(["mission"])["data"]["mission"]["objectives"] is None
        # 2. Full mission setup with live objectives, QuitInstancedMission, markers, 3 blip sources, GPS & threads
        change("mission-setup")
        cat_entries = command_data["mission"]["catalogue"]
        prolo_h, chase_h, amuco_h = cat_entries[0][2], cat_entries[1][2], cat_entries[2][2]
        assert cmd.test_mission_init({
            "discoverQuitObj": True,
            "currentHash": prolo_h,
            "completed": [prolo_h],
            "launchDelayFrames": 1,
            "actionDelayFrames": 1,
            "texts": {
                str(0x11112222): "Marina Rendezvous",
                str(0x33334444): "Search Zone",
                str(cat_entries[0][5]): "Prologue robbery getaway.",
                str(cat_entries[1][5]): "Highway chase after the robbery.",
                str(cat_entries[2][5]): "Visit Ammu-Nation.",
            }
        }) is True
        # 3. Pure-memory mission snapshot (must NOT call native GC resolve or CText::Get)
        ms_snap = cmd.snapshot(["mission"])["data"]["mission"]
        assert ms_snap["active"] is True and ms_snap["objectives"]["showObjective"] is True
        assert ms_snap["objectives"]["objectiveText"] == "Drive to the marina getaway car"
        assert ms_snap["objectives"]["completedMilestones"] == 1 and ms_snap["objectives"]["remainingMilestones"] == 2
        assert ms_snap["instanced"]["found"] is True and ms_snap["instanced"]["resolved"] is False
        # 4. Enhanced blips() decodes coord, entity (sector-packed), and area sources
        all_blips = cmd.blips()["items"]
        by_bid = {b["id"]: b for b in all_blips}
        assert by_bid[1]["sourceType"] == "coord" and by_bid[1]["position"] == {"x":10, "y":-40, "z":5}
        assert by_bid[513]["sourceType"] == "entity" and by_bid[513]["entityHandle"] == CAR
        assert by_bid[513]["position"] == {"x":140, "y":80, "z":11}
        assert by_bid[769]["sourceType"] == "area" and abs(by_bid[769]["radius"] - 45.0) < 1e-3
        # 5. missionMarkers(): 3D world markers, blips with CText::Get labels, BLIP_STYLE_* names, markerAlpha, GPS slot 1
        mk = cmd.mission_markers()
        assert mk["counts"]["worldMarkers"] == 1 and mk["counts"]["blips"] == 4 and mk["counts"]["missionBlips"] == 3
        assert mk["worldMarkers"][0]["id"] == 501 and mk["worldMarkers"][0]["position"] == {"x":210, "y":320, "z":15}
        assert abs(mk["worldMarkers"][0]["alpha"] - 0.85) < 1e-3
        mk_blips = {b["id"]: b for b in mk["blips"]}
        assert mk_blips[257]["label"] == "Marina Rendezvous" and mk_blips[257]["category"] == "objective"
        assert mk_blips[257]["baseStyleName"] == "BLIP_STYLE_OBJECTIVE" and abs(mk_blips[257]["markerAlpha"] - 0.9) < 1e-3
        assert mk_blips[513]["label"] == "Getaway Car" and mk_blips[513]["category"] == "mission_story"
        assert mk_blips[513]["entityHandle"] == CAR and mk_blips[513]["position"] == {"x":140, "y":80, "z":11}
        assert mk_blips[769]["label"] == "Search Zone" and mk_blips[769]["category"] == "mission_side"
        assert abs(mk_blips[769]["radius"] - 45.0) < 1e-3 and mk_blips[769]["arcDeg"] == 360
        assert mk["missionGps"]["active"] is True and mk["missionGps"]["destination"] == {"x":210, "y":320, "z":15}
        assert mk["primaryTarget"]["kind"] == "blip" and mk["primaryTarget"]["id"] == 257
        assert mk["primaryTarget"]["label"] == "Marina Rendezvous"
        assert cmd.mission_markers({"onlyMission":True, "category":"mission_side"})["counts"]["blips"] == 1
        # 6. missionStatus() & activeMissions(): full QuitInstancedMission inline/heap scrStrings, channels, threads
        st0 = cmd.mission_status()
        assert st0["active"] is True and st0["currentMission"]["missionId"] == "INT_PROLO"
        assert st0["currentMission"]["completed"] is True and st0["currentMission"]["description"] == "Prologue robbery getaway."
        assert st0["objectives"]["activeMilestoneIndex"] == 1 and st0["objectives"]["milestoneCount"] == 3
        assert st0["instanced"]["resolved"] is True and st0["instanced"]["optionsVisible"] is True
        assert st0["instanced"]["header"] == "INT_PROLO" and st0["instanced"]["subHeader"] == "Chapter 1: Prologue"
        assert st0["instanced"]["skipStageText"] == "Skip Stage" and st0["instanced"]["quitMissionText"] == "Quit Mission"
        assert set(st0["uiChannels"]["activeNames"]) == {"PAUSE_MENU", "Feed"}
        assert {t["name"] for t in st0["threads"]["items"]} == {"pause_progress_ui", "instanced_mission_mgr", "r0537_INT_PROLO"}
        assert cmd.active_missions()["currentMission"]["missionId"] == "INT_PROLO"
        # 7. Live g_CMissions catalogue via listMissions()
        lm_live = cmd.list_missions()
        assert lm_live["source"] == "live" and lm_live["totalCatalogue"] == 3 and lm_live["completedCount"] == 1
        assert lm_live["items"][0]["missionId"] == "INT_PROLO" and lm_live["items"][0]["isCurrent"] is True
        assert lm_live["items"][1]["missionId"] == "INT_CHASE" and lm_live["items"][1]["completed"] is False
        assert lm_live["items"][1]["description"] == "Highway chase after the robbery."
        assert cmd.list_missions("chase")["matched"] == 1
        assert cmd.list_missions({"completed":False})["matched"] == 2
        # 8. teleportToMissionMarker() / teleportToMissionTarget() across all selector kinds
        # Default primaryTarget (objective blip 257 at (210,320,15)) with default zOffset=1.0
        tp_def = cmd.teleport_to_mission_marker()
        assert tp_def["missionTarget"]["id"] == 257 and tp_def["destination"] == {"x":210, "y":320, "z":16}
        # Label query ("Search Zone" area blip at (500,-100,12)) with zOffset=0
        tp_area = cmd.teleport_to_mission_target("Search Zone", {"zOffset":0})
        assert tp_area["missionTarget"]["id"] == 769 and tp_area["destination"] == {"x":500, "y":-100, "z":12}
        # Explicit 3D world marker ID (501)
        tp_mk = cmd.teleport_to_mission_marker(501, {"zOffset":2.5})
        assert tp_mk["missionTarget"]["kind"] == "worldMarker" and tp_mk["destination"] == {"x":210, "y":320, "z":17.5}
        # Mission GPS selector & waypoint selector
        tp_gps = cmd.teleport_to_mission_marker("missionGps")
        assert tp_gps["missionTarget"]["kind"] == "missionGps" and tp_gps["destination"] == {"x":210, "y":320, "z":16}
        tp_wp = cmd.teleport_to_mission_marker("waypoint", {"zOffset":0})
        assert tp_wp["missionTarget"]["category"] == "waypoint" and tp_wp["destination"] == {"x":10, "y":-40, "z":5}
        # 9. Complete one milestone (scriptEvent), restart stage, restart mission, UI event fallback, and full completeMission()
        ms_step1 = cmd.complete_mission_milestone()
        assert ms_step1["progressed"] is True and ms_step1["missionFinished"] is False
        assert ms_step1["after"]["objectives"]["completedMilestones"] == 2 and ms_step1["after"]["objectives"]["remainingMilestones"] == 1
        assert ms_step1["after"]["objectives"]["objectiveText"] == "Milestone 3 active"
        rs_stg = cmd.restart_mission_stage()
        assert rs_stg["changed"] is True and rs_stg["after"]["objectives"]["objectiveText"] == "Stage restarted"
        rs_msn = cmd.restart_mission()
        assert rs_msn["changed"] is True and rs_msn["after"]["objectives"]["completedMilestones"] == 0
        assert rs_msn["after"]["objectives"]["remainingMilestones"] == 3
        # Skip one stage via PAUSE_MENU UI event explicitly
        ms_ui_step = cmd.skip_mission_stage({"method":"uiEvent"})
        assert ms_ui_step["progressed"] is True and ms_ui_step["steps"][0]["method"] == "uiEvent"
        assert ms_ui_step["steps"][0]["postResult"] == 2 and ms_ui_step["after"]["objectives"]["completedMilestones"] == 1
        # Complete entire remaining mission (2 milestones left -> completes & marks mission inactive)
        ms_done = cmd.complete_mission({"maxStages":8, "settleFrames":6, "delayFrames":1})
        assert ms_done["completed"] is True and ms_done["stepsExecuted"] == 2 and ms_done["stoppedReason"] == "mission-inactive"
        assert ms_done["after"]["active"] is False and ms_done["after"]["instanced"]["optionsVisible"] is False
        # Idempotent completeMission when already inactive
        ms_idle = cmd.complete_mission()
        assert ms_idle["completed"] is True and ms_idle["alreadyInactive"] is True and ms_idle["stepsExecuted"] == 0
        # 10. switchMission / startMission (launches PROGRESS_MENU, posts ITEM_SELECTED + FeedAccept, works while paused!)
        change("pause")
        sw1 = cmd.switch_mission("INT_CHASE", {"closeMenu":True})
        assert sw1["verified"] is True and sw1["menuLaunched"] is True and sw1["menuClosed"] is True
        assert sw1["selectResult"] == 2 and sw1["confirmResult"] == 2
        assert sw1["mission"]["missionId"] == "INT_CHASE" and sw1["after"]["currentMission"]["missionId"] == "INT_CHASE"
        assert sw1["after"]["active"] is True and sw1["after"]["instanced"]["optionsVisible"] is True
        change("resume")
        # Switching while an instanced mission is active auto-quits first, then launches & switches to FT_AMUCO by index 3!
        sw2 = cmd.start_mission(3)
        assert sw2["verified"] is True and sw2["quitSent"] is True and sw2["menuLaunched"] is True
        assert sw2["mission"]["missionId"] == "FT_AMUCO" and sw2["after"]["currentMission"]["missionId"] == "FT_AMUCO"
        # quitMission() clears active mission cleanly
        qm = cmd.quit_mission()
        assert qm["changed"] is True and qm["after"]["active"] is False
        # Error validation: unknown/ambiguous mission, no primary target without allowWaypoint
        rejects(lambda: cmd.switch_mission("NONEXISTENT_MISSION_XYZ"))
        rejects(lambda: cmd.switch_mission("INT_"))
        change("mission-clear-targets")
        rejects(cmd.teleport_to_mission_marker)
        tp_fb = cmd.teleport_to_mission_marker({"allowWaypoint":True, "zOffset":0})
        assert tp_fb["missionTarget"]["category"] == "waypoint" and tp_fb["destination"] == {"x":10, "y":-40, "z":5}
        # 11. Verify scarlett.mission & scarlett.cmd.mission namespaces and event log
        mns = cmd.test_mission_namespace()
        expected_mns = {"status", "active", "markers", "list", "switch", "start",
                        "completeMilestone", "skipStage", "complete",
                        "restartStage", "restart", "quit", "teleport", "teleportToMarker"}
        assert set(mns["nsMethods"]) == expected_mns and set(mns["cmdNsMethods"]) == expected_mns
        assert mns["matchedProlo"] == 1
        mstats = cmd.test_mission_stats()
        assert "scriptEvent:4" in mstats["events"] and "scriptEvent:3" in mstats["events"]
        assert "uiLaunch:0x14b6ffaa" in mstats["events"] and "uiPost:0x6bad79f2:0x98401679" in mstats["events"]
        assert hex(amuco_h) == mstats["currentHash"]

        # ---- Vehicle repair API tests (CVehicle::Fix ECS pipeline + fuel refill + multi-layer wash) ----
        change("repair-setup")
        cmd.test_repair_config({"delayFrames":2, "clear":True})
        # 1. Full repairActiveVehicle() on wrecked, engine-damaged, low-fuel, dirty, lock-flagged active vehicle
        rep1 = cmd.repair_active_vehicle()
        assert rep1["handle"] == CAR and rep1["modelName"] == "testcar" and rep1["vehicleClass"] == "CAR"
        assert rep1["fixQueued"] is True and rep1["tanksRefilled"] == 2 and rep1["washed"] is True
        assert rep1["status"] == "repaired" and rep1["verified"] is True and rep1["framesWaited"] == 2
        assert rep1["before"]["damageWrecked"] is True and rep1["before"]["vehicleWrecked"] is True
        assert rep1["before"]["health"]["current"] == 0 and rep1["before"]["health"]["damageFraction"] == 1
        assert rep1["before"]["engines"] == [{"health":125, "maxHealth":1000, "damaged":True}]
        assert rep1["before"]["fuelTanks"] == [{"current":12.5, "max":65}, {"current":0, "max":20}]
        assert rep1["before"]["dirt"]["dirt"] > 0.8 and rep1["before"]["dirt"]["grime"] > 0.3
        assert rep1["after"]["damageWrecked"] is False and rep1["after"]["vehicleWrecked"] is False
        assert rep1["after"]["health"]["current"] == 1000 and rep1["after"]["health"]["damageFraction"] == 0
        assert rep1["after"]["lastFixedTimeMs"] > 0
        assert rep1["after"]["engines"] == [{"health":1000, "maxHealth":1000, "damaged":False}]
        assert rep1["after"]["fuelTanks"] == [{"current":65, "max":65}, {"current":20, "max":20}]
        assert all(v == 0 for v in rep1["after"]["dirt"].values())
        rstats = cmd.test_repair_stats()
        assert rstats["dirtCalls"] == 2 and rstats["dirtOk"] == 1
        assert rstats["washFloatCalls"] == 3 and rstats["washFloatOk"] == 1
        assert rstats["washGrimeCalls"] == 1 and rstats["washGrimeOk"] == 1
        assert f"fixQueued:{CAR}" in rstats["events"] and f"ecsFixed:{CAR}" in rstats["events"]
        # 2. repairActiveVehicle({wash:False, refuel:False}) repairs body/engine without washing or refuelling
        change("repair-damage-car")
        cmd.test_repair_config({"delayFrames":1, "clear":True})
        rep2 = cmd.repair_active_vehicle({"wash":False, "refuel":False})
        assert rep2["status"] == "repaired" and rep2["verified"] is True and rep2["framesWaited"] == 1
        assert rep2["washed"] is False and rep2["tanksRefilled"] == 0
        assert rep2["after"]["health"]["current"] == 1000 and rep2["after"]["engines"][0]["health"] == 1000
        assert rep2["after"]["fuelTanks"][0]["current"] == 10 and rep2["after"]["dirt"]["dirt"] > 0.8
        # 3. repairVehicle(options) defaults to active vehicle; washes & refuels cleanly
        rep3 = cmd.repair_vehicle({"wash":True, "refuel":True})
        assert rep3["handle"] == CAR and rep3["verified"] is True and rep3["washed"] is True and rep3["tanksRefilled"] == 2
        assert rep3["after"]["fuelTanks"][0]["current"] == 65 and all(v == 0 for v in rep3["after"]["dirt"].values())
        # 4. Explicit handle & entity row object selectors work on repairVehicle()
        change("repair-damage-car")
        rep4 = cmd.repair_vehicle(CAR, {"wash":False, "refuel":True})
        assert rep4["handle"] == CAR and rep4["verified"] is True and rep4["tanksRefilled"] == 2 and rep4["washed"] is False
        rep5 = cmd.repair_vehicle({"handle":CAR})
        assert rep5["handle"] == CAR and rep5["verified"] is True and rep5["washed"] is True
        # 5. Sparse traffic vehicle with no CDamageComponentVeh & no CVehicleGraphicsComponent succeeds without crashing
        sparse_h = CAR + 1
        rep_sparse = cmd.repair_vehicle(sparse_h)
        assert rep_sparse["handle"] == sparse_h and rep_sparse["status"] == "repaired" and rep_sparse["verified"] is True
        assert rep_sparse["before"]["vehicleWrecked"] is True and rep_sparse["after"]["vehicleWrecked"] is False
        assert rep_sparse["health"] is None and rep_sparse["washed"] is False and rep_sparse["tanksRefilled"] == 0
        assert rep_sparse["framesWaited"] == 1
        # 6. Pending/timeout behavior when ECS pipeline does not finish within maxFrames
        change("repair-damage-car")
        cmd.test_repair_config({"delayFrames":99, "clear":True})
        rep_pending = cmd.repair_active_vehicle({"maxFrames":2, "wash":False, "refuel":False})
        assert rep_pending["status"] == "pending" and rep_pending["verified"] is False and rep_pending["framesWaited"] == 2
        cmd.test_repair_config({"delayFrames":1, "clear":True})
        # 7. Error handling: on-foot, non-vehicle handle, invalid options, paused gameplay, and scarlett.vehicle() intact
        change("repair-onfoot")
        rejects(cmd.repair_active_vehicle)
        rejects(cmd.repair_vehicle)
        change("repair-invehicle")
        rejects(lambda: cmd.repair_vehicle(PED))
        rejects(lambda: cmd.repair_active_vehicle({"wash":"yes"}))
        rejects(lambda: cmd.repair_active_vehicle({"refuel":1}))
        rejects(lambda: cmd.repair_active_vehicle({"maxFrames":0}))
        rejects(lambda: cmd.repair_active_vehicle([]))
        change("pause")
        rejects(cmd.repair_active_vehicle)
        change("resume")
        assert cmd.vehicle()["handle"] == CAR

        cmd.stop()
        sim.unload()
        messages.clear()
        arrived.clear()
        token = rpc.watch(["player"], 50)
        assert arrived.wait(2) and messages[-1]["payload"]["id"] == token
        arrived.clear()
        child.stdin.write("recycle\n")
        child.stdin.flush()
        assert child.stdout.readline().strip() == "done"
        assert arrived.wait(2) and messages[-1]["payload"]["data"]["player"] is None
        assert rpc.unwatch(token) and not rpc.unwatch(token)
        assert rpc.player() is None and not rpc.action(65)["active"]
        child.stdin.write("corrupt\n")
        child.stdin.flush()
        assert child.stdout.readline().strip() == "done"
        assert not rpc.status()["verified"]
        rejects(lambda: rpc.bind(base))
        print("PASS", frida.__version__, rpc.status()["runtime"], len(rpc.help()["methods"]), "RPC methods available")
    finally:
        session.detach()


if __name__ == "__main__":
    if "--fixture" in sys.argv:
        fixture()
    else:
        with subprocess.Popen([sys.executable, "-B", __file__, "--fixture"], text=True,
                              stdin=subprocess.PIPE, stdout=subprocess.PIPE) as child:
            try:
                check(child)
            finally:
                child.stdin.close()
