#!/usr/bin/env python3
"""Assemble world_taskgraph_dag.tsv from the builder trace (wtg_nodes_raw.tsv), the offline dump and IDB global refs.

usage: make_dag.py RAW_TSV GLOB_REFS_TSV OUT_TSV
- RAW_TSV: idascript walk of WorldTaskGraph_Build 0x141F128F0 (one row per node-creating call, in code order).
- Target fn: first non-helper call inside the task closure (offline dump, same binary sha256 e95020b2...).
- pools/globals: IDB xrefs of the target fn (depth 0) to tagged globals (glob_refs.tsv).
- The 23 data-driven descriptor nodes created by sub_141C1A620 (registry qword_1480129E8, ctor sub_145A621A0)
  are inserted at that call's position with their static dependency hashes (funcs_141C1A6E6[type]).
Labels are behavioural (B) or from an identified singleton (S); confidence is in the label text.
"""
import sys, re, mmap, collections

raw, grefs, out = sys.argv[1:4]
DUMP = "/media/null/ares/gta6/ext/early_xmas/game_scarlett_master.exe.c"
HELPERS = {"sub_144E6A4B0", "sub_1452E6D40", "sub_144E6A930", "sub_144F7B6A0", "sub_1402B5780", "sub_1400B0620"}

fh = open(DUMP, "rb")
mm = mmap.mmap(fh.fileno(), 0, access=mmap.ACCESS_READ)
def body(name):
    a = name.replace("sub_", "")
    off = mm.find((" (0x%s) ---" % a).encode())
    if off < 0:
        return ""
    off = mm.rfind(b"\n", 0, off) + 1
    end = mm.find(b"\n// --- End Function", off)
    return mm[off:end].decode("utf-8", "replace")
def target(fn):
    b = body(fn)
    for c in re.findall(r"\b(sub_[0-9A-F]{9})\(", b):
        if c != fn and c not in HELPERS:
            return c
    return fn
def globs_in(fn):
    return sorted(set(re.findall(r"\b(qword_14[0-9A-F]{7})\b", body(fn))))

gmap = collections.defaultdict(set)
for line in open(grefs):
    p = line.rstrip("\n").split("\t")
    if len(p) == 2 and p[0]:
        gmap["sub_%09X" % (int(p[0]) if p[0].isdigit() else int(p[0], 16))].add(p[1])

adj = collections.defaultdict(list)
for line in open("/media/null/ares/gta6/mod/triage/deep/gap/cg_edges.tsv"):
    a, b = line.rstrip("\n").split("\t")
    if b.startswith("sub_"):
        adj[a].append(b)
POOLS = {"g_PedPool", "g_VehiclePool", "g_ObjectPool", "g_EntityPoolsByType", "g_LocalPlayerPed"}
def pools_near(fn, depth=2):
    """Pool globals referenced by fn (tag @0) or by its callees up to depth (tag @d)."""
    seen = {fn: 0}; frontier = [fn]; found = {}
    for d in range(depth + 1):
        nf = []
        for a in frontier:
            for g in gmap.get(a, ()):
                if g in POOLS:
                    found.setdefault(g, d)
            for b in adj.get(a, ()):
                if b not in seen and len(seen) < 400:
                    seen[b] = d + 1; nf.append(b)
        frontier = nf
    return ["%s@%d" % (g.replace("g_", ""), d) for g, d in sorted(found.items(), key=lambda kv: kv[1])]

SINGLETON = {  # identified by skeleton init/shutdown writer (tree.md) or prior ledger entries
    "qword_14ABBF348": "physics level (Q-012)",
    "qword_14A922BD8": "CInventoryManager",
    "qword_14A922F98": "CStatsMgr",
    "qword_149AA53B0": "EDUPInterface",
    "qword_14A9B3E18": "mgr skel 0x26403150 (0x401B0 B)",
    "qword_14A922BE0": "mgr skel 0x5CC1A8AE",
    "qword_14A02DF80": "mgr skel 0xB45956DD",
    "qword_149FEEFC8": "mgr skel 0x6CAFA949",
    "qword_14AB56E30": "mgr skel 0x9B18E81E (next to g_LocalPlayerPed)",
    "qword_1498F6A00": "task graph #2 (0xBB0 B, ctor sub_145C47210)",
    "qword_14A02DFB8": "world graph (self)",
    "qword_149975A40": "mgr 0x8078 B (ctor sub_141C7B900)",
    "qword_14AB760A0": "mgr 0x758 B (ctor sub_145A883B0)",
    "qword_14A210CB0": "mgr written by skel 0x3D331E4D / CRoadNetwork paths (ambiguous; ctor sub_145B7AF40)",
    "qword_149E39E10": "mgr skel 0xD1C6A9AF",
}
MANUAL = {
    13: "B: join counter graph+2056 -> fire gate node graph[+2000]",
    45: "B: if paused/flags fire gate node, else per-frame work on qword_149FEEFC8+336",
    50: "B: sub_140CDD0A0(mgr, graph, graph[+2004]) + arm graph+2064 closure (sub-schedule)",
    55: "B: sub_140B7A920(mgr 149975A40) then join graph+2072 -> fire gate graph[+2008]",
    115: "B: re-arm gate closures graph+2080/+2096",
    117: "B: (not paused) sub_144D9D900(mgr 149975A40); join counter -> gate",
    121: "B: re-arm gate closure graph+2112",
    123: "B: join graph+2120 -> fire gate graph[+2020]",
    164: "B: fire task-graph#2 gate node qword_1498F6A00[+2068]",
    137: "B: sub_142097980(task graph #2)",
    126: "B: instantiate 23 data-driven descriptor nodes (registry qword_1480129E8): scene-update phases + camera",
    10: "B: sub_1427C00D0 creates 3 nodes (hashes 112ac8a3,dbe3024b,8f6441f7)",
    198: "B: final node of the graph (sub_1421C2730; work sub_1421C2E00/E20)",
}
DESC = [  # type, hash, has_job_record, entry, phase/role, deps(hash)
    (0, "3abe40db", 0, "sub_14073C4A0", "scene-update phase 0 (inline, sub_14073C5A0(list,0))", ""),
    (1, "7a65d31c", 0, "sub_14073C490", "sub_14073C810(qword_14AB5D090)", ""),
    (2, "3ba628d4", 0, "sub_14073C4E0", "5 serial calls 14073C520..730", "7a65d31c"),
    (3, "010ca09b", 1, "sub_14062EB50", "scene-update phase 1 parallel-for (5 chunks)", "3abe40db,3ba628d4,f674ee6a"),
    (4, "74a07d9e", 1, "sub_140A88410", "sub_140A88430", "3ba628d4"),
    (5, "3d2de183", 0, "sub_14089B7C0", "uses graph+1128", "010ca09b,bf22148a,74a07d9e"),
    (6, "557f8772", 1, "sub_14062EB90", "scene-update phase 2 parallel-for (3 chunks)", "010ca09b,3d2de183"),
    (7, "1f562522", 0, "sub_14031EC80", "not paused: qword_149A62DF0 update", "557f8772"),
    (8, "29a98567", 1, "sub_1407D35E0", "scene-update phase 3 (1 chunk) unless +3110 flag", "1f562522"),
    (9, "e843683e", 1, "sub_1407FFA40", "scene-update phase 4 parallel-for (3 chunks)", "29a98567,1f562522"),
    (10, "6dc0de46", 0, "sub_14013EEB0", "sub_144FFF4D0", "29a98567,e843683e"),
    (11, "10c694cf", 1, "sub_140977620", "scene-update phase 6 parallel-for (10 chunks) after sub_145431420", "6dc0de46"),
    (12, "c6d8e289", 0, "sub_14594AF20", "sub_141C728D0 (sub_142009510 -> sub_141F95B30)", ""),
    (13, "d81c6e52", 1, "sub_140BA31B0", "parallel job sub_145487FF0", "c6d8e289,10c694cf"),
    (14, "ddb0ddb9", 1, "sub_14082C4B0", "parallel job sub_1453F1760", "d81c6e52"),
    (15, "8fbb1e84", 1, "sub_140BAABA0", "parallel job sub_145488690", "d81c6e52"),
    (16, "1717201e", 1, "sub_1407FFAC0", "scene-update phase 7 parallel-for (5 chunks)", "d81c6e52,8fbb1e84"),
    (17, "0f43c28e", 0, "sub_140356730", "sub_1452102E0: pool walk qword_149A631F0 unless +3110", "1717201e"),
    (18, "0ff7848c", 0, "sub_140737730", "vfn+64 over list qword_148012930", "0f43c28e,ddb0ddb9,6c677f0d"),
    (19, "6fdb0ce0", 1, "sub_14082C4F0", "parallel job sub_1453F1820", "0ff7848c"),
    (20, "97cf1cdb", 0, "sub_140C6C5A0", "CAMERA A: vfn+72 over qword_148012930 list, sub_14089B8F0, camManager_Update(1)", "6fdb0ce0"),
    (21, "fe1a91a4", 0, "sub_143238A80", "CAMERA B: camManager_Update(0)", "97cf1cdb"),
    (22, "3ea94f62", 0, "sub_140A811E0", "CAMERA C: rendered-camera snapshot (sub_140A81940/270/200/3F0)", "97cf1cdb,fe1a91a4"),
]

rows = [l.rstrip("\n").split("\t") for l in open(raw)][1:]
o = open(out, "w")
o.write("# World task graph (qword_14A02DFB8) node creations in WorldTaskGraph_Build 0x141F128F0 code order, plus the\n"
        "# 23 descriptor nodes instantiated at seq 126. Code order is a valid serial order (all explicit deps point to\n"
        "# earlier nodes); actual concurrency comes from access-conflict edges computed at finalize (runtime probe L-016).\n"
        "# Columns: seq, call_ea, kind, hash, entry_fn, target_fn, singletons, pools, deps_by_hash, access_decls, label\n")
o.write("seq\tcall_ea\tkind\thash\tentry_fn\ttarget_fn\tsingletons\tpools\tdeps\taccess\tlabel\n")
for r in rows:
    r += [""] * (8 - len(r))
    i, cea, kind, h, fn, obj, extra, decl = r[:8]
    i = int(i)
    if kind == "task" or kind == "task2":
        tf = target(fn) if fn.startswith("sub_") else fn
        sing = globs_in(fn) + [g for g in globs_in(tf) if g not in globs_in(fn)] if tf.startswith("sub_") else []
    elif kind.startswith("sys"):
        tf = extra.split(",")[0] if extra else fn
        sing = []
    else:
        tf, sing = fn, []
    sing = [s for s in sing if s in SINGLETON]
    pools = pools_near(tf)
    if i in MANUAL:
        label = MANUAL[i]
    elif kind.startswith("sys"):
        label = "B: per-entity system over %s (update %s, invoke %s)" % (
            "/".join(pools) or "pool?", tf, extra.split(",")[1] if "," in extra else "?")
    elif kind == "marker":
        label = "B: empty marker node (sub_140004870 returns 1); dependency anchor"
    elif kind == "sync":
        label = "B: sync node sub_1421C25A0 (access id 36; flag 0x800 when dl=1)"
    elif kind == "subgraph":
        label = "B: nested subgraph node sub_1421C30D0"
    elif sing:
        label = "S: " + "; ".join(SINGLETON[s] for s in sing)
    elif pools:
        label = "B: touches " + ",".join(pools)
    else:
        label = "?"
    o.write("%d\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n" % (
        i, cea, kind, h, fn, tf, ",".join(sing), ",".join(pools), "", decl, label))
    if i == 126:
        for t, dh, job, entry, role, deps in DESC:
            o.write("126.%02d\t141f1fbbe\tdesc:type%d%s\t%s\t%s\t%s\t\t%s\t%s\t\t%s\n" % (
                t, t, "+job" if job else "", dh, entry, entry, ",".join(pools_near(entry, 3)), deps, "B: " + role))
o.close()
print("ok")
