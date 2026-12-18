# GTA VI Scarlett research and mods

This repository documents the RAGE engine in the Xbox Series build of GTA VI
(`game_scarlett_master.exe`). It also contains a keyboard and mouse launcher
for Wine, a Frida interface for inspecting and changing game state, and an
experimental vehicle-speed DLL.

You can read and search the research in a standalone checkout. Running the
title requires the surrounding Linux workspace. **Commands here start in
`mod/`**, the directory containing this README. Some linked guides start one
level higher, at the workspace root.

| I want to… | Start here |
| --- | --- |
| Understand a frame or find the subsystem that owns a value | [Architecture](ARCHITECTURE.md) §§4–7, then the query cookbook in §9 |
| Check the evidence for a claim | [Findings ledger](findings.md) and [the lookup examples below](#how-to-trace-a-finding) |
| Play with keyboard and mouse or diagnose a crash | [Controls, setup and logs](KEYBOARD_MOUSE.md) |
| Inspect entities, camera, controls or streamed data | [Frida method guide](frida/README.md) |
| Build the speed mod | [vspeed100 build and test guide](vspeed100/README.md) |

## Run the tools

### Keyboard and mouse

The launcher expects a native Wayland session and the local Wine setup.
It uses the Wine build in `../work/wine-build/`, a template and caches under
`../runtime/traverse1211/`, and an initial save from
`../runtime/claude-live/saves_outside_prison/`. The first setup copies several
GiB. Close any running title session before launching.

```bash
bash play-kbm.sh --help    # Show options without preparing a profile
bash play-kbm.sh --check   # Prepare the private profile and check audio
bash play-kbm.sh --test    # Run test-kbm.sh with simulated input
bash play-kbm.sh           # Start the game
```

**F8** releases or recaptures the pointer. **F6** switches between walking
and driving. Switch back manually when you get out. The mapper emulates a
controller, so mouse movement sets turn rate and prompts show pad buttons.

The default profile keeps saves in `../runtime/kbm-play/prefix/`. For a crash,
pair the `title-*.log` and `title-*.fault.json` with the same run name in
`../runtime/kbm-play/`. The memory samples are in `title-*.memory.jsonl`.
Test output goes to `../runtime/kbm-test/`. The [launcher guide](KEYBOARD_MOUSE.md)
covers sensitivity, diagnostic overhead and recovering a missing report.

### Frida

With the Frida CLI installed and `PID` set to the running local title's
process ID, load the bundled agent.

```bash
frida -p "$PID" -l frida/scarlett.js
```

Start with these read-only queries in the Frida console.

```js
scarlett.status()
scarlett.help()
scarlett.search("findings", "D-013")
scarlett.classInfo("CVehicle")
```

Catalogue searches work even when the agent has no matching image. Once
`status()` confirms the binding, try a live snapshot.

```js
globalThis.page = scarlett.now.listEntitiesInRange(200, {types:["vehicle"]})
page.originSource
page.items.map(v => [v.handle, v.vehicleClass, v.distance])
```

Distances may be relative to the camera during respawn. Refresh the page
before reusing a handle. Direct reads can race updates. The [agent guide](frida/README.md)
explains frame scheduling, pagination and commands that change gameplay.

Edit the source modules listed in that guide. [build.py](frida/build.py)
generates `scarlett.js` from those modules, headers, tables and the reference
executable. See [command evidence](frida/command-evidence.md) for the assumptions
behind game calls. To check the existing bundle and frame scheduler without
starting the game, run

```bash
node --check frida/scarlett.js
node --test frida/frame.test.js
```

### Vehicle speed

The C++ implementation lives in [vspeed100/src/](vspeed100/src/).
The [earlier specification](triage/mods/vehicle_speed/SPEC.md) and C prototype
explain the research. Read §5 for corrections to the initial design.

```bash
cd vspeed100
cmake --preset release
cmake --build --preset release
ctest --preset release
```

Building requires CMake 3.28+, Ninja and MinGW-w64 GCC with C++23. Tests
also need the workspace Wine build and title image. They map the executable
without running gameplay. **In-game behavior remains unverified** according
to the [DLL guide](vspeed100/README.md). It describes both DLL outputs,
the multiplier and the private title copy used for testing. Keep `../game/`
unchanged.

## Where the research lives

| Under [triage/](triage/) | What to look for |
| --- | --- |
| [Game loop](triage/gameloop_systems.md), [entities](triage/entities_pools.md), [camera](triage/camera_render.md), [scripts](triage/script_natives.md) | Initial subsystem surveys |
| [deep/](triage/deep/) | Detailed reports on the main loop, entity model, rendering, reflection, scripts and streaming. Matching C layouts live in [types/](triage/deep/types/). The `world_taskgraph_*.tsv` tables describe frame jobs and their dependencies. |
| [deep/gap/](triage/deep/gap/) | Follow-up call graphs, global references and reachability analysis |
| [gameplay/](triage/gameplay/) | Vehicles, physics, weapons, actor stats, wanted level, garages, navigation, markers, time and weather. See `types/` for layouts. |
| [input/](triage/input/README.md) | Device polling, control mapping, consumers, camera look and related layouts |
| [perf/](triage/perf/) | Frame pacing and frame-limit analysis |
| [mods/vehicle_speed/](triage/mods/vehicle_speed/) | Ground, air and sea research, follow-up reports and prototype |
| [hashcrack/](triage/hashcrack/) | Name candidates, dictionaries, search runs and confidence estimates |
| [reconcile/](triage/reconcile/README.md) | Review of proposed IDA names. A row in the plan does not establish that the database was changed. |
| [scratch/](triage/scratch/), per-topic `scratch/` folders and [strings](triage/_strings.txt) | Intermediate exports, experiments and search leads. Check conclusions against the ledger. |

The workspace also has local data excluded by [.gitignore](.gitignore),
including `triage/archives/`, `triage/hashcrack/dl/` and
`triage_pools_raw.json`. A fresh clone can lack these. Wine source lives
outside this repository in `../work/wine/`.

## How to trace a finding

Start with the architecture or a topic report. Follow an ID such as
`D-006` to its heading in the ledger, then search for **all** mentions of
that ID. For example, these searches use ripgrep (`rg`).

```bash
rg -n '^### (D-006|D-013)\b' findings.md
rg -n -F 'D-006' findings.md
rg -n -F 'D-013' ARCHITECTURE.md triage/deep/entity_model.md frida/build.py
```

Here `D-013` corrects `D-006`. The archetype lookup uses a **64-bit model
key**. The [entity report](triage/deep/entity_model.md) shows where that
key appears in the layout. Architecture §12 lists other superseded claims.
The ledger is append-only. When recording a correction, add a new entry
that cites the old ID and preserves the original evidence.

- **Evidence** records the bytes, instructions, strings or queries behind
  an observation. **Interpretation** explains what the analyst thinks they
  mean. H means direct static evidence, M a strong inference and L a lead.
  A “falsify by” step is a proposed check. Look for a recorded result before
  treating it as tested.
- **Build identity** matters. Ledger entry `B-208` compares the reference
  `../game/game_scarlett_master.exe` (`e95020b2…8993`) with the launch copy
  in `../runtime/title_skip_startup/` (`88262e54…1090`). The ledger baseline
  gives the full reference SHA-256. An IDB identifier names an analysis database.
- **Addresses** in the architecture use image base `0x140000000`. Convert
  a static virtual address with `live = module_base + (static_va - 0x140000000)`.
  A field like `entity+0x70` is relative to that object. Architecture §0
  explains packed handles and how to decode sector-relative positions.

## Find a type, member or method

The TSV files are tab-separated. Read the header first. For reflection
data, join the type and member tables on the first column (`stub`).
For example, find a pool entry and then print its fields.

```bash
rg -w -F 'fwConfigManager__fwPoolSizeEntry' triage/deep/refl_types.tsv
awk -F '\t' '$1=="146845ef8" {print $4, $6}' triage/deep/refl_members.tsv
```

The type row gives a size of 8 bytes. The member rows give `0 PoolName`
and `4 PoolSize`. The stub is written in hexadecimal without a `0x` prefix.
An empty name can still have a searchable hash.

| Starting point | Search |
| --- | --- |
| Script method | [natives.tsv](triage/deep/natives.tsv) for method hash, candidate name, confidence and implementation. [binder_classes.tsv](triage/deep/binder_classes.tsv) groups class information. |
| Entity component | [comp_registry_typed.tsv](triage/deep/comp_registry_typed.tsv) and [comp_access.tsv](triage/deep/comp_access.tsv) |
| Unknown name hash | [targets.tsv](triage/hashcrack/targets.tsv) for context and [cracked.tsv](triage/hashcrack/cracked.tsv) for candidates. Try `rg -i '^00171652' triage/hashcrack/{targets,cracked}.tsv`. |

Check the candidate's confidence (`confirmed`, `plausible` or `weak`) and
the surrounding use. Many engine names are lowercased before hashing, so
recovered capitalization can be arbitrary. Reflection names preserve case
and encode `::` as `__`, as in the pool example.
