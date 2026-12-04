# TH095 reconstruction handoff

Continue on `semantic/pi-reconstruction`. The last source checkpoint is
`c8eaeda` (SEM-526). The only target is the original Japanese TH095 v1.02a
`resources/th095.exe`, SHA-256
`bb54f6fc54f0eeffaec416ca9f64aef32b5f59b7427fa5a6579f6538e0eddc07`.
Use Factory's shared runtime and pinned VC7.1 build 3077. Follow the
[workflow](RE_WORKFLOW.md) for preflight, resource limits and affected replay.
Read the [semantic index](SEMANTIC_INDEX.md) and [source map](SOURCE_MAP.md)
for ownership. Get current totals from
`python3 scripts/report-reconstruction-status.py --summary`.

## What passed

- The normal Windows i386 product passed the [link-time PI audit](POSITION_INDEPENDENCE.md)
  in regular and reversed object order. The audit covers game and library
  relocations, initialization, imports, shared storage, and copy bounds.
  These are link-time checks, not ASLR or a native port.
- SEM-524–526 share the title attract state, move the replay path and source
  into `ReplayManager.cpp`, and name the non-recording result states.
  The affected replays passed 4, 51 and 23 strict units respectively. SEM-526
  leaves the mapped sections of both normal PEs unchanged from SEM-525.
- The original and both link orders play a fresh retail-recorded tape through
  all 3,179 input indices with matching gameplay and input fields. Retail
  also plays a tape saved by the reversed link. The stage timer is sampled
  separately because its first tick depends on when the title clears.
  See [the replay evidence](POSITION_INDEPENDENCE.md#fresh-recording-and-save).

## Where to resume

- Pick one remaining exact/normal split from
  `config/semantic-profile-selector-debt.txt`. Options and Scene Select still
  have ANM emission adapters; inspect the earlier pinned probes before changing
  their call shapes. The normal ANM preload lock handles an observed race;
  don't drop it to reduce the selector count. Result state 10 has a known
  consumer but no established writer.
- `Controller::GetInput @ 0x00419AE0` is the only unmatched authored function
  and is deferred. The maintained body passes 1,312 linked behavior cases.
  The target has two unused frame slots and different keyboard register
  allocation. Use [the compiler notes](BUILD_MATCHING.md#getinput-keyboard-expression-probes)
  and `.analysis/controller-get-input/` before trying another natural form.

## Local inputs and caches

- Keep `resources/th095.exe`, `resources/private/` (including expansion saves
  and photos), this game's Wine prefix, `ghidra-project/`, and the pinned tools.
  Do not touch the untracked `config/runtime-scenarios.json`, `droid.resume.txt`,
  or `scripts/runtime-diff.py`. The old SEM-341 stash is historical; do not
  apply it over the current source.
- Current normal PEs and maps: `build/position-independence/result-playback-state/`.
  For incremental relinks, use the objects selected by
  `.analysis/pi/result-playback-state/build-normal.py`: the
  `build/whole-validation/obj/` base, SEM-525 objects from
  `build/position-independence/loose-replay/obj/`, and the current ResultScreen
  object. A bare `--link-only` on the base cache would omit those updates.
- Strict objects are under `build/matching/`. Keep the PI recipes and reports
  in `.analysis/pi/loose-replay/` and `.analysis/pi/result-playback-state/`,
  and their traces and private replay inputs under `build/position-independence/`.
  Runtime launchers stage their own executable copies; use the retained PE/map
  pairs, not old copies inside the trace directories.
