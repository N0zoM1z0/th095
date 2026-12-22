#!/usr/bin/env python3
"""Audit link-time position independence of the normal VC7.1 product.

Links the objects from ``build-whole.py`` a second time with the game objects
reversed, then checks both images against the COFF inputs and the objects
against the retail executable:

* every relocation reaches its symbol plus addend in both layouts;
* no code or data word holds an unrelocated address in the image range;
* each symbol used by an accepted unit has one retail address, distinct
  writable objects do not share retail storage, and initialized data matches.
"""

from __future__ import annotations

import argparse
from collections import Counter, defaultdict
import dataclasses
import importlib.util
from pathlib import Path
import re
import struct
import subprocess
import sys
import tomllib

ROOT = Path(__file__).resolve().parents[1]
OBJECTS = ROOT / "build/whole-validation/obj"
REGULAR = ROOT / "build/whole-validation/th095-reconstructed.exe"
REVERSED = ROOT / "build/position-independence/reversed/th095-reversed.exe"
DIR32, REL32 = 6, 0x14
CODE, BSS = 0x20, 0x80
EXTERNAL, STATIC = 2, 3
# Object extents are measured to the next symbol, so they include alignment.
ALIGNMENT_SLACK = 8


class Image:
    def __init__(self, path: Path) -> None:
        data = path.read_bytes()
        pe = struct.unpack_from("<I", data, 0x3C)[0]
        count, optional_size = struct.unpack_from("<H12xH", data, pe + 6)
        self.base = struct.unpack_from("<I", data, pe + 24 + 28)[0]
        self.size = struct.unpack_from("<I", data, pe + 24 + 56)[0]
        self.bytes = bytearray(self.size)
        for index in range(count):
            row = struct.unpack_from("<8sIIII", data, pe + 24 + optional_size + index * 40)
            raw = data[row[4] : row[4] + min(row[1], row[3])]
            self.bytes[row[2] : row[2] + len(raw)] = raw

    def read(self, address: int, size: int) -> bytes:
        return bytes(self.bytes[address - self.base : address - self.base + size])

    def word(self, address: int) -> int:
        return struct.unpack("<I", self.read(address, 4))[0]


@dataclasses.dataclass
class Section:
    name: str
    size: int
    flags: int
    data: bytes | None
    relocations: list[tuple[int, int, int]]


@dataclasses.dataclass
class Symbol:
    name: str
    value: int
    section: int
    storage: int


class Object:
    def __init__(self, path: Path) -> None:
        self.name = path.name
        data = path.read_bytes()
        _, count, _, table, symbols, _, _ = struct.unpack_from("<HHIIIHH", data)
        strings = data[table + symbols * 18 :]

        def text(raw: bytes) -> str:
            if raw[:4] == b"\0\0\0\0":
                raw = strings[struct.unpack_from("<I", raw, 4)[0] :]
            return raw.split(b"\0", 1)[0].decode("latin1")

        self.sections = []
        for index in range(count):
            row = struct.unpack_from("<8sIIIIIIHHI", data, 20 + index * 40)
            body = None if row[9] & BSS or not row[4] else data[row[4] : row[4] + row[3]]
            relocations = [
                struct.unpack_from("<IIH", data, row[5] + item * 10) for item in range(row[7])
            ]
            self.sections.append(Section(text(row[0]), row[3], row[9], body, relocations))
        self.symbols: dict[int, Symbol] = {}
        index = 0
        while index < symbols:
            row = struct.unpack_from("<8sIhHBB", data, table + index * 18)
            self.symbols[index] = Symbol(text(row[0]), row[1], row[2], row[4])
            index += 1 + row[5]

    def named(self) -> list[Symbol]:
        return [
            symbol
            for symbol in self.symbols.values()
            if symbol.section > 0
            and symbol.storage in (EXTERNAL, STATIC)
            and not symbol.name.startswith(".")
        ]


@dataclasses.dataclass
class Layout:
    placed: dict[tuple[str, int], int]
    reached: dict[tuple[str, int, int], int]
    counts: Counter
    errors: list[str]


def destination(kind: int, field: int, addend: int, address: int) -> int:
    if kind == DIR32:
        return (field - addend) & 0xFFFFFFFF
    if kind == REL32:
        return (field + address + 4 - addend) & 0xFFFFFFFF
    raise ValueError(f"unsupported relocation type {kind:#x}")


def read_map(path: Path) -> tuple[dict[str, int], dict[str, str], dict[tuple[str, str], list[int]]]:
    public: dict[str, int] = {}
    owner: dict[str, str] = {}
    static: dict[tuple[str, str], list[int]] = defaultdict(list)
    in_static = False
    row = re.compile(r"\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})\s+(?:f )?\s*(?:i )?\s*(\S*)")
    for line in path.read_text(encoding="latin1").splitlines():
        in_static |= line.strip().startswith("Static symbols")
        match = row.match(line)
        if match is None:
            continue
        if in_static:
            static[(match[3], match[1])].append(int(match[2], 16))
        else:
            public.setdefault(match[1], int(match[2], 16))
            owner.setdefault(match[1], match[3].split(":")[-1])
    return public, owner, static


def audit_link(objects: list[Object], path: Path) -> Layout:
    """Place every linked section by following relocations from mapped symbols."""
    image = Image(path)
    public, owner, static = read_map(path.with_suffix(".map"))
    placed: dict[tuple[str, int], int] = {}
    reached: dict[tuple[str, int, int], int] = {}
    counts: Counter = Counter()
    errors: list[str] = []
    duplicate: set[tuple[str, int]] = set()
    pending: list[tuple[Object, int]] = []

    def place(item: Object, section: int, address: int, source: str) -> None:
        known = placed.setdefault((item.name, section), address)
        if known != address:
            errors.append(f"{item.name}:{section} is at {known:#x}; {source} reaches {address:#x}")
        elif (item, section) not in seen:
            seen.add((item, section))
            pending.append((item, section))

    seen: set[tuple[Object, int]] = set()
    for item in objects:
        names = Counter(symbol.name for symbol in item.named())
        for symbol in item.named():
            section = symbol.section - 1
            if symbol.storage == EXTERNAL:
                if symbol.name not in public:
                    errors.append(f"{item.name}: {symbol.name} is absent from the map")
                elif owner[symbol.name] != item.name:
                    duplicate.add((item.name, section))
                else:
                    place(item, section, public[symbol.name] - symbol.value, symbol.name)
            elif names[symbol.name] == 1 and len(static[(item.name, symbol.name)]) == 1:
                place(
                    item, section, static[(item.name, symbol.name)][0] - symbol.value, symbol.name
                )

    while pending:
        item, index = pending.pop()
        section = item.sections[index]
        if section.data is None:
            continue
        address = placed[(item.name, index)]
        linked = image.read(address, section.size)
        expected = bytearray(section.data)
        kind_name = "code" if section.flags & CODE else "data"
        for offset, symbol_index, kind in section.relocations:
            symbol = item.symbols[symbol_index]
            addend = struct.unpack_from("<I", section.data, offset)[0]
            target = destination(
                kind, struct.unpack_from("<I", linked, offset)[0], addend, address + offset
            )
            expected[offset : offset + 4] = linked[offset : offset + 4]
            counts[kind_name + " relocations"] += 1
            reached[(item.name, index, offset)] = target
            where = f"{item.name}:{section.name}+{offset:#x} -> {symbol.name}"
            if symbol.section > 0 and (item.name, symbol.section - 1) not in duplicate:
                place(item, symbol.section - 1, target - symbol.value, where)
            elif symbol.section < 0:
                if target != symbol.value:
                    errors.append(f"{where}: {target:#x}")
            elif symbol.storage == EXTERNAL and public.get(symbol.name) != target:
                errors.append(f"{where}: {target:#x}")
        if linked != expected:
            errors.append(f"{item.name}:{section.name} differs at {address:#x}")
        counts[kind_name + " sections"] += 1

    start, end = public["___xc_a"], public["___xc_z"]
    registered = {image.word(address) for address in range(start, end, 4)} - {0}
    expected_initializers = set()
    for item in objects:
        for index, section in enumerate(item.sections):
            if section.name.startswith(".CRT$XCU"):
                for _, symbol_index, _ in section.relocations:
                    symbol = item.symbols[symbol_index]
                    base = placed.get((item.name, symbol.section - 1), -(1 << 32))
                    expected_initializers.add(base + symbol.value)
            elif (
                section.size
                and (item.name, index) not in placed
                and (item.name, index) not in duplicate
                and section.name != ".sxdata"
                and not section.name.startswith((".debug", ".drectve"))
            ):
                errors.append(f"{item.name}:{section.name} was not reached")
    expected_initializers.add(public["___security_init_cookie"])
    if registered != expected_initializers:
        errors.append("the C++ initializer table differs from the object contributions")
    counts["initializers"] = len(registered)
    return Layout(placed, reached, counts, errors)


def audit_literals(objects: list[Object], path: Path, layout: Layout) -> list[str]:
    """Report immediates, displacements and data words that look like addresses."""
    image = Image(path)

    def suspicious(value: int) -> bool:
        # 0x400000 is a bullet, enemy and ANM flag, not an address.
        return image.base < value < image.base + image.size

    errors = []
    code: dict[int, str] = {}
    relocated = set()
    for item in objects:
        for index, section in enumerate(item.sections):
            address = layout.placed.get((item.name, index))
            if address is None or section.data is None:
                continue
            covered = {offset for offset, _, _ in section.relocations}
            relocated |= {address + offset for offset in covered}
            if section.flags & CODE:
                code.update(dict.fromkeys(range(address, address + section.size), item.name))
                continue
            for offset in range(0, len(section.data) - 3, 4):
                value = struct.unpack_from("<I", section.data, offset)[0]
                if offset not in covered and suspicious(value):
                    errors.append(f"{item.name}:{section.name}+{offset:#x} holds {value:#x}")
    listing = subprocess.run(
        ["objdump", "-d", "-M", "intel", "--insn-width=16", str(path)],
        check=True, stdout=subprocess.PIPE, text=True,
    ).stdout
    for line in listing.splitlines():
        fields = line.split("\t")
        if len(fields) != 3:
            continue
        address = int(fields[0].strip(" :"), 16)
        raw = bytes.fromhex(fields[1])
        # Branch operands are displacements in the encoding, so only absolute
        # fields decode to an image address here.
        for offset in range(1, len(raw) - 3):
            value = struct.unpack_from("<I", raw, offset)[0]
            field = address + offset
            if (
                address in code
                and suspicious(value)
                and f"{value:#x}" in fields[2]
                and field not in relocated
            ):
                errors.append(f"{code[address]}: {address:#x} {fields[2].strip()}")
    return errors


def audit_retail(objects: list[Object], retail: Image) -> tuple[Counter, list[str]]:
    """Solve symbol addresses from retail code that the normal objects reproduce."""
    with (ROOT / "config/match-units.toml").open("rb") as stream:
        units = tomllib.load(stream)["units"]
    by_name = {item.name: item for item in objects}
    counts: Counter = Counter()
    errors: list[str] = []
    bases: dict[tuple[str, str], dict[int, str]] = defaultdict(dict)
    furthest: Counter = Counter()
    for name, unit in units.items():
        item = by_name[Path(unit["source"]).with_suffix(".obj").name]
        symbol = next((row for row in item.named() if row.name == unit["symbol"]), None)
        if symbol is None:
            counts["profile-specific units"] += 1
            continue
        section = item.sections[symbol.section - 1]
        size = unit.get("compare_size", unit["size"])
        address = unit["target_address"]
        target = retail.read(address, size)
        code = bytearray(section.data[symbol.value : symbol.value + size])
        rows = [
            (offset - symbol.value, index, kind)
            for offset, index, kind in section.relocations
            if symbol.value <= offset < symbol.value + size
        ]
        addends = {offset: struct.unpack_from("<I", code, offset)[0] for offset, _, _ in rows}
        for offset, _, _ in rows:
            code[offset : offset + 4] = target[offset : offset + 4]
        if code != target:
            counts["profile-specific units"] += 1
            continue
        counts["retail-identical units"] += 1
        for offset, index, kind in rows:
            referenced = item.symbols[index]
            field = struct.unpack_from("<I", target, offset)[0]
            solved = destination(kind, field, addends[offset], address + offset)
            key = ("" if referenced.storage == EXTERNAL else item.name, referenced.name)
            bases[key].setdefault(solved, f"{name}+{offset:#x}")
            if kind == DIR32 and addends[offset] < 0x80000000:
                furthest[key] = max(furthest[key], addends[offset])
    for (_, name), found in bases.items():
        if len(found) > 1:
            places = ", ".join(f"{base:#x} ({user})" for base, user in found.items())
            errors.append(f"{name} has several retail addresses: {places}")

    extents = []
    for item in objects:
        rows: dict[int, list[Symbol]] = defaultdict(list)
        for symbol in item.named():
            rows[symbol.section - 1].append(symbol)
        for index, symbols in rows.items():
            section = item.sections[index]
            if section.flags & CODE or section.name.startswith((".debug", ".xdata")):
                continue
            edges = sorted({symbol.value for symbol in symbols}) + [section.size]
            for symbol in symbols:
                key = ("" if symbol.storage == EXTERNAL else item.name, symbol.name)
                if len(bases.get(key, ())) != 1:
                    continue
                base = next(iter(bases[key]))
                size = edges[edges.index(symbol.value) + 1] - symbol.value
                if section.name.startswith((".data", ".bss")):
                    extents.append((base, max(size - ALIGNMENT_SLACK, furthest[key] + 1), symbol.name))
                if section.data is None:
                    continue
                expected = bytearray(section.data[symbol.value : symbol.value + size])
                actual = retail.read(base, size)
                for offset, _, _ in section.relocations:
                    if symbol.value <= offset < symbol.value + size:
                        field = offset - symbol.value
                        expected[field : field + 4] = actual[field : field + 4]
                # Trailing alignment belongs to the neighbouring retail object.
                used = max(len(expected.rstrip(b"\0")), size - ALIGNMENT_SLACK, min(size, 4))
                counts["initialized objects"] += 1
                if expected[:used] != actual[:used]:
                    errors.append(f"{symbol.name} initializes differently at {base:#x}")
    extents = sorted(set(extents))
    end, previous = 0, ""
    for base, size, name in extents:
        if base < end:
            errors.append(f"{name} at {base:#x} lies inside {previous}")
        if base + size > end:
            end, previous = base + size, name
    counts["writable objects"] = len(extents)
    counts["symbols"] = len(bases)
    return counts, errors


def link_reversed() -> None:
    spec = importlib.util.spec_from_file_location("build_whole", ROOT / "scripts/build-whole.py")
    assert spec is not None and spec.loader is not None
    build = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = build
    spec.loader.exec_module(build)
    plan = build.load_plan()
    build.verify_objects(plan)
    REVERSED.parent.mkdir(parents=True, exist_ok=True)
    build.BUILD_DIR, build.OUTPUT = REVERSED.parent, REVERSED
    build.REPORT = REVERSED.parent / "report.json"
    _, linker, _ = build.attest_toolchain()
    environment = build.tool_environment(linker.parents[2])
    order = dataclasses.replace(plan, sources=tuple(reversed(plan.sources)))
    if not build.link_all(order, linker, environment, build.wine_path(ROOT), {}):
        raise RuntimeError("the reversed link failed")


def main() -> int:
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument(
        "--reuse-link", action="store_true", help="audit the existing reversed image"
    )
    args = parser.parse_args()
    try:
        if not args.reuse_link:
            link_reversed()
        objects = [Object(path) for path in sorted(OBJECTS.glob("*.obj"))]
        if not objects:
            raise ValueError("no normal objects; run scripts/build-whole.py first")
        failures = []
        layouts = []
        for label, path in (("regular", REGULAR), ("reversed", REVERSED)):
            layout = audit_link(objects, path)
            layouts.append(layout)
            counts = layout.counts
            print(f"{label}: " + ", ".join(f"{count} {name}" for name, count in counts.items()))
            failures += [f"{label}: {error}" for error in layout.errors]
        first, second = layouts[0].reached, layouts[1].reached
        shared = first.keys() & second.keys()
        moved = sum(first[site] != second[site] for site in shared)
        print(f"moved destinations: {moved} of {len(shared)}")
        failures += audit_literals(objects, REGULAR, layouts[0])
        counts, errors = audit_retail(objects, Image(ROOT / "resources/th095.exe"))
        print("retail: " + ", ".join(f"{count} {name}" for name, count in counts.items()))
        failures += [f"retail: {error}" for error in errors]
        for failure in failures:
            print(f"error: {failure}", file=sys.stderr)
        if not failures:
            print("link layout audit passed")
        return bool(failures)
    except (KeyError, OSError, RuntimeError, ValueError) as exc:
        print(f"error: link layout audit failed: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
