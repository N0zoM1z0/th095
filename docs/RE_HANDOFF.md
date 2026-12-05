# TH095 reconstruction handoff

Continue on `semantic-readable`. The latest validated batch is
[SEM-608](SEMANTIC_HISTORY.md#sem-608--bind-the-d3d-look-at-inputs-in-c98).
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

MinGW i686 emits Main and SupervisorViewport now, as well as PBG, audio,
RunEcl and other ANM adapter clients. The probes use the existing portable
math branch. Next, check `Background.cpp`: `RenderObjects` jumps across
initializers, and `StartSpellBackground` takes the address of two `Float3`
temporaries. The ANM probe logs under `.analysis/anm-cast-cxx98/` also identify
Chain callback issues. Audit both the registrations and the callback types:
VC7.1 uses `/Gr`, while MinGW does not infer `__fastcall` from an unqualified
function type. The MSVC linker aliases and math emission boundary still need
work before there is a modern whole-game build.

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
  `build/position-independence/d3d-look-at-cxx98/{regular,reordered}/`.
  `.analysis/d3d-look-at-cxx98/check.py` layers the two updated normal objects
  over the previous checkpoints. A bare `--link-only` on the base cache omits
  those updates. If caches are absent, build a fresh normal object set
  with `python3 scripts/build-whole.py` and the resource limits.
- `build/matching/` and the normal object layers are retained, along with
  the current PE/map pairs, recent baselines, and runtime evidence. Older
  regenerated PE/map pairs from scoped passes and disposable probe copies
  were pruned. Use the current pair above for new comparisons; rebuild an
  older checkpoint only if you need its specific linked image.
