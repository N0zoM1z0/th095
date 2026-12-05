# TH095 reconstruction handoff

Continue on `semantic-readable`. The latest validated source is SEM-605
(`0b582e0`); the handoff cleanup changes only documentation. The target is
Japanese TH095 v1.02a at `resources/th095.exe`, pinned by `config/target.toml`.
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

[SEM-605](SEMANTIC_HISTORY.md#sem-605--make-the-archive-read-error-path-standard-c)
makes the PBG error path valid C++98 without changing emitted VC7.1 code.
The MinGW i686 probe still rejects Main, ANM preload, and ECL. Reproduce with
`.analysis/modern-windows-probe/compile-sample.sh` and pass the requested
source paths.

Start with DirectSound. `CSoundManager` owns the interface returned by
`DirectSoundCreate8`; `SoundPlayer` borrows it without a separate reference.
VC7.1's SDK lets an `IDirectSound8 *` convert to `IDirectSound *`; MinGW's SDK
does not. The uncommitted two-line `.analysis/directsound8-borrow/pilot.patch`
keeps the actual interface type in the getter and borrowed field. Three
pinned VC7.1 structural probes matched (`InitializeDSound`, `LoadSound`,
`InitSoundBuffers`); the full affected replay, both normal links,
retail checks, and MinGW build are still pending for that patch. Afterward,
check the existing portable math branch, ANM adapter casts, and Main's
legacy SDK expressions. There is no modern whole-game build yet.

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
  `build/position-independence/pbg-portable-scope/{regular,reordered}/`.
  `.analysis/pbg-portable-scope/build-normal.py` layers the current Main,
  front-end, photo, ECL and input objects over the base normal cache.
  A bare `--link-only` on the base cache omits those updates. If caches are
  absent, build a fresh normal object set with `python3 scripts/build-whole.py`
  and the resource limits.
- `build/matching/` and the normal object layers are retained, along with
  the current PE/map pairs, recent baselines, and runtime evidence. Older
  regenerated PE/map pairs from scoped passes and disposable probe copies
  were pruned. Use the current pair above for new comparisons; rebuild an
  older checkpoint only if you need its specific linked image.
