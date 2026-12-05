#pragma once

#include "../AnmVmId.hpp"

namespace th095
{
namespace EclRunHigh
{

// These world-spawn callers copy a POD handle through the result pointer in
// EAX. CreateVmAtWorld takes that hidden pointer before script and position.
// Copying only the value changes VC7.1's store order in StartSpellBackground
// and adds one byte to the enemy update's marker path.
struct WorldVmSpawnEmission
{
    AnmVmIdStorage CreateVmAtWorld(i32 script, Float3 *position);
};

} // namespace EclRunHigh
} // namespace th095

#pragma comment(linker, "/alternatename:?CreateVmAtWorld@WorldVmSpawnEmission@EclRunHigh@th095@@QAE?AUAnmVmIdStorage@3@HPAUFloat3@3@@Z=?CreateVmAtWorld@AnmLoaded@th095@@QAE?AUAnmVmId@2@HPAUFloat3@2@@Z")

#define TH095_ECL_ANM_SPAWN_WORLD(anm, script, position) \
    reinterpret_cast<::th095::EclRunHigh::WorldVmSpawnEmission *>(anm) \
        ->CreateVmAtWorld((script), (position))
