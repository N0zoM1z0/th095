#pragma once

namespace th095
{

// Interrupt requests sent to projectile VMs in bullet.anm. Some special
// scripts do not handle every request; the VM's normal lookup rules apply.
enum PhotoBulletAnmInterrupt
{
    PHOTO_BULLET_ANM_INTERRUPT_DESPAWN = 1,
    PHOTO_BULLET_ANM_INTERRUPT_ACTIVATE = 2,
    PHOTO_BULLET_ANM_INTERRUPT_SPAWN_FAST = 7,
    PHOTO_BULLET_ANM_INTERRUPT_SPAWN_NORMAL = 8,
    PHOTO_BULLET_ANM_INTERRUPT_SPAWN_SLOW = 9,
};

} // namespace th095
