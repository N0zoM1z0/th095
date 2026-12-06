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

// Only the leading word is read. A negative value ends the list and need
// not be followed by the rest of a 0x38-byte record.
struct PhotoShtDescriptorPrefix
{
    i16 intervalOrTerminator;
};

enum { PHOTO_SHT_DESCRIPTOR_STRIDE = 0x38 };

typedef char PhotoShtNormalAxisSpeedAt14[
    (offsetof(PhotoShtFile, normalAxisSpeed) == 0x14) ? 1 : -1];
typedef char PhotoShtFocusedDiagonalSpeedAt20[
    (offsetof(PhotoShtFile, focusedDiagonalSpeed) == 0x20) ? 1 : -1];
typedef char PhotoShtPowerLevelsLayout[
    (offsetof(PhotoShtFile, shotPowerLevels) == 0x24 &&
     sizeof(PhotoShtFile::ShotPowerLevel) == 0x8) ? 1 : -1];
typedef char PhotoShtDescriptorPrefixSizeIs2[
    (sizeof(PhotoShtDescriptorPrefix) == 2) ? 1 : -1];

} // namespace th095

#endif
