#include "PhotoEnemyManager.hpp"
#include "GameplayGlobals.hpp"
#include "PhotoGameTask.hpp"

namespace th095
{

Float3 *__fastcall PhotoToScreen(Float3 *output, const Float3 *position);

static inline i32 PhotoEnemyEitherFlag(i32 first, i32 second)
{
    return first | second;
}

// FUNCTION: TH095 0x004149F0.
PhotoEnemyManager *PhotoEnemyManager::Create()
{
    struct
    {
        PhotoEnemyManager *manager;
        ChainElem *elem;
    } locals;

    locals.manager = new PhotoEnemyManager();
    if (locals.manager->LoadResources() != ZUN_SUCCESS)
        goto failure;

    locals.elem = g_Chain.CreateElem(PhotoEnemyManager::OnTaskUpdate);
    locals.elem->arg = locals.manager;
    g_Chain.AddToCalcChain(locals.elem, CHAIN_CALC_ENEMY);
    locals.manager->calcChain = locals.elem;

    locals.elem = g_Chain.CreateElem(PhotoEnemyManager::OnTaskDraw);
    locals.elem->arg = locals.manager;
    g_Chain.AddToDrawChain(locals.elem, CHAIN_DRAW_ENEMY);
    locals.manager->drawChain = locals.elem;
    return locals.manager;

failure:
    if (locals.manager != NULL)
    {
        delete locals.manager;
        locals.manager = NULL;
    }
    return NULL;
}

// FUNCTION: TH095 0x004161F0.
ChainCallbackResult PhotoEnemyManager::Draw()
{
    for (i32 groupIndex = 0; groupIndex < 4; ++groupIndex)
        this->DrawGroup(groupIndex);
    return CHAIN_CALLBACK_RESULT_CONTINUE;
}

// FUNCTION: TH095 0x00416230.
i32 PhotoEnemyManager::DrawGroup(i32 groupIndex)
{
    PhotoEnemy *enemy = this->drawGroupHeads[groupIndex];
    while (enemy != NULL)
    {
        PhotoToScreen(&enemy->vm.positionOffset, &enemy->position);
        g_AnmManager->Draw(&enemy->vm);
        enemy = enemy->nextInDrawGroup;
    }
    return 1;
}

// FUNCTION: TH095 0x00416290.
ChainCallbackResult __fastcall PhotoEnemyManager::OnTaskUpdate(void *argument)
{
    // VC7.1 reads gameplayLoadActive before captureActive in this call.
    // Both branches of the gate share the return-1 tail.
    if (PhotoEnemyEitherFlag(
            g_ActivePhotoGameTask->captureActive,
            g_ActivePhotoGameTask->gameplayLoadActive) != 0 ||
        g_ActivePhotoGameTask->capturedPhotoActive != 0)
    {
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    }
    return PhotoEnemyManager::OnUpdate(static_cast<PhotoEnemyManager *>(argument));
}

// FUNCTION: TH095 0x004162F0.
ChainCallbackResult __fastcall PhotoEnemyManager::OnTaskDraw(void *argument)
{
    if (g_ActivePhotoGameTask->gameplayLoadActive != 0)
        return CHAIN_CALLBACK_RESULT_CONTINUE;
    return static_cast<PhotoEnemyManager *>(argument)->Draw();
}

} // namespace th095
