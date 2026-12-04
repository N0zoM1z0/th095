#pragma once

#include "SceneMenuVmIds.hpp"

namespace th095
{

struct Float3;
struct AnmManager;
extern AnmManager *g_AnmManager;

// AnmLoaded and AnmManager own these methods. Keep the calls on the
// controller's trivial handle type: VC7.1 inserts temporaries for the
// constructed AnmVmId, shifting code in the title update and menu bodies.
// These adapters have no fields and bind to the original methods at link time.
struct FrontEndAnmLoadedEmission
{
    SceneAnmVmId CreateVm(i32 scriptIndex, i32 drawLayer);
    SceneAnmVmId CreateVmAtScreen(i32 scriptIndex, Float3 *position);
};

struct FrontEndAnmManagerEmission
{
    AnmVm *GetVm(SceneAnmVmId id);
    void SetInterrupt(SceneAnmVmId id, i32 interrupt);
    void MarkVmForDeletion(SceneAnmVmId id);
};

} // namespace th095

#pragma comment(linker, "/alternatename:?CreateVm@FrontEndAnmLoadedEmission@th095@@QAE?AUSceneAnmVmId@2@HH@Z=?CreateVm@AnmLoaded@th095@@QAE?AUAnmVmId@2@HH@Z")
#pragma comment(linker, "/alternatename:?CreateVmAtScreen@FrontEndAnmLoadedEmission@th095@@QAE?AUSceneAnmVmId@2@HPAUFloat3@2@@Z=?CreateVmAtScreen@AnmLoaded@th095@@QAE?AUAnmVmId@2@HPAUFloat3@2@@Z")
#pragma comment(linker, "/alternatename:?GetVm@FrontEndAnmManagerEmission@th095@@QAEPAUAnmVm@2@USceneAnmVmId@2@@Z=?GetVm@AnmManager@th095@@QAEPAUAnmVm@2@UAnmVmId@2@@Z")
#pragma comment(linker, "/alternatename:?SetInterrupt@FrontEndAnmManagerEmission@th095@@QAEXUSceneAnmVmId@2@H@Z=?SetInterrupt@AnmManager@th095@@QAEXUAnmVmId@2@H@Z")
#pragma comment(linker, "/alternatename:?MarkVmForDeletion@FrontEndAnmManagerEmission@th095@@QAEXUSceneAnmVmId@2@@Z=?MarkVmForDeletion@AnmManager@th095@@QAEXUAnmVmId@2@@Z")

// The two handle receivers contain the same single i32 at offset zero.
// The canonical lookup clears this word on a miss; interrupt leaves it alone.
#pragma comment(linker, "/alternatename:?GetVm@SceneAnmVmId@th095@@QAEPAUAnmVm@2@XZ=?GetVm@AnmVmId@th095@@QAEPAUAnmVm@2@XZ")
#pragma comment(linker, "/alternatename:?SetInterrupt@SceneAnmVmId@th095@@QAEXH@Z=?SetInterrupt@AnmVmId@th095@@QAEXH@Z")

#define FRONT_END_ANM_LOADED(anm) \
    (reinterpret_cast<::th095::FrontEndAnmLoadedEmission *>(anm))
#define FRONT_END_ANM_MANAGER \
    (reinterpret_cast<::th095::FrontEndAnmManagerEmission *>(::th095::g_AnmManager))
