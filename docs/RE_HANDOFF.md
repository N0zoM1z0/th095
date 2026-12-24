# TH095 reconstruction handoff

Last updated: 2026-12-24.

## State

- Every authored function has maintained source and a strict match. Use
  `python3 scripts/report-reconstruction-status.py --summary` for live counts.
- The readability work from `readability/natural-source` is merged into
  `main`. Do not push unless the user asks.
- The user wants ordinary commit messages: no trailers and no model or
  assistant names.
- That work replaces the stack-layout scaffolding with ordinary source
  ([SEM-743](SEMANTIC_HISTORY.md#sem-743--replace-stack-layout-scaffolding-with-ordinary-source)),
  names UI constants
  ([SEM-745](SEMANTIC_HISTORY.md#sem-745--name-the-ui-constants-and-check-the-result-by-playing-it)),
  names camera and photo score constants
  ([SEM-746](SEMANTIC_HISTORY.md#sem-746--name-the-camera-charge-and-photo-score-constants)),
  names the remaining gameplay and engine values
  ([SEM-747](SEMANTIC_HISTORY.md#sem-747--name-the-gameplay-and-engine-values))
  and names the alternate enemy ANM pointer and matrix rebuild gate
  ([SEM-748](SEMANTIC_HISTORY.md#sem-748--name-the-alternate-enemy-anm-pointer-and-the-matrix-rebuild-gate)).

## Start here

Read [AGENTS.md](../AGENTS.md), the [architecture](ARCHITECTURE.md), the
[workflow](RE_WORKFLOW.md) and the [semantic index](SEMANTIC_INDEX.md), then:

```bash
python3 scripts/verify-target.py
python3 scripts/report-reconstruction-status.py --summary
python3 scripts/validate-tracking.py --require-target
```

Run heavy jobs one at a time under the
[resource limits](RE_WORKFLOW.md#host-resource-limits). Other projects on this
host run their own builds; leave their processes alone.

Output under `build/` is disposable. Each command recreates what it needs:

| Need | Command |
| --- | --- |
| Compare changed sources | `python3 scripts/replay-exact-units.py --source src/X.cpp` |
| Compare everything | `python3 scripts/replay-exact-units.py` |
| Public and portable tests | `python3 scripts/ci-full.py` |
| Playable Windows i386 image | `python3 scripts/build-whole.py` |
| Position independence | `python3 scripts/build-whole.py`, then `python3 scripts/audit-link-layout.py` |
| Fan builds | `python3 scripts/build-gogai.py --issue <name> --data-dir <dir>` |

Add `--refresh-private-labels` to a replay when only compiler-generated `$L`
or `$T` names moved.

## Next work

### Naming new values

Gameplay and engine values are named
([SEM-747](SEMANTIC_HISTORY.md#sem-747--name-the-gameplay-and-engine-values)).
Digit math, ECL operand indices, pixel and vertex math, data tables and fields
without established meaning stay literal. When adding a name:

1. Use `enum` for integers and `#define` for floats. A `static const f32` is
   read from memory at `/Od` and changes the code.
2. Keep a literal when an expression would replace it: `2.0f - 1.2f` folds one
   ulp away from `0.8f`.
3. Keep counts out of value enumerations; the protocol guard checks their exact
   contents.
4. Compare the file and every consumer of a changed header.
5. Run `ci-full.py`. Some portable tests compile `.inl` files on their own, and
   the guard and its mutation tests match some exact spellings.
6. Check that `expansions/gogai/engine.patch` still applies with
   `python3 scripts/build-gogai.py --prepare-only`.

### Local names

VC7.1 places locals by a hash of the name, so a few were picked to keep the
frame and read awkwardly (`totals16` in `TextRenderer.cpp`, `pointXs` in
`AnmDrawCore.cpp`). A better word in the same bucket is welcome; see the
[frame rules](BUILD_MATCHING.md#stack-frames-under-vc71-name-buckets-and-inline-reservations).

### Not checked since the readability changes

Fan builds: all five built from this branch before SEM-748, and the fan source
preparation still passes after it. Their last play check, the first moments of
scene 1, predates the `PhotoCamera.cpp` rename. No later scene was played.

## Retained compiler and runtime boundaries

The [preload lock and replay scan-worker transport](SOURCE_MAP.md#build-selectors)
are the two remaining profile seams. The normal postload lock prevents a
reproduced duplicate upload ([RT-007](RUNTIME_ISSUES.md)); the normal replay
worker uses the typed startup bridge. Preserve both when revisiting the seams.
The Microsoft x86 camera return-slot adapter
(`PhotoCameraBulletEmission.inl`) is separate from those seams. For
`UpdateCharge`, the nearest natural initializer reversed the retail stack homes
for the VM result and ramp timer; check the entire frame and the real factory
destination before retiring the adapter.

`Float3::FromAngleMagnitude` holds an inline `FSINCOS` block that predates the
assembly rule in [AGENTS.md](../AGENTS.md), which lists only three draw
functions. Whether to list it or replace it is the owner's decision; leave both
as they are until then.

## Runtime evidence

- Retail and both relinked VC7.1 images, normal and reverse-ordered, matched on
  all three demos, frame by frame, apart from the wall-time FPS flag
  ([SEM-747](SEMANTIC_HISTORY.md#sem-747--name-the-gameplay-and-engine-values)).
  The local tracer is `.analysis/demo-trace/demo.py`; its header lists what it
  needs. Menus and result screens are outside that check.
- The Clang Win32 build and the native Linux i386 preview matched retail on the
  same three demos
  ([SEM-748](SEMANTIC_HISTORY.md#sem-748--name-the-alternate-enemy-anm-pointer-and-the-matrix-rebuild-gate)).
  Their tracers are `demo_clang.py` and `native.py` beside `demo.py`, and
  `compare.py` compares two traces. `retail-trace.json` there is the retail
  reference, so only the image under test needs to run.
- The Wine tracers cannot reach playback under the build resource limits. They
  need a full CPU and about 400 MiB. The user approved `MemoryHigh=768M`,
  `MemoryMax=1G` and `CPUQuota=100%` for the SEM-748 Clang run only; ask before
  doing it again.
- The game needs a Wine prefix with DirectSound. The compiler prefix
  (`.tools/wine`) has none and stops on the loading screen.
- Earlier port runs covered more than the demos; see
  [Linux](SEMANTIC_HISTORY.md#reproducible-native-linux-i386-preview) and
  [Music Room](SEMANTIC_HISTORY.md#native-music-room-track-changes). Native
  MIDI, 64-bit ports and packaging are open.
- The [replay load publication window](RUNTIME_ISSUES.md#replay-load-publication-can-split-a-calc-pass)
  is present in retail and can end demo 1 early on the native build.

## Keep intact

- `resources/` (retail target and game data, including `private/gogai-saves`),
  `.tools/` (compiler, shared-tool selectors and its Wine prefix),
  `ghidra-project/`, `.analysis/factory-runtime/` and `.analysis/demo-trace/`.
- The untracked `config/runtime-scenarios.json`, `droid.resume.txt` and
  `scripts/runtime-diff.py` belong to the user. Do not edit, commit or delete
  them.
- Do not apply the old SEM-341 stash.
