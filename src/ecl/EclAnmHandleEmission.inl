#pragma once

#include "../inttypes.hpp"

namespace th095
{

struct AnmVm;
struct Float3;

// ECL and enemy update pass a stored handle word. The canonical manager
// methods take AnmVmId in the same four-byte stack slot and pop it on return.
// Constructing AnmVmId adds temporary stores under VC7.1: the enemy update
// probe grows from 1853 to 2037 bytes. The adapter only changes the spelling
// of those calls; the manager receives an ID by value and cannot clear it.
struct EclAnmHandleEmission
{
    AnmVm *GetVm(i32 handle);
    void MarkVmForDeletion(i32 handle);
    void SetInterrupt(i32 handle, i32 interrupt);
    Float3 *GetPosition(i32 handle);
    void SetPosition(i32 handle, Float3 *position);
};

} // namespace th095

#pragma comment(linker, "/alternatename:?GetVm@EclAnmHandleEmission@th095@@QAEPAUAnmVm@2@H@Z=?GetVm@AnmManager@th095@@QAEPAUAnmVm@2@UAnmVmId@2@@Z")
#pragma comment(linker, "/alternatename:?MarkVmForDeletion@EclAnmHandleEmission@th095@@QAEXH@Z=?MarkVmForDeletion@AnmManager@th095@@QAEXUAnmVmId@2@@Z")

#pragma comment(linker, "/alternatename:?GetPosition@EclAnmHandleEmission@th095@@QAEPAUFloat3@2@H@Z=?GetPosition@AnmManager@th095@@QAEPAUFloat3@2@UAnmVmId@2@@Z")
#pragma comment(linker, "/alternatename:?SetPosition@EclAnmHandleEmission@th095@@QAEXHPAUFloat3@2@@Z=?SetPosition@AnmManager@th095@@QAEXUAnmVmId@2@PAUFloat3@2@@Z")
#pragma comment(linker, "/alternatename:?SetInterrupt@EclAnmHandleEmission@th095@@QAEXHH@Z=?SetInterrupt@AnmManager@th095@@QAEXUAnmVmId@2@H@Z")

#define TH095_ECL_ANM_MANAGER \
    reinterpret_cast< ::th095::EclAnmHandleEmission *>(::th095::g_AnmManager)
#define TH095_ECL_ANM_GET_VM(handle) TH095_ECL_ANM_MANAGER->GetVm((handle))
#define TH095_ECL_ANM_MARK_DELETE(handle) TH095_ECL_ANM_MANAGER->MarkVmForDeletion((handle))
