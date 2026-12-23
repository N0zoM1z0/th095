# 東方文花帖 ～ Shoot the Bullet

Agent workflow: follow the highest-priority requirements in [AGENTS.md](AGENTS.md). Use affected exact checks and searchable Markdown knowledge; ordinary notes do not require full CI or replay.

This repository reconstructs the original Japanese TH095 v1.02a. The
current reconstruction checkpoint is in the [handoff](docs/RE_HANDOFF.md).

The repository also contains [Kaze no Gogai](expansions/gogai/README.md), an
unfinished fan expansion with separate Sakuya v5, Kaguya v3 and Youmu v1
samplers. Those isolated builds use the reconstructed engine and
user-supplied data. See the [expansion status](expansions/gogai/STATUS.md)
for its separate development progress.

<p align="center">
  <img
    src="resources/title-screen.jpg"
    width="640"
    alt="Original Japanese TH095 1.02a title screen">
</p>

<p align="center">
  <img src="resources/progress.svg" alt="TH095 exact source reconstruction progress">
</p>

> [!IMPORTANT]
> Every confirmed authored function has a strict match. The reconstructed
> **Windows i386 build is playable.** Neither fact implies whole-executable
> byte identity or completion of the modern port.

<p align="center">
  <a href="https://youtu.be/zKpdbvu3EXE">
    <img
      src="https://i.ytimg.com/vi/zKpdbvu3EXE/hqdefault.jpg"
      width="640"
      alt="TH095 reconstructed build full-game runtime test">
  </a>
</p>

<p align="center">
  <a href="https://youtu.be/zKpdbvu3EXE"><strong>Watch the reconstructed Windows i386 build complete a full-game runtime test</strong></a>
</p>

The recording exercises broad scene, gameplay, rendering, audio, menu,
transition, save, and replay behavior. It uses the test-only no-death launcher
to cover more content efficiently; separate normal-build tests cover death,
failure, Retry, title-return, save, and replay paths. The video is runtime
evidence, not a whole-executable exactness claim.

Function-level exactness is accepted only through reproducible byte
comparison against the hash-attested target below.

## Exact target

Supply your own legal copy as `resources/th095.exe`:

| Property | Required value |
| --- | --- |
| Version | original Japanese 1.02a |
| Size | `696,832` bytes |
| SHA-256 | `bb54f6fc54f0eeffaec416ca9f64aef32b5f59b7427fa5a6579f6538e0eddc07` |
| MD5 | `8de95bc7651419201fc1a4ea49bc0697` |
| Image base | `0x00400000` |
| Entry point | `0x00486A9D` |

The target identifies itself as `Shoot the Bullet. ver 1.02a`. The
[official 1.02a update post](https://kourindou.exblog.jp/2461295/) links the
`th095_ver102a.exe` updater used to produce the final Japanese version.

```bash
scripts/import-target.sh /path/to/th095.exe
python3 scripts/verify-target.py
```

Copyrighted executables, game data, and private analysis databases are not
included.

## Repository status

| Area | Status | Current position |
| --- | --- | --- |
| Authored source | **Complete** | Every confirmed authored function has maintained source. |
| Origin and boundary review | **Complete** | No candidate remains pending review. |
| Strict authored comparison | **Complete** | Every confirmed authored function passes its canonical relocation-aware comparison. The final match was [`Controller::GetInput`](docs/BUILD_MATCHING.md#getinput-canonical-exact-closure). |
| Whole-program build | **Verified with VC7.1** | The tagged production graph cold-built into a runnable Windows PE32 executable. Later changes use affected comparisons and link checks. |
| Windows i386 runtime | **Playable** | A full manual endurance pass and separate normal death, retry, menu, save, and replay tests completed successfully. |
| Windows i386 link-time position independence | **Verified** | Regular and reversed links pass the [relocation, storage and replay checks](docs/POSITION_INDEPENDENCE.md). |
| Authored semantic reconstruction | **Owners and protocols complete** | The [semantic audit](docs/SEMANTIC_HISTORY.md#th08-method-authored-semantic-closeout) records the protocol review, retained compiler boundaries, and independent build and runtime checks. A later [readability pass](docs/SEMANTIC_HISTORY.md#sem-743--replace-stack-layout-scaffolding-with-ordinary-source) removed inert stack storage and renaming macros. Gameplay and engine values are [named](docs/SEMANTIC_HISTORY.md#sem-747--name-the-gameplay-and-engine-values). |
| Native Linux i386 | **Experimental preview** | All three demos matched sampled retail gameplay in the passing runs. A [load-order window](docs/RUNTIME_ISSUES.md#replay-load-publication-can-split-a-calc-pass) can still end demo 1 early. |
| Windows x86-64, Linux x86-64, and Web/WASM | **Planned** | Modern products remain separate from the exact VC7.1 build. |
| Whole-executable byte identity | **Not claimed** | Exactness remains governed by the reproducible function/object match ledger. |

The endurance pass describes the tagged Windows i386 baseline. Later
semantic revisions have their own focused checks, recorded in the
[PI audit](docs/POSITION_INDEPENDENCE.md) and [handoff](docs/RE_HANDOFF.md).
See the [owner audit](docs/OWNER_AUDIT.md) for lifetime evidence and the
[runtime issue ledger](docs/RUNTIME_ISSUES.md) for issue status.

The frozen playable baseline is tagged `v0.1.0-windows-i386`. The
[authored semantic pass](docs/SEMANTIC_RECONSTRUCTION.md) established the
shared types, owners, and protocols while preserving exact bytes and the
playable baseline. The [roadmap](docs/ROADMAP.md) tracks the remaining port
work. The Linux i386 preview still uses the original pointer width.

Generated `docs/PROGRESS.md` and `scripts/report-reconstruction-status.py`
remain the canonical live totals. Mapping, origin, source presence,
compilation, linkage, semantic acceptance, runtime validation, and exactness
are deliberately independent facts.

The pinned compiler is Microsoft Visual C++ .NET 2003 `13.10.3077`, matching
the target's PE/Rich-header evidence. Exact compiler profiles remain recorded
per source in `config/match-units.toml`; a successful aggregate compile does not
promote one assumed profile to executable-wide truth. See the current handoff
for the latest source-revision build receipt and next bounded lane; the tagged
runtime checkpoint is recorded in `docs/WHOLE_BUILD_TODO.md`.

For handoff, read the [current checkpoint and pending work](docs/RE_HANDOFF.md)
first, then follow the [workflow](docs/RE_WORKFLOW.md). The handoff distinguishes
accepted source from uncommitted experiments and records retained artifacts.
Apply the workflow's [host resource limits](docs/RE_WORKFLOW.md#host-resource-limits)
to builds, headless analysis and other heavy jobs; run them serially.
The [artifact retention rules](docs/RE_WORKFLOW.md#handoff-and-artifact-retention)
explain what to retain and what can be regenerated.

Use the [shared Factory runtime](docs/SHARED_TOOLS.md) for Ghidra, JDK, and
Wine. `scripts/bootstrap-tools.sh` is the standalone installer; do not run it
over a Factory-provisioned checkout. Start a reconstruction session with:

```bash
python3 scripts/verify-target.py
python3 scripts/report-reconstruction-status.py --summary
python3 scripts/validate-tracking.py --require-target
```

Before using Ghidra, run `python3 scripts/ghidra.py check` under the same
resource limits. It attests the private program and six mapped `.text`
samples against `config/target.toml`.

## Build and verify

`python3 scripts/ci.py` provides target-independent public checks. Select
validation for the affected scope; private target and Ghidra checks remain
separate from public CI.

For a source change, replay the affected exact units with
`python3 scripts/replay-exact-units.py --source src/YourFile.cpp` (repeat
`--source` for affected consumers). Use the whole VC7.1 build audit below
when bootstrapping a normal object set or investigating broader impact:

```bash
python3 scripts/build-whole.py --check
python3 scripts/build-whole.py --compile-only
python3 scripts/build-whole.py --link-only
```

Run compilation and linkage under the resource-limited scope described above.
Running `scripts/build-whole.py` without a mode cold-compiles and links the
verified production graph. `--link-only` reuses an existing cold object set;
all modes remain fail-closed and never create a stubbed or force-linked image.

### Experimental Clang Win32 build

On Linux with Clang/LLD 18, LLVM ar, the i686 MinGW-w64 libraries and the
pinned SDK used above, run `python3 scripts/build-modern-win32.py` under the
same resource limits. The output is `build/modern-win32/th095.exe`. After
an initial build, repeat `--source src/YourFile.cpp` for affected translation
units to rebuild only those objects, or use `--link-only` to relink.

This MSVC-ABI build uses MSVCR120 and requires the original game assets to
run. [All three archive demos](docs/SEMANTIC_HISTORY.md#clang-win32-full-attract-mode-rotation)
matched retail's sampled gameplay under Wine. This is a separate runtime
check, not a replacement for VC7.1 exact replay or a native Linux port.

### Experimental native Linux i386 preview

The [native build guide](platform/linux-i386/README.md) shows how to export
the pinned TH08 compatibility layer and build `build/native-i386/th095`
from the shared game sources. This preview requires 32-bit SDL/OpenGL
dependencies and user-supplied game data. It does not change the exact
comparison path.

## Test-only no-death launcher

This launcher works only with the reconstructed image of 2026-09-10, which is
not kept in the checkout. For manual endurance testing of that image, copy `scripts/run-no-death-test.bat` and
`scripts/run-no-death-test.ps1` next to `th095-reconstructed.exe`, then
double-click the BAT file. The launcher is pinned to that artifact and will
reject other images. A different image must be independently validated
before repinning the launcher. It patches only the spawned process, not the
executable on disk. This is test-only and does not establish exactness.

## Documentation

- [Documentation guide: current references and historical evidence](docs/README.md)
- [Current handoff](docs/RE_HANDOFF.md)
- [Reconstruction and game-port roadmap](docs/ROADMAP.md)
- [Semantic reconstruction policy](docs/SEMANTIC_RECONSTRUCTION.md)
- [Semantic reconstruction playbook](docs/SEMANTIC_PLAYBOOK.md)
- [Current semantic index](docs/SEMANTIC_INDEX.md)
- [Semantic batch history](docs/SEMANTIC_HISTORY.md)
- [Source and build ownership map](docs/SOURCE_MAP.md)
- [Architecture and exact target](docs/ARCHITECTURE.md)
- [Reverse-engineering workflow](docs/RE_WORKFLOW.md)
- [Independent oracle policy](docs/ORACLES.md)
- [Ghidra setup and attestation](docs/GHIDRA.md)
- [Secondary IDA notes](docs/IDA.md)
- [VC7.1 build and strict matching](docs/BUILD_MATCHING.md)
- [Runtime issue ledger](docs/RUNTIME_ISSUES.md)
- [Runtime owner and lifetime audit](docs/OWNER_AUDIT.md)
- [Windows i386 position independence](docs/POSITION_INDEPENDENCE.md)
- [Tool routing](docs/TOOLS.md)
- [Verified knowledge base](docs/KNOWLEDGE_BASE.md)
- [Generated progress](docs/PROGRESS.md)
- [Agent rules](AGENTS.md)

## Reference model

The control plane follows the conservative in-progress model from
[N0zoM1z0/th105](https://github.com/N0zoM1z0/th105). The completed
[N0zoM1z0/th08](https://github.com/N0zoM1z0/th08) project is a secondary source
for strict comparison and Ghidra workflow patterns. Neither repository is
binary evidence for TH095, and completed port infrastructure is intentionally
out of scope during bring-up.

## License

Repository-authored code and documentation are provided under the MIT License.
This does not grant rights to the original game or its assets.
