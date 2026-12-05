# TH095 reconstruction handoff

Continue on `semantic-readable`. The latest validated batch is
[SEM-613](SEMANTIC_HISTORY.md#sem-613--name-the-screeneffect-shake-choices).
The target is Japanese TH095 v1.02a at `resources/th095.exe`, pinned by
`config/target.toml`.
Use [Factory's runtime](SHARED_TOOLS.md) and VC7.1 build 3077. Get live totals
with `python3 scripts/report-reconstruction-status.py --summary`.

Run heavy jobs serially using
`bash .analysis/controller-get-input/bounded.sh <command>` or the equivalent
[resource limits](RE_WORKFLOW.md#host-resource-limits). Replay only affected
units and real transitive consumers.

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

A serial MinGW i686 syntax pass across production source, with the existing
portable math define, found two rejected translation units. Next, probe
`Controller.cpp`'s `__if_exists` and `__assume` before changing GetInput:
[its exact closure](BUILD_MATCHING.md#getinput-canonical-exact-closure) depends
on when VC7.1 prunes the bound-button arm. `AnmManager.cpp` still has the
legacy x87 polar body; Clang rejects its unqualified `fstp` operand. Do not
widen the x87 exception. The scan is in `.analysis/modern-windows-current/`;
syntax acceptance does not resolve the ANM linker aliases.

Chain still has some erased argument and return types. In particular,
`Supervisor::AddedCallback` can return `-2` on FPS-check failure; preserve it
when typing the lifetime callbacks.

The remaining ANM `AnmRawEntryView` is the serialized v4 entry, not its
loaded runtime owner. Keep that distinction when auditing the offset tables.
Result Screen state 10 still has no established writer.

## Retained local inputs

- Preserve `resources/th095.exe`, `resources/private/`, `th095.cfg`, the private
  Ghidra project, the game-specific Wine prefix, and the pinned tools. The
  untracked `config/runtime-scenarios.json`, `droid.resume.txt`, and
  `scripts/runtime-diff.py` are separate work. The SEM-341 stash is historical;
  do not apply it on top of this source.
- Current normal PE/map pairs are in
  `build/position-independence/screen-shake-choices/{regular,reordered}/`.
  `.analysis/screen-shake-choices/check.py` layers the updated ScreenEffect
  object over the previous checkpoints. A bare `--link-only` on the base cache
  omits those updates. If caches are absent, build a fresh normal object set
  with `python3 scripts/build-whole.py` and the resource limits.
- `build/matching/` and the normal object layers are retained, along with
  the current PE/map pairs, recent baselines, and runtime evidence. Older
  regenerated PE/map pairs from scoped passes and disposable probe copies
  were pruned. Use the current pair above for new comparisons; rebuild an
  older checkpoint only if you need its specific linked image.
