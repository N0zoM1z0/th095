#include "AnmManager.hpp"
#include "GameplayGlobals.hpp"
#include "PhotoEnemyManagerLayout.hpp"

namespace th095
{

// Horizontal speed below this keeps the idle animation.
#define PHOTO_ENEMY_TURN_DEAD_ZONE 0.01f

namespace EclRunHigh
{
void __fastcall DispatchShotInstruction(PhotoEnemy *enemy, EclShotInstruction *instruction);
}

// FUNCTION: TH095 0x00413030; TH08 UpdateShotAndAnm is the source-shape oracle.
void PhotoEnemy::UpdateShotAndAnm()
{
    EnemyAnmDirection direction;
    AnmLoaded *anm;

    if (this->life > 0)
    {
        if (this->shootIntervalFrames > 0)
        {
            this->shootIntervalTimer++;
            if (this->shootIntervalTimer >= this->shootIntervalFrames)
            {
                EclRunHigh::DispatchShotInstruction(
                    this, &this->pendingShotInstruction);
                this->shootIntervalTimer = 0;
            }
        }

        if (this->anmScripts.moveLeft >= 0)
        {
            direction = ENEMY_ANM_DIRECTION_IDLE;
            if (this->control.mirrorMovementX == 0)
            {
                if (this->velocity.x < -PHOTO_ENEMY_TURN_DEAD_ZONE)
                    direction = ENEMY_ANM_DIRECTION_LEFT;
                else if (this->velocity.x > PHOTO_ENEMY_TURN_DEAD_ZONE)
                    direction = ENEMY_ANM_DIRECTION_RIGHT;
            }
            else
            {
                if (this->velocity.x < -PHOTO_ENEMY_TURN_DEAD_ZONE)
                    direction = ENEMY_ANM_DIRECTION_RIGHT;
                else if (this->velocity.x > PHOTO_ENEMY_TURN_DEAD_ZONE)
                    direction = ENEMY_ANM_DIRECTION_LEFT;
            }

            if (this->anmDirection != direction)
            {
                anm = this->control.alternateAnmBank
                    ? g_PhotoEnemyManager->alternateEnemyAnm
                    : g_PhotoEnemyManager->enemyAnm;

                switch (direction)
                {
                case ENEMY_ANM_DIRECTION_IDLE:
                    if (this->anmDirection == ENEMY_ANM_DIRECTION_UNSET)
                        anm->SetAndExecuteScriptIdx(&this->vm, this->anmScripts.idleInitial);
                    else if (this->anmDirection == ENEMY_ANM_DIRECTION_LEFT)
                        anm->SetAndExecuteScriptIdx(&this->vm, this->anmScripts.idleFromLeft);
                    else
                        anm->SetAndExecuteScriptIdx(&this->vm, this->anmScripts.idleFromRight);
                    break;
                case ENEMY_ANM_DIRECTION_LEFT:
                    anm->SetAndExecuteScriptIdx(&this->vm, this->anmScripts.moveLeft);
                    break;
                case ENEMY_ANM_DIRECTION_RIGHT:
                    anm->SetAndExecuteScriptIdx(&this->vm, this->anmScripts.moveRight);
                    break;
                }
                this->anmDirection = static_cast<u8>(direction);
            }
        }
    }
}
}
