# TH095 reconstruction handoff

The [TH08-method authored semantic and protocol audit](SEMANTIC_HISTORY.md#th08-method-authored-semantic-closeout)
is complete for the authored source. The last source checkpoints name
[ANM upload formats](SEMANTIC_HISTORY.md#sem-740--name-anm-upload-formats-and-the-embedded-source-argument),
[score row delays](SEMANTIC_HISTORY.md#sem-741--name-the-score-breakdown-row-delay),
and [MIDI file metadata](SEMANTIC_HISTORY.md#sem-742--separate-midi-file-metadata-from-wire-status).
Use `scripts/report-reconstruction-status.py --summary` for live coverage.

The [readability pass](SEMANTIC_HISTORY.md#sem-743--replace-stack-layout-scaffolding-with-ordinary-source)
is on branch `readability/natural-source`. When a change moves a stack frame,
follow the [VC7.1 frame rules](BUILD_MATCHING.md#stack-frames-under-vc71-name-buckets-and-inline-reservations)
instead of adding storage or aliases. Open item: the remaining locals
aggregates, which stand in for `var_order`.

## Start here

- Read [AGENTS.md](../AGENTS.md), [architecture](ARCHITECTURE.md), the
  [workflow](RE_WORKFLOW.md), and the [semantic index](SEMANTIC_INDEX.md).
  Verify the pinned Japanese TH095 v1.02a target, generate live status, and
  validate tracking. Use [Factory's](SHARED_TOOLS.md) VC7.1 build 3077.
- Run heavy jobs serially with
  `bash .analysis/controller-get-input/bounded.sh <command>`: one pinned
  CPU, 20% quota, 256 MiB `memory.high`, 384 MiB `memory.max`, no swap.
  [Equivalent command](RE_WORKFLOW.md#host-resource-limits). Replay affected
  exact units and transitive consumers rather than cold-replaying by default.
- The current normal VC7.1 PE/map pairs are in
  `build/position-independence/midi-file-event-prefix/{regular,reordered}/`.
  `.analysis/midi-file-event-prefix/normal-objects.txt` records the layered
  link inputs; `.analysis/semantic-spell-background/normal.py` rebuilds only
  the changed sources before relinking. A bare `build-whole.py --link-only` does
  not assemble those layers. If they are unavailable, bootstrap a fresh
  normal object set under the caps. Clang Win32 is under `build/modern-win32/`;
  the [native preview](../platform/linux-i386/README.md) is `build/native-i386/th095`.

## Retained compiler and runtime boundaries

The replay initializer's nearest scratch-free frame
matched 580 of 582 bytes but moved the live seed from `EBP-0x0E` to
`EBP-0x10` (`.analysis/replay-init-frame/`). Keep the current layout unless
a natural form preserves the actual stack homes.

The [preload lock and replay scan-worker transport](SOURCE_MAP.md#build-selectors)
are the two remaining profile seams. The normal postload lock prevents a
reproduced duplicate upload ([RT-007](RUNTIME_ISSUES.md)); the normal replay
worker uses the typed startup bridge. Preserve both when revisiting the seams.
The shared timeline [constructor phase](BUILD_MATCHING.md#enemy-manager-constructor-timeline-owned-0x28-construction-phase-2026-09-06)
and Microsoft x86 camera return-slot adapter are separate from those seams.
For `UpdateCharge`, the nearest natural initializer reversed the retail
stack homes for the VM result and ramp timer; scoping and naming the locals
did not fix it. Check the entire frame and real factory destination before
retiring that alias.

## Runtime evidence to reuse

- Clang Win32 completed all three [archive demos](SEMANTIC_HISTORY.md#clang-win32-full-attract-mode-rotation).
  Scene 1-1 loose tapes recorded by retail and Clang both match retail on
  26 sampled fields after the [ECL 67 fix](SEMANTIC_HISTORY.md#sem-691--keep-the-ecl-67-trig-result-wide-on-clang-i386)
  through results and return to the Replay Browser. Clock phase is separate.
- The [repository-built Linux i386 preview](SEMANTIC_HISTORY.md#reproducible-native-linux-i386-preview)
  matched gameplay samples in all three archive demos. The [timeline
  rerun](SEMANTIC_HISTORY.md#native-scene-3-6-replay-after-sharing-the-timeline-constructor)
  passed scene 3-6 through return to title; the selector-only change retained
  that ELF's bytes. [Native Music Room](SEMANTIC_HISTORY.md#native-music-room-track-changes)
  passed track changes and title restoration with and without preload.
  Public CI covers portable components, not the ELF. Native MIDI,
  64-bit ports and packaging are still open.
- The [replay load publication window](RUNTIME_ISSUES.md#replay-load-publication-can-split-a-calc-pass)
  is present in retail. On the same native ELF, a controlled publication
  between calc callbacks reproduced demo 1's early death and return to
  title. Publishing before the replay callback preserved the full demo.
  The separate standalone run matched all sampled fields at the original
  indices; the failed rotation is not counted as a pass.
- If future replay traces disagree during an update,
  `.analysis/bullet-control-word/trace-boundary.py` samples after the calc chain.

## Keep intact

Keep the retail target, private assets and configuration, Wine prefix, pinned
tools, Ghidra project, current object layers, and useful maps, traces and BGM
capture. The untracked `config/runtime-scenarios.json`, `droid.resume.txt` and
`scripts/runtime-diff.py` are separate work. Do not apply the old SEM-341
stash. The build caches and `.analysis/` evidence are local, not included in
Git. Superseded compiler scratch PDBs are disposable; linked symbol PDBs are not.
