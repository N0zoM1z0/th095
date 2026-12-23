// TH095 target-order high opcode body.  This file is included lexically
// inside PhotoEclManager::RunEcl so VC7 owns one shared frame and jump table.
// Enemies spawned by ECL start with this life, no item and no score.
#define ECL_SPAWNED_ENEMY_LIFE 10
#define ECL_CONTROL_BIT_7_DRAW_GROUP 2
// Thresholds left from a corner-origin playfield; random angles point away
// from the nearer side.
#define ECL_ANGLE_REGION_LEFT_X 96.0f
#define ECL_ANGLE_REGION_RIGHT_X 288.0f

    case ECL_OPCODE_SHOOT_FAN_AIMED:
    case ECL_OPCODE_SHOOT_FAN:
    case ECL_OPCODE_SHOOT_CIRCLE_AIMED:
    case ECL_OPCODE_SHOOT_CIRCLE:
    case ECL_OPCODE_SHOOT_OFFSET_CIRCLE_AIMED:
    case ECL_OPCODE_SHOOT_OFFSET_CIRCLE:
    case ECL_OPCODE_SHOOT_RANDOM_ANGLE:
    case ECL_OPCODE_SHOOT_RANDOM_SPEED:
    case ECL_OPCODE_SHOOT_RANDOM:
        if (enemy->life <= 0)
            break;
        if (enemy->control.deferShotInstruction)
        {
            memcpy(&enemy->pendingShotInstruction,
                   instruction, sizeof(EclShotInstruction));
            break;
        }
        DispatchShotInstruction(
            enemy, reinterpret_cast<EclShotInstruction *>(instruction));
        break;

    case ECL_OPCODE_SET_BULLET_TRANSFORM:
    {
        PhotoBulletTransformRecord *slot =
            &enemy->bulletSpawnDescriptor.transforms[ECL_READ_INT(0)];
        slot->kind = ECL_READ_INT(1);
        slot->allowWhileActive = ECL_READ_INT(2);
        slot->payload.firstIntegerOperand = ECL_READ_INT(3);
        slot->payload.secondIntegerOperand = ECL_READ_INT(4);
        slot->payload.firstFloatOperand =
            (instruction->operandFlags & (1U << 5))
                ? TH095_ECL_RESOLVE_FLOAT(enemy, instruction->operands[5])
                : instruction->operands[5].asFloat;
        slot->payload.secondFloatOperand =
            (instruction->operandFlags & (1U << 6))
                ? TH095_ECL_RESOLVE_FLOAT(enemy, instruction->operands[6])
                : instruction->operands[6].asFloat;
        break;
    }

    case ECL_OPCODE_SET_SHOT_INTERVAL:
        enemy->shootIntervalFrames = ECL_READ_INT(0);
        if (enemy->shootIntervalFrames != 0)
            InitializeEclTargetTimer(&enemy->shootIntervalTimer);
        break;

    case ECL_OPCODE_SET_SHOT_INTERVAL_RANDOM_PHASE:
        enemy->shootIntervalFrames = ECL_READ_INT(0);
        if (enemy->shootIntervalFrames != 0)
            enemy->shootIntervalTimer =
                g_Rng.GetRandomU32InRange(
                    enemy->shootIntervalFrames);
        break;

    case ECL_OPCODE_ENABLE_SHOT_DEFERRAL:
        enemy->control.deferShotInstruction = 1;
        break;
    case ECL_OPCODE_DISABLE_SHOT_DEFERRAL:
        enemy->control.deferShotInstruction = 0;
        break;

    case ECL_OPCODE_SPAWN_PREPARED_BULLET_PATTERN:
        // This path uses local position and keeps the prepared descriptor.
        AssignEclShotPosition(enemy->bulletSpawnDescriptor.position,
                              enemy->position + enemy->shootOffset);
        g_PhotoBulletManager->SpawnBulletPattern(
            &enemy->bulletSpawnDescriptor);
        break;

    case ECL_OPCODE_SET_SHOT_OFFSET_XY:
        enemy->shootOffset.x =
            (instruction->operandFlags & 1U)
                ? TH095_ECL_RESOLVE_FLOAT(enemy, instruction->operands[0])
                : instruction->operands[0].asFloat;
        enemy->shootOffset.y =
            (instruction->operandFlags & 2U)
                ? TH095_ECL_RESOLVE_FLOAT(enemy, instruction->operands[1])
                : instruction->operands[1].asFloat;
        enemy->shootOffset.z = 0.0f;
        break;

    case ECL_OPCODE_SET_PHOTO_TARGET_SLOT:
        if (ECL_READ_INT(0) >= 0)
        {
            g_PhotoEnemyManager->photoTargets[ECL_READ_INT(0)] =
                enemy;
            enemy->control.photoTarget = 1;
            enemy->photoTargetSlot =
                static_cast<u8>(ECL_READ_INT(0));
        }
        else
        {
            g_PhotoEnemyManager->photoTargets[enemy->photoTargetSlot] = 0;
            enemy->control.photoTarget = 0;
        }
        break;

    case ECL_OPCODE_SET_ENEMY_DRAW_GROUP:
        enemy->drawGroup =
            static_cast<u8>(ECL_READ_INT(0));
        break;

    case ECL_OPCODE_PLAY_POSITIONED_SOUND:
        g_SoundPlayer.PlaySoundPositionedByIdx(
            static_cast<SoundIdx>(ECL_READ_INT(0)),
            enemy->position.x);
        break;

    case ECL_OPCODE_SET_CAPTURE_SUBROUTINE:
        enemy->photoCaptureEclSubroutineId =
            instruction->operands[0].lowWord;
        break;

    case ECL_OPCODE_SET_SUBROUTINE_SLOT:
        enemy->eclSubroutineIds[ECL_READ_INT(1)] =
            static_cast<i16>(ECL_READ_INT(0));
        break;

    case ECL_OPCODE_CALL_REGISTERED_SUBROUTINE:
        enemy->pendingEclSubroutineIndex =
            static_cast<i16>(ECL_READ_INT(0));
        goto enter_registered_subroutine;

enter_registered_subroutine:
        enemy->activeEclContext->currentInstr =
            reinterpret_cast<EclRawInstruction *>(
                reinterpret_cast<u8 *>(instruction) + instruction->nextOffset);
        if (!enemy->control.suppressEclCallStack)
        {
            memcpy(enemy->activeEclCallStack + enemy->activeEclCallStackDepth,
                   &enemy->mainEclContext,
                   sizeof(enemy->mainEclContext));
        }
        this->InitializeContext(
            &enemy->mainEclContext,
            enemy->eclSubroutineIds[enemy->pendingEclSubroutineIndex]);
        if (enemy->activeEclCallStackDepth < ENEMY_ECL_CALL_STACK_DEPTH - 1)
            ++enemy->activeEclCallStackDepth;
        enemy->pendingEclSubroutineIndex = PHOTO_ENEMY_NO_SUBROUTINE;
        goto restart_context;

    case ECL_OPCODE_SET_ALL_LIFE_VALUES:
        enemy->phaseStartingLife =
            enemy->life =
                enemy->maximumLife =
                    ECL_READ_INT(0);
        break;

    case ECL_OPCODE_SET_COMPLETION_COUNTDOWN:
    {
        g_ActivePhotoGameTask->completion.timer =
            g_ActivePhotoGameTask->completion.hudEnabled =
                ECL_READ_INT(0);
        break;
    }

    case ECL_OPCODE_SCHEDULE_CALL_AT_PHOTO_INDEX:
        enemy->eclSchedule.photoIndices[ECL_READ_INT(0)] =
            ECL_READ_INT(1);
        enemy->eclSchedule.subroutineWords[ECL_READ_INT(0)] =
            ECL_READ_INT(2);
        break;

    case ECL_OPCODE_STORE_PAIR_AND_RESET_ECL_TIMER:
    {
        enemy->eclTimerResetWords.first = ECL_READ_INT(0);
        enemy->eclTimerResetWords.second = ECL_READ_INT(1);
        InitializeEclTargetTimer(&enemy->eclTimer);
        break;
    }

    case ECL_OPCODE_REPLACE_CHILD_CONTEXT:
    {
        lhsInt = ECL_READ_INT(0);
        if (enemy->childEclBlocks[lhsInt])
            ZunMemory::Free(
                enemy->childEclBlocks[lhsInt]);
        enemy->childEclBlocks[lhsInt] = 0;
        if (ECL_READ_INT(1) >= 0)
        {
            enemy->childEclBlocks[lhsInt] =
                static_cast<EnemyChildEclBlock *>(
                    Th095Alloc(sizeof(EnemyChildEclBlock)));
            if (enemy->childEclBlocks[lhsInt])
            {
                memset(enemy->childEclBlocks[lhsInt], 0,
                       sizeof(EnemyChildEclBlock));
                enemy->childEclBlocks[lhsInt]->subId =
                    ECL_READ_INT(1);
                this->InitializeContext(
                    &enemy->childEclBlocks[lhsInt]->eclContext,
                    enemy->childEclBlocks[lhsInt]->subId);
                memcpy(
                    &enemy->childEclBlocks[lhsInt]->eclContext.scriptState,
                    &enemy->activeEclContext->scriptState, sizeof(EclScriptState));
            }
        }
        break;
    }

    case ECL_OPCODE_SET_ENEMY_CONTROL_BIT_23:
        enemy->control.unknown023 =
            instruction->operands[0].lowByte;
        break;

    case ECL_OPCODE_CALL_EXTENDED_CALLBACK:
        g_EclExtendedCallbacks[ECL_READ_INT(0)](enemy, instruction);
        break;

    case ECL_OPCODE_SET_PER_FRAME_CALLBACK:
        if (ECL_READ_INT(0) >= 0)
        {
            enemy->activeEclContext->perFrameCallback =
                g_EclExtendedCallbacks[ECL_READ_INT(0)];
            enemy->activeEclContext->perFrameInstruction = instruction;
        }
        else
        {
            enemy->activeEclContext->perFrameCallback = 0;
        }
        break;

    case ECL_OPCODE_ADD_SCRIPT_TIME:
        AddTimerValue(&enemy->activeEclContext->time,
                      ECL_READ_INT(0));
        break;

    case ECL_OPCODE_SPAWN_ENEMY_AT_SELF:
        if (enemy->life > 0)
        {
            g_PhotoEnemyManager->SpawnWithContext(
                ECL_RAW_INT(0),
                &enemy->position,
                ECL_SPAWNED_ENEMY_LIFE, 0, 0,
                &enemy->activeEclContext->scriptState);
        }
        break;

    case ECL_OPCODE_SPAWN_ENEMY_AT_OFFSET:
        if (enemy->life > 0)
        {
            SpawnAtOffsetOperands packet;
            PhotoEnemy *spawned;
            {
                Float3 position;
                memcpy(&packet, instruction->operands, sizeof(packet));
                position.x = (instruction->operandFlags & (1U << 1))
                    ? enemy->ResolveFloat(packet.offset.x)
                    : packet.offset.x;
                position.y = (instruction->operandFlags & (1U << 2))
                    ? enemy->ResolveFloat(packet.offset.y)
                    : packet.offset.y;
                position.z = (instruction->operandFlags & (1U << 3))
                    ? enemy->ResolveFloat(packet.offset.z)
                    : packet.offset.z;
                position += enemy->position;
                spawned =
                    g_PhotoEnemyManager->SpawnWithContext(
                        packet.subroutineId, &position, ECL_SPAWNED_ENEMY_LIFE, 0, 0,
                        &enemy->activeEclContext->scriptState);
            }
            (void)spawned;
        }
        break;

    case ECL_OPCODE_RESET_NON_PHOTO_TARGETS:
        PhotoEnemyManager::ResetNonPhotoTargets(g_PhotoEnemyManager);
        break;

    case ECL_OPCODE_QUEUE_ENEMY_VM_INTERRUPT:
        enemy->vm.pendingInterrupt =
            static_cast<i16>(ECL_READ_INT(0));
        break;

    case ECL_OPCODE_SET_BULLET_PATTERN_SOUNDS:
        if (ECL_READ_INT(0) >= 0)
        {
            enemy->bulletSpawnDescriptor.spawnSound = ECL_READ_INT(0);
            enemy->bulletSpawnDescriptor.transformFlags |=
                PHOTO_BULLET_TRANSFORM_PLAY_SPAWN_SOUND;
        }
        else
        {
            enemy->bulletSpawnDescriptor.transformFlags &=
                ~PHOTO_BULLET_TRANSFORM_PLAY_SPAWN_SOUND;
        }
        enemy->bulletSpawnDescriptor.transformSound =
            ECL_READ_INT(1);
        break;

    case ECL_OPCODE_SET_CALL_STACK_SUPPRESSION:
        enemy->control.suppressEclCallStack =
            instruction->operands[0].lowByte;
        break;

    case ECL_OPCODE_COPY_CAPTURE_ID_AND_RESET_ECL_TIMER:
    {
        enemy->eclTimerResetWords.second = enemy->photoCaptureEclSubroutineId;
        InitializeEclTargetTimer(&enemy->eclTimer);
        break;
    }

    case ECL_OPCODE_SET_DRAW_GROUP_2_AND_CONTROL_BIT_7:
        enemy->control.unknown007 =
            instruction->operands[0].lowByte;
        enemy->drawGroup = ECL_CONTROL_BIT_7_DRAW_GROUP;
        break;

    case ECL_OPCODE_CONFIGURE_ENEMY_TRAIL:
    {
        enemy->trailConfig.flags =
            static_cast<u8>(ECL_RAW_INT(0));
        enemy->trailConfig.length =
            static_cast<i16>(ECL_READ_INT(1));
        enemy->trailConfig.unknown04 =
            static_cast<i16>(ECL_READ_INT(2));
        enemy->trailConfig.sampleStride =
            static_cast<i16>(ECL_READ_INT(3));
        if ((enemy->trailConfig.flags &
             PHOTO_ENEMY_TRAIL_INITIALIZE_STRIP) != 0)
        {
            g_AnmManager->InitializeHorizontalTextureStrip(
                &enemy->vm,
                enemy->trailVertices,
                (enemy->trailConfig.length /
                 enemy->trailConfig.sampleStride) << 1);
        }
        break;
    }

    case ECL_OPCODE_SET_ENEMY_TIMER_4CAC:
    {
        enemy->timer4cac =
            ECL_READ_INT(0);
        break;
    }

    case ECL_OPCODE_SET_ENEMY_VM_ROTATION_Z:
        enemy->vm.rotation.z =
            (instruction->operandFlags & 1U)
                ? TH095_ECL_RESOLVE_FLOAT(enemy, instruction->operands[0])
                : instruction->operands[0].asFloat;
        break;

    case ECL_OPCODE_POLAR_TO_CARTESIAN_Y_THEN_X:
        *ECL_WRITE_FLOAT(1) =
            sinf(ECL_READ_FLOAT_BITS(2)) *
                ECL_READ_FLOAT_BITS(3);
        *ECL_WRITE_FLOAT(0) =
            cosf(ECL_READ_FLOAT_BITS(2)) *
                ECL_READ_FLOAT_BITS(3);
        break;

    case ECL_OPCODE_RANDOM_ANGLE_BY_HORIZONTAL_REGION:
        if (((g_PhotoPlayer->playerPosition.x <
              enemy->position.x) &&
             (enemy->position.x > ECL_ANGLE_REGION_LEFT_X)) ||
            (enemy->position.x > ECL_ANGLE_REGION_RIGHT_X))
        {
            *ECL_WRITE_FLOAT(0) = AddNormalizeAngle(
                g_Rng.GetRandomF32() * ZUN_HALF_PI +
                    ZUN_3_QUARTER_PI,
                0.0f);
        }
        else
        {
            *ECL_WRITE_FLOAT(0) =
                g_Rng.GetRandomF32() * ZUN_HALF_PI -
                ZUN_QUARTER_PI;
        }
        break;

    case ECL_OPCODE_SET_ENEMY_CONTROL_BIT_28:
        enemy->control.unknown028 =
            ECL_READ_INT(0);
        break;

    case ECL_OPCODE_SET_MINIMUM_SHOT_DISTANCE:
        enemy->minimumPlayerDistanceSquared =
            ECL_READ_FLOAT_BITS(0);
        enemy->minimumPlayerDistanceSquared *=
            enemy->minimumPlayerDistanceSquared;
        break;

    case ECL_OPCODE_SET_PHASE_STARTING_LIFE:
        enemy->phaseStartingLife = ECL_READ_INT(0);
        break;

    case ECL_OPCODE_SET_SECONDARY_CONTROL_BIT_5:
        enemy->secondaryControl.unknown005 =
            ECL_READ_INT(0);
        break;

    case ECL_OPCODE_SET_PHOTO_LIMIT:
        AssignPhotoCameraLimit(
            &g_PhotoPlayer->camera,
            ECL_READ_INT(0));
        break;

    case ECL_OPCODE_SIGNAL_PLAYER_DEATH_TRANSITION_COMPLETE:
        g_ActivePhotoGameTask->playerDeathTransitionComplete = 1;
        break;

    case ECL_OPCODE_SET_PHOTO_MARKER_PULSE:
    {
        enemy->secondaryControl.showPhotoMarker =
            ECL_READ_INT(0);
        enemy->photoMarkerPulseTimer =
            ECL_READ_INT(1);
        break;
    }

    case ECL_OPCODE_DESPAWN_BULLETS_AND_LASERS:
        g_PhotoBulletManager->DespawnAllBullets();
        PhotoEffectManager::DespawnAllLasers(g_PhotoEffectManager);
        break;

    case ECL_OPCODE_BEGIN_PHOTO_CARD_SESSION:
    {
        if (g_PhotoEnemyManager->eclPhotoCardSession)
            g_PhotoEnemyManager->eclPhotoCardSession->Destroy();
        g_PhotoEnemyManager->eclPhotoCardSession = PhotoCardInfo::Create(
            reinterpret_cast<char *>(instruction->operands));
        if (!g_PhotoEnemyManager->eclPhotoCardSession)
            return ZUN_ERROR;
        g_Background->StartSpellBackground();
        g_SoundPlayer.PlaySoundByIdx(SOUND_PHOTO_CARD_START, 0);

        enemy->attachedVmId =
            g_PhotoBulletManager->bulletAnm->CreateVmAtWorld(
                BULLET_ANM_SCRIPT_PHOTO_CARD_TIMER, &enemy->position);
        g_AnmManager->GetVm(
            enemy->attachedVmId)
            ->counterVar0 = Th095PreserveI32(g_ActivePhotoGameTask->completion.timer.current);
        break;
    }

    case ECL_OPCODE_FINISH_PHOTO_CARD_SESSION:
    {
        if (g_PhotoEnemyManager->eclPhotoCardSession)
        {
            g_PhotoEnemyManager->eclPhotoCardSession->BeginFinishing();
            g_PhotoEnemyManager->eclPhotoCardSession = 0;
            g_Background->StopSpellBackground();
            g_AnmManager->MarkVmForDeletion(
                enemy->attachedVmId);
            enemy->attachedVmId.value =
                Th095PreserveI32(0);
        }
        break;
    }

    case ECL_OPCODE_SPAWN_PHOTO_PULSE:
    {
        enemy->photoPulseTimer =
            ECL_READ_INT(0);
        enemy->photoPulseDurationTimer =
            ECL_READ_INT(0);
        enemy->photoPulseVmId =
            g_PhotoBulletManager->bulletAnm->CreateVmAtWorld(
                BULLET_ANM_SCRIPT_PHOTO_PULSE, &enemy->position);
        g_SoundPlayer.PlaySoundByIdx(SOUND_PHOTO_PULSE, 0);
        break;
    }

#include "EclRunTargetPhoto.inl"
