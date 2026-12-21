#pragma once

#include <vector>

#include "core/GameConfig.h"
#include "core/GameState.h"
#include "core/Vec2.h"

namespace tank::core {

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
                       const std::vector<WallRect> &walls,
                       float moveSpeedMult = 1.0f,
                       float turnSpeedMult = 1.0f);

    // Moves the tank by delta in 4 substeps, resolving walls and clamping to
    // the arena bounds after each substep so recoil can never clip.
    void applyDisplacement(const Vec2 &delta,
                           float radius,
                           const std::vector<WallRect> &walls,
                           double worldW,
                           double worldH);

    static void resolveTankOverlap(Tank &a,
                                   Tank &b,
                                   float radius,
                                   const std::vector<WallRect> &walls);
};

} // namespace tank::core
