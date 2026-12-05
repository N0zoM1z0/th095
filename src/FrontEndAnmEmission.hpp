#pragma once

#include "AnmVmCreateEmission.hpp"
#include "SceneMenuVmIds.hpp"

namespace th095
{

struct AnmManager;
extern AnmManager *g_AnmManager;

// Pass the stored handle by value. Constructing AnmVmId inserts temporaries
// in the title update and menu callers. These bind to AnmManager's methods;
// in particular, GetVm here does not clear the caller's slot on a miss.
struct FrontEndAnmManagerEmission
{
    AnmVm *GetVm(AnmVmIdStorage id);
    void SetInterrupt(AnmVmIdStorage id, i32 interrupt);
    void MarkVmForDeletion(AnmVmIdStorage id);
};

} // namespace th095

#pragma comment(linker, "/alternatename:?GetVm@FrontEndAnmManagerEmission@th095@@QAEPAUAnmVm@2@UAnmVmIdStorage@2@@Z=?GetVm@AnmManager@th095@@QAEPAUAnmVm@2@UAnmVmId@2@@Z")
#pragma comment(linker, "/alternatename:?SetInterrupt@FrontEndAnmManagerEmission@th095@@QAEXUAnmVmIdStorage@2@H@Z=?SetInterrupt@AnmManager@th095@@QAEXUAnmVmId@2@H@Z")
#pragma comment(linker, "/alternatename:?MarkVmForDeletion@FrontEndAnmManagerEmission@th095@@QAEXUAnmVmIdStorage@2@@Z=?MarkVmForDeletion@AnmManager@th095@@QAEXUAnmVmId@2@@Z")

#define FRONT_END_ANM_LOADED(anm) \
    (reinterpret_cast< ::th095::AnmVmCreateEmission *>(anm))
#define FRONT_END_ANM_MANAGER \
    (reinterpret_cast< ::th095::FrontEndAnmManagerEmission *>(::th095::g_AnmManager))
