# TH095 reconstruction handoff

Last updated: 2026-12-23.

## State

- Every authored function has maintained source and a strict match. Use
  `python3 scripts/report-reconstruction-status.py --summary` for live counts.
- Work is on branch `readability/natural-source`, not merged into `main`.
  `origin` has it up to `c5f1ae7`; later commits are local. Do not push unless
  the user asks.
- The user wants ordinary commit messages: no trailers and no model or
  assistant names.
- The branch replaces the stack-layout scaffolding with ordinary source
  ([SEM-743](SEMANTIC_HISTORY.md#sem-743--replace-stack-layout-scaffolding-with-ordinary-source)),
  names UI constants
  ([SEM-745](SEMANTIC_HISTORY.md#sem-745--name-the-ui-constants-and-check-the-result-by-playing-it))
  and names camera and photo score constants
  ([SEM-746](SEMANTIC_HISTORY.md#sem-746--name-the-camera-charge-and-photo-score-constants)).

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

No build output is retained. Each command recreates what it needs:

| Need | Command |
| --- | --- |
| Compare changed sources | `python3 scripts/replay-exact-units.py --source src/X.cpp` |
| Compare everything | `python3 scripts/replay-exact-units.py` |
| Public and portable tests | `python3 scripts/ci-full.py` |
| Playable Windows i386 image | `python3 scripts/build-whole.py` |
| Position independence | `python3 scripts/audit-link-layout.py` |
| Fan builds | `python3 scripts/build-gogai.py --issue <name> --data-dir <dir>` |

Add `--refresh-private-labels` to a replay when only compiler-generated `$L`
or `$T` names moved.

## Next work

### Unnamed numbers

The gameplay code still has many bare numbers. TH08 sets the bar in its
semantic playbook: name each value domain completely (scripts, states, colors,
modes), including numeric comparisons; a plain quantity or index may stay a
number. On one crude count TH095 already has fewer literals per line than TH08,
but that does not show each domain is covered.

The UI files and `PhotoCamera.cpp` have been through this. `PhotoStage.cpp`,
`BulletManager.cpp`, `PhotoGame.cpp`, `PhotoGameTask.cpp`, `PhotoEffect.cpp`,
`Background.cpp`, `ScreenEffect.cpp` and `EclExtended.cpp` have not. Much of
the remaining count is data tables (`SceneSelect.cpp`, `SoundPlayer.cpp`),
buffer sizes, digit math and vertex math.

Work one file at a time:

1. Use `enum` for integers and `#define` for floats. A `static const f32` is
   read from memory at `/Od` and changes the code.
2. Keep a literal when an expression would replace it: `2.0f - 1.2f` folds one
   ulp away from `0.8f`.
3. Compare the file and every consumer of a changed header.
4. Run `ci-full.py`. Some portable tests compile `.inl` files on their own, and
   the protocol guard matches some exact spellings.
5. Check that `expansions/gogai/engine.patch` still applies with
   `python3 scripts/build-gogai.py --prepare-only`.

### Local names

VC7.1 places locals by a hash of the name, so a few were picked to keep the
frame and read awkwardly (`totals16` in `TextRenderer.cpp`, `pointXs` in
`AnmDrawCore.cpp`). A better word in the same bucket is welcome; see the
[frame rules](BUILD_MATCHING.md#stack-frames-under-vc71-name-buckets-and-inline-reservations).

### Not checked since the readability changes

- The [Clang Win32 build](../README.md#experimental-clang-win32-build) compiles
  and links, but has not been run. The
  [native Linux i386 preview](../platform/linux-i386/README.md) has not been
  rebuilt. Replay the demos before relying on the runtime evidence below for
  this branch.
- Fan builds: all five built and ran the first moments of scene 1 before
  `PhotoCamera.cpp` was renamed. No later scene was played.

## Retained compiler and runtime boundaries

The [preload lock and replay scan-worker transport](SOURCE_MAP.md#build-selectors)
are the two remaining profile seams. The normal postload lock prevents a
reproduced duplicate upload ([RT-007](RUNTIME_ISSUES.md)); the normal replay
worker uses the typed startup bridge. Preserve both when revisiting the seams.
The shared timeline [constructor phase](BUILD_MATCHING.md#enemy-manager-constructor-timeline-owned-0x28-construction-phase-2026-09-06)
and the Microsoft x86 camera return-slot adapter
(`PhotoCameraBulletEmission.inl`) are separate from those seams. For
`UpdateCharge`, the nearest natural initializer reversed the retail stack homes
for the VM result and ramp timer; check the entire frame and the real factory
destination before retiring the adapter.

## Runtime evidence

- Retail and the relinked VC7.1 image at `9cde1bd` matched on all three demos,
  frame by frame
  ([SEM-745](SEMANTIC_HISTORY.md#sem-745--name-the-ui-constants-and-check-the-result-by-playing-it)).
  The local tracer is `.analysis/demo-trace/demo.py`; its header lists what it
  needs. Menus and result screens are outside that check.
- The game needs a Wine prefix with DirectSound. The compiler prefix
  (`.tools/wine`) has none and stops on the loading screen.
- Earlier Clang Win32 and native Linux i386 runs matched retail samples; see
  [Clang](SEMANTIC_HISTORY.md#clang-win32-full-attract-mode-rotation),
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
