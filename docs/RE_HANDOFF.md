# TH095 reconstruction handoff

Continue on `semantic-readable`. The latest validated batch is
[SEM-627](SEMANTIC_HISTORY.md#sem-627--name-the-ecl-shot-operand-flags).
The target is Japanese TH095 v1.02a at `resources/th095.exe`, pinned by
`config/target.toml`.
Use [Factory's runtime](SHARED_TOOLS.md) and VC7.1 build 3077. Get live totals
with `python3 scripts/report-reconstruction-status.py --summary`.

Run heavy jobs serially. This host currently uses
`bash .analysis/controller-get-input/bounded.sh <command>` with one pinned
logical CPU at 20% quota, `memory.high=256 MiB`, `memory.max=384 MiB`, and no
new swap. Use these tighter settings with the [cgroup recipe](RE_WORKFLOW.md#host-resource-limits)
if the local wrapper is absent. Replay only affected units and real
transitive consumers.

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

`python3 scripts/build-modern-win32.py` reproduces the experimental Clang 18
MSVC-ABI game as `build/modern-win32/th095.exe`. It passed the input/device
and ANM factory checks and now matches retail's ten sampled gameplay fields
across all three archive demos. See [the attract-mode evidence](SEMANTIC_HISTORY.md#clang-win32-full-attract-mode-rotation).
The [Controller template controls](BUILD_MATCHING.md#getinput-canonical-exact-closure)
still change VC7.1 emission.

Both builds now use the shared constructor-free handle for ANM factory results.
The remaining photo focus-effect alias supplies a caller-owned result slot at
`EBP-4`. In `.analysis/anm-factory-value/`, a named or discarded result differs
only in stack homes, while placement construction adds code. Keep this ABI
boundary narrow while evaluating a modern product.

Next, replace the inherited shoot and bomb input names with TH095's aim
and photo roles. The fixed keyboard mappings and the live joystick bindings
publish the same two bits, and the menus use them for back and confirm.
`.analysis/input-action-names/` records the target evidence and candidate
edits. Compile a bounded pilot before replaying the shared-header closure.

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
  `build/position-independence/ecl-shot-operand-flags/{regular,reordered}/`.
  `.analysis/ecl-shot-operand-flags/check.py` layers the shot dispatcher over
  the previous checkpoints. A bare `--link-only` on the base cache
  omits those updates. If caches are absent, build a fresh normal object set
  with `python3 scripts/build-whole.py` and the resource limits.
- `build/matching/` and the normal object layers are retained, along with
  the current PE/map pairs, recent baselines, and runtime evidence. Older
  regenerated PE/map pairs from scoped passes and disposable probe copies
  were pruned. Use the current pair above for new comparisons; rebuild an
  older checkpoint only if you need its specific linked image.
