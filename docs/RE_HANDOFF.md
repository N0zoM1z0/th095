# TH095 reconstruction handoff

Continue on `semantic-readable`. The latest validated batch is
[SEM-616](SEMANTIC_HISTORY.md#sem-616--derive-the-drawinner-x87-operands-from-the-vertex-layout).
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

Clang 18 i686 MSVC-ABI probes now emit every production TU. The scratch
build in `.analysis/modern-msvc-abi/` uses case-resolved pinned SDK headers
and supplies the existing polar store width as a TU-local compiler option;
`DrawInner` itself now compiles without a source overlay. With the VC7.1 GUI
startup object selected explicitly, LLD's remaining unresolved symbols are
`__CxxFrameHandler3` and `g_ZunMemory`. Investigate the phantom release
allocation receiver and choose a CRT that supports Clang's real EH ABI.
Do not bind a modern exception frame to the legacy handler. The
[Controller template controls](BUILD_MATCHING.md#getinput-canonical-exact-closure)
still change VC7.1 emission.

Both builds now use the shared constructor-free handle for ANM factory results.
The remaining photo focus-effect alias supplies a caller-owned result slot at
`EBP-4`. In `.analysis/anm-factory-value/`, a named or discarded result differs
only in stack homes, while placement construction adds code. Keep this ABI
boundary narrow while evaluating a modern product.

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
  `build/position-independence/anm-draw-masm-operands/{regular,reordered}/`.
  `.analysis/anm-draw-masm-operands/check.py` layers the updated ANM draw
  object over the previous checkpoints. A bare `--link-only` on the base cache
  omits those updates. If caches are absent, build a fresh normal object set
  with `python3 scripts/build-whole.py` and the resource limits.
- `build/matching/` and the normal object layers are retained, along with
  the current PE/map pairs, recent baselines, and runtime evidence. Older
  regenerated PE/map pairs from scoped passes and disposable probe copies
  were pruned. Use the current pair above for new comparisons; rebuild an
  older checkpoint only if you need its specific linked image.
