#include "ReplayScanWorker.hpp"
#include "Global.hpp"
#include "Main.hpp"
#include "SupervisorLockSlot.hpp"

#ifdef TH095_MATCH_EXACT
#include "ReplayScanWorkerWin32Emission.hpp"
#else
#include "ReplayScanWorkerWin32.hpp"
#endif

namespace th095
{

#include "ReplayScanWorkerBehavior.inl"

i32 Supervisor::StartReplayScan(
    void (__fastcall *callback)(void *), void *argument)
{
    utils::DebugPrint("StartSubThread\n");
    this->EnterCriticalSectionWrapper(SUPERVISOR_LOCK_RESOURCE_WORKER);
    this->criticalSectionLockCounts[SUPERVISOR_LOCK_RESOURCE_WORKER]++;
    this->replayScanWorker.Start(callback, argument);
    this->LeaveCriticalSectionWrapper(SUPERVISOR_LOCK_RESOURCE_WORKER);
    this->criticalSectionLockCounts[SUPERVISOR_LOCK_RESOURCE_WORKER]--;
    return ZUN_SUCCESS;
}

void Supervisor::StopReplayScan()
{
    this->replayScanWorker.Stop();
}

} // namespace th095
