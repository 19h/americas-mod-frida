#!/usr/bin/env python3
"""Extract data.rpf row 484 (name 'data/settings/presets', K-013 name hash 0x821cb1bbe8362f84)
into this scratch directory. Reads game/data.rpf only; writes only presets.bin next to this script."""
import os, sys

ARCH = "/media/null/ares/gta6/mod/triage/archives"
sys.path.insert(0, ARCH)
import rpf9_decrypt as rd  # noqa: E402
import rpf9_extract as rx  # noqa: E402

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "presets.bin")
with open("/media/null/ares/gta6/game/data.rpf", "rb") as f:
    full, meta = rd.decrypt_toc_at(f, 0)
    rows = rx.parse_toc_with_pos(full, meta)
    want = int(sys.argv[1]) if len(sys.argv) > 1 else 484
    for idx, r in enumerate(rows):
        s = rd.decode_entry_summary(r)
        if s.get("row") == want or (s.get("row") is None and idx == want):
            print(s)
            data, s2 = rx.extract_entry(f, 0, full, r)
            with open(out, "wb") as o:
                o.write(data)
            print("wrote", out, len(data))
            break
