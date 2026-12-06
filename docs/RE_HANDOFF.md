# TH095 reconstruction handoff

Continue on `gpt-6.2-sol/semantic-th08`. The latest batches close
[scene path borrowing](SEMANTIC_HISTORY.md#sem-730--borrow-scene-resource-names-as-read-only-strings),
[FrontInf's timer slots](SEMANTIC_HISTORY.md#sem-731--name-the-six-embedded-timer-vm-slots),
the [laser sample grid](SEMANTIC_HISTORY.md#sem-732--name-the-shared-laser-sample-grid),
and the five [title-menu return substates](SEMANTIC_HISTORY.md#sem-733--use-the-destination-substate-on-return-to-title).
[SEM-734](SEMANTIC_HISTORY.md#sem-734--bind-the-ordinary-loads-bit-8-write-to-the-task)
uses the existing task flag without inventing a reader; [SEM-735](SEMANTIC_HISTORY.md#sem-735--name-the-background-objects-cull-result-by-its-polarity)
corrects `IsCulled` to match the draw loop's skip condition.
[SEM-736](SEMANTIC_HISTORY.md#sem-736--name-the-bgm-queues-per-command-steps)
separates the BGM load and release schedules;
[SEM-737](SEMANTIC_HISTORY.md#sem-737--separate-requested-anm-layers-from-script-assigned-layers)
shows that ANM initialization clears the factory's requested layer before
any script chooses its actual layer. [SEM-738](SEMANTIC_HISTORY.md#sem-738--name-the-d3dx-vector-views-at-api-calls)
names the D3DX XYZ boundary and preserves DrawMode7's separate U-as-W view.
[SEM-739](SEMANTIC_HISTORY.md#sem-739--separate-configuration-binding-positions-from-device-selectors)
distinguishes the six serialized binding positions from device assignments.
[SEM-740](SEMANTIC_HISTORY.md#sem-740--name-anm-upload-formats-and-the-embedded-source-argument)
keeps texture conversion requests separate from wire formats and source kinds.
[SEM-741](SEMANTIC_HISTORY.md#sem-741--name-the-score-breakdown-row-delay)
identifies the score overlay's per-row animation wait; [SEM-742](SEMANTIC_HISTORY.md#sem-742--separate-midi-file-metadata-from-wire-status)
separates the MIDI file meta-event prefix from device messages.
The affected strict comparisons, both normal Win32 links, Clang Win32,
native i386 layout, and scoped runtime cases passed.
The authored exact and COFF signature audits are done; the
[semantic audit](SEMANTIC_RECONSTRUCTION.md) is not. Use TH08 commits
`0ae248c1` and `14ac8e72` for method, not layouts or names.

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

## Next bounded task

Verify the branch as a whole against the authored readability and protocol
audit, using the retained exact objects and independent runtime evidence.

Review the remaining ABI and frame-shape exceptions against their
negative controls. The replay initializer's nearest scratch-free frame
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
  is present in retail. A native rotation completed demos 0 and 2 but
  started demo 1 one player update ahead and returned early. A focused run
  of demo 1 on the identical ELF matched all sampled gameplay rows at the
  original indices and returned to title.
- If future replay traces disagree during an update,
  `.analysis/bullet-control-word/trace-boundary.py` samples after the calc chain.

## Keep intact

Keep the retail target, private assets and configuration, Wine prefix, pinned
tools, Ghidra project, current object layers, and useful maps, traces and BGM
capture. The untracked `config/runtime-scenarios.json`, `droid.resume.txt` and
`scripts/runtime-diff.py` are separate work. Do not apply the old SEM-341
stash. The build caches and `.analysis/` evidence are local, not included in
Git. Superseded compiler scratch PDBs are disposable; linked symbol PDBs are not.
