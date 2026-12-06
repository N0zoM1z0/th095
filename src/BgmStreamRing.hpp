#pragma once

#include "inttypes.hpp"

namespace th095
{

// The game splits a four-second BGM ring into sixteen notification segments.
// Buffer recreation must register the same number as initial stream creation.
static const u32 BGM_STREAM_RING_SECONDS = 4;
static const u32 BGM_STREAM_NOTIFICATION_COUNT = 16;

} // namespace th095
