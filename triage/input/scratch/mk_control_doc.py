#!/usr/bin/env python3
"""Assemble triage/input/control_mapping.md from control_mapping_head.md and
actions_verified.tsv (I-mapping). Writes only that one file under triage/input/."""
import os

ROOT = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(ROOT, "..", "control_mapping.md")


def main():
    head = open(os.path.join(ROOT, "control_mapping_head.md")).read()
    rows = [l.rstrip("\n").split("\t") for l in open(os.path.join(ROOT, "actions_verified.tsv"))][1:]
    named = sum(1 for r in rows if r[3])
    lines = [head.rstrip("\n"), "",
             "Coverage: %d of %d indices named (index 857 is the `INPUT_COUNT` sentinel)." % (named, len(rows)), "",
             "| Index | Slot | lc-joaat | cs-joaat | Name | Confidence | Default source |",
             "|---:|---|---|---|---|---|---|"]
    for r in rows:
        idx, hlc, hcs, name = int(r[0]), r[1], r[2], r[3]
        conf = "verified (2 hashes)" if name else "unnamed"
        lines.append("| %d | 0x%04X | %s | %s | %s | %s | data (I-107) |" % (
            idx, 0x2A50 + 4 * idx, hlc, hcs, ("`%s`" % name) if name else "", conf))
    with open(OUT, "w") as f:
        f.write("\n".join(lines) + "\n")
    print("named", named, "rows", len(rows), "->", os.path.normpath(OUT))


if __name__ == "__main__":
    main()
