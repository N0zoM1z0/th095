# TH095 reconstruction handoff

Continue on `semantic-readable`. The latest accepted source batch is
[SEM-678](SEMANTIC_HISTORY.md#sem-678--give-the-enemy-control-words-one-representation).
The enemy's two control words now have one representation each. Both
normal links and the Clang Win32 and private i386 images passed the
scoped template, movement and interaction-mask checks.

Use only Japanese TH095 v1.02a at `resources/th095.exe`, pinned by
`config/target.toml`, and [Factory's runtime](SHARED_TOOLS.md) with VC7.1
build 3077. Run heavy jobs serially with
`bash .analysis/controller-get-input/bounded.sh <command>`: one logical CPU
at 20% quota, `memory.high=256 MiB`, `memory.max=384 MiB`, no new swap.
Use the [cgroup recipe](RE_WORKFLOW.md#host-resource-limits) if the local
wrapper is absent. Replay only affected units and actual transitive
consumers. Get live coverage from
`python3 scripts/report-reconstruction-status.py --summary`.

## What remains

- Authored exact comparisons and the COFF signature audit are complete,
  but [semantic acceptance](SEMANTIC_RECONSTRUCTION.md) is not.
  Use TH08's `semantic/readability-protocols` closeout (`0ae248c1`,
  `14ac8e72`) as the audit method, not as evidence for TH095 names or layout.
  Review secondary protocols, real ownership gaps and the remaining
  [profile differences](SOURCE_MAP.md) by subsystem. Preserve unknowns with
  no independent producer/consumer evidence. In particular, do not widen
  the `PhotoCameraBulletEmission.inl` result-slot adapter or add profile
  selectors under `src/`.
- The [experimental Clang Win32 game](../README.md#experimental-clang-win32-build)
  completed all three [archive demos](SEMANTIC_HISTORY.md#clang-win32-full-attract-mode-rotation).
  The [loose-file replay](SEMANTIC_HISTORY.md#clang-win32-loose-replay-through-results)
  reached results and returned to the browser after all 3,179 input indices.
  The result and 24 sampled fields agreed bitwise. The strict comparison
  still rejects tracking-goal X/Y (at most 0.000031 world units); the stage
  clock is reported separately. The first target's movement delta already
  differed at index 204; the tracking goal first differed at 540.
  [Live samples](SEMANTIC_HISTORY.md#the-live-ecl-67-precision-boundary)
  identify ECL opcode 67 and x87 single precision. A scoped Clang double
  evaluation build did not fix the live delta. The shared source is unchanged.
  Reproducers: `.analysis/{modern-loose-replay,photo-tracking-precision,clang-eval-method}/`.
  [Fresh Clang recording](SEMANTIC_HISTORY.md#clang-win32-fresh-replay-recording-and-save)
  also works: retail and Clang loaded the saved tape, finished all 3,172
  indices and returned to the browser. The strict tracking-goal X check
  still fails.
- Public CI covers native components. The Clang whole-game link targets
  Win32 i386, not native Linux; whole-game modern CI and platform adapters
  remain [open](ROADMAP.md#phase-2-portable-build-boundary). The cached i386
  container now runs an ELF32 archive/decompression probe. The
  [native path probe](SEMANTIC_HISTORY.md#native-i386-archive-path-probe)
  exposes a concrete `CPbgFile` compatibility issue and verifies two path
  forms. The [input and worker probes](SEMANTIC_HISTORY.md#native-i386-input-and-worker-probes)
  also execute the real ELF32 Controller and normal worker bodies. See
  `.analysis/native-i386-compat/NOTES.md` for the adapters and remaining APIs.
  Repeated [Win32 screenshots](SEMANTIC_HISTORY.md#win32-screenshot-worker-under-the-clang-crt)
  work under Clang/Wine. The [native screenshot probe](SEMANTIC_HISTORY.md#native-screenshot-readback-and-worker-publication)
  also captures different menu frames and clears the worker token with
  private D3D readback and publication fixes. The
  [scratch native i386 link](SEMANTIC_HISTORY.md#scratch-native-i386-attract-mode-rotation)
  completed all three idle-triggered archive demos with the retail results.
  Its charge mismatch is now traced to the [D3D8 precision boundary](SEMANTIC_HISTORY.md#native-d3d8-device-precision-and-demo0):
  the native device left x87 in extended precision. Applying the device's
  single-precision default in a private adapter made all ten sampled
  fields bitwise equal throughout the [three-demo rotation](SEMANTIC_HISTORY.md#native-d3d8-precision-through-the-full-attract-rotation).
  The [same loose tape](SEMANTIC_HISTORY.md#native-d3d8-precision-on-the-recorded-loose-replay)
  still matches results and 24/26 fields; tracking-goal X/Y differ. A
  [bounded follow-up](SEMANTIC_HISTORY.md#upstream-source-of-the-native-loose-replay-camera-delta)
  reproduced the goal and center delta from a one-ULP enemy X change.
  The earlier divergence is the timed displacement published by ECL 67
  at input index 1,563. The ANM result-slot and screenshot CRT overlays
  remain private; a supported native backend is still open. With the
  saved no-vsync option clear, the [windowed native startup probe](SEMANTIC_HISTORY.md#native-refresh-retry-before-the-sound-loader-starts)
  now reaches the title after calibration and device restart by handling
  the unlaunched sound worker's null wait in the private backend. One
  [integrated native probe](SEMANTIC_HISTORY.md#native-refresh-restart-and-screenshots-in-one-run)
  covers that restart and changing screenshot pixels on the same ELF.
  Its SDL disk output matches the archived menu cue and a full title
  WAV playback through the exact loop splice. Other track transitions,
  preload playback on native, and MIDI remain open.

## Retained local inputs

- Current normal PE/map pairs:
  `build/position-independence/enemy-control-words/{regular,reordered}/`.
  `.analysis/enemy-control-words/check.py --full` layers changed objects over
  the accepted checkpoints. A bare base `build-whole.py --link-only` does
  not apply those layers. If caches are absent, build a fresh normal object
  set under the caps. The current Clang PE/map is in `build/modern-win32/`.
- Keep the target, original assets in `resources/private/`, game-specific
  Wine prefix, pinned tools, private Ghidra project, and `th095.cfg`.
  Keep `build/matching/`, the normal object layers, and current replay
  inputs/traces. Older duplicate PE/map pairs and the superseded Clang
  trial builds were pruned; use the current pairs for new comparisons.
- Untracked `config/runtime-scenarios.json`, `droid.resume.txt` and
  `scripts/runtime-diff.py` are separate work. Leave them alone. The
  SEM-341 stash is historical and should not be applied over this source.
