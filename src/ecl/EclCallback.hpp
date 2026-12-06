#pragma once

namespace th095
{

struct PhotoEnemy;
struct EclRawInstruction;

typedef void (__fastcall *EclExtendedCallback)(
    PhotoEnemy *enemy, EclRawInstruction *instruction);

extern EclExtendedCallback g_EclExtendedCallbacks[22];

} // namespace th095
