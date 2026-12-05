#ifndef TH095_PHOTO_ECL_FILE_HPP
#define TH095_PHOTO_ECL_FILE_HPP

#include "inttypes.hpp"
#include <stddef.h>

namespace th095
{

enum { PHOTO_ECL_FILE_VERSION = 0x800 };

// Each location is a file-relative offset on disk. PhotoEclManager::Load
// rebases the entries it uses to 32-bit addresses in the same buffer.
struct PhotoEclFile
{
    u32 version;
    i16 subroutineCount;
    i16 timelineCount;
    u32 timelineLocations[16];
    u32 subroutineLocations[1]; // Variable-length table.
};

typedef char PhotoEclFileTableLayout[
    (offsetof(PhotoEclFile, timelineLocations) == 0x08 &&
     offsetof(PhotoEclFile, subroutineLocations) == 0x48) ? 1 : -1];

} // namespace th095

#endif
