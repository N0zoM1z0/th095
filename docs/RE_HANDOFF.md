# TH095 reconstruction handoff

Continue on `semantic-readable` from semantic checkpoint SEM-550. The target
is the original Japanese TH095 v1.02a at `resources/th095.exe`, pinned by
`config/target.toml`.
Use [Factory's runtime](SHARED_TOOLS.md), VC7.1 build 3077, and the [bounded
workflow](RE_WORKFLOW.md). Get live totals with
`python3 scripts/report-reconstruction-status.py --summary`.

## Accepted baseline

- Every confirmed authored function is exact. The last one,
  [`Controller::GetInput`](BUILD_MATCHING.md#getinput-canonical-exact-closure),
  passed its complete 2,662-byte comparison and all 22 relocations. All eight
  Controller units passed. Both normal link orders passed the 1,312-case retail
  input comparison and the two-device joystick checks.
- The [full Windows i386 link-order audit](POSITION_INDEPENDENCE.md#current-windows-i386-link-audit)
  is from SEM-525. SEM-526 left the mapped sections unchanged and tested
  [fresh recording and replay](POSITION_INDEPENDENCE.md#fresh-recording-and-save).
  The later Controller change was checked in scope, not by repeating that full
  audit. Link-time movement is not ASLR or a native port.

## Next bounded task

[SEM-549](SEMANTIC_HISTORY.md#sem-549--share-title-menu-anm-call-sites)
removes both title ANM selectors. [SEM-550](SEMANTIC_HISTORY.md#sem-550--use-the-canonical-vm-type-at-front-end-lookup-sites)
removes the old VM and sprite layouts. Next try sharing the remaining
front-end POD calls: keep the stored handle's trivial representation and
separately check creation, lookup, and interrupt emission. The split in `SceneControllerDraw.cpp`
is the RT-001 pending-load guard, not a drawing difference: retail returns
`BREAK` with its worker active, normal returns `CONTINUE` without calling
Update while pending. Preserve it unless timing and Chain evidence supports
a shared replacement. The ANM preload lock addresses an observed race;
Result Screen state 10 still has no established writer.

## Retained local inputs

- Preserve `resources/th095.exe`, `resources/private/`, `th095.cfg`, the private
  Ghidra project, the game-specific Wine prefix, and the pinned tools. The
  untracked `config/runtime-scenarios.json`, `droid.resume.txt`, and
  `scripts/runtime-diff.py` are separate work. The SEM-341 stash is historical;
  do not apply it on top of this source.
- Current normal PE/map pairs are in
  `build/position-independence/scene-canonical-vm/{regular,reordered}/`.
  `.analysis/scene-canonical-vm/build-normal.py` layers the current title,
  photo, ECL and input objects over the base normal cache.
  A bare `--link-only` on the base cache omits those updates. If caches are
  absent, build a fresh normal object set with `python3 scripts/build-whole.py`
  and the resource limits.
- Canonical objects live in `build/matching/`. The Controller evidence is
  under `.analysis/controller-get-input/`; PI recipes, traces, and private
  replay inputs are retained. Old probe intermediates and redundant historic
  `*-before` executables were pruned; do not use those paths as the current
  baseline.
