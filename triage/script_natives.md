# Script VM and natives: triage report

- Database: `game_scarlett_master.exe`, IDB `db5572009a4f`, input sha256 `e95020b2…a08993`.
- Date: 2026-12-09. Author: fork agent script/natives.
- Ledger entries: S-001 through S-006 in `../findings.md`. Each one has its evidence anchor, provenance and a falsify-by step.

## Summary

The thread side of RAGE's script system is present and resembles the familiar layout: a `scrThread`/`GtaThread` array, ids, a state byte, and programs from a ScriptStore keyed by name hash. Two classic pieces were not found:

- a bytecode interpreter switch, and
- a `(hash → handler)` native registration table.

The thread run path goes through a per-OS-thread execution context and a task-tree executor that calls virtual methods. The working hypothesis is that script logic is compiled to native code and engine calls are direct C++ calls. Treat this as a hypothesis (S-006) until a loaded program buffer has been inspected.

## Key addresses

| What | Address | Notes |
|---|---|---|
| ScriptStore object (fwAssetStore) | `0x149DD7BC8` | Built with `sub_1419CA0B0(…,"ScriptStore",89,…)`; vtable `0x14630AAE0` |
| ScriptStore name-hash map | entries `0x149DD7C48` (12 bytes `{hash,slot,next}`), buckets `0x149DD7C58`, bucket count `0x149DD7C60` | Handle is `slot & 0x3FFFFF \| (gen & 0x3F) << 22`; generation is in `dword_149DD7BD4` |
| Program interface ptr | `off_146C32280` (points to store+0xB0) | vtbl+0x18 is GetProgram(hash), vtbl+0x20 is AddRef(prog) |
| `scrProgramMgr_GetProgramByHash` | `0x1452FFC50` (impl `0x1452FFC80`) | |
| Find program by hash, start thread | `0x1429DE990` → `scrThread_StartNewScript` `0x1429DEA20` | |
| `scrThread_CreateThread` | `0x143DEC030` | Takes a free slot (id == 0), assigns id from `dword_146C6A19C++`, calls vtbl+8 |
| `sm_Threads` | `qword_149DF7858` (ptr array), `word_149DF7860` count, `word_149DF7868` capacity | |
| `scrThread_AllocateThreads` | `0x1417CACA0` | sizeof thread = 1400 (0x578) |
| `GtaThread_ctor` / vtable | `0x1417CAD10` / `0x146308290` (base vtable `off_14654FCA0`, base ctor `0x1417CAFC0`) | |
| vtbl+0x08 Reset | `0x141C18340` | |
| vtbl+0x18 Update | `0x1429D1780` → run `sub_143DE1000` | |
| vtbl+0x50 Kill | `0x14159D6F0` | |
| `scrThread_UpdateAllThreads` | `0x143DEC110` (caller `0x1429ECFF0`) | |
| `scrThread_KillAllThreads` | `0x143DE0E20` | |
| `scrThread_GetThreadById` | `0x144F61F30` | Map at `xmmword_1498C1840`, lock `qword_1498C1878`, fmix32 hash |
| `scrThread_GetActiveThreadId` | `0x144F61F00` | `TLS[0]+0x1478` → ctx; ctx+8 → active thread |
| Per-thread handle table | `sub_140976FC0` | `TLS[0]+0x1470`, negative handles |
| Task-tree executor | `sub_140B7B6B0` | Leaves run `sub_140051860` → `ctx->vtbl[+0x88]` |
| Program anti-tamper flag | `qword_1498C1810` | Set when `ROR(prog+0x24,12) != prog+0x10` |

## Thread layout (offsets from thread base, sizeof 0x578)

| Off | Meaning | Confidence |
|---|---|---|
| +0x000 | vtable | high |
| +0x008/+0x00C/+0x010 | atArray of task ptrs (cap, count, data; inline storage at +0x18), lock at +0x220 | medium |
| +0x270, +0x278 | scrProgram* | high |
| +0x2A8 | 8280-byte per-thread handler/extension (ctor `sub_1420994F0`); event-scope ptr used at +680 by event code | medium |
| +0x2B0 / +0x2B4 | handles to run (normal / alternate) | medium |
| +0x2B8 | program name hash | high |
| +0x2C0 | statics buffer (`prog+0x118` bytes) | medium |
| +0x2C8 | encoded pointer map for statics | medium |
| +0x2E0..+0x2F8 | start args | medium |
| +0x304 / +0x308 | pending task count and array (lock +0x318) | medium |
| +0x344 | state byte (1 = init, 2 = running, 3 = running-now, 4/5/6 = terminating, 7 = dead) | medium |
| +0x348 | thread id | high |
| +0x34C | ==100 means Update is skipped | low |
| +0x378 | net component (vtbl+0x28 used) | low |
| +0x39D | update-disabled flag | low |

## Program layout (partial)

| Off | Meaning |
|---|---|
| +0x10 | name hash |
| +0x14 | refcount/state (`<= 1` means unreferenced) |
| +0x24 | ROR12(name hash), an integrity copy |
| +0xC8, +0x100 | entry/arg-descriptor table (count, ptr) with 12-byte entries `{id, ?, size}` |
| +0xF0, +0x118, +0x120, +0x124, +0x110 | statics template, statics size, alignment, offset, and flags (bit 1 = has pointer map) |

## Goals not reached

- **Native registration, native lookup and the native call-context layout.** Not found. The evidence says they do not exist in the classic form (S-006).
- **Script globals base.** Not identified.
- **Script handle ↔ entity GUID mapping** (fwScriptGuid pool, GetEntityFromHandle). Not reached.
- **Classifying native handlers.** Not possible without a native table. The candidate script-facing engine functions are the roughly 300 callers of `scrThread_GetActiveThreadId` (`0x144F61F00`). Many sit in `0x143E9xxxx–0x143EBxxxx` and are event handlers that use 64-bit hashes.

## Open questions and next probes

1. Dump a loaded program's `+0xF0` buffer at runtime and decide whether it is bytecode or data. This settles S-006.
2. Decompile the execution-context class used at `TLS+0x1478`: its vtable, and slot +0x88.
3. Decompile `sub_1453F3510` and `sub_14082FEC0` (method index and type lookup) to map how "script" code calls engine methods.
4. Find the entity handle scheme. Search the callers of entity-pool getters for the `(handle >> 8, handle & 0xFF)` generation check (E workstream).
5. Work out how ScriptStore entries are populated, and find the name hash function (likely joaat; see F-009).
