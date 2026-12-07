#pragma once
#include "RuntimeAbi.hpp"

extern "C" uintptr_t _beginthread(void (*entry)(void *), unsigned stackSize, void *argument);
extern "C" uintptr_t _beginthreadex(void *security, unsigned stackSize,
    unsigned (TH095_STDCALL *entry)(void *), void *argument, unsigned flags,
    unsigned *threadId);
