#pragma once

#include "AnmVmCreateEmission.hpp"
#include "SceneMenuVmIds.hpp"

#define FRONT_END_ANM_LOADED(anm) \
    (reinterpret_cast< ::th095::AnmVmCreateEmission *>(anm))
