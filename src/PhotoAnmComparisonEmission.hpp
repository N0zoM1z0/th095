#pragma once

#include "AnmVmId.hpp"

namespace th095
{

// A direct value test loses the receiver home under VC7.1. Preserve the
// same typed read phase for capture, focus, and entry VM tests.
static __forceinline u32 ReadStoredPhotoVmId(const AnmVmIdStorage *id)
{
    return id->value;
}

// VC7.1 materializes the comparison's zero operand in a separate stack
// home. Keep that temporary distinct from the camera, player and stage
// handles; those are stored without a constructor.
struct PhotoAnmVmIdValue
{
    i32 value;

    PhotoAnmVmIdValue(i32 value)
    {
        this->value = value;
    }
};

} // namespace th095
