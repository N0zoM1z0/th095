#ifndef TH095_ANM_VM_CREATE_EMISSION_HPP
#define TH095_ANM_VM_CREATE_EMISSION_HPP

#include "AnmVmId.hpp"

namespace th095
{

struct Float3;

// These callers copy a POD result from AnmLoaded's hidden return slot. A
// constructed result changes VC7.1's store order in RunEcl and grows
// PhotoStage::Update from 5309 to 5386 bytes.
struct AnmVmCreateEmission
{
    AnmVmIdStorage CreateVm(i32 scriptIndex, i32 renderMode);
    AnmVmIdStorage CreateVmAtScreen(i32 scriptIndex, Float3 *position);
    AnmVmIdStorage CreateVmAtWorld(i32 scriptIndex, Float3 *position);
};

} // namespace th095

// All three call forms link to the canonical AnmLoaded methods.
#pragma comment(linker, "/alternatename:?CreateVm@AnmVmCreateEmission@th095@@QAE?AUAnmVmIdStorage@2@HH@Z=?CreateVm@AnmLoaded@th095@@QAE?AUAnmVmId@2@HH@Z")
#pragma comment(linker, "/alternatename:?CreateVmAtScreen@AnmVmCreateEmission@th095@@QAE?AUAnmVmIdStorage@2@HPAUFloat3@2@@Z=?CreateVmAtScreen@AnmLoaded@th095@@QAE?AUAnmVmId@2@HPAUFloat3@2@@Z")
#pragma comment(linker, "/alternatename:?CreateVmAtWorld@AnmVmCreateEmission@th095@@QAE?AUAnmVmIdStorage@2@HPAUFloat3@2@@Z=?CreateVmAtWorld@AnmLoaded@th095@@QAE?AUAnmVmId@2@HPAUFloat3@2@@Z")

#define TH095_ANM_CREATE_VM(anm, scriptIndex, renderMode) \
    reinterpret_cast< ::th095::AnmVmCreateEmission *>(anm)->CreateVm( \
        scriptIndex, renderMode)
#define TH095_ANM_CREATE_SCREEN_VM(anm, scriptIndex, position) \
    reinterpret_cast< ::th095::AnmVmCreateEmission *>(anm)->CreateVmAtScreen( \
        scriptIndex, position)
#define TH095_ANM_CREATE_WORLD_VM(anm, scriptIndex, position) \
    reinterpret_cast< ::th095::AnmVmCreateEmission *>(anm)->CreateVmAtWorld( \
        scriptIndex, position)

#endif
