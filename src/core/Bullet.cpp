#include "core/Bullet.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace tank::core {
namespace {

bool pointInExpandedWall(const Vec2 &p, const WallRect &wall, double radius)
{
    return p.x > wall.x - radius && p.x < wall.x + wall.w + radius &&
           p.y > wall.y - radius && p.y < wall.y + wall.h + radius;
}

bool pointBlocked(const Vec2 &p, double radius, const std::vector<WallRect> &walls)
{
    for (const WallRect &wall : walls) {
        if (pointInExpandedWall(p, wall, radius)) {
            return true;
        }
    }
    return false;
}

} // namespace

Vec2 Bullet::computeMuzzleSpawn(const Tank &tank, const GameConfig &cfg,
                                const std::vector<WallRect> &walls)
{
    const Vec2 direction{std::cos(tank.angle), std::sin(tank.angle)};
    const double bulletRadius = cfg.bulletRadius;
    const double barrelLength = cfg.tankBarrelLength;
    const double maxStep = std::max(1e-6, bulletRadius * 0.5);
    const int steps = std::max(1, static_cast<int>(std::ceil(barrelLength / maxStep)));
    const double stepLength = barrelLength / static_cast<double>(steps);

    Vec2 lastClear = tank.pos;
    for (int i = 1; i <= steps; ++i) {
        const Vec2 point = tank.pos + direction * (stepLength * static_cast<double>(i));
        if (pointBlocked(point, bulletRadius, walls)) {
            break;
        }
        lastClear = point;
    }
    return lastClear;
}

bool Bullet::isMuzzleBlocked(const Tank &tank, const GameConfig &cfg,
                             const std::vector<WallRect> &walls, Vec2 *hitPosOut)
{
    const Vec2 direction{std::cos(tank.angle), std::sin(tank.angle)};
    const double bulletRadius = std::max(0.0, cfg.bulletRadius);
    const double barrelLength = std::max(0.0, cfg.tankBarrelLength);
    const double maxStep = std::max(1e-6, bulletRadius * 0.5);
    const int steps = std::max(1, static_cast<int>(std::ceil(barrelLength / maxStep)));
    const double stepLength = barrelLength / static_cast<double>(steps);

    Vec2 lastClear = tank.pos;
    for (int i = 1; i <= steps; ++i) {
        const Vec2 point = tank.pos + direction * (stepLength * static_cast<double>(i));
        if (pointBlocked(point, bulletRadius, walls)) {
            if (hitPosOut != nullptr) {
                *hitPosOut = (lastClear + point) * 0.5;
            }
            return true;
        }
        lastClear = point;
    }
    return false;
}

void Bullet::step(float dt, const GameConfig &cfg, const std::vector<WallRect> &walls)
{
    const double stepTime = dt > 0.0f ? static_cast<double>(dt) : 0.0;
    age += stepTime;
    if (age >= cfg.bulletLifetimeSec) {
        alive = false;
        return;
    }
    if (!alive || stepTime <= 0.0) {
        return;
    }

    const double maxSubstep = std::max(1e-6, radius * 0.5);
    const double totalDistance = length(vel) * stepTime;
    const int substeps = std::max(
        1, static_cast<int>(std::ceil(totalDistance / maxSubstep)));
    const double subDt = stepTime / static_cast<double>(substeps);
    const int bounceLimit = maxBounces > 0 ? maxBounces : cfg.bulletMaxBounces;

    for (int i = 0; i < substeps && alive; ++i) {
        bool bounced = false;

        // Test the X move first, keeping Y fixed.
        const Vec2 candidateX{pos.x + vel.x * subDt, pos.y};
        if (pointBlocked(candidateX, radius, walls)) {
            vel.x = -vel.x;
            bounced = true;
        } else {
            pos.x = candidateX.x;
        }

        // Then test the Y move against the updated X position.
        const Vec2 candidateY{pos.x, pos.y + vel.y * subDt};
        if (pointBlocked(candidateY, radius, walls)) {
            vel.y = -vel.y;
            bounced = true;
        } else {
            pos.y = candidateY.y;
        }

        if (bounced) {
            ++bounces;
            if (bounces > bounceLimit) {
                alive = false;
            }
        }
    }
}

bool Bullet::canHitTank(const Tank &tank, const GameConfig &cfg) const
{
    if (!alive || !tank.alive) {
        return false;
    }
    if (tank.id == ownerId && age < cfg.bulletSelfGraceSec) {
        return false;
    }

    const Vec2 delta = tank.pos - pos;
    const double sum = radius + cfg.tankRadius;
    return lengthSquared(delta) <= sum * sum;
}

} // namespace tank::core
