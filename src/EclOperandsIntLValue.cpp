#include "AnmManager.hpp"
#include "GameplayGlobals.hpp"
#include "PhotoEnemyEclManager.hpp"
#include "PhotoEnemyManagerLayout.hpp"
#include "ecl/EclOperands.hpp"

namespace th095
{


namespace EclOperands
{

// FUNCTION: TH095 0x00410300.  The operand flag controls whether an ECL
// selector is writable; a disabled operand and every read-only selector keep
// pointing at the instruction's inline value.
i32 *__fastcall ResolveIntLValue(
    PhotoEnemy *enemy, i32 *operand, u16 flags, i32 flagIndex)
{
    if (flagIndex >= 0 && !(flags & (1 << flagIndex)))
        return operand;

    switch (*operand)
    {
    case ECL_LOCAL_INT0: return &enemy->activeEclContext->scriptState.intVariables[0];
    case ECL_LOCAL_INT1: return &enemy->activeEclContext->scriptState.intVariables[1];
    case ECL_LOCAL_INT2: return &enemy->activeEclContext->scriptState.intVariables[2];
    case ECL_LOCAL_INT3: return &enemy->activeEclContext->scriptState.intVariables[3];
    case ECL_LOCAL_INT4: return &enemy->activeEclContext->scriptState.intVariables[4];
    case ECL_LOCAL_INT5: return &enemy->activeEclContext->scriptState.intVariables[5];
    case ECL_LOCAL_INT6: return &enemy->activeEclContext->scriptState.intVariables[6];
    case ECL_LOCAL_INT7: return &enemy->activeEclContext->scriptState.intVariables[7];

    case ECL_CALL_PARAMETER_INT0: return &enemy->activeEclContext->scriptState.callParameters.ints[0];
    case ECL_CALL_PARAMETER_INT1: return &enemy->activeEclContext->scriptState.callParameters.ints[1];
    case ECL_CALL_PARAMETER_INT2: return &enemy->activeEclContext->scriptState.callParameters.ints[2];
    case ECL_CALL_PARAMETER_INT3: return &enemy->activeEclContext->scriptState.callParameters.ints[3];
    case ECL_LOCAL_EXTRA_INT0: return &enemy->activeEclContext->scriptState.extraIntVariables[0];
    case ECL_LOCAL_EXTRA_INT1: return &enemy->activeEclContext->scriptState.extraIntVariables[1];
    case ECL_LOCAL_EXTRA_INT2: return &enemy->activeEclContext->scriptState.extraIntVariables[2];
    case ECL_LOCAL_EXTRA_INT3: return &enemy->activeEclContext->scriptState.extraIntVariables[3];

    case ECL_ENEMY_TIMER: return &enemy->eclTimer.current;
    case ECL_ENEMY_LIFE: return &enemy->life;
    case ECL_ENEMY_ITEM_DROP_TYPE: return &enemy->itemDropType;
    case ECL_ENEMY_SCORE: return &enemy->score;

    case ECL_MANAGER_PARAMETER_INT0: return &g_PhotoEnemyManager->eclManager->callParameters.ints[0];
    case ECL_MANAGER_PARAMETER_INT1: return &g_PhotoEnemyManager->eclManager->callParameters.ints[1];
    case ECL_MANAGER_PARAMETER_INT2: return &g_PhotoEnemyManager->eclManager->callParameters.ints[2];
    case ECL_MANAGER_PARAMETER_INT3: return &g_PhotoEnemyManager->eclManager->callParameters.ints[3];
    default: return operand;
    }
}

} // namespace EclOperands


} // namespace th095
