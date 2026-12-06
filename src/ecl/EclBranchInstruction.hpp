#pragma once

#include "../EclInstruction.hpp"

namespace th095
{

// Neither of these destination words is resolved through operand flags.
struct EclRelativeBranchTarget
{
    i32 time;
    i32 byteOffset; // Relative to the branch instruction itself.
};

// The countdown form shares this prefix and appends its counter operand.
struct EclJumpInstruction
{
    EclInstructionHeader header;
    EclRelativeBranchTarget target;
};

struct EclComparisonBranchInstruction
{
    EclInstructionHeader header;
    EclRawOperand comparison[2];
    EclRelativeBranchTarget target;
};

typedef char EclRelativeBranchTargetSizeIs8[
    (sizeof(EclRelativeBranchTarget) == 8 &&
     offsetof(EclRelativeBranchTarget, byteOffset) == 4) ? 1 : -1];
typedef char EclJumpInstructionTargetAtC[
    (offsetof(EclJumpInstruction, target) == 0x0c &&
     sizeof(EclJumpInstruction) == 0x14) ? 1 : -1];
typedef char EclComparisonBranchTargetAt14[
    (offsetof(EclComparisonBranchInstruction, target) == 0x14 &&
     sizeof(EclComparisonBranchInstruction) == 0x1c) ? 1 : -1];

} // namespace th095
