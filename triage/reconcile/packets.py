#!/usr/bin/env python3
"""Build adjudication packets for names whose confidence cannot be read mechanically.

Reads session_names.tsv + findings.md (+ idb_user_names.tsv for comments).
Writes packets/batch_N.md (one per reviewer) and auto_verdicts.tsv for the mechanical cases.
"""
import re, os, collections

MOD = "/media/null/ares/gta6/mod"
OUT = os.path.join(MOD, "triage/reconcile")
text = open(os.path.join(MOD, "findings.md"), errors="replace").read()
hdr = re.compile(r"^### ([A-Z])-(\d{3})\s+(.*)$", re.M)
heads = list(hdr.finditer(text))
ent = {}
seen = collections.Counter()
for i, m in enumerate(heads):
    body = text[m.end(): heads[i + 1].start() if i + 1 < len(heads) else len(text)]
    cut = re.search(r"^## ", body, re.M)
    if cut:
        body = body[:cut.start()]
    eid = "%s-%s" % (m.group(1), m.group(2))
    seen[eid] += 1
    ent[eid if seen[eid] == 1 else eid + "b"] = (m.group(3).strip(), body)

cm = {}
with open(os.path.join(OUT, "idb_user_names.tsv"), errors="replace") as fh:
    next(fh)
    for line in fh:
        p = line.rstrip("\n").split("\t") + ["", "", "", "", ""]
        cm[int(p[0], 16)] = (p[3] + " " + p[4]).strip(" |")

rows = []
with open(os.path.join(OUT, "session_names.tsv")) as fh:
    cols = next(fh).rstrip("\n").split("\t")
    for line in fh:
        rows.append(dict(zip(cols, line.rstrip("\n").split("\t"))))

def mech(r):
    """Return (verdict, reason) for mechanically decidable rows, else None."""
    t = r["tier"]
    lc, mx, mn = r["line_conf"], r["entry_conf_max"], r["entry_conf_min"]
    hedged = bool(re.search(r"(_maybe|_cand|_guess|_probably|_likely|_plausible|_unverified)", r["name"], re.I))
    if t.startswith("T1"):
        return ("KEEP", "coordinator-verified: " + r["verified_by"])
    if t.startswith("T3-only-cited-by-superseded"):
        return None
    if lc == "high":
        return ("KEEP", "citing line labelled high")
    if lc == "medium":
        return ("KEEP-HEDGED" if hedged else "HEDGE", "citing line labelled medium")
    if lc == "low":
        return ("REVERT-OR-HEDGE", "citing line labelled low")
    if mx and mx == mn:
        if mx == "high":
            return ("KEEP", "entry uniformly high")
        if mx == "medium":
            return ("KEEP-HEDGED" if hedged else "HEDGE", "entry uniformly medium")
        if mx == "low":
            return ("REVERT-OR-HEDGE", "entry uniformly low")
    return None

auto, review = [], []
for r in rows:
    m = mech(r)
    if m:
        auto.append((r, m))
    else:
        review.append(r)

with open(os.path.join(OUT, "auto_verdicts.tsv"), "w") as fh:
    fh.write("verdict\treason\tea\tname\tledger_ids\n")
    for r, (v, why) in auto:
        fh.write("\t".join([v, why, r["ea"], r["name"], r["ledger_ids"]]) + "\n")

def ctx(eid, ea, name):
    title, body = ent.get(eid, ("?", ""))
    h = ea[2:].lower().lstrip("0")
    pat = re.compile(r"(?<![0-9a-f])(?:0x)?0*" + h + r"(?![0-9a-f])", re.I)
    stem = name
    while stem.startswith("j_"):
        stem = stem[2:]
    npat = re.compile(r"(?<![A-Za-z0-9_])" + re.escape(stem) + r"(?![A-Za-z0-9_])") if len(stem) >= 6 else None
    hits = [ln.strip() for ln in body.split("\n") if pat.search(ln) or (npat and npat.search(ln))]
    m = re.search(r"(- Interpretation.*?)(?:\n- Falsify|\Z)", body, re.S)
    interp = m.group(1).strip() if m else ""
    if len(interp) > 1500:
        interp = interp[:1500] + " …[truncated]"
    out = ["  - **%s** — %s" % (eid, title[:160])]
    for h_ in hits[:6]:
        out.append("    - cites: " + h_[:600])
    out.append("    - interpretation: " + interp.replace("\n", " ")[:1500])
    return "\n".join(out)

review.sort(key=lambda r: int(r["ea"], 16))
N = 4
batches = [review[i::N] for i in range(N)]
os.makedirs(os.path.join(OUT, "packets"), exist_ok=True)
for bi, b in enumerate(batches):
    parts = ["# Rename adjudication packet %d (%d names)\n" % (bi + 1, len(b))]
    for r in b:
        ea = int(r["ea"], 16)
        parts.append("## %s `%s` (baseline `%s`, func=%s, tier=%s)" % (r["ea"], r["name"], r["baseline"] or "-", r["is_func"], r["tier"]))
        c = cm.get(ea, "")
        if c:
            parts.append("- IDB comment: " + c[:400])
        ids = [i for i in r["ledger_ids"].split(",") if i]
        if r["superseded_ids"]:
            parts.append("- superseded entries among citations: " + r["superseded_ids"])
        if not ids:
            parts.append("- no ledger entry cites this address or name")
        for i in ids[:6]:
            parts.append(ctx(i, r["ea"], r["name"]))
        parts.append("")
    open(os.path.join(OUT, "packets", "batch_%d.md" % (bi + 1)), "w").write("\n".join(parts) + "\n")

c = collections.Counter(v for _, (v, _) in auto)
print("auto:", dict(c), "review:", len(review), "batches:", [len(b) for b in batches])
