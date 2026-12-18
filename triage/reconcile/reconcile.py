#!/usr/bin/env python3
"""Reconcile IDB user names against the findings ledger.

Inputs (read-only):
  triage/reconcile/idb_user_names.tsv   -- export of every user-named address in the live IDB
  ext/early_xmas/game_scarlett_master.exe.c -- offline dump = names present before this session
  findings.md                            -- the ledger
Outputs (this folder only):
  session_names.tsv, ledger_entries.tsv, summary.txt
"""
import re, sys, os, collections

MOD = "/media/null/ares/gta6/mod"
OUT = os.path.join(MOD, "triage/reconcile")
DUMP = "/media/null/ares/gta6/ext/early_xmas/game_scarlett_master.exe.c"

# ---------- baseline names from the dump ----------
base = {}
fn_re = re.compile(r"^// --- End Function: (.+) \(0x([0-9A-Fa-f]+)\) ---")
d_re = re.compile(r"^// D\(0x([0-9A-Fa-f]+) (\S+)\)")
with open(DUMP, "r", errors="replace") as fh:
    for line in fh:
        if line.startswith("// --- End Function: "):
            m = fn_re.match(line)
            if m:
                base[int(m.group(2), 16)] = m.group(1)
        elif line.startswith("// D(0x"):
            m = d_re.match(line)
            if m:
                base.setdefault(int(m.group(1), 16), m.group(2))

AUTO = re.compile(r"^(sub|loc|nullsub|j_sub|unk|byte|word|dword|qword|xmmword|ymmword|off|stru|flt|dbl|asc|a[A-Z]|jpt|def|algn|locret|funcs)_[0-9A-Fa-f]+")
def is_auto(n):
    return n is None or bool(AUTO.match(n))

# ---------- IDB export ----------
idb = []
with open(os.path.join(OUT, "idb_user_names.tsv"), errors="replace") as fh:
    next(fh)
    for line in fh:
        p = line.rstrip("\n").split("\t")
        if len(p) < 5:
            p += [""] * (5 - len(p))
        idb.append((int(p[0], 16), p[1], int(p[2]), p[3], p[4]))

# ---------- ledger ----------
text = open(os.path.join(MOD, "findings.md"), errors="replace").read()
hdr = re.compile(r"^### ([A-Z])-(\d{3})\s+(.*)$", re.M)
heads = list(hdr.finditer(text))
entries = []
seen = collections.Counter()
for i, m in enumerate(heads):
    body = text[m.end(): heads[i + 1].start() if i + 1 < len(heads) else len(text)]
    # stop at a section header
    cut = re.search(r"^## ", body, re.M)
    if cut:
        body = body[:cut.start()]
    eid = "%s-%s" % (m.group(1), m.group(2))
    seen[eid] += 1
    key = eid if seen[eid] == 1 else eid + "b"  # K-012 duplicate -> K-012b (F-031)
    a = re.search(r"Date / author:\s*(.*)", body)
    entries.append(dict(id=key, title=m.group(3).strip(), body=body,
                        author=(a.group(1).strip() if a else "")))
byid = {e["id"]: e for e in entries}

# supersession: later entry names an earlier one as superseded / corrected / withdrawn
sup_re = re.compile(r"(?:[Ss]upersed\w*|[Cc]orrect\w*|[Ww]ithdraw\w*|[Rr]etract\w*|[Ff]alsif\w*|replac\w*|wrong|overclaim)[^.\n]{0,80}?\b([A-Z]-\d{3})\b")
superseded = collections.defaultdict(set)   # old id -> {new ids}
for e in entries:
    head = e["title"] + "\n" + e["body"]
    for m in sup_re.finditer(head):
        old = m.group(1)
        if old != e["id"][:5]:
            superseded[old].add(e["id"])
# explicit superseded-conclusions table in ARCHITECTURE.md §12
arch = open(os.path.join(MOD, "ARCHITECTURE.md"), errors="replace").read()

# coordinator verification entries (F-028 .. ) -> ids they confirm
verif = {}
for e in entries:
    if e["id"].startswith("F-") and int(e["id"][2:5]) >= 28:
        verif[e["id"]] = e

CONF = re.compile(r"\b(high|medium|low|plausible)\b", re.I)
def line_conf(line):
    c = [x.lower() for x in CONF.findall(line)]
    return c

RANK = {"high": 3, "medium": 2, "plausible": 2, "low": 1}
def entry_levels(body):
    m = re.search(r"Interpretation(.*?)(?:\n- Falsify|\Z)", body, re.S)
    seg = m.group(1) if m else body
    lv = [x for x in line_conf(seg)]
    return lv

def addr_forms(ea):
    h = "%X" % ea
    return [h.lower(), h]

def find_refs(ea, name):
    """Return list of (entry_id, line_conf_levels, entry_levels) for entries citing ea or name."""
    h = ("%x" % ea)
    pat = re.compile(r"(?<![0-9A-Fa-f])(?:0x)?" + h + r"(?![0-9A-Fa-f])", re.I)
    npat = re.compile(r"(?<![A-Za-z0-9_])" + re.escape(name) + r"(?![A-Za-z0-9_])") if len(name) >= 6 else None
    refs = []
    for e in entries:
        b = e["title"] + "\n" + e["body"]
        hit_lines = []
        for ln in b.split("\n"):
            if pat.search(ln) or (npat and npat.search(ln)):
                hit_lines.append(ln)
        if hit_lines:
            lc = []
            for ln in hit_lines:
                lc += line_conf(ln)
            refs.append((e["id"], lc, entry_levels(e["body"])))
    return refs

TAG = re.compile(r"\[([A-Z])-(\d{3})")
HEDGE = re.compile(r"(_maybe|_cand|_guess|_probably|_likely|_plausible|_unverified|_unk|Maybe|Candidate|_q$|_\?)", re.I)

SYSNAME = re.compile(r"^(def_|jpt_|\?|\$unwind\$|\$pdata\$|\$chain\$|__|_[a-z_])")
def is_system(ea, name, b, isf):
    """IDA/compiler/import names that are not analyst work."""
    if SYSNAME.match(name):
        return True
    if b is None and not isf and 0x146792490 <= ea < 0x1467A0000:
        return True   # import thunks / unwind area in .idata/.rdata head
    return False

system_skipped = 0
rows = []
names_by = {}
for ea, name, isf, fc, c in idb:
    names_by[name] = ea
for ea, name, isf, fc, c in idb:
    b = base.get(ea)
    session = (b is None) or (b != name)
    if not session:
        continue
    if is_system(ea, name, b, isf):
        system_skipped += 1
        continue
    origin = "new" if (b is None or is_auto(b)) else "renamed_existing"
    if b is None and not isf:
        origin = "new-data"   # data name absent from dump D() lines: may predate session
    cm = fc + " " + c
    tags = sorted(set("%s-%s" % t for t in TAG.findall(cm)))
    # thunks named j_X inherit evidence from X
    tgt = name
    while tgt.startswith("j_"):
        tgt = tgt[2:]
    if tgt != name and tgt in names_by:
        refs = find_refs(names_by[tgt], tgt)
        origin_thunk = True
    else:
        refs = find_refs(ea, name)
        origin_thunk = False
    ids = [r[0] for r in refs]
    vids = [i for i in ids if i in verif]
    # confidence
    lcs = [x for r in refs if r[0] not in verif for x in r[1]]
    els = [x for r in refs if r[0] not in verif for x in r[2]]
    best_line = max((RANK[x] for x in lcs), default=0)
    best_ent = max((RANK[x] for x in els), default=0)
    min_ent = min((RANK[x] for x in els), default=0)
    sup = sorted(set(i for i in ids if i in superseded))
    hedged = bool(HEDGE.search(name))
    rows.append(dict(ea=ea, name=name, base=b or "", isf=isf, origin=origin, tags=tags,
                     ids=ids, vids=vids, best_line=best_line, best_ent=best_ent,
                     min_ent=min_ent, sup=sup, hedged=hedged, thunk=origin_thunk))

# ---------- tiering ----------
def tier(r):
    cited = bool(r["ids"])
    if r["origin"] == "renamed_existing":
        return "R0-overwrote-pre-existing-name"
    if r["vids"]:
        return "T1-coordinator-verified"
    if not cited and not r["tags"]:
        return "T4-no-ledger-evidence"
    if not cited and r["tags"]:
        return "T4-tag-only(no-ledger-citation)"
    conf = r["best_line"] or r["min_ent"]   # conservative: unlabeled line -> weakest level in entry
    supered_only = r["sup"] and all(i in r["sup"] for i in r["ids"])
    if supered_only:
        return "T3-only-cited-by-superseded-entries"
    if conf >= 3 and not r["hedged"]:
        return "T2-high"
    if conf >= 3 and r["hedged"]:
        return "T2-high(hedged-name;may drop suffix)"
    if conf == 2 and r["hedged"]:
        return "T3-medium(hedged-name;ok)"
    if conf == 2:
        return "T3-medium(UNHEDGED;add suffix)"
    if conf == 1:
        return "T4-low"
    return "T3-cited-no-confidence-label"

cnt = collections.Counter()
with open(os.path.join(OUT, "session_names.tsv"), "w") as fh:
    fh.write("tier\tea\tname\tbaseline\tis_func\tledger_ids\tverified_by\tline_conf\tentry_conf_max\tentry_conf_min\tsuperseded_ids\tcomment_tags\n")
    inv = {3: "high", 2: "medium", 1: "low", 0: ""}
    for r in sorted(rows, key=lambda r: (tier(r), r["ea"])):
        t = tier(r) + ("[thunk]" if r["thunk"] else "") + ("[new-data]" if r["origin"] == "new-data" else "")
        cnt[t] += 1
        fh.write("\t".join([t, "0x%X" % r["ea"], r["name"], r["base"], str(r["isf"]),
                            ",".join(r["ids"]), ",".join(r["vids"]), inv[r["best_line"]],
                            inv[r["best_ent"]], inv[r["min_ent"]], ",".join(r["sup"]),
                            ",".join(r["tags"])]) + "\n")

with open(os.path.join(OUT, "ledger_entries.tsv"), "w") as fh:
    fh.write("id\tauthor\tlevels\tsuperseded_by\ttitle\n")
    for e in entries:
        lv = collections.Counter(entry_levels(e["body"]))
        fh.write("\t".join([e["id"], e["author"][:60], " ".join("%s:%d" % kv for kv in sorted(lv.items())),
                            ",".join(sorted(superseded.get(e["id"][:5], []))), e["title"][:140]]) + "\n")

# workstream prefixes citing each name and name-collision check
ws = collections.Counter()
for r in rows:
    for p in sorted(set(i[0] for i in r["ids"])):
        ws[p] += 1
lower = collections.defaultdict(list)
for r in rows:
    lower[re.sub(r"(_\d+|_[0-9A-F]{6,})$", "", r["name"]).lower()].append(r)
with open(os.path.join(OUT, "name_collisions.tsv"), "w") as fh:
    fh.write("stem\tcount\taddresses\n")
    for k, v in sorted(lower.items()):
        if len(v) > 1:
            fh.write("%s\t%d\t%s\n" % (k, len(v), ",".join("0x%X=%s" % (x["ea"], x["name"]) for x in v)))

pre_user = sum(1 for ea, n, *_ in idb if base.get(ea) == n)
lines = ["IDB user names: %d" % len(idb),
         "unchanged from pre-session dump: %d" % pre_user,
         "differs from dump but IDA/compiler/import name (skipped): %d" % system_skipped,
         "session-made or session-changed (analyst names): %d" % len(rows),
         "ledger entries parsed: %d (ids with supersession notes: %d)" % (len(entries), len(superseded)), ""]
for t, n in sorted(cnt.items()):
    lines.append("%-45s %d" % (t, n))
lines.append("")
lines.append("names cited per workstream prefix: " + " ".join("%s:%d" % kv for kv in sorted(ws.items())))
open(os.path.join(OUT, "summary.txt"), "w").write("\n".join(lines) + "\n")
print("\n".join(lines))
