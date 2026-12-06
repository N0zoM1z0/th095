# TH095 reconstruction handoff

Continue on `semantic-th08`. The [Scene Select palette](SEMANTIC_HISTORY.md#sem-713--give-the-scene-palette-all-twelve-groups)
owns all twelve groups, and its [heading and navigation art](SEMANTIC_HISTORY.md#sem-714--name-the-scene-select-heading-and-navigation-art)
are named. Background and ResultScreen now use the [ANM VM flag fields](SEMANTIC_HISTORY.md#sem-715--use-vm-flag-fields-in-background-and-resultscreen)
directly. The camera also uses a [single flag representation](SEMANTIC_HISTORY.md#sem-717--use-one-camera-flag-representation).
The [photo-score word](SEMANTIC_HISTORY.md#sem-712--give-the-photo-score-word-one-bitfield-owner)
has one representation across the camera, HUD and score file.
Recent submenu animation findings begin at [SEM-699](SEMANTIC_HISTORY.md#sem-699--name-the-three-title-row-animation-families).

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
  `build/position-independence/enemy-timeline-shared/{regular,reordered}/`.
  `.analysis/enemy-timeline-shared/check.py` uses the local object layers;
  a bare `build-whole.py --link-only` does not assemble them. If caches are unavailable,
  build a fresh normal object set under the caps. The Clang PE/map is
  under `build/modern-win32/`. The [native preview](../platform/linux-i386/README.md)
  builds `build/native-i386/th095`; build, layout and screenshot logs
  are in `.analysis/native-build-route/`. The earlier native focus witness
  is in `.analysis/camera-factory-native/`.

## Next slice

The VC7.1 camera probe still has a frame-allocation difference: the closest
natural world-VM result initializer puts the result at `ebp-0x10` and the
ramp's timer value at `ebp-4`; retail has those homes reversed. Neither scoping
the initializer nor naming the two live locals moved both homes to their
target slots. Check the whole `UpdateCharge` body and real factory
destination before retiring the alias.
The main ECL, timeline and ANM dispatch domains have retail-table checks,
including the ECL operand and STD object fallback paths. The photo mask,
viewfinder and captured-photo preview labels now have separate names.
The DirectInput axis and enemy timeline constructors no longer select
bodies by profile. The timeline's [compiler phase](BUILD_MATCHING.md#enemy-manager-constructor-timeline-owned-0x28-construction-phase-2026-09-06)
remains. The preload lock and CRT worker transport are the two remaining
behavioral seams; their tests distinguish the exact path from the normal fix.
For future live PI checks,
`.analysis/bullet-control-word/trace-boundary.py` samples after the calc chain
when asynchronous sampling catches a partial update.

## Acceptance boundaries

- The authored exact and COFF signature audits are complete; the
  [semantic audit](SEMANTIC_RECONSTRUCTION.md) is not. The two remaining
  [profile seams](SOURCE_MAP.md) preserve normal runtime fixes separately from
  retail matching. Do not add selectors or widen `PhotoCameraBulletEmission.inl`.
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
  [repository-built native preview](SEMANTIC_HISTORY.md#reproducible-native-linux-i386-preview)
  also completed all three demos with matching gameplay samples. The
  [focused rerun after the timeline change](SEMANTIC_HISTORY.md#native-scene-3-6-replay-after-sharing-the-timeline-constructor)
  matches scene 3-6 through its return to title. The two native loose-replay windows used its private predecessor and matched
  the sampled ECL 67 displacement and camera fields (clock phase apart).
  [Native Music Room](SEMANTIC_HISTORY.md#native-music-room-track-changes)
  switches tracks and restores title music with and without preload.
  Public CI covers portable components, not the new ELF. Native MIDI and
  packaging remain open; see [ROADMAP.md](ROADMAP.md).

## Keep intact

Preserve the target, private assets, Wine prefix, pinned tools, Ghidra
project, game configuration, current object layers, maps, executables,
traces and the successful BGM capture. The untracked
`config/runtime-scenarios.json`, `droid.resume.txt` and
`scripts/runtime-diff.py` are separate work. Do not apply the historical
SEM-341 stash. Generated outputs and `.analysis/` are local, not delivered
by a Git checkout.
