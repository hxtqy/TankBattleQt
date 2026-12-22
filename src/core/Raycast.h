#pragma once

#include "core/Vec2.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace tank::core {

// Shared by the bot and laser. Direction must be normalized.
struct RayHit {
    bool hit = false;
    double t = 0.0;
    Vec2 normal;
};

inline bool rayRect(const Vec2 &origin, const Vec2 &dir, const WallRect &rect,
             double maxDistance, RayHit &hit)
{
    double tMin = 0.0;
    double tMax = maxDistance;
    Vec2 enterNormal;
    if (std::fabs(dir.x) < 1e-12) {
        if (origin.x < rect.x || origin.x > rect.x + rect.w) {
            return false;
        }
    } else {
        double t1 = (rect.x - origin.x) / dir.x;
        double t2 = (rect.x + rect.w - origin.x) / dir.x;
        if (t1 > t2) {
            std::swap(t1, t2);
        }
        if (t1 > tMin) {
            tMin = t1;
            enterNormal = Vec2{dir.x > 0.0 ? -1.0 : 1.0, 0.0};
        }
        tMax = std::min(tMax, t2);
        if (tMin > tMax) {
            return false;
        }
    }
    if (std::fabs(dir.y) < 1e-12) {
        if (origin.y < rect.y || origin.y > rect.y + rect.h) {
            return false;
        }
    } else {
        double t1 = (rect.y - origin.y) / dir.y;
        double t2 = (rect.y + rect.h - origin.y) / dir.y;
        if (t1 > t2) {
            std::swap(t1, t2);
        }
        if (t1 > 0 && std::fabs(t1 - tMin) < 1e-8) {
            enterNormal.y = dir.y > 0 ? -1 : 1;
        } else if (t1 > tMin) {
            tMin = t1;
            enterNormal = Vec2{0.0, dir.y > 0.0 ? -1.0 : 1.0};
        }
        tMax = std::min(tMax, t2);
        if (tMin > tMax) {
            return false;
        }
    }
    if (tMin <= 1e-7 || tMin > maxDistance) {
        return false;
    }
    hit.hit = true;
    hit.t = tMin;
    hit.normal = enterNormal;
    return true;
}

inline RayHit raycastWalls(const Vec2 &origin, const Vec2 &dir, double maxDistance,
                    const std::vector<WallRect> &walls, double worldWidth,
                    double worldHeight)
{
    RayHit best;
    best.t = maxDistance;
    for (const WallRect &wall : walls) {
        RayHit candidate;
        if (!rayRect(origin, dir, wall, best.t, candidate)) continue;
        if (best.hit && std::fabs(candidate.t - best.t) < 1e-8) {
            // A joint between perpendicular faces reflects both axes.
            if (candidate.normal.x) best.normal.x = candidate.normal.x;
            if (candidate.normal.y) best.normal.y = candidate.normal.y;
        } else if (!best.hit || candidate.t < best.t) {
            best = candidate;
        }
    }
    auto considerBound = [&best](double t, const Vec2 &normal) {
        if (t > 1e-7 && t < best.t) {
            best.hit = true;
            best.t = t;
            best.normal = normal;
        }
    };
    if (dir.x > 1e-12) {
        considerBound((worldWidth - origin.x) / dir.x, Vec2{-1.0, 0.0});
    } else if (dir.x < -1e-12) {
        considerBound((0.0 - origin.x) / dir.x, Vec2{1.0, 0.0});
    }
    if (dir.y > 1e-12) {
        considerBound((worldHeight - origin.y) / dir.y, Vec2{0.0, -1.0});
    } else if (dir.y < -1e-12) {
        considerBound((0.0 - origin.y) / dir.y, Vec2{0.0, 1.0});
    }
    if (best.normal.x && best.normal.y) best.normal = dir * -1.;
    return best;
}

} // namespace tank::core
