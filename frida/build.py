"""Build a standalone GumJS agent from local, build-specific evidence."""
import csv
import hashlib
import json
import re
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
MOD = HERE.parent
TRIAGE = MOD / "triage"
LEDGER = (MOD / "findings.md").read_text()
ARCH = (MOD / "ARCHITECTURE.md").read_text()
EXE = MOD.parent / "game" / "game_scarlett_master.exe"
SPEED = TRIAGE / "mods/vehicle_speed/types"


def rows(path):
    with (TRIAGE / path).open() as f:
        yield from csv.DictReader((s for s in f if not s.startswith("#")), delimiter="\t",
                                  quoting=csv.QUOTE_NONE)


def match(source, pattern):
    m = re.search(pattern, source, re.I | re.M)
    if not m:
        raise ValueError(pattern)
    return m[1]


def image():
    data = EXE.read_bytes()
    digest = hashlib.sha256(data).hexdigest()
    if digest != match(LEDGER, r"Input sha256 .*?\x60([a-f0-9]{64})\x60"):
        raise ValueError("Executable does not match the ledger")
    pe = struct.unpack_from("<I", data, 60)[0]
    machine, count, timestamp = struct.unpack_from("<HHI", data, pe + 4)
    optional = pe + 24
    base = struct.unpack_from("<Q", data, optional + 24)[0]
    size = struct.unpack_from("<I", data, optional + 56)[0]
    first = optional + struct.unpack_from("<H", data, pe + 20)[0]
    sections = {}
    for i in range(count):
        name, _, rva, length, offset = struct.unpack_from("<8sIIII", data, first + i * 40)
        sections[name.rstrip(b"\0").decode()] = (rva, offset, length)
    # Position-independent samples, checked in the fixture after rebasing.
    probes = []
    for name in (".text", ".pdata"):
        rva, off, length = sections[name]
        for j in (0, length // 2):
            probes.append([rva + j, list(data[off+j:off+j+16])])
    foundations = (SPEED / "foundations.h").read_text()
    def array(key):
        body = match(foundations, key + r"\[\d+\]\s*=\s*\{([^}]+)\}")
        return [int(b, 16) for b in re.findall(r"0x[\da-f]+", body)]
    guid = int(match(foundations, r"FND_PDB_GUID_VA\s+(0x[\da-f]+)"), 16)
    probes.append([guid - base, array("FND_PDB_GUID_LE")])
    variant = int(match(foundations, r"FND_SKIPSTART_PROBE_VA\s+(0x[\da-f]+)"), 16)
    default_frame = int(match(foundations, r"FND_VA_APPFRAME_DEFAULT\s+(0x[\da-f]+)"), 16)
    text_rva, text_off, text_size = sections[".text"]
    start = default_frame - base - text_rva
    assert 0 <= start <= text_size - 24
    return dict(name=EXE.name, sha256=digest, preferred=base, size=size, machine=machine,
                timestamp=timestamp, pe=pe, probes=probes, variantRva=variant - base,
                skipSha256=match(foundations, r'FND_SHA256_SKIPSTART\s+"(\w+)"'),
                frameBytes=array("FND_APPFRAME_BYTES"),
                defaultFrameBytes=list(data[text_off+start:text_off+start+24]),
                variants={"canonical": array("FND_SKIPSTART_PROBE_ORIG"),
                          "skip-startup": array("FND_SKIPSTART_PROBE_PATCHED")})


def wine_calls():
    """Extract independent SysV-to-MS ABI adapters."""
    with tempfile.TemporaryDirectory(dir=MOD.parent / "runtime") as directory:
        obj = Path(directory) / "calls.o"
        subprocess.run(["clang", "-target", "x86_64-linux-gnu", "-O2", "-ffreestanding",
                        "-fno-stack-protector", "-fno-asynchronous-unwind-tables", "-ffunction-sections",
                        "-c", HERE / "wine-calls.c", "-o", obj], check=True)
        if re.search(r"\.rel[a]?\.text", subprocess.check_output(["readelf", "-rW", obj], text=True)):
            raise ValueError("Unexpected relocation in Wine call adapter")
        result = {}
        for name in ("move_player", "vehicle_effects", "read_velocity", "set_velocities", "read_money", "submit_cash",
                     "game_words", "door_ratio", "float_word", "veh_ctrl_write", "veh_max_steer",
                     "veh_dirt_layer", "veh_wash_float", "veh_wash_grime",
                     "game_ptr4", "inv_resolve_dest", "inv_add_action_init", "entity_add_comp33", "entity_add_comp"):
            out = Path(directory) / name
            subprocess.run(["objcopy", "-O", "binary", "-j", ".text." + name, obj, out], check=True)
            code = out.read_bytes()
            if not 0 < len(code) < 256:
                raise ValueError("Missing or oversized Wine call adapter")
            result[name] = list(code)
        return result


def command_profile(pe, symbols, classes, constants, layouts):
    """Validate the documented call site and dispatch slots against the hashed PE."""
    notes = (HERE / "command-evidence.md").read_text()
    site, target = [int(x, 16) for x in re.search(
        r"direct call at .(0x\w+). to .(0x\w+)", notes).groups()]
    metadata = re.search(r"metadata roots are .(0x\w+). and .(0x\w+)", notes)
    symbols["vehicleMetadata"] = int(metadata[1], 16)
    symbols["vehicleExplosionMetadata"] = int(metadata[2], 16)
    symbols["vehicleExplosionEffects"] = target
    symbols["vehicleMetadataBase"] = int(match(notes, r"metadata offset base is .(0x\w+)"), 16)
    symbols["activeExplosions"] = int(match(notes, r"active explosion table is .(0x\w+)"), 16)
    def offsets(label):
        return [int(x) for x in match(notes, label + r" .([\d,]+)").split(",")]
    members = {(r["type_name"], r["member_name"] or r["member_hash"]): int(r["offset"])
               for r in rows("deep/refl_members.tsv") if r["type_name"] in ("CVehicleTypeData", "CVehicleExplosionData")}
    model_name, vehicle_type = offsets("modelName and type offsets are")
    if model_name != members["CVehicleTypeData", "modelName"] or vehicle_type != members["CVehicleTypeData", "type"]:
        raise ValueError("Unexpected CVehicleTypeData modelName or type offset")
    registry = dict(active=offsets("tag and world position are at"),
                    slots=int(match(notes, r"active explosion table .*?with .(\d+). pointer slots")),
                    manager=offsets("sorted and dirty at"), entry=offsets("data, ready and key at"),
                    array=offsets("effect array and count are at"),
                    info=members["CVehicleTypeData", "explosionInfo"],
                    modelName=model_name,
                    vehicleType=vehicle_type,
                    tag=members["CVehicleExplosionData", "explosionTag"],
                    relative=members["CVehicleExplosionData", "571c2f90"],
                    stride=next(int(r["size"]) for r in rows("deep/refl_types.tsv") if r["name"] == "CVehicleExplosionData"))
    bounds = [int(x) for x in match(notes, r"bounds pointer chain.*?offsets .([\d,]+)").split(",")]
    data = EXE.read_bytes()
    first = pe["pe"] + 24 + struct.unpack_from("<H", data, pe["pe"] + 20)[0]
    count = struct.unpack_from("<H", data, pe["pe"] + 6)[0]
    ranges = [struct.unpack_from("<III", data, first + i*40 + 12) for i in range(count)]

    def read(va, size):
        for rva, length, start in ranges:
            offset = va - pe["preferred"] - rva
            if 0 <= offset <= length - size:
                return data[start+offset:start+offset+size]
        raise ValueError(f"No file-backed section at {va:#x}")

    op, rel = struct.unpack("<Bi", read(site, 5))
    if op != 0xe8 or site + 5 + rel != target:
        raise ValueError("Unexpected vehicle effects call")
    symbols["copyCashParameter"] = int(match(notes, r"reward copy function at .(0x\w+)"), 16)
    symbols["inventorySubmit"] = int(match(notes, r"subsequent call to .(0x\w+)"), 16)
    symbols["cashContextVtable"] = int(match(notes, r"context vtable is .(0x\w+)"), 16)
    symbols["invalidTransaction"] = int(match(notes, r"invalid transaction ID is stored at .(0x\w+)"), 16)
    sites = re.search(r"submission calls at .(0x\w+). and .(0x\w+)", notes).groups()
    for location in sites:
        call = int(location, 16)
        op, rel = struct.unpack("<Bi", read(call, 5))
        if op != 0xe8 or call + 5 + rel != symbols["inventorySubmit"]:
            raise ValueError("Unexpected inventory submission call")
    getters = dict(re.findall(r"\| (cash\w+) \| (0x\w+) \|", notes))
    if set(getters) != {"cashTotal", "cashPickupGroup", "cashSharedGroup", "cashOtherGroups"}:
        raise ValueError("Missing balance getter")
    symbols.update({name:int(addr, 16) for name, addr in getters.items()})
    cash = dict(item=int(match(LEDGER, r"### A-027 .*?item hash .(0x\w+)"), 16), sources={},
                limits=offsets("parameter limits are"), key=int(match(notes, r"cash item key is .(0x\w+)"), 16),
                component=offsets("component owner and inventory offsets are"),
                context=offsets("count and records are"), sizes=offsets("size and parameter stride are"),
                reason=int(match(notes, r"the reason is .(0x\w+)"), 16),
                template=int(match(notes, r"resolves template .(0x\w+)"), 16),
                roots=offsets("inventory offsets for shared state and root are"),
                node=offsets("slot and metadata key are"), paths=[])
    for group, line in re.findall(r"\| (pickup|shared) \| (0x[^\n]+)", notes):
        path = [int(x, 16) for x in re.findall(r"0x[0-9A-Fa-f]+", line)]
        if len(path) != 6:
            raise ValueError("Invalid cash path")
        cash["paths"].append(dict(group=group, root=path[0], steps=[path[1:3], path[3:5], [cash["key"], path[5]]]))
    if len(cash["paths"]) != 3:
        raise ValueError("Incomplete cash paths")
    symbols["transactionCatalogue"] = int(match(notes, r"transaction catalogue at .(0x\w+)"), 16)
    def keys(label):
        return [int(x, 16) for x in match(notes, label + r" .([0-9A-Fx ]+)").split()]
    cash["bank"] = dict(path=keys("shared account container path is"),
                        accounts=[[int(k, 16), int(slot, 16)] for k, slot in
                                  re.findall(r"\| account \| (0x\w+) \| (0x\w+) \|", notes)],
                        create=keys("selected creation template, child and group are"),
                        credit=keys("credit template, cash group and parameter are"),
                        table=offsets("remaining list counts are"),
                        output=offsets("base quantity, modifier count and pointer are"),
                        nested=offsets("nested output count is at")[0],
                        target=offsets("target pointer, count, scale and bias are"),
                        limits=offsets("modifier's minimum and maximum are"))
    bank = cash["bank"]
    ids = {k for k, _ in bank["accounts"]}
    if len(ids) != 8 or bank["create"][1] not in ids or len(bank["path"]) != 4:
        raise ValueError("Incomplete bank paths")
    for source, lea, key, qty, call in re.findall(
            r"\| (fixed|loot) \| (0x\w+) \| (0x\w+) \| (0x\w+) \| (0x\w+) \|", notes):
        lea, key, qty, call = (int(x, 16) for x in (lea, key, qty, call))
        op, rel = struct.unpack("<Bi", read(call, 5))
        store = read(qty, 5)
        arg = read(lea, 5)
        if (op != 0xe8 or call + 5 + rel != symbols["copyCashParameter"] or
                read(key, 6) != b"\xc7\x02" + struct.pack("<I", cash["item"]) or
                store[:4] != bytes.fromhex("c5 fa 11 42") or store[4] != 4 or
                arg[:4] != bytes.fromhex("48 8d 54 24") or arg[4] >= 128):
            raise ValueError("Unexpected cash reward path for " + source)
        name = "cashReturn_" + source
        symbols["cashRecord_" + source] = lea
        symbols[name] = call + 5
        cash["sources"][source] = dict(symbol=name, stack=arg[4] + 8, quantity=store[4],
                                        code=list(read(lea, call + 5 - lea)))
    if set(cash["sources"]) != {"fixed", "loot"}:
        raise ValueError("Incomplete cash evidence")
    symbols["shopUnlockManager"] = int(match(notes, r"constructing the manager at .(0x\w+)"), 16)
    symbols["shopPrices"] = int(match(notes, r"price catalogue is at .(0x\w+)"), 16)
    shop = dict(bankKey=int(match(notes, r"bank access key is .(0x\w+)"), 16),
                table=offsets("unlock map capacity, count, array, stride and value pointer are"),
                ready=offsets("ready byte and required bits are"),
                catalog=offsets("price table pointer, count, stride, offers and offer count are"),
                offer=offsets("offer stride, payment pointer, payment count and amount are"),
                row=offsets("row key and two additional visibility fields are"), hooks={}, returns=[])
    for name, addr, source, mask in re.findall(
            r"\| (shop\w+) \| (0x\w+) \| (script|row|purchase) \| (\d+) \|", notes):
        symbols[name] = int(addr, 16)
        shop["hooks"][name] = dict(source=source, mask=int(mask))
    if len(shop["hooks"]) != 6:
        raise ValueError("Incomplete shop predicates")
    call = int(match(notes, r"calls the mask 2 wrapper at .(0x\w+)"), 16)
    op, rel = struct.unpack("<Bi", read(call, 5))
    if op != 0xe8 or call + 5 + rel != symbols["shopScript2"]:
        raise ValueError("Unexpected bank access query")
    shop["bankReturn"] = call + 5 - pe["preferred"]
    call = int(match(notes, r"account lookup call at .(0x\w+)"), 16)
    symbols["shopAccount"] = int(match(notes, r"account lookup call at .*?targets .(0x\w+)"), 16)
    op, rel = struct.unpack("<Bi", read(call, 5))
    if op != 0xe8 or call + 5 + rel != symbols["shopAccount"]:
        raise ValueError("Unexpected account lookup")
    shop["accountReturn"] = call + 5 - pe["preferred"]
    shop["accounts"] = keys("account keys in order")
    symbols["shopCapacity"] = int(match(notes, r"inventory capacity getter is .(0x\w+)"), 16)
    shop["slotArg"] = offsets("slot at Win64 stack offset")[0]
    shop["bankLimit"] = offsets("creation account cash slot has native capacity")[0]
    for location in match(notes, r"purchase call sites are .([0-9A-Fa-fx,]+)").split(","):
        call = int(location, 16)
        op, rel = struct.unpack("<Bi", read(call, 5))
        if op != 0xe8 or call + 5 + rel != symbols["shopTransaction"]:
            raise ValueError("Unexpected shop transaction check")
        shop["returns"].append(call + 5 - pe["preferred"])
    if len(set(shop["returns"])) != 5:
        raise ValueError("Incomplete shop call sites")
    velocity = set()
    for location, destination, name in re.findall(
            r"\| (0x\w+) \| (0x\w+) \| (Comp46_\w+) \|", notes):
        site, target = int(location, 16), int(destination, 16)
        op, rel = struct.unpack("<Bi", read(site, 5))
        if op != 0xe8 or site + 5 + rel != target or symbols.setdefault(name, target) != target:
            raise ValueError("Unexpected velocity call for " + name)
        velocity.add(name)
    if velocity != {"Comp46_GetVelocity", "Comp46_GetAngularVelocity", "Comp46_SetVelocities"}:
        raise ValueError("Incomplete velocity evidence")
    for cls, name in (("CPed", "CDynamicEntity_SetPosition"), ("CVehicle", "CVehicle_SetPosition")):
        for vt in classes[cls]["vtables"]:
            slot = vt + constants["ENT_VFN_SET_POSITION"]
            if struct.unpack("<Q", read(slot, 8))[0] != symbols[name]:
                raise ValueError("Unexpected SetPosition target for " + cls)
    game_calls = dict(re.findall(r"\| (game\w+) \| (0x\w+) \|", notes))
    symbols.update({k:int(v, 16) for k, v in game_calls.items()})
    checked_game_sites = set()
    for location, destination, name in re.findall(
            r"\| (0x\w+) \| (0x\w+) \| (game\w+) \|", notes):
        site, target = int(location, 16), int(destination, 16)
        op, rel = struct.unpack("<Bi", read(site, 5))
        if op not in (0xe8, 0xe9) or site + 5 + rel != target or symbols.get(name) != target:
            raise ValueError("Unexpected gameplay call for " + name)
        checked_game_sites.add(name)
    if len(checked_game_sites) != 74:
        raise ValueError(f"Incomplete game call evidence ({len(checked_game_sites)})")
    reg_globals = set()
    for site_s, ilen_s, gname, gaddr_s in re.findall(
            r"\| (0x\w+) \| (\d+) \| (\w+) \| (0x\w+) \|", notes):
        site, ilen, gaddr = int(site_s, 16), int(ilen_s), int(gaddr_s, 16)
        raw = read(site, ilen)
        rel = struct.unpack_from("<i", raw, ilen - 4)[0]
        if site + ilen + rel != gaddr:
            raise ValueError(f"Unexpected RIP-relative global for {gname} at {site:#x}")
        symbols[gname] = gaddr
        reg_globals.add(gname)
    if len(reg_globals) != 18:
        raise ValueError(f"Incomplete registration global evidence ({len(reg_globals)})")
    registration = dict(
        veh=offsets("invId, invGuid and entity comp flags are"),
        inv=offsets("decor value and snapshot cap are"),
        hashes=keys("pvBlocked, trackerSlot, jason and lucia are"),
        trackers=keys("Stolen tracker hashes in order are"),
    )
    hud_tiers = offsets("Temperament HUD tier map for tiers two through seven is")
    if list(struct.unpack("<6I", read(0x1466289F0, 24))) != hud_tiers:
        raise ValueError("Unexpected temperament HUD tier map in .rdata")
    relationship = dict(
        state=offsets("locked and mode are"),
        table=offsets("tempFlag2 and tempFlag3 are"),
        chars=keys("playerJason and playerLucia are"),
        hudTiers=hud_tiers,
    )
    buckme = dict(
        containers=keys("checking, savings, frozen and pending are"),
        groups=keys("checking, savings and wildcard step are"),
        catalogue=offsets("vecPtr and vecCount are"),
    )
    gps_getter, gps_global, gps_slots_off = [
        int(x, 0) for x in match(notes, r"GPS manager getter, pointer global and slot array offset are .([0-9A-Fx ]+)").split()
    ]
    gps_insn = read(gps_getter, 8)
    if gps_insn[:3] != b"\x48\x8b\x05" or gps_insn[7] != 0xc3 or gps_getter + 7 + struct.unpack("<i", gps_insn[3:7])[0] != gps_global:
        raise ValueError("Unexpected g_GpsMgr getter instruction")
    symbols["g_GpsMgr"] = gps_global
    autopilot = dict(
        ctrl=offsets("pending array and pending stride are"),
        hashes=keys("desired steering and handbrake are"),
        gpsSlotsOffset=gps_slots_off,
        gps=offsets("valid flags and total distance are"),
        road=offsets("speed half-float and kind offsets are"),
        probe=offsets("handle and part offsets are"),
        nativeDrive=offsets("task tree offset and state offset are"),
        source=(HERE / "autopilot-engine.c").read_text(),
    )
    symbols["slotCatalogue"] = int(match(notes, r"slot catalogue at .(0x\w+)"), 16)
    symbols["storageOperation"] = int(match(notes, r"storage operation at .(0x\w+)"), 16)
    symbols["writerSlot"] = int(match(notes, r"writer slot at .(0x\w+)"), 16)
    symbols.update(zip(("loadJob", "loadPhase", "saveJob", "savePhase", "writerState", "writerResult"),
                       keys("writer state and writer result are at"), strict=True))
    own_attach_call, own_slot_mov, own_stolen_get, own_hist_chk = keys(
        "attach call site, slot mov site, stolen getter site and history check site are")
    ownership = offsets("listenerFn and compFlags are")
    op, rel = struct.unpack("<Bi", read(own_attach_call, 5))
    if op != 0xe8 or own_attach_call + 5 + rel != symbols["gameRegEntityAddComp"]:
        raise ValueError("Unexpected ownership component attach call")
    if read(own_slot_mov, 6) != b"\x41\xb9" + struct.pack("<I", ownership[0]):
        raise ValueError("Unexpected ownership component slot immediate")
    if read(own_stolen_get, 8) != b"\x8a\x80" + struct.pack("<I", ownership[6]) + b"\x24\x08":
        raise ValueError("Unexpected IS_VEHICLE_STOLEN flags check")
    hist_bytes = read(own_hist_chk, 31)
    if (hist_bytes[:3] != bytes([0x8b, 0x51, ownership[2]]) or
            hist_bytes[7:11] != bytes([0x48, 0x8b, 0x49, ownership[3]]) or
            hist_bytes[26:31] != bytes([0xf6, 0x44, 0x11, ownership[5], 0x02])):
        raise ValueError("Unexpected ownership history layout check")
    gameplay = dict(door=offsets("target ratio and target mode are"),
                    spawn=offsets("matrix, position and three flags are"),
                    cleanup=offsets("cleanup offsets are"),
                    doorDisabled=offsets("disabled door descriptor byte is at")[0],
                    vehicle=offsets("back pointer, flags and id are"),
                    ownership=ownership,
                    slots=offsets("title and name offsets"), phases=offsets("load end and save end phases are"))
    combat = dict(proof=offsets("invincible bit are"),
                  scriptData=offsets("stamina flag and awareness flag are"),
                  detection=offsets("active level and detection float are"),
                  stealth=offsets("detected byte and alert byte are"),
                  crime=offsets("perpetrator handle offsets are"),
                  weapon=offsets("weapon object slot and weapon pointer are"),
                  ability=offsets("salt rotation and decode rotation are"),
                  inventoryAmmo=offsets("salt and clip offsets are"))
    ability_slot, _, _, _, _, salt_rotation, decode_rotation = combat["ability"]
    if not any(r["map"].lower() == "ped" and int(r["slot"]) == ability_slot and
               r["pool_name"] == "CPedSpecialAbilityComponent" for r in rows("deep/comp_registry_typed.tsv")):
        raise ValueError("Unexpected special ability component slot")
    ability = {k: v[0] for k, v in layouts["CSpecialAbility"]["fields"].items()}
    setter = (b"\x48\x8b\x44\xc8" +                              # mov rax, [rax+rcx*8+abilities]
              bytes([layouts["CPedSpecialAbilityComponent"]["fields"]["abilities"][0]]) +
              b"\x48\x85\xc0\x74\x20" +                          # return if null
              b"\x8a\x90" + struct.pack("<I", ability["infinite_salt"]) +
              b"\xf6\xd3\xc0\xe3\x04\x80\xcb\x0f" +              # bl = (~enabled << 4) | 0xf
              b"\xc0\xc2" + bytes([salt_rotation]) +             # rol dl, salt rotation
              b"\x89\xd1\x80\xc9" + bytes([decode_rotation]) +   # cl = dl | decode rotation
              b"\xd2\xcb\x30\xd3" +                              # ror bl, cl; xor bl, dl
              b"\x88\x98" + struct.pack("<I", ability["infinite_enc"]))
    if read(symbols["gameAbilityInfinite"] + 0x18, len(setter)) != setter:
        raise ValueError("Unexpected special ability infinite flag encoder")
    unlock_mov, unlock_key, unlock_init_call, unlock_init_dst, unlock_test_call, unlock_test_dst = keys(
        "initTarget, testCall and testTarget are")
    if read(unlock_mov, 5) != b"\xba" + struct.pack("<I", unlock_key):
        raise ValueError("Unexpected gameMissionIsUnlocked stat key immediate")
    for call_va, dst_va in ((unlock_init_call, unlock_init_dst), (unlock_test_call, unlock_test_dst)):
        op, rel = struct.unpack("<Bi", read(call_va, 5))
        if op != 0xe8 or call_va + 5 + rel != dst_va:
            raise ValueError(f"Unexpected gameMissionIsUnlocked internal call at {call_va:#x}")
    def joaat_lower(text):
        h = 0
        for b in text.lower().encode("ascii"):
            h = (h + b) & 0xffffffff
            h = (h + (h << 10)) & 0xffffffff
            h ^= (h >> 6)
        h = (h + (h << 3)) & 0xffffffff
        h ^= (h >> 11)
        return (h + (h << 15)) & 0xffffffff
    arch_dir = str(TRIAGE / "archives")
    if arch_dir not in sys.path:
        sys.path.insert(0, arch_dir)
    import rpf9_decrypt
    import rpf9_extract
    with (MOD.parent / "game" / "common.rpf").open("rb") as fp:
        rpf_full, rpf_meta = rpf9_decrypt.decrypt_toc_at(fp, 0)
        rpf_rows = rpf9_extract.parse_toc_with_pos(rpf_full, rpf_meta)
        missions_xml = rpf9_extract.extract_entry(fp, 0, rpf_full, rpf_rows[267])[0].decode("utf-8")
    mission_catalogue = []
    for blk in re.findall(r'<Item\s+type="CMission">(.*?)</Item>', missions_xml, re.S):
        uidx = int(match(blk, r'<UniqueMissionIndex\s+value="(\d+)"'))
        mid = match(blk, r'<MissionId>(.*?)</MissionId>').strip()
        desc_m = re.search(r'<Description>(.*?)</Description>', blk)
        desc = desc_m.group(1).strip() if desc_m else ""
        tex_m = re.search(r'<TextureName>(.*?)</TextureName>', blk)
        tex = tex_m.group(1).strip() if tex_m else ""
        ch_m = re.search(r'_CH(\d+)_', tex)
        chapter = int(ch_m.group(1)) if ch_m else None
        mission_catalogue.append([uidx, mid, joaat_lower(mid), chapter, desc,
                                  joaat_lower(desc) if desc else 0, tex])
    if len(mission_catalogue) != 145:
        raise ValueError(f"Unexpected CMissions catalogue count ({len(mission_catalogue)})")
    blip_style_names = [line.strip() for line in (HERE / "blip-styles.txt").read_text().splitlines()
                        if line.strip() and not line.lstrip().startswith("#")]
    if len(blip_style_names) != 154:
        raise ValueError(f"Unexpected blip style count ({len(blip_style_names)})")
    blip_styles = [[joaat_lower(name), name] for name in blip_style_names]
    mission = dict(
        objectives=offsets("breadcrumbsEnabled and showObjective are"),
        container=offsets("scrStrFlags and scrStrData are"),
        quitObj=offsets("header and subHeader are"),
        thread=offsets("threadId and paused are"),
        uiMgr=offsets("qSlotsOffset and qSlotStride are"),
        cmissions=offsets("descriptionHash and textureHash are"),
        markers=offsets("nodeAlpha and nodeNext are"),
        blipExt=offsets("areaArc and areaShape are"),
        hashes=keys("quitMissionUi and skipStageUi are"),
        scripts=[
            [0x08d17348, "shared"],
            [0x0e8e47d1, "story_mission_flow"],
            [0x17ca1d94, "pause_progress_ui"],
            [0x48391b87, "Native"],
            [0xbab1b2fb, "instanced_mission_mgr"],
            [0xb5ddd565, "r0537_INT_PROLO"],
            [0x72e73a29, "r0333_INT_CHASE"],
        ],
        catalogue=mission_catalogue,
        blipStyles=blip_styles,
    )
    rep_veh_w, rep_dmg_w, rep_last_f, rep_fcnt, rep_farr, rep_emax, rep_ecur = keys(
        "fuelArray, engMaxHealth and engHealth are")
    repair = dict(
        flags=offsets("dmgFlags and dmgLastFixedMs are"),
        engine=offsets("engHealth and engDamaged are"),
        gfx=offsets("dust and grime are"),
    )
    if read(rep_veh_w, 7) != b"\x80\xa6" + struct.pack("<I", repair["flags"][0]) + b"\x7f":
        raise ValueError("Unexpected vehicle wrecked flag clear instruction")
    if read(rep_dmg_w, 4) != bytes([0x80, 0x61, repair["flags"][1], 0xfe]):
        raise ValueError("Unexpected damage wrecked flag clear instruction")
    if read(rep_last_f, 6) != b"\x89\x81" + struct.pack("<I", repair["flags"][2]):
        raise ValueError("Unexpected damage lastFixedTimeMs store instruction")
    if read(rep_fcnt, 6) != b"\x8b\x88" + struct.pack("<I", repair["engine"][0]):
        raise ValueError("Unexpected fuel tank count load instruction")
    if read(rep_farr, 7) != b"\x48\x8b\xb8" + struct.pack("<I", repair["engine"][1]):
        raise ValueError("Unexpected fuel tank array load instruction")
    if read(rep_emax, 10) != b"\xc4\xa1\x7a\x10\x84\x30" + struct.pack("<I", repair["engine"][8]):
        raise ValueError("Unexpected engine maxHealth load instruction")
    if read(rep_ecur, 10) != b"\xc4\xa1\x7a\x11\x84\x30" + struct.pack("<I", repair["engine"][9]):
        raise ValueError("Unexpected engine health store instruction")
    return dict(gameplay=gameplay, repair=repair, combat=combat, autopilot=autopilot, registration=registration, relationship=relationship, buckme=buckme, mission=mission, bounds=bounds, registry=registry, cash=cash, shop=shop, wine=wine_calls(), signatures={name: list(read(symbols[name], 24)) for name in
                ("CDynamicEntity_SetPosition", "CVehicle_SetPosition", "vehicleExplosionEffects", "copyCashParameter",
                 "inventorySubmit", "shopAccount", "shopCapacity", *game_calls, *getters, *shop["hooks"], *sorted(velocity))})


def headers():
    types, constants, enums = {}, {}, {}
    for section in ("deep", "gameplay", "input", "mods/vehicle_speed"):
        for path in sorted((TRIAGE / section / "types").glob("*.h")):
            source = path.read_text()
            cmd = ["clang", "-x", "c", "-std=c11", "-fsyntax-only", "-Wno-pragma-once-outside-header",
                   str(path), "-Xclang"]
            dump = subprocess.check_output(cmd + ["-fdump-record-layouts-complete"], text=True)
            for record in dump.split("*** Dumping AST Record Layout")[1:]:
                lines = record.strip().splitlines()
                kind, _, name = lines[0].partition("| struct ")
                if not name or name.startswith("__"):
                    continue
                if "::(unnamed" in name:
                    name = name.split("::")[0] + "Entry"
                if name.startswith("("):
                    if path.name not in name:
                        continue
                    decl = source.splitlines()[int(name.rsplit(":", 2)[1])-1]
                    alias = re.search(r"typedef struct \{.*\} (\w+);", decl)
                    if not alias:
                        continue
                    name = alias[1]
                fields = {}
                for line in lines[1:-1]:
                    field = re.fullmatch(r"\s*(\d+) \|   (\S.*?) (\w+)", line)
                    if not field or field[3].startswith(("_", "pad", "unk")):
                        continue
                    offset, ctype, key = field.groups()
                    dims = [int(n) for n in re.findall(r"\[(\d+)\]", ctype)]
                    ctype = re.sub(r"\[\d+\]", "", ctype).removeprefix("struct ")
                    if "*" in ctype or ctype.endswith("Fn") or ctype == "uintptr_t":
                        ctype = "ptr"
                    elif ctype.startswith("union gameSkelUpdateNode"):
                        ctype = "ptr"
                    elif ctype.startswith("(unnamed"):
                        ctype = name + "Entry"
                    elif ctype == "RoadNodeAddr":
                        ctype = "uint32_t"
                    ctype = ctype.removeprefix("volatile ")
                    fields[key] = [int(offset), ctype, *dims]
                if name in types:
                    name = path.stem + "." + name
                types[name] = dict(size=int(match(lines[-1], r"sizeof=(\d+)")), fields=fields,
                                   source=str(path.relative_to(MOD)))
            tree = json.loads(subprocess.check_output(cmd + ["-ast-dump=json"]))
            for decl in tree["inner"]:
                if decl["kind"] != "EnumDecl":
                    continue
                values = {}
                n = 0
                for item in decl.get("inner", []):
                    if item["kind"] != "EnumConstantDecl":
                        continue
                    expr = item
                    while "value" not in expr and expr.get("inner"):
                        expr = expr["inner"][0]
                    n = int(expr.get("value", n))
                    values[item["name"]] = n
                    n += 1
                if values:
                    enums[decl.get("name", next(iter(values)))] = values
            for key, raw in re.findall(r"^#define\s+(\w+)[ \t]+(0x[0-9A-Fa-f]+|\d+)[uUlL]*\b(?!\.)", source, re.M):
                constants[key] = int(raw, 0)
            for key, raw in re.findall(r"^#define\s+(\w+)[ \t]+(\d+\.\d+)f\b", source, re.M):
                constants[key] = float(raw)
    # P-003 explicitly overrides the padded declaration. Apply B-018, B-203 and F-055.
    engine = types["EngineSimRec"]["fields"]
    engine["revLimitMultiplier"] = engine.pop("torqueMultFrame")
    types["CVehicleShell"]["fields"]["vehicleKind"][1] = "int8_t"
    render = (TRIAGE / "deep/types/render_pipeline.h").read_text()
    phase = types["CRenderPhase"]
    for key, off in re.findall(r"^#define PHASE_(\w+)\(p\).*?\+ (0x\w+)", render, re.M):
        ty = {"ID": "int32_t", "ENABLED": "uint8_t", "DISABLED": "uint8_t"}.get(key, "ptr")
        phase["fields"][key.lower()] = [int(off, 16), ty]
    phase["size"] = phase["fields"]["id"][0] + 4
    # T-011 / T-016: _pad10 in this partial declaration is eight bytes too long.
    contents = types["CMapDataContentsView"]
    expected = int(match(LEDGER, r"\x60\+(\d+)\x60 = the CMapData,"))
    excess = contents["fields"]["mapData"][0] - expected
    for spec in contents["fields"].values():
        if spec[0] >= contents["fields"]["entities"][0] + 8:
            spec[0] -= excess
    contents["size"] -= excess
    assert contents["size"] == 304 and contents["fields"]["entitySetRecs"][0] == 184
    game = (MOD / "vspeed100/src/game.hpp").read_text()
    for key in ("Collider", "Kinematic", "Velocity", "TopSpeedPercent"):
        constants[key] = int(match(game, "k" + key + r" = (0x\w+)"), 16)
    inst = types["phInst"]["fields"]
    for key in ("Collider", "Kinematic"):
        inst[key.lower()] = [constants[key], "ptr"]
    for group in enums.values():
        if "FND_PHINST_OFF_COLLIDER" in group:
            group["FND_PHINST_OFF_COLLIDER"] = constants["Collider"]
    arch = types["fwArchetype"]["fields"]
    arch["storeFlags"] = arch.pop("modelType")
    arch["modelKey"] = [arch.pop("nameHash")[0], "uint64_t"]
    ap_src = HERE / "autopilot-engine.c"
    ap_cmd = ["clang", "-x", "c", "-std=c11", "-Wall", "-Wextra", "-Werror", "-D__FRIDA_BUILD_CHECK__",
              "-fsyntax-only", str(ap_src), "-Xclang", "-fdump-record-layouts-complete"]
    ap_dump = subprocess.check_output(ap_cmd, text=True)
    for record in ap_dump.split("*** Dumping AST Record Layout")[1:]:
        lines = record.strip().splitlines()
        _, _, name = lines[0].partition("| struct ")
        if name not in ("ApRay", "ApEnv", "ApState", "ApAStarNode", "ApHeapItem", "ApAStarScratch"):
            continue
        fields = {}
        for line in lines[1:-1]:
            field = re.fullmatch(r"\s*(\d+) \|   (\S.*?) (\w+)", line)
            if not field or field[3].startswith("_"):
                continue
            offset, ctype, key = field.groups()
            dims = [int(n) for n in re.findall(r"\[(\d+)\]", ctype)]
            ctype = re.sub(r"\[\d+\]", "", ctype).removeprefix("struct ").removeprefix("volatile ")
            if "*" in ctype:
                ctype = "ptr"
            fields[key] = [int(offset), ctype, *dims]
        types[name] = dict(size=int(match(lines[-1], r"sizeof=(\d+)")), fields=fields,
                           source=str(ap_src.relative_to(MOD)))
    assert all(k in types for k in ("ApRay", "ApEnv", "ApState", "ApAStarScratch"))
    assert types["ApState"]["fields"]["buf_probe_start"][0] == 0 and types["ApState"]["fields"]["buf_probe_end"][0] == 16
    return types, constants, enums


def profile():
    pe = image()
    layouts, constants, enums = headers()
    symbols = {k: v for k, v in constants.items() if pe["preferred"] <= v < pe["preferred"] + pe["size"]}
    names = []
    for r in rows("reconcile/final_plan.tsv"):
        name = r["new_name"] or r["current_name"]
        symbols[name] = int(r["ea"], 16)
        names.append([name, r["ea"], r["confidence"], r["decisive_ids"]])
    model = (TRIAGE / "deep/entity_model.md").read_text()
    hierarchy = (TRIAGE / "entities_pools.md").read_text().split("## 4. Class hierarchy")[1].split("## 5.")[0]
    classes = {}
    for name, value in re.findall(r"(\w+) \((0x[0-9A-F]{8})\b", hierarchy):
        classes[name] = dict(hash=value.lower(), vtables=[])
    section = LEDGER.split("### E-007 ")[1].split("- Evidence anchor:")[0]
    for name, vas in re.findall(r"\| 0x\w+ \| (\w+) [^|]+\| (0x[\w, ]+) \|", section):
        if name in classes:
            classes[name]["vtables"] = [int(x, 16) - 8 for x in vas.split(", ")]
    classes["fwExtensibleBase"]["vtables"] = [int(match(hierarchy, r"fwExtensibleBase .*?vtbl (0x\w+)"), 16)]
    assert len(classes["CVehicle"]["vtables"]) == 4 and all(c["vtables"] for c in classes.values())
    for kind in ("Vehicle", "Object"):
        key = kind + "ComponentMap"
        symbols["g_" + key] = int(match(model, key + r"\s+@(0x\w+)"), 16)
    for name, pattern in {
        "viewport": r"CViewport\*.*?xmmword_(\w+)",
        "threads": r"sm_Threads.*?qword_(\w+)",
        "threadCount": r"sm_Threads.*?count .0x(\w+)",
        "streamEngine": r"Streaming engine \| .0x(\w+)",
        "drawList": r"Draw-list manager.*?qword_(\w+)",
        "phases": r"Render-phase manager.*?qword_(\w+)",
    }.items():
        symbols[name] = int(match(ARCH, pattern), 16)
    symbols["gravityUnit"] = int(match(LEDGER, r"unit direction g/\|g\| to .xmmword_(\w+)"), 16)
    symbols["moduleCount"] = int(match((TRIAGE / "gameloop_systems.md").read_text(),
                                       r"g_strStreamingModules.*?count at .(0x\w+)"), 16)
    symbols["mapStore"] = int(match((TRIAGE / "deep/streaming_mapdata.md").read_text(),
                                    r"\| MapData \| .(0x\w+)"), 16)
    # Fields described only in prose or corrected after the headers were written.
    meta = {}
    meta["stats"] = int(match(LEDGER, r"Stat dictionary at .g_StatsMgr\+(\d+)"))
    events = (TRIAGE / "deep/types/events_reflection.h").read_text()
    for group, va, off in re.findall(r"(\d) qword_(\w+) \(\+(\d+)\)", events):
        symbols["eventGroup" + group] = int(va, 16)
        meta["activeIdx" + group] = int(off)
    meta["streamBuffer"] = int(match(LEDGER, r"\x60E\+(\d+)\x60 = active buffer index"))
    for key, pattern in {
        "seats": r"Entity_GetTransportComponent\(vh\) \+ (0x\w+)",
        "modelKey": r"modelKey = .*?arch \+ (0x\w+)",
        "modelType": r"mtype = .*?arch \+ (0x\w+)",
    }.items():
        meta[key] = int(match(model, pattern), 16)
    meta["healthBlock"] = int(match(LEDGER, r"\[\[HealthComponent\+(0x\w+)\]"), 16)
    meta["viewport"] = int(match(ARCH, r"grcViewport at .\+(0x\w+)"), 16)
    camera = ARCH.split("**camFrame**")[1].split("- Getters")[0]
    for key, label in (("position", "packed position"), ("fov", "vertical FOV"), ("cut", "cut flags")):
        meta[key] = int(match(camera, r"\+(0x\w+).\s*\| " + label), 16)
    meta["near"], meta["far"] = [int(x, 16) for x in match(camera, r"\+0x([\da-f]+/[\da-f]+).\s*\| near/far").split("/")]
    components = {k: {} for k in ("shared", "ped", "vehicle", "object")}
    for file in ("comp_registry", "comp_registry_typed"):
        for row in rows("deep/" + file + ".tsv"):
            scope = row.get("map", "shared").lower()
            idx = int(row.get("slot", row.get("typeId")))
            if row["pool_name"] and row["conf"] != "weak":
                components[scope][idx] = row["pool_name"]
    for group in enums.values():
        for key, idx in group.items():
            for prefix, scope in (("COMP_", "shared"), ("PEDC_", "ped"), ("VEHC_", "vehicle")):
                if key.startswith(prefix):
                    components[scope].setdefault(idx, key[len(prefix):])
    actions = [[int(r["hash_lc"], 16), r["name"]] for r in rows("input/scratch/actions_verified.tsv")]
    assert len(actions) == constants["SC_ACTION_COUNT"] + 1
    for record in layouts.values():
        for offset, ty, *dims in record["fields"].values():
            assert ty in layouts or ty in ("ptr", "float", "double") or re.fullmatch(r"u?int(8|16|32|64)_t", ty), ty
    commands = command_profile(pe, symbols, classes, constants, layouts)
    return dict(image=pe, layouts=layouts, symbols=symbols, constants=constants, enums=enums, commands=commands,
                offsets=meta, components=components, actions=actions, names=names, classes=classes)


def catalogues():
    yield "findings", [[m[1], m[2], LEDGER.count("\n", 0, m.start()) + 1] for m in
                       re.finditer(r"^### ([A-Z]+-\d+[a-z]?) +(.+)", LEDGER, re.M)]
    for name, path, keys in (
        ("natives", "deep/natives", "name method_hash32 type_hash64 impl name_conf registrar sig_key a5 a6"),
        ("hashes", "hashcrack/cracked", "name hash category confidence"),
        ("tasks", "deep/world_taskgraph_dag", "seq hash label entry_fn target_fn deps access"),
        ("types", "deep/refl_types", "name name_hash stub size align n_members base_ptr status"),
        ("members", "deep/refl_members", "stub offset member_hash member_name kind idx"),
    ):
        yield name, [[r[k] for k in keys.split()] for r in rows(path + ".tsv")]


def build():
    p = profile()
    compact = lambda x: json.dumps(x, separators=(",", ":"), ensure_ascii=True)
    with (HERE / "scarlett.js").open("w") as out:
        out.write("// Generated by frida/build.py. Edit the sources, then rebuild.\n")
        out.write('(() => {\n"use strict";\n')
        out.write("const PROFILE = JSON.parse(" + compact(compact(p)) + ");\n")
        out.write("const DATA = {\n")
        for key, table in catalogues():
            print(key, len(table))
            out.write(key + ": " + compact(compact(table)) + ",\n")
        out.write("};\n")
        for name in ("core", "entities", "world", "stores", "commands", "bank", "shop", "gameplay", "combat", "autopilot", "saves", "spawn", "registration", "buckme", "relationship", "mission", "api"):
            out.write((HERE / (name + ".js")).read_text() + "\n")
        out.write("})();\n")
    print(len(p["layouts"]), "layouts,", len(p["symbols"]), "symbols")


if __name__ == "__main__":
    build()
