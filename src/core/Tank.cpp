#include "core/Tank.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace tank::core {
namespace {

constexpr int kCollisionPasses = 3;

void pushOutOfWall(Vec2 &pos, double radius, const WallRect &wall)
{
    const double closestX = std::clamp(pos.x, wall.x, wall.x + wall.w);
    const double closestY = std::clamp(pos.y, wall.y, wall.y + wall.h);
    const double dx = pos.x - closestX;
    const double dy = pos.y - closestY;
    const double distSq = dx * dx + dy * dy;
    const double radiusSq = radius * radius;

    if (distSq > 0.0) {
        if (distSq >= radiusSq) {
            return;
        }
        const double dist = std::sqrt(distSq);
        const double penetration = radius - dist;
        pos.x += (dx / dist) * penetration;
        pos.y += (dy / dist) * penetration;
        return;
    }

    // Center is on or inside the rect: push out along the minimum penetration
    // axis, so the contact normal is never zero/NaN.
    const double toLeft = pos.x - wall.x;
    const double toRight = (wall.x + wall.w) - pos.x;
    const double toTop = pos.y - wall.y;
    const double toBottom = (wall.y + wall.h) - pos.y;
    const double minPenetration = std::min(std::min(toLeft, toRight),
                                           std::min(toTop, toBottom));

    if (minPenetration == toLeft) {
        pos.x = wall.x - radius;
    } else if (minPenetration == toRight) {
        pos.x = wall.x + wall.w + radius;
    } else if (minPenetration == toTop) {
        pos.y = wall.y - radius;
    } else {
        pos.y = wall.y + wall.h + radius;
    }
}

void resolveAgainstWalls(Vec2 &pos, double radius, const std::vector<WallRect> &walls)
{
    for (int pass = 0; pass < kCollisionPasses; ++pass) {
        for (const WallRect &wall : walls) {
            pushOutOfWall(pos, radius, wall);
        }
    }
}

} // namespace

void Tank::applyMovement(float dt, const PlayerInput &input, const GameConfig &cfg,
                         const std::vector<WallRect> &walls, float moveSpeedMult,
                         float turnSpeedMult)
{
    const double step = dt > 0.0f ? static_cast<double>(dt) : 0.0;
    fireCooldownSec = std::max(0.0, fireCooldownSec - step);
    if (step <= 0.0) {
        return;
    }

    const double moveMult = moveSpeedMult > 0.0f ? static_cast<double>(moveSpeedMult) : 1.0;
    const double turnMult = turnSpeedMult > 0.0f ? static_cast<double>(turnSpeedMult) : 1.0;
    const double turnInput = std::clamp(static_cast<double>(input.moveX), -1.0, 1.0);
    const double driveInput = std::clamp(static_cast<double>(input.moveY), -1.0, 1.0);

    // Y-down coordinates: increasing the angle turns clockwise (right).
    angle += turnInput * cfg.tankTurnRate * turnMult * step;

    const Vec2 forward{std::cos(angle), std::sin(angle)};
    pos += forward * (cfg.tankSpeed * moveMult * driveInput * step);

    resolveAgainstWalls(pos, cfg.tankRadius, walls);
}

void Tank::applyDisplacement(const Vec2 &delta, float radius,
                             const std::vector<WallRect> &walls,
                             double worldW, double worldH)
{
    const double r = radius > 0.0f ? static_cast<double>(radius) : GameConfig{}.tankRadius;
    constexpr int kSubsteps = 4;
    const Vec2 step = delta / static_cast<double>(kSubsteps);
    for (int i = 0; i < kSubsteps; ++i) {
        pos += step;
        if (worldW > 0.0) {
            const double maxX = std::max(r, worldW - r);
            pos.x = std::clamp(pos.x, r, maxX);
        }
        if (worldH > 0.0) {
            const double maxY = std::max(r, worldH - r);
            pos.y = std::clamp(pos.y, r, maxY);
        }
        resolveAgainstWalls(pos, r, walls);
    }
}

void Tank::resolveTankOverlap(Tank &a, Tank &b, float radius, const std::vector<WallRect> &walls)
{
    const double r = radius > 0.0f ? static_cast<double>(radius) : GameConfig{}.tankRadius;
    const Vec2 delta = b.pos - a.pos;
    const double dist = length(delta);
    const double minDist = 2.0 * r;

    if (dist < minDist) {
        Vec2 normal{1.0, 0.0};
        if (dist > 1e-9) {
            normal = delta / dist;
        }
        const double overlap = minDist - dist;
        a.pos -= normal * (overlap * 0.5);
        b.pos += normal * (overlap * 0.5);
    }

    resolveAgainstWalls(a.pos, r, walls);
    resolveAgainstWalls(b.pos, r, walls);
}

} // namespace tank::core
