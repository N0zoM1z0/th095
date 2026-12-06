# TH095 reconstruction handoff

Continue on `semantic-th08`. `d17e798` is the latest source checkpoint:
[SEM-723](SEMANTIC_HISTORY.md#sem-723--name-the-read-only-ecl-selector-at-0x2c50)
names ECL selector `0x2752` as a read-only signed word without guessing
its purpose. All affected exact units passed, both normal VC7.1 links and
Clang Win32 retained their mapped non-resource sections, and the native
ELF was unchanged. The authored exact and COFF signature audits are done;
the [semantic audit](SEMANTIC_RECONSTRUCTION.md) is not. Use TH08 commits
`0ae248c1` and `14ac8e72` for the audit method, not for TH095 layouts or names.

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
  `build/position-independence/ecl-opaque-selector/{regular,reordered}/`.
  `.analysis/ecl-opaque-selector/{check.py,normal-objects.txt}` record the
  layered link and its 88 objects. A bare `build-whole.py --link-only` does
  not assemble those layers. If they are unavailable, bootstrap a fresh
  normal object set under the caps. Clang Win32 is under `build/modern-win32/`;
  the [native preview](../platform/linux-i386/README.md) is `build/native-i386/th095`.

## Next bounded task

Trace the two spell-background scripts from `Background::StartSpellBackground`
(`0x00404A30`) through ECL callbacks 12/13 and 18/19, then their teardown
in `StopSpellBackground`. The first two scripts have wire IDs 0 and 1 in
all 25 catalog `enm*.anm` resources. The two inventory logs under
`.analysis/spell-background-anm/` cover the full catalog together; the first
stopped at an extraction size cap and the successful run resumed at
`enm17.anm` with a larger buffer. Labels 2 and 3 are not universal: only
`enm7`, `enm13`, and `enm14` have both on both scripts. Keep handle indices,
script IDs and labels separate. Check the shipped ECL publishers and the
interpreter's missing-label path before choosing names.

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
