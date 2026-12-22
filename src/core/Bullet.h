#pragma once

#include <vector>

#include "core/Tank.h"
#include "core/Vec2.h"

namespace tank::core {

struct Bullet {
    int ownerId = 0;
    Vec2 pos;
    Vec2 vel;
    double radius = BulletRadius;
    double age = 0.0;
    int bounces = 0;
    // Per-bullet bounce budget; 0 (or negative) falls back to cfg.bulletMaxBounces.
    int maxBounces = 0;
    bool alive = true;
    Vec2 lastBouncePos{};
    double lastBounceAge = -1;

    static Vec2 computeMuzzleSpawn(const Tank &tank,
                                   const GameConfig &cfg,
                                   const std::vector<WallRect> &walls);

    // True when the barrel centerline segment (tank center to muzzle) crosses
    // an unexpanded wall rect. Skimming past a wall corner does not count.
    // When true, hitPosOut (if set) receives the first wall intersection point.
    static bool isMuzzleBlocked(const Tank &tank,
                                const GameConfig &cfg,
                                const std::vector<WallRect> &walls,
                                Vec2 *hitPosOut = nullptr);

    void step(float dt,
              const GameConfig &cfg,
              const std::vector<WallRect> &walls);

    bool canHitTank(const Tank &tank, const GameConfig &cfg) const;
};

} // namespace tank::core
