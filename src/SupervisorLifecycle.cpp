#include "SupervisorRuntime.hpp"

#include <string.h>

namespace th095
{

// The verified target's static initializer at 0x00494040 constructs
// Supervisor::Supervisor on 0x004C4670 and registers the destructor wrapper at
// 0x00494270, which destroys the same storage. Keep the definition beside
// the constructor and destructor so VC7.1 emits the lifetime wrappers here.
Supervisor g_Supervisor;

Supervisor::Supervisor()
{
    memset(this, 0, sizeof(*this));
    flags.dummyMidiTimerEnabled = 1;
    flags.unknownBit8 = 1;
}

Supervisor::~Supervisor()
{
}

} // namespace th095
