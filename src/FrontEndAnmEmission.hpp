#pragma once

#include "SceneMenuVmIds.hpp"

namespace th095
{

struct Float3;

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
    void SetInterrupt(SceneAnmVmId id, i32 interrupt);
};

} // namespace th095

#pragma comment(linker, "/alternatename:?CreateVm@FrontEndAnmLoadedEmission@th095@@QAE?AUSceneAnmVmId@2@HH@Z=?CreateVm@AnmLoaded@th095@@QAE?AUAnmVmId@2@HH@Z")
#pragma comment(linker, "/alternatename:?CreateVmAtScreen@FrontEndAnmLoadedEmission@th095@@QAE?AUSceneAnmVmId@2@HPAUFloat3@2@@Z=?CreateVmAtScreen@AnmLoaded@th095@@QAE?AUAnmVmId@2@HPAUFloat3@2@@Z")
#pragma comment(linker, "/alternatename:?SetInterrupt@FrontEndAnmManagerEmission@th095@@QAEXUSceneAnmVmId@2@H@Z=?SetInterrupt@AnmManager@th095@@QAEXUAnmVmId@2@H@Z")
