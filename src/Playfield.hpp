#ifndef TH095_PLAYFIELD_HPP
#define TH095_PLAYFIELD_HPP

// Playfield coordinates: x is centered and y starts at the top edge.
#define PLAYFIELD_WIDTH 384.0f
#define PLAYFIELD_HALF_WIDTH 192.0f
#define PLAYFIELD_HEIGHT 448.0f

// Aya and the viewfinder are clamped to this area.
#define PLAYFIELD_MOVE_LIMIT_X 184.0f
#define PLAYFIELD_MOVE_LIMIT_TOP 32.0f
#define PLAYFIELD_MOVE_LIMIT_BOTTOM 436.0f

// The game renders a fixed-size screen.
#define GAME_SCREEN_WIDTH 640
#define GAME_SCREEN_HEIGHT 480

// Screen rectangle covered by the playfield, in pixels.
#define PLAYFIELD_SCREEN_LEFT 128
#define PLAYFIELD_SCREEN_TOP 16
#define PLAYFIELD_SCREEN_RIGHT 512
#define PLAYFIELD_SCREEN_BOTTOM 464

#endif
