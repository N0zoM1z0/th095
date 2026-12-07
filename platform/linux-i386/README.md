# Native Linux i386 preview

This builds TH095's game sources as an ELF32 executable. It does not replace
the pinned Windows i386 comparison or change how exact matches are measured.
The Linux preview keeps the game's 32-bit pointer layout; it is not a 64-bit
port.

## Build

Use Clang 18, a GNU C++ toolchain with 32-bit glibc and libstdc++ development
files, and the i386 SDL2, SDL2_image, SDL2_ttf, Fontconfig and OpenGL development
libraries. `pkg-config` must resolve the i386 libraries. On a mixed-architecture
host, set `PKG_CONFIG_LIBDIR` to the i386 package directory. `CLANGXX` and `CXX`
can point to existing compiler drivers.

From the TH095 root, export the compatibility backend from a local TH08
checkout. The build checks the archive's SHA-256 before extracting it. It
neither fetches nor modifies the other checkout.

```sh
mkdir -p build/native-i386
git -C /path/to/th08 -c tar.umask=0002 archive --format=tar \
    --prefix=th08-backend/ 55e4aad7cb7d5707f40df86df97530ab5b3830a0 \
    LICENSE src/modern/linux > build/native-i386/th08-backend.tar
bash scripts/build-native-i386.sh build/native-i386/th08-backend.tar
```

The output is `build/native-i386/th095`. To rebuild a bounded source change,
pass the affected TUs (including header consumers) as additional `src/...`
arguments. Omit that list when changing toolchains or compiler options.

To check the unstripped image and the fifteen audited i386 storage extents:

```sh
bash platform/linux-i386/verify-layout.sh build/native-i386/th095
```

The check uses `readelf` and `nm`. It checks section-backed storage, not
fixed virtual addresses.

## Run

Put legally obtained `th095.dat` and `thbgm.dat` beside the executable, then
start it from that directory. It needs an SDL2 display and a compatibility
OpenGL context. The directory must be writable for configuration, scores,
replays, best shots and screenshots. Do not add game data to Git or packages.
WAV music was checked through [Music Room track changes](../../docs/SEMANTIC_HISTORY.md#native-music-room-track-changes)
with and without preload. The borrowed MIDI functions do not play music.

## Backend ownership

The imported TH08 compatibility sources are MIT-licensed; the export includes
their license and copyright notices. `d3d8.patch` applies TH095's tested x87
creation rule and backbuffer lock/readback to the private copy under `build/`.
The remaining files here bind the CRT thread entries, native paths, surface
uploads and `WinMain` to that backend. The game TUs compile from `src/` without
private replacement bodies.
