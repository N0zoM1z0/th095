# TH095 reconstruction handoff

Continue on `semantic-readable` from semantic checkpoint SEM-573. The target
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

[SEM-573](SEMANTIC_HISTORY.md#sem-573--separate-score-save-ownership-from-file-records)
separates the save allocation and the two Best Shot buffers from the wire
prefix. Both normal links retain the score and Best Shot round trips.
See the [semantic index](SEMANTIC_INDEX.md) for other accepted owners.

Next audit the static text renderer and its GDI buffer and font lifetimes
in `TextRenderer.hpp` and `TextRenderer.cpp`. Result Screen state 10 still
has no established writer.

## Retained local inputs

- Preserve `resources/th095.exe`, `resources/private/`, `th095.cfg`, the private
  Ghidra project, the game-specific Wine prefix, and the pinned tools. The
  untracked `config/runtime-scenarios.json`, `droid.resume.txt`, and
  `scripts/runtime-diff.py` are separate work. The SEM-341 stash is historical;
  do not apply it on top of this source.
- Current normal PE/map pairs are in
  `build/position-independence/result-save-owner/{regular,reordered}/`.
  `.analysis/result-save-owner/build-normal.py` layers the current Main,
  front-end, photo, ECL and input objects over the base normal cache.
  A bare `--link-only` on the base cache omits those updates. If caches are
  absent, build a fresh normal object set with `python3 scripts/build-whole.py`
  and the resource limits.
- Canonical objects live in `build/matching/`. The Controller evidence is
  under `.analysis/controller-get-input/`; PI recipes, traces, and private
  replay inputs are retained. Old probe intermediates and redundant historic
  `*-before` executables were pruned; do not use those paths as the current
  baseline.
