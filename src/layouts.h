// The public structures the game hands over: AMD ffx_api v1.1.4 and Streamline 1.x.
// The game uses Streamline 1.4.7 and the newest public 1.x header is 1.1.1, so what is
// read through "sl_old" below is checked by tools (analyze.py), not taken for granted.
#pragma once
#include <stdint.h>
#include "parts/ffx.h"
namespace sl_old { // the game's Streamline
struct Resource { char type; void* native; void* memory; void* view; uint32_t state; void* ext; };
struct Extent { uint32_t top, left, w, h; };
struct Constants {
    float view_to_clip[16], clip_to_view[16], lens[16], clip_to_prev[16], prev_to_clip[16];
    float jitter[2], motion_scale[2], pinhole[2], position[3], up[3], right[3], forward[3];
    float nearest, farthest, fov, aspect, invalid_motion;
    char depth_inverted, camera_motion, motion_3d, reset, not_game, orthographic, dilated, jittered;
    void* ext;
};
static_assert(sizeof(Constants) == 432, "layout");
}
