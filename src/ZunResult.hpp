#pragma once

// MIDI retains the global result type in its existing VC7.1 declarations.
// Other runtime code uses th095::ZunResult below.
enum ZunResult
{
    TH095_LEGACY_ZUN_SUCCESS = 0,
    TH095_LEGACY_ZUN_ERROR = -1
};

namespace th095
{
enum ZunResult
{
    ZUN_SUCCESS = 0,
    ZUN_ERROR = -1
};
} // namespace th095
