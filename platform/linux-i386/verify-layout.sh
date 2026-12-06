#!/usr/bin/env bash
set -euo pipefail
if [[ ${1:-} == --help ]]; then
    printf 'Usage: bash %s path/to/th095\n' "$0"
    exit 0
fi
if (($# != 1)); then
    printf 'Usage: bash %s path/to/th095\n' "$0" >&2
    exit 2
fi
export LC_ALL=C
elf=$1
header=$(readelf -h "$elf")
if ! grep -Eq 'Class:[[:space:]]+ELF32$' <<< "$header" ||
   ! grep -Eq 'Machine:[[:space:]]+Intel 80386$' <<< "$header" ||
   ! grep -Eq 'Type:[[:space:]]+EXEC ' <<< "$header"; then
    printf 'Expected an i386 ELF32 EXEC image: %s\n' "$elf" >&2
    exit 1
fi
symbols=$(nm -S -C --defined-only "$elf")
if grep -Eq '^[[:xdigit:]]+[[:space:]]+([[:xdigit:]]+[[:space:]]+)?A[[:space:]]+th095::' <<< "$symbols"; then
    printf 'Absolute TH095 symbol in %s\n' "$elf" >&2
    exit 1
fi
# Audited i386 game storage extents, not prescribed load addresses.
while read -r symbol size; do
    actual=$(awk -v symbol="th095::$symbol" '$3 ~ /^[BD]$/ && $4 == symbol && NF == 4 {print $2}' <<< "$symbols")
    if [[ ! $actual =~ ^[[:xdigit:]]+$ ]] || ((16#$actual != size)); then
        printf '%s: expected extent 0x%x, got %s\n' "$symbol" "$size" "${actual:-missing}" >&2
        exit 1
    fi
done <<'EOF'
g_ActiveMenuController 0x4
g_ActivePhotoGameTask 0x4
g_AnmAlternateRng 0x8
g_AnmManager 0x4
g_Chain 0x40
g_ControllerInputSlots 0x1aa
g_GameWindow 0x54
g_PhotoEnemyManager 0x4
g_PhotoStage 0x4
g_ReplayManager 0x4
g_ResultSaveData 0x4
g_Rng 0x8
g_SelectedReplayPath 0x100
g_Supervisor 0x7bc
g_SupervisorInputWorker 0x18
EOF
printf '%s: ELF32 i386 with 15 verified game storage extents\n' "$elf"
