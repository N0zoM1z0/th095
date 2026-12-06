# TH095 reconstruction handoff

Continue on `semantic-th08` after merging PR #3 into `main`.
[SEM-683](SEMANTIC_HISTORY.md#sem-683--borrow-ecl-subroutine-location-words-rather-than-pointer-objects)
keeps relocated subroutine entries as 32-bit words until lookup.
[SEM-684](SEMANTIC_HISTORY.md#sem-684--name-only-the-established-ecl-timer-reset-storage)
groups the two ECL timer-reset words without inventing a callback role.
[SEM-685](SEMANTIC_HISTORY.md#sem-685--keep-background-object-locations-as-32-bit-table-words)
keeps Background's rebased object table as 32-bit location words.
[SEM-686](SEMANTIC_HISTORY.md#sem-686--give-the-scene-score-flag-word-one-declaration)
removes the raw union view of the SC flag word.
[SEM-687](SEMANTIC_HISTORY.md#sem-687--address-the-st-replay-label-cursors-as-bytes)
keeps the ST label cursors and RNG fill in one aggregate.
[SEM-688](SEMANTIC_HISTORY.md#sem-688--keep-each-scheduled-ecl-subroutine-as-one-word)
narrows the scheduled call word only at dispatch.
[SEM-689](SEMANTIC_HISTORY.md#sem-689--use-direct-anm-sprite-glyph-and-mix-color-fields)
removes redundant views of the ANM vectors, glyph bytes and mix-color pair.
[SEM-690](SEMANTIC_HISTORY.md#sem-690--name-the-fixed-auxiliary-scripts-in-bulletanm)
names the fixed auxiliary scripts in `bullet.anm`.
Affected exact units and mapped bytes in both normal links are preserved.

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
  `build/position-independence/bullet-auxiliary-scripts/{regular,reordered}/`.
  `.analysis/bullet-auxiliary-scripts/check.py` assembles the local object layers;
  a bare `build-whole.py --link-only` does not. If caches are unavailable,
  build a fresh normal object set under the caps. The Clang PE/map is
  under `build/modern-win32/`; the fresh private ELF is
  `build/probes/native-i386-compat/current-source/th095-probe`.

## Next slice

The [ECL 67 precision probe](SEMANTIC_HISTORY.md#the-live-ecl-67-precision-boundary)
did not find a shared expression that preserves VC7.1 matching and removes
Clang's early rounding. Keep production math and the comparator unchanged.
The [fresh native i386 link](SEMANTIC_HISTORY.md#current-source-native-i386-link-and-attract-rotation)
rebuilt all 88 game objects and matched all three archive demos on the
sampled gameplay fields. The ECL 67 wide-return candidate will relink
one object and compare the loose replay's displacement and tracking
windows. The two game-source adaptations remain private.
The current VC7.1 camera probe tests whether initializing the real
world-VM result in a local can replace its emission alias. Check the
whole `UpdateCharge` body and the factory destination, not just extent.
For future live PI checks,
`.analysis/bullet-control-word/trace-boundary.py` samples after the calc chain
when asynchronous sampling catches a partial update.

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
