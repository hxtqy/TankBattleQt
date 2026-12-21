#pragma once

#include <cstddef>
#include <vector>

#include "core/Bullet.h"
#include "core/GameConfig.h"
#include "core/GameState.h"
#include "core/Maze.h"
#include "core/Tank.h"
#include "core/Vec2.h"

namespace tank::core {

// Pure C++17 grid A* + simple tank bot. No Qt dependencies.
class BotController final {
public:
    // 4-neighbor A* with Manhattan heuristic. Returns cell centers from the
    // start cell to the goal cell, or an empty vector if unreachable.
    static std::vector<Vec2> findPath(const Maze &maze, const Vec2 &start, const Vec2 &goal);

    PlayerInput computeInput(float dt,
                             const Tank &self,
                             const Tank &target,
                             const Maze &maze,
                             const GameConfig &cfg,
                             const std::vector<Bullet> &bullets = {});

    void reset();

private:
    std::vector<Vec2> path_;
    std::size_t pathIndex_ = 0;
    int lastSelfCell_ = -1;
    int lastTargetCell_ = -1;
    double replanTimer_ = 0.0;
    double stuckSampleTimer_ = 0.0;
    double unstuckTimer_ = 0.0;
    double unstuckTurn_ = 1.0;
    Vec2 stuckAnchor_;
    double bankAimTimer_ = 0.0;
    double bankAimAngle_ = 0.0;
    bool bankAimValid_ = false;
    int dodgeSide_ = 0;
    double dodgeHoldTimer_ = 0.0;
};

} // namespace tank::core
