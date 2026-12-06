#pragma once

namespace th095
{

// VM list indices, not Chain priorities or ANM script numbers. Layers 1–5
// have no special setup in their draw callbacks.
enum AnmDrawLayer
{
    ANM_DRAW_LAYER_BEFORE_LOW_BACKGROUND = 0,
    ANM_DRAW_LAYER_CLEAR_SHAKE = 6,
    ANM_DRAW_LAYER_FIRST_FULL_WINDOW = 7,
    ANM_DRAW_LAYER_SECOND_FULL_WINDOW = 8,
};

} // namespace th095
