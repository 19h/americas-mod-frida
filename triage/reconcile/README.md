# IDB name reconciliation (2026-12-09)

This folder decides which names created during this session the ledger supports, and with which wording. It applies
nothing: the IDB has not been changed or saved by this pass. The plan is ready to apply from `apply_list.tsv`.

## What was compared

| Set | Count | Treatment |
|---|---|---|
| User-flagged names in the live IDB (`idb_user_names.tsv`, exported via `idascript`) | 9,615 | — |
| Same name at the same address as the offline dump `ext/early_xmas/game_scarlett_master.exe.c` (pre-session) | 4,327 | out of scope: not session work |
| Differ from the dump but are IDA, compiler or import names (`def_`, mangled `?`, `$unwind$`, `$pdata$`, `__…`, imports) | 4,687 | out of scope |
| **Analyst names created or changed this session** | **601** | adjudicated below |

No session name overwrote a pre-existing non-automatic name. Every one of the 601 replaced a `sub_`/`dword_`-style auto name.

## Evidence rule

A name is justified only to the strength of the specific evidence behind **what the name claims**, not the overall
strength of the entry that cites it.

| Evidence class | Typical source | Name form allowed |
|---|---|---|
| `string` | in-binary string at or passed by the address | plain name |
| `parser-hash` | reflection/parser type or member hash matched in context (V, D, C, J) | plain name |
| `behaviour-verified` | decompile-level observation in the ledger that shows exactly what the name says | plain name |
| `cracked-hash`, confirmed or corroborated by behaviour | e.g. `player_meleedodge` | plain name |
| `cracked-hash` rated *plausible* only, or several competing cracks | e.g. `0x7C23DF44` = CGameplayMarkerManager / EDUPInterface | `_maybe` |
| `behaviour-inferred` / analogy to GTA V or RAGE for a class or role | e.g. CPedFactory, "Gameplay" component | `_maybe` |
| low confidence, or the claim was withdrawn | — | revert to the baseline name |

A role that is high but sits under a class prefix that is only medium gets `_maybe` on the whole name. Thunks (`j_X`)
follow their target.

## How verdicts were produced

1. `reconcile.py` finds every ledger entry that cites each address or name, and reads the confidence label on the
   citing line, or else the labels in the entry's Interpretation.
2. Mechanical cases go to `auto_verdicts.tsv` (176 names):
   - the citing line carries its own label;
   - the entry's labels are uniform;
   - a coordinator F-entry decompiled the function.
3. The 425 names whose entries mix high, medium and low labels go to four independent reviewers (`packets/`,
   `verdicts_batch_{1..4}.tsv`). They use the rubric above, re-read the ledger, and made 3–7 read-only IDA lookups each to
   break ties.
4. `coordinator_overrides.tsv` covers 12 names that the script counted as "coordinator-verified" only because an
   F-entry mentions them. For those I traced the evidence back to the agent entry that actually supports the name.
5. `merge.py` applies precedence (overrides > consistency rules > reviewers > mechanical) and makes name families
   consistent:
   - every GameplayMarker name;
   - vehicle component accessors whose class name is a plausible crack (Occupant and HandlingData excluded, because
     behaviour corroborates them);
   - fwuiBlip names;
   - `ScriptRoute_*` except Request;
   - thunks.

## Result (`final_plan.tsv`, 601 rows)

| Verdict | Count | Meaning |
|---|---|---|
| KEEP | 464 | supported as written |
| KEEP-HEDGED | 14 | already carries `_maybe`, `_cand` or `_guess`, which matches the evidence |
| HEDGE | 115 | append `_maybe`: the role is fine, but the name claims more than the evidence |
| RENAME-TO | 8 | the evidence supports a different name |
| REVERT | 0 | — |

The `RENAME-TO` changes:

| Address | Now | Becomes | Why |
|---|---|---|---|
| `0x145CAE8F0` | `VehSnapshotStore_Restore` | `VehSnapshotStore_RecaptureById` | Decompile: it finds the record by id, resets it and stores the vehicle back into it (capture, not restore). The function that applies a snapshot is `0x1424EF550`. |
| `0x141DDDDA0` | `CSceneGraph_Build` | `SceneTaskGraph_Build` | T-017 says the `CSceneGraph_*` names are descriptive labels, not recovered class symbols. |
| `0x140470A10` | `CStreaming_SceneGraphJoin` | `SceneTaskGraph_Join` | T-014: it joins the scene task graph `qword_147455E68`. Nothing ties it to CStreaming. |
| `0x142D0F010` | `GameplayMarkerMgr_Update` | `GameplayMarkerMgr_UpdateMarker_maybe` | It updates one marker by id. The per-frame pass is `0x142D0F170`. |
| 4 thunks | `j_…` | `j_…_maybe` | Follow their hedged targets. |

## Systemic findings (all four reviewers independently)

1. **Class prefixes outrun the evidence; roles do not.** Function roles are mostly decompile-verified. The weak part is
   class names taken from plausible-only hash cracks (C/D component accessors, M fwui/GameplayMarker) or from GTA V
   analogy (S/Q `scrThread_*`, G/L `CApp_*`, N `ScriptRoute_*`), applied without a hedge.
2. **Rename-bookkeeping entries** (A-028, A-051, C-009, D-016, T-017, Y-008, L-013) say that "confidence follows the cited
   entries", yet they applied medium names bare. Workstream Y was the exception: it hedged consistently with `_cand`, and
   its plain names held up.
3. **The "superseded" flag in `reconcile.py` over-fires.** It catches any later entry that mentions or corrects any part
   of an earlier one. Reviewers found only one real withdrawal under a name (L-004 → Y-001), and that name already
   follows Y-001. All 14 "only cited by superseded entries" names survived review. Do not use `ledger_entries.tsv`'s
   `superseded_by` column as evidence.
4. **A few names have no ledger entry but check out in IDA:**
   - `scrThread_KillAllThreads` (`0x143DE0E20`), and the `_0` thunk twins.

   These should get a ledger entry. Other no-entry names (`RestoreRcx`, `ReportFailure`, `$LN18`, `cs10`, `cs20`, the
   `Tls*` names, `ExceptionDir`) are IDA/CRT labels, not session claims, and were kept.

## Files

| File | Content |
|---|---|
| `idb_user_names.tsv` | export of all user-flagged names and comments |
| `reconcile.py` | baseline diff and citation/confidence extraction; writes `session_names.tsv` |
| `session_names.tsv` | the 601 analyst names, with ledger ids, line and entry confidence, tags |
| `ledger_entries.tsv` | parsed ledger entries; `superseded_by` is over-inclusive, see above |
| `packets.py`, `packets/` | review packets |
| `auto_verdicts.tsv` | mechanical verdicts |
| `verdicts_batch_{1..4}.tsv` | reviewer verdicts with evidence class, confidence, decisive ids, reason |
| `coordinator_overrides.tsv` | 12 coordinator decisions |
| `merge.py` | merge and consistency rules |
| `final_plan.tsv` | final verdict for every analyst name, with source |
| `apply_list.tsv` | the 123 renames to apply (115 hedges and 8 renames); no collisions |
