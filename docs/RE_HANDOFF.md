# TH095 reconstruction handoff

Continue on `semantic-th08` after merging PR #3 into `main`.
[SEM-691](SEMANTIC_HISTORY.md#sem-691--keep-the-ecl-67-trig-result-wide-on-clang-i386)
corrects the ECL 67 precision difference seen on Clang i386.
[SEM-692](SEMANTIC_HISTORY.md#sem-692--name-the-photo-score-breakdown-labels)
names the `photo.anm` score labels.
[SEM-693](SEMANTIC_HISTORY.md#sem-693--name-frontanm-scripts-and-music-title-variants)
names the `front.anm` script selections, including the five music title variants.
[SEM-694](SEMANTIC_HISTORY.md#sem-694--separate-pause-anm-scripts-from-result-vm-slots)
separates the `pause.anm` scripts from their result-screen VM slots.
[SEM-695](SEMANTIC_HISTORY.md#sem-695--name-the-loading-animation-scripts-and-exits)
names the three `nowloading.anm` scripts and the fade and delete paths.
[SEM-696](SEMANTIC_HISTORY.md#sem-696--identify-the-title-version-badge)
identifies the separate title version badge and its interrupt labels.
[SEM-697](SEMANTIC_HISTORY.md#sem-697--name-the-writable-text-rows-and-card-animations)
names the writable text rows and the card banner/caption scripts.
[SEM-698](SEMANTIC_HISTORY.md#sem-698--share-the-retail-title-load-dispatch)
removes the separate normal title-load callback. Both normal layouts now
use the retail Chain behavior while the title worker is active.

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
  `build/position-independence/title-load-gate-accepted/{regular,reordered}/`.
  `.analysis/title-load-gate-accepted/verify.sh` uses the local object layers;
  a bare `build-whole.py --link-only` does not assemble those layers. If caches are unavailable,
  build a fresh normal object set under the caps. The Clang PE/map is
  under `build/modern-win32/`; the most recent replayed private ELF is
  `build/probes/native-i386-compat/current-source/front-labels-retry/th095-probe`.

## Next slice

The VC7.1 camera probe still has a frame-allocation difference: the closest
natural world-VM result initializer puts the result at `ebp-0x10` and the
ramp's timer value at `ebp-4`; retail has those homes reversed. Neither scoping
the initializer nor naming the two live locals moved both homes to their
target slots. Check the whole `UpdateCharge` body and real factory
destination before retiring the alias.
The main ECL, timeline and ANM dispatch domains have retail-table checks,
including the ECL operand and STD object fallback paths. Use the decoded
`title.anm` inventory in `.analysis/text-ascii-anm/` for the next menu
resource slice. Keep the remaining profile seams distinct from
portable-runtime work.
For future live PI checks,
`.analysis/bullet-control-word/trace-boundary.py` samples after the calc chain
when asynchronous sampling catches a partial update.

## Acceptance boundaries

- The authored exact and COFF signature audits are complete; the
  [semantic audit](SEMANTIC_RECONSTRUCTION.md) is not. The four remaining
  [profile seams](SOURCE_MAP.md) include runtime fixes and proven emission
  differences. Do not add selectors or widen `PhotoCameraBulletEmission.inl`.
  Use TH08's closeout commits `0ae248c1` and `14ac8e72` as an audit method,
  not as evidence of TH095 layouts or field meanings.
- Clang Win32 completed all three [archive demos](SEMANTIC_HISTORY.md#clang-win32-full-attract-mode-rotation).
  Retail-created and Clang-created loose tapes finish and return to the
  browser. After the [ECL 67 change](SEMANTIC_HISTORY.md#sem-691--keep-the-ecl-67-trig-result-wide-on-clang-i386),
  both scene 1-1 tapes (Clang-recorded and retail-recorded) match retail
  on all 26 sampled gameplay and input fields through results and return
  to the Replay Browser. Stage-clock phase is measured separately.
- [Private native i386 probes](SEMANTIC_HISTORY.md#native-refresh-restart-and-screenshots-in-one-run)
  exercised refresh restart and screenshots; the
  [title WAV loop](SEMANTIC_HISTORY.md#native-title-music-through-the-loop-splice)
  also matches the source PCM through the splice. The
  [archive demo rotation](SEMANTIC_HISTORY.md#current-source-native-i386-link-and-attract-rotation)
  matches sampled gameplay in all three demos through `04f7ea8`. The two
  native loose-replay windows match
  the sampled ECL 67 displacement and camera fields (clock phase apart).
  Public CI covers portable components, not a whole-game native product.
  A supported native backend,
  native preload/track transitions and MIDI remain open; see [ROADMAP.md](ROADMAP.md).

## Keep intact

Preserve the target, private assets, Wine prefix, pinned tools, Ghidra
project, game configuration, current object layers, maps, executables,
traces and the successful BGM capture. The untracked
`config/runtime-scenarios.json`, `droid.resume.txt` and
`scripts/runtime-diff.py` are separate work. Do not apply the historical
SEM-341 stash. Generated outputs and `.analysis/` are local, not delivered
by a Git checkout.
