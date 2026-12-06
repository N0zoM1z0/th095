# TH095 reconstruction handoff

Continue on `gpt-6.2-sol/semantic-th08`. [SEM-724](SEMANTIC_HISTORY.md#sem-724--separate-spell-background-scripts-from-retained-vm-handles)
and [SEM-725](SEMANTIC_HISTORY.md#sem-725--name-spell-background-appearance-requests)
separate the spell-background base/overlay scripts, their VM handles, and
the optional appearance labels. Affected strict comparisons passed. Retail
and both normal VC7.1 links agree on the queued, immediate and timed label
requests, including a missing handler. [SEM-726](SEMANTIC_HISTORY.md#sem-726--separate-laser-body-and-tail-anm-selection)
then names the laser tail's color bank and shared activation request.
[SEM-727](SEMANTIC_HISTORY.md#sem-727--name-the-title-vm-dismissal-at-gameplay-handoff)
separates the title VM sweep from the badge fade at gameplay handoff;
[SEM-728](SEMANTIC_HISTORY.md#sem-728--name-the-player-aim-effect-layer-and-release)
records how releasing aim retires the separate effect VM.
[SEM-729](SEMANTIC_HISTORY.md#sem-729--remove-the-retired-anm-initializer-declaration-switch)
removes an unused selector; pinned controls still require the initializer's
existing eight-byte emission phase.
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
  `build/position-independence/anm-loaded-frame/{regular,reordered}/`.
  `.analysis/anm-loaded-frame/normal-objects.txt` records the layered
  link inputs; `.analysis/semantic-spell-background/normal.py` rebuilds only
  the changed sources before relinking. A bare `build-whole.py --link-only` does
  not assemble those layers. If they are unavailable, bootstrap a fresh
  normal object set under the caps. Clang Win32 is under `build/modern-win32/`;
  the [native preview](../platform/linux-i386/README.md) is `build/native-i386/th095`.

## Next bounded task

Audit the scene asset paths in `SceneDefinition` (`+0x0C..+0x18`). The
static catalog is used by the Background, EnemyInf and music loaders;
all 93 retail records point into `.rdata` for each path
(`.analysis/scene-readonly-paths/retail-paths.log`). `mission.msg` writes
distinct score/title/face fields. Trace the ECL and MIDI parameter consumers
before qualifying the paths. `Background.hpp` also declares seven legacy
resource arrays that currently have no definitions or callers.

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
- If future replay traces disagree during an update,
  `.analysis/bullet-control-word/trace-boundary.py` samples after the calc chain.

## Keep intact

Keep the retail target, private assets and configuration, Wine prefix, pinned
tools, Ghidra project, current object layers, and useful maps, traces and BGM
capture. The untracked `config/runtime-scenarios.json`, `droid.resume.txt` and
`scripts/runtime-diff.py` are separate work. Do not apply the old SEM-341
stash. The build caches and `.analysis/` evidence are local, not included in
Git. Superseded compiler scratch PDBs are disposable; linked symbol PDBs are not.
