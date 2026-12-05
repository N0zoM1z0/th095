# TH095 reconstruction handoff

Continue on `semantic-readable` from semantic checkpoint SEM-571. The target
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

[SEM-553](SEMANTIC_HISTORY.md#sem-553--share-main-across-exact-and-normal-builds)
shares all Main bodies apart from the proved DirectInput emission wrapper.
[SEM-558](SEMANTIC_HISTORY.md#sem-558--share-title-update-dispatch-after-the-load-gate)
shares title dispatch while preserving the normal load gate.
[SEM-559](SEMANTIC_HISTORY.md#sem-559--copy-the-canonical-enemy-spawn-template)
uses the real enemy template for both spawn methods. [SEM-560](SEMANTIC_HISTORY.md#sem-560--isolate-the-enemy-timeline-constructors-emission-phase)
puts the timeline constructor's compiler-only phase in a single adapter.
[SEM-561](SEMANTIC_HISTORY.md#sem-561--give-cardinf-its-owning-type-and-chain-callbacks)
names the CardInf owner. [SEM-562](SEMANTIC_HISTORY.md#sem-562--type-the-hud-callbacks-and-their-anm-handles)
types FrontInf's callbacks, restart handles and timer interrupts.
[SEM-563](SEMANTIC_HISTORY.md#sem-563--use-canonical-anm-calls-in-the-photo-camera)
uses the canonical photo ANM receivers and proves why the focus effect
still needs a supplied return slot.
[SEM-564](SEMANTIC_HISTORY.md#sem-564--name-the-frontinf-owner) names
the real FrontInf allocation.
[SEM-565](SEMANTIC_HISTORY.md#sem-565--name-gametaskinf-and-type-its-chain-callbacks)
names the GameTask owner, the active slot and the completion countdown.
[SEM-566](SEMANTIC_HISTORY.md#sem-566--name-the-iteminf-pool-and-its-homing-phase)
names the ItemInf pool, homing phase and callbacks.
[SEM-567](SEMANTIC_HISTORY.md#sem-567--give-photoinf-its-owning-type-and-typed-callbacks)
names the PhotoInf allocation and types the capture/display callbacks.
[SEM-568](SEMANTIC_HISTORY.md#sem-568--give-playerinf-its-owning-type-and-three-typed-callbacks)
names PlayerInf and types all three Chain entry points.
[SEM-569](SEMANTIC_HISTORY.md#sem-569--name-the-bulletinf-pool-and-its-chain-callbacks)
names BulletInf's pool, cursor sentinel and Chain callbacks.
[SEM-570](SEMANTIC_HISTORY.md#sem-570--name-the-enemyinf-pool-and-its-chain-callbacks)
names EnemyInf's pool, timeline cursors and callbacks. Both spawn methods
retain the retail one-past return when full.
[SEM-571](SEMANTIC_HISTORY.md#sem-571--separate-the-ecl-manager-from-its-file-view)
names the allocated ECL manager and keeps the rebased file view separate.
Next audit the allocated front-end controller, its callbacks and the
distinct scene/title loading results. Result Screen state 10 still has
no established writer.

## Retained local inputs

- Preserve `resources/th095.exe`, `resources/private/`, `th095.cfg`, the private
  Ghidra project, the game-specific Wine prefix, and the pinned tools. The
  untracked `config/runtime-scenarios.json`, `droid.resume.txt`, and
  `scripts/runtime-diff.py` are separate work. The SEM-341 stash is historical;
  do not apply it on top of this source.
- Current normal PE/map pairs are in
  `build/position-independence/ecl-script-owner/{regular,reordered}/`.
  `.analysis/ecl-script-owner/build-normal.py` layers the current Main,
  front-end, photo, ECL and input objects over the base normal cache.
  A bare `--link-only` on the base cache omits those updates. If caches are
  absent, build a fresh normal object set with `python3 scripts/build-whole.py`
  and the resource limits.
- Canonical objects live in `build/matching/`. The Controller evidence is
  under `.analysis/controller-get-input/`; PI recipes, traces, and private
  replay inputs are retained. Old probe intermediates and redundant historic
  `*-before` executables were pruned; do not use those paths as the current
  baseline.
