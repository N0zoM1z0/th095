#pragma once

namespace th095
{

struct PhotoEnemy;
struct EclRawInstruction;

typedef void (__fastcall *EclExtendedCallback)(
    PhotoEnemy *enemy, EclRawInstruction *instruction);

enum { ECL_EXTENDED_CALLBACK_COUNT = 22 };

extern EclExtendedCallback g_EclExtendedCallbacks[ECL_EXTENDED_CALLBACK_COUNT];

} // namespace th095
