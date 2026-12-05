#!/usr/bin/env python3
"""Build the experimental Clang/MSVC-ABI i686 game, separate from exact replay."""

import argparse
from dataclasses import replace
import os
from pathlib import Path
import runpy
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build" / "modern-win32"


def include_view(source: Path, destination: Path) -> None:
    # The pinned SDK assumes a case-insensitive filesystem.
    destination.mkdir(exist_ok=True)
    for item in sorted(source.iterdir()):
        if item.is_file():
            for name in (item.name, item.name.lower()):
                link = destination / name
                if not link.is_symlink():
                    link.symlink_to(item)


def command_log(command: list[str], log: Path) -> None:
    with log.open("w") as output:
        subprocess.run(command, stdout=output, stderr=subprocess.STDOUT, check=True)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--source", action="append", help="rebuild one affected source (repeatable), then relink existing objects")
    mode.add_argument("--link-only", action="store_true")
    args = parser.parse_args()
    os.chdir(ROOT)
    whole = runpy.run_path(str(ROOT / "scripts" / "build-whole.py"))
    plan = whole["load_plan"]()
    selected = set() if args.link_only else set(args.source or plan.sources)
    if unknown := selected - set(plan.sources):
        parser.error("not production source(s): " + ", ".join(sorted(unknown)))

    objects = {source: BUILD / "obj" / plan.objects[source].name for source in plan.sources}
    if missing := [source for source, obj in objects.items() if source not in selected and not obj.is_file()]:
        parser.error(f"missing {len(missing)} object(s); build an initial modern object set first")
    compiler, _, _ = whole["attest_toolchain"]()
    vc = compiler.parents[1]
    sdk = vc / "PlatformSDK"
    (BUILD / "obj").mkdir(parents=True, exist_ok=True)
    include_view(vc / "include", BUILD / "crt")
    include_view(sdk / "Include", BUILD / "sdk")
    common = [
        "clang++", "--target=i686-pc-windows-msvc", "-std=c++98", "-O0", "-DNDEBUG",
        "-fms-runtime-lib=dll", "-fms-extensions", "-fasm-blocks", "-fexceptions",
        "-Wno-writable-strings", "-Wno-invalid-offsetof", "-fms-compatibility-version=13.10",
        "-DWIN32_LEAN_AND_MEAN", "-DTH08_MODERN_PORT", "-Isrc", "-Isrc/ecl",
        "-isystem", str(BUILD / "crt"), "-isystem", str(BUILD / "sdk"),
    ]
    for source, obj in objects.items():
        if source not in selected:
            continue
        # Clang's MASM parser cannot infer the width of the two existing
        # polar stores through EAX. This option applies to this TU alone.
        dialect = ["-Dfstp=fstp dword ptr"] if source == "src/AnmManager.cpp" else []
        log = obj.with_suffix(".log")
        obj.unlink(missing_ok=True)
        try:
            command_log([*common, *dialect, "-c", source, "-o", str(obj)], log)
        except subprocess.CalledProcessError:
            obj.unlink(missing_ok=True)
            print(f"Compile failed: {source}; see {log.relative_to(ROOT)}", file=sys.stderr)
            return 1
    whole["verify_objects"](replace(plan, objects=objects))

    # Reuse the few pinned VC7 support objects referenced by the game or SDK.
    # Do not use the old CRT import archive: Clang needs MSVCR120's EH handler.
    ar = shutil.which("llvm-ar-18") or "llvm-ar"
    archive = vc / "lib" / "msvcrt.lib"
    support = ["chkstk", "ullshr", "ulldiv", "sehprolg", "seccook", "loadcfg", "ehprolog",
               "dllsupp", "ti_inst", "nothrow0", "newopnt", "ehvecdtr", "ehvecctr"]
    support_dir = BUILD / "support"
    support_dir.mkdir(exist_ok=True)
    for name in support:
        member = f"build\\intel\\dll_obj\\{name}.obj"
        data = subprocess.check_output([ar, "p", str(archive), member])
        (support_dir / f"{name}.obj").write_bytes(data)
    support_archive = BUILD / "support.lib"
    support_archive.unlink(missing_ok=True)
    subprocess.run([ar, "crs", str(support_archive), *(str(support_dir / (name + ".obj")) for name in support)], check=True)
    mingw = []
    for name in ("crt2.o", "libmingw32.a", "libmingwex.a", "libmoldname.a", "libgcc.a", "libmsvcr120.a"):
        path = Path(subprocess.check_output(["i686-w64-mingw32-g++", f"-print-file-name={name}"], text=True).strip())
        if not path.is_file():
            parser.error(f"MinGW toolchain is missing {name}")
        mingw.append(str(path.resolve()))
    sdk_libs = {lib.name.lower(): str(lib) for lib in (sdk / "Lib").iterdir() if lib.is_file()}
    exe = BUILD / "th095.exe"
    exe.unlink(missing_ok=True)
    link_log = BUILD / "link.log"
    # MinGW's C startup has no SafeSEH table and names the same PE base
    # symbol differently. It calls WinMain with the regular Win32 ABI.
    command = [
        "lld-link", "/threads:1", "/machine:x86", "/subsystem:windows", "/entry:WinMainCRTStartup",
        "/opt:noref", "/opt:noicf", "/safeseh:no", "/alternatename:__image_base__=___ImageBase",
        "/nodefaultlib:oldnames.lib", "/nodefaultlib:msvcrt.lib", "/nodefaultlib:libcmt.lib",
        "/nodefaultlib:libc.lib", "/nodefaultlib:libci.lib", f"/libpath:{sdk / 'Lib'}", f"/libpath:{vc / 'lib'}",
        f"/out:{exe}", f"/map:{exe.with_suffix('.map')}", *map(str, objects.values()),
        *(sdk_libs[name] for name in whole["LINK_LIBRARIES"]), *mingw[:-1], str(support_archive), mingw[-1],
    ]
    try:
        command_log(command, link_log)
    except subprocess.CalledProcessError:
        exe.unlink(missing_ok=True)
        print(f"Link failed; see {link_log.relative_to(ROOT)}", file=sys.stderr)
        return 1
    whole["verify_pe"](exe)
    print(f"Linked {exe.relative_to(ROOT)} ({len(objects)} objects; rebuilt {len(selected)})")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
