# TH095 reconstruction agent rules

## Highest priority: lightweight exact reconstruction and useful knowledge

These are the user's current workflow requirements. They override older
instructions that mandate broad CI, repeated preflights, document/source-pin
refreshes, per-checkpoint audits or extra workflow machinery. Preserve the
actual exactness, target identity, natural-source and state-isolation rules.

- Prioritize exact reconstruction and reusable knowledge. Use the shortest
  useful loop: inspect relevant state, analyze/edit, compile and compare the
  affected scope, retain useful learning, and create a coherent checkpoint.
- Use existing repository scripts and composable Bash. Add only the smallest
  change needed for an observed problem. Do not introduce a framework, schema,
  registry, state machine, generalized validator, test family or reporting
  process merely to make a local reconstruction task look more engineered.
- Documentation, knowledge and handoff edits require no compiler, analyzer,
  full CI, cold replay or receipt refresh. Inspect the diff. Check syntax only
  for machine-readable inputs actually changed.
- Source changes need the complete affected exact comparison, including its
  owned extents and relocations. Recheck known consumers of changed shared
  inputs. Tool changes need relevant positive/negative cases and a bounded
  real smoke. Run a broad suite only for an explicit request or a demonstrated
  impact that cannot be narrowed; state that reason first.
- Do not add tests or live freshness gates for prose hashes, prompt wording,
  progress totals, handoff source-SHA tables or ordinary source spelling.
  Bind exact evidence to executable inputs and relevant verification settings.
  Keep Git metadata as provenance. A document genuinely consumed by a build
  remains a build input. Never edit historical receipts to manufacture a pass.
- Plain Markdown is sufficient for knowledge: record the finding, applicable
  target/compiler/scope, evidence links, useful failed attempts and open
  questions. No mandatory JSON conversion, promotion workflow or test per note.
  Search relevant sections; do not read an entire large knowledge journal.
- Write documentation and knowledge in natural, fluent English. Lead with the
  concrete finding and connect the evidence and next action clearly. Remove
  filler, circular restatements, repeated conclusions and unnecessary jargon.
  Do not add defensive-claim boilerplate. State a real uncertainty or scope
  limit once when it changes a decision; do not repeat disclaimers about what
  a note does not prove, certify or authorize. Prefer a small useful note over
  an exhaustive report that is difficult to read.
- Keep handoff focused on current work, evidence references, blockers and the
  next useful action. Generate progress from canonical ledgers; avoid manual
  duplicate counts, recurring full reports and unrelated documentation chores.
- Preserve dirty/untracked work, targets, useful evidence, game-specific Wine
  prefixes and analyzer projects. Exactness still requires a complete strict
  comparison; knowledge and successful commands alone confer no exact credit.


This repository reconstructs one exact binary: the original Japanese TH095
version 1.02a executable whose SHA-256 is
`bb54f6fc54f0eeffaec416ca9f64aef32b5f59b7427fa5a6579f6538e0eddc07`.
Do not analyze or substitute a localized, patched, Steam, trial, or earlier
executable.

## Before changing reconstruction state

1. Read `docs/RE_HANDOFF.md`, `docs/ARCHITECTURE.md`,
   `docs/RE_WORKFLOW.md`, and the relevant source.
   For semantic work also read `docs/SEMANTIC_RECONSTRUCTION.md`,
   `docs/SEMANTIC_PLAYBOOK.md`, and `docs/SOURCE_MAP.md`.
2. Inspect `git status`, then run:

   ```bash
   python3 scripts/verify-target.py
   python3 scripts/report-reconstruction-status.py --summary
   python3 scripts/validate-tracking.py --require-target
   ```

3. Before relying on Ghidra, run `python3 scripts/ghidra.py check`. The wrapper
   verifies the module SHA-256, MD5, size, image base, image size, entry point,
   and six mapped `.text` samples against `config/target.toml`. Every headless
   query repeats this attestation. The GPT-web `ghidra_call` bridge routes
   through the same fail-closed workflow.
4. Confirm the address in `config/functions.csv`. Ghidra's function extent and
   the ledger's imported extent are both provisional until complete control
   flow and padding are reconciled.
5. Keep mapping, source presence, semantic acceptance, and byte-exact matching
   as separate facts. None implies another.
6. Build and compare the smallest affected function or object before broad
   edits.

## Semantic acceptance

- Start with `scripts/analysis/report-semantic-debt.py`, but treat its counts
  only as routing hints. Protocol, transition, and ownership debt can be
  invisible to the heuristic.
- Close one owner or coherent protocol family with producers, independent
  consumers, transitions, layout, and all four ownership axes: storage,
  semantic, compiler emission, and build product.
- If exact and normal profiles select different declarations, expressions, or
  function bodies, exact replay validates only the exact-selected source. It
  cannot be cited as semantic acceptance of the normal body; require separate
  target evidence and a normal/portable oracle.
- Follow TH08's end-state bias toward one shared source: do not add
  profile-selected layouts to a canonical owner header. Isolate a different
  exact declaration/body in a named adapter or probe only after a minimal
  pinned-VC7.1 experiment proves the emission dependency, and track the split
  as debt rather than a reusable pattern.
- Never add a preprocessor directive whose condition references
  `TH095_MATCH_EXACT` or `DIFFBUILD` anywhere below `src/`. Existing selector
  sites are closed historical debt and may only be removed. If one shared
  source cannot preserve required emission, stop and obtain explicit user
  authorization instead of adding a selector or enlarging its baseline.
- Never place a `struct`, `class`, or `union` declaration under a
  `TH095_MATCH_EXACT` or `DIFFBUILD` preprocessor branch in ordinary
  production `.cpp`, `.hpp`, or `.inl` files. A canonical owner is one
  profile-independent declaration. If a minimal pinned-VC7.1 experiment proves
  that a legacy declaration is temporarily required for emission, put it in a
  named `*Emission*` adapter selected by one file-top include route; the adapter
  itself must contain no profile selector, and the split remains tracked debt.
- `config/semantic-profile-declaration-debt.txt` is a closed historical debt
  baseline enforced by CI. It may only shrink. Never add or increase an entry
  to admit a new profile-selected type declaration, and update it immediately
  when an old declaration is removed so that the declaration cannot return.
- `config/semantic-profile-selector-debt.txt` is the broader closed baseline
  for every existing `TH095_MATCH_EXACT`/`DIFFBUILD` conditional directive in
  `src/`. Never add or increase an entry; lower or remove it in the same batch
  whenever a selector is retired. CI also rejects added selector lines against
  the working-tree `HEAD` and the GitHub PR/push base, so changing the baseline
  in the same commit cannot authorize an addition.
- Put current policy in `docs/SEMANTIC_RECONSTRUCTION.md`, current navigation
  in `docs/SEMANTIC_INDEX.md`, chronological batches in
  `docs/SEMANTIC_HISTORY.md`, and build ownership in `docs/SOURCE_MAP.md`.
- Add `scripts/check-semantic-protocols.py` coverage only after a protocol
  namespace is closed. Never invent names merely to make the guard complete.

## Evidence and state

- Separate exact target observations, Ghidra observations, compiler-oracle
  results, external corroboration, inferences, and unknowns. Never paste
  decompiler output as source.
- `config/functions.csv` is the provisional boundary ledger.
- `config/function-origins.csv` separately classifies authored, compiler, and
  library ownership. Auto-analysis establishes no origin.
- `config/implemented.csv` means source-present only.
- `config/matches.csv` accepts only a reproducible 100% result against the
  verified target. A name, mapping, build, decompile, or visual similarity is
  not exact-match evidence.
- Record an exact result only after adding a reproducible unit to
  `config/match-units.toml` and replaying its canonical comparison.
- Record durable facts in `docs/KNOWLEDGE_BASE.md`; keep transient experiments
  below `.analysis/`.

## Ghidra safety

The hash-attested Ghidra 12.1.3 project is the primary semantic-analysis
backend. Treat every project as untrusted until `scripts/ghidra.py check`
accepts its executable identity, image base, entry point, and sampled mapped
bytes. Re-attest before every bounded analysis session and after the project or
target changes.

Never patch target bytes. Ghidra databases are private working state, not the
durable record: mirror accepted names, types, boundaries, and evidence into the
repository ledgers. Read back database writes before relying on them.

## ABI and implementation

- Preserve the Microsoft Visual C++ .NET 2003 x86 ABI: calling conventions,
  scalar widths, class layout, vtable order, RTTI/EH behavior, static
  initialization, and translation-unit ownership.
- Compiler and linker build `3077` are target-observed. Optimization flags,
  runtime model, and object boundaries remain unknown until bounded evidence
  proves them.
- Do not use copied target bytes, inert locals, fake returns, ABI lies, or
  arbitrary padding to force a comparison. Assembly is likewise forbidden
  except for the user-authorized, TH08-proven x87 source-family sequences in
  `Float3::FromAngleMagnitude`, `AnmManager::DrawInner`, `AnmManager::Draw2D`,
  and `AnmManager::ProjectCameraFacingQuad`. Every such site must explain the
  target instruction evidence, failed clean-frontend alternative, TH08
  provenance, and narrow scope in a detailed source comment. Do not extend
  this exception to another function or instruction family without explicit
  user authorization and independent target evidence.
- Keep generated files below `build/`, private scratch below `.analysis/`, and
  private Ghidra databases below `ghidra-project/`.
- Never commit original executables, game archives/data, Ghidra or IDA
  databases, downloaded toolchains, generated decompiler output, or
  credentials.

## Session discipline

- Use one writable reconstruction session at a time. Do not delegate matching
  or run concurrent VC7.1 builds.
- Keep `config/claims.csv` header-only.
- Work on one bounded address or one coherent workflow-maintenance batch at a
  time and commit stable checkpoints before handoff.
- Re-run every affected accepted unit after changing a shared header,
  type/layout, compiler flag, object partition, or relocation ledger.

## Shared Factory runtime

Follow [the shared tools instructions](docs/SHARED_TOOLS.md). Ghidra/JDK and
Wine executables are shared through Factory; repository scripts also work
without MCP. Use `scripts/shared_runtime.py` and the existing compiler/analysis
frontends. Keep this game's prefix, analyzer project, Java home/cache, target
and compiler profile isolated. Do not install duplicate tools or inherit
another game's `WINEPREFIX`. This shared-runtime procedure supersedes older
per-repository installation instructions; pinned versions/hashes still apply.
