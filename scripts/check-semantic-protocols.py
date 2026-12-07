#!/usr/bin/env python3
"""Fail when closed TH095 semantic protocols regress to incomplete/raw forms."""

from __future__ import annotations

from collections import Counter
from pathlib import Path
import re
import sys
import tomllib


ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "src"
INTEGER_LITERAL = r"[+-]?(?:0[xX][0-9A-Fa-f]+|[0-9]+)(?:[uUlL]+)?"
PROFILE_DECLARATION_BASELINE = (
    ROOT / "config" / "semantic-profile-declaration-debt.txt"
)
PROFILE_SELECTOR_BASELINE = ROOT / "config" / "semantic-profile-selector-debt.txt"
PROFILE_NAMES = ("TH095_MATCH_EXACT", "DIFFBUILD")


def fail(message: str) -> None:
    print(f"error: {message}", file=sys.stderr)
    raise SystemExit(1)


def source_without_comments(text: str) -> str:
    def preserve_newlines(match: re.Match[str]) -> str:
        return "\n" * match.group(0).count("\n")

    text = re.sub(r"/\*.*?\*/", preserve_newlines, text, flags=re.DOTALL)
    return re.sub(r"//.*", "", text)


def profile_selector_directives() -> Counter[tuple[str, str]]:
    selectors: Counter[tuple[str, str]] = Counter()
    directive = re.compile(
        r"^\s*#\s*(?:if|ifdef|ifndef|elif)\b[^\n]*\b"
        r"(?:TH095_MATCH_EXACT|DIFFBUILD)\b"
    )
    for path in sorted(SRC.rglob("*")):
        if path.suffix not in (".cpp", ".hpp", ".inl"):
            continue
        clean_text = source_without_comments(path.read_text(encoding="utf-8"))
        relative = path.relative_to(ROOT).as_posix()
        for line in clean_text.splitlines():
            if directive.match(line):
                normalized = re.sub(r"\s+", " ", line.strip())
                selectors[(relative, normalized)] += 1
    return selectors


def read_profile_selector_baseline() -> Counter[tuple[str, str]]:
    if not PROFILE_SELECTOR_BASELINE.exists():
        fail("missing config/semantic-profile-selector-debt.txt")

    baseline: Counter[tuple[str, str]] = Counter()
    for line_number, raw_line in enumerate(
        PROFILE_SELECTOR_BASELINE.read_text(encoding="utf-8").splitlines(), 1
    ):
        line = raw_line.strip()
        if not line or line.startswith("#"):
            continue
        fields = raw_line.split("\t")
        if len(fields) != 3:
            fail(
                "malformed semantic profile selector baseline at line "
                f"{line_number}"
            )
        count_text, path, directive = fields
        try:
            count = int(count_text)
        except ValueError:
            fail(
                "non-integer semantic profile selector count at line "
                f"{line_number}"
            )
        key = (path, directive)
        if count <= 0 or key in baseline:
            fail(
                "invalid or duplicate semantic profile selector baseline entry "
                f"at line {line_number}"
            )
        baseline[key] = count
    return baseline


def check_profile_selector_debt() -> None:
    current = profile_selector_directives()
    baseline = read_profile_selector_baseline()
    additions = current - baseline
    removals = baseline - current
    if additions:
        details = "; ".join(
            f"{count} x {path}: {directive}"
            for (path, directive), count in sorted(additions.items())
        )
        fail(
            "new TH095_MATCH_EXACT/DIFFBUILD selector directives are forbidden; "
            f"use one shared source and do not grow the debt baseline: {details}"
        )
    if removals:
        details = "; ".join(
            f"{count} x {path}: {directive}"
            for (path, directive), count in sorted(removals.items())
        )
        fail(
            "profile-selector debt was removed; shrink the baseline now so it "
            f"cannot regress: {details}"
        )


def profile_selected_declarations() -> Counter[tuple[str, str, str]]:
    declarations: Counter[tuple[str, str, str]] = Counter()
    directive = re.compile(r"^\s*#\s*(if|ifdef|ifndef|elif|else|endif)\b(.*)$")
    type_declaration = re.compile(
        r"^\s*(?:typedef\s+)?(struct|class|union)\s+([A-Za-z_]\w*)\b"
    )

    for path in sorted(SRC.rglob("*")):
        if path.suffix not in (".cpp", ".hpp", ".inl"):
            continue
        # Named emission adapters are selected outside the file and must be
        # profile-free; they are checked separately below.
        if "Emission" in path.name:
            continue

        groups: list[dict[str, bool]] = []
        candidates: list[tuple[str, str, list[dict[str, bool]]]] = []
        clean_text = source_without_comments(path.read_text(encoding="utf-8"))
        for line in clean_text.splitlines():
            preprocessor = directive.match(line)
            if preprocessor is not None:
                operation, expression = preprocessor.groups()
                if operation in ("if", "ifdef", "ifndef"):
                    groups.append(
                        {
                            "profile": any(
                                name in expression for name in PROFILE_NAMES
                            )
                        }
                    )
                elif operation == "elif":
                    if not groups:
                        fail(f"unmatched #elif in {path.relative_to(ROOT)}")
                    groups[-1]["profile"] = groups[-1]["profile"] or any(
                        name in expression for name in PROFILE_NAMES
                    )
                elif operation == "else":
                    if not groups:
                        fail(f"unmatched #else in {path.relative_to(ROOT)}")
                else:
                    if not groups:
                        fail(f"unmatched #endif in {path.relative_to(ROOT)}")
                    groups.pop()
                continue

            match = type_declaration.match(line)
            if match is not None and groups:
                candidates.append((match.group(1), match.group(2), list(groups)))

        if groups:
            fail(f"unterminated preprocessor group in {path.relative_to(ROOT)}")
        relative = path.relative_to(ROOT).as_posix()
        for kind, name, owners in candidates:
            if any(owner["profile"] for owner in owners):
                declarations[(relative, kind, name)] += 1

    return declarations


def read_profile_declaration_baseline() -> Counter[tuple[str, str, str]]:
    if not PROFILE_DECLARATION_BASELINE.exists():
        fail("missing config/semantic-profile-declaration-debt.txt")

    baseline: Counter[tuple[str, str, str]] = Counter()
    for line_number, raw_line in enumerate(
        PROFILE_DECLARATION_BASELINE.read_text(encoding="utf-8").splitlines(), 1
    ):
        line = raw_line.strip()
        if not line or line.startswith("#"):
            continue
        fields = raw_line.split("\t")
        if len(fields) != 4:
            fail(
                "malformed semantic profile declaration baseline at line "
                f"{line_number}"
            )
        count_text, path, kind, name = fields
        try:
            count = int(count_text)
        except ValueError:
            fail(
                "non-integer semantic profile declaration count at line "
                f"{line_number}"
            )
        if count <= 0 or kind not in ("struct", "class", "union"):
            fail(
                "invalid semantic profile declaration baseline entry at line "
                f"{line_number}"
            )
        key = (path, kind, name)
        if key in baseline:
            fail(
                "duplicate semantic profile declaration baseline entry at line "
                f"{line_number}"
            )
        baseline[key] = count
    return baseline


def format_profile_declaration(key: tuple[str, str, str], count: int) -> str:
    path, kind, name = key
    return f"{count} x {path}: {kind} {name}"


def check_profile_selected_declaration_debt() -> None:
    current = profile_selected_declarations()
    baseline = read_profile_declaration_baseline()
    additions = current - baseline
    removals = baseline - current
    if additions:
        details = "; ".join(
            format_profile_declaration(key, count)
            for key, count in sorted(additions.items())
        )
        fail(
            "new profile-selected type declaration debt is forbidden; move the "
            f"declaration to shared source or a profile-free *Emission* adapter: {details}"
        )
    if removals:
        details = "; ".join(
            format_profile_declaration(key, count)
            for key, count in sorted(removals.items())
        )
        fail(
            "profile-selected declaration debt was removed; shrink the baseline "
            f"now so it cannot regress: {details}"
        )

    for path in sorted(SRC.rglob("*Emission*")):
        if path.suffix not in (".hpp", ".inl", ".cpp"):
            continue
        text = path.read_text(encoding="utf-8")
        if any(name in text for name in PROFILE_NAMES):
            fail(
                f"{path.relative_to(ROOT)} is an emission adapter and must not "
                "contain a second build-profile selector"
            )


def enum_entries(path: Path, enum_name: str, prefix: str) -> list[tuple[str, int]]:
    text = path.read_text(encoding="utf-8")
    match = re.search(rf"enum\s+{enum_name}\s*\{{(.*?)\}};", text, re.DOTALL)
    if match is None:
        fail(f"could not find enum {enum_name} in {path.relative_to(ROOT)}")
    entries = re.findall(
        rf"\b({prefix}[A-Z0-9_]+)\s*=\s*([+-]?(?:0[xX][0-9A-Fa-f]+|[0-9]+))",
        match.group(1),
    )
    return [(name, int(value, 0)) for name, value in entries]


def explicit_enum(
    path: Path, enum_name: str, prefix: str, expected_values: list[int]
) -> list[str]:
    entries = enum_entries(path, enum_name, prefix)
    names = [name for name, _ in entries]
    values = [value for _, value in entries]
    if sorted(values) != sorted(expected_values) or len(entries) != len(expected_values):
        expected = ", ".join(str(value) for value in expected_values)
        fail(f"{enum_name} must contain one explicit, unique entry for: {expected}")
    if len(set(names)) != len(names):
        fail(f"{enum_name} contains a duplicate name")
    return names


def function_body(path: Path, signature: str) -> str:
    text = path.read_text(encoding="utf-8")
    start = text.find(signature)
    if start < 0:
        fail(f"could not find {signature} in {path.relative_to(ROOT)}")
    return braced_body_after(text, start, signature)


def braced_body_after(text: str, start: int, label: str) -> str:
    opening = text.find("{", start)
    if opening < 0:
        fail(f"could not find body for {label}")
    depth = 0
    for index in range(opening, len(text)):
        if text[index] == "{":
            depth += 1
        elif text[index] == "}":
            depth -= 1
            if depth == 0:
                return text[opening + 1:index]
    fail(f"unterminated body for {label}")
    raise AssertionError("unreachable")


def reject_numeric_cases(text: str, label: str) -> None:
    match = re.search(rf"\bcase\s+{INTEGER_LITERAL}\s*:", text)
    if match is not None:
        line = text.count("\n", 0, match.start()) + 1
        fail(f"{label} contains numeric case label at local line {line}: {match.group(0)}")


def check_anm_opcode_protocol() -> None:
    header = SRC / "AnmWireFormat.hpp"
    source = SRC / "AnmManager.cpp"
    explicit_enum(header, "AnmOpcode", "ANM_OP_", list(range(-1, 88)))
    opcodes = dict(enum_entries(header, "AnmOpcode", "ANM_OP_"))
    execute = source_without_comments(function_body(source, "AnmManager::ExecuteScript("))
    reject_numeric_cases(execute, "ANM dispatch")
    # The retail table at 0x0043E87A sends NOP and interrupt labels to
    # the same record advance as an out-of-range opcode.
    if opcodes.get("ANM_OP_NOP") != 0 or opcodes.get("ANM_OP_INTERRUPT_LABEL") != 64:
        fail("ANM NOP and interrupt-label values must remain 0 and 64")
    cases = re.findall(r"\bcase\s+(ANM_OP_\w+)\s*:", execute)
    if sorted(cases) != sorted(set(opcodes) - {"ANM_OP_NOP", "ANM_OP_INTERRUPT_LABEL"}):
        fail("ANM dispatch must handle each named opcode once except 0 and 64")
    if not re.search(r"\bdefault\s*:\s*break\s*;", execute):
        fail("ANM unhandled opcodes must take the default record advance")

    explicit_enum(header, "AnmVariable", "ANM_VAR_", list(range(10000, 10016)))
    variables = dict(enum_entries(header, "AnmVariable", "ANM_VAR_"))
    # Each resolver has its own retail jump table, not a shared lookup domain.
    for name, values in (
        ("GetFloatVar", range(10000, 10016)),
        ("GetIntVar", range(10000, 10010)),
        ("GetFloatVarPtr", (*range(10004, 10008), *range(10013, 10016))),
        ("GetIntVarPtr", (*range(10000, 10004), 10008, 10009)),
    ):
        body = source_without_comments(function_body(source, f"AnmVm::{name}("))
        reject_numeric_cases(body, f"ANM {name}")
        cases = re.findall(r"\bcase\s+(ANM_VAR_\w+)\s*:", body)
        if sorted(cases) != sorted(k for k, v in variables.items() if v in values):
            fail(f"ANM {name} must keep its own selector subset")
        fallback = "varPtr" if name.endswith("Ptr") else "varId"
        if not re.search(rf"\bdefault\s*:\s*return\s+{fallback}\s*;", body):
            fail(f"ANM {name} must preserve the literal operand fallback")


def check_anm_resource_slots() -> None:
    names = set(explicit_enum(
        SRC / "AnmResourceSlot.hpp", "AnmResourceSlot", "ANM_RESOURCE_SLOT_", list(range(13))
    ))
    acquired = set()
    for path in SRC.rglob("*"):
        if path.suffix not in (".cpp", ".inl"):
            continue
        source = source_without_comments(path.read_text(encoding="utf-8"))
        acquired.update(re.findall(r"\b(?:LoadAnm|PreloadAnm)\(\s*(ANM_RESOURCE_SLOT_\w+)", source))
        if re.search(rf"\b(?:LoadAnm|PreloadAnm|ReleaseAnm)\(\s*{INTEGER_LITERAL}\s*[,)]", source):
            fail(f"{path.relative_to(SRC)} must use the named ANM resource slots")
        if re.search(r"\bcaptureAnmIdx\s*=\s*[0-9]", source):
            fail(f"{path.relative_to(SRC)} must name the capture resource slot, not the texture entry")
    if acquired != names:
        fail("ANM resource acquisition must cover all thirteen named slots")


def check_anm_texture_upload_formats() -> None:
    header = SRC / "AnmTextureFormat.hpp"
    ids = dict(enum_entries(header, "AnmTextureFormatId", "ANM_TEXTURE_FORMAT_"))
    formats = ("UNSPECIFIED", "A8R8G8B8", "A1R5G5B5", "R5G6B5", "R8G8B8", "A4R4G4B4")
    if ids != {f"ANM_TEXTURE_FORMAT_{fmt}": i for i, fmt in enumerate(formats)}:
        fail("ANM texture format IDs must keep the six mapped wire values")
    sources = dict(enum_entries(header, "AnmTextureUploadSource", "ANM_TEXTURE_UPLOAD_"))
    if sources != {"ANM_TEXTURE_UPLOAD_IMAGE_FILE": 0, "ANM_TEXTURE_UPLOAD_EMBEDDED": 1}:
        fail("ANM upload-source arguments must remain separate from texture formats")
    texture = SRC / "SceneTexture.cpp"
    for name in ("LoadTexture", "LoadTextureRegion"):
        body = source_without_comments(function_body(texture, f"i32 AnmManager::{name}("))
        if not re.search(r"if\s*\(\s*hasData\s*==\s*ANM_TEXTURE_UPLOAD_IMAGE_FILE\s*\)", body):
            fail(f"ANM {name} must treat all nonzero source selectors as embedded")


def check_anm_vm_draw_modes() -> None:
    header = SRC / "AnmManager.hpp"
    explicit_enum(header, "AnmVmDrawMode", "ANM_VM_DRAW_MODE_", list(range(11)))
    modes = {
        value: name
        for name, value in enum_entries(header, "AnmVmDrawMode", "ANM_VM_DRAW_MODE_")
    }
    draw = function_body(SRC / "AnmManager.cpp", "ZunResult AnmManager::Draw(AnmVm *vm)")
    cases = re.findall(r"\bcase\s+(ANM_VM_DRAW_MODE_\w+)\s*:", draw)
    if sorted(cases) != sorted(modes[value] for value in range(10)):
        fail("ANM draw dispatch must name modes 0 through 9 exactly once")

    for name, required in (
        ("AnmManager.cpp", "vm->renderModeBits = ANM_VM_DRAW_MODE_GENERATED_VERTEX_STRIP;"),
        ("PhotoEffect.cpp", "renderModeBits = ANM_VM_DRAW_MODE_2D;"),
        ("Background.cpp", "renderModeBits == ANM_VM_DRAW_MODE_DIRECT_3D"),
    ):
        text = (SRC / name).read_text(encoding="utf-8")
        if required not in text:
            fail(f"{name} must use the shared VM draw modes")


def check_anm_vm_draw_layers() -> None:
    header = (SRC / "AnmManager.hpp").read_text(encoding="utf-8")
    wire = (SRC / "AnmWireFormat.hpp").read_text(encoding="utf-8")
    if "ANM_OP_DRAW_LAYER = 68" not in wire:
        fail("ANM draw layer opcode must remain 68 in the wire domain")
    for fact in (
        "ANM_VM_DRAW_LAYER_COUNT = 9",
        "offsetof(AnmVm, nextInDrawLayer) == 0x4",
        "offsetof(AnmVm, drawLayer) == 0xc",
        "offsetof(AnmManager, drawLayerHeads) == 0x38181c",
    ):
        if fact not in header:
            fail(f"ANM draw layers lost their canonical declaration: {fact}")
    anm = (SRC / "AnmManager.cpp").read_text(encoding="utf-8")
    if not re.search(r"case ANM_OP_DRAW_LAYER:\s*vm->drawLayer = currentInstr->byteArgs\[0\];", anm):
        fail("ANM opcode 68 must write the literal draw layer")
    lifecycle = SRC / "AnmVmLifecycle.cpp"
    roles = [
        ("ANM_DRAW_LAYER_BEFORE_LOW_BACKGROUND", 0),
        ("ANM_DRAW_LAYER_CLEAR_SHAKE", 6),
        ("ANM_DRAW_LAYER_FIRST_FULL_WINDOW", 7),
        ("ANM_DRAW_LAYER_SECOND_FULL_WINDOW", 8),
    ]
    if enum_entries(SRC / "AnmDrawLayer.hpp", "AnmDrawLayer", "ANM_DRAW_LAYER_") != roles:
        fail("ANM draw setup roles must keep their target list indices")
    for role, layer in roles:
        callback = function_body(lifecycle, f"AnmManager::DrawLayer{layer}(void *arg)")
        if f"->DrawLayer({role})" not in callback:
            fail(f"ANM layer {layer} callback must draw {role}")
    update = function_body(lifecycle, "i32 AnmManager::UpdateVms()")
    draw = function_body(lifecycle, "i32 AnmManager::DrawLayer(i32 layer)")
    if "layerTails[vm->drawLayer]->nextInDrawLayer = vm;" not in update:
        fail("ANM update must rebuild each layer through the VM's draw link")
    if "vm = this->drawLayerHeads[layer].nextInDrawLayer;" not in draw:
        fail("ANM draw must traverse the canonical layer heads")


def check_background_protocol() -> None:
    names = explicit_enum(
        SRC / "Background.cpp",
        "BackgroundStageOpcodeValue",
        "BACKGROUND_STAGE_OPCODE_",
        list(range(15)),
    )
    body = function_body(SRC / "Background.cpp", "i32 Background::RunStageScript()")
    switch_start = body.find("switch (instruction->opcode)")
    if switch_start < 0:
        fail("could not find Background stage opcode switch")
    dispatch_body = braced_body_after(body, switch_start, "Background stage opcode switch")
    dispatched = re.findall(
        r"\bcase\s+(BACKGROUND_STAGE_OPCODE_[A-Z0-9_]+)\s*:", dispatch_body
    )
    if len(dispatched) != 15 or set(dispatched) != set(names):
        fail("Background stage dispatch must reference every named opcode exactly once")
    explicit_enum(
        SRC / "Background.cpp", "BackgroundStageTimerSlot", "BACKGROUND_TIMER_", list(range(4)),
    )
    reject_numeric_cases(body, "Background stage interpreter")

    # Object records are a separate stream: nonnegative records all get a VM,
    # but RenderObjects only draws opcode 0. Negative records terminate traversal.
    source = SRC / "Background.cpp"
    opcodes = explicit_enum(source, "BackgroundStageObjectOpcode", "BACKGROUND_OBJECT_", [0])
    render = source_without_comments(function_body(source, "i32 Background::RenderObjects("))
    cases = re.findall(r"\bcase\s+(\w+)\s*:", render)
    if cases != opcodes or not re.search(r"\bdefault\s*:\s*goto\s+nextInstruction\s*;", render):
        fail("Background object rendering must draw only opcode 0 and skip other records")
    for method, cursor in (("LoadStageDataInner", "instruction"), ("UpdateStageObjectVms", "instruction"),
                           ("RenderObjects", "objectInstruction")):
        body = source_without_comments(function_body(source, f"i32 Background::{method}("))
        if not re.search(rf"\bwhile\s*\(\s*{cursor}->opcode\s*>=\s*0\s*\)", body):
            fail(f"Background::{method} must stop at any negative object opcode")


def check_background_owner() -> None:
    header = (SRC / "Background.hpp").read_text(encoding="utf-8")
    if "TH095_MATCH_EXACT" in header or "DIFFBUILD" in header:
        fail("canonical Background.hpp must not select a build-profile layout")
    if len(re.findall(r"\bstruct\s+Background\s*\{", header)) != 1:
        fail("Background.hpp must define exactly one canonical Background owner")
    if "sizeof(Background) == 0x201c" not in header:
        fail("Background.hpp must pin the canonical 0x201C allocation size")
    for handle, offset in (("spellBackgroundBaseVmId", 0x1fe4), ("spellBackgroundOverlayVmId", 0x1fe8)):
        if f"offsetof(Background, {handle}) == {offset:#x}" not in header:
            fail(f"Background.hpp must pin {handle} at +{offset:#x}")
    if "offsetof(Background, calcChain) == 0x2010" not in header:
        fail("Background.hpp must pin the Chain roots at +0x2010")

    direct_consumers = (
        "Background.cpp",
        "BackgroundLifecycle.cpp",
        "AnmDrawCore.cpp",
        "PhotoCamera.cpp",
        "PhotoGameTask.cpp",
        "EclExtended.cpp",
    )
    for name in direct_consumers:
        text = (SRC / name).read_text(encoding="utf-8")
        if '#include "Background.hpp"' not in text:
            fail(f"{name} must consume the canonical Background declaration")
        if re.search(r"\bstruct\s+Background\s*\{", text):
            fail(f"{name} must not redefine the canonical Background owner")

    background_source = (SRC / "Background.cpp").read_text(encoding="utf-8")
    if "BackgroundStateView" in background_source:
        fail("Background.cpp must access the canonical owner, not BackgroundStateView")
    draw_source = (SRC / "AnmDrawCore.cpp").read_text(encoding="utf-8")
    if "AnmBackgroundStateDrawView" in draw_source:
        fail("AnmDrawCore.cpp must consume the canonical Background owner")

    extended = (SRC / "EclExtended.cpp").read_text(encoding="utf-8")
    if any(name in extended for name in ("ExtendedBackgroundView", "EclExactBackgroundHandleEmission")):
        fail("EclExtended restored a retired Background projection")
    for handle in ("spellBackgroundBaseVmId", "spellBackgroundOverlayVmId"):
        if f"g_Background->{handle}" not in extended:
            fail(f"EclExtended must read {handle} from canonical Background")

    source = SRC / "Background.cpp"
    scripts = explicit_enum(source, "SpellBackgroundAnmScript", "SPELL_BACKGROUND_ANM_SCRIPT_", [0, 1])
    start = function_body(source, "void Background::StartSpellBackground()")
    if re.findall(r"\bCreateVmAtWorld\(\s*(\w+)\s*,", start) != scripts:
        fail("spell Background must create the named base and overlay scripts in order")

    explicit_enum(
        SRC / "EclExtended.cpp", "SpellBackgroundAnmInterrupt", "SPELL_BACKGROUND_ANM_INTERRUPT_", [2, 3],
    )
    if re.search(r"\bpendingInterrupt\s*=\s*(?:2|3)\s*;", source_without_comments(extended)):
        fail("EclExtended must use named spell-background ANM interrupts")

    ecl_run = (SRC / "ecl" / "EclRun.cpp").read_text(encoding="utf-8")
    if '#include "../Background.hpp"' not in ecl_run:
        fail("EclRun must consume the canonical Background owner")
    for name in ("BackgroundEclInterface.hpp", "ecl/BackgroundEclEmission.hpp"):
        if (SRC / name).exists():
            fail(f"retired {name} must not be restored")


def check_ecl_type_boundaries() -> None:
    for name in ("EclHelpers.cpp", "EclOperandsIntLValue.cpp", "EnemyShotAnm.cpp"):
        if '#include "AnmManager.hpp"' not in (SRC / name).read_text(encoding="utf-8"):
            fail(f"{name} must import the canonical ANM declaration")


def check_ecl_extended_type_boundaries() -> None:
    extended = (SRC / "EclExtended.cpp").read_text(encoding="utf-8")
    required_normal_bindings = (
        "Float3 position;",
        '#include "PhotoGamePlayer.hpp"',
        "g_PhotoPlayer->playerPosition",
        "g_PhotoPlayer->movementScale",
        "g_PhotoPlayer->camera.CountPhotoTargets(",
        "camera->mode == PHOTO_CAMERA_CHARGING",
    )
    for binding in required_normal_bindings:
        if binding not in extended:
            fail(f"normal EclExtended lost canonical type binding: {binding}")

    for access in (
        '#include "PhotoEffectRuntime.hpp"',
        "g_PhotoEffectManager->listRoot.next",
        "g_PhotoEffectManager->lastIssuedId",
        "g_PhotoEffectManager->Spawn(",
    ):
        if access not in extended:
            fail(f"EclExtended lost canonical PhotoEffect access: {access}")

    for access in (
        '#include "PhotoBulletManagerLayout.hpp"',
        "PhotoBullet *",
        "g_PhotoBulletManager->bulletAnm",
        "g_PhotoBulletManager->bullets",
    ):
        if access not in extended:
            fail(f"EclExtended lost canonical BulletInf access: {access}")

    forbidden_normal_debt = (
        "struct AnmManagerLookupView",
        "ExtendedBulletManager",
        "struct ExtendedVmHandle",
        "struct ExtendedAnmSpawner",
        "struct ExtendedVector",
        "ExtendedPhotoEffectManager",
        "struct ExtendedPhotoCameraView",
        "struct ExtendedPlayerView",
        "reinterpret_cast<AnmLoaded *>",
        "->anmSpawner",
        "->markerAnm",
        "spawnedId",
    )
    for token in forbidden_normal_debt:
        if token in extended:
            fail(f"EclExtended restored retired normal type debt: {token}")

    for name in ("EclAnmHandleEmission.inl", "EclExtendedPlayerEmission.inl"):
        if (SRC / "ecl" / name).exists():
            fail(f"retired {name} must not be restored")

    camera_mode = (SRC / "PhotoCameraMode.hpp").read_text(encoding="utf-8")
    if "TH095_MATCH_EXACT" in camera_mode or "DIFFBUILD" in camera_mode:
        fail("PhotoCameraMode.hpp must remain profile-independent")
    for token in (
        "PHOTO_CAMERA_TRACKING = 0",
        "PHOTO_CAMERA_CHARGING = 1",
        "PHOTO_CAMERA_CAPTURED = 2",
        "PHOTO_CAMERA_RECOVERING = 3",
        "PHOTO_CAMERA_DISABLED = 4",
    ):
        if token not in camera_mode:
            fail(f"PhotoCameraMode lost established state: {token}")


def check_photo_bullet_owner() -> None:
    entry = (SRC / "PhotoBulletManager.hpp").read_text(encoding="utf-8")
    header = (SRC / "PhotoBulletManagerLayout.hpp").read_text(encoding="utf-8")
    descriptor = (SRC / "PhotoBulletSpawnDescriptor.hpp").read_text(
        encoding="utf-8"
    )
    if any(name in entry or name in header for name in PROFILE_NAMES):
        fail("canonical BulletInf declaration must not select a build-profile layout")
    if '#include "PhotoBulletManagerLayout.hpp"' not in entry:
        fail("PhotoBulletManager.hpp must import the canonical BulletInf layout")
    if "TH095_MATCH_EXACT" in descriptor or "DIFFBUILD" in descriptor:
        fail("canonical PhotoBulletSpawnDescriptor.hpp must be profile-independent")
    if '#include "PhotoBulletSpawnDescriptor.hpp"' not in header:
        fail("PhotoBulletManagerLayout.hpp must consume the shared spawn descriptor")
    if len(re.findall(r"\bstruct\s+PhotoBulletSpawnDescriptor\s*\{", descriptor)) != 1:
        fail("PhotoBulletSpawnDescriptor.hpp must define exactly one descriptor")
    if re.search(r"\bstruct\s+PhotoBulletSpawnDescriptor\s*\{", entry + header):
        fail("BulletInf must not restore a duplicate spawn descriptor")
    if len(re.findall(r"\bstruct\s+PhotoBulletManager\s*\{", entry + header)) != 1:
        fail("BulletInf must define exactly one canonical owner")
    if "extern PhotoBulletManager *g_PhotoBulletManager;" not in header:
        fail("BulletInf layout must declare the shared manager slot")
    required_layout = (
        "sizeof(PhotoBullet) == 0x65c",
        "offsetof(PhotoBulletManager, bullets) == 0x4c",
        "offsetof(PhotoBulletManager, calcChain) == 0x27c5a8",
        "offsetof(PhotoBulletManager, drawChain) == 0x27c5ac",
        "offsetof(PhotoBulletManager, bulletAnm) == 0x27c5b0",
        "sizeof(PhotoBulletManager) == 0x27c5b8",
    )
    for fact in required_layout:
        if fact not in header:
            fail(f"canonical BulletInf layout lost assertion: {fact}")

    direct_consumers = (
        SRC / "BulletManager.cpp",
        SRC / "PhotoCamera.cpp",
        SRC / "PhotoGame.cpp",
        SRC / "PhotoStage.cpp",
        SRC / "EclExtended.cpp",
        SRC / "EnemyShotDispatch.cpp",
        SRC / "PhotoGameTask.cpp",
        SRC / "PhotoItemManager.cpp",
        SRC / "EnemyManagerUpdate.cpp",
    )
    for path in direct_consumers:
        text = path.read_text(encoding="utf-8")
        if not any(f'{header_name}"' in text for header_name in (
            "PhotoBulletManager.hpp", "PhotoBulletManagerLayout.hpp"
        )):
            fail(f"{path.relative_to(SRC)} must consume the canonical BulletInf layout")
    ecl_run = (SRC / "ecl" / "EclRun.cpp").read_text(encoding="utf-8")
    if 'PhotoBulletManagerLayout.hpp"' not in ecl_run:
        fail("EclRun must consume the canonical BulletInf layout")

    camera_header = (SRC / "PhotoCamera.hpp").read_text(encoding="utf-8")
    if any(name in camera_header for name in PROFILE_NAMES):
        fail("PhotoCamera.hpp must remain profile-selector-free")
    if "struct PhotoBullet;" not in camera_header:
        fail("PhotoCamera.hpp must forward the canonical captured-bullet owner")
    if "PhotoCapturedBulletView" in camera_header:
        fail("PhotoCamera.hpp restored the captured-bullet projection")
    if "CalculatePhotoScore(PhotoBullet *bulletTargets" not in camera_header:
        fail("PhotoCamera score API lost the canonical captured-bullet type")
    if re.search(r"\bstruct\s+PhotoBulletManager\s*\{", camera_header):
        fail("PhotoCamera.hpp must not restore its mixed Background/BulletInf proxy")
    for include in (
        '#include "PhotoBulletManager.hpp"',
        '#include "PhotoCameraBulletEmission.inl"',
    ):
        if include in camera_header:
            fail(f"PhotoCamera.hpp must not export TU-local dependency: {include}")

    camera_emission = (SRC / "PhotoCameraBulletEmission.inl").read_text(
        encoding="utf-8"
    )
    if "TH095_MATCH_EXACT" in camera_emission or "DIFFBUILD" in camera_emission:
        fail("PhotoCamera bullet emission adapter must not contain a second profile split")
    if len(re.findall(r"\bstruct\s+PhotoWorldVmEmissionAdapter\s*\{", camera_emission)) != 1:
        fail("PhotoCamera bullet emission adapter must define one fieldless receiver")
    adapter_start = camera_emission.index("struct PhotoWorldVmEmissionAdapter")
    adapter_body = braced_body_after(
        camera_emission, adapter_start, "PhotoWorldVmEmissionAdapter"
    )
    if "void CreateVmAtWorldInto(AnmVmIdStorage *output, i32 script, const Float3 *position);" not in adapter_body:
        fail("PhotoCamera bullet emission adapter lost its compiler-proved call ABI")
    for owner_token in (
        "unknown0000",
        "photoColor",
        "unknown1764",
        "anmSpawner",
        "BeginPhotoCapture",
        "DespawnAllBullets",
        "CountNearbyTargets",
        "CapturePhotoTargets",
    ):
        if owner_token in adapter_body:
            fail(
                "PhotoCamera bullet emission adapter gained owner storage/API: "
                f"{owner_token}"
            )
    required_camera_alias = (
        "/alternatename:"
        "?CreateVmAtWorldInto@PhotoWorldVmEmissionAdapter@th095@@"
        "QAEXPAUAnmVmIdStorage@2@HPBUFloat3@2@@Z="
        "?CreateVmAtWorld@AnmLoaded@th095@@"
        "QAE?AUAnmVmIdStorage@2@HPBUFloat3@2@@Z"
    )
    if required_camera_alias not in camera_emission or "0x00445060" not in camera_emission:
        fail("PhotoCamera bullet emission adapter lost canonical link ownership")
    if "#define TH095_PHOTO_BULLET_SPAWN_WORLD" not in camera_emission:
        fail("PhotoCamera bullet spawn escaped its named emission boundary")

    camera_source = (SRC / "PhotoCamera.cpp").read_text(encoding="utf-8")
    for include in (
        '#include "PhotoCameraBulletEmission.inl"',
        '#include "PhotoBulletManager.hpp"',
    ):
        if include not in camera_source:
            fail(f"PhotoCamera.cpp lost TU-local dependency: {include}")
    if (
        "Background *background = g_Background;" not in camera_source
        or "background->photoColor.color = color;" not in camera_source
    ):
        fail("PhotoCamera must publish photo blend color through Background")
    if "g_Background->SetPhotoArea(" not in camera_source:
        fail("PhotoCamera must publish the capture area through Background")
    for retired in (
        "g_PhotoBulletManager->photoColor",
        "g_PhotoBulletManager->anmSpawner",
        "BeginPhotoCapture",
    ):
        if retired in camera_source:
            fail(f"PhotoCamera restored mixed Background/BulletInf access: {retired}")
    required_camera_source = (
        "TH095_PHOTO_BULLET_SPAWN_WORLD(",
        "g_PhotoBulletManager->bulletAnm",
        "g_PhotoBulletManager->CountNearbyTargets(",
        "g_PhotoBulletManager->CapturePhotoTargets(",
        "bulletTargets->vm.loadedSprite->widthPx",
        "bulletTargets->speed",
        "bulletTargets->nextCaptured",
        "bulletTargets->bulletType",
        "bulletTargets->color",
    )
    for fact in required_camera_source:
        if fact not in camera_source:
            fail(f"PhotoCamera lost canonical BulletInf access: {fact}")
    for retired in (
        "struct PhotoCapturedBulletView",
        "TH095_CAPTURED_BULLET_TYPE",
        "TH095_CAPTURED_BULLET_COLOR",
        "bulletTargets->photoScale",
        "bulletTargets->next;",
    ):
        if retired in camera_source:
            fail(f"PhotoCamera restored captured-bullet projection: {retired}")

    manifest = (ROOT / "config" / "match-units.toml").read_text(encoding="utf-8")
    for retired in (
        "?BeginPhotoCapture@PhotoBulletManager@th095@@",
        "?CountNearbyTargets@PhotoBulletManager@th095@@QAEHPBUFloat3@2@M@Z",
        "?CapturePhotoTargets@PhotoBulletManager@th095@@QAEPAXPBUFloat3@2@0@Z",
        "?CalculatePhotoScore@PhotoCameraState@th095@@QAEHPAUPhotoCapturedBulletView@2@PAHHH@Z",
    ):
        if retired in manifest:
            fail(f"PhotoCamera manifest restored mixed owner/type ABI: {retired}")
    required_manifest = (
        "?SetPhotoArea@Background@th095@@QAEXPBUFloat3@2@0@Z",
        "?CountNearbyTargets@PhotoBulletManager@th095@@QAEHPAUFloat3@2@M@Z",
        "?CapturePhotoTargets@PhotoBulletManager@th095@@QAEPAUPhotoBullet@2@PAUFloat3@2@0@Z",
        "?CreateVmAtWorldInto@PhotoWorldVmEmissionAdapter@th095@@QAEXPAUAnmVmIdStorage@2@HPBUFloat3@2@@Z",
        "?CalculatePhotoScore@PhotoCameraState@th095@@QAEHPAUPhotoBullet@2@PAUPhotoScoreBreakdown@2@HH@Z",
    )
    for symbol in required_manifest:
        if symbol not in manifest:
            fail(f"PhotoCamera manifest lost canonical/emission ABI: {symbol}")

    forbidden_local_owners = {
        SRC / "BulletManager.cpp": "struct PhotoBulletManager",
        SRC / "ecl" / "EclRun.cpp": "struct PhotoBulletManager",
        SRC / "EnemyShotDispatch.cpp": "struct PhotoBulletManager",
        SRC / "PhotoGameTask.cpp": "struct PhotoBulletManager",
        SRC / "PhotoItemManager.cpp": "struct ItemBulletManagerView",
    }
    for path, token in forbidden_local_owners.items():
        if token in path.read_text(encoding="utf-8"):
            fail(f"{path.relative_to(SRC)} restored local BulletInf owner: {token}")


def check_sound_player_consumer_owners() -> None:
    bullet = (SRC / "BulletManager.cpp").read_text(encoding="utf-8")
    extended = (SRC / "EclExtended.cpp").read_text(encoding="utf-8")
    photo_camera = (SRC / "PhotoCamera.cpp").read_text(encoding="utf-8")
    ecl_target_high = (SRC / "ecl" / "EclRunTargetHigh.inl").read_text(
        encoding="utf-8"
    )
    header = (SRC / "SoundPlayer.hpp").read_text(encoding="utf-8")
    manifest = (ROOT / "config" / "match-units.toml").read_text(
        encoding="utf-8"
    )

    if "class SoundPlayer\n" not in header or "struct SoundPlayer\n" in header:
        fail("SoundPlayer.hpp must expose one canonical class declaration")
    if any(name in header for name in PROFILE_NAMES):
        fail("canonical SoundPlayer.hpp must be profile-independent")
    if "typedef ZunResult SoundPlayerResult;" not in header:
        fail("SoundPlayer.hpp lost its canonical result type")
    if "typedef ::ZunResult SoundPlayerResult;" in header:
        fail("SoundPlayer.hpp restored its selected legacy result type")
    semantic_sound_tail = (
        "SOUND_FOCUS_CHARGE",
        "SOUND_CHARGE_FULL",
        "SOUND_CAMERA_FOCUS",
        "SOUND_PHOTO_PULSE",
        "SOUND_TARGET_ACQUIRED",
    )
    sound_ids = explicit_enum(
        SRC / "SoundPlayer.hpp", "SoundIdx", "SOUND_", list(range(47)),
    )
    if not set(semantic_sound_tail).issubset(sound_ids):
        fail("SoundPlayer.hpp lost canonical SoundIdx tail entries")
    if re.search(r"\bSOUND_[0-9A-F]+\b", header):
        fail("SoundPlayer.hpp restored numeric SoundIdx placeholders")
    retired_sound_tokens = tuple(f"TH095_{name}" for name in semantic_sound_tail)
    for path in sorted(SRC.rglob("*")):
        if path.suffix not in (".cpp", ".hpp", ".inl"):
            continue
        source = path.read_text(encoding="utf-8")
        if "TH095_MATCH_SOUNDPLAYER_AS_STRUCT" in source:
            fail(
                f"{path.relative_to(SRC)} restored the SoundPlayer class/struct selector"
            )
        for retired in retired_sound_tokens:
            if retired in source:
                fail(
                    f"{path.relative_to(SRC)} restored selected SoundIdx token: {retired}"
                )

    expected_camera_sound_uses = {
        "SOUND_FOCUS_CHARGE": 4,
        "SOUND_CHARGE_FULL": 1,
        "SOUND_CAMERA_FOCUS": 4,
        "SOUND_TARGET_ACQUIRED": 1,
    }
    for name, count in expected_camera_sound_uses.items():
        if photo_camera.count(name) != count:
            fail(f"PhotoCamera lost canonical {name} consumers")
    if ecl_target_high.count("SOUND_PHOTO_PULSE") != 1:
        fail("EclRun lost its canonical photo-pulse sound consumer")
    if ecl_target_high.count("SOUND_PHOTO_CARD_START") != 1:
        fail("EclRun lost the named photo-card start cue")
    if (bullet.count("SOUND_PHOTO_CAPTURE_TRANSITION") != 1 or
            extended.count("SOUND_PHOTO_CAPTURE_TRANSITION") != 2):
        fail("BulletManager or EclExtended lost the shared capture transition cue")

    lifecycle_fields = {
        "initializationThreadHandle": ("HANDLE", "0x5218"),
        "soundDataLoaderThreadHandle": ("HANDLE", "0x521c"),
        "initializationThreadId": ("DWORD", "0x5220"),
        "initializationWindow": ("HWND", "0x5228"),
    }
    for name, (field_type, offset) in lifecycle_fields.items():
        if f"    {field_type} {name};" not in header:
            fail(f"SoundPlayer lost canonical lifecycle field: {name}")
        if f"offsetof(SoundPlayer, {name}) == {offset}" not in header:
            fail(f"SoundPlayer lost lifecycle offset assertion: {name}")
    main_header = (SRC / "Main.hpp").read_text(encoding="utf-8")
    main_body = (SRC / "Main.cpp").read_text(encoding="utf-8")
    if '#include "SoundPlayer.hpp"' not in main_header:
        fail("Main.hpp lost the canonical SoundPlayer")
    if re.search(r"\bstruct\s+SoundPlayer\b|SupervisorSoundPlayerView", main_header + main_body):
        fail("Main restored a separate SoundPlayer declaration")
    if re.search(r"g_SoundPlayer\.QueueCommand\(\s*\d", main_body):
        fail("Main restored a numeric BGM command")
    implementation = (SRC / "SoundPlayer.cpp").read_text(encoding="utf-8")
    for retired in (
        "workerThreadHandle",
        "secondaryWorkerThreadHandle",
        "workerThreadId",
        "workerWindow",
    ):
        if retired in header or retired in implementation:
            fail(f"SoundPlayer restored selected lifecycle spelling: {retired}")

    for retired in (
        "PhotoBulletSoundPlayerView",
        "g_PhotoBulletSoundPlayer",
        "#define g_SoundPlayer g_PhotoBulletSoundPlayer",
    ):
        if retired in bullet:
            fail(f"BulletManager restored duplicate SoundPlayer ABI: {retired}")
    if bullet.count("g_SoundPlayer.") != 9:
        fail("BulletManager sound calls escaped the canonical SoundPlayer owner")

    for retired in (
        "struct SoundPlayerView",
        "extern SoundPlayerView g_SoundPlayer",
    ):
        if retired in extended:
            fail(f"EclExtended restored duplicate SoundPlayer ABI: {retired}")
    if extended.count("::th095::g_SoundPlayer.PlaySoundByIdx(") != 5:
        fail("EclExtended sound calls escaped the canonical SoundPlayer route")

    for retired in (
        "@PhotoBulletSoundPlayerView@th095@@",
        "?g_PhotoBulletSoundPlayer@th095@@",
        "@SoundPlayerView@EclExtended@th095@@",
        "?g_SoundPlayer@EclExtended@th095@@",
    ):
        if retired in manifest:
            fail(f"match manifest restored duplicate SoundPlayer ABI: {retired}")
    for canonical in (
        "?g_SoundPlayer@th095@@3VSoundPlayer@1@A",
        "?PlaySoundByIdx@SoundPlayer@th095@@QAEXW4SoundIdx@2@H@Z",
        "?PlaySoundPositionedByIdx@SoundPlayer@th095@@QAEXW4SoundIdx@2@M@Z",
    ):
        if canonical not in manifest:
            fail(f"match manifest lost canonical SoundPlayer ABI: {canonical}")
    migrated_sources = (
        'source = "src/PhotoCamera.cpp"',
        'source = "src/PhotoGame.cpp"',
        'source = "src/PhotoItemManager.cpp"',
    )
    migrated_sections = [
        section
        for section in re.split(r"(?=\n\[units\.)", manifest)
        if any(source in section for source in migrated_sources)
    ]
    if any("?g_SoundPlayer@th095@@3USoundPlayer@1@A" in section for section in migrated_sections):
        fail("migrated photo callers restored the selected struct data identity")
    if sum(section.count("?g_SoundPlayer@th095@@3VSoundPlayer@1@A") for section in migrated_sections) != 15:
        fail("migrated photo callers lost the fifteen canonical class data identities")
    for retired in (
        "#define ZUN_SUCCESS TH095_LEGACY_ZUN_SUCCESS",
        "#define ZUN_ERROR TH095_LEGACY_ZUN_ERROR",
    ):
        if retired in implementation:
            fail(f"SoundPlayer restored selected result values: {retired}")
    if "SoundPlayer@th095@@QAE?AW4ZunResult@@" in manifest:
        fail("match manifest restored the global legacy SoundPlayer result ABI")
    if "SoundPlayer@th095@@QAE?AW4ZunResult@2@" not in manifest:
        fail("match manifest lost the canonical namespaced SoundPlayer result ABI")


def check_game_error_context_owner() -> None:
    header = (SRC / "GameErrorContext.hpp").read_text(encoding="utf-8")
    global_source = (SRC / "Global.cpp").read_text(encoding="utf-8")
    manifest = (ROOT / "config" / "match-units.toml").read_text(
        encoding="utf-8"
    )

    if len(re.findall(r"\bstruct\s+GameErrorContext\s*\{", header)) != 1:
        fail("GameErrorContext.hpp must expose one canonical struct declaration")
    if re.search(r"\bclass\s+GameErrorContext\b", header):
        fail("GameErrorContext.hpp restored its selected class declaration")
    main_header = (SRC / "Main.hpp").read_text(encoding="utf-8")
    if '#include "GameErrorContext.hpp"' not in main_header:
        fail("Main.hpp lost the canonical GameErrorContext")
    if re.search(r"\b(?:struct|class)\s+GameErrorContext\b|g_GameErrorContextCursor", main_header):
        fail("Main.hpp restored a separate GameErrorContext declaration")
    context_definitions = re.findall(
        r"(?m)^\s*GameErrorContext\s+g_GameErrorContext\s*;",
        source_without_comments(global_source),
    )
    if len(context_definitions) != 1:
        fail("Global.cpp lost canonical GameErrorContext storage ownership")
    for path in sorted(SRC.rglob("*")):
        if path.suffix not in (".cpp", ".hpp", ".inl"):
            continue
        if "TH095_MATCH_GAME_ERROR_CONTEXT_AS_CLASS" in path.read_text(
            encoding="utf-8"
        ):
            fail(
                f"{path.relative_to(SRC)} restored the GameErrorContext declaration selector"
            )
    struct_identity = "?g_GameErrorContext@th095@@3UGameErrorContext@1@A"
    class_identity = "?g_GameErrorContext@th095@@3VGameErrorContext@1@A"
    if class_identity in manifest:
        fail("match manifest restored the selected GameErrorContext class identity")
    if "g_GameErrorContextCursor" in manifest:
        fail("match manifest restored a separate GameErrorContext cursor")
    if manifest.count(struct_identity) != 91:
        fail("match manifest lost canonical GameErrorContext struct identities")


def check_file_system_api_owner() -> None:
    header = (SRC / "FileSystemApi.hpp").read_text(encoding="utf-8")
    file_write = (SRC / "FileWrite.cpp").read_text(encoding="utf-8")
    manifest = (ROOT / "config" / "match-units.toml").read_text(
        encoding="utf-8"
    )

    if "namespace FileSystem\n{" not in header:
        fail("FileSystemApi.hpp lost the canonical FileSystem namespace API")
    for name in ("Main.hpp", "Global.hpp"):
        caller = (SRC / name).read_text(encoding="utf-8")
        if '#include "FileSystemApi.hpp"' not in caller:
            fail(f"{name} lost the shared FileSystem API")
        if re.search(r"\b(?:namespace|struct|class)\s+FileSystem\b", caller):
            fail(f"{name} restored a separate FileSystem declaration")
    if (
        "i32 FileSystem::WriteDataToFile(const char *path, void *data, size_t size)"
        not in file_write
    ):
        fail("FileWrite lost the canonical namespace WriteDataToFile signature")
    for path in sorted(SRC.rglob("*")):
        if path.suffix not in (".cpp", ".hpp", ".inl"):
            continue
        if "TH095_MATCH_FILESYSTEM_AS_CLASS" in path.read_text(encoding="utf-8"):
            fail(f"{path.relative_to(SRC)} restored the FileSystem API selector")

    migrated_sources = (
        'source = "src/AnmPreload.cpp"',
        'source = "src/AnmSurface.cpp"',
        'source = "src/Background.cpp"',
        'source = "src/EnemyManagerUpdate.cpp"',
        'source = "src/FileWrite.cpp"',
        'source = "src/PhotoGame.cpp"',
    )
    migrated_sections = [
        section
        for section in re.split(r"(?=\n\[units\.)", manifest)
        if any(source in section for source in migrated_sources)
    ]
    migrated = "".join(migrated_sections)
    if "@FileSystem@th095@@SI" in manifest:
        fail("match manifest restored FileSystem static-member ABI identities")
    expected_namespace_identities = {
        "?OpenFile@FileSystem@th095@@YIPAEPBDPAHH@Z": 6,
        "?WriteDataToFile@FileSystem@th095@@YIHPBDPAXI@Z": 1,
        "?OpenWriteFile@FileSystem@th095@@YIHPAD@Z": 1,
        "?WriteToOpenFile@FileSystem@th095@@YIHPAXI@Z": 1,
        "?CloseWriteFile@FileSystem@th095@@YIHXZ": 1,
    }
    for identity, count in expected_namespace_identities.items():
        if migrated.count(identity) != count:
            fail(f"shared FileSystem sources lost canonical identity: {identity}")

    main_sections = "".join(
        section
        for section in re.split(r"(?=\n\[units\.)", manifest)
        if 'source = "src/Main.cpp"' in section
    )
    main_identities = {
        "?OpenFile@FileSystem@th095@@YIPAEPBDPAHH@Z": 2,
        "?WriteDataToFile@FileSystem@th095@@YIHPBDPAXI@Z": 2,
        "?CheckIfFileAlreadyExists@FileSystem@th095@@YIHPBD@Z": 2,
        "?OpenWriteFile@FileSystem@th095@@YIHPAD@Z": 1,
        "?WriteToOpenFile@FileSystem@th095@@YIHPAXI@Z": 3,
        "?CloseWriteFile@FileSystem@th095@@YIHXZ": 1,
    }
    for identity, count in main_identities.items():
        if main_sections.count(identity) != count:
            fail(f"Main lost a canonical FileSystem reference: {identity}")


def check_rng_owner() -> None:
    header = (SRC / "Rng.hpp").read_text(encoding="utf-8")
    global_cpp = (SRC / "Global.cpp").read_text(encoding="utf-8")
    manifest = (ROOT / "config" / "match-units.toml").read_text(
        encoding="utf-8"
    )

    if len(re.findall(r"^class\s+Rng\b", header, flags=re.MULTILINE)) != 1:
        fail("Rng.hpp must contain exactly one canonical class declaration")
    if re.search(r"\bstruct\s+Rng\b", header):
        fail("Rng.hpp restored the selected struct declaration")
    definitions = source_without_comments(global_cpp)
    for name in ("g_Rng", "g_AnmAlternateRng"):
        if len(re.findall(rf"(?m)^\s*Rng\s+{name}\s*;", definitions)) != 1:
            fail(f"Global.cpp must define RNG storage once: {name}")

    for path in sorted(SRC.rglob("*")):
        if path.suffix not in (".cpp", ".hpp", ".inl"):
            continue
        text = path.read_text(encoding="utf-8")
        if re.search(r"\bg_Rng2\b", text):
            fail(f"{path.relative_to(SRC)} restored the alternate RNG alias")
        if "TH095_MATCH_RNG_AS_STRUCT" in text:
            fail(f"{path.relative_to(SRC)} restored the RNG declaration selector")
        if path != SRC / "Rng.hpp" and re.search(
            r"\b(?:class|struct)\s+(?:Extended)?Rng\b", text
        ):
            fail(f"{path.relative_to(SRC)} restored a duplicate RNG projection")

    forbidden_identities = (
        "?g_Rng@th095@@3URng@1@A",
        "?g_Rng2@th095@@3URng@1@A",
        "?g_Rng2@th095@@3VRng@1@A",
        "?g_Rng@EclExtended@th095@@3UExtendedRng@12@A",
        "?GetRandomF32@ExtendedRng@EclExtended@th095@@QAEMXZ",
    )
    for identity in forbidden_identities:
        if identity in manifest:
            fail(f"match manifest restored a retired RNG identity: {identity}")

    canonical_identities = {
        "?g_Rng@th095@@3VRng@1@A": 45,
        "?g_AnmAlternateRng@th095@@3VRng@1@A": 6,
    }
    for identity, count in canonical_identities.items():
        if manifest.count(identity) != count:
            fail(f"match manifest lost canonical RNG identities: {identity}")


def check_midi_output_owner() -> None:
    owner = (SRC / "Midi.hpp").read_text(encoding="utf-8")
    main_header = (SRC / "Main.hpp").read_text(encoding="utf-8")
    supervisor_runtime = (SRC / "SupervisorRuntime.hpp").read_text(
        encoding="utf-8"
    )
    main_body = (SRC / "Main.cpp").read_text(encoding="utf-8")
    manifest = (ROOT / "config" / "match-units.toml").read_text(
        encoding="utf-8"
    )

    if "class MidiOutput : MidiTimer" not in owner:
        fail("Midi.hpp lost the complete canonical MidiOutput owner")
    if "C_ASSERT(sizeof(MidiOutput) == 0x300);" not in owner:
        fail("Midi.hpp lost the canonical 0x300 MidiOutput layout")
    for retired in ("MidiRuntime.hpp", "MidiOutputApi.hpp"):
        if (SRC / retired).exists():
            fail(f"retired MIDI projection {retired} was restored")
    if '#include "Midi.hpp"' not in main_body or '#include "Midi.hpp"' in main_header:
        fail("Main must import the MIDI owner only in its implementation")
    if "class MidiOutput;" not in supervisor_runtime:
        fail("SupervisorRuntime must use a forward declaration of MidiOutput")
    for path, source in (("Main.hpp", main_header), ("Main.cpp", main_body),
                         ("SupervisorRuntime.hpp", supervisor_runtime)):
        if re.search(r"\b(?:class|struct)\s+(?:MidiOutput|MidiTimer|DummyMidiTimer)\s*[:{]", source):
            fail(f"{path} restored a private MIDI type definition")

    retired_identities = (
        "?ReadFileData@MidiOutput@th095@@QAEHHPAD@Z",
        "?StopPlayback@MidiOutput@th095@@QAEXXZ",
        "?ParseFile@MidiOutput@th095@@QAEHH@Z",
        "?Play@MidiOutput@th095@@QAEHXZ",
        "?SetFadeOut@MidiOutput@th095@@QAEHI@Z",
        "?UnprepareHeader@MidiOutput@th095@@QAEXPAUmidihdr_tag@@@Z",
    )
    for identity in retired_identities:
        if identity in manifest:
            fail(f"match manifest restored a legacy Main MIDI ABI: {identity}")

    canonical_identities = {
        "?ReadFileData@MidiOutput@th095@@QAE?AW4ZunResult@@HPBD@Z": 2,
        "?StopPlayback@MidiOutput@th095@@QAE?AW4ZunResult@@XZ": 6,
        "?ParseFile@MidiOutput@th095@@QAE?AW4ZunResult@@H@Z": 2,
        "?Play@MidiOutput@th095@@QAE?AW4ZunResult@@XZ": 2,
        "?SetFadeOut@MidiOutput@th095@@QAE?AW4ZunResult@@I@Z": 2,
        "?UnprepareHeader@MidiOutput@th095@@QAE?AW4ZunResult@@PAUmidihdr_tag@@@Z": 4,
    }
    for identity, count in canonical_identities.items():
        if manifest.count(identity) != count:
            fail(f"match manifest lost canonical MidiOutput ABI: {identity}")


def supervisor_header_source(name: str, overrides: dict[str, str] | None = None) -> str:
    """Resolve the one explicit primary-Supervisor declaration include."""
    changed = {} if overrides is None else overrides
    text = changed.get(name, (SRC / name).read_text(encoding="utf-8"))
    if name in ("Main.hpp", "SupervisorLifecycle.cpp"):
        if text.count('#include "SupervisorRuntime.hpp"') != 1:
            fail(f"{name} lost the canonical Supervisor declaration route")
        text += "\n" + changed.get("SupervisorRuntime.hpp", (SRC / "SupervisorRuntime.hpp").read_text(encoding="utf-8"))
    return text


def check_supervisor_declaration_owner(overrides: dict[str, str] | None = None) -> None:
    changed = {} if overrides is None else overrides
    for name in ("Main.hpp", "SupervisorLifecycle.cpp"):
        source = source_without_comments(changed.get(name, (SRC / name).read_text(encoding="utf-8")))
        if source.count('#include "SupervisorRuntime.hpp"') != 1:
            fail(f"{name} lost the canonical Supervisor declaration include")
        if re.search(r"\b(?:struct|class|union)\s+Supervisor\s*\{", source):
            fail(f"{name} restored a duplicate primary Supervisor declaration")
    owner = source_without_comments(changed.get("SupervisorRuntime.hpp", (SRC / "SupervisorRuntime.hpp").read_text(encoding="utf-8")))
    if owner.count("struct Supervisor\n{") != 1 or any(profile in owner for profile in PROFILE_NAMES):
        fail("primary Supervisor lost its single profile-independent declaration")
    for fact in ("Supervisor();", "~Supervisor();", "i32 loadingScreenState;",
                 "sizeof(Supervisor) == 0x7bc", "extern Supervisor g_Supervisor;"):
        if fact not in owner:
            fail(f"primary Supervisor lost its declaration contract: {fact}")
    main = changed.get("Main.cpp", (SRC / "Main.cpp").read_text(encoding="utf-8"))
    if "loadingVmsHaveBeenSetup" in owner + main:
        fail("primary Supervisor restored the old loading-state spelling")
    lifecycle = source_without_comments(changed.get("SupervisorLifecycle.cpp", (SRC / "SupervisorLifecycle.cpp").read_text(encoding="utf-8")))
    if len(re.findall(r"(?m)^\s*Supervisor\s+g_Supervisor\s*;", lifecycle)) != 1:
        fail("Supervisor lost its lifecycle-owned global definition")


def check_replay_scan_worker_owner(owner_text: str | None = None) -> None:
    owner = owner_text if owner_text is not None else (
        SRC / "ReplayScanWorker.hpp"
    ).read_text(encoding="utf-8")
    main_header = supervisor_header_source("Main.hpp")
    main_body = (SRC / "Main.cpp").read_text(encoding="utf-8")
    runtime_header = (SRC / "SupervisorRuntime.hpp").read_text(encoding="utf-8")
    lifecycle = supervisor_header_source("SupervisorLifecycle.cpp")
    worker_body = (SRC / "ReplayScanWorker.cpp").read_text(encoding="utf-8")
    anm_preload = (SRC / "AnmPreload.cpp").read_text(encoding="utf-8")
    manifest = (ROOT / "config" / "match-units.toml").read_text(
        encoding="utf-8"
    )

    canonical_layout = (
        "uintptr_t threadHandle;",
        "u32 threadId;",
        "volatile i32 exitSignal;",
        "volatile i32 active;",
        '#include "WorkerSignalAccess.hpp"',
        "u8 unknown010[4];",
        "WorkerCallback threadProc;",
        "typedef void (TH095_FASTCALL *WorkerCallback)(void *);",
        '#include "RuntimeAbi.hpp"',
        "sizeof(ReplayScanWorker) == 2 * sizeof(uintptr_t) + 16",
        "offsetof(ReplayScanWorker, threadHandle) == 0",
        "offsetof(ReplayScanWorker, threadId) == sizeof(uintptr_t)",
        "offsetof(ReplayScanWorker, exitSignal) == sizeof(uintptr_t) + 4",
        "offsetof(ReplayScanWorker, active) == sizeof(uintptr_t) + 8",
        "offsetof(ReplayScanWorker, unknown010) == sizeof(uintptr_t) + 12",
        "offsetof(ReplayScanWorker, threadProc) == sizeof(uintptr_t) + 16",
    )
    for declaration in canonical_layout:
        if declaration not in owner:
            fail(f"ReplayScanWorker owner lost canonical layout: {declaration}")

    if any(token in owner for token in PROFILE_NAMES):
        fail("worker owner restored a selected declaration/layout")
    if worker_body.count('#include "ReplayScanWorkerBehavior.inl"') != 1:
        fail("ReplayScanWorker.cpp must include the shared lifecycle once")
    for binding in ("ReplayScanWorkerWin32Emission.hpp", "ReplayScanWorkerWin32.hpp"):
        if worker_body.count(f'#include "{binding}"') != 1:
            fail(f"ReplayScanWorker.cpp lost the {binding} API binding")
    if re.search(r"ReplayScanWorker::(?:ReplayScanWorker|Stop|Start)\s*\(", worker_body):
        fail("ReplayScanWorker.cpp restored a duplicate lifecycle body")
    shared = (SRC / "ReplayScanWorkerBehavior.inl").read_text(encoding="utf-8")
    for token in ("BeginWorkerThread(this, argument)",
                  "WaitForSingleObject((HANDLE)this->threadHandle, 200) == WAIT_TIMEOUT",
                  "WriteWorkerSignal(this->exitSignal, 1);",
                  "WriteWorkerSignal(this->active, 0);", "Sleep(1);",
                  "this->threadProc = NULL;"):
        if token not in shared:
            fail(f"shared worker lifecycle lost target transition: {token}")
    if any(token in shared for token in PROFILE_NAMES):
        fail("shared worker lifecycle restored a profile branch")
    if "void RequestExit();" not in source_without_comments(owner):
        fail("canonical worker lost the shared exit request API")
    request_source = source_without_comments(shared)
    marker = "void ReplayScanWorker::RequestExit()"
    if marker not in request_source:
        fail("worker request lost its canonical implementation")
    request_body = braced_body_after(request_source, request_source.index(marker), marker)
    if re.sub(r"\s+", "", request_body) != "WriteWorkerSignal(this->exitSignal,1);":
        fail("worker request changed more than the exit handshake")
    for name, receiver in (("ReplayBrowser.cpp", "g_Supervisor"),
                           ("SceneSelectUpdate.cpp", "g_Supervisor")):
        source = source_without_comments((SRC / name).read_text(encoding="utf-8"))
        if f"{receiver}.replayScanWorker.RequestExit();" not in source:
            fail(f"{name} lost its real primary-worker request receiver")

    declarations: list[str] = []
    for path in SRC.rglob("*"):
        if path.suffix not in {".cpp", ".hpp", ".inl"}:
            continue
        text = path.read_text(encoding="utf-8")
        if re.search(r"\bstruct\s+ReplayScanWorker\b", text):
            declarations.append(path.relative_to(ROOT).as_posix())
    if declarations != ["src/ReplayScanWorker.hpp"]:
        fail(f"ReplayScanWorker declarations are not canonical: {declarations}")

    for path, text in (
        ("Main.hpp", main_header),
        ("SupervisorRuntime.hpp", runtime_header),
        ("SupervisorLifecycle.cpp", lifecycle),
        ("ReplayScanWorker.cpp", worker_body),
    ):
        if '#include "ReplayScanWorker.hpp"' not in text:
            fail(f"{path} no longer routes through the ReplayScanWorker owner")

    if "DIFFABLE_STATIC(ReplayScanWorker, g_SupervisorInputWorker);" not in main_body:
        fail("standalone Supervisor input worker lost canonical typed storage")
    if "ReplayScanWorker replayScanWorker;" not in main_header:
        fail("Main Supervisor lost the primary embedded ReplayScanWorker")
    if "ReplayScanWorker secondaryReplayScanWorker;" not in main_header:
        fail("Main Supervisor lost the distinct secondary ReplayScanWorker")
    if "ReplayScanWorker replayScanWorker;" not in lifecycle:
        fail("Supervisor lifecycle lost its canonical primary worker")
    if "ReplayScanWorker secondaryReplayScanWorker;" not in lifecycle:
        fail("Supervisor lifecycle lost its canonical secondary worker")

    retired_source_tokens = (
        "ReplayBrowserExitSignal",
        "g_ReplayBrowserExitSignal",
        "TH095_REPLAY_SCAN_WORKER_DEFINED",
        "TH095_REPLAY_WORKER_EXIT_SIGNAL",
        "SupervisorInputWorkerView",
        "SupervisorReplayScanWorkerView",
        "#define threadHandle handle",
    )
    source_corpus = "\n".join(
        path.read_text(encoding="utf-8")
        for path in SRC.rglob("*")
        if path.suffix in {".cpp", ".hpp", ".inl"}
    )
    for token in retired_source_tokens:
        if token in source_corpus:
            fail(f"retired ReplayScanWorker projection was restored: {token}")
    retired_field_uses = (
        "this->handle",
        "this->stopRequested",
        "worker->handle",
        "replayScanWorker.stopRequested",
        "replayScanStopRequested",
    )
    worker_corpus = "\n".join((worker_body, shared, main_body, anm_preload))
    for field_use in retired_field_uses:
        if field_use in worker_corpus:
            fail(f"worker logic restored a legacy field: {field_use}")

    retired_identities = (
        "?g_SupervisorInputWorker@th095@@3USupervisorInputWorkerView@1@A",
        "?Start@SupervisorInputWorkerView@th095@@QAEXP6IXPAX@Z0@Z",
        "?Stop@SupervisorInputWorkerView@th095@@QAEXXZ",
    )
    for identity in retired_identities:
        if identity in manifest:
            fail(f"match manifest restored a worker projection ABI: {identity}")
    canonical_identities = {
        "?g_SupervisorInputWorker@th095@@3UReplayScanWorker@1@A": 2,
        "?Start@ReplayScanWorker@th095@@QAEXP6IXPAX@Z0@Z": 3,
        "?Stop@ReplayScanWorker@th095@@QAEXXZ": 5,
    }
    for identity, count in canonical_identities.items():
        if manifest.count(identity) != count:
            fail(f"match manifest lost canonical ReplayScanWorker ABI: {identity}")



def check_game_configuration_owner(overrides: dict[str, str] | None = None) -> None:
    changed = {} if overrides is None else overrides
    owner = changed.get("GameConfiguration.hpp", (SRC / "GameConfiguration.hpp").read_text(encoding="utf-8"))
    main_header = supervisor_header_source("Main.hpp")
    main_body = source_without_comments(changed.get("Main.cpp", (SRC / "Main.cpp").read_text(encoding="utf-8")))
    runtime_header = changed.get("SupervisorRuntime.hpp", (SRC / "SupervisorRuntime.hpp").read_text(encoding="utf-8"))
    lifecycle = supervisor_header_source("SupervisorLifecycle.cpp")
    manifest = (ROOT / "config" / "match-units.toml").read_text(
        encoding="utf-8"
    )

    if any(name in owner for name in PROFILE_NAMES):
        fail("canonical GameConfiguration owner must be profile-independent")
    if re.search(r"\bGameConfiguration\s*\(", source_without_comments(owner)):
        fail("raw configuration images must not acquire Supervisor construction policy")
    required_layout = (
        "struct GameConfigOptions",
        "struct SerializedControllerMapping",
        "ControllerButtonMapping bindings[6];",
        "struct GameConfiguration",
        "u8 unknown06c[0x38];",
        "GameColorMode colorMode16bit;",
        "GameMusicMode musicMode;",
        "u8 controllerAssignments[3];",
        "u8 unknown0b7[0x0d];",
        "GameConfigOptions options;",
        "(sizeof(GameConfigOptions) == 4)",
        "(sizeof(SerializedControllerMapping) == 0x6c)",
        "(sizeof(GameConfiguration) == 0xc8)",
        "(offsetof(GameConfiguration, colorMode16bit) == 0xac)",
        "(offsetof(GameConfiguration, musicMode) == 0xad)",
        "(offsetof(GameConfiguration, controllerAssignments) == 0xb2)",
        "(offsetof(GameConfiguration, options) == 0xc4)",
    )
    for fact in required_layout:
        if fact not in owner:
            fail(f"GameConfiguration owner lost canonical layout: {fact}")

    canonical_types = ("GameConfigOptions", "SerializedControllerMapping")
    declarations: dict[str, list[str]] = {name: [] for name in canonical_types}
    configuration_declarations: list[str] = []
    for path in sorted(SRC.rglob("*")):
        if path.suffix not in {".cpp", ".hpp", ".inl"}:
            continue
        text = source_without_comments(path.read_text(encoding="utf-8"))
        relative = path.relative_to(ROOT).as_posix()
        for name in canonical_types:
            if re.search(rf"\b(?:struct|class)\s+{name}\s*\{{", text):
                declarations[name].append(relative)
        if re.search(r"\b(?:struct|class)\s+GameConfiguration\s*\{", text):
            configuration_declarations.append(relative)
    for name, locations in declarations.items():
        if locations != ["src/GameConfiguration.hpp"]:
            fail(f"{name} declarations are not canonical: {locations}")
    if configuration_declarations != ["src/GameConfiguration.hpp"]:
        fail(f"GameConfiguration declarations are not canonical: {configuration_declarations}")

    for path, text in (
        ("Main.hpp", main_header),
        ("SupervisorRuntime.hpp", runtime_header),
        ("SupervisorLifecycle.cpp", lifecycle),
    ):
        if '#include "GameConfiguration.hpp"' not in text:
            fail(f"{path} no longer routes through the GameConfiguration owner")
    for path, text in (
        ("Main.hpp", main_header),
        ("SupervisorRuntime.hpp", runtime_header),
    ):
        for name in ("GameConfiguration",) + canonical_types:
            if re.search(rf"\b(?:struct|class)\s+{name}\s*\{{", text):
                fail(f"{path} restored a private {name} declaration")

    construction = changed.get("SupervisorMemberConstruction.hpp", (SRC / "SupervisorMemberConstruction.hpp").read_text(encoding="utf-8"))
    if runtime_header.count('#include "SupervisorMemberConstruction.hpp"') != 1:
        fail("Supervisor lost its shared member-construction policy include")
    adapter_start = construction.find(
        "struct GameConfigurationConstructionAdapter : GameConfiguration"
    )
    if adapter_start < 0:
        fail("Supervisor lifecycle lost the named configuration construction adapter")
    adapter_body = braced_body_after(
        construction, adapter_start, "GameConfigurationConstructionAdapter"
    )
    if "Initialize();" not in adapter_body:
        fail("configuration construction adapter no longer invokes Initialize")
    forbidden_adapter_storage = re.compile(
        r"^\s*(?:u?int(?:8|16|32|64)_t|[ui](?:8|16|32|64)|char|short|int|long|"
        r"float|double|Game\w+|Controller\w+)\s+\w+(?:\s*\[.*?\])?\s*;",
        flags=re.MULTILINE,
    )
    if forbidden_adapter_storage.search(adapter_body):
        fail("configuration construction adapter acquired duplicate storage")
    if "(sizeof(GameConfigurationConstructionAdapter) == 0xc8)" not in construction:
        fail("configuration construction adapter lost its canonical size assertion")
    if "GameConfigurationConstructionAdapter config;" not in runtime_header:
        fail("Supervisor lost the shared construction-phase configuration member")
    if "using GameConfiguration::operator=;" not in construction:
        fail("Supervisor configuration lost loaded-image assignment")
    if any(profile in construction for profile in PROFILE_NAMES):
        fail("Supervisor configuration construction policy became profile-selected")

    retired_fields = ("unknown0b2", "unknown0b3", "unknown0b4")
    source_corpus = "\n".join((owner, main_header, main_body))
    for field in retired_fields:
        if field in source_corpus:
            fail(f"exact configuration logic restored a raw assignment field: {field}")
    wire = SRC / "GameConfigWireValues.hpp"
    bindings = explicit_enum(wire, "GameConfigBindingSlot", "GAME_CONFIG_BINDING_", list(range(6)))
    slot_indices = explicit_enum(wire, "ControllerInputSlotIndex", "CONTROLLER_INPUT_SLOT_", [0, 1, 2])
    assignments = explicit_enum(wire, "GameConfigControllerAssignment", "GAME_CONFIG_CONTROLLER_", [0, 1, 2])
    init_signature = "void GameConfiguration::Initialize()"
    for signature in (init_signature, "i32 Supervisor::LoadConfig("):
        start = main_body.find(signature)
        if start < 0:
            fail(f"could not find {signature} in Main.cpp")
        body = braced_body_after(main_body, start, signature)
        actual = re.findall(r"controllerMapping\.bindings\s*\[\s*(\w+)\s*\]", body)
        if actual != bindings:
            fail("Configuration import/export must use all six named mapping slots in wire order")
        if signature == init_signature:
            defaults = re.findall(r"controllerAssignments\s*\[\s*(\w+)\s*\]\s*=\s*(\w+)\s*;", body)
            if defaults != list(zip(slot_indices, assignments)):
                fail("GameConfiguration::Initialize lost canonical controller assignments")

    if manifest.count("?Initialize@GameConfiguration@th095@@QAEXXZ") != 5:
        fail("match manifest lost the canonical GameConfiguration Initialize ABI")



def check_supervisor_flags_owner(owner_text: str | None = None) -> None:
    owner = owner_text if owner_text is not None else (SRC / "SupervisorFlags.hpp").read_text(encoding="utf-8")
    main_header = supervisor_header_source("Main.hpp")
    runtime_header = (SRC / "SupervisorRuntime.hpp").read_text(encoding="utf-8")
    lifecycle = supervisor_header_source("SupervisorLifecycle.cpp")
    main_body = (SRC / "Main.cpp").read_text(encoding="utf-8")
    controller = (SRC / "Controller.cpp").read_text(encoding="utf-8")
    front_end = (SRC / "FrontEndLifecycle.cpp").read_text(encoding="utf-8")
    photo_front = (SRC / "PhotoFront.cpp").read_text(encoding="utf-8")
    photo_task = (SRC / "PhotoGameTask.cpp").read_text(encoding="utf-8")

    if any(name in owner for name in PROFILE_NAMES):
        fail("canonical SupervisorFlags owner must be profile-independent")
    required_layout = (
        "u32 usingHardwareTL : 1;",
        "u32 lockableBackbuffer : 1;",
        "u32 using32BitGraphics : 1;",
        "u32 speedhackDetected : 1;",
        "u32 d3dDeviceNeedsReset : 1;",
        "u32 forceExtraTimerStep : 1;",
        "u32 dummyMidiTimerEnabled : 1;",
        "u32 receivedCloseMsg : 1;",
        "u32 unknownBit8 : 1;",
        "u32 resultRestartActive : 1;",
        "u32 keyboardAvailable : 1;",
        "u32 controllerAvailable : 1;",
        "u32 restartPhotoGame : 1;",
        "u32 unknown13 : 19;",
        "(sizeof(SupervisorFlags) == 4)",
    )
    for fact in required_layout:
        if fact not in owner:
            fail(f"SupervisorFlags owner lost canonical layout: {fact}")

    clean_owner = source_without_comments(owner)
    if re.search(r"\bunion\b|\bstruct\s*\{|\bu32\s+raw\b|reinterpret_cast|scoreBackupPending", clean_owner):
        fail("Supervisor flags restored an overlay, raw alias, or unproved bit-8 role")

    declarations: list[str] = []
    for path in sorted(SRC.rglob("*")):
        if path.suffix not in {".cpp", ".hpp", ".inl"}:
            continue
        text = source_without_comments(path.read_text(encoding="utf-8"))
        if re.search(r"\b(?:struct|class)\s+SupervisorFlags\s*\{", text):
            declarations.append(path.relative_to(ROOT).as_posix())
    if declarations != ["src/SupervisorFlags.hpp"]:
        fail(f"SupervisorFlags must have one canonical declaration: {declarations}")


    for path, text in (
        ("Main.hpp", main_header),
        ("SupervisorRuntime.hpp", runtime_header),
        ("SupervisorLifecycle.cpp", lifecycle),
    ):
        if '#include "SupervisorFlags.hpp"' not in text:
            fail(f"{path} no longer routes through the SupervisorFlags owner")
        if re.search(r"\bstruct\s+SupervisorFlags\s*\{", text):
            fail(f"{path} restored a private SupervisorFlags declaration")

    retired_tokens = (
        "struct SupervisorLifecycleFlags",
        "SupervisorLifecycleFlagsSizeIs4",
        "u32 unknown9 : 1;",
    )
    canonical_corpus = "\n".join(
        (main_header, runtime_header, lifecycle)
    )
    for token in retired_tokens:
        if token in canonical_corpus:
            fail(f"canonical Supervisor flags restored retired debt: {token}")
    for fact in (
        "SupervisorFlags flags;",
        "flags.dummyMidiTimerEnabled = 1;",
        "flags.unknownBit8 = 1;",
    ):
        if fact not in lifecycle:
            fail(f"Supervisor lifecycle lost canonical flag use: {fact}")

    startup = source_without_comments((SRC / "SupervisorStartup.inl").read_text(encoding="utf-8"))
    path = "Main.cpp"
    text = source_without_comments((SRC / path).read_text(encoding="utf-8"))
    if '#include "SupervisorStartup.inl"' in text:
        text += startup
    if "g_Supervisor.flags.unknownBit8 = 0;" not in text or "scoreBackupPending" in text:
        fail(f"{path} restored an unproved bit-8 business name")
    for path in ("Background.cpp", "BackgroundLifecycle.cpp", "EnemyManagerUpdate.cpp"):
        text = source_without_comments((SRC / path).read_text(encoding="utf-8"))
        if any(name in text for name in ("BackgroundSupervisorFlagsView", "PhotoEnemySupervisorFlagsView")):
            fail(f"{path} restored a flags cast projection")
        if path != "Background.cpp" and "g_Supervisor.flags.resultRestartActive" not in text:
            fail(f"{path} lost its canonical bit-9 consumer")

    scene_state = (SRC / "SupervisorSceneState.inl").read_text(encoding="utf-8")
    consumer_facts = (
        (scene_state, "g_Supervisor.flags.resultRestartActive = 1;"),
        (controller, "g_Supervisor.flags.keyboardAvailable"),
        (controller, "g_Supervisor.flags.controllerAvailable"),
        (front_end, "g_Supervisor.flags.receivedCloseMsg != 0"),
        (photo_front, "g_Supervisor.flags.resultRestartActive != 0"),
        (photo_task, "g_Supervisor.flags.restartPhotoGame == 0"),
        (photo_task, "g_Supervisor.flags.resultRestartActive = 0;"),
    )
    for text, fact in consumer_facts:
        if fact not in text:
            fail(f"canonical Supervisor flag producer/consumer was lost: {fact}")
    if "g_FrontEndSupervisorFlags" in front_end or "TH095_FRONT_SUPERVISOR_FLAGS" in front_end:
        fail("front-end flag access restored a Supervisor alias")



def check_screenshot_bitmap_header_owner() -> None:
    owner = (SRC / "ScreenshotBitmapFileHeader.hpp").read_text(encoding="utf-8")
    main_header = supervisor_header_source("Main.hpp")
    runtime_header = (SRC / "SupervisorRuntime.hpp").read_text(encoding="utf-8")
    main_body = (SRC / "Main.cpp").read_text(encoding="utf-8")

    if any(name in owner for name in PROFILE_NAMES):
        fail("screenshot bitmap header owner must be profile-independent")
    required_layout = (
        "#pragma pack(push, 1)",
        "struct ScreenshotBitmapFileHeader",
        "u16 type;",
        "u32 size;",
        "u16 reserved1;",
        "u16 reserved2;",
        "u32 offBits;",
        "(sizeof(ScreenshotBitmapFileHeader) == 0x0e)",
        "(offsetof(ScreenshotBitmapFileHeader, size) == 0x02)",
        "(offsetof(ScreenshotBitmapFileHeader, reserved1) == 0x06)",
        "(offsetof(ScreenshotBitmapFileHeader, reserved2) == 0x08)",
        "(offsetof(ScreenshotBitmapFileHeader, offBits) == 0x0a)",
    )
    for fact in required_layout:
        if fact not in owner:
            fail(f"screenshot bitmap header lost serialized layout: {fact}")
    if re.search(r"\bBITMAPFILEHEADER\b", owner):
        fail("serialized screenshot header must not alias the host SDK ABI")

    declarations: list[str] = []
    for path in sorted(SRC.rglob("*")):
        if path.suffix not in {".cpp", ".hpp", ".inl"}:
            continue
        text = source_without_comments(path.read_text(encoding="utf-8"))
        if re.search(
            r"\bstruct\s+ScreenshotBitmapFileHeader\s*\{", text
        ):
            declarations.append(path.relative_to(ROOT).as_posix())
    if declarations != ["src/ScreenshotBitmapFileHeader.hpp"]:
        fail(f"screenshot bitmap header declarations are not canonical: {declarations}")

    for path, text in (
        ("Main.hpp", main_header),
        ("SupervisorRuntime.hpp", runtime_header),
    ):
        if '#include "ScreenshotBitmapFileHeader.hpp"' not in text:
            fail(f"{path} no longer routes through the screenshot header owner")
        if re.search(r"\bstruct\s+ScreenshotBitmapFileHeader\s*\{", text):
            fail(f"{path} restored a private screenshot header declaration")
        for layout_fact in (
            "ScreenshotBitmapFileHeader screenshotFileHeader;",
            "BITMAPINFOHEADER *screenshotInfoHeader;",
        ):
            if layout_fact not in text:
                fail(f"{path} lost distinct screenshot storage: {layout_fact}")

    producer_facts = (
        'this->screenshotFileHeader.type = *(u16 *)"BM";',
        "this->screenshotFileHeader.offBits = 0x36;",
        "this->screenshotFileHeader.size = this->screenshotFileHeader.offBits;",
        "this->screenshotFileHeader.size += widthBytes * 0x1e0;",
    )
    consumer_facts = (
        "FileSystem::WriteToOpenFile(&g_Supervisor.screenshotFileHeader,",
        "sizeof(g_Supervisor.screenshotFileHeader));",
    )
    path, text = ("Main.cpp", main_body)
    for fact in producer_facts + consumer_facts:
        if fact not in text:
            fail(f"{path} lost screenshot header producer/consumer: {fact}")



def check_game_window_startup_policy_owner(owner_text: str | None = None) -> None:
    main_header = (SRC / "Main.hpp").read_text(encoding="utf-8")
    main_body = (SRC / "Main.cpp").read_text(encoding="utf-8")

    canonical_fields = (
        "u8 startupPathDiffersFromExecutable;",
        "i32 savedScreenSaverActive;",
        "i32 savedLowPowerActive;",
        "i32 savedPowerOffActive;",
    )
    historical_fields = (
        "usesRelativePath",
        "screenSaveActive",
        "lowPowerActive",
        "powerOffActive",
    )
    owner_path = SRC / "GameWindow.hpp"
    owner = owner_path.read_text(encoding="utf-8") if owner_text is None else owner_text
    path, text = ("Main.hpp", main_header)
    if '#include "GameWindow.hpp"' not in text:
        fail(f"{path} no longer routes through the GameWindow owner")
    if re.search(r"\b(?:struct|class)\s+GameWindow\s*\{", text):
        fail(f"{path} restored a private GameWindow declaration")
    start = owner.find("struct GameWindow")
    if start < 0:
        fail("GameWindow.hpp lost the canonical GameWindow declaration")
    game_window = braced_body_after(owner, start, "GameWindow")
    if any(name in owner for name in PROFILE_NAMES):
        fail("GameWindow.hpp restored a profile-selected owner")
    for field in canonical_fields:
        if field not in game_window:
            fail(f"GameWindow.hpp lost canonical GameWindow startup state: {field}")
    for field in historical_fields:
        if re.search(rf"\b{field}\b", game_window):
            fail(f"GameWindow.hpp restored historical GameWindow field {field}")
    for anchor in (
        "#pragma pack(push, 4)",
        "#pragma pack(pop)",
        "HWND window;",
        "LARGE_INTEGER performanceFrequency;",
        "LARGE_INTEGER performanceStart;",
        "sizeof(HWND) == sizeof(void *)",
        "sizeof(LARGE_INTEGER) == 8",
        "sizeof(GameWindow) == sizeof(HWND) + 0x50",
        "offsetof(GameWindow, performanceFrequency) == sizeof(HWND) + 0x10",
        "offsetof(GameWindow, currentTimestamp) == sizeof(HWND) + 0x30",
    ):
        if anchor not in owner:
            fail(f"GameWindow.hpp lost native-width Windows layout anchor: {anchor}")

    path_facts = (
        "if (g_GameWindow.startupPathDiffersFromExecutable)",
        "g_GameWindow.startupPathDiffersFromExecutable = true;",
    )
    power_fields = (
        ("SCREENSAVE", "savedScreenSaverActive"),
        ("LOWPOWER", "savedLowPowerActive"),
        ("POWEROFF", "savedPowerOffActive"),
    )
    path, text = ("Main.cpp", main_body)
    for fact in path_facts:
        if fact not in text:
            fail(f"{path} lost startup-path mismatch protocol: {fact}")
    for action, field in power_fields:
        get_fact = (
            f"SystemParametersInfoA(SPI_GET{action}ACTIVE, 0, "
            f"&g_GameWindow.{field}, 0);"
        )
        disable_fact = (
            f"SystemParametersInfoA(SPI_SET{action}ACTIVE, 0, NULL, "
            "SPIF_SENDCHANGE);"
        )
        restore_fact = (
            f"SystemParametersInfoA(SPI_SET{action}ACTIVE, "
            f"g_GameWindow.{field}, NULL, SPIF_SENDCHANGE);"
        )
        for fact in (get_fact, disable_fact, restore_fact):
            if fact not in text:
                fail(f"{path} lost saved power-policy lifecycle: {fact}")
    for field in historical_fields:
        if re.search(rf"(?:\.|->){field}\b", text):
            fail(f"{path} restored historical GameWindow field {field}")

    for alias in (
        "#define startupPathDiffersFromExecutable",
        "#define savedScreenSaverActive",
        "#define savedLowPowerActive",
        "#define savedPowerOffActive",
    ):
        if alias in main_body:
            fail(f"Main.cpp restored GameWindow DIFFBUILD alias: {alias}")


def check_supervisor_viewport_configuration_owner() -> None:
    owner_path = SRC / "SupervisorViewportConfiguration.hpp"
    owner = owner_path.read_text(encoding="utf-8")
    slots_path = SRC / "SupervisorViewportSlot.hpp"
    slots = slots_path.read_text(encoding="utf-8")
    main_header = supervisor_header_source("Main.hpp")
    runtime_header = (SRC / "SupervisorRuntime.hpp").read_text(encoding="utf-8")
    viewport_source = (SRC / "SupervisorViewport.cpp").read_text(encoding="utf-8")
    background_source = (SRC / "Background.cpp").read_text(encoding="utf-8")
    anm_draw_source = (SRC / "AnmDrawCore.cpp").read_text(encoding="utf-8")
    lifecycle_source = supervisor_header_source("SupervisorLifecycle.cpp")

    if any(name in owner for name in PROFILE_NAMES):
        fail("canonical Supervisor viewport-configuration owner must be profile-independent")
    if any(name in slots for name in PROFILE_NAMES):
        fail("Supervisor viewport-slot domain must be profile-independent")
    explicit_enum(
        slots_path,
        "SupervisorViewportSlot",
        "SUPERVISOR_VIEWPORT_",
        [0, 1, 2],
    )

    owner_fields = (
        "Float3 cameraPosition;",
        "Float3 cameraLookAtOffset;",
        "Float3 cameraUp;",
        "Float3 cameraForward;",
        "Float3 cameraRight;",
        "Float3 cameraPositionOffset;",
        "f32 fieldOfView;",
        "D3DXMATRIX viewMatrix;",
        "D3DXMATRIX projectionMatrix;",
        "D3DVIEWPORT8 viewport;",
        "i32 unknown0e4;",
        "Float2 screenShakeOffset;",
    )
    for field in owner_fields:
        if field not in owner:
            fail(f"Supervisor viewport-configuration owner lost field: {field}")
    for overclaim in ("viewportMode", "anmViewportValue0", "anmViewportValue1"):
        if overclaim in owner:
            fail(f"Supervisor viewport owner restored unsupported field {overclaim}")

    declarations: list[str] = []
    for path in sorted(SRC.rglob("*")):
        if path.suffix not in {".cpp", ".hpp", ".inl"}:
            continue
        text = source_without_comments(path.read_text(encoding="utf-8"))
        if re.search(r"\bstruct\s+SupervisorViewportConfiguration\s*\{", text):
            declarations.append(path.relative_to(ROOT).as_posix())
    if declarations != ["src/SupervisorViewportConfiguration.hpp"]:
        fail(f"Supervisor viewport-configuration declarations are not canonical: {declarations}")

    canonical_storage = (
        "viewportConfigurations[SUPERVISOR_VIEWPORT_SLOT_COUNT]",
        "SupervisorViewportConfiguration *currentViewportConfiguration;",
        "i32 currentViewportIndex;",
        "u8 unknown3cc[0x28];",
        "ZunTimer timer;",
        "u8 unknown400[4];",
    )
    for path, text in (
        ("Main.hpp", main_header),
        ("SupervisorRuntime.hpp", runtime_header),
    ):
        if '#include "SupervisorViewportConfiguration.hpp"' not in text:
            fail(f"{path} no longer routes through the viewport-configuration owner")
        if '#include "ZunTimer.hpp"' not in text:
            fail(f"{path} no longer routes Supervisor +0x3F4 through ZunTimer")
        for fact in canonical_storage:
            if fact not in text:
                fail(f"{path} lost canonical Supervisor viewport storage: {fact}")
        for stale in (
            "unknown1e4[0x220]",
            "backgroundViewportConfigurations",
            "currentBackgroundViewport",
            "currentBackgroundViewportIndex",
        ):
            if stale in text:
                fail(f"{path} restored stale Supervisor viewport storage: {stale}")

    for path in SRC.rglob("*"):
        if path.suffix in {".cpp", ".hpp", ".inl"} and re.search(
                r"\bstruct\s+SupervisorViewportLifecycle\b", source_without_comments(path.read_text(encoding="utf-8"))):
            fail("retired Supervisor viewport construction adapter was restored")
    for fact in (
        '#include "ZunTimer.hpp"',
        "ZunTimer timer;",
        "offsetof(Supervisor, timer) == 0x3f4",
    ):
        if fact not in lifecycle_source:
            fail(f"SupervisorLifecycle lost canonical timer fact: {fact}")
    if "struct SupervisorTimerLifecycle" in lifecycle_source:
        fail("SupervisorLifecycle restored a duplicate timer declaration")

    check_anm_viewport_owner()

    viewport_facts = (
        "viewportConfigurations[SUPERVISOR_VIEWPORT_FULL_WINDOW].unknown0e4 = 1;",
        "viewportConfigurations[SUPERVISOR_VIEWPORT_PLAYFIELD].unknown0e4 = 0;",
        "configuration->screenShakeOffset.x",
        "configuration->screenShakeOffset.y",
        "this->currentViewportIndex = index;",
    )
    for fact in viewport_facts:
        if fact not in viewport_source:
            fail(f"SupervisorViewport lost canonical layout/protocol fact: {fact}")
    for fact in (
        "sizeof(SupervisorViewportConfiguration) == 0xf0",
        "offsetof(SupervisorViewportConfiguration, viewMatrix) == 0x4c",
        "offsetof(SupervisorViewportConfiguration, projectionMatrix) == 0x8c",
        "offsetof(SupervisorViewportConfiguration, viewport) == 0xcc",
        "offsetof(SupervisorViewportConfiguration, screenShakeOffset) == 0xe8",
    ):
        if fact not in owner:
            fail(f"viewport owner lost target layout assertion: {fact}")
    check_gameplay_viewport_owner()
    check_background_viewport_owner()
    for overclaim in ("viewportMode", "anmViewportValue0", "anmViewportValue1"):
        if overclaim in viewport_source or overclaim in background_source:
            fail(f"viewport implementation restored unsupported field {overclaim}")

    for fact in (
        "g_Supervisor.viewportConfigurations[SUPERVISOR_VIEWPORT_PLAYFIELD]",
        "g_Supervisor.currentViewportConfiguration",
        "configuration->screenShakeOffset.x",
        "configuration->screenShakeOffset.y",
        "this->currentViewportIndex = index;",
    ):
        if fact not in background_source:
            fail(f"Background lost canonical Supervisor viewport use: {fact}")
    for fact in (
        "g_Supervisor.currentViewportConfiguration->viewport.X",
        "g_Supervisor.currentViewportConfiguration->viewport.Y",
        "g_Supervisor.viewportConfigurations[SUPERVISOR_VIEWPORT_PLAYFIELD]",
    ):
        if fact not in anm_draw_source:
            fail(f"AnmDrawCore lost canonical Supervisor viewport use: {fact}")



def check_anm_viewport_owner(overrides: dict[str, str] | None = None) -> None:
    changed = {} if overrides is None else overrides
    source = source_without_comments(changed.get("AnmDrawCore.cpp", (SRC / "AnmDrawCore.cpp").read_text(encoding="utf-8")))
    if '#include "SupervisorRuntime.hpp"' not in source:
        fail("ANM viewport consumers lost the canonical Supervisor declaration")
    for retired in ("AnmBackgroundViewportView", "AnmCurrentBackgroundViewport"):
        if retired in source:
            fail(f"ANM viewport restored retired owner/getter {retired}")
    start = source.find("#define g_CurrentBackgroundViewport")
    end = source.find("static __forceinline u8 MixAnmColor", start)
    if start < 0 or end < 0 or any(profile in source[start:end] for profile in PROFILE_NAMES):
        fail("ANM viewport/camera aliases became profile-selected")
    groups: list[bool] = []
    for operation, expression in re.findall(
        r"^\s*#\s*(if|ifdef|ifndef|elif|else|endif)\b([^\n]*)", source[:start], re.MULTILINE
    ):
        selected = any(profile in expression for profile in PROFILE_NAMES)
        if operation in ("if", "ifdef", "ifndef"):
            groups.append(selected)
        elif operation == "elif" and groups:
            groups[-1] = groups[-1] or selected
        elif operation == "endif" and groups:
            groups.pop()
    if any(groups):
        fail("ANM viewport/camera aliases became profile-selected")
    block = re.sub(r"[\s\\]+", "", source[start:end])
    for binding in (
        "#defineg_CurrentBackgroundViewportg_Supervisor.currentViewportConfiguration",
        "#defineg_BackgroundCameraPosition(g_Supervisor.viewportConfigurations[SUPERVISOR_VIEWPORT_PLAYFIELD].cameraPosition)",
    ):
        if binding not in block:
            fail("ANM lost its active pointer or fixed PLAYFIELD camera binding")
    if re.search(r"(?:extern|DIFFABLE_STATIC)[^;]*(?:g_CurrentBackgroundViewport|g_BackgroundCameraPosition)", source):
        fail("ANM restored independent viewport/camera storage")
    for name, counts in (
        ("ProjectCameraFacingQuad", {"viewport": 2, "projectionMatrix": 2, "viewMatrix": 2, "cameraRight": 1}),
        ("Project3DQuad", {"viewport": 4, "projectionMatrix": 4, "viewMatrix": 4}),
    ):
        spelling = f"ZunResult AnmManager::{name}("
        if source.count(spelling) != 1:
            fail(f"ANM lost canonical projection consumer {name}")
        body = braced_body_after(source, source.index(spelling), name)
        if any(body.count("g_CurrentBackgroundViewport->" + field) != count for field, count in counts.items()):
            fail(f"ANM {name} lost active canonical viewport fields")
    for name, count in (("DrawMode6", 1), ("DrawMode7", 3)):
        spelling = f"ZunResult AnmManager::{name}("
        body = braced_body_after(source, source.index(spelling), name)
        if body.count("g_BackgroundCameraPosition") != count or "currentViewportConfiguration->cameraPosition" in body:
            fail(f"ANM {name} lost its fixed PLAYFIELD distance origin")


def check_gameplay_viewport_owner(overrides: dict[str, str] | None = None) -> None:
    changed = {} if overrides is None else overrides
    source = source_without_comments(changed.get("SupervisorViewport.cpp", (SRC / "SupervisorViewport.cpp").read_text(encoding="utf-8")))
    owner = source_without_comments(changed.get("SupervisorRuntime.hpp", (SRC / "SupervisorRuntime.hpp").read_text(encoding="utf-8")))
    if '#include "SupervisorRuntime.hpp"' not in source:
        fail("gameplay viewport lost its canonical parent include")
    if any(name in source for name in (*PROFILE_NAMES, "SupervisorViewportView", "GameplayViewportConfiguration")):
        fail("gameplay viewport restored a selected body or alternate owner")
    if "void ApplyGameplayViewport(SupervisorViewportConfiguration *configuration);" not in owner:
        fail("Supervisor lost its canonical gameplay viewport API")
    for name in ("InitializeViewports", "ApplyGameplayViewport", "ConfigureGameplayViewport"):
        if source.count(f"void Supervisor::{name}(") != 1:
            fail(f"gameplay viewport lost its canonical method owner: {name}")
    apply = braced_body_after(source, source.index("void Supervisor::ApplyGameplayViewport("), "ApplyGameplayViewport")
    x_store = "g_AnmManager->screenShakeOffset.x = configuration->screenShakeOffset.x;"
    y_store = "g_AnmManager->screenShakeOffset.y = configuration->screenShakeOffset.y;"
    if x_store not in apply or y_store not in apply or apply.index(x_store) > apply.index(y_store):
        fail("gameplay viewport lost ordered typed screen-shake publication")
    if apply.count("g_Supervisor.d3dDevice->SetTransform(") != 2 or "this->d3dDevice" in apply:
        fail("gameplay matrix application lost its global device binding")
    selection = braced_body_after(source, source.index("void Supervisor::ConfigureGameplayViewport("), "ConfigureGameplayViewport")
    ordered = (
        "this->currentViewportConfiguration = &this->viewportConfigurations[index];",
        "this->ApplyGameplayViewport(this->currentViewportConfiguration);",
        "this->d3dDevice->SetViewport(&this->currentViewportConfiguration->viewport);",
        "this->currentViewportIndex = index;",
    )
    if any(fact not in selection for fact in ordered) or [selection.index(fact) for fact in ordered] != sorted(selection.index(fact) for fact in ordered):
        fail("gameplay viewport lost receiver selection/application/publication order")
    initializer = braced_body_after(source, source.index("void Supervisor::InitializeViewports("), "InitializeViewports")
    if "this->" in initializer or "g_Supervisor.viewportConfigurations" not in initializer:
        fail("viewport initialization lost its global storage binding")


def check_background_viewport_owner(overrides: dict[str, str] | None = None) -> None:
    changed = {} if overrides is None else overrides
    source = source_without_comments(changed.get("Background.cpp", (SRC / "Background.cpp").read_text(encoding="utf-8")))
    owner = source_without_comments(changed.get("SupervisorRuntime.hpp", (SRC / "SupervisorRuntime.hpp").read_text(encoding="utf-8")))
    for retired in ("BackgroundSupervisorView", "BackgroundViewportConfigurationView", "TH095_BACKGROUND_SUPERVISOR", "TH095_BACKGROUND_CONFIGURE_RECEIVER", "g_BackgroundModeValue"):
        if retired in source:
            fail(f"Background viewport restored retired owner/alias {retired}")
    if '#include "SupervisorRuntime.hpp"' not in source or "void ApplyBackgroundViewport(SupervisorViewportConfiguration *configuration);" not in owner:
        fail("Background viewport lost its canonical Supervisor declaration/API")
    start = source.find("#define TH095_BACKGROUND_VIEWPORT0")
    end = source.find("f32 __stdcall CubicHermiteInterpolate", start)
    if start < 0 or end < 0 or any(profile in source[start:end] for profile in PROFILE_NAMES):
        fail("Background camera/current-pointer aliases became profile-selected")
    # A selector may open before the first alias and enclose the entire block.
    # Retain the dependency through #else/#elif until its matching #endif.
    groups: list[bool] = []
    for operation, expression in re.findall(
        r"^\s*#\s*(if|ifdef|ifndef|elif|else|endif)\b([^\n]*)",
        source[:start],
        re.MULTILINE,
    ):
        selected = any(profile in expression for profile in PROFILE_NAMES)
        if operation in ("if", "ifdef", "ifndef"):
            groups.append(selected)
        elif operation == "elif" and groups:
            groups[-1] = groups[-1] or selected
        elif operation == "endif" and groups:
            groups.pop()
    if any(groups):
        fail("Background camera/current-pointer aliases became profile-selected")
    aliases = {
        "g_BackgroundCameraPosition": "cameraPosition",
        "g_BackgroundCameraLookAt": "cameraLookAtOffset",
        "g_BackgroundCameraForward": "cameraForward",
        "g_BackgroundCameraUp": "cameraUp",
        "g_BackgroundCameraValue0": "cameraUp.x",
        "g_BackgroundCameraValue1": "cameraUp.y",
        "g_BackgroundCameraValue2": "cameraUp.z",
        "g_BackgroundWaveX": "cameraPositionOffset.x",
        "g_BackgroundWaveY": "cameraPositionOffset.z",
        "g_BackgroundFieldOfView": "fieldOfView",
    }
    for alias, field in aliases.items():
        if f"#define {alias} (TH095_BACKGROUND_VIEWPORT0.{field})" not in source[start:end]:
            fail(f"Background lost canonical camera field binding: {alias}")
    if "g_Supervisor.viewportConfigurations[SUPERVISOR_VIEWPORT_PLAYFIELD]" not in source[start:end] or "g_Supervisor.currentViewportConfiguration" not in source[start:end]:
        fail("Background lost its fixed camera slot or shared current pointer")
    if re.search(r"(?:DIFFABLE_STATIC|extern)[^;]*(?:g_BackgroundCamera|g_BackgroundWave|g_BackgroundFieldOfView|g_CurrentBackgroundViewport)", source):
        fail("Background restored independent camera/current-pointer storage")
    if "g_BackgroundFieldOfView = instruction->args[0].asFloat;" not in source:
        fail("Background FOV producer lost typed serialized-float publication")
    bodies = {}
    for name in ("ApplyBackgroundViewport", "ConfigureBackgroundViewport"):
        spelling = f"void Supervisor::{name}("
        if source.count(spelling) != 1:
            fail(f"Background viewport lost canonical method owner: {name}")
        body = braced_body_after(source, source.index(spelling), name)
        if any(profile in body for profile in PROFILE_NAMES):
            fail(f"Background viewport restored a selected method body: {name}")
        bodies[name] = body
    apply = bodies["ApplyBackgroundViewport"]
    for fact in ("configuration->fieldOfView", "30.0f", "1800.0f", "D3DXVec3Cross(", "&configuration->cameraLookAtOffset", "&configuration->cameraUp", "D3DXVec3Normalize(", "g_AnmManager->screenShakeOffset.x = configuration->screenShakeOffset.x;", "g_AnmManager->screenShakeOffset.y = configuration->screenShakeOffset.y;"):
        if fact not in apply:
            fail(f"Background projection lost proved source contract: {fact}")
    if apply.count("g_Supervisor.d3dDevice->SetTransform(") != 2 or "this->d3dDevice" in apply:
        fail("Background projection lost its global transform-device binding")
    selection = bodies["ConfigureBackgroundViewport"]
    ordered = ("this->currentViewportConfiguration = &this->viewportConfigurations[index];", "this->ApplyBackgroundViewport(this->currentViewportConfiguration);", "this->d3dDevice->SetViewport(&this->currentViewportConfiguration->viewport);", "this->currentViewportIndex = index;")
    if any(fact not in selection for fact in ordered) or [selection.index(fact) for fact in ordered] != sorted(selection.index(fact) for fact in ordered):
        fail("Background selection lost receiver publication/application/index order")


def check_screenshot_worker_token_owner() -> None:
    main_header = supervisor_header_source("Main.hpp")
    runtime_header = (SRC / "SupervisorRuntime.hpp").read_text(encoding="utf-8")
    lifecycle = supervisor_header_source("SupervisorLifecycle.cpp")
    main_body = (SRC / "Main.cpp").read_text(encoding="utf-8")

    for path, text in (
        ("Main.hpp", main_header),
        ("SupervisorRuntime.hpp", runtime_header),
    ):
        if "u32 screenshotWorkerToken;" not in text:
            fail(f"{path} lost canonical screenshot worker-token storage")
        if "u32 screenshotThread;" in text:
            fail(f"{path} restored the thread-object field claim")
        if "HANDLE screenshotWorkerToken" in text:
            fail(f"{path} widened the CRT worker token into a HANDLE claim")

    for fact in (
        "u32 screenshotWorkerToken;",
        "offsetof(Supervisor, screenshotWorkerToken) == 0x528",
        "ScreenshotBitmapFileHeader screenshotFileHeader;",
        "BITMAPINFOHEADER *screenshotInfoHeader;",
    ):
        if fact not in lifecycle:
            fail(f"SupervisorLifecycle lost screenshot-token layout fact: {fact}")
    if "unknown448[0x200]" in lifecycle:
        fail("SupervisorLifecycle restored an exact-only opaque screenshot slot")

    producer_consumer_facts = (
        '"SupervisorScreenshotWorker.inl"',
        "ClearScreenshotWorkerToken();",
        "while (ReadScreenshotWorkerToken(this) != 0)",
        "BeginScreenshotWorker();",
    )
    for fact in producer_consumer_facts:
        if fact not in main_body:
            fail(f"Main.cpp lost screenshot worker-token protocol: {fact}")
    binding = (SRC / "SupervisorScreenshotWorker.inl").read_text(encoding="utf-8")
    _, _, native = binding.partition("#else")
    publish = "WriteWorkerSignal(g_Supervisor.screenshotWorkerToken, 1);"
    launch = "_beginthread(ScreenshotCrtEntry, 0, NULL)"
    if "WriteWorkerSignal(g_Supervisor.screenshotWorkerToken, 0);" not in native:
        fail("native screenshot writer must release the busy token")
    if publish not in native or launch not in native or native.index(publish) > native.index(launch):
        fail("native screenshot worker must publish busy before launching its typed CRT entry")
    if re.search(r"(?:\.|->)screenshotThread\b", main_body + binding):
        fail("screenshot worker restored the thread-object field spelling")
    if "#define screenshotWorkerToken" in main_body:
        fail("Main.cpp restored the DIFFBUILD screenshot-token alias")



def check_supervisor_state_owner() -> None:
    owner_path = SRC / "SupervisorState.hpp"
    owner = owner_path.read_text(encoding="utf-8")
    main_header = supervisor_header_source("Main.hpp")
    runtime_header = (SRC / "SupervisorRuntime.hpp").read_text(encoding="utf-8")
    main_body = (SRC / "Main.cpp").read_text(encoding="utf-8")

    if any(name in owner for name in PROFILE_NAMES):
        fail("canonical SupervisorState owner must be profile-independent")
    explicit_enum(
        owner_path,
        "SupervisorState",
        "SUPERVISOR_STATE_",
        [1, 2, 3, 4, 6, 7, 8],
    )

    declarations: list[str] = []
    for path in sorted(SRC.rglob("*")):
        if path.suffix not in {".cpp", ".hpp", ".inl"}:
            continue
        text = source_without_comments(path.read_text(encoding="utf-8"))
        if re.search(r"\benum\s+SupervisorState\s*\{", text):
            declarations.append(path.relative_to(ROOT).as_posix())
    if declarations != ["src/SupervisorState.hpp"]:
        fail(f"SupervisorState declarations are not canonical: {declarations}")

    for path, text in (
        ("Main.hpp", main_header),
        ("SupervisorRuntime.hpp", runtime_header),
    ):
        if '#include "SupervisorState.hpp"' not in text:
            fail(f"{path} no longer routes through the SupervisorState owner")
        if re.search(r"\benum\s+SupervisorState\s*\{", text):
            fail(f"{path} restored a private SupervisorState declaration")
        for field_type in (
            "SupervisorState activeSceneState",
            "SupervisorState requestedSceneState",
            "SupervisorState previousActiveSceneState",
            "SupervisorState wantedState",
            "SupervisorState currentState",
            "SupervisorState previousState",
        ):
            if field_type in text:
                fail("bootstrap-capable scene-state storage must remain signed i32")
        for field in (
            "i32 activeSceneState;",
            "i32 requestedSceneState;",
            "i32 previousActiveSceneState;",
        ):
            if field not in text:
                fail(f"{path} lost canonical signed scene-handshake storage: {field}")
        for retired in ("wantedState", "currentState", "previousState"):
            if retired in text:
                fail(f"{path} restored retired scene-handshake name: {retired}")

    path, text = ("Main.cpp", main_body)
    for retired in ("wantedState", "currentState", "previousState"):
        if retired in text:
            fail(f"{path} restored retired scene-handshake access: {retired}")
    if "#define activeSceneState" in main_body:
        fail("Main.cpp restored DIFFBUILD scene-handshake aliases")

    for producer in (
        SRC / "FrontEndController.cpp",
        SRC / "PhotoGameTask.cpp",
        SRC / "ResultScreen.cpp",
    ):
        text = producer.read_text(encoding="utf-8")
        if "g_Supervisor.requestedSceneState" not in text:
            fail(f"{producer.name} lost canonical requested-scene publication")

    constants = (
        "SUPERVISOR_STATE_EXIT",
        "SUPERVISOR_STATE_FRONT_END",
        "SUPERVISOR_STATE_PHOTO_GAME",
        "SUPERVISOR_STATE_RESTART_PHOTO_GAME",
        "SUPERVISOR_STATE_ERROR",
        "SUPERVISOR_STATE_START_REPLAY",
        "SUPERVISOR_STATE_RETRY_PHOTO_GAME",
    )
    render_body = (SRC / "GameWindowRender.inl").read_text(encoding="utf-8")
    scene_state = (SRC / "SupervisorSceneState.inl").read_text(encoding="utf-8")
    path, text = ("Main.cpp", main_body)
    if '#include "GameWindowRender.inl"' in text:
        text += render_body
    if '#include "SupervisorSceneState.inl"' in text:
        text += scene_state
    for constant in constants:
        if constant not in text:
            fail(f"{path} lost canonical Supervisor state route: {constant}")



def check_supervisor_startup_phase_owner() -> None:
    owner_path = SRC / "SupervisorStartupState.hpp"
    owner = owner_path.read_text(encoding="utf-8")
    main_header = supervisor_header_source("Main.hpp")
    runtime_header = (SRC / "SupervisorRuntime.hpp").read_text(encoding="utf-8")
    main_body = (SRC / "Main.cpp").read_text(encoding="utf-8")

    if any(name in owner for name in PROFILE_NAMES):
        fail("canonical Supervisor startup-phase owner must be profile-independent")
    explicit_enum(
        owner_path,
        "SupervisorStartupPhase",
        "SUPERVISOR_STARTUP_PHASE_",
        [0, 1, 2],
    )
    if "sizeof(SupervisorStartupPhase) == 4" not in owner:
        fail("canonical Supervisor startup phase lost its four-byte ABI assertion")

    declarations: list[str] = []
    for path in sorted(SRC.rglob("*")):
        if path.suffix not in {".cpp", ".hpp", ".inl"}:
            continue
        text = source_without_comments(path.read_text(encoding="utf-8"))
        if re.search(r"\benum\s+SupervisorStartupPhase\s*\{", text):
            declarations.append(path.relative_to(ROOT).as_posix())
    if declarations != ["src/SupervisorStartupState.hpp"]:
        fail(f"Supervisor startup-phase declarations are not canonical: {declarations}")

    for path, text in (
        ("Main.hpp", main_header),
        ("SupervisorRuntime.hpp", runtime_header),
    ):
        if '#include "SupervisorStartupState.hpp"' not in text:
            fail(f"{path} no longer routes through the startup-phase owner")
        if "SupervisorStartupPhase startupThreadState;" not in text:
            fail(f"{path} lost the canonical startupThreadState type")
        if "i32 startupThreadState;" in text:
            fail(f"{path} restored integer-only startup phase storage")

    constants = (
        "SUPERVISOR_STARTUP_PHASE_IDLE",
        "SUPERVISOR_STARTUP_PHASE_RUNNING",
        "SUPERVISOR_STARTUP_PHASE_FAILED",
    )
    render_body = (SRC / "GameWindowRender.inl").read_text(encoding="utf-8")
    added_body = (SRC / "SupervisorAddedCallback.inl").read_text(encoding="utf-8")
    startup_body = (SRC / "SupervisorStartup.inl").read_text(encoding="utf-8")
    path, text = ("Main.cpp", main_body)
    if '#include "GameWindowRender.inl"' in text:
        text += render_body
    if '#include "SupervisorAddedCallback.inl"' in text:
        text += added_body
    if '#include "SupervisorStartup.inl"' in text:
        text += startup_body
    for constant in constants:
        if constant not in text:
            fail(f"{path} lost canonical Supervisor startup phase: {constant}")
    if "TH095_SUPERVISOR_STARTUP_" in main_body:
        fail("Main.cpp restored profile-selected startup numeric aliases")



def check_supervisor_fog_cache_owner() -> None:
    owner_path = SRC / "SupervisorFogState.hpp"
    owner = owner_path.read_text(encoding="utf-8")
    main_header = supervisor_header_source("Main.hpp")
    runtime_header = (SRC / "SupervisorRuntime.hpp").read_text(encoding="utf-8")
    main_body = (SRC / "Main.cpp").read_text(encoding="utf-8")

    if any(name in owner for name in PROFILE_NAMES):
        fail("canonical Supervisor fog-cache owner must be profile-independent")
    explicit_enum(
        owner_path,
        "SupervisorFogCacheState",
        "SUPERVISOR_FOG_CACHE_",
        [0, 1, 0xFF],
    )
    if "sizeof(SupervisorFogCacheState) == 4" not in owner:
        fail("canonical Supervisor fog cache lost its four-byte ABI assertion")

    declarations: list[str] = []
    for path in sorted(SRC.rglob("*")):
        if path.suffix not in {".cpp", ".hpp", ".inl"}:
            continue
        text = source_without_comments(path.read_text(encoding="utf-8"))
        if re.search(r"\benum\s+SupervisorFogCacheState\s*\{", text):
            declarations.append(path.relative_to(ROOT).as_posix())
    if declarations != ["src/SupervisorFogState.hpp"]:
        fail(f"Supervisor fog-cache declarations are not canonical: {declarations}")

    for path, text in (
        ("Main.hpp", main_header),
        ("SupervisorRuntime.hpp", runtime_header),
    ):
        if '#include "SupervisorFogState.hpp"' not in text:
            fail(f"{path} no longer routes through the fog-cache owner")
        if "SupervisorFogCacheState fogState;" not in text:
            fail(f"{path} lost the canonical fogState type")
        if "i32 fogState;" in text:
            fail(f"{path} restored integer-only fog-cache storage")

    constants = (
        "SUPERVISOR_FOG_CACHE_DISABLED",
        "SUPERVISOR_FOG_CACHE_ENABLED",
        "SUPERVISOR_FOG_CACHE_INVALID",
    )
    render_body = (SRC / "GameWindowRender.inl").read_text(encoding="utf-8")
    path, text = ("Main.cpp", main_body)
    if '#include "GameWindowRender.inl"' in text:
        text += render_body
    for constant in constants:
        if constant not in text:
            fail(f"{path} lost canonical Supervisor fog-cache state: {constant}")
    if "TH095_SUPERVISOR_FOG_" in main_body:
        fail("Main.cpp restored profile-selected fog numeric aliases")



def check_front_end_timer_owner() -> None:
    path = SRC / "FrontEndController.cpp"
    text = source_without_comments(path.read_text(encoding="utf-8"))

    header = source_without_comments(
        (SRC / "FrontEndController.hpp").read_text(encoding="utf-8")
    )
    if any(name in text or name in header for name in (
        "FrontEndControllerUpdateView", "FrontEndTimerView", "ResultScreenTimer",
    )):
        fail("FrontEnd controller restored a duplicate timer or update view")
    for declaration in ("ZunTimer stateTimer;", "ZunTimer animationTimer;"):
        if header.count(declaration) != 1:
            fail(f"FrontEnd controller timer declaration drifted: {declaration}")

    reset_body = function_body(
        SRC / "FrontEndTimer.hpp",
        "static __forceinline void FrontEndResetTimer(ZunTimer *timer)",
    )
    reset_statements = (
        "timer->current = 0;",
        "timer->subFrame = 0.0f;",
        "timer->previous = -999999;",
    )
    reset_positions = [reset_body.find(statement) for statement in reset_statements]
    if any(position < 0 for position in reset_positions):
        fail("FrontEnd timer reset helper lost a target-observed store")
    if reset_positions != sorted(reset_positions):
        fail("FrontEnd timer reset helper lost target-observed store order")
    if text.count("FrontEndResetTimer(&this->stateTimer);") != 11:
        fail("FrontEnd state-timer reset consumers drifted from the shared helper")
    help_menu = source_without_comments((SRC / "HelpMenu.cpp").read_text(encoding="utf-8"))
    if help_menu.count("FrontEndResetTimer(&this->stateTimer);") != 4:
        fail("Help menu lost the shared state-timer reset")
    if ".stateTimer.Reset()" in text or "stateTimer.Reset()" in help_menu:
        fail("FrontEnd controller restored profile-sensitive ZunTimer::Reset calls")
    if text.count("this->stateTimer.Tick();") != 1:
        fail("FrontEnd state timer lost its canonical Tick consumer")
    if text.count("this->animationTimer.Tick();") != 1:
        fail("FrontEnd animation timer lost its canonical Tick consumer")


def check_scene_select_front_end_prefix_owner(
    scene_update_text: str | None = None,
    owner_text: str | None = None,
) -> None:
    owner = source_without_comments(
        owner_text if owner_text is not None
        else (SRC / "FrontEndController.hpp").read_text(encoding="utf-8")
    )
    for marker in (
        "ZunTimer stateTimer;", "ZunTimer animationTimer;",
        "AnmLoaded *versionBadgeAnm;", "ResultScreenReplayCursor secondaryCursor;",
        "offsetof(FrontEndController, versionBadgeAnm) == 0x04",
        "offsetof(FrontEndController, secondaryCursor) == 0xf8",
    ):
        if marker not in owner:
            fail(f"Front-end controller lost shared Scene Select field: {marker}")
    update = source_without_comments(
        scene_update_text if scene_update_text is not None
        else (SRC / "SceneSelectUpdate.cpp").read_text(encoding="utf-8")
    )
    if "SceneSelectUpdateView" in update:
        fail("Scene Select restored a separate update layout")
    if (update.count("FrontEndResetTimer(&view->stateTimer);") != 1 or
        update.count("FrontEndResetTimer(&this->stateTimer);") != 2 or
        "stateTimer.Reset();" in update):
        fail("Scene Select lost its shared state-timer reset")


def check_scene_select_best_shot_record_access(
    update_text: str | None = None,
) -> None:
    body = source_without_comments(
        update_text if update_text is not None
        else (SRC / "SceneSelectUpdate.cpp").read_text(encoding="utf-8")
    )
    for field in ("comment", "componentsLoaded", "width", "height"):
        if f"].{field}" not in body:
            fail(f"Scene Select lost typed best-shot {field} access")
    if any(raw in body for raw in (
        "0x316c", "0x316e", "0x3178", "0x31c9",
        "TH095_SCENE_BEST_SHOT_",
    )):
        fail("Scene Select restored raw best-shot record access")
    for name, field in (
        ("SceneBestShot.cpp", "componentsLoaded"),
        ("ScenePreview.cpp", "width"),
        ("ScenePreview.cpp", "height"),
    ):
        body = source_without_comments((SRC / name).read_text(encoding="utf-8"))
        if f"bestShotRecords[" not in body or f"].{field}" not in body:
            fail(f"{name} lost independent best-shot record evidence")


def check_scene_select_color_interpolation_owner(
    update_text: str | None = None,
) -> None:
    body = source_without_comments(
        update_text if update_text is not None
        else (SRC / "SceneSelectUpdate.cpp").read_text(encoding="utf-8")
    )
    if body.count("->SetColor1Interpolation(") != 4:
        fail("Scene Select lost one of four shared VM color-interpolation calls")
    if any(proxy in body for proxy in (
        "SceneSelectColorInterpolationView", "AnmVmColorInterpolationView",
    )):
        fail("Scene Select restored a color-interpolation proxy")


def check_scene_select_cursor_count_owner(
    result_header_text: str | None = None,
    cursor_header_text: str | None = None,
) -> None:
    header = source_without_comments(
        result_header_text
        if result_header_text is not None
        else (SRC / "ResultScreen.hpp").read_text(encoding="utf-8")
    )
    if '#include "ResultScreenReplayCursor.hpp"' not in header:
        fail("ResultScreen.hpp lost the canonical cursor include")
    if re.search(r"\b(?:struct|class)\s+ResultScreenReplayCursor\s*[{:]", header):
        fail("ResultScreen.hpp restored a duplicate cursor declaration")
    cursor = source_without_comments(
        cursor_header_text
        if cursor_header_text is not None
        else (SRC / "ResultScreenReplayCursor.hpp").read_text(encoding="utf-8")
    )
    if "void SetCount(i32 value) { this->count = value; }" not in cursor:
        fail("canonical cursor lost the shared cursor-count operation")
    if any(token in cursor for token in (
        "TH095_MATCH_EXACT", "DIFFBUILD", "compilerStorage", "Global.hpp",
    )):
        fail("canonical cursor restored profile or platform dependencies")
    body = source_without_comments(
        (SRC / "ResultScreen.cpp").read_text(encoding="utf-8")
    )
    if body.count('#include "ResultScreenReplayCursor.inl"') != 1:
        fail("ResultScreen.cpp lost the shared cursor implementation")
    for method in ("Move", "Push", "Pop"):
        if f"ResultScreenReplayCursor::{method}(" in body:
            fail(f"ResultScreen.cpp restored a duplicate cursor {method} body")
    body = source_without_comments((SRC / "SceneSelectUpdate.cpp").read_text(encoding="utf-8"))
    for marker in (
        "this->groupCursor.SetCount(",
        "this->sceneCursors[initialCursorIndex].SetCount(",
    ):
        if marker not in body:
            fail(f"Scene Select lost a cursor-count consumer: {marker}")
    if "SceneSelectCursorCountSetterView" in body:
        fail("Scene Select restored its duplicate cursor-count view")


def check_front_end_version_badge_owner(owner_text: str | None = None) -> None:
    header = source_without_comments(
        owner_text if owner_text is not None
        else (SRC / "FrontEndController.hpp").read_text(encoding="utf-8")
    )
    table = source_without_comments((SRC / "SceneMenuVmIds.hpp").read_text(encoding="utf-8"))
    for marker in (
        "SceneAnmVmIdArray vmIds;", "AnmVmIdStorage previewTextVmIds[3];",
        "AnmVmIdStorage versionBadgeVm;", "offsetof(FrontEndController, vmIds) == 0xbf4",
        "offsetof(FrontEndController, ownedMissionMessageData)",
        "offsetof(FrontEndController, previewTextVmIds) == 0xe94",
        "offsetof(FrontEndController, versionBadgeVm) == 0x6100",
    ):
        if marker not in header:
            fail(f"FrontEnd controller lost menu VM storage: {marker}")
    if "COUNT = 0x9a" not in table or "AnmVmIdStorage values[COUNT];" not in table:
        fail("the menu VM table no longer ends before the mission data pointer")
    if any(token in table for token in PROFILE_NAMES):
        fail("the menu VM table became profile-selected")
    scene = source_without_comments((SRC / "SceneSelect.hpp").read_text(encoding="utf-8"))
    if "struct SceneSelectControllerView" in scene or "SceneAnmVmIdArray vmIds;" in scene:
        fail("SceneSelect.hpp restored the controller overlay")

    slots = dict(enum_entries(SRC / "AnmResourceSlot.hpp", "AnmResourceSlot", "ANM_RESOURCE_SLOT_"))
    lifecycle = source_without_comments((SRC / "FrontEndLifecycle.cpp").read_text(encoding="utf-8"))
    preload = (r'versionBadgeAnm\s*=\s*g_AnmManager->'
               r'PreloadAnm\(ANM_RESOURCE_SLOT_TITLE_VERSION,\s*"title_v\.anm"\);')
    if (slots.get("ANM_RESOURCE_SLOT_TITLE_VERSION") != 12 or not re.search(preload, lifecycle) or
            "ReleaseAnm(ANM_RESOURCE_SLOT_TITLE_VERSION);" not in lifecycle):
        fail("FrontEnd must acquire and release the version badge in its own preload slot")
    asset = SRC / "TitleVersionAnm.hpp"
    explicit_enum(asset, "TitleVersionAnmScript", "TITLE_VERSION_ANM_SCRIPT_", [0])
    explicit_enum(asset, "TitleVersionAnmInterrupt", "TITLE_VERSION_ANM_", [1, 2, 3])
    labels = {
        "TITLE_VERSION_ANM_FADE_OUT": 1,
        "TITLE_VERSION_ANM_RESTORE_MAIN_MENU": 2,
        "TITLE_VERSION_ANM_DIM_IN_SUBMENU": 3,
    }
    if dict(enum_entries(asset, "TitleVersionAnmInterrupt", "TITLE_VERSION_ANM_")) != labels:
        fail("title_v.anm version-badge interrupt meanings must retain their file-local IDs")
    controller = source_without_comments((SRC / "FrontEndController.cpp").read_text(encoding="utf-8"))
    creation = (r"versionBadgeVm\s*=\s*this->versionBadgeAnm->"
                r"CreateVm\(TITLE_VERSION_ANM_SCRIPT_BADGE,\s*ANM_DRAW_LAYER_FIRST_FULL_WINDOW\);")
    if len(re.findall(creation, controller)) != 3:
        fail("FrontEnd coordinator lost a version-badge creation")
    if controller.count("versionBadgeVm.SetInterrupt(TITLE_VERSION_ANM_FADE_OUT);") != 2:
        fail("FrontEnd game and replay handoffs must both fade the version badge")
    submenus = ("SceneSelectUpdate.cpp", "ReplayBrowser.cpp", "OptionsMenu.cpp",
                "MusicRoom.cpp", "HelpMenu.cpp")
    for name in submenus:
        body = source_without_comments((SRC / name).read_text(encoding="utf-8"))
        calls = re.findall(r"versionBadgeVm\.SetInterrupt\(([^)]+)\);", body)
        if calls != ["TITLE_VERSION_ANM_DIM_IN_SUBMENU", "TITLE_VERSION_ANM_RESTORE_MAIN_MENU"]:
            fail(f"{name} must dim the version badge at entry and restore it on return")


def check_front_end_requested_state_owner(
    controller_text: str | None = None,
    scene_update_text: str | None = None,
) -> None:
    header_path = SRC / "FrontEndGlobals.hpp"
    expected = [
        ("FRONT_END_REQUESTED_STATE_INITIALIZE", 0),
        ("FRONT_END_REQUESTED_STATE_MAIN_MENU", 1),
        ("FRONT_END_REQUESTED_STATE_SCENE_SELECT", 2),
        ("FRONT_END_REQUESTED_STATE_REPLAY_BROWSER", 3),
        ("FRONT_END_REQUESTED_STATE_EXIT", 4),
        ("FRONT_END_REQUESTED_STATE_START_GAME", 5),
        ("FRONT_END_REQUESTED_STATE_START_REPLAY", 6),
        ("FRONT_END_REQUESTED_STATE_OPTIONS", 7),
        ("FRONT_END_REQUESTED_STATE_MUSIC_ROOM", 8),
        ("FRONT_END_REQUESTED_STATE_HELP", 9),
    ]
    if enum_entries(
        header_path, "FrontEndRequestedState", "FRONT_END_REQUESTED_STATE_"
    ) != expected:
        fail("FrontEnd requested-state domain lost its explicit 0..9 mapping")
    header = source_without_comments(header_path.read_text(encoding="utf-8"))
    first_conditional = header.find("#if")
    if first_conditional >= 0 and header.index("enum FrontEndRequestedState") > first_conditional:
        fail("FrontEnd requested-state enum became profile-selected")
    if re.search(r"^\s*#\s*define\s+FRONT_END_REQUESTED_STATE_", header, re.MULTILINE):
        fail("FrontEnd requested-state numeric macros returned")

    controller_path = SRC / "FrontEndController.cpp"
    controller = source_without_comments(
        controller_text
        if controller_text is not None
        else controller_path.read_text(encoding="utf-8")
    )
    owner = source_without_comments(
        (SRC / "FrontEndController.hpp").read_text(encoding="utf-8")
    )
    if owner.count("FrontEndRequestedState requestedState;") != 1:
        fail("FrontEnd coordinator lost its shared requested-state type")
    if "i32 requestedState;" in controller or "i32 requestedState;" in owner:
        fail("FrontEnd coordinator restored integer requested-state storage")
    if "TH095_FRONT_END_REQUESTED_STATE_" in controller:
        fail("FrontEnd coordinator restored selected requested-state aliases")
    if "switch (this->requestedState)" not in controller:
        fail("FrontEnd coordinator lost its requested-state dispatcher")
    for name, _ in expected:
        if f"case {name}:" not in controller:
            fail(f"FrontEnd coordinator lost named dispatch for {name}")
    for name in (
        "MAIN_MENU", "SCENE_SELECT", "REPLAY_BROWSER", "EXIT",
        "START_REPLAY", "OPTIONS", "MUSIC_ROOM", "HELP",
    ):
        if f"this->requestedState = FRONT_END_REQUESTED_STATE_{name};" not in controller:
            fail(f"FrontEnd coordinator lost named publication for {name}")

    dismiss = "TITLE_ANM_INTERRUPT_DISMISS_FOR_GAMEPLAY"
    publications = re.findall(
        rf"SetInterrupt\(\s*this->vmIds\[locals\.(\w+)\],\s*{dismiss}\);", controller
    )
    if (not re.search(rf"\b{dismiss}\s*=\s*1\s*[,}}]", controller) or
            publications != ["gameInterruptIndex", "replayInterruptIndex"]):
        fail("both gameplay handoffs must dismiss the title VM table with label 1")

    scene_update = source_without_comments(
        scene_update_text if scene_update_text is not None
        else (SRC / "SceneSelectUpdate.cpp").read_text(encoding="utf-8")
    )
    if "i32 requestedState;" in scene_update:
        fail("Scene Select restored integer requested-state storage")
    for state in ("START_GAME", "MAIN_MENU"):
        if f"this->requestedState = FRONT_END_REQUESTED_STATE_{state};" not in scene_update:
            fail(f"Scene Select lost named {state} publication")

    explicit_enum(controller_path, "TitleMenuChoice", "TITLE_MENU_", list(range(7)))
    signature = "ChainCallbackResult FrontEndController::UpdateMainMenu()"
    start = controller.find(signature)
    if start < 0:
        fail("FrontEnd coordinator lost its title-menu update")
    reject_numeric_cases(braced_body_after(controller, start, signature), signature)


def check_front_end_flags_owner(
    controller_text: str | None = None,
    scene_update_text: str | None = None,
) -> None:
    header_path = SRC / "FrontEndGlobals.hpp"
    header = source_without_comments(header_path.read_text(encoding="utf-8"))
    match = re.search(r"\bstruct\s+FrontEndControllerFlagBits\s*\{([^}]*)\}", header)
    if match is None:
        fail("FrontEnd controller lost its shared flag-bit owner")
    fields = re.findall(r"\bu32\s+(\w+)\s*:\s*(\d+)\s*;", match.group(1))
    if fields != [
        ("titleLoadIncomplete", "1"),
        ("titleLoadFailed", "1"),
        ("previewPending", "1"),
        ("showRates", "1"),
        ("sceneDetailsVisible", "1"),
        ("assetLoadStopRequested", "1"),
        ("unknownFlagBits6", "26"),
    ]:
        fail("FrontEnd controller flag positions or unknown ranges drifted")
    first_conditional = header.find("#if")
    if first_conditional >= 0 and match.start() > first_conditional:
        fail("FrontEnd controller flag owner became profile-selected")
    if "sizeof(FrontEndControllerFlagBits) == 4" not in header:
        fail("FrontEnd controller flag owner lost its four-byte assertion")

    controller = source_without_comments(
        controller_text
        if controller_text is not None
        else (SRC / "FrontEndController.cpp").read_text(encoding="utf-8")
    )
    owner = source_without_comments(
        (SRC / "FrontEndController.hpp").read_text(encoding="utf-8")
    )
    if owner.count("FrontEndControllerFlagBits flagBits;") != 1:
        fail("FrontEnd coordinator lost its shared flag-bit field")
    if controller.count("this->flagBits.titleLoadFailed") != 1:
        fail("FrontEnd coordinator lost its named load-failure consumer")
    if "this->titleLoadFailed" in controller or "unknownFlags2" in controller:
        fail("FrontEnd coordinator restored its selected local bitfield")
    if "offsetof(FrontEndController, flagBits) == 0x6120" not in owner:
        fail("FrontEnd coordinator lost its flag-word offset assertion")

    consumers = {
        "FrontEndLifecycle.cpp": (
            "flagBits.titleLoadIncomplete = 1",
            "flagBits.titleLoadIncomplete = 0",
            "flagBits.titleLoadFailed = 1",
        ),
        "SceneSelectUpdate.cpp": (
            "flagBits.previewPending = 1",
            "flagBits.showRates = 1 - this->flagBits.showRates",
            "flagBits.assetLoadStopRequested = 1",
        ),
        "SceneControllerDraw.cpp": ("flagBits.showRates",),
        "SceneSelectAssets.cpp": ("flagBits.assetLoadStopRequested",),
    }
    for name, markers in consumers.items():
        body = source_without_comments((SRC / name).read_text(encoding="utf-8"))
        owner = body
        if name == "SceneSelectAssets.cpp" and "FrontEndController *view;" not in body:
            fail("asset worker lost its actual controller receiver")
        if '#include "FrontEndController.hpp"' in body:
            owner = (SRC / "FrontEndController.hpp").read_text(encoding="utf-8")
        if "FrontEndControllerFlagBits flagBits;" not in owner:
            fail(f"{name} lost shared FrontEnd flag-bit storage")
        for marker in markers:
            if marker not in body:
                fail(f"{name} lost a named FrontEnd flag producer/consumer: {marker}")

    scene_update = source_without_comments(
        scene_update_text if scene_update_text is not None
        else (SRC / "SceneSelectUpdate.cpp").read_text(encoding="utf-8")
    )
    if "FrontEndControllerFlagBits flagBits;" in scene_update:
        fail("Scene Select restored a local flag-bit declaration")
    for field in ("previewPending", "assetLoadStopRequested", "sceneDetailsVisible"):
        for value in (0, 1):
            if f"this->flagBits.{field} = {value};" not in scene_update:
                fail(f"Scene Select lost named {field} = {value} transition")
    if re.search(r"(?:view|this)->flags\s*(?:\|=|&=)", scene_update):
        fail("Scene Select restored raw front-end flag masks")


def check_front_end_scene_queue_owner(controller_text: str | None = None) -> None:
    queue_fields = (
        ("selectionQueue", "6128"),
        ("loadedSceneQueue", "6170"),
        ("groupPreviewDataQueue", "61b8"),
        ("groupPreviewSizeQueue", "6200"),
        ("scenePreviewDataQueue", "6248"),
        ("scenePreviewSizeQueue", "6290"),
        ("groupPreviewQueue", "62d8"),
        ("scenePreviewQueue", "6320"),
        ("loadedGroupQueue", "6368"),
    )
    owner = source_without_comments((SRC / "FrontEndController.hpp").read_text(encoding="utf-8"))
    actual = re.findall(r"\b(SceneValueQueue|ScenePreviewDataQueue)\s+(\w+)\s*;", owner)
    expected = [
        ("ScenePreviewDataQueue" if field in ("groupPreviewDataQueue", "scenePreviewDataQueue")
         else "SceneValueQueue", field)
        for field, _ in queue_fields
    ]
    if actual != expected:
        fail("FrontEnd controller lost the ordered nine-queue layout")
    for field, offset in (*queue_fields, ("faceAssetQueue", "63b0"), ("pendingTextures", "63cc")):
        if f"offsetof(FrontEndController, {field}) == 0x{offset}" not in owner:
            fail(f"FrontEnd controller lost the {field} offset assertion")
    if "SceneFaceAssetQueue faceAssetQueue;" not in owner:
        fail("FrontEnd controller lost its post-queue history")
    if "FrontEndPendingTextureData pendingTextures;" not in owner:
        fail("FrontEnd controller lost its pending texture storage")

    controller = source_without_comments(
        controller_text
        if controller_text is not None
        else (SRC / "FrontEndController.cpp").read_text(encoding="utf-8")
    )
    if "FrontEndPostQueueStateView" in controller:
        fail("FrontEnd restored its selected post-queue projection")
    if "FRONT_END_GROUP_PREVIEW_DATA_QUEUE" in controller:
        fail("FrontEnd restored its selected queue access macros")
    if re.search(r"reinterpret_cast<u8\s*\*>\(this\)\s*\+\s*0x", controller):
        fail("FrontEnd restored raw controller offsets")
    sequence = (
        "this->groupPreviewDataQueue.Size()",
        "FrontEndDrainQueueValue(&this->groupPreviewDataQueue);",
        "this->scenePreviewDataQueue.Size()",
        "FrontEndDrainQueueValue(&this->scenePreviewDataQueue);",
        "WriteSceneQueueWord32(this->groupPreviewSizeQueue.words[SCENE_QUEUE_COUNT_WORD].value, 0);",
        "WriteSceneQueueWord32(this->scenePreviewSizeQueue.words[SCENE_QUEUE_COUNT_WORD].value, 0);",
        "WriteSceneQueueWord32(this->groupPreviewQueue.words[SCENE_QUEUE_COUNT_WORD].value, 0);",
        "WriteSceneQueueWord32(this->scenePreviewQueue.words[SCENE_QUEUE_COUNT_WORD].value, 0);",
        "WriteSceneQueueWord32(this->loadedGroupQueue.words[SCENE_QUEUE_COUNT_WORD].value, 0);",
        "WriteSceneQueueWord32(this->selectionQueue.words[SCENE_QUEUE_COUNT_WORD].value, 0);",
        "WriteSceneQueueWord32(this->loadedSceneQueue.words[SCENE_QUEUE_COUNT_WORD].value, 0);",
        "this->pendingTextures.count = 0;",
        "this->faceAssetQueue.count = 0;",
        "this->lastQueuedFaceAssetIndex = SCENE_FACE_NOT_QUEUED;",
    )
    positions = [controller.find(marker) for marker in sequence]
    if any(position < 0 for position in positions) or positions != sorted(positions):
        fail("FrontEnd Game Start cleanup lost named queue or post-queue order")


def check_scene_value_queue_owner(
    header_text: str | None = None, body_text: str | None = None,
) -> None:
    header = source_without_comments(
        header_text if header_text is not None
        else (SRC / "SceneValueQueue.hpp").read_text(encoding="utf-8")
    )
    enum_start = header.find("enum SceneQueueMetadataWord")
    if enum_start < 0:
        fail("raw queue lost its explicit metadata-word domain")
    enum_body = braced_body_after(header, enum_start, "SceneQueueMetadataWord")
    entries = [
        (name, int(value, 0))
        for name, value in re.findall(
            r"\b(SCENE_QUEUE_\w+)\s*=\s*(0x[0-9a-fA-F]+|[0-9]+)", enum_body
        )
    ]
    if entries != [("SCENE_QUEUE_COUNT_WORD", 16), ("SCENE_QUEUE_CAPACITY_WORD", 17)]:
        fail("raw queue metadata words drifted from target +0x40/+0x44")
    for marker in (
        "i32 value;", "SCENE_QUEUE_DATA_WORD_COUNT = 16",
        "SCENE_QUEUE_STORAGE_WORD_COUNT = 18",
        "SceneQueueWord words[SCENE_QUEUE_STORAGE_WORD_COUNT];",
        "sizeof(SceneQueueWord) == 4", "sizeof(SceneValueQueue) == 0x48",
    ):
        if marker not in header:
            fail(f"raw queue lost its complete real-word storage: {marker}")
    if any(token in header for token in (*PROFILE_NAMES, "Global.hpp")):
        fail("raw queue owner restored profile/platform dependencies")
    for path in SRC.rglob("*"):
        if path.suffix not in (".hpp", ".cpp", ".inl"):
            continue
        source = source_without_comments(path.read_text(encoding="utf-8"))
        if path.name != "SceneValueQueue.hpp" and re.search(
            r"\bstruct\s+(?:SceneValueQueue|SceneQueueWord)\s*[{:]", source
        ):
            fail(f"{path.name} restored a duplicate raw-queue owner")
        if re.search(
            r"\bstruct\s+(?:SceneValueQueueCopyValue|SceneQueueFrontMemberView|"
            r"FrontEndPointerQueueView)\b", source
        ):
            fail(f"{path.name} restored a retired queue projection")
    owner = source_without_comments((SRC / "FrontEndController.hpp").read_text(encoding="utf-8"))
    if '#include "SceneValueQueue.hpp"' not in owner:
        fail("FrontEnd controller lost the canonical raw queue include")
    source = source_without_comments((SRC / "SceneSelectController.cpp").read_text(encoding="utf-8"))
    if source.count('#include "SceneValueQueue.inl"') != 1:
        fail("Scene Select lost the shared Push/Pop implementation")
    body = source_without_comments(
        body_text if body_text is not None
        else (SRC / "SceneValueQueue.inl").read_text(encoding="utf-8")
    )
    if "CopySceneQueueWord32(this->words[i], this->words[i + 1]);" not in body:
        fail("raw queue lost its real-word copy through metadata word 16")
    if "i < SCENE_QUEUE_DATA_WORD_COUNT" not in body or "reinterpret_cast" in body:
        fail("raw queue restored a projected or partial shift")


def check_scene_preview_data_queue_owner(header_text: str | None = None) -> None:
    header = source_without_comments(
        header_text if header_text is not None
        else (SRC / "ScenePreviewDataQueue.hpp").read_text(encoding="utf-8")
    )
    for token in (
        "uintptr_t bits;", "ScenePreviewAddressWord words[SCENE_QUEUE_STORAGE_WORD_COUNT];",
        "i32 Size() const", "u8 *Front() const", "uintptr_t Pop();",
        "sizeof(ScenePreviewAddressWord) == sizeof(u8 *)",
    ):
        if token not in header:
            fail(f"preview data queue lost native address/metadata storage: {token}")
    if any(token in header for token in (*PROFILE_NAMES, "Global.hpp", "i32 bits;")):
        fail("preview data queue restored selected/truncated storage")
    owner = source_without_comments((SRC / "FrontEndController.hpp").read_text(encoding="utf-8"))
    for field in ("groupPreviewDataQueue", "scenePreviewDataQueue"):
        if f"ScenePreviewDataQueue {field};" not in owner:
            fail(f"FrontEnd controller lost the native address channel {field}")
    source = (SRC / "SceneSelectController.cpp").read_text(encoding="utf-8")
    if '#include "ScenePreviewDataQueue.inl"' not in source:
        fail("Scene Select lost the shared address-word Pop")
    source = (SRC / "SceneSelectAssets.cpp").read_text(encoding="utf-8")
    for fragment in ("ScenePreviewDataPublish.inl", "ScenePreviewDataPublishNull.inl"):
        if f'#include "{fragment}"' not in source:
            fail("asset worker lost shared native address publication")
    publish = (SRC / "ScenePreviewDataPublish.inl").read_text(encoding="utf-8")
    if "reinterpret_cast<uintptr_t>(*value)" not in publish:
        fail("preview address publication truncates its file buffer")
    body = (SRC / "ScenePreviewDataQueue.inl").read_text(encoding="utf-8")
    if ("static_cast<i32>(ReadSceneQueueAddressWord(this->words[SCENE_QUEUE_COUNT_WORD].bits)) > 0" not in body
        or "CopySceneQueueAddressWord(this->words[i], this->words[i + 1]);" not in body
        or "i < SCENE_QUEUE_DATA_WORD_COUNT" not in body):
        fail("preview address Pop lost the signed full-word transition")


def check_scene_queue_word_access(overrides: dict[str, str] | None = None) -> None:
    """Guard explicit word accesses; not alias analysis or a queue lifetime proof."""
    overrides = overrides or {}
    def source(name: str) -> str:
        return source_without_comments(overrides.get(name, (SRC / name).read_text(encoding="utf-8")))
    access = source("SceneQueueWordAccess.hpp")
    for token in ("static_cast<const volatile i32 &>(word)",
                  "static_cast<const volatile uintptr_t &>(word)",
                  "__atomic_load_n(static_cast<const volatile i32 *>(&(word)), __ATOMIC_RELAXED)",
                  "__atomic_load_n(static_cast<const volatile uintptr_t *>(&(word)), __ATOMIC_RELAXED)",
                  "__atomic_thread_fence(__ATOMIC_ACQUIRE)",
                  "_MSC_VER == 1310 && defined(_M_IX86)",
                  "(destination) = (source)",
                  "ReadSceneQueueWord32((source).value)",
                  "ReadSceneQueueAddressWord((source).bits)"):
        if token not in access:
            fail(f"scene queue word backend lost its access contract: {token}")
    if re.search(r"__atomic_store_n\([^\n]*__ATOMIC_RELAXED", access):
        fail("scene queue word publication lost release ordering")
    if any(name in access for name in PROFILE_NAMES):
        fail("scene queue word backend restored a reconstruction profile selector")
    api = re.compile(r"\b(?:ReadSceneQueueWord32|ReadSceneQueueAddressWord|"
                     r"WriteSceneQueueWord32|WriteSceneQueueAddressWord|"
                     r"IncrementSceneQueueCount32|DecrementSceneQueueCount32|"
                     r"IncrementSceneQueueAddressCount|DecrementSceneQueueAddressCount|"
                     r"CopySceneQueueWord32|CopySceneQueueAddressWord)\s*\(")
    for name in ("SceneValueQueue.hpp", "SceneValueQueue.inl", "ScenePreviewDataQueue.hpp",
                 "ScenePreviewDataQueue.inl", "ScenePreviewDataPublish.inl", "ScenePreviewDataPublishNull.inl",
                 "SceneSelectAssets.cpp", "SceneSelectController.cpp",
                 "SceneSelectUpdate.cpp", "FrontEndController.cpp"):
        text = source(name)
        spans = []
        for match in api.finditer(text):
            depth = 1; end = match.end()
            while depth and end < len(text):
                if text[end] == "(": depth += 1
                elif text[end] == ")": depth -= 1
                end += 1
            if depth: fail(f"{name} has an unclosed queue word access")
            spans.append((match.start(), end))
        for match in re.finditer(r"(?:->|\.)\s*words\[", text):
            if not any(a <= match.start() < b for a, b in spans):
                fail(f"{name} bypasses explicit scene queue word access")
        for match in re.finditer(r"\bif\s*\(", text):
            start = match.end(); depth = 1; end = start
            while depth:
                if text[end] == "(": depth += 1
                elif text[end] == ")": depth -= 1
                end += 1
            condition = text[start:end - 1]
            if "SCENE_QUEUE_COUNT_WORD" not in condition or not re.search(r">\s*0\s*$", condition):
                continue
            if not text[end:].lstrip().startswith("{"):
                fail(f"{name} lost the queue payload acquire block")
            body = braced_body_after(text, end, "positive scene queue count")
            if not body.lstrip().startswith("AcquireSceneQueuePayload();"):
                fail(f"{name} reads queue payload without its acquire fence")


def check_supervisor_axis_range(overrides: dict[str, str] | None = None) -> None:
    changed = {} if overrides is None else overrides
    def source(name: str) -> str:
        return source_without_comments(changed.get(name, (SRC / name).read_text(encoding="utf-8")))
    main = source("Main.cpp")
    callback = source("SupervisorControllerCallback.inl")
    core = source("SupervisorControllerAxisRange.inl")
    if (main.count('#include "SupervisorControllerCallback.inl"') != 1
        or "Supervisor::ControllerCallback(" in main
        or callback.count('#include "SupervisorControllerAxisRange.inl"') != 1):
        fail("Main lost its shared axis callback route")
    if any(profile in main + callback + core for profile in PROFILE_NAMES):
        fail("axis callback restored profile-selected semantics")
    expected = """
        if ((object->dwType & DIDFT_AXIS) != 0)
        {
            range.diph.dwSize = sizeof(DIPROPRANGE);
            range.diph.dwHeaderSize = sizeof(DIPROPHEADER);
            range.diph.dwHow = DIPH_BYID;
            range.diph.dwObj = object->dwType;
            range.lMin = -1000;
            range.lMax = 1000;
            if (g_Supervisor.controllerDevices[0]->SetProperty(DIPROP_RANGE, &range.diph) < 0)
            {
                return DIENUM_STOP;
            }
        }
        return DIENUM_CONTINUE;
    """
    normalize = lambda body: re.sub(r"\s+", "", body)
    if normalize(core) != normalize(expected):
        fail("axis type/range/global receiver or HRESULT continuation changed")


def check_supervisor_input_selection(overrides: dict[str, str] | None = None) -> None:
    changed = {} if overrides is None else overrides
    bodies = {}
    for function, name in (("InitializeInput", "SupervisorInitializeInput.inl"),
                           ("EnumGameControllersCb", "SupervisorEnumGameControllers.inl")):
        route = "Main.cpp"
        source = source_without_comments(changed.get(route, (SRC / route).read_text(encoding="utf-8")))
        if source.count(f'#include "{name}"') != 1 or f"Supervisor::{function}(" in source:
            fail(f"{route} lost shared input {function}")
        body = source_without_comments(changed.get(name, (SRC / name).read_text(encoding="utf-8")))
        if any(profile in body for profile in PROFILE_NAMES):
            fail("input selection restored profile-selected behavior")
        bodies[function] = re.sub(r"\s+", "", body)
    initializer = bodies["InitializeInput"]
    ordered = ["(void)s;", "g_Supervisor.flags.keyboardAvailable=0;",
               "g_Supervisor.flags.controllerAvailable=0;", "g_Supervisor.SetupDInput();",
               "g_Supervisor.flags.keyboardAvailable=g_Supervisor.keyboard!=NULL;",
               "g_Supervisor.flags.controllerAvailable=g_Supervisor.controllerDevices[0]!=NULL;"]
    if any(token not in initializer for token in ordered) or [initializer.index(token) for token in ordered] != sorted(initializer.index(token) for token in ordered):
        fail("input initializer changed global ownership or availability publication order")
    callback = bodies["EnumGameControllersCb"]
    required = ["(void)context;", "if(g_Supervisor.controllerDevices[0]==NULL)",
                "result=g_Supervisor.directInput->CreateDevice(instance->guidInstance,&g_Supervisor.controllerDevices[0],NULL);",
                "if(result<0){returnDIENUM_CONTINUE;}"]
    if any(token not in callback for token in required) or not callback.endswith("returnDIENUM_STOP;}"):
        fail("device selection changed global storage, HRESULT sign or enumeration continuation")


def check_supervisor_input_setup_boundary(overrides: dict[str, str] | None = None) -> None:
    changed = {} if overrides is None else overrides
    name = "Main.cpp"
    source = source_without_comments(changed.get(name, (SRC / name).read_text(encoding="utf-8")))
    if source.count('#include "SupervisorSetupDInput.inl"') != 1 or "i32 Supervisor::SetupDInput()" in source:
        fail(f"{name} lost the shared DirectInput setup body")
    body = source_without_comments(changed.get("SupervisorSetupDInput.inl",
        (SRC / "SupervisorSetupDInput.inl").read_text(encoding="utf-8")))
    if any(name in body for name in PROFILE_NAMES):
        fail("DirectInput setup restored profile-selected behavior")
    compact = re.sub(r"\s+", "", body)
    getter = "HINSTANCEinstance=reinterpret_cast<HINSTANCE>(GetWindowLongPtrA(this->gameWindow,GWLP_HINSTANCE));"
    if getter not in compact or re.search(r"\bGetWindowLong(?:A|W)?\s*\(", body):
        fail("DirectInput setup lost its native-width window-associated module handle")
    disabled = "if(this->config.options.disableDirectInput!=0)"
    factory = "DirectInput8Create(instance,DIRECTINPUT_VERSION,IID_IDirectInput8A,"
    if disabled not in compact or factory not in compact or not compact.index(getter) < compact.index(disabled) < compact.index(factory):
        fail("DirectInput setup changed retrieval/disable/factory ordering or module source")
    if "this->directInput=NULL;" not in compact or "this->keyboard=NULL;" not in compact:
        fail("DirectInput setup lost target failure-state clearing")
    if "GetWindowLongPtrA" in compact[compact.index(factory):]:
        fail("DirectInput setup re-reads the module after creation")
    manifest = changed.get("match-units.toml")
    if manifest is None:
        manifest = (ROOT / "config/match-units.toml").read_text(encoding="utf-8")
    unit = tomllib.loads(manifest)["units"]["main-setup-dinput"]
    getters = [r for r in unit["relocations"] if r["offset"] == 0x14]
    if len(getters) != 1 or getters[0]["symbol"] != "__imp__GetWindowLongA@8" or getters[0]["type"] != "DIR32" or getters[0]["target"] != 0x4951DC:
        fail("DirectInput setup changed the proved x86 API import binding")


def check_supervisor_fps_boundary(overrides: dict[str, str] | None = None) -> None:
    """Preserve the closed FPS storage boundary and shared producer/sampler."""
    changed = {} if overrides is None else overrides

    def read(name: str) -> str:
        return source_without_comments(supervisor_header_source(name, changed))

    state = read("SupervisorFpsState.hpp")
    if any(name in state for name in PROFILE_NAMES):
        fail("FPS state restored a profile-selected declaration")
    for fact in ("extern i32 g_FpsClockAnomalyCount;", "extern f64 g_LastFpsTimestamp;",
                 "sizeof(g_FpsClockAnomalyCount) == 4", "sizeof(g_LastFpsTimestamp) == 8"):
        if fact not in state:
            fail(f"FPS state lost its independent fixed-width storage: {fact}")
    name = "Main.hpp"
    header = read(name)
    if '#include "SupervisorFpsState.hpp"' not in header or "sizeof(Supervisor) == 0x7bc" not in header:
        fail(f"{name} lost the independent FPS state / Supervisor boundary")
    owner = braced_body_after(header, header.index("struct Supervisor"), "Supervisor")
    if re.search(r"\b(?:fpsClockAnomalyCount|lastFpsTimestamp)\b", owner):
        fail(f"{name} appended independent FPS globals to Supervisor")
    name = "Main.cpp"
    source = read(name)
    for included in ("SupervisorCalculateFps.inl", "SupervisorFinalizeFrame.inl"):
        if source.count(f'#include "{included}"') != 1:
            fail(f"{name} lost one shared FPS emission route")
    if "void Supervisor::CalculateFps()" in source or "Supervisor::FinalizeFrame(" in source:
        fail(f"{name} restored a duplicate FPS body")
    main = read("Main.cpp")
    if "i32 g_FpsClockAnomalyCount;" not in main or "f64 g_LastFpsTimestamp;" not in main:
        fail("Main lost ownership of the two FPS globals")
    sampler = read("SupervisorCalculateFps.inl")
    if any(name in sampler for name in PROFILE_NAMES) or re.search(
            r"(?:\.|->)(?:fpsClockAnomalyCount|lastFpsTimestamp)\b", sampler):
        fail("FPS sampler restored a selected body or false parent member")
    for fact in ("if (g_LastFpsTimestamp > locals.currentTime)",
                 "if (locals.currentTime - g_LastFpsTimestamp >= 0.5)",
                 "if (this->currentFps > 65.0f)",
                 "if (g_FpsClockAnomalyCount == 2)",
                 "else if (g_FpsClockAnomalyCount == 4)",
                 "g_GameWindow.performanceFrequency.QuadPart = 0;",
                 "if (this->currentFps > 57.0f)",
                 "g_ActivePhotoGameTask->resetFpsSample = 0;",
                 "this->fpsFrameCount = 0;"):
        if fact not in sampler:
            fail(f"FPS sampler lost its target transition: {fact}")
    if not re.search(r"\bSUPERVISOR_LOCK_FRAME_AND_SCENE\s*=\s*5\s*,", read("SupervisorLockSlot.hpp")):
        fail("FPS producer changed the frame/scene lock slot")
    producer = read("SupervisorFinalizeFrame.inl")
    receiver = "static_cast<Supervisor *>(argument)"
    for operation in ("EnterCriticalSectionWrapper(SUPERVISOR_LOCK_FRAME_AND_SCENE);",
                      "LeaveCriticalSectionWrapper(SUPERVISOR_LOCK_FRAME_AND_SCENE);",
                      "fpsFrameCount += g_Supervisor.config.frameskipConfig + 1;"):
        if f"{receiver}->{operation}" not in producer:
            fail(f"FPS producer lost receiver/global-config ownership: {operation}")
    manifest = changed.get("match-units.toml")
    if manifest is None:
        manifest = (ROOT / "config/match-units.toml").read_text(encoding="utf-8")
    unit = tomllib.loads(manifest)["units"]["main-calculate-fps"]
    expected = {offset: ("?g_LastFpsTimestamp@th095@@3NA", 0x4C4E30)
                for offset in (0x18, 0x2B, 0x34, 0x4E, 0x57, 0x60)}
    expected.update({offset: ("?g_FpsClockAnomalyCount@th095@@3HA", 0x4C4E2C)
                     for offset in (0xA2, 0xAB, 0xB1, 0xDE, 0x11D, 0x129)})
    found = {r["offset"]: r for r in unit["relocations"] if r["offset"] in expected}
    if set(found) != set(expected):
        fail("FPS sampler lost a proved independent-global reference")
    for offset, (symbol, target) in expected.items():
        row = found[offset]
        if row["type"] != "DIR32" or row["symbol"] != symbol or row["target"] != target or row.get("addend", 0) != 0:
            fail("FPS sampler restored a false owner or changed a data destination")


def check_game_window_render_boundary(header_text: str | None = None, render_text: str | None = None,
                                      manifest_text: str | None = None) -> None:
    header = source_without_comments(header_text if header_text is not None else
        (SRC / "GameWindowRenderResult.hpp").read_text(encoding="utf-8"))
    marker = "enum RenderResult"
    if marker not in header: fail("render loop lost its canonical result owner")
    body = braced_body_after(header, header.index(marker), marker)
    values = re.findall(r"\b(RENDER_RESULT_\w+)\s*=\s*(-?\d+)", body)
    if values != [("RENDER_RESULT_KEEP_RUNNING", "0"), ("RENDER_RESULT_EXIT_SUCCESS", "1"),
                  ("RENDER_RESULT_RESTART", "2"), ("RENDER_RESULT_EXIT_ERROR", "-1")]:
        fail("render/main-loop result domain drifted")
    if "sizeof(RenderResult) == 4" not in header: fail("render result lost its four-byte ABI")
    for name, included_owner in (
        ("GameWindow.hpp", "GameWindowRenderResult.hpp"),
        ("Main.hpp", "GameWindow.hpp"),
    ):
        source = source_without_comments((SRC / name).read_text(encoding="utf-8"))
        if f'#include "{included_owner}"' not in source or marker in source:
            fail(f"{name} lost the canonical render result include route")
    name = "Main.cpp"
    source = source_without_comments((SRC / name).read_text(encoding="utf-8"))
    if source.count('#include "GameWindowRender.inl"') != 1 or "RenderResult GameWindow::Render()" in source:
        fail(f"{name} lost the shared Render body")
    if "TH095_RENDER_STOP_REPLAY_SCAN" in source:
        fail(f"{name} restored the wrong render stop selector")
    render = source_without_comments(render_text if render_text is not None else
        (SRC / "GameWindowRender.inl").read_text(encoding="utf-8"))
    if any(name in render for name in PROFILE_NAMES) or "ThreadClose(" in render:
        fail("Render restored profile-selected or non-waiting close semantics")
    for condition, result in (("if (calcChainResult == 0)", "RENDER_RESULT_EXIT_SUCCESS"),
                              ("if (calcChainResult == -1)", "RENDER_RESULT_RESTART")):
        if condition not in render: fail("Render lost a terminal calc-chain edge")
        edge = braced_body_after(render, render.index(condition), condition)
        expected = "g_Supervisor.StopReplayScan();return" + result + ";"
        if re.sub(r"\s+", "", edge) != expected:
            fail("Render terminal edge lost stop-before-return ordering")
    units = tomllib.loads(manifest_text if manifest_text is not None else
        (ROOT / "config/match-units.toml").read_text(encoding="utf-8"))["units"]
    render_unit = units["main-render"]
    stops = [r for r in render_unit["relocations"] if r["offset"] in (0xBA, 0xD4)]
    if len(stops) != 2 or any(r["type"] != "REL32" or r["target"] != 0x425640 or
        r["symbol"] != "?StopReplayScan@Supervisor@th095@@QAEXXZ" for r in stops):
        fail("Render lost independently bound worker-stop call identities")
    for unit in units.values():
        for r in unit.get("relocations", []):
            if r["symbol"] == "?ThreadClose@Supervisor@th095@@QAEXXZ" and r["target"] != 0x425150:
                fail("direct ThreadClose identity was rebound to a different operation")


def check_worker_thread_start_boundary(header_text: str | None = None, body_text: str | None = None) -> None:
    header = source_without_comments(header_text if header_text is not None
        else (SRC / "WorkerThreadStart.hpp").read_text(encoding="utf-8"))
    body = source_without_comments(body_text if body_text is not None
        else (SRC / "WorkerThreadStart.inl").read_text(encoding="utf-8"))
    for token in ("WorkerCallback callback;", "void *argument;",
                  "typedef unsigned (TH095_STDCALL *CrtWorkerEntry)(void *);"):
        if token not in header:
            fail(f"worker launch transport lost native typed payload: {token}")
    if any(token in header + body for token in PROFILE_NAMES):
        fail("worker launch transport restored a profile-selected contract")
    entry_marker = "static unsigned TH095_STDCALL RunWorkerThread(void *argument)"
    begin_marker = "static inline uintptr_t BeginWorkerThread(ReplayScanWorker *worker, void *argument)"
    if entry_marker not in body or begin_marker not in body:
        fail("worker launch transport lost its typed entry/begin")
    entry = braced_body_after(body, body.index(entry_marker), entry_marker)
    expected_entry = """
        WorkerThreadStart *start = static_cast<WorkerThreadStart *>(argument);
        WorkerCallback callback = start->callback;
        void *userArgument = start->argument;
        ReleaseWorkerThreadStart(start);
        callback(userArgument);
        return 0;
    """
    begin = braced_body_after(body, body.index(begin_marker), begin_marker)
    expected_begin = """
        if (worker->threadProc == NULL)
            return BeginBoundWorkerThread(NULL, argument, &worker->threadId);
        WorkerThreadStart *start = AllocateWorkerThreadStart();
        if (start == NULL) return 0;
        start->callback = worker->threadProc;
        start->argument = argument;
        uintptr_t handle = BeginBoundWorkerThread(RunWorkerThread, start, &worker->threadId);
        if (handle == 0) ReleaseWorkerThreadStart(start);
        return handle;
    """
    if re.sub(r"\s+", "", entry) != re.sub(r"\s+", "", expected_entry):
        fail("worker entry lost snapshot/release/typed-call ordering")
    if re.sub(r"\s+", "", begin) != re.sub(r"\s+", "", expected_begin):
        fail("worker begin lost failure/success launch ownership")
    normal = (SRC / "ReplayScanWorkerWin32.hpp").read_text(encoding="utf-8")
    if '#include "WorkerThreadStart.inl"' not in normal or 'CrtWorkerEntry entry' not in normal:
        fail("normal worker bypasses the typed CRT transport")
    if '(unsigned (' in normal or 'reinterpret_cast' in normal:
        fail("normal worker restored an incompatible callback cast")
    for name in ("Main.hpp", "SupervisorRuntime.hpp", "Main.cpp"):
        source = supervisor_header_source(name)
        for callback, body in (
            ("InitializeInput", "SupervisorInitializeInput.inl"),
            ("StartupThread", "SupervisorStartup.inl"),
        ):
            declaration = source
            if name == "Main.cpp":
                if source.count(f'#include "{body}"') != 1:
                    fail(f"{name} lost the shared {callback} worker body")
                declaration = (SRC / body).read_text(encoding="utf-8")
            if not re.search(rf"{callback}\(void \*s\)", declaration):
                fail(f"{name} lost the shared void-pointer callback declaration")
            if f'(void (__fastcall *)(void *))Supervisor::{callback}' in source:
                fail(f"{name} restored a callback registration cast")



def check_primary_worker_signal_bindings(overrides: dict[str, str] | None = None) -> None:
    """Preserve the closed primary-worker bindings, not the enclosing ABI."""
    overrides = overrides or {}
    def source(name: str) -> str:
        return source_without_comments(
            overrides.get(name, (SRC / name).read_text(encoding="utf-8")))

    completion = "WriteWorkerSignal(g_Supervisor.replayScanWorker.active,0);WriteWorkerSignal(g_Supervisor.replayScanWorker.exitSignal,1);"
    for name, count in (
        ("HelpMenu.cpp", 1),
        ("ReplayBrowser.cpp", 1),
        ("PhotoGameTask.cpp", 2),
        ("FrontEndLifecycle.cpp", 2),
        ("SceneSelectAssets.cpp", 1),
    ):
        if re.sub(r"\s+", "", source(name)).count(completion) != count:
            fail(f"{name} lost ordered canonical primary-worker completion stores")
    text = source("SceneSelectAssets.cpp")
    marker = "static __forceinline i32 SceneSelectionAssetsExitRequested()"
    if marker not in text:
        fail("asset worker lost the exit-request snapshot")
    body = braced_body_after(text, text.index(marker), marker)
    if re.sub(r"\s+", "", body) != "i32value;ReadWorkerSignal(value,g_Supervisor.replayScanWorker.exitSignal);returnvalue;":
        fail("asset worker restored an alias or wrong exit-request field")
    text = source("FrontEndController.cpp")
    marker = "static __forceinline i32 PrimaryWorkerActiveSnapshot()"
    if marker not in text:
        fail("front-end lost the primary-worker active snapshot")
    body = braced_body_after(text, text.index(marker), marker)
    if re.sub(r"\s+", "", body) != "i32active;ReadWorkerSignal(active,g_Supervisor.replayScanWorker.active);returnactive;":
        fail("front-end reads a different primary-worker signal")
    # Only this closed field family is covered. This is a regression guard,
    # not C++ alias analysis or proof that the entire game is race-free.
    word = r"(?:\b(?:this|worker)->(?:exitSignal|active)\b|(?:g_Supervisor|supervisor->)\.?replayScanWorker\.(?:exitSignal|active)\b)"
    read = re.compile(r"ReadWorkerSignal\(\s*[\w.]+\s*,\s*" + word + r"\s*\)")
    write = re.compile(r"WriteWorkerSignal\(\s*" + word + r"\s*,\s*[01]\s*\)")
    for name in ("ReplayScanWorkerBehavior.inl", "Main.cpp", "SupervisorOnUpdate.inl",
                 "AnmPreload.cpp", "SceneSelectAssets.cpp",
                 "ReplayBrowser.cpp", "HelpMenu.cpp",
                 "PhotoGameTask.cpp", "FrontEndController.cpp", "FrontEndLifecycle.cpp"):
        rest = write.sub("", read.sub("", source(name)))
        if re.search(word, rest):
            fail(f"{name} bypasses atomic worker signal access")
    access = source("WorkerSignalAccess.hpp")
    for token in ("#pragma intrinsic(_ReadWriteBarrier)",
                  "defined(_M_IX86) || defined(_M_X64)",
                  "(snapshot) = (word), _ReadWriteBarrier(), (snapshot)",
                  "(word) = (value), _ReadWriteBarrier()",
                  "__atomic_load_n(&(word), __ATOMIC_ACQUIRE)",
                  "__atomic_store_n(&(word), (value), __ATOMIC_RELEASE)",
                  "#error Unsupported compiler/architecture"):
        if token not in access:
            fail(f"worker signal backend lost its atomic/order contract: {token}")
    if any(token in access for token in PROFILE_NAMES):
        fail("worker signal access restored a profile-selected backend")
    retired = re.compile(r"\b(?:g_HelpLoadComplete|g_HelpLoadActive|g_ReplayScanFinished|g_ReplayScanActive|g_PhotoLoadReady|g_PhotoLoadBusy|g_FrontEndLoadFinished|g_FrontEndLoadInProgress)\b")
    for path in SRC.rglob("*"):
        if path.suffix in {".cpp", ".hpp", ".inl"} and retired.search(source(path.relative_to(SRC).as_posix())):
            fail(f"{path.relative_to(ROOT)} restored a retired worker-signal alias")
    if retired.search((ROOT / "config/match-units.toml").read_text(encoding="utf-8")):
        fail("match manifest restored a detached worker-signal relocation")


def check_scene_asset_wait_protocol(cancel_text: str | None = None) -> None:
    cancel = source_without_comments(
        cancel_text if cancel_text is not None
        else (SRC / "SceneSelectionAssetWaitCancellation.inl").read_text(encoding="utf-8")
    )
    expected = """
        if (SceneSelectionAssetsSupervisorStopRequested() != 0) { break; }
        if (locals.view->flagBits.assetLoadStopRequested != 0) { break; }
        if (SceneSelectionAssetsExitRequested() != 0) { break; }
    """
    if re.sub(r"\s+", "", cancel) != re.sub(r"\s+", "", expected):
        fail("asset wait lost ordered exit-only breaks into publication")
    wait = source_without_comments((SRC / "ScenePreviewDataWait.inl").read_text(encoding="utf-8"))
    expected_wait = '''
        while (AssetQueueSize(&locals.view->groupPreviewDataQueue) != 0) {
            Sleep(10);
            #include "SceneSelectionAssetWaitCancellation.inl"
        }
    '''
    if re.sub(r"\s+", "", wait) != re.sub(r"\s+", "", expected_wait):
        fail("preview wait changed queue/sleep/cancellation order")
    body = source_without_comments((SRC / "SceneSelectAssets.cpp").read_text(encoding="utf-8"))
    if "FrontEndController *view;" not in body:
        fail("asset worker lost its controller owner")
    if "return g_Supervisor.flags.receivedCloseMsg;" not in body:
        fail("asset worker lost the typed Supervisor close flag")
    if body.count('#include "ScenePreviewDataWait.inl"') != 2:
        fail("asset worker lost the shared positive/negative preview wait")
    if body.count('#include "SceneSelectionAssetWaitCancellation.inl"') != 2:
        fail("asset worker lost shared Best Shot cancellation checks")
    if "reinterpret_cast<u32 *>" in body:
        fail("asset worker restored a raw close-flag projection")


def check_front_end_pending_texture_owner(header_text: str | None = None) -> None:
    header = source_without_comments(
        header_text
        if header_text is not None
        else (SRC / "FrontEndPendingTextureData.hpp").read_text(encoding="utf-8")
    )
    for declaration in (
        "i32 count;", "u8 *primaryData[3];", "i32 primarySize[3];",
        "u8 *secondaryData[3];", "i32 secondarySize[3];",
    ):
        if declaration not in header:
            fail(f"pending-texture owner lost its pointer/size contract: {declaration}")
    if any(token in header for token in (*PROFILE_NAMES, "Global.hpp")):
        fail("pending-texture owner restored profile or platform dependencies")
    owner = source_without_comments((SRC / "FrontEndController.hpp").read_text(encoding="utf-8"))
    if owner.count("FrontEndPendingTextureData pendingTextures;") != 1:
        fail("FrontEnd controller lost its canonical pending-texture member")
    if re.search(r"\b(?:pendingTextureCount|pendingPrimaryData|pendingSecondaryData)\b", owner):
        fail("FrontEnd controller restored partial pending-texture storage")
    if "offsetof(FrontEndPendingTextureData, primaryData) == 0x04" not in owner:
        fail("FrontEnd controller lost its target pointer-layout evidence")
    body = source_without_comments((SRC / "SceneSelectAssets.cpp").read_text(encoding="utf-8"))
    owner = (SRC / "FrontEndController.hpp").read_text(encoding="utf-8")
    if "FrontEndController *view;" not in body:
        fail("asset worker lost its actual pending-data receiver")
    if "offsetof(FrontEndController, pendingTextures) == 0x63cc" not in owner:
        fail("asset worker lost its controller/pending-data layout evidence")
    if re.search(r"reinterpret_cast<i32>\s*\(\s*FileSystem::OpenFile", body):
        fail("asset worker restored pointer truncation at pending publication")
    if "->pendingTextures.count++;" not in body:
        fail("asset worker lost pending-data publication")
    body = source_without_comments((SRC / "SceneSelectUpdate.cpp").read_text(encoding="utf-8"))
    if body.count('#include "FrontEndPendingTextureAdvance.inl"') != 1:
        fail("Scene Select lost the shared pending-data shift transition")
    if "this->pendingTextures.count == 1" not in body:
        fail("Scene Select lost its newest-pair upload gate")
    if re.search(r"reinterpret_cast<[^>]+>\(this->pendingTextures\.", body):
        fail("Scene Select restored integer/pointer conversion at pending consumption")


def check_photo_enemy_owner() -> None:
    element = (SRC / "PhotoEnemyLayout.hpp").read_text(encoding="utf-8")
    control = (SRC / "PhotoEnemyControl.hpp").read_text(encoding="utf-8")
    manager = (SRC / "PhotoEnemyManagerLayout.hpp").read_text(encoding="utf-8")
    if any(name in element for name in PROFILE_NAMES):
        fail("canonical PhotoEnemy.hpp must not select a build-profile layout")
    if any(name in control for name in PROFILE_NAMES):
        fail("canonical PhotoEnemyControl.hpp must be profile-independent")
    if any(name in manager for name in PROFILE_NAMES):
        fail("canonical PhotoEnemyManager.hpp must not select a build-profile layout")
    if len(re.findall(r"\bstruct\s+PhotoEnemy\s*\{", element)) != 1:
        fail("PhotoEnemy.hpp must define exactly one canonical compact enemy owner")
    if len(re.findall(r"\bstruct\s+PhotoEnemyManager\s*\{", manager)) != 1:
        fail("PhotoEnemyManagerLayout.hpp must define exactly one canonical EnemyInf owner")
    if "extern PhotoEnemyManager *g_PhotoEnemyManager;" not in manager:
        fail("EnemyInf layout must declare the shared manager slot")
    required_element_layout = (
        "sizeof(PhotoEnemy) == 0x4cc0",
        "PhotoEnemyPositionAt28A0",
        "offsetof(PhotoEnemy, position) == 0x28a0",
        "offsetof(PhotoEnemy, worldPosition) == 0x28f4",
        "PhotoEnemyMovementAt2900",
        "offsetof(PhotoEnemy, movementAngle) == 0x2900",
        "offsetof(PhotoEnemy, speed) == 0x2914",
        "offsetof(PhotoEnemy, life) == 0x2958",
        "offsetof(PhotoEnemy, score) == 0x2964",
        "offsetof(PhotoEnemy, eclTimer) == 0x296c",
        "PhotoEnemyEclTimerCurrentAt2974",
        "offsetof(PhotoEnemy, itemDropType) == 0x2bd8",
        "offsetof(PhotoEnemy, photoTargetSlot) == 0x2be5",
        "offsetof(PhotoEnemy, eclSchedule) == 0x2c54",
        "offsetof(PhotoEnemy, unknown2c50) == 0x2c50",
        "PhotoEnemyControlWordsAt2BF4",
        "offsetof(PhotoEnemy, control) == 0x2bf4",
        "offsetof(PhotoEnemy, secondaryControl) == 0x2bf8",
        "PhotoEnemyChildEclBlocksAt2CAC",
        "offsetof(PhotoEnemy, childEclBlocks) == 0x2cac",
        "PhotoEnemyAttachedVmAt4CBC",
        "offsetof(PhotoEnemy, attachedVmId) == 0x4cbc",
    )
    for fact in required_element_layout:
        if fact not in element:
            fail(f"canonical compact enemy layout lost assertion: {fact}")
    if '#include "PhotoBulletSpawnDescriptor.hpp"' not in element:
        fail("PhotoEnemy.hpp must consume the dependency-light bullet descriptor")
    if '#include "PhotoBulletManager.hpp"' in element:
        fail("PhotoEnemy.hpp must not import the complete BulletInf owner")

    required_manager_layout = (
        "offsetof(PhotoEnemyManager, timelines) == 0x4cc0",
        "offsetof(PhotoEnemyManager, drawGroupHeads) == 0x4dc0",
        "PhotoEnemyManagerEclManagerAt4DF4",
        "offsetof(PhotoEnemyManager, eclManager) == 0x4df4",
        "offsetof(PhotoEnemyManager, enemyAnm) == 0x4df8",
        "offsetof(PhotoEnemyManager, unknown4dfc) == 0x4dfc",
        "offsetof(PhotoEnemyManager, enemyPool) == 0x4e00",
        "PhotoEnemyManagerPhotoTargetsAt26AE00",
        "offsetof(PhotoEnemyManager, photoTargets) == 0x26ae00",
        "offsetof(PhotoEnemyManager, calcChain) == 0x26ae20",
        "offsetof(PhotoEnemyManager, eclPhotoCardSession) == 0x26ae28",
        "sizeof(PhotoEnemyManager) == 0x26ae30",
    )
    for fact in required_manager_layout:
        if fact not in manager:
            fail(f"canonical EnemyInf layout lost assertion: {fact}")
    if "PhotoEnemy spawnTemplate" not in manager:
        fail("EnemyInf must embed the canonical compact spawn template directly")
    if ("PHOTO_ENEMY_POOL_CAPACITY = 128" not in manager or
            "PhotoEnemy enemyPool[PHOTO_ENEMY_POOL_CAPACITY]" not in manager):
        fail("EnemyInf must embed the canonical 128-element pool directly")
    if "PhotoEnemySlotStorage" in manager or "PhotoEnemySlotStorage" in element:
        fail("retired raw PhotoEnemySlotStorage must not be restored")
    if "AnmLoaded *unknown4dfc" not in manager:
        fail("EnemyInf +0x4DFC must preserve the observed ANM receiver without assuming a producer")
    if "alternateEnemyAnm" in manager or "secondaryEnemyAnm" in manager:
        fail("EnemyInf +0x4DFC was named without producer/lifetime proof")

    direct_consumers = (
        SRC / "EnemyManagerUpdate.cpp",
        SRC / "EnemyManagerTask.cpp",
        SRC / "EclExtended.cpp",
        SRC / "ecl" / "EclRun.cpp",
        SRC / "PhotoRuntime.cpp",
        SRC / "PhotoCamera.cpp",
        SRC / "PhotoEffect.cpp",
        SRC / "PhotoGame.cpp",
        SRC / "PhotoGameTask.cpp",
        SRC / "Background.cpp",
        SRC / "EclDependencies.cpp",
        SRC / "EnemyShotAnm.cpp",
    )
    for path in direct_consumers:
        text = path.read_text(encoding="utf-8")
        if not any(f'{name}"' in text for name in (
            "PhotoEnemyManager.hpp", "PhotoEnemyManagerLayout.hpp"
        )):
            fail(f"{path.relative_to(SRC)} must consume the canonical EnemyInf layout")

    canonical_element_consumers = (
        SRC / "EnemyManagerUpdate.cpp",
        SRC / "EnemyMovement.cpp",
        SRC / "PhotoRuntime.cpp",
        SRC / "PhotoCamera.cpp",
        SRC / "PhotoEffect.cpp",
        SRC / "EclHelpers.cpp",
    )
    for path in canonical_element_consumers:
        text = path.read_text(encoding="utf-8")
        if not any(f'{name}"' in text for name in (
            "PhotoEnemy.hpp", "PhotoEnemyManager.hpp", "PhotoEnemyLayout.hpp"
        )):
            fail(f"{path.relative_to(SRC)} must consume canonical PhotoEnemy")
        if re.search(r"\bstruct\s+PhotoEnemy\s*\{", text):
            fail(f"{path.relative_to(SRC)} must not redefine PhotoEnemy")

    camera = (SRC / "PhotoCamera.cpp").read_text(encoding="utf-8")
    runtime = (SRC / "PhotoRuntime.cpp").read_text(encoding="utf-8")
    manifest = (ROOT / "config" / "match-units.toml").read_text(
        encoding="utf-8"
    )
    for path, text in (
        (SRC / "PhotoCamera.cpp", camera),
        (SRC / "PhotoRuntime.cpp", runtime),
    ):
        if '#include "PhotoEnemyManager.hpp"' not in text:
            fail(f"{path.relative_to(SRC)} lost the canonical EnemyInf owner")
        for retired in (
            "PhotoRuntimeView",
            "TH095_PHOTO_RUNTIME_TARGETS",
            "TH095_PHOTO_RUNTIME_OWNER",
            "TH095_PHOTO_RUNTIME_FIRST_ENEMY",
        ):
            if retired in text:
                fail(
                    f"{path.relative_to(SRC)} restored duplicate EnemyInf projection: "
                    f"{retired}"
                )
    if "g_PhotoEnemyManager->photoTargets" not in camera:
        fail("PhotoCamera must consume canonical EnemyInf photoTargets")
    if "int PhotoEnemyManager::CountPhotoTargets(" not in runtime:
        fail("PhotoRuntime must define CountPhotoTargets on canonical EnemyInf")
    if "&this->enemyPool[0]" not in runtime:
        fail("PhotoRuntime CountPhotoTargets must scan canonical EnemyInf enemyPool")
    current_ledger_paths = (
        ROOT / "config" / "match-units.toml",
        ROOT / "config" / "functions.csv",
        ROOT / "config" / "implemented.csv",
        ROOT / "config" / "known-symbols.csv",
        ROOT / "config" / "matches.csv",
        ROOT / "config" / "reccmp-functions.csv",
    )
    for path in current_ledger_paths:
        text = path.read_text(encoding="utf-8")
        if "PhotoRuntimeView" in text:
            fail(
                f"{path.relative_to(ROOT)} restored the retired PhotoRuntimeView ABI"
            )
    for symbol in (
        "?g_PhotoEnemyManager@th095@@3PAUPhotoEnemyManager@1@A",
        "?CountPhotoTargets@PhotoEnemyManager@th095@@QAEHPBUFloat3@2@0@Z",
    ):
        if symbol not in manifest:
            fail(f"exact-unit manifest lost canonical EnemyInf ABI: {symbol}")

    extended = (SRC / "EclExtended.cpp").read_text(encoding="utf-8")
    callback_type = (SRC / "ecl" / "EclCallback.hpp").read_text(encoding="utf-8")
    if "PhotoEnemy *enemy, EclRawInstruction *instruction" not in callback_type:
        fail("ECL extension callbacks must receive the compact enemy")
    if "EclExtendedCallback g_EclExtendedCallbacks[22] = {" not in extended:
        fail("EclExtended.cpp must define the 22-entry callback table")
    for retired in ("EXT_MOVEMENT_FLAGS", "reinterpret_cast<u8 *>(enemy) + 0x2bf4"):
        if retired in extended:
            fail(f"EclExtended restored raw compact-enemy control access: {retired}")
    for fact in (
        "enemy->control.movementEasing",
        "PHOTO_ENEMY_EASING_OUT_QUADRATIC",
        "enemy->control.movementMode",
        "PHOTO_ENEMY_MOVEMENT_INTERPOLATED",
    ):
        if fact not in extended:
            fail(f"EclExtended lost canonical movement-control binding: {fact}")

    movement = (SRC / "EnemyMovement.cpp").read_text(encoding="utf-8")
    if "void PhotoEnemy::UpdateMovement()" not in movement:
        fail("EnemyMovement must implement movement on the compact enemy")
    for retired in (
        "struct Enemy : PhotoEnemy", "u8 prefix[0x28a0]",
        "MovementModeProbe", "MovementEasingProbe",
    ):
        if retired in movement:
            fail(f"EnemyMovement restored retired compact-enemy projection: {retired}")
    explicit_enum(
        SRC / "PhotoEnemyControl.hpp",
        "PhotoEnemyMovementMode",
        "PHOTO_ENEMY_MOVEMENT_",
        [0, 1, 2, 3],
    )
    explicit_enum(
        SRC / "PhotoEnemyControl.hpp",
        "PhotoEnemyMovementEasing",
        "PHOTO_ENEMY_EASING_",
        list(range(7)),
    )

    operand_consumers = (
        SRC / "EclOperandsInt.cpp",
        SRC / "EclOperandsFloat.cpp",
        SRC / "EclOperandsIntLValue.cpp",
        SRC / "EclOperandsFloatLValue.cpp",
    )
    retired_operand_views = re.compile(
        r"\bstruct\s+Ecl(?:Int|Float)(?:LValue)?Operand"
        r"(?:EnemyLife|EnemyScore|EnemyTimer|ItemDropType|PhotoTargetSlot|"
        r"ScheduledCallFrame|Timer)View\b"
    )
    for path in operand_consumers:
        text = path.read_text(encoding="utf-8")
        if retired_operand_views.search(text):
            fail(f"{path.relative_to(SRC)} restored a duplicate operand field view")
        if re.search(r"\bstruct\s+Ecl\w*OperandRuntimeView\b", text):
            fail(f"{path.relative_to(SRC)} restored a duplicate runtime-manager view")
        if "g_PhotoEnemyManager->eclManager" not in text:
            fail(f"{path.relative_to(SRC)} bypasses the shared runtime operand path")

    ecl_run = (SRC / "ecl" / "EclRun.cpp").read_text(encoding="utf-8")
    if "PhotoEclManager::RunEcl(PhotoEnemy *enemy)" not in ecl_run:
        fail("RunEcl must dispatch on the compact enemy")
    if "EclEnemyAnmRuntimeView" in ecl_run:
        fail("EclRun restored the retired normal +0x4DF8 projection")
    if "EclPhotoCardSessionRuntimeView" in ecl_run:
        fail("EclRun restored the retired normal +0x26AE28 projection")

    run_surfaces = "\n".join(
        (SRC / "ecl" / name).read_text(encoding="utf-8")
        for name in (
            "EclRun.cpp",
            "EclRunLow.inl",
            "EclRunHigh.inl",
            "EclRunTargetHigh.inl",
            "EclRunTargetPhoto.inl",
        )
    )
    if "g_PhotoEnemyManager->enemyAnm" not in run_surfaces:
        fail("RunEcl must consume canonical EnemyInf::enemyAnm")
    retired_run_views = (
        "EclPhotoCaptureEnemyView",
        "EclPhotoEnemyTimerView",
        "EclPhotoShotDistanceEnemyView",
        "EclEnemyDrawGroupView",
        "EclEnemyVmView",
        "Th095EnemyMovementBoundsView",
        "Th095EnemyBulletSpawnSoundView",
        "Th095EnemyBulletSpawnDescriptorView",
        "Th095EnemyBulletSpawnTransformView",
        "Th095EnemyPhotoMarkerPulseView",
        "Th095EnemyShotCadenceView",
        "Th095PhotoTargetRuntimeView",
        "Th095PhotoTargetSlotView",
        "Th095ScheduledCallFrameView",
        "Th095ScheduledCallRecordView",
        "Th095EnemyChildBlockView",
        "Th095EnemyLifeView",
        "Th095EnemyPhotoView",
        "Th095EnemyPhotoPulseView",
        "Th095EnemyAnmHandleView",
        "Th095EnemyPhotoSessionView",
        "Th095EnemyFlagsView",
    )
    restored = [name for name in retired_run_views if name in run_surfaces]
    if restored:
        fail(f"RunEcl restored compact-enemy projections: {', '.join(restored)}")
    if "->eclSchedule.subroutineWords[ECL_READ_INT(0)] =" not in run_surfaces:
        fail("ECL opcode 115 must store the complete scheduled call word")
    for marker in (
        "g_PhotoEnemyManager->photoTargets",
        "enemy->shootIntervalFrames",
        "enemy->childEclBlocks",
        "enemy->control",
        "enemy->secondaryControl",
        "enemy->photoPulseTimer",
    ):
        if marker not in run_surfaces:
            fail(f"RunEcl lost shared compact-enemy access: {marker}")


def check_photo_game_task_ecl_owner() -> None:
    header = (SRC / "PhotoGameTask.hpp").read_text(encoding="utf-8")
    mode_header = (SRC / "ReplayManagerMode.hpp").read_text(encoding="utf-8")
    if any(name in header for name in PROFILE_NAMES):
        fail("canonical PhotoGameTask.hpp must not select a build-profile layout")
    if any(name in mode_header for name in PROFILE_NAMES):
        fail("ReplayManagerMode.hpp must be profile-independent")
    if len(re.findall(r"\bstruct\s+PhotoGameTask\s*\{", header)) != 1:
        fail("PhotoGameTask.hpp must define exactly one canonical task owner")
    required_layout = (
        "sizeof(PhotoGameTask) == 0x124",
        "offsetof(PhotoGameTask, flags) == 0xfc",
        "offsetof(PhotoGameTask, completion) == 0x104",
        "offsetof(PhotoGameTask, completion.hudEnabled) == 0x104",
        "offsetof(PhotoGameTask, completion.timer) == 0x108",
        "ReplayManagerMode replayMode",
    )
    for fact in required_layout:
        if fact not in header:
            fail(f"canonical PhotoGameTask layout lost assertion: {fact}")
    camera = (SRC / "PhotoCamera.cpp").read_text(encoding="utf-8")
    manifest = (ROOT / "config" / "match-units.toml").read_text(
        encoding="utf-8"
    )
    if '#include "PhotoGameTask.hpp"' not in camera:
        fail("PhotoCamera must consume canonical PhotoGameTask.hpp")
    for retired in (
        "struct PhotoGlobalStateView",
        "unknownFlag0",
        "unknownFlag2",
        "?g_PhotoGlobalState@th095@@3PAUPhotoGlobalStateView@1@A",
    ):
        if retired in camera or retired in manifest:
            fail(f"PhotoCamera restored duplicate global-state projection: {retired}")
    for fact in (
        "g_ActivePhotoGameTask->captureActive",
        "g_ActivePhotoGameTask->gameplayLoadActive",
        "g_ActivePhotoGameTask->photoSoundSuppressed",
    ):
        if fact not in camera:
            fail(f"PhotoCamera lost canonical PhotoGameTask access: {fact}")
    ecl_run = (SRC / "ecl" / "EclRun.cpp").read_text(encoding="utf-8")
    ecl_target_high = (SRC / "ecl" / "EclRunTargetHigh.inl").read_text(
        encoding="utf-8"
    )
    extended = (SRC / "EclExtended.cpp").read_text(encoding="utf-8")
    for name, source in (("EclRun", ecl_run), ("EclExtended", extended)):
        if not re.match(r'^#include "(?:\.\./)?PhotoGameTask\.hpp"',
                        source_without_comments(source).lstrip()):
            fail(f"{name} must include the canonical task before legacy headers")

    for retired in (
        "EclGlobalStateFlagsView",
        "EclCompletionStateView",
        "EclGlobalCompletionStateView",
        "g_Th095GameManager",
        "g_PhotoGlobalState",
        "TH095_PHOTO_GAME_TASK_FLAGS",
    ):
        if any(retired in source for source in (ecl_run, ecl_target_high, extended)):
            fail(f"ECL restored retired task access: {retired}")

    units = tomllib.loads(manifest)["units"]
    for name in (
        "photo-camera-draw",
        "ecl-manager-run-ecl",
        "ecl-extended-set-photo-flag200",
        "ecl-extended-clear-photo-flag200",
        "ecl-extended-enable-photo-transition",
        "ecl-extended-disable-photo-transition",
        "ecl-extended-run-photo-transition",
    ):
        task_refs = [
            row for row in units[name]["relocations"] if row["target"] == 0x004BDEC8
        ]
        if not task_refs or any(
            row["symbol"] != "?g_ActivePhotoGameTask@th095@@3PAUPhotoGameTask@1@A"
            for row in task_refs
        ):
            fail(f"{name} lost the active task slot")


def check_photo_stage_owner() -> None:
    header = (SRC / "PhotoStageLayout.hpp").read_text(encoding="utf-8")
    if any(name in header for name in PROFILE_NAMES):
        fail("canonical PhotoStageLayout.hpp must not select a build-profile layout")
    if len(re.findall(r"\bstruct\s+PhotoStage\s*\{", header)) != 1:
        fail("PhotoStageLayout.hpp must define exactly one canonical stage owner")
    required_layout = (
        "sizeof(PhotoStage) == 0x25730",
        "offsetof(PhotoStage, scoreMultiplier) == 0x25718",
        "offsetof(PhotoStage, anm) == 0x2571c",
        "offsetof(PhotoStage, calcChain) == 0x25728",
        "offsetof(PhotoStage, drawChain) == 0x2572c",
    )
    for fact in required_layout:
        if fact not in header:
            fail(f"canonical PhotoStage layout lost assertion: {fact}")

    direct_consumers = (
        SRC / "PhotoCamera.cpp",
        SRC / "PhotoGameTask.cpp",
        SRC / "PhotoOverlay.cpp",
        SRC / "PhotoStage.cpp",
        SRC / "ecl" / "EclRun.cpp",
    )
    for path in direct_consumers:
        text = path.read_text(encoding="utf-8")
        if not any(f'{name}"' in text for name in ("PhotoStage.hpp", "PhotoStageLayout.hpp")):
            fail(f"{path.relative_to(SRC)} must consume the canonical photo stage")

    overlay = (SRC / "PhotoOverlay.cpp").read_text(encoding="utf-8")
    if "PhotoOverlayManagerView" in overlay:
        fail("normal PhotoOverlay must not restore the retired stage owner")
    if "PhotoStageSlotLifetimeView" in overlay:
        fail("normal PhotoOverlay must not restore its shifted slot projection")
    if "PhotoStage::Create" not in overlay:
        fail("normal PhotoOverlay must implement the canonical stage lifecycle")

    ecl_run = (SRC / "ecl" / "EclRun.cpp").read_text(encoding="utf-8")
    for retired in ("EclStageScoreStateView", "g_Th095StageState"):
        if retired in ecl_run:
            fail(f"EclRun restored a retired stage-score projection: {retired}")
    photo_ops = (SRC / "ecl" / "EclRunTargetPhoto.inl").read_text(encoding="utf-8")
    if "g_PhotoStage->scoreMultiplier" not in photo_ops:
        fail("EclRun lost canonical stage score access")


def check_photo_card_info_owner() -> None:
    header = (SRC / "PhotoCardInfo.hpp").read_text(encoding="utf-8")
    if any(name in header for name in PROFILE_NAMES):
        fail("canonical PhotoCardInfo.hpp must not select a build profile")
    if len(re.findall(r"\bstruct\s+PhotoCardInfo\s*\{", header)) != 1:
        fail("PhotoCardInfo.hpp must define exactly one canonical CardInf owner")
    required_layout = (
        "sizeof(PhotoCardInfo) == 0x68",
        "offsetof(PhotoCardInfo, state) == 0x0c",
        "offsetof(PhotoCardInfo, timer) == 0x10",
        "offsetof(PhotoCardInfo, text) == 0x20",
        "offsetof(PhotoCardInfo, calcChain) == 0x60",
        "offsetof(PhotoCardInfo, drawChain) == 0x64",
        "DIFFABLE_EXTERN(PhotoCardInfo *, g_PhotoCardInfo)",
    )
    for fact in required_layout:
        if fact not in header:
            fail(f"canonical CardInf layout lost assertion: {fact}")

    direct_consumers = (
        SRC / "PhotoCardInfo.cpp",
        SRC / "PhotoGameTask.cpp",
        SRC / "PhotoStage.cpp",
        SRC / "ecl" / "EclRun.cpp",
    )
    for path in direct_consumers:
        text = path.read_text(encoding="utf-8")
        include = (
            '#include "../PhotoCardInfo.hpp"'
            if path.name == "EclRun.cpp"
            else '#include "PhotoCardInfo.hpp"'
        )
        if include not in text:
            fail(f"{path.relative_to(SRC)} must consume canonical CardInf owner")
        if re.search(r"\bstruct\s+PhotoCardInfo\s*\{", text):
            fail(f"{path.relative_to(SRC)} restored a duplicate CardInf projection")

    stage = (SRC / "PhotoStage.cpp").read_text(encoding="utf-8")
    if "PhotoStageRuntimeView" in stage:
        fail("PhotoStage.cpp restored the retired CardInf text projection")
    if "g_PhotoCardInfo->text" not in stage:
        fail("PhotoStage.cpp lost canonical CardInf text access")

    enemy_manager = (SRC / "PhotoEnemyManagerLayout.hpp").read_text(encoding="utf-8")
    if "PhotoCardInfo *eclPhotoCardSession" not in enemy_manager:
        fail("EnemyInf lost its typed ECL-held CardInf session handle")


def check_photo_camera_state_owner() -> None:
    header_path = SRC / "PhotoCamera.hpp"
    header = header_path.read_text(encoding="utf-8")
    handle = (SRC / "AnmVmId.hpp").read_text(encoding="utf-8")
    handle_start = handle.index("struct AnmVmIdStorage")
    handle_body = braced_body_after(handle, handle_start, "AnmVmIdStorage")
    if re.search(r"\bAnmVmIdStorage\s*\(", handle_body):
        fail("AnmVmIdStorage must remain constructor-free")
    if "sizeof(AnmVmIdStorage) == 4" not in handle:
        fail("Stored ANM handles must have a four-byte layout")

    player = (SRC / "PhotoGamePlayer.hpp").read_text(encoding="utf-8")
    if "AnmLoaded *effectAnm;" not in player:
        fail("PlayerInf must store the canonical loaded ANM pointer")
    if any("PhotoAnmLoadedView" in owner for owner in (header, player)):
        fail("Photo owner headers must not expose an ANM proxy")
    for retired in ("AnmVmCreateEmission.hpp", "FrontEndAnmEmission.hpp"):
        if (SRC / retired).exists():
            fail(f"restored retired ANM factory adapter: {retired}")
    factory = (SRC / "AnmManager.hpp").read_text(encoding="utf-8")
    for signature in (
        "AnmVmIdStorage AddVm(AnmVm *vm);",
        "AnmVmIdStorage CreateVm(i32 scriptIndex, i32 drawLayer);",
        "AnmVmIdStorage CreateVmAtScreen(i32 scriptIndex, const Float3 *position);",
        "AnmVmIdStorage CreateVmAtWorld(i32 scriptIndex, const Float3 *position);",
    ):
        if signature not in factory:
            fail(f"ANM lost its shared constructor-free factory result: {signature}")

    state_start = header.index("struct PhotoCameraState")
    state_body = braced_body_after(header, state_start, "PhotoCameraState")
    if "TH095_MATCH_EXACT" in state_body or "DIFFBUILD" in state_body:
        fail("canonical PhotoCameraState layout must be profile-independent")

    explicit_enum(
        header_path,
        "PhotoCameraChargeUiState",
        "PHOTO_CAMERA_CHARGE_UI_",
        [0, 1, 2],
    )
    required_layout = (
        "PhotoCameraMode mode;",
        "AnmVmIdStorage vmIds[PHOTO_CAMERA_VM_COUNT];",
        "PHOTO_CAMERA_VM_COUNT = 11,",
        "AnmVm viewfinderVms[PHOTO_CAMERA_GLYPH_COUNT];",
        "PHOTO_CAMERA_GLYPH_COUNT = 4,",
        "u32 scoringTargetPhotographed : 1;",
        "u32 focused : 1;",
        "u32 targetFrameActive : 1;",
        "u32 chargeUiState : 2;",
        "u32 chargeEffectActive : 1;",
        "u32 targetSoundPlayed : 1;",
        "i32 focusChargeFrames;",
        "offsetof(PhotoCameraState, mode) == 0x000",
        "offsetof(PhotoCameraState, photoLimit) == 0xbb0",
        "offsetof(PhotoCameraState, focusChargeFrames) == 0xbb8",
        "sizeof(PhotoCameraState) == 0xbdc",
    )
    for fact in required_layout:
        if fact not in header:
            fail(f"canonical PhotoCameraState lost fact: {fact}")
    for retired in ("i32 mode;", "i32 unknownbb8;", "u32 flags;"):
        if retired in state_body:
            fail(f"PhotoCameraState restored redundant storage: {retired}")

    source = (SRC / "PhotoCamera.cpp").read_text(encoding="utf-8")
    if re.search(r"\b(?:camera|this)\s*->\s*flags\b", source):
        fail("PhotoCamera restored scalar flag-word access")
    required_source = (
        "this->focusChargeFrames",
        "camera->chargeUiState = PHOTO_CAMERA_CHARGE_UI_FULL",
        "camera->chargeUiState = PHOTO_CAMERA_CHARGE_UI_BELOW_FULL",
    )
    for fact in required_source:
        if fact not in source:
            fail(f"PhotoCamera shared state protocol lost fact: {fact}")
    for retired in (
        "struct PhotoAnmManagerView",
        "PhotoAnmManager()",
        "PhotoAnmId(",
        "->FindVm(",
        "->SetVmInterrupt(",
        "->RemoveVm(",
        "->SetVmPosition(",
        "PhotoAnmCreatedPositionEmissionAdapter",
        "TH095_PHOTO_ANM_SET_CREATED_POSITION",
    ):
        if retired in source:
            fail(f"PhotoCamera restored a retired ANM handle adapter: {retired}")

    for retired in (
        "struct PhotoSoundPlayerView",
        "reinterpret_cast<PhotoSoundPlayerView *>",
    ):
        if retired in source:
            fail(f"PhotoCamera restored duplicate SoundPlayer ABI: {retired}")
    for fact in (
        "static inline SoundPlayer *PhotoSoundPlayer()",
        "return &g_SoundPlayer;",
    ):
        if fact not in source:
            fail(f"PhotoCamera lost canonical SoundPlayer access: {fact}")
    if source.count("PhotoSoundPlayer()->") != 13:
        fail("PhotoCamera sound calls escaped the canonical SoundPlayer route")

    for retired in (
        "struct PhotoStageControllerView",
        "g_PhotoStageController",
    ):
        if retired in source:
            fail(f"PhotoCamera restored false PhotoEffect owner: {retired}")
    for fact in (
        '#include "PhotoEffectRuntime.hpp"',
        "g_PhotoEffectManager->CountNearbyTargets(",
        "g_PhotoEffectManager->CountPhotoTargets(",
    ):
        if fact not in source:
            fail(f"PhotoCamera lost canonical PhotoEffect owner access: {fact}")

    effect_header = (SRC / "PhotoEffectRuntime.hpp").read_text(encoding="utf-8")
    if any(name in effect_header for name in PROFILE_NAMES):
        fail("PhotoEffectRuntime.hpp must use one profile-independent layout")
    if "extern PhotoEffectManager *g_PhotoEffectManager;" not in effect_header:
        fail("PhotoEffectRuntime.hpp lost the shared PhotoEffect manager slot")

    exact_sources = (
        source,
        (SRC / "PhotoGame.cpp").read_text(encoding="utf-8"),
        (SRC / "PhotoStage.cpp").read_text(encoding="utf-8"),
    )
    if any("PhotoAnmVmId::operator==" in text for text in exact_sources):
        fail("Photo ANM handle restored the historical proxy comparison method")
    if not all("PhotoAnmVmIdValue(0).value" in text for text in exact_sources):
        fail("Photo ANM handle lost the compiler-proved zero temporary shape")

    manifest = (ROOT / "config" / "match-units.toml").read_text(encoding="utf-8")
    for retired in (
        "?GetVm@PhotoAnmVmId@th095@@",
        "?SetInterrupt@PhotoAnmVmId@th095@@",
        "@PhotoAnmLoadedView@th095@@",
        "?g_PhotoStageController@th095@@",
        "@PhotoStageControllerView@th095@@",
        "?FindVm@PhotoAnmManagerView@th095@@",
        "?SetVmInterrupt@PhotoAnmManagerView@th095@@",
        "?RemoveVm@PhotoAnmManagerView@th095@@",
        "?SetVmPosition@PhotoAnmManagerView@th095@@",
        "@PhotoSoundPlayerView@th095@@",
        "@AnmVmCreateEmission@th095@@",
    ):
        if retired in manifest:
            fail(f"PhotoCamera manifest restored proxy ABI: {retired}")
    required_manifest = (
        "?CreateVm@AnmLoaded@th095@@QAE?AUAnmVmIdStorage@2@HH@Z",
        "?SetSprite@AnmLoaded@th095@@",
        "?SetAndExecuteScript@AnmLoaded@th095@@",
        "?InitializeVm@AnmLoaded@th095@@",
        "?g_PhotoEffectManager@th095@@3PAUPhotoEffectManager@1@A",
        "?CountNearbyTargets@PhotoEffectManager@th095@@QAEHPAUFloat3@2@M@Z",
        "?CountPhotoTargets@PhotoEffectManager@th095@@QAEHPAUFloat3@2@0@Z",
        "?GetVm@AnmManager@th095@@QAEPAUAnmVm@2@UAnmVmIdStorage@2@@Z",
        "?SetInterrupt@AnmManager@th095@@QAEXUAnmVmIdStorage@2@H@Z",
        "?MarkVmForDeletion@AnmManager@th095@@QAEXUAnmVmIdStorage@2@@Z",
        "?SetPosition@AnmManager@th095@@QAEXUAnmVmIdStorage@2@PBUFloat3@2@@Z",
        "?PlaySoundByIdx@SoundPlayer@th095@@QAEXW4SoundIdx@2@H@Z",
        "?PlaySoundPositionedByIdx@SoundPlayer@th095@@QAEXW4SoundIdx@2@M@Z",
        "?StopSoundByIdx@SoundPlayer@th095@@QAEXW4SoundIdx@2@@Z",
    )
    for symbol in required_manifest:
        if symbol not in manifest:
            fail(f"PhotoCamera manifest lost canonical/emission ABI: {symbol}")
    for retired in ("@EclAnmHandleEmission@", "@FrontEndAnmManagerEmission@",
                    "@PhotoAnmCreatedPositionEmissionAdapter@"):
        if retired in manifest:
            fail(f"ANM handle manifest restored a retired adapter: {retired}")

    game = (SRC / "PhotoGame.cpp").read_text(encoding="utf-8")
    if "this->chargeUiState = PHOTO_CAMERA_CHARGE_UI_INITIAL;" not in game:
        fail("PhotoCamera initialization lost the named charge UI initial state")


def check_ecl_photo_player_owner() -> None:
    allocation = (SRC / "PhotoGamePlayer.hpp").read_text(encoding="utf-8")
    camera = (SRC / "PhotoCamera.hpp").read_text(encoding="utf-8")
    if any(profile in source for source in (allocation, camera)
           for profile in PROFILE_NAMES):
        fail("PlayerInf and camera must use one layout across profiles")

    for fact in (
        "AnmVm effectVm;",
        "PhotoPlayerMovementDirection movementState;",
        "PhotoPlayerCameraTrackingMode cameraTrackingMode;",
        "offsetof(PhotoPlayer, effectAnm) == 0x0004",
        "offsetof(PhotoPlayer, effectVm) == 0x0008",
        "offsetof(PhotoPlayer, movementState) == 0x02d4",
        "offsetof(PhotoPlayer, cameraTrackingMode) == 0x02d8",
        "offsetof(PhotoPlayer, completionTimer) == 0x0420",
        "offsetof(PhotoPlayer, playerPosition) == 0x1e30",
        "offsetof(PhotoPlayer, camera) == 0x1e3c",
    ):
        if fact not in allocation:
            fail(f"canonical PlayerInf layout lost fact: {fact}")
    if "offsetof(PhotoCameraState, photoLimit) == 0xbb0" not in camera:
        fail("canonical camera layout lost the photo limit")
    if any(re.search(r"\b(?:class|struct)\s+PhotoPlayer(?:RuntimeView|CameraRuntimeView)\b",
                     source) for source in (allocation, camera)):
        fail("retired PlayerInf storage projection was restored")

    if "f32 AngleToPoint(const Float3 *point);" not in allocation:
        fail("PlayerInf lost its forward angle method")
    if "f32 AngleFromPoint(Float3 *position);" not in allocation:
        fail("PlayerInf lost its reverse angle method")

    for name in ("PhotoCamera.cpp", "PhotoStage.cpp",
                 "EclDependencies.cpp", "EnemyShotDispatch.cpp"):
        source = (SRC / name).read_text(encoding="utf-8")
        if '#include "PhotoGamePlayer.hpp"' not in source or "g_PhotoPlayer" not in source:
            fail(f"{name} must consume the typed PlayerInf owner")
        if any(token in source for token in (
            "PhotoCameraPlayerEmission", "PhotoGameStateView",
            "PhotoPlayerRuntimeView", "PhotoStageCameraView",
        )):
            fail(f"{name} restored a retired PlayerInf projection")

    ecl_run = (SRC / "ecl" / "EclRun.cpp").read_text(encoding="utf-8")
    if '#include "../PhotoGamePlayer.hpp"' not in ecl_run:
        fail("EclRun must consume the canonical PlayerInf declaration")
    if (SRC / "ecl" / "PhotoCameraEclEmission.hpp").exists():
        fail("retired PhotoCameraEclEmission.hpp must not be restored")

    high = (SRC / "ecl" / "EclRunHigh.inl").read_text(encoding="utf-8")
    if "camera->photoLimit = value;" not in high:
        fail("RunEcl camera-limit assignment lost the canonical photoLimit field")

    target = (SRC / "ecl" / "EclRunTargetHigh.inl").read_text(encoding="utf-8")
    if not re.search(r"AssignPhotoCameraLimit\(\s*&g_PhotoPlayer->camera,", target):
        fail("RunEcl opcode 141 must derive the camera subobject from PlayerInf")

    for name, count in (("EclRunLow.inl", 2), ("EclRunTargetPhoto.inl", 4)):
        handlers = (SRC / "ecl" / name).read_text(encoding="utf-8")
        if handlers.count("g_PhotoPlayer->AngleFromPoint(") != count:
            fail(f"{name} must call the canonical PlayerInf angle method")


def check_ecl_comparison_dispatch() -> None:
    names = explicit_enum(
        SRC / "EclInstruction.hpp",
        "EclComparisonOpcode",
        "ECL_COMPARE_",
        list(range(40, 52)),
    )
    for path in (SRC / "ecl" / "EclRunLow.inl", SRC / "EclDependencies.cpp"):
        source = path.read_text(encoding="utf-8")
        cases = re.findall(r"\bcase\s+(ECL_COMPARE_\w+)\s*:", source)
        if set(cases) != set(names) or len(cases) != len(names):
            fail(f"{path.relative_to(SRC)} must dispatch all twelve named ECL comparisons")


def check_ecl_dispatch_domains() -> None:
    ecl = SRC / "ecl"
    definitions = (SRC / "EclInstruction.hpp", ecl / "EclRunLow.inl",
                   ecl / "EclRunHigh.inl", ecl / "EclShotOpcode.hpp")
    entries = [entry for path in definitions for entry in re.findall(
        rf"\b(ECL_(?:OPCODE|COMPARE)_\w+)\s*=\s*({INTEGER_LITERAL})",
        source_without_comments(path.read_text(encoding="utf-8")),
    )]
    names = {name: int(value.rstrip("uUlL"), 0) for name, value in entries}
    # Retail jump table at 0x0040F843. Explicit no-op 3 also advances.
    expected = set(range(1, 159)) - {57, 61, 110, 111, 122, 123, 125, 127, 129, 134}
    if len(entries) != len(names) or sorted(names.values()) != sorted(expected):
        fail("RunEcl must name each handled opcode and leave its default holes unassigned")
    dispatch = "\n".join(source_without_comments((ecl / name).read_text(encoding="utf-8"))
                         for name in ("EclRunLow.inl", "EclRunTargetHigh.inl", "EclRunTargetPhoto.inl"))
    reject_numeric_cases(dispatch, "RunEcl dispatch")
    cases = re.findall(r"\bcase\s+(\w+)\s*:", dispatch)
    if sorted(cases) != sorted(names):
        fail("RunEcl must dispatch each named opcode exactly once")
    nop = next(name for name, value in names.items() if value == 3)
    if not re.search(rf"\bcase\s+{nop}\s*:\s*break\s*;", dispatch):
        fail("ECL opcode 3 must remain an explicit no-op")
    run = source_without_comments(function_body(ecl / "EclRun.cpp", "ZunResult PhotoEclManager::RunEcl("))
    switch = re.search(r"\bswitch\s*\(\s*instruction->opcode\s*\)", run)
    if switch is None:
        fail("RunEcl must switch on the instruction opcode")
    body = braced_body_after(run, switch.end(), "RunEcl opcode dispatch")
    if not re.search(r"\bdefault\s*:\s*break\s*;", body):
        fail("RunEcl's unhandled opcodes must use the default instruction advance")

    # Retail timeline table at 0x00416722. The five holes take the default advance.
    timeline = explicit_enum(SRC / "PhotoEnemyTimelineFormat.hpp", "PhotoEnemyTimelineOpcode",
                             "TIMELINE_", [0, 1, 2, 3, 4, 5, 8, 10, 11, 12, 15])
    body = source_without_comments(function_body(SRC / "EnemyManagerUpdate.cpp", "void PhotoEnemyTimeline::Run()"))
    reject_numeric_cases(body, "ECL timeline dispatch")
    cases = re.findall(r"\bcase\s+(\w+)\s*:", body)
    if sorted(cases) != sorted(timeline):
        fail("ECL timeline must dispatch each named opcode exactly once")


def check_ecl_resolver_owner() -> None:
    header = SRC / "ecl" / "EclOperands.hpp"
    explicit_enum(
        header, "EclLocalOperandSelector", "ECL_LOCAL_",
        [*range(0x2710, 0x2720), *range(0x2724, 0x2728), *range(0x275d, 0x2761)],
    )
    entries = re.findall(rf"\b(ECL_\w+)\s*=\s*({INTEGER_LITERAL})",
                         source_without_comments(header.read_text(encoding="utf-8")))
    names = {name: int(value.rstrip("uUlL"), 0) for name, value in entries}
    readable = set(range(0x2710, 0x2766)) - {0x2728, 0x2729}
    if len(names) != len(entries) or sorted(names.values()) != sorted(readable):
        fail("ECL selector names must cover the observed readable domain and leave its holes unassigned")
    int_reads = readable - {*range(0x274e, 0x2752), 0x2765}
    int_writes = {*range(0x2710, 0x2718), *range(0x2724, 0x2728),
                  *range(0x2734, 0x2738), *range(0x273c, 0x2740), 0x2731, 0x2733, 0x275b, 0x275c}
    float_writes = {*range(0x2718, 0x2720), *range(0x272a, 0x2730),
                    *range(0x2738, 0x273c), *range(0x2740, 0x2751), *range(0x275d, 0x2761)}
    for filename, signature, expected in (
        ("EclOperandsInt.cpp", "ResolveInt(PhotoEnemy *enemy", int_reads),
        ("EclOperandsIntLValue.cpp", "PhotoEnemy *enemy, i32 *operand", int_writes),
        ("EclOperandsFloatLValue.cpp", "PhotoEnemy *enemy, f32 *operand", float_writes),
        ("EclOperandsFloat.cpp", "PhotoEnemy::ResolveFloat(f32 operand", readable),
    ):
        body = source_without_comments(function_body(SRC / filename, signature))
        cases = re.findall(r"\bcase\s+(?:EclOperands::)?([^:\s]+)\s*:", body)
        if len(cases) != len(expected) or {names.get(case) for case in cases} != expected:
            fail(f"{filename} must use the target-backed ECL selector subset")
        if not re.search(r"\bdefault\s*:\s*return\s+operand\s*;", body):
            fail(f"{filename} must return the unchanged inline operand for an unhandled selector")
        if "LValue" in filename and not re.search(
            r"\bif\s*\(\s*flagIndex\s*>=\s*0\s*&&\s*!\(flags\s*&\s*\(1\s*<<\s*flagIndex\)\)\s*\)\s*return\s+operand\s*;",
            body,
        ):
            fail(f"{filename} must keep an unset flagged operand inline while resolving negative flag indices")
    for filename in ("EclRun.cpp", "EclRunHigh.inl"):
        source = (SRC / "ecl" / filename).read_text(encoding="utf-8")
        if "EnemyFloatOperandView" in source or "EnemyFloatOperandEclEmission" in source:
            fail(f"{filename} restored the retired float resolver adapter")


def check_photo_straight_laser_packet() -> None:
    header = (SRC / "PhotoStraightLaserArgs.hpp").read_text(encoding="utf-8")
    if any(name in header for name in PROFILE_NAMES):
        fail("canonical straight-laser packet must be profile-independent")
    if len(re.findall(r"\bstruct\s+PhotoStraightLaserSpawnArgs\s*\{", header)) != 1:
        fail("PhotoStraightLaserArgs.hpp must define exactly one canonical packet")
    required_layout = (
        "sizeof(PhotoStraightLaserSpawnArgs) == 0x28",
        "offsetof(PhotoStraightLaserSpawnArgs, angle) == 0x0c",
        "offsetof(PhotoStraightLaserSpawnArgs, maximumLength) == 0x10",
        "offsetof(PhotoStraightLaserSpawnArgs, initialLength) == 0x14",
        "offsetof(PhotoStraightLaserSpawnArgs, terminalDistance) == 0x18",
        "offsetof(PhotoStraightLaserSpawnArgs, width) == 0x1c",
        "offsetof(PhotoStraightLaserSpawnArgs, speed) == 0x20",
        "offsetof(PhotoStraightLaserSpawnArgs, type) == 0x24",
        "offsetof(PhotoStraightLaserSpawnArgs, color) == 0x26",
        "0x0041DBD0",
        "0x0041E0C0",
        "0x0041E2C0",
    )
    for fact in required_layout:
        if fact not in header:
            fail(f"canonical straight-laser packet lost evidence/layout fact: {fact}")

    high = (SRC / "ecl" / "EclRunHigh.inl").read_text(encoding="utf-8")
    target_photo = (SRC / "ecl" / "EclRunTargetPhoto.inl").read_text(
        encoding="utf-8"
    )
    photo_effect = (SRC / "PhotoEffect.cpp").read_text(encoding="utf-8")
    owner = (SRC / "PhotoStraightLaser.hpp").read_text(encoding="utf-8")
    for path, text in (
        ("ecl/EclRunHigh.inl", high),
        ("ecl/EclRunTargetPhoto.inl", target_photo),
        ("PhotoEffect.cpp", photo_effect),
    ):
        if "PhotoEffectArgsSmall" in text:
            fail(f"{path} restored the retired straight-laser packet projection")
        if "TH095_SMALL_EFFECT_" in text:
            fail(f"{path} restored profile-selected straight-laser access macros")

    if '#include "../PhotoStraightLaserArgs.hpp"' not in high:
        fail("RunEcl high declarations must consume the canonical straight-laser packet")
    if target_photo.count("PhotoStraightLaserSpawnArgs args;") != 2:
        fail("RunEcl photo handlers must construct the canonical packet twice")
    for member in ("speed", "maximumLength", "initialLength", "width"):
        if f"args.{member}" not in target_photo:
            fail(f"RunEcl photo handlers lost canonical packet member: {member}")

    if '#include "PhotoStraightLaserArgs.hpp"' not in owner:
        fail("PhotoStraightLaser.hpp must consume the canonical straight-laser packet")
    if any(profile in owner for profile in PROFILE_NAMES):
        fail("PhotoStraightLaser.hpp must declare one profile-independent owner")
    for fact in (
        "sizeof(PhotoStraightLaser) == 0x610",
        "offsetof(PhotoStraightLaser, spawn) == 0x50",
        "offsetof(PhotoStraightLaser, bodyVm) == 0x78",
        "offsetof(PhotoStraightLaser, tailVm) == 0x344",
    ):
        if fact not in owner:
            fail(f"PhotoStraightLaser.hpp lost canonical layout: {fact}")
    for fact in (
        '#include "PhotoStraightLaser.hpp"',
        "static_cast<const PhotoStraightLaserSpawnArgs *>(args)",
        "this->length = this->spawn.initialLength",
        "args.terminalDistance",
    ):
        if fact not in photo_effect:
            fail(f"PhotoEffect lost canonical packet consumer/producer: {fact}")
    if (SRC / "PhotoEffectExact.inl").exists():
        fail("PhotoEffect must keep one shared implementation")

    rotating_header = (SRC / "PhotoRotatingLaserArgs.hpp").read_text(
        encoding="utf-8"
    )
    if (
        "PhotoRotatingLaserSpawnArgs" in header
        or "PhotoStraightLaserSpawnArgs" in rotating_header
    ):
        fail("straight- and rotating-laser packets must keep distinct owners")


def check_photo_rotating_laser_packet() -> None:
    header = (SRC / "PhotoRotatingLaserArgs.hpp").read_text(encoding="utf-8")
    if any(name in header for name in PROFILE_NAMES):
        fail("canonical rotating-laser packet must be profile-independent")
    if len(re.findall(r"\bstruct\s+PhotoRotatingLaserSpawnArgs\s*\{", header)) != 1:
        fail("PhotoRotatingLaserArgs.hpp must define exactly one canonical packet")
    required_layout = (
        "sizeof(PhotoRotatingLaserSpawnArgs) == 0x48",
        "offsetof(PhotoRotatingLaserSpawnArgs, velocity) == 0x0c",
        "offsetof(PhotoRotatingLaserSpawnArgs, angle) == 0x18",
        "offsetof(PhotoRotatingLaserSpawnArgs, angularVelocity) == 0x1c",
        "offsetof(PhotoRotatingLaserSpawnArgs, maximumLength) == 0x20",
        "offsetof(PhotoRotatingLaserSpawnArgs, initialLength) == 0x24",
        "offsetof(PhotoRotatingLaserSpawnArgs, maximumWidth) == 0x28",
        "offsetof(PhotoRotatingLaserSpawnArgs, speed) == 0x2c",
        "offsetof(PhotoRotatingLaserSpawnArgs, startupDuration) == 0x30",
        "offsetof(PhotoRotatingLaserSpawnArgs, growthDuration) == 0x34",
        "offsetof(PhotoRotatingLaserSpawnArgs, sustainDuration) == 0x38",
        "offsetof(PhotoRotatingLaserSpawnArgs, fadeDuration) == 0x3c",
        "offsetof(PhotoRotatingLaserSpawnArgs, type) == 0x40",
        "offsetof(PhotoRotatingLaserSpawnArgs, color) == 0x42",
        "offsetof(PhotoRotatingLaserSpawnArgs, flags) == 0x44",
        "0x0041DBD0",
        "0x0041F380",
        "0x0041F550",
    )
    for fact in required_layout:
        if fact not in header:
            fail(f"canonical rotating-laser packet lost evidence/layout fact: {fact}")

    high = (SRC / "ecl" / "EclRunHigh.inl").read_text(encoding="utf-8")
    target_photo = (SRC / "ecl" / "EclRunTargetPhoto.inl").read_text(
        encoding="utf-8"
    )
    extended = (SRC / "EclExtended.cpp").read_text(encoding="utf-8")
    photo_effect = (SRC / "PhotoEffect.cpp").read_text(encoding="utf-8")
    owner = (SRC / "PhotoRotatingLaser.hpp").read_text(encoding="utf-8")
    retired_projections = (
        "PhotoEffectArgs args;",
        "ExtendedPhotoEffectArgs",
        "ExtendedPhotoEffectNode",
        "PhotoEffectArgsView",
        "TH095_EFFECT_ANGULAR_VELOCITY",
        "TH095_EFFECT_MAXIMUM_LENGTH",
        "TH095_EFFECT_INITIAL_LENGTH",
        "TH095_EFFECT_MAXIMUM_WIDTH",
        "TH095_EFFECT_FOLLOW_PHOTO_TARGET",
        "TH095_EXT_EFFECT_ANGULAR_VELOCITY",
        "TH095_EXT_EFFECT_MAXIMUM_LENGTH",
        "TH095_EXT_EFFECT_INITIAL_LENGTH",
        "TH095_EXT_EFFECT_MAXIMUM_WIDTH",
        "TH095_EXT_EFFECT_FOLLOW_PHOTO_TARGET",
    )
    for path, text in (
        ("ecl/EclRunHigh.inl", high),
        ("ecl/EclRunTargetPhoto.inl", target_photo),
        ("EclExtended.cpp", extended),
        ("PhotoEffect.cpp", photo_effect),
    ):
        if re.search(r"\bstruct\s+PhotoEffectArgs\b", text):
            fail(f"{path} restored the retired PhotoEffectArgs type")
        for token in retired_projections:
            if token in text:
                fail(f"{path} restored retired rotating-laser projection: {token}")

    if '#include "../PhotoRotatingLaserArgs.hpp"' not in high:
        fail("RunEcl high declarations must consume the canonical rotating packet")
    if target_photo.count("PhotoRotatingLaserSpawnArgs args;") != 7:
        fail("RunEcl target photo handlers must construct the canonical packet seven times")
    for member in (
        "velocity.x",
        "angularVelocity",
        "maximumLength",
        "initialLength",
        "maximumWidth",
        "speed",
        "startupDuration",
        "growthDuration",
        "sustainDuration",
        "fadeDuration",
        "followPhotoTarget",
    ):
        if f"args.{member}" not in target_photo:
            fail(f"RunEcl rotating handlers lost canonical packet member: {member}")

    if '#include "PhotoRotatingLaserArgs.hpp"' not in owner:
        fail("PhotoRotatingLaser.hpp must consume the canonical rotating packet")
    if any(profile in owner for profile in PROFILE_NAMES):
        fail("PhotoRotatingLaser.hpp must declare one profile-independent owner")
    for fact in (
        "sizeof(PhotoRotatingLaser) == 0x630",
        "offsetof(PhotoRotatingLaser, spawn) == 0x50",
        "offsetof(PhotoRotatingLaser, bodyVm) == 0x98",
        "offsetof(PhotoRotatingLaser, tailVm) == 0x364",
    ):
        if fact not in owner:
            fail(f"PhotoRotatingLaser.hpp lost canonical layout: {fact}")
    for name, consumer in (
        ("EclExtended.cpp", extended),
        ("PhotoEffect.cpp", photo_effect),
    ):
        if '#include "PhotoRotatingLaser.hpp"' not in consumer:
            fail(f"{name} must consume the shared rotating-laser owner")
    for fact in (
        "PhotoRotatingLaserSpawnArgs args;",
        "locals.args.maximumLength",
        "locals.args.followPhotoTarget",
        "effect->tailVm.drawEnabled = 0;",
    ):
        if fact not in extended:
            fail(f"EclExtended lost canonical rotating packet producer/owner: {fact}")

    for fact in (
        "static_cast<const PhotoRotatingLaserSpawnArgs *>(args)",
        "this->spawn.angularVelocity",
        "this->spawn.followPhotoTarget",
        "this->spawn.velocity",
    ):
        if fact not in photo_effect:
            fail(f"PhotoEffect lost canonical rotating packet consumer: {fact}")


def check_small_closed_domains() -> None:
    explicit_enum(
        SRC / "Chain.hpp",
        "ChainCalcPriority",
        "CHAIN_CALC_",
        [priority for priority in range(18) if priority != 3],
    )
    explicit_enum(
        SRC / "Chain.hpp",
        "ChainDrawPriority",
        "CHAIN_DRAW_",
        [priority for priority in range(31) if priority != 22],
    )
    explicit_enum(
        SRC / "ScreenEffect.cpp",
        "ScreenShakeOffsetChoice",
        "SCREEN_SHAKE_OFFSET_",
        [0, 1, 2],
    )
    explicit_enum(
        SRC / "PhotoCardInfo.hpp",
        "PhotoCardInfoState",
        "PHOTO_CARD_INFO_STATE_",
        [0, 1],
    )
    explicit_enum(
        SRC / "ReplayManagerMode.hpp",
        "ReplayManagerMode",
        "REPLAY_MANAGER_",
        [0, 1, 2],
    )
    explicit_enum(
        SRC / "GameColorMode.hpp",
        "GameColorModeValue",
        "GAME_COLOR_MODE_",
        [0, 1, 2],
    )
    explicit_enum(
        SRC / "SupervisorViewportSlot.hpp",
        "SupervisorViewportSlot",
        "SUPERVISOR_VIEWPORT_",
        [0, 1, 2],
    )


def check_background_anm_owner(source_text: dict[str, str] | None = None) -> None:
    overrides = source_text or {}
    texts = {name: source_without_comments(overrides.get(
        name, (SRC / name).read_text(encoding="utf-8")))
        for name in ("AnmManager.hpp", "Background.cpp")}
    owner = texts["AnmManager.hpp"]
    expected = {
        "SetMixColorDefault()": "this->useMixColor = 0; this->color.color = 0x80808080;",
        "SetMixColor(u32 color)": "this->useMixColor = 1; this->color.color = color;",
    }
    for signature, statements in expected.items():
        start = owner.find("void " + signature)
        if start < 0:
            fail(f"canonical ANM owner lost {signature}")
        body = braced_body_after(owner, start, signature)
        if re.sub(r"\s+", " ", body).strip() != statements:
            fail(f"canonical ANM {signature} must preserve its ordered flag/color publication")
    background = texts["Background.cpp"]
    if "BackgroundAnmManagerView" in background:
        fail("Background restored a duplicate ANM storage projection")
    for method in ("SetMixColor", "SetMixColorDefault"):
        if len(re.findall(r"\bg_AnmManager\s*->\s*" + method + r"\(", background)) != 2:
            fail(f"Background must publish {method} through the canonical ANM receiver")
    if re.search(r"BackgroundSetCameraModePhase\(\s*AnmManager\s*\*anmManager\s*,\s*i32 mode\)", background) is None:
        fail("Background's legacy-byte publication must use the canonical ANM owner")
    if ("offsetof(AnmManager, cameraMode) == 0x1768" not in owner or
            "sizeof(((AnmManager *)0)->cameraMode) == 1" not in owner):
        fail("legacy +0x1768 storage must retain its canonical byte layout")


def check_anm_alignment(source_text: dict[str, str] | None = None) -> None:
    overrides = source_text or {}
    names = ("AnmAlignment.hpp", "AnmManager.hpp", "AnmWireFormat.hpp",
             "AnmManager.cpp", "AnmDrawCore.cpp", "AsciiManager.cpp", "PhotoEffect.cpp")
    texts = {name: source_without_comments(overrides.get(
        name, (SRC / name).read_text(encoding="utf-8"))) for name in names}
    owner = texts["AnmAlignment.hpp"]
    expected = {"ANM_ALIGNMENT_CENTER": 0, "ANM_ALIGNMENT_START": 1,
                "ANM_ALIGNMENT_END": 2, "ANM_ALIGNMENT_UNHANDLED": 3}
    match = re.search(r"enum\s+AnmAlignment\s*\{([^}]+)\}", owner)
    parts = [part.strip() for part in match[1].split(",") if part.strip()] if match else []
    entries = [re.fullmatch(r"(ANM_ALIGNMENT_\w+)\s*=\s*(\d+)", part) for part in parts]
    if (len(parts) != len(expected) or not all(entries) or
            {entry[1]: int(entry[2]) for entry in entries} != expected):
        fail("ANM alignment must preserve its complete explicit two-bit domain")
    if re.search(r"\b(?:TH095_MATCH_EXACT|DIFFBUILD)\b", owner):
        fail("ANM alignment vocabulary must be profile-independent")
    for axis in ("X", "Y"):
        if len(re.findall(r"\bu32\s+alignment" + axis + r"\s*:\s*2\s*;", texts["AnmManager.hpp"])) != 1:
            fail("AnmManager.hpp: alignment must retain unsigned two-bit storage")
    if re.search(r"u32\s+scriptDisabled\s*:\s*1\s*;\s*u32\s+alignmentX\s*:\s*2\s*;\s*u32\s+alignmentY\s*:\s*2\s*;\s*u32\s+renderModeBits\s*:\s*4\s*;", texts["AnmManager.hpp"]) is None:
        fail("canonical ANM alignment must retain physical bits 18..21")
    if re.search(r"\bANM_OP_ALIGNMENT\s*=\s*65\s*,", texts["AnmWireFormat.hpp"]) is None:
        fail("alignment opcode must retain serialized value 65")
    if re.search(r"case\s+ANM_OP_ALIGNMENT\s*:\s*vm->alignmentX\s*=\s*currentInstr->shortArgs\[0\]\s*;\s*vm->alignmentY\s*=\s*currentInstr->shortArgs\[1\]\s*;\s*break\s*;", texts["AnmManager.cpp"]) is None:
        fail("alignment opcode must retain two literal short operands independent of varMask")
    dispatch = texts["AnmDrawCore.cpp"]
    switches = list(re.finditer(r"\bswitch\s*\(\s*vm->alignment[XY]\s*\)", dispatch))
    if len(switches) != 12:
        fail("review the six ANM geometry consumers before changing alignment dispatch")
    for switch in switches:
        body = braced_body_after(dispatch, switch.start(), "ANM alignment dispatch")
        if (re.findall(r"\bcase\s+([^:]+):", body) !=
                ["ANM_ALIGNMENT_START", "ANM_ALIGNMENT_CENTER", "ANM_ALIGNMENT_END"] or
                re.search(r"\bdefault\s*:", body)):
            fail("alignment dispatch must preserve its 1/0/2 handlers and absent value-3 handler")
    writers = {
        "AnmManager.cpp": [("X", "currentInstr->shortArgs[0]"), ("Y", "currentInstr->shortArgs[1]")],
        "AsciiManager.cpp": [("X", "ANM_ALIGNMENT_START"), ("Y", "ANM_ALIGNMENT_START")] * 2,
        "PhotoEffect.cpp": [("X", "ANM_ALIGNMENT_CENTER"), ("Y", "ANM_ALIGNMENT_END")] * 2,
    }
    for name in names:
        actual = [(axis, value.strip()) for axis, value in re.findall(
            r"\balignment([XY])\s*=(?!=)\s*([^;]+);", texts[name])]
        if actual != writers.get(name, []):
            fail(f"{name}: alignment writers left the reviewed producer set")
    for path in SRC.rglob("*"):
        if path.suffix not in (".hpp", ".cpp", ".inl"):
            continue
        name = path.relative_to(SRC).as_posix()
        text = texts.get(name)
        if text is None:
            text = source_without_comments(path.read_text(encoding="utf-8"))
            if re.search(r"\balignment[XY]\b", text):
                fail(f"{name}: review new ANM alignment access before extending this protocol")
        if re.search(r"\b(?:renderStateA|renderStateB|ANM_OP_RENDER_STATE)\b", text):
            fail(f"{name}: retired provisional alignment vocabulary returned")


def check_anm_blend_mode(source_text: dict[str, str] | None = None) -> None:
    overrides = source_text or {}
    names = ("AnmBlendMode.hpp", "AnmManager.hpp", "AnmManager.cpp",
             "AnmDrawCore.cpp", "Main.cpp", "SupervisorOnUpdate.inl",
             "ScreenEffectDraw.cpp")
    texts = {name: source_without_comments(overrides.get(
        name, (SRC / name).read_text(encoding="utf-8"))) for name in names}
    owner = texts["AnmBlendMode.hpp"]
    domains = {
        "AnmBlendMode": {"ANM_BLEND_ALPHA": 0, "ANM_BLEND_ADDITIVE": 1,
                         "ANM_BLEND_ADDITIVE_3D_ONLY": 2, "ANM_BLEND_UNHANDLED": 3},
        "AnmBlendCacheState": {"ANM_BLEND_CACHE_INVALIDATED": 3},
    }
    for domain, expected in domains.items():
        match = re.search(r"enum\s+" + domain + r"\s*\{([^}]+)\}", owner)
        parts = [part.strip() for part in match[1].split(",") if part.strip()] if match else []
        entries = [re.fullmatch(r"(ANM_BLEND_\w+)\s*=\s*(0x[0-9a-fA-F]+|\d+)", part) for part in parts]
        if (len(parts) != len(expected) or not all(entries) or
                {entry[1]: int(entry[2], 0) for entry in entries} != expected):
            fail(f"{domain}: preserve the complete explicit destination-blend/cache domain")
    if re.search(r"\b(?:TH095_MATCH_EXACT|DIFFBUILD)\b", owner):
        fail("ANM blend vocabulary must be profile-independent")
    manager = texts["AnmManager.hpp"]
    if re.search(r"\bu8\s+cachedBlendMode\s*;", manager) is None:
        fail("AnmManager.hpp: blend cache storage must remain one byte")
    match = re.search(r"void\s+InvalidateBlendMode\(\)\s*\{([^}]+)\}", manager)
    if match is None or re.fullmatch(
        r"\s*this->cachedBlendMode\s*=\s*(?:th095::)?ANM_BLEND_CACHE_INVALIDATED\s*;\s*", match[1]
    ) is None:
        fail("AnmManager.hpp: blend invalidation must only store its cache sentinel")
    if len(re.findall(r"\bu32\s+blendMode\s*:\s*2\s*;", texts["AnmManager.hpp"])) != 1:
        fail("AnmManager.hpp: preserve the VM selector's unsigned two-bit representation")
    if "offsetof(AnmManager, cachedBlendMode) == 0x1764" not in texts["AnmManager.hpp"]:
        fail("ANM blend cache lost its canonical offset assertion")
    if "this->blendMode = ANM_BLEND_ADDITIVE;" not in texts["AnmManager.hpp"]:
        fail("ANM additive producer must use its named selector")
    if re.search(r"case\s+ANM_OP_BLEND_MODE\s*:\s*vm->blendMode\s*=\s*currentInstr->intArgs\[0\]\s*;\s*break\s*;", texts["AnmManager.cpp"]) is None:
        fail("ANM blend opcode must retain its literal, varMask-independent producer")
    expected_writes = {
        "AnmManager.hpp": ["ANM_BLEND_CACHE_INVALIDATED"],
        "AnmManager.cpp": ["ANM_BLEND_ALPHA"],
        "AnmDrawCore.cpp": ["vm->blendMode", "vm->blendMode"],
        "Main.cpp": [], "SupervisorOnUpdate.inl": [],
        "ScreenEffectDraw.cpp": [],
    }
    for name, expected in expected_writes.items():
        writes = re.findall(r"\bcachedBlendMode\s*=(?!=)\s*([^;]+);", texts[name])
        if [value.strip().removeprefix("th095::") for value in writes] != expected:
            fail(f"{name}: blend-cache writers left the closed protocol")
    for suffix, expected in (
        ("3D", [("ANM_BLEND_ALPHA", "D3DBLEND_INVSRCALPHA"), ("ANM_BLEND_ADDITIVE", "D3DBLEND_ONE"), ("ANM_BLEND_ADDITIVE_3D_ONLY", "D3DBLEND_ONE")]),
        ("", [("ANM_BLEND_ALPHA", "D3DBLEND_INVSRCALPHA"), ("ANM_BLEND_ADDITIVE", "D3DBLEND_ONE")]),
    ):
        signature = "void AnmManager::SetRenderStateForVm" + suffix + "(AnmVm *vm)"
        text = texts["AnmDrawCore.cpp"]
        body = braced_body_after(text, text.index(signature), signature)
        cases = re.findall(r"\bcase\s+([^:]+):", body)
        handlers = re.findall(r"case\s+(ANM_BLEND_\w+)\s*:\s*g_Supervisor.d3dDevice->SetRenderState\(\s*D3DRS_DESTBLEND\s*,\s*(D3DBLEND_\w+)\s*\)\s*;\s*break\s*;", body)
        if [case.strip() for case in cases] != [case for case, _ in expected] or handlers != expected:
            fail(f"{signature}: preserve the distinct 2D/3D destination-state dispatch")
    for path in SRC.rglob("*"):
        if path.suffix not in (".hpp", ".cpp", ".inl"):
            continue
        name = path.relative_to(SRC).as_posix()
        text = texts.get(name)
        if text is None:
            text = source_without_comments(path.read_text(encoding="utf-8"))
            if re.search(r"\b(?:cachedBlendMode|blendMode)\b", text):
                fail(f"{name}: review new ANM blend access before extending this closed protocol")
        if re.search(r"\b(?:currentBlendMode|ClearBlendMode|AnmBlendMode_Unset|AnmBlendMode_Normal|AnmBlendMode_Additive)\b", text):
            fail(f"{name}: retired blend-cache/legacy-domain vocabulary returned")


def check_anm_draw_path(source_text: dict[str, str] | None = None) -> None:
    overrides = source_text or {}
    names = ("AnmDrawPath.hpp", "AnmManager.hpp", "AnmManager.cpp",
             "AnmDrawCore.cpp", "Main.cpp", "SupervisorOnUpdate.inl",
             "ScreenEffectDraw.cpp")
    texts = {name: source_without_comments(overrides.get(
        name, (SRC / name).read_text(encoding="utf-8"))) for name in names}
    owner = texts["AnmDrawPath.hpp"]
    expected = {
        "ANM_DRAW_PATH_INITIAL": 0,
        "ANM_DRAW_PATH_BUFFERED_QUADS": 1,
        "ANM_DRAW_PATH_STREAMED_QUAD": 2,
        "ANM_DRAW_PATH_IMMEDIATE_VERTICES": 3,
        "ANM_DRAW_PATH_INVALIDATED": 255,
    }
    declaration = re.search(r"enum\s+AnmDrawPath\s*\{([^}]+)\}", owner)
    parts = [part.strip() for part in declaration[1].split(",") if part.strip()] if declaration else []
    entries = re.findall(r"\b(ANM_DRAW_PATH_\w+)\s*=\s*(0x[0-9a-fA-F]+|\d+)\b", owner)
    if len(parts) != len(expected) or len(entries) != len(expected) or {name: int(value, 0) for name, value in entries} != expected:
        fail("ANM draw-path domain must retain its five explicit values")
    if re.search(r"\b(?:TH095_MATCH_EXACT|DIFFBUILD)\b", owner):
        fail("ANM draw-path vocabulary must be profile-independent")
    manager = texts["AnmManager.hpp"]
    if re.search(r"\bu8\s+cachedDrawPath\s*;", manager) is None:
        fail("AnmManager.hpp: ANM draw-path storage must remain one byte")
    match = re.search(r"void\s+InvalidateDrawPath\(\)\s*\{([^}]+)\}", manager)
    if match is None or re.fullmatch(
        r"\s*this->cachedDrawPath\s*=\s*(?:th095::)?ANM_DRAW_PATH_INVALIDATED\s*;\s*", match[1]
    ) is None:
        fail("AnmManager.hpp: draw-path invalidation must only publish its byte sentinel")
    if "offsetof(AnmManager, cachedDrawPath) == 0x1766" not in texts["AnmManager.hpp"]:
        fail("ANM draw-path cache lost its canonical offset assertion")
    expected_writes = {
        "AnmManager.hpp": ["ANM_DRAW_PATH_INVALIDATED"],
        "AnmManager.cpp": ["ANM_DRAW_PATH_INITIAL"],
        "AnmDrawCore.cpp": ["ANM_DRAW_PATH_BUFFERED_QUADS", "ANM_DRAW_PATH_STREAMED_QUAD",
                            "ANM_DRAW_PATH_IMMEDIATE_VERTICES", "ANM_DRAW_PATH_IMMEDIATE_VERTICES"],
        "Main.cpp": [], "SupervisorOnUpdate.inl": [],
        "ScreenEffectDraw.cpp": [],
    }
    for name, text in texts.items():
        if re.search(r"\b(?:currentVertexShader|ClearVertexShader|AnmVertexShader)\b", text):
            fail(f"{name}: retired shader-handle vocabulary returned")
        if name in expected_writes:
            writes = re.findall(r"\bcachedDrawPath\s*=(?!=)\s*([^;]+);", text)
            writes = [value.removeprefix("th095::").strip() for value in writes]
            if writes != expected_writes[name]:
                fail(f"{name}: draw-path writers must use the closed named domain")
    name = "Main.cpp"
    if texts[name].count('#include "SupervisorOnUpdate.inl"') != 1 or "Supervisor::OnUpdate(void *arg)" in texts[name]:
        fail(f"{name}: frame update must use the shared callback")
    update = texts["SupervisorOnUpdate.inl"]
    invalidate = "g_AnmManager->InvalidateDrawPath();"
    if update.count(invalidate) != 1 or not re.search(
        r"if \(g_AnmManager->ServicePreloadedAnims\(\) != ZUN_SUCCESS\)\s*"
        r"return CHAIN_CALLBACK_RESULT_EXIT_GAME_SUCCESS;\s*g_AnmManager->InvalidateDrawPath\(\);",
        update,
    ):
        fail("the frame update must invalidate the draw path after successful preload service")
    comparisons = re.findall(r"cachedDrawPath\s*!=\s*([^\s)]+)", texts["AnmDrawCore.cpp"])
    if comparisons != expected_writes["AnmDrawCore.cpp"]:
        fail("ANM draw-path consumers must use their named submission paths")
    for signature in ("void AnmManager::FlushVertexBuffer()", "void AnmManager::ClearVertexBuffer()"):
        text = texts["AnmManager.cpp"]
        if "cachedDrawPath" in braced_body_after(text, text.index(signature), signature):
            fail("ANM batch flush/clear must not publish a draw-path cache value")
    for path in SRC.rglob("*"):
        if path.suffix in (".hpp", ".cpp", ".inl") and path.relative_to(SRC).as_posix() not in texts:
            text = source_without_comments(path.read_text(encoding="utf-8"))
            if re.search(r"\b(?:cachedDrawPath|currentVertexShader|ClearVertexShader|AnmVertexShader)\b", text):
                fail(f"{path.relative_to(SRC)}: review new ANM draw-path access before extending the closed protocol")


def check_anm_batch_vertices(source_text: dict[str, str] | None = None) -> None:
    overrides = source_text or {}
    names = ("AnmVertex.hpp", "Main.hpp", "AnmManager.hpp", "AnmManager.cpp", "AnmDrawCore.cpp")
    texts = {name: source_without_comments(overrides.get(name, (SRC / name).read_text(encoding="utf-8"))) for name in names}
    owner = texts["AnmVertex.hpp"]
    if re.search(r"\b(?:TH095_MATCH_EXACT|DIFFBUILD)\b", owner):
        fail("ANM batch wire restored a profile-selected declaration")
    packet = re.search(r"struct\s+AnmVertex\s*\{([^}]+)\}", owner, re.DOTALL)
    if packet is None or re.sub(r"\s+", " ", packet[1]).strip() != "Float3 position; f32 rhw; ZunColor diffuse; Float2 uv;":
        fail("ANM batch wire lost canonical position/RHW/BGRA/UV fields")
    if re.search(r"u8\s+b;\s*u8\s+g;\s*u8\s+r;\s*u8\s+a;", owner) is None:
        fail("ANM batch wire lost its little-endian BGRA byte order")
    for assertion in (
        r"sizeof\(AnmVertex\)\s*==\s*0x1c", r"offsetof\(AnmVertex,\s*position\)\s*==\s*0",
        r"offsetof\(AnmVertex,\s*rhw\)\s*==\s*0x0c", r"offsetof\(AnmVertex,\s*diffuse\)\s*==\s*0x10",
        r"offsetof\(AnmVertex,\s*uv\)\s*==\s*0x14",
    ):
        if re.search(assertion, owner) is None:
            fail("ANM batch wire lost a target layout assertion")
    for name, source in texts.items():
        if "VertexTex1DiffuseXyzrhw" in source:
            fail("ANM batch restored the duplicate flat vertex declaration")
        if name != "AnmVertex.hpp" and re.search(r"(?:struct\s+AnmVertex|union\s+ZunColor)\s*\{", source):
            fail("ANM batch restored a second canonical wire/color owner")
    name = "Main.hpp"
    if '#include "AnmVertex.hpp"' not in texts[name]:
        fail("Main lost the shared ANM batch wire declaration")
    manager = texts["AnmManager.hpp"]
    if re.search(r"AnmVertex\s+vertexBuffer\[0x20000\]", manager) is None:
        fail("ANM batch lost its target vertex-buffer representation")
    draw = texts["AnmDrawCore.cpp"]
    if any(name in draw for name in ("TH095_MATCH_EXACT", "DIFFBUILD", "TH095_ANM_DRAW_INNER_")):
        fail("ANM draw flags restored a profile-selected spelling")
    flag_enum = re.search(r"enum\s+AnmDrawInnerFlags\s*\{([^}]+)\}", draw, re.DOTALL)
    expected_flags = [("ANM_DRAW_INNER_DEFAULT", "0"), ("ANM_DRAW_INNER_ROUND_TO_HALF_PIXEL", "1"), ("ANM_DRAW_INNER_PRESERVE_VERTEX_DIFFUSE", "2")]
    if flag_enum is None or re.findall(r"(ANM_DRAW_INNER_\w+)\s*=\s*(\d+)", flag_enum[1]) != expected_flags:
        fail("ANM draw flags lost the shared 0/round/preserve domain")
    if re.search(r"reinterpret_cast<ZunColor\s*\*>", draw):
        fail("ANM batch restored cast-based color access")
    for i, source in enumerate((0, 1, 2, 1, 2, 3)):
        if f"this->vertexBufferEndPtr[{i}] = vertices[{source}];" not in draw:
            fail("ANM batch lost its target quad-to-triangle expansion")
    if "this->vertexBufferEndPtr += 6;" not in draw or "this->spritesToDraw++;" not in draw:
        fail("ANM batch lost its six-vertex/one-sprite advance")
    flush = texts["AnmManager.cpp"]
    if re.search(r"SetVertexShader\(D3DFVF_XYZRHW\s*\|\s*D3DFVF_DIFFUSE\s*\|\s*D3DFVF_TEX1\)", flush) is None:
        fail("ANM batch flush mixed its XYZRHW/diffuse/TEX1 namespace")
    if re.search(r"D3DPT_TRIANGLELIST,\s*this->spritesToDraw\s*\*\s*2,\s*this->vertexBufferStartPtr,\s*sizeof\(AnmVertex\)", flush) is None:
        fail("ANM batch flush lost its pending-span/28-byte submission")


def check_anm_quad_vertices(source_text: dict[str, str] | None = None) -> None:
    overrides = source_text or {}
    names = ("AnmQuadVertex.hpp", "AnmManager.hpp", "AnmVertexBuffer.cpp", "AnmDrawCore.cpp")
    texts = {name: source_without_comments(overrides.get(name, (SRC / name).read_text(encoding="utf-8"))) for name in names}
    owner, manager, setup, draw = (texts[name] for name in names)
    for source in (owner, setup):
        if re.search(r"\b(?:TH095_MATCH_EXACT|DIFFBUILD)\b", source):
            fail("ANM quad restored a profile-selected owner or producer")
    for source in (owner, manager, setup, draw):
        if re.search(r"\b(?:VertexDiffuseXyzrhw|untexturedVertices|AnmVertexBufferSourceView|AnmBackgroundQuadVertexView)\b", source):
            fail("ANM quad restored an untextured/diffuse carrier or cast projection")
    for name, fields in (
        ("AnmQuadVertex", (r"Float3\s+position\s*;", r"Float2\s+textureUV\s*;")),
        ("AnmQuadVertexCopy", (r"Float3\s+position\s*;", r"u32\s+unknown00c\s*;", r"Float2\s+textureUV\s*;")),
    ):
        packet = re.search(r"struct\s+" + name + r"\s*\{([^}]+)\}", owner, re.DOTALL)
        if packet is None or not all(re.search(field, packet.group(1)) for field in fields):
            fail("ANM quad lost a distinct XYZ/UV wire owner")
    for assertion in (
        r"sizeof\(AnmQuadVertex\)\s*==\s*0x14",
        r"offsetof\(AnmQuadVertex,\s*textureUV\)\s*==\s*0x0c",
        r"sizeof\(AnmQuadVertexCopy\)\s*==\s*0x18",
        r"offsetof\(AnmQuadVertexCopy,\s*unknown00c\)\s*==\s*0x0c",
        r"offsetof\(AnmQuadVertexCopy,\s*textureUV\)\s*==\s*0x10",
    ):
        if re.search(assertion, owner) is None:
            fail("ANM quad lost a target wire-layout assertion")
    if '#include "AnmQuadVertex.hpp"' not in manager or re.search(r"AnmQuadVertex\s+quadVertices\[4\]", manager) is None:
        fail("ANM manager lost its canonical XYZ/UV storage")
    if "0x3f800000" in setup or re.search(r"\.unknown00c\s*=", setup):
        fail("ANM quad restored a float bit-pattern literal or wrote the unknown copy word")
    for i in range(4):
        for component in ("x", "y"):
            assignment = f"g_BackgroundQuadVertices[{i}].textureUV.{component} = this->quadVertices[{i}].textureUV.{component};"
            if assignment not in setup:
                fail("ANM quad lost direct typed UV publication")
    if re.search(r"CreateVertexBuffer\(\s*sizeof\(this->quadVertices\),\s*0,\s*D3DFVF_XYZ\s*\|\s*D3DFVF_TEX1", setup) is None:
        fail("ANM quad mixed its XYZ/TEX1 vertex-buffer format")
    if re.search(r"SetStreamSource\(\s*0,\s*g_AnmManager->quadVertexBuffer,\s*sizeof\(AnmQuadVertex\)\)", setup) is None:
        fail("ANM SetupVertexBuffer lost the target global-manager binding")
    direct = draw.split("ZunResult AnmManager::Draw3D", 1)[-1].split("#undef textureMatrix", 1)[0]
    if re.search(r"SetStreamSource\(\s*0,\s*this->quadVertexBuffer,\s*sizeof\(AnmQuadVertex\)\)", direct) is None:
        fail("ANM Draw3D lost its receiver's XYZ/UV stream")
    if re.search(r"D3DXVec4Transform\(\s*&transformedVertices\[draw.i\],\s*D3DX_XYZU_PTR\(\s*&this->quadVertices\[draw.i\]\)", draw) is None:
        fail("ANM DrawMode7 lost its target U-as-W source read")
    view = source_without_comments(overrides.get("D3dxVectorView.hpp", (SRC / "D3dxVectorView.hpp").read_text(encoding="utf-8")))
    if re.search(r"^\s*#\s*define\s+D3DX_XYZU_PTR\((\w+)\)\s+reinterpret_cast\s*<\s*D3DXVECTOR4\s*\*\s*>\s*\(\s*\1\s*\)\s*$", view, re.MULTILINE) is None:
        fail("ANM DrawMode7's XYZU view must pass the original four-float prefix directly")


def check_screen_effect_quad_wire(source_text: str | None = None) -> None:
    source = source_text if source_text is not None else (SRC / "ScreenEffectDraw.cpp").read_text(encoding="utf-8")
    clean = source_without_comments(source)
    if any(name in clean for name in ("ScreenEffectDrawExact.inl", "ScreenEffectSupervisorView", "ScreenEffectAnmManagerView", "ScreenEffectFloat3", "TH095_MATCH_EXACT", "DIFFBUILD")):
        fail("ScreenEffect quad restored a selected body or partial runtime owner")
    if '#include "AnmManager.hpp"' not in clean:
        fail("ScreenEffect quad lost the canonical ANM/Supervisor declarations")
    packet = re.search(r"struct\s+ScreenEffectQuadVertex\s*\{([^}]+)\}", clean, re.DOTALL)
    if packet is None or not all(re.search(pattern, packet.group(1)) for pattern in (
        r"\bFloat3\s+position\s*;", r"\b(?:float|f32)\s+rhw\s*;", r"\b(?:unsigned\s+int|u32)\s+diffuse\s*;",
    )):
        fail("ScreenEffect quad lost its Float3/RHW/diffuse wire representation")
    for assertion in (r"sizeof\(ScreenEffectQuadVertex\)\s*==\s*0x14", r"offsetof\(ScreenEffectQuadVertex,\s*rhw\)\s*==\s*0x0c", r"offsetof\(ScreenEffectQuadVertex,\s*diffuse\)\s*==\s*0x10"):
        if re.search(assertion, clean) is None:
            fail("ScreenEffect quad lost a target wire-layout assertion")
    if re.search(r"SetVertexShader\(\s*D3DFVF_XYZRHW\s*\|\s*D3DFVF_DIFFUSE\s*\)", clean) is None:
        fail("ScreenEffect quad mixed its XYZRHW/diffuse namespace with another FVF")
    if re.search(r"D3DPT_TRIANGLESTRIP,\s*2,\s*vertices,\s*sizeof\(ScreenEffectQuadVertex\)", clean) is None:
        fail("ScreenEffect quad lost its four-vertex/20-byte external packet binding")


def main() -> int:
    check_profile_selector_debt()
    check_profile_selected_declaration_debt()
    if sys.argv[1:] == ["--profile-debt"]:
        print("closed profile selector/declaration debt OK")
        return 0
    check_anm_opcode_protocol()
    check_anm_resource_slots()
    check_anm_texture_upload_formats()
    check_anm_vm_draw_modes()
    check_anm_vm_draw_layers()
    check_background_protocol()
    check_background_owner()
    check_screen_effect_quad_wire()
    check_anm_quad_vertices()
    check_anm_batch_vertices()
    check_anm_draw_path()
    check_anm_blend_mode()
    check_background_anm_owner()
    check_anm_alignment()
    check_ecl_type_boundaries()
    check_ecl_extended_type_boundaries()
    check_photo_bullet_owner()
    check_sound_player_consumer_owners()
    check_game_error_context_owner()
    check_file_system_api_owner()
    check_rng_owner()
    check_midi_output_owner()
    check_supervisor_declaration_owner()
    check_replay_scan_worker_owner()
    check_game_configuration_owner()
    check_supervisor_flags_owner()
    check_screenshot_bitmap_header_owner()
    check_game_window_startup_policy_owner()
    check_supervisor_viewport_configuration_owner()
    check_screenshot_worker_token_owner()
    check_supervisor_state_owner()
    check_supervisor_startup_phase_owner()
    check_supervisor_fog_cache_owner()
    check_front_end_timer_owner()
    check_scene_select_front_end_prefix_owner()
    check_scene_select_best_shot_record_access()
    check_scene_select_color_interpolation_owner()
    check_scene_select_cursor_count_owner()
    check_front_end_version_badge_owner()
    check_front_end_requested_state_owner()
    check_front_end_flags_owner()
    check_front_end_scene_queue_owner()
    check_scene_value_queue_owner()
    check_scene_preview_data_queue_owner()
    check_scene_queue_word_access()
    check_game_window_render_boundary()
    check_supervisor_fps_boundary()
    check_supervisor_input_setup_boundary()
    check_supervisor_input_selection()
    check_supervisor_axis_range()
    check_worker_thread_start_boundary()
    check_primary_worker_signal_bindings()
    check_scene_asset_wait_protocol()
    check_front_end_pending_texture_owner()
    check_photo_enemy_owner()
    check_photo_game_task_ecl_owner()
    check_photo_stage_owner()
    check_photo_card_info_owner()
    check_photo_camera_state_owner()
    check_ecl_photo_player_owner()
    check_ecl_comparison_dispatch()
    check_ecl_dispatch_domains()
    check_ecl_resolver_owner()
    check_photo_straight_laser_packet()
    check_photo_rotating_laser_packet()
    check_small_closed_domains()
    print("TH095 semantic protocol checks passed")
    print("  TH095_MATCH_EXACT/DIFFBUILD selectors: closed historical debt baseline")
    print("  profile-selected type declarations: closed historical debt baseline")
    print("  canonical ANM opcode domain: -1..87 explicit")
    print("  Background stage opcode dispatch: 15/15 named")
    print("  Background owner: one profile-independent 0x201C declaration")
    print("  ScreenEffect quad: shared Float3, 20-byte XYZRHW/diffuse wire and canonical parents")
    print("  ECL types: shared ANM, Supervisor, and Background owners")
    print("  EclExtended normal types: canonical ANM, Float3, Effect, BulletInf, EnemyInf, PlayerInf, Camera, and PhotoGameTask owners")
    print("  BulletInf owner: one profile-independent 0x27C5B8 declaration")
    print("  SoundPlayer owner: one canonical class declaration and direct shared-body consumers")
    print("  GameErrorContext owner: one canonical struct declaration and global storage")
    print("  FileSystem API: one namespace declaration shared by both Main builds")
    print("  RNG owner: one canonical class declaration and two Global.cpp states")
    print("  MIDI: Main and Midi.cpp share the output and timer owners")
    print("  ReplayScanWorker owner: one shared layout over three distinct storages")
    print("  GameConfiguration owner: one profile-independent TH095 0xC8 layout")
    print("  Supervisor flags: one profile-independent TH095 0x7BC-owner layout")
    print("  Screenshot BMP file header: one packed 0x0E serialized owner")
    print("  GameWindow startup state: one path-mismatch latch and three saved power-policy slots")
    print("  Supervisor viewport/timer: shared 0xF0 elements and +0x3F4 ZunTimer")
    print("  Screenshot worker: one shared 32-bit CRT token at Supervisor +0x528")
    print("  Supervisor scene states: canonical TH095 1/2/3/4/6/7/8 domain")
    print("  Supervisor startup phase: one shared TH095 0/1/2 domain at +0x660")
    print("  Supervisor fog cache: one shared TH095 0/1/255 domain at +0x768")
    print("  FrontEnd timers: one shared ZunTimer type with target-order reset helper")
    print("  Scene Select best-shot preview: typed record fields in the shared update")
    print("  Scene Select VM colors: interpolation uses canonical AnmVm")
    print("  Front-end cursor: one shared layout and movement/history body")
    print("  FrontEnd VM storage: 154 menu slots followed by mission data, plus preview and transition handles")
    print("  FrontEnd requested states: one shared explicit 0..9 domain")
    print("  FrontEnd flags: one shared owner for bits 0..5")
    print("  FrontEnd scene queues: nine typed owners and post-queue cleanup in both profiles")
    print("  Preview data queue: native address words, signed counts, and shared publication")
    print("  Raw front-end queue: one 18-word owner with explicit count/capacity metadata")
    print("  FrontEnd pending texture data: shared native-pointer columns and shift transition")
    print("  EnemyInf owner: one profile-independent 0x26AE30 declaration")
    print("  compact enemy ECL access: four resolvers, RunEcl, and EclExtended use typed fields")
    print("  ECL task state: canonical profile-independent 0x124 owner shared by both ECL profiles")
    print("  Photo stage: canonical profile-independent 0x25730 owner")
    print("  CardInf: canonical profile-independent 0x68 owner")
    print("  PhotoCamera state: shared mode/handle/loaded-ANM/flags/focus representation")
    print("  PlayerInf runtime: profile-independent owner shared by PhotoCamera, PhotoStage, and ECL")
    print("  RunEcl and EclExtended camera access: canonical PlayerInf owner")
    print("  ECL resolvers: four compact-enemy entry points in both profiles")
    print("  straight photo effect: one profile-independent 0x28-byte packet owner")
    print("  rotating photo effect: one profile-independent 0x48-byte packet owner")
    print("  Chain priorities, replay manager, color mode, and viewport domains: explicit")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
