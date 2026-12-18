#!/usr/bin/env python3
"""Merge mechanical verdicts, reviewer verdicts and coordinator overrides into one rename plan.

Precedence: coordinator_overrides > family/thunk consistency rules > reviewer batches > auto_verdicts.
Writes final_plan.tsv (every analyst name) and apply_list.tsv (only names that change).
"""
import os, re, csv, collections

D = "/media/null/ares/gta6/mod/triage/reconcile"
COLS = ["ea", "current_name", "verdict", "new_name", "evidence_class", "confidence", "decisive_ids", "reason"]

def read(path):
    with open(path, newline="") as fh:
        r = csv.reader(fh, delimiter="\t")
        hdr = next(r)
        return [dict(zip(hdr, row + [""] * (len(hdr) - len(row)))) for row in r if row]

plan = {}
src = {}
# 1. mechanical
for r in read(os.path.join(D, "auto_verdicts.tsv")):
    v = r["verdict"]
    nn = ""
    if v == "HEDGE":
        nn = r["name"] + "_maybe"
    elif v == "REVERT-OR-HEDGE":
        v, nn = "HEDGE", r["name"] + "_maybe"
    plan[r["ea"].upper()] = dict(ea=r["ea"], current_name=r["name"], verdict=v, new_name=nn,
                                 evidence_class="", confidence="", decisive_ids=r["ledger_ids"],
                                 reason="mechanical: " + r["reason"])
    src[r["ea"].upper()] = "auto"
# 2. reviewer batches
for i in range(1, 5):
    for r in read(os.path.join(D, "verdicts_batch_%d.tsv" % i)):
        k = r["ea"].upper()
        plan[k] = {c: r.get(c, "") for c in COLS}
        src[k] = "batch%d" % i
# 3. coordinator overrides
for r in read(os.path.join(D, "coordinator_overrides.tsv")):
    k = r["ea"].upper()
    plan[k] = {c: r.get(c, "") for c in COLS}
    src[k] = "coordinator"

# 4. consistency rules ---------------------------------------------------------------
def hedge(k, why):
    p = plan[k]
    base = p["new_name"] if p["verdict"] == "RENAME-TO" and p["new_name"] else p["current_name"]
    if re.search(r"(_maybe|_cand|_guess)$", base):
        return
    p["verdict"], p["new_name"] = "HEDGE", base + "_maybe"
    p["reason"] = (p["reason"] + " | consistency: " + why).strip(" |")
    src[k] += "+family"

families = [
    # GameplayMarker*: single disputed crack 0x7C23DF44 (M-008 medium)
    (re.compile(r"GameplayMarker", re.I), "GameplayMarker class name rests on disputed crack 0x7C23DF44 (M-008 medium)"),
    # vehicle component accessors whose class name is a plausible crack only (C-001/D-005);
    # Occupant and HandlingData are excluded: behaviour corroborates them (D-010, C-003)
    (re.compile(r"^(j_)*Vehicle_Get(?!Occupant|HandlingData)\w*Component", re.I), "vehicle component class names inherit D-005 plausible crack (C-001)"),
    (re.compile(r"^(j_)*VehicleEngine_", re.I), "engine component name is a plausible crack (C-001/C-008)"),
    # fwui blip class prefix (M-003 medium)
    (re.compile(r"fwuiBlip", re.I), "fwui blip class name is medium (M-003)"),
    # script route pair (N-007 script-facing medium)
    (re.compile(r"^(j_)*ScriptRoute_(?!Request$)", re.I), "script-facing role of the route API is medium (N-007)"),
]
for k, p in plan.items():
    for rx, why in families:
        if rx.search(p["current_name"]) and p["verdict"] in ("KEEP", ""):
            hedge(k, why)

# thunks follow their target's final name
final_by_old = {p["current_name"]: (p["new_name"] if p["verdict"] in ("HEDGE", "RENAME-TO", "REVERT") and p["new_name"] else p["current_name"]) for p in plan.values()}
for k, p in plan.items():
    m = re.match(r"^((?:j_)+)(.*?)(_\d+)?$", p["current_name"])
    if not m:
        continue
    prefix, stem, dup = m.group(1), m.group(2), m.group(3) or ""
    if stem in final_by_old and final_by_old[stem] != stem:
        want = prefix + final_by_old[stem] + dup
        if want != p["current_name"]:
            p["verdict"], p["new_name"] = "RENAME-TO", want
            p["reason"] = (p["reason"] + " | thunk follows target").strip(" |")
            src[k] += "+thunk"
    elif stem in final_by_old and p["verdict"] in ("HEDGE", "RENAME-TO") and final_by_old[stem] == stem:
        # target kept unchanged -> thunk keeps its name too
        p["verdict"], p["new_name"] = "KEEP", ""
        p["reason"] = (p["reason"] + " | thunk follows target (target kept)").strip(" |")
        src[k] += "+thunk"

# ------------------------------------------------------------------------------------
cnt = collections.Counter()
with open(os.path.join(D, "final_plan.tsv"), "w") as fh:
    fh.write("\t".join(COLS + ["source"]) + "\n")
    for k in sorted(plan, key=lambda x: int(x, 16)):
        p = plan[k]
        cnt[p["verdict"]] += 1
        fh.write("\t".join([p.get(c, "").replace("\t", " ") for c in COLS] + [src[k]]) + "\n")
changes = [p for p in plan.values() if p["verdict"] in ("HEDGE", "RENAME-TO", "REVERT") and p["new_name"] and p["new_name"] != p["current_name"]]
names_after = collections.Counter(
    (p["new_name"] if p in changes else p["current_name"]) for p in plan.values())
dups = [n for n, c in names_after.items() if c > 1]
with open(os.path.join(D, "apply_list.tsv"), "w") as fh:
    fh.write("ea\told_name\tnew_name\tverdict\tdecisive_ids\n")
    for p in sorted(changes, key=lambda p: int(p["ea"], 16)):
        fh.write("\t".join([p["ea"], p["current_name"], p["new_name"], p["verdict"], p["decisive_ids"]]) + "\n")
print("verdicts:", dict(cnt))
print("changes to apply:", len(changes), "by kind:", dict(collections.Counter(p["verdict"] for p in changes)))
print("name collisions after plan:", dups)
print("missing from plan vs session_names:", end=" ")
sn = [l.split("\t")[1].upper() for l in open(os.path.join(D, "session_names.tsv")).read().splitlines()[1:]]
print(sorted(set(sn) - set(plan)))
