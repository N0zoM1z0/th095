#ifndef TH095_TEST_ANM_VM_FLAG_BYTES_HPP
#define TH095_TEST_ANM_VM_FLAG_BYTES_HPP

#include "AnmManager.hpp"
#include <string.h>

// Inspect the physical VM word without a production scalar overlay.
inline u32 ReadAnmVmFlagWord(const th095::AnmVm &vm)
{
    u32 word;
    memcpy(&word, reinterpret_cast<const unsigned char *>(&vm) + 0x228, sizeof(word));
    return word;
}

inline void WriteAnmVmFlagWord(th095::AnmVm &vm, u32 word)
{
    memcpy(reinterpret_cast<unsigned char *>(&vm) + 0x228, &word, sizeof(word));
}

#endif
