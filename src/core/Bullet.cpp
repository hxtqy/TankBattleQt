#include "core/Bullet.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace tank::core {
namespace {

// Slab test of segment [a, b] against an unexpanded wall rect. When the
// segment intersects, hitPosOut receives the first intersection point.
bool segmentIntersectsRect(const Vec2 &a, const Vec2 &b, const WallRect &rect,
                           Vec2 *hitPosOut)
{
    const double dx = b.x - a.x;
    const double dy = b.y - a.y;
    double tMin = 0.0;
    double tMax = 1.0;

    auto clip = [&tMin, &tMax](double origin, double delta, double lo,
                               double hi) -> bool {
        if (std::fabs(delta) < 1e-12) {
            return origin >= lo && origin <= hi;
        }
        double t1 = (lo - origin) / delta;
        double t2 = (hi - origin) / delta;
        if (t1 > t2) {
            std::swap(t1, t2);
        }
        tMin = std::max(tMin, t1);
        tMax = std::min(tMax, t2);
        return tMin <= tMax;
    };

    if (!clip(a.x, dx, rect.x, rect.x + rect.w)) {
        return false;
    }
    if (!clip(a.y, dy, rect.y, rect.y + rect.h)) {
        return false;
    }
    if (tMin > tMax) {
        return false;
    }
    if (hitPosOut != nullptr) {
        *hitPosOut = a + Vec2{dx, dy} * tMin;
    }
    return true;
}

// True circle-vs-AABB test against an unexpanded wall rect (rounded corners).
// When colliding, outNormal points from the rect toward the circle center and
// outPenetration is how far the circle must move along outNormal to clear it.
bool circleVsRect(const Vec2 &center, double radius, const WallRect &rect,
                  Vec2 &outNormal, double &outPenetration)
{
    const double closestX = std::clamp(center.x, rect.x, rect.x + rect.w);
    const double closestY = std::clamp(center.y, rect.y, rect.y + rect.h);
    const double dx = center.x - closestX;
    const double dy = center.y - closestY;
    const double distSq = dx * dx + dy * dy;
    const double radiusSq = radius * radius;

    if (distSq > 0.0) {
        if (distSq >= radiusSq) {
            return false;
        }
        const double dist = std::sqrt(distSq);
        outNormal = Vec2{dx / dist, dy / dist};
        outPenetration = radius - dist;
        return true;
    }

    // Center is on or inside the rect: push out along the minimum penetration
    // axis so the contact normal is never zero/NaN.
    const double toLeft = center.x - rect.x;
    const double toRight = (rect.x + rect.w) - center.x;
    const double toTop = center.y - rect.y;
    const double toBottom = (rect.y + rect.h) - center.y;
    const double minPenetration = std::min(std::min(toLeft, toRight),
                                           std::min(toTop, toBottom));
    if (minPenetration == toLeft) {
        outNormal = {-1.0, 0.0};
        outPenetration = radius + toLeft;
    } else if (minPenetration == toRight) {
        outNormal = {1.0, 0.0};
        outPenetration = radius + toRight;
    } else if (minPenetration == toTop) {
        outNormal = {0.0, -1.0};
        outPenetration = radius + toTop;
    } else {
        outNormal = {0.0, 1.0};
        outPenetration = radius + toBottom;
    }
    return true;
}

bool circleBlocked(const Vec2 &center, double radius,
                   const std::vector<WallRect> &walls)
{
    Vec2 normal;
    double penetration = 0.0;
    for (const WallRect &wall : walls) {
        if (circleVsRect(center, radius, wall, normal, penetration)) {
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
    const double bulletRadius = std::max(0.0, cfg.bulletRadius);
    const double barrelLength = std::max(0.0, cfg.tankBarrelLength);
    const double maxStep = std::max(1e-6, bulletRadius * 0.5);
    const int steps = std::max(1, static_cast<int>(std::ceil(barrelLength / maxStep)));
    const double stepLength = barrelLength / static_cast<double>(steps);

    Vec2 lastClear = tank.pos;
    for (int i = 1; i <= steps; ++i) {
        const Vec2 point = tank.pos + direction * (stepLength * static_cast<double>(i));
        if (circleBlocked(point, bulletRadius, walls)) {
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
    const double barrelLength = std::max(0.0, cfg.tankBarrelLength);
    const Vec2 start = tank.pos;
    const Vec2 end = tank.pos + direction * barrelLength;

    bool blocked = false;
    Vec2 bestHit = end;
    double bestDistanceSq = 0.0;
    for (const WallRect &wall : walls) {
        Vec2 hit;
        if (!segmentIntersectsRect(start, end, wall, &hit)) {
            continue;
        }
        const double distSq = lengthSquared(hit - start);
        if (!blocked || distSq < bestDistanceSq) {
            blocked = true;
            bestHit = hit;
            bestDistanceSq = distSq;
        }
    }
    if (blocked && hitPosOut != nullptr) {
        *hitPosOut = bestHit;
    }
    return blocked;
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
        pos += vel * subDt;

        bool reflected = false;
        for (const WallRect &wall : walls) {
            Vec2 normal;
            double penetration = 0.0;
            if (!circleVsRect(pos, radius, wall, normal, penetration)) {
                continue;
            }
            // Push out along the true circle-vs-rect contact normal, then
            // reflect only when actually moving into the wall. A corner graze
            // that is already moving away is pushed out without bouncing back.
            pos += normal * (penetration + 1e-7);
            const double vn = dot(vel, normal);
            if (vn < 0.0) {
                vel = vel - normal * (2.0 * vn);
                reflected = true;
            }
        }

        if (reflected) {
            lastBouncePos = pos;
            lastBounceAge = age;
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
