#pragma once

#include "AnmVmId.hpp"

namespace th095
{

struct SceneAnmVmIdArray
{
    enum { COUNT = 0x9a };

    AnmVmIdStorage values[COUNT];

    AnmVmIdStorage &operator[](i32 index)
    {
        return this->values[index];
    }

    inline void SetInterrupt(i32 index, i32 interrupt);
};

} // namespace th095
