#pragma once

#include "inttypes.hpp"

namespace th095
{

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
