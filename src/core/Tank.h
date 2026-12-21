#pragma once

#include <vector>

#include "core/GameConfig.h"
#include "core/GameState.h"
#include "core/Vec2.h"

namespace tank::core {

// Tag type for the simulation constants declared in core/GameConfig.h. The
// physics entry points accept it explicitly as a stable config seam; numeric
// values still come from the inline constants in GameConfig.h.
struct GameConfig {};

struct Tank {
    int id = 0;
    Vec2 pos;
    double angle = 0.0; // radians, 0 = +X
    int hp = DefaultTankMaxHp;
    int maxHp = DefaultTankMaxHp;
    bool alive = true;
    double fireCooldownSec = 0.0;
    int activeBullets = 0;

    // input.moveX steers (negative left, positive right); input.moveY is
    // throttle (positive forward along angle). Collision uses 3 passes of
    // circle-vs-AABB closest-point push-out for sliding along walls.
    void applyMovement(float dt,
                       const PlayerInput &input,
                       const GameConfig &cfg,
                       const std::vector<WallRect> &walls);

    static void resolveTankOverlap(Tank &a,
                                   Tank &b,
                                   float radius,
                                   const std::vector<WallRect> &walls);
};

} // namespace tank::core
