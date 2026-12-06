# TH095 reconstruction handoff

Continue on `semantic-readable`. [SEM-680](SEMANTIC_HISTORY.md#sem-680--separate-collision-from-capture-in-the-projectile-control-word)
gives the projectile control word one declaration. Collision and capture use
separate bits; projectile `+0x654` has no established collision role. The
10 affected translation units retain their strict matches. The current
[PI audit](POSITION_INDEPENDENCE.md) checks both link orders, including a full
scene 3-6 replay with all 26 gameplay fields matching retail.

## Starting point

- Read [AGENTS.md](../AGENTS.md), [architecture](ARCHITECTURE.md), and the
  [reconstruction workflow](RE_WORKFLOW.md). Use only original Japanese
  TH095 v1.02a (`resources/th095.exe`, pinned in `config/target.toml`)
  and [Factory's](SHARED_TOOLS.md) VC7.1 build 3077. Run target verification,
  the [live status report](../scripts/report-reconstruction-status.py), and
  tracking validation before changing reconstruction state.
- Run heavy jobs serially under
  `bash .analysis/controller-get-input/bounded.sh <command>` when available:
  one pinned CPU, 20% quota, 256 MiB `memory.high`, 384 MiB `memory.max`,
  and no swap. See [resource limits](RE_WORKFLOW.md#host-resource-limits)
  for the equivalent command. Replay affected exact units and transitive
  consumers; do not start with a full cold replay.
- The current VC7.1 normal PE/map pairs are in
  `build/position-independence/bullet-control-word/{regular,reordered}/`.
  `.analysis/bullet-control-word/check.py` assembles the local object layers;
  a bare `build-whole.py --link-only` does not. If caches are unavailable,
  build a fresh normal object set under the caps. The prior Clang PE/map
  is under `build/modern-win32/`; the prior private ELF is
  `build/probes/native-i386-compat/bullet-capture-link/th095-probe`.

## Next slice

Continue the semantic pass on `PhotoBullet::exStates`: trace each numbered
slot from transform setup to update before deciding which names and overlays
the runtime layout needs. Replay only its consumers. For future live PI
checks, `.analysis/bullet-control-word/trace-boundary.py` reads the game
state after the calculation chain when asynchronous sampling catches a
partial update.

## Acceptance boundaries

- The authored exact and COFF signature audits are complete; the
  [semantic audit](SEMANTIC_RECONSTRUCTION.md) is not. The five remaining
  [profile seams](SOURCE_MAP.md) include runtime fixes and proven emission
  differences. Do not add selectors or widen `PhotoCameraBulletEmission.inl`.
  Use TH08's closeout commits `0ae248c1` and `14ac8e72` as an audit method,
  not as evidence of TH095 layouts or field meanings.
- Clang Win32 completed all three [archive demos](SEMANTIC_HISTORY.md#clang-win32-full-attract-mode-rotation).
  Retail-created and Clang-created loose tapes finish and return to the
  browser. The [strict comparison](SEMANTIC_HISTORY.md#the-live-ecl-67-precision-boundary)
  still detects camera tracking differences that begin in upstream ECL 67
  movement. Keep the comparator and shared math unchanged absent stronger evidence.
- [Private native i386 probes](SEMANTIC_HISTORY.md#native-refresh-restart-and-screenshots-in-one-run)
  exercised refresh restart and screenshots; the
  [title WAV loop](SEMANTIC_HISTORY.md#native-title-music-through-the-loop-splice)
  also matches the source PCM through the splice. The
  [archive demo rotation](SEMANTIC_HISTORY.md#native-d3d8-precision-through-the-full-attract-rotation)
  matches sampled gameplay after applying the D3D8 x87 precision default.
  Native loose-replay tracking still differs. Public CI covers portable
  components, not a whole-game native product. A supported native backend,
  native preload/track transitions and MIDI remain open; see [ROADMAP.md](ROADMAP.md).

## Keep intact

Preserve the target, private assets, Wine prefix, pinned tools, Ghidra
project, game configuration, current object layers, maps, executables,
traces and the successful BGM capture. The untracked
`config/runtime-scenarios.json`, `droid.resume.txt` and
`scripts/runtime-diff.py` are separate work. Do not apply the historical
SEM-341 stash. Generated outputs and `.analysis/` are local, not delivered
by a Git checkout.
