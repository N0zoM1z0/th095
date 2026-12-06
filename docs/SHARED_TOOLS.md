# Shared Factory tools

Ghidra, JDK and the Wine executable are provided by the common Factory
installation. This repository's compiler and Ghidra frontends use that runtime.
The local launcher works without Factory MCP or a network connection:

```bash
./scripts/shared_runtime.py --describe ghidra
./scripts/shared_runtime.py java -- -version
./scripts/shared_runtime.py --describe wine
./scripts/shared_runtime.py wine -- cmd /c ver
./scripts/shared_runtime.py winepath -- -w "$PWD/build/probe.obj"
```

Use the existing repository Ghidra script for its target checks and project
lock. Direct headless arguments can also be passed with
`./scripts/shared_runtime.py ghidra -- ...`. Keep the original locked tool
version; moving the installation does not authorize changing tool hashes.

The ignored `.tools/shared-runtimes.json` chooses the installed versions,
repository-owned Wine prefix and architecture. `.tools/ghidra`, `.tools/jdk`
and `.tools/factory-runtime.py` are local selectors. Factory's provisioner
refreshes them if its checkout moves. Do not copy a complete installation into
this repository or borrow another game's prefix/project. Consult Factory
`docs/shared-runtimes.md` for provisioning and sandbox mounts.

Java home, temporary files, settings and caches stay below this repository's
`.analysis/factory-runtime/ghidra`. The existing analyzer project, compiler
profile, target and exactness evidence stay here too. Wine's normal prefix is
selected from this repository's configuration, independently of an ambient
`WINEPREFIX`. An explicit local probe prefix can be selected with
`./scripts/shared_runtime.py --prefix .analysis/probe-prefix wine -- ...`.
External prefixes must be the exact legacy path configured for this game.
Do not use the operator's global Wine prefix. Factory rejects prefixes already
owned by another repository and serializes Wine launches within this game.
Use existing headless/Xvfb compiler wrappers where required.
`scripts/build-whole.py` invokes this launcher directly for toolchain banners,
path conversion, compilation and linking, so its Wine selection does not
depend on `PATH`. Historical verifier recipes that invoke Wine by name need
the project's Factory wrappers and their recorded game-specific prefix.

Read-only source access to other registered games remains available through
Factory for cross-reference. Shared tools do not grant writes to their mutable
state. Ordinary analysis and source browsing do not require a full replay.

The local VC7.1 installation keeps its locked compiler/linker, runtime DLLs,
CRT/SDK headers and x86 libraries. ATL/MFC, CRT implementation sources, Common7
utilities, SDK samples/Misc and IA64 libraries are not used by the current
main/semantic/expansion build paths. With those components unavailable, a
2026-11-10 probe compiled zwave, EclRun and AnmManager and strictly compared all
37 owned units (55,171 bytes, 1,277 relocations). Resource compilation and a
CRT/C++/D3DX console link/run also passed using this game's Factory Wine prefix.
VC7.1's rc.exe rejects /nologo; linking the legacy D3DX library uses the existing
/NODEFAULTLIB:libci.lib setting. Keep the remaining headers/libraries until a
separate affected-path experiment justifies further removal.
