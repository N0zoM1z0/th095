#ifndef TH095_PHOTO_ANM_CREATE_VM_EMISSION_HPP
#define TH095_PHOTO_ANM_CREATE_VM_EMISSION_HPP

#include "inttypes.hpp"

namespace th095
{

struct Float3;
struct PhotoAnmVmId;

// These photo callers copy a POD result from AnmLoaded's hidden return slot.
// A constructed AnmVmId instead changes VC7.1's caller emission; on PhotoStage
// the three handle assignments grow Update from 5309 to 5386 bytes.
struct PhotoAnmCreateVmEmissionAdapter
{
    PhotoAnmVmId CreateVm(i32 scriptIndex, i32 renderMode);
    PhotoAnmVmId CreateVmAtScreen(i32 scriptIndex, Float3 *position);
};

} // namespace th095

// Both calls link to the canonical AnmLoaded methods.
#pragma comment(linker, "/alternatename:?CreateVm@PhotoAnmCreateVmEmissionAdapter@th095@@QAE?AUPhotoAnmVmId@2@HH@Z=?CreateVm@AnmLoaded@th095@@QAE?AUAnmVmId@2@HH@Z")
#pragma comment(linker, "/alternatename:?CreateVmAtScreen@PhotoAnmCreateVmEmissionAdapter@th095@@QAE?AUPhotoAnmVmId@2@HPAUFloat3@2@@Z=?CreateVmAtScreen@AnmLoaded@th095@@QAE?AUAnmVmId@2@HPAUFloat3@2@@Z")

#define TH095_PHOTO_ANM_CREATE_VM(anm, scriptIndex, renderMode) \
    reinterpret_cast<::th095::PhotoAnmCreateVmEmissionAdapter *>(anm)->CreateVm( \
        scriptIndex, renderMode)
#define TH095_PHOTO_ANM_CREATE_SCREEN_VM(anm, scriptIndex, position) \
    reinterpret_cast<::th095::PhotoAnmCreateVmEmissionAdapter *>(anm)->CreateVmAtScreen( \
        scriptIndex, position)

#endif
