#!/usr/bin/env bash
# Experimental native preview. The exact comparison still uses build.py and VC7.1.
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."
root=$PWD

usage() {
    printf '%s\n' 'Usage: bash scripts/build-native-i386.sh TH08_BACKEND.tar [src/Changed.cpp ...]' \
        'Build the ELF32 preview; optional source paths reuse the other native objects.' \
        'See platform/linux-i386/README.md for the pinned backend export and dependencies.'
}
if [[ ${1:-} == --help ]]; then usage; exit 0; fi
if (($# < 1)); then usage >&2; exit 2; fi
archive=$1; shift
sha=e9332cd060ff339e41e23fe478f916801f1cf088ef11ec50c895629f59999c32
if ! printf '%s  %s\n' "$sha" "$archive" | sha256sum --check --status; then
    printf 'Not the pinned TH08 compatibility archive: %s\n' "$archive" >&2
    exit 1
fi

sources=$(python3 -B - <<'PY'
import runpy
print(*runpy.run_path('scripts/build-whole.py')['load_plan']().sources, sep='\n')
PY
)
for source in "$@"; do
    if ! grep -Fxq "$source" <<< "$sources"; then
        printf 'Unknown game source: %s\n' "$source" >&2
        exit 2
    fi
done

out=$root/build/native-i386
port=$root/platform/linux-i386
backend=$out/th08-backend/src/modern/linux
mkdir -p "$out/obj"
tar -xf "$archive" -C "$out"
# The upstream file uses CRLF. Patch the private export, never the checkout.
tr -d '\r' < "$backend/d3d8_compat.cpp" > "$out/d3d8.cpp"
patch --batch --forward "$out/d3d8.cpp" < "$port/d3d8.patch"

packages=(sdl2 SDL2_image SDL2_ttf fontconfig gl)
cflags=$(pkg-config --cflags "${packages[@]}")
libs=$(pkg-config --libs "${packages[@]}")
defines=(-DTH08_MODERN_LINUX -D_FILE_OFFSET_BITS=64 -D_TIME_BITS=64)
includes=(-I"$backend/include" -I"$root/src" -I"$port"
          -include "$backend/linux_compat.hpp" -include "$port/th095-apis.hpp")
objects=()
while IFS= read -r source; do
    object=$out/obj/${source#src/}.o
    objects+=("$object")
    if (($# == 0)) || printf '%s\n' "$@" | grep -Fxq "$source"; then
        mkdir -p "$(dirname "$object")"
        dialect=()
        if [[ $source == src/AnmManager.cpp ]]; then dialect=('-Dfstp=fstp dword ptr'); fi
        printf 'Compiling %s\n' "$source"
        "${CLANGXX:-clang++}" --target=i686-linux-gnu -std=c++98 -O0 -fno-pie \
            -fms-extensions -fasm-blocks -mms-bitfields -Wno-write-strings \
            '-D__forceinline=inline __attribute__((always_inline))' \
            "${defines[@]}" "${includes[@]}" "${dialect[@]}" -c "$source" -o "$object"
    elif [[ ! -s $object ]]; then
        printf 'Missing cached object %s; run a full native build first\n' "$object" >&2
        exit 1
    fi
done <<< "$sources"

# The compatibility sources use the system i386 C++/SDL/GL development ABI.
# pkg-config supplies the space-separated SDK flags for that ABI.
"${CXX:-g++}" -m32 -std=c++98 -O0 -fpermissive -no-pie "${defines[@]}" \
    "${includes[@]}" -I"$backend" $cflags "$port/entry.cpp" "$port/runtime.cpp" \
    "$port/wait.cpp" "$port/upload.cpp" "$port/paths.cpp" "$out/d3d8.cpp" \
    "$backend/d3dx8_compat.cpp" "$backend/linux_compat.cpp" "${objects[@]}" \
    -Wl,--wrap=GetModuleFileNameA,--wrap=CreateFileA,--wrap=WaitForSingleObject \
    -o "$out/th095.new" $libs -pthread -ldl
header=$(LC_ALL=C readelf -h "$out/th095.new")
grep -q 'Class:.*ELF32' <<< "$header"
grep -q 'Machine:.*Intel 80386' <<< "$header"
grep -q 'Type:.*EXEC' <<< "$header"
mv "$out/th095.new" "$out/th095"
printf 'Built %s\n' "$out/th095"
