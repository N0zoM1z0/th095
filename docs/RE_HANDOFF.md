# TH095 reconstruction handoff

Continue on `semantic-readable`. The latest accepted source batch is
[SEM-641](SEMANTIC_HISTORY.md#sem-641--separate-anm-instruction-records-from-runtime-vms)
(`5d4c642`). It separates the serialized ANM instruction and selector domains
from runtime VMs and names opcodes 82 and 85. The affected exact units, both
normal link orders, the Clang build and focused four-image cases passed.
There is no unfinished tracked source patch or active build.

Use only Japanese TH095 v1.02a at `resources/th095.exe`, pinned by
`config/target.toml`, and [Factory's runtime](SHARED_TOOLS.md) with VC7.1
build 3077. Run heavy jobs serially with
`bash .analysis/controller-get-input/bounded.sh <command>`: one logical CPU
at 20% quota, `memory.high=256 MiB`, `memory.max=384 MiB`, no new swap.
Use the [cgroup recipe](RE_WORKFLOW.md#host-resource-limits) if the local
wrapper is absent. Replay only affected units and actual transitive
consumers. Get live coverage from
`python3 scripts/report-reconstruction-status.py --summary`.

## What remains

- Authored exact comparisons and the authored COFF calling-convention audit
  are complete, but [semantic acceptance](SEMANTIC_RECONSTRUCTION.md) is not.
  Use TH08's `semantic/readability-protocols` closeout (`0ae248c1`,
  `14ac8e72`) as the audit method, not as evidence for TH095 names or layout.
  Review secondary protocols, real ownership gaps and the remaining
  [profile differences](SOURCE_MAP.md) by subsystem. Preserve unknowns with
  no independent producer/consumer evidence. In particular, do not widen
  the `PhotoCameraBulletEmission.inl` result-slot adapter or add profile
  selectors under `src/`.
- The [experimental Clang Win32 game](../README.md#experimental-clang-win32-build)
  completed all three [archive demos](SEMANTIC_HISTORY.md#clang-win32-full-attract-mode-rotation).
  The longer loose-file replay attempt reached 2,159 of 3,179 input indices
  before the host deadline, still advancing. It loaded the expected tape;
  24 of 26 gameplay/input fields agreed bitwise. X/Y viewfinder positions
  differed by at most 0.000031 world units; stage-clock phase is separate.
  There is no terminal/result or return-to-browser evidence yet. For a full
  check, `.analysis/modern-loose-replay/NOTES.md` gives the staged command,
  capped timeout, retail reference, and strict comparison. The precision
  probe in `.analysis/photo-tracking-precision/` does not establish the
  cause of the live residual. No replay run is queued.
- Public CI covers native components. The Clang whole-game link targets
  Win32 i386, not native Linux; whole-game modern CI and platform adapters
  remain [open](ROADMAP.md#phase-2-portable-build-boundary).

## Retained local inputs

- Current normal PE/map pairs:
  `build/position-independence/anm-instruction-wire/{regular,reordered}/`.
  `.analysis/anm-instruction-wire/check.py` layers the changed objects over
  the accepted checkpoints. A bare base `build-whole.py --link-only` does
  not apply those layers. If caches are absent, build a fresh normal object
  set under the caps. The current Clang PE/map is in `build/modern-win32/`.
- Keep the target, original assets in `resources/private/`, game-specific
  Wine prefix, pinned tools, private Ghidra project, and `th095.cfg`.
  Keep `build/matching/`, the normal object layers, and current replay
  inputs/traces. Older duplicate PE/map pairs and the superseded Clang
  trial builds were pruned; use the current pairs for new comparisons.
- Untracked `config/runtime-scenarios.json`, `droid.resume.txt` and
  `scripts/runtime-diff.py` are separate work. Leave them alone. The
  SEM-341 stash is historical and should not be applied over this source.
