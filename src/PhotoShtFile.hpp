#ifndef TH095_PHOTO_SHT_FILE_HPP
#define TH095_PHOTO_SHT_FILE_HPP

#include "inttypes.hpp"

#include <stddef.h>

namespace th095
{

// The loaded player.sht image. LoadSht calculates the diagonal speeds and
// rebases each descriptor slot in place without widening the file fields.
struct PhotoShtFile
{
    u16 unknown000;
    u16 shotPowerLevelCount;
    f32 hurtboxSize;
    f32 grazeSize;
    f32 unknown00c;
    f32 photoTargetSize;
    f32 normalAxisSpeed;
    f32 focusedAxisSpeed;
    f32 normalDiagonalSpeed;
    f32 focusedDiagonalSpeed;
    struct ShotPowerLevel
    {
        u32 descriptorLocation; // File offset on disk; 32-bit address after LoadSht.
        i32 unknown004;
    } shotPowerLevels[1]; // Variable-length tail, bounded by shotPowerLevelCount.
};

struct PhotoShtDescriptor
{
    i16 fireInterval; // A negative value terminates the descriptor list.
    u8 unknown002[0x38 - 2];
};

typedef char PhotoShtNormalAxisSpeedAt14[
    (offsetof(PhotoShtFile, normalAxisSpeed) == 0x14) ? 1 : -1];
typedef char PhotoShtFocusedDiagonalSpeedAt20[
    (offsetof(PhotoShtFile, focusedDiagonalSpeed) == 0x20) ? 1 : -1];
typedef char PhotoShtPowerLevelsLayout[
    (offsetof(PhotoShtFile, shotPowerLevels) == 0x24 &&
     sizeof(PhotoShtFile::ShotPowerLevel) == 0x8) ? 1 : -1];
typedef char PhotoShtDescriptorSizeIs38[
    (sizeof(PhotoShtDescriptor) == 0x38) ? 1 : -1];

} // namespace th095

#endif
