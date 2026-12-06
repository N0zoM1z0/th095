// Use the compatibility layer's joinable handles while keeping the CRT and
// Win32 entry conventions separate.
#include "th095-apis.hpp"
#include "process.h"
#include <windows.h>
#include <pthread.h>
#include <errno.h>
#include <new>

namespace {
struct JoinableStart
{
    unsigned (TH095_STDCALL *entry)(void *);
    void *arg;
};
static DWORD WINAPI DispatchJoinable(void *context)
{
    JoinableStart *start=static_cast<JoinableStart *>(context);
    const JoinableStart call=*start;
    delete start;
    return call.entry(call.arg);
}
struct DetachedStart
{
    void (*entry)(void *);
    void *arg;
};
static void *DispatchDetached(void *context)
{
    DetachedStart *start=static_cast<DetachedStart *>(context);
    const DetachedStart call=*start;
    delete start;
    call.entry(call.arg);
    return NULL;
}
}

uintptr_t _beginthreadex(void *security,unsigned stackSize,
    unsigned (TH095_STDCALL *entry)(void *),void *arg,unsigned flags,unsigned *id)
{
    if (!entry || security || stackSize || flags) { errno=EINVAL; return 0; }
    JoinableStart *start=new (std::nothrow) JoinableStart;
    if (!start) { errno=ENOMEM; return 0; }
    start->entry=entry; start->arg=arg;
    DWORD threadId=0;
    HANDLE handle=CreateThread(NULL,0,DispatchJoinable,start,0,&threadId);
    if (!handle) { delete start; errno=EAGAIN; return 0; }
    if (id) *id=(unsigned)threadId;
    return reinterpret_cast<uintptr_t>(handle);
}

uintptr_t _beginthread(void (*entry)(void *),unsigned stackSize,void *arg)
{
    const uintptr_t failed=(uintptr_t)-1;
    if (!entry || stackSize) { errno=EINVAL; return failed; }
    DetachedStart *start=new (std::nothrow) DetachedStart;
    if (!start) { errno=ENOMEM; return failed; }
    start->entry=entry; start->arg=arg;
    pthread_attr_t attr;
    int error=pthread_attr_init(&attr);
    if (error) { delete start; errno=error; return failed; }
    pthread_t thread;
    error=pthread_attr_setdetachstate(&attr,PTHREAD_CREATE_DETACHED);
    if (!error) error=pthread_create(&thread,&attr,DispatchDetached,start);
    pthread_attr_destroy(&attr);
    if (error) { delete start; errno=error; return failed; }
    // The TH095 screenshot caller only uses this as a nonzero token, never as
    // a CloseHandle or waitable Win32 handle.
    return (uintptr_t)thread;
}

// The borrowed input backend's DIDATAFORMAT only has dwSize and SetDataFormat
// ignores the record. This supplies its native token, not a DirectInput table.
const DIDATAFORMAT c_dfDIJoystick2={sizeof(DIDATAFORMAT)};
