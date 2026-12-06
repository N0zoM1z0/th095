#pragma once

#include "inttypes.hpp"

namespace th095
{

struct PhotoEnemy;
struct EclRawInstruction;

namespace EclRunLow
{

// The interpreter restarts at a restored caller, but scans for the next
// live child after retiring a child context.
enum EclReturnDisposition
{
    ECL_RETURN_RESTORED_CALLER = 0,
    ECL_RETURN_RETIRED_CHILD = 1
};

typedef char EclReturnDispositionSizeIs4[
    (sizeof(EclReturnDisposition) == sizeof(i32)) ? 1 : -1];

void __fastcall CallSubOnEnemy(
    PhotoEnemy *enemy, EclRawInstruction *instruction, i32 rawSubId);
EclReturnDisposition __fastcall PopEclContext(
    PhotoEnemy *enemy, EclRawInstruction *instruction);

} // namespace EclRunLow
} // namespace th095
