#!/usr/bin/env python3
"""Segment a render-function body by render-stage markers and tag each callee closure with techniques/strings.

usage: stages.py DUMP CG_TSV GV_TSV STRS_TSV NAMES_TSV FUNC DEPTH [MARKER_FUNC]
 - FUNC: function whose body is segmented (e.g. sub_1415B4AB0)
 - MARKER_FUNC (default sub_140369A50): calls MARKER(ctx, N) start stage N
For each stage prints the direct callees (in order) and, per callee, the effect/technique names whose handle
globals (assigned from sub_141ADCC20("name")) are referenced within DEPTH call levels, plus string literals.
"""
import re, sys, collections

dump, cg_p, gv_p, st_p, nm_p, func, depth = sys.argv[1:8]
depth = int(depth)
marker = sys.argv[8] if len(sys.argv) > 8 else "sub_140369A50"
cg = collections.defaultdict(list)
for l in open(cg_p):
    a, b = l.rstrip("\n").split("\t"); cg[a].append(b)
gv = collections.defaultdict(set)
for l in open(gv_p):
    a, b = l.rstrip("\n").split("\t"); gv[a].add(b)
strs = collections.defaultdict(set)
for l in open(st_p):
    a, b = l.rstrip("\n").split("\t", 1)
    if len(b) < 70: strs[a].add(b)
tech = collections.defaultdict(set)
for l in open(nm_p):
    p = l.rstrip("\n").split("\t")
    if p[0] != "sub_141ADCC20" or not p[2]: continue
    m = re.search(r"((?:qword|ymmword|xmmword)_[0-9A-F]{9})", p[3])
    if m: tech[m.group(1)].add(p[2])
# names of the init functions themselves are also tags (string literals in the closure)
def closure(f):
    seen = {f: 0}; q = collections.deque([f])
    while q:
        x = q.popleft()
        if seen[x] >= depth: continue
        for c in cg.get(x, ()):
            if c not in seen and len(seen) < 3000:
                seen[c] = seen[x] + 1; q.append(c)
    t = set(); s = set()
    for x in seen:
        for g in gv.get(x, ()):
            t |= tech.get(g, set())
        s |= strs.get(x, set())
    return t, s
hdr = ("(0x%s) ---" % func[4:]).encode()
body = []
with open(dump, "rb") as fh:
    on = False
    for line in fh:
        if not on:
            if line.startswith(b"// --- Function: ") and hdr in line: on = True
            continue
        if line.startswith(b"// --- End Function"): break
        if not line.startswith(b"//"): body.append(line.decode("utf-8", "replace"))
stage = "pre"; out = collections.OrderedDict(); out[stage] = []
callre = re.compile(r"\b(sub_[0-9A-F]{9})\b")
for ln in body:
    m = re.search(marker + r"\(a1: [^,]+, a2: (\d+)\)", ln)
    if m:
        stage = m.group(1); out.setdefault(stage, []); continue
    for c in callre.findall(ln):
        if c not in out[stage]: out[stage].append(c)
skip = {"sub_1455DB994", "sub_144DBCE00", "sub_144FA7AB0", "sub_1452D22E0"}
for st, calls in out.items():
    print(f"== stage {st}")
    for c in calls:
        if c in skip: continue
        t, s = closure(c)
        if t or s:
            print(f"   {c}: tech=[{', '.join(sorted(t))[:300]}] strs=[{' | '.join(sorted(s))[:300]}]")
        else:
            print(f"   {c}")
