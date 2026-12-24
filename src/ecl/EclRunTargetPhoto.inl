// Moving rotating lasers start at full length, so these only set the field.
#define PHOTO_ECL_MOVING_LASER_SPEED 2.0f
#define PHOTO_ECL_FAST_EXTENSION_LASER_SPEED 5.0f

    case ECL_OPCODE_SPAWN_STRAIGHT_LASER:
    {
        PhotoStraightLaserSpawnArgs args;
        memset(&args, 0, sizeof(args));
        args.position = enemy->worldPosition + enemy->shootOffset;
        args.type = (i16)ECL_READ_INT(0);
        args.color = (i16)ECL_READ_INT(1);
        TH095_ECL_ASSIGN_FLOAT(args.speed, 2);
        args.angle = AddNormalizeAngle(
            ECL_READ_FLOAT_BITS(3), 0.0f);
        TH095_ECL_ASSIGN_FLOAT(args.maximumLength, 4);
        TH095_ECL_ASSIGN_FLOAT(args.width, 5);
        args.initialLength = 0;
        g_PhotoEffectManager->Spawn(PHOTO_EFFECT_SPAWN_STRAIGHT_LASER, &args);
        break;
    }

    case ECL_OPCODE_SPAWN_STRAIGHT_LASER_AIMED:
    {
        PhotoStraightLaserSpawnArgs args;
        memset(&args, 0, sizeof(args));
        args.position = enemy->worldPosition + enemy->shootOffset;
        args.type = (i16)ECL_READ_INT(0);
        args.color = (i16)ECL_READ_INT(1);
        TH095_ECL_ASSIGN_FLOAT(args.speed, 2);
        args.angle = AddNormalizeAngle(
            ECL_READ_FLOAT_BITS(3),
            g_PhotoPlayer->AngleFromPoint(&args.position));
        TH095_ECL_ASSIGN_FLOAT(args.maximumLength, 4);
        TH095_ECL_ASSIGN_FLOAT(args.width, 5);
        args.initialLength = 0;
        g_PhotoEffectManager->Spawn(PHOTO_EFFECT_SPAWN_STRAIGHT_LASER, &args);
        break;
    }

    case ECL_OPCODE_SPAWN_ROTATING_LASER:
    {
        PhotoRotatingLaserSpawnArgs args;
        memset(&args, 0, sizeof(args));
        args.speed = PHOTO_LASER_DEFAULT_SPEED;
        args.position = enemy->worldPosition + enemy->shootOffset;
        args.type = (i16)ECL_READ_INT(0);
        args.color = (i16)ECL_READ_INT(1);
        args.angle = AddNormalizeAngle(
            ECL_READ_FLOAT_BITS(2), 0.0f);
        TH095_ECL_ASSIGN_FLOAT(args.maximumLength, 3);
        args.initialLength = args.maximumLength;
        TH095_ECL_ASSIGN_FLOAT(args.maximumWidth, 4);
        args.startupDuration = ECL_READ_INT(5);
        args.growthDuration = ECL_READ_INT(6);
        args.sustainDuration = ECL_READ_INT(7);
        args.fadeDuration = ECL_READ_INT(8);
        args.angularVelocity = AddNormalizeAngle(
            ECL_READ_FLOAT_BITS(9), 0.0f);
        args.followPhotoTarget = ECL_RAW_INT(10);
        g_PhotoEffectManager->Spawn(PHOTO_EFFECT_SPAWN_ROTATING_LASER, &args);
        break;
    }

    case ECL_OPCODE_SPAWN_ROTATING_LASER_AIMED:
    {
        PhotoRotatingLaserSpawnArgs args;
        memset(&args, 0, sizeof(args));
        args.speed = PHOTO_LASER_DEFAULT_SPEED;
        args.position = enemy->worldPosition + enemy->shootOffset;
        args.type = (i16)ECL_READ_INT(0);
        args.color = (i16)ECL_READ_INT(1);
        args.angle = AddNormalizeAngle(
            ECL_READ_FLOAT_BITS(2),
            g_PhotoPlayer->AngleFromPoint(&args.position));
        TH095_ECL_ASSIGN_FLOAT(args.maximumLength, 3);
        args.initialLength = args.maximumLength;
        TH095_ECL_ASSIGN_FLOAT(args.maximumWidth, 4);
        args.startupDuration = ECL_READ_INT(5);
        args.growthDuration = ECL_READ_INT(6);
        args.sustainDuration = ECL_READ_INT(7);
        args.fadeDuration = ECL_READ_INT(8);
        args.angularVelocity = AddNormalizeAngle(
            ECL_READ_FLOAT_BITS(9), 0.0f);
        args.followPhotoTarget = ECL_RAW_INT(10);
        g_PhotoEffectManager->Spawn(PHOTO_EFFECT_SPAWN_ROTATING_LASER, &args);
        break;
    }

    case ECL_OPCODE_SPAWN_EXTENDING_ROTATING_LASER:
    {
        PhotoRotatingLaserSpawnArgs args;
        memset(&args, 0, sizeof(args));
        args.speed = PHOTO_LASER_DEFAULT_SPEED;
        args.position = enemy->worldPosition + enemy->shootOffset;
        args.type = (i16)ECL_READ_INT(0);
        args.color = (i16)ECL_READ_INT(1);
        args.angle = AddNormalizeAngle(
            ECL_READ_FLOAT_BITS(2), 0.0f);
        args.initialLength = 0.0f;
        TH095_ECL_ASSIGN_FLOAT(args.maximumLength, 3);
        TH095_ECL_ASSIGN_FLOAT(args.maximumWidth, 4);
        args.startupDuration = ECL_READ_INT(5);
        args.growthDuration = ECL_READ_INT(6);
        args.sustainDuration = ECL_READ_INT(7);
        args.fadeDuration = ECL_READ_INT(8);
        args.angularVelocity = AddNormalizeAngle(
            ECL_READ_FLOAT_BITS(9), 0.0f);
        args.followPhotoTarget = ECL_RAW_INT(10);
        g_PhotoEffectManager->Spawn(PHOTO_EFFECT_SPAWN_ROTATING_LASER, &args);
        break;
    }

    case ECL_OPCODE_SPAWN_EXTENDING_ROTATING_LASER_AIMED:
    {
        PhotoRotatingLaserSpawnArgs args;
        memset(&args, 0, sizeof(args));
        args.speed = PHOTO_LASER_DEFAULT_SPEED;
        args.position = enemy->worldPosition + enemy->shootOffset;
        args.type = (i16)ECL_READ_INT(0);
        args.color = (i16)ECL_READ_INT(1);
        args.angle = AddNormalizeAngle(
            ECL_READ_FLOAT_BITS(2),
            g_PhotoPlayer->AngleFromPoint(&args.position));
        args.initialLength = 0.0f;
        TH095_ECL_ASSIGN_FLOAT(args.maximumLength, 3);
        TH095_ECL_ASSIGN_FLOAT(args.maximumWidth, 4);
        args.startupDuration = ECL_READ_INT(5);
        args.growthDuration = ECL_READ_INT(6);
        args.sustainDuration = ECL_READ_INT(7);
        args.fadeDuration = ECL_READ_INT(8);
        args.angularVelocity = AddNormalizeAngle(
            ECL_READ_FLOAT_BITS(9), 0.0f);
        args.followPhotoTarget = ECL_RAW_INT(10);
        g_PhotoEffectManager->Spawn(PHOTO_EFFECT_SPAWN_ROTATING_LASER, &args);
        break;
    }

    case ECL_OPCODE_SPAWN_MOVING_ROTATING_LASER:
    {
        PhotoRotatingLaserSpawnArgs args;
        memset(&args, 0, sizeof(args));
        args.speed = PHOTO_LASER_DEFAULT_SPEED;
        args.position = enemy->worldPosition + enemy->shootOffset;
        args.type = (i16)ECL_READ_INT(0);
        args.color = (i16)ECL_READ_INT(1);
        args.angle = AddNormalizeAngle(
            ECL_READ_FLOAT_BITS(2), 0.0f);
        TH095_ECL_ASSIGN_FLOAT(args.maximumLength, 3);
        args.initialLength = args.maximumLength;
        TH095_ECL_ASSIGN_FLOAT(args.maximumWidth, 4);
        args.startupDuration = ECL_READ_INT(5);
        args.growthDuration = ECL_READ_INT(6);
        args.sustainDuration = ECL_READ_INT(7);
        args.fadeDuration = ECL_READ_INT(8);
        args.angularVelocity = AddNormalizeAngle(
            ECL_READ_FLOAT_BITS(9), 0.0f);
        args.followPhotoTarget = ECL_RAW_INT(10);
        TH095_ECL_ASSIGN_FLOAT(args.velocity.x, 11);
        TH095_ECL_ASSIGN_FLOAT(args.velocity.y, 12);
        args.speed = PHOTO_ECL_MOVING_LASER_SPEED;
        g_PhotoEffectManager->Spawn(PHOTO_EFFECT_SPAWN_ROTATING_LASER, &args);
        break;
    }

    case ECL_OPCODE_SPAWN_MOVING_ROTATING_LASER_FAST_EXTENSION:
    {
        PhotoRotatingLaserSpawnArgs args;
        memset(&args, 0, sizeof(args));
        args.speed = PHOTO_LASER_DEFAULT_SPEED;
        args.position = enemy->worldPosition + enemy->shootOffset;
        args.type = (i16)ECL_READ_INT(0);
        args.color = (i16)ECL_READ_INT(1);
        args.angle = AddNormalizeAngle(
            ECL_READ_FLOAT_BITS(2), 0.0f);
        TH095_ECL_ASSIGN_FLOAT(args.maximumLength, 3);
        args.initialLength = args.maximumLength;
        TH095_ECL_ASSIGN_FLOAT(args.maximumWidth, 4);
        args.startupDuration = ECL_READ_INT(5);
        args.growthDuration = ECL_READ_INT(6);
        args.sustainDuration = ECL_READ_INT(7);
        args.fadeDuration = ECL_READ_INT(8);
        args.angularVelocity = AddNormalizeAngle(
            ECL_READ_FLOAT_BITS(9), 0.0f);
        args.followPhotoTarget = ECL_RAW_INT(10);
        TH095_ECL_ASSIGN_FLOAT(args.velocity.x, 11);
        TH095_ECL_ASSIGN_FLOAT(args.velocity.y, 12);
        args.speed = PHOTO_ECL_FAST_EXTENSION_LASER_SPEED;
        g_PhotoEffectManager->Spawn(PHOTO_EFFECT_SPAWN_ROTATING_LASER, &args);
        break;
    }

    case ECL_OPCODE_SPAWN_MOVING_ROTATING_LASER_AIMED:
    {
        PhotoRotatingLaserSpawnArgs args;
        memset(&args, 0, sizeof(args));
        args.speed = PHOTO_LASER_DEFAULT_SPEED;
        args.position = enemy->worldPosition + enemy->shootOffset;
        args.type = (i16)ECL_READ_INT(0);
        args.color = (i16)ECL_READ_INT(1);
        args.angle = AddNormalizeAngle(
            ECL_READ_FLOAT_BITS(2),
            g_PhotoPlayer->AngleFromPoint(&args.position));
        TH095_ECL_ASSIGN_FLOAT(args.maximumLength, 3);
        args.initialLength = args.maximumLength;
        TH095_ECL_ASSIGN_FLOAT(args.maximumWidth, 4);
        args.startupDuration = ECL_READ_INT(5);
        args.growthDuration = ECL_READ_INT(6);
        args.sustainDuration = ECL_READ_INT(7);
        args.fadeDuration = ECL_READ_INT(8);
        args.angularVelocity = AddNormalizeAngle(
            ECL_READ_FLOAT_BITS(9), 0.0f);
        args.followPhotoTarget = ECL_RAW_INT(10);
        TH095_ECL_ASSIGN_FLOAT(args.velocity.x, 11);
        TH095_ECL_ASSIGN_FLOAT(args.velocity.y, 12);
        args.speed = PHOTO_ECL_MOVING_LASER_SPEED;
        g_PhotoEffectManager->Spawn(PHOTO_EFFECT_SPAWN_ROTATING_LASER, &args);
        break;
    }

    case ECL_OPCODE_SET_PHOTO_SCORE_MULTIPLIER:
        g_PhotoStage->scoreMultiplier =
            ECL_READ_FLOAT_BITS(0);
        break;

    case ECL_OPCODE_SPAWN_ENEMY_VM_AT_WORLD:
    {
        Float3 position = enemy->worldPosition + enemy->shootOffset;
        g_PhotoEnemyManager->enemyAnm->CreateVmAtWorld(ECL_READ_INT(0), &position);
        break;
    }

    case ECL_OPCODE_STORE_ENEMY_WORLD_VM_HANDLE:
    {
        Float3 position = enemy->worldPosition + enemy->shootOffset;
        enemy->anmHandles[ECL_READ_INT(0)] =
            g_PhotoEnemyManager->enemyAnm->CreateVmAtWorld(ECL_READ_INT(1), &position);
        break;
    }

    case ECL_OPCODE_INTERRUPT_STORED_ENEMY_VM:
    {
        AnmVm *vm = g_AnmManager->GetVm(
            enemy->anmHandles[ECL_READ_INT(0)]);
        if (vm)
            SetVmInterrupt(vm, static_cast<i16>(ECL_READ_INT(1)));
        break;
    }

    case ECL_OPCODE_SET_ATTACHED_VM_FOLLOW_FROZEN:
    {
        enemy->secondaryControl.freezeAttachedVm =
            ECL_READ_INT(0);
        break;
    }
