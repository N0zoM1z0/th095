#pragma once

namespace th095
{
namespace FileSystem
{

// OpenFile takes a 32-bit BOOL at the ABI boundary. Zero selects only
// the archive; every nonzero value selects only the loose disk path.
enum FileOpenSource
{
    FILE_OPEN_ARCHIVE_ENTRY = 0,
    FILE_OPEN_DISK_PATH = 1
};

} // namespace FileSystem
} // namespace th095
