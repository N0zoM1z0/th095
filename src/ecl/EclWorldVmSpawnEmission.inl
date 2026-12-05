#pragma once

#include "../PhotoEnemyAnmVmIdStorage.hpp"

namespace th095
{
namespace EclRunHigh
{

// RunEcl and enemy update copy a POD handle through the pointer returned in
// EAX. CreateVmAtWorld receives the hidden result pointer before the script
// and position. A canonical AnmVmId result changes the RunEcl copy order;
// assigning just its value adds one byte to the enemy update's marker path.
struct WorldVmSpawnEmission
{
    PhotoEnemyAnmVmIdStorage CreateVmAtWorld(i32 script, Float3 *position);
};

} // namespace EclRunHigh
} // namespace th095

#pragma comment(linker, "/alternatename:?CreateVmAtWorld@WorldVmSpawnEmission@EclRunHigh@th095@@QAE?AUPhotoEnemyAnmVmIdStorage@3@HPAUFloat3@3@@Z=?CreateVmAtWorld@AnmLoaded@th095@@QAE?AUAnmVmId@2@HPAUFloat3@2@@Z")

#define TH095_ECL_ANM_SPAWN_WORLD(anm, script, position) \
    reinterpret_cast<::th095::EclRunHigh::WorldVmSpawnEmission *>(anm) \
        ->CreateVmAtWorld((script), (position))
