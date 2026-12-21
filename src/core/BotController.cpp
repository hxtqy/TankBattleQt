#include "core/BotController.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <queue>
#include <vector>

namespace tank::core {
namespace {

constexpr double kReplanIntervalSeconds = 0.25;
constexpr double kWaypointReachDistance = 18.0;
constexpr double kTurnDeadband = 0.12;
constexpr double kForwardAngleLimit = 0.85;
constexpr double kFireAimTolerance = 0.18;
constexpr double kTraceStep = 4.0;
constexpr double kAheadExtraDistance = 20.0;
constexpr double kStuckSampleIntervalSeconds = 0.5;
constexpr double kStuckMinMoveDistance = 2.0;
constexpr double kUnstuckDurationSeconds = 0.35;
constexpr int kBankAngleCount = 36;
constexpr double kBankAimRefreshSeconds = 0.12;
constexpr double kBankFireTolerance = 0.08;
constexpr double kBankLookaheadDistance = 4096.0;
constexpr double kDodgeLookaheadSeconds = 0.45;
constexpr double kDodgeMarginPixels = 10.0;
constexpr double kDodgeDriveProjection = 0.45;
constexpr double kDodgeHoldSeconds = 0.2;
constexpr double kDodgeClearanceProbe = 48.0;
constexpr double kDodgeMoveProbe = 24.0;

double wrapAngle(double angle)
{
    return std::atan2(std::sin(angle), std::cos(angle));
}

double angleTo(const Vec2 &from, const Vec2 &to)
{
    return std::atan2(to.y - from.y, to.x - from.x);
}

bool pointInExpandedWall(const Vec2 &point, const WallRect &wall, double radius)
{
    return point.x > wall.x - radius && point.x < wall.x + wall.w + radius &&
           point.y > wall.y - radius && point.y < wall.y + wall.h + radius;
}

bool pointBlocked(const Vec2 &point, double radius, const std::vector<WallRect> &walls)
{
    for (const WallRect &wall : walls) {
        if (pointInExpandedWall(point, wall, radius)) {
            return true;
        }
    }
    return false;
}

bool segmentClear(const Vec2 &from, const Vec2 &to, double radius,
                  const std::vector<WallRect> &walls)
{
    const Vec2 delta = to - from;
    const double distance = length(delta);
    const int steps = std::max(1, static_cast<int>(std::ceil(distance / kTraceStep)));
    for (int i = 0; i <= steps; ++i) {
        const double t = static_cast<double>(i) / static_cast<double>(steps);
        const Vec2 point = from + delta * t;
        if (pointBlocked(point, radius, walls)) {
            return false;
        }
    }
    return true;
}

struct OpenNode {
    int cell = 0;
    int f = 0;
};

struct OpenNodeGreater {
    bool operator()(const OpenNode &lhs, const OpenNode &rhs) const
    {
        return lhs.f > rhs.f;
    }
};

struct RayHit {
    bool hit = false;
    double t = 0.0;
    Vec2 normal;
};

double distanceSqPointSegment(const Vec2 &point, const Vec2 &a, const Vec2 &b)
{
    const Vec2 ab = b - a;
    const double lenSq = lengthSquared(ab);
    if (lenSq <= 1e-12) {
        return lengthSquared(point - a);
    }
    const double t = std::clamp(dot(point - a, ab) / lenSq, 0.0, 1.0);
    return lengthSquared(point - (a + ab * t));
}

bool rayRect(const Vec2 &origin, const Vec2 &dir, const WallRect &rect,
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
        if (t1 > tMin) {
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

RayHit raycastWalls(const Vec2 &origin, const Vec2 &dir, double maxDistance,
                    const std::vector<WallRect> &walls, double worldWidth,
                    double worldHeight)
{
    RayHit best;
    best.t = maxDistance;
    for (const WallRect &wall : walls) {
        RayHit candidate;
        if (rayRect(origin, dir, wall, best.t, candidate)
            && (!best.hit || candidate.t < best.t)) {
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
    return best;
}

bool angleHasSafeMuzzle(const Tank &self, double angle, const GameConfig &cfg,
                        const std::vector<WallRect> &walls)
{
    Tank aimed = self;
    aimed.angle = angle;
    if (Bullet::isMuzzleBlocked(aimed, cfg, walls, nullptr)) {
        return false;
    }
    const double requiredClearance =
        cfg.tankBarrelLength + cfg.bulletRadius + 6.0;
    const double aheadDistance =
        std::max(cfg.tankBarrelLength + kAheadExtraDistance, requiredClearance);
    const Vec2 dir{std::cos(angle), std::sin(angle)};
    const Vec2 ahead = self.pos + dir * aheadDistance;
    return segmentClear(self.pos, ahead, cfg.bulletRadius, walls);
}

bool evaluateBankAngle(const Tank &self, const Tank &target, const Maze &maze,
                       const GameConfig &cfg, double angle, double &missOut,
                       double &lengthOut)
{
    const std::vector<WallRect> &walls = maze.walls();
    const double worldWidth = maze.worldWidth();
    const double worldHeight = maze.worldHeight();
    const double selfSafety = cfg.tankRadius + cfg.bulletRadius + 4.0;
    const double selfSafetySq = selfSafety * selfSafety;

    if (!angleHasSafeMuzzle(self, angle, cfg, walls)) {
        return false;
    }
    Tank aimed = self;
    aimed.angle = angle;
    const Vec2 muzzle = Bullet::computeMuzzleSpawn(aimed, cfg, walls);
    const Vec2 dir{std::cos(angle), std::sin(angle)};
    const RayHit first = raycastWalls(muzzle, dir, kBankLookaheadDistance,
                                      walls, worldWidth, worldHeight);
    if (!first.hit) {
        return false;
    }
    const Vec2 hitPoint = muzzle + dir * first.t;
    if (distanceSqPointSegment(self.pos, muzzle, hitPoint)
        < selfSafetySq - 1e-6) {
        return false;
    }

    const double vn = dot(dir, first.normal);
    Vec2 reflected = dir - first.normal * (2.0 * vn);
    const double reflectedLength = length(reflected);
    if (reflectedLength <= 1e-9) {
        return false;
    }
    reflected = reflected / reflectedLength;
    const Vec2 secondOrigin = hitPoint + first.normal * 1e-4;

    const Vec2 toTarget = target.pos - secondOrigin;
    const double projection = dot(toTarget, reflected);
    if (projection <= 1e-6) {
        return false;
    }
    const Vec2 closest = secondOrigin + reflected * projection;
    const double miss = length(target.pos - closest);

    const RayHit second = raycastWalls(secondOrigin, reflected, projection,
                                       walls, worldWidth, worldHeight);
    if (second.hit && second.t < projection - 1e-4) {
        return false;
    }
    if (distanceSqPointSegment(self.pos, secondOrigin, closest)
        < selfSafetySq - 1e-6) {
        return false;
    }

    missOut = miss;
    lengthOut = first.t + projection;
    return true;
}

bool findBankAimAngle(const Tank &self, const Tank &target, const Maze &maze,
                      const GameConfig &cfg, double &angleOut)
{
    constexpr double kTwoPi = 6.28318530717958647692;
    const double coarseStep = kTwoPi / static_cast<double>(kBankAngleCount);

    bool found = false;
    double bestMiss = 0.0;
    double bestLength = 0.0;
    double bestAngle = 0.0;
    for (int i = 0; i < kBankAngleCount; ++i) {
        const double angle = static_cast<double>(i) * coarseStep;
        double miss = 0.0;
        double length = 0.0;
        if (!evaluateBankAngle(self, target, maze, cfg, angle, miss, length)) {
            continue;
        }
        if (!found || miss < bestMiss - 1e-6
            || (std::fabs(miss - bestMiss) <= 1e-6 && length < bestLength)) {
            found = true;
            bestMiss = miss;
            bestLength = length;
            bestAngle = angle;
        }
    }
    if (!found) {
        return false;
    }

    double refinedAngle = bestAngle;
    double refinedMiss = bestMiss;
    double refinedLength = bestLength;
    for (int j = 0; j <= 8; ++j) {
        const double offset =
            (static_cast<double>(j) / 8.0 - 0.5) * coarseStep;
        const double angle = bestAngle + offset;
        double miss = 0.0;
        double length = 0.0;
        if (!evaluateBankAngle(self, target, maze, cfg, angle, miss, length)) {
            continue;
        }
        if (miss < refinedMiss - 1e-6
            || (std::fabs(miss - refinedMiss) <= 1e-6
                && length < refinedLength)) {
            refinedMiss = miss;
            refinedLength = length;
            refinedAngle = angle;
        }
    }
    if (!found || refinedMiss > cfg.tankRadius * 0.9) {
        return false;
    }
    angleOut = refinedAngle;
    return true;
}

double directionalClearance(const Vec2 &pos, const Vec2 &dir, double radius,
                            const std::vector<WallRect> &walls,
                            double worldWidth, double worldHeight, double maxDistance)
{
    const double dirLength = length(dir);
    if (dirLength <= 1e-9) {
        return 0.0;
    }
    const Vec2 unit = dir / dirLength;
    double clear = maxDistance;
    for (double d = 4.0; d <= maxDistance + 1e-9; d += 4.0) {
        const Vec2 point = pos + unit * d;
        if (point.x < radius || point.x > worldWidth - radius
            || point.y < radius || point.y > worldHeight - radius
            || pointBlocked(point, radius, walls)) {
            clear = d - 4.0;
            break;
        }
    }
    return std::max(0.0, clear);
}

bool findIncomingThreat(const Tank &self, const std::vector<Bullet> &bullets,
                        const GameConfig &cfg, const Maze &maze, int previousSide,
                        int &sideOut, Vec2 &dirOut)
{
    const double hitMargin =
        cfg.tankRadius + cfg.bulletRadius + kDodgeMarginPixels;
    bool found = false;
    double bestMiss = hitMargin;
    double bestTime = 0.0;
    Vec2 bestVel;
    for (const Bullet &bullet : bullets) {
        if (!bullet.alive) {
            continue;
        }
        const double speedSq = lengthSquared(bullet.vel);
        if (speedSq <= 1e-9) {
            continue;
        }
        const Vec2 toBot = self.pos - bullet.pos;
        const double approach = dot(toBot, bullet.vel) / speedSq;
        if (approach <= 0.0) {
            continue;
        }
        const double time = std::min(approach, kDodgeLookaheadSeconds);
        const Vec2 bulletAt = bullet.pos + bullet.vel * time;
        const double miss = length(self.pos - bulletAt);
        if (miss >= hitMargin) {
            continue;
        }
        if (!found || miss < bestMiss - 1e-6
            || (std::fabs(miss - bestMiss) <= 1e-6 && time < bestTime)) {
            found = true;
            bestMiss = miss;
            bestTime = time;
            bestVel = bullet.vel;
        }
    }
    if (!found) {
        return false;
    }

    const double speed = std::sqrt(lengthSquared(bestVel));
    const Vec2 perpendicular{-bestVel.y / speed, bestVel.x / speed};
    const double clearPos = directionalClearance(
        self.pos, perpendicular, cfg.tankRadius, maze.walls(),
        maze.worldWidth(), maze.worldHeight(), kDodgeClearanceProbe);
    const double clearNeg = directionalClearance(
        self.pos, Vec2{-perpendicular.x, -perpendicular.y}, cfg.tankRadius,
        maze.walls(), maze.worldWidth(), maze.worldHeight(), kDodgeClearanceProbe);
    int side = 1;
    if (clearNeg > clearPos) {
        side = -1;
    }
    if (previousSide != 0) {
        const double clearPrev = previousSide > 0 ? clearPos : clearNeg;
        const double clearBest = std::max(clearPos, clearNeg);
        if (clearPrev > 0.0 && clearPrev + 4.0 >= clearBest) {
            side = previousSide;
        }
    }
    sideOut = side;
    dirOut = side > 0 ? perpendicular
                      : Vec2{-perpendicular.x, -perpendicular.y};
    return true;
}

} // namespace

std::vector<Vec2> BotController::findPath(const Maze &maze, const Vec2 &start, const Vec2 &goal)
{
    const int cols = maze.cols();
    const int rows = maze.rows();
    const int cellCount = cols * rows;
    if (cellCount <= 0) {
        return {};
    }

    const int startCell = maze.posToCell(start);
    const int goalCell = maze.posToCell(goal);
    if (startCell < 0 || startCell >= cellCount || goalCell < 0 || goalCell >= cellCount) {
        return {};
    }
    if (startCell == goalCell) {
        return {maze.cellCenter(startCell)};
    }

    auto heuristic = [cols](int cell, int goal) {
        const int cellCol = cell % cols;
        const int cellRow = cell / cols;
        const int goalCol = goal % cols;
        const int goalRow = goal / cols;
        return std::abs(cellCol - goalCol) + std::abs(cellRow - goalRow);
    };

    std::vector<int> gScore(static_cast<std::size_t>(cellCount),
                            std::numeric_limits<int>::max());
    std::vector<int> cameFrom(static_cast<std::size_t>(cellCount), -1);
    std::vector<char> closed(static_cast<std::size_t>(cellCount), 0);
    std::priority_queue<OpenNode, std::vector<OpenNode>, OpenNodeGreater> open;

    gScore[static_cast<std::size_t>(startCell)] = 0;
    open.push({startCell, heuristic(startCell, goalCell)});

    const int dRow[4] = {-1, 0, 1, 0};
    const int dCol[4] = {0, 1, 0, -1};

    while (!open.empty()) {
        const OpenNode current = open.top();
        open.pop();
        if (closed[static_cast<std::size_t>(current.cell)]) {
            continue;
        }
        closed[static_cast<std::size_t>(current.cell)] = 1;
        if (current.cell == goalCell) {
            break;
        }

        const int col = current.cell % cols;
        const int row = current.cell / cols;
        for (int dir = 0; dir < 4; ++dir) {
            const int nextCol = col + dCol[dir];
            const int nextRow = row + dRow[dir];
            if (nextCol < 0 || nextCol >= cols || nextRow < 0 || nextRow >= rows) {
                continue;
            }
            const int neighbor = nextRow * cols + nextCol;
            if (!maze.canMoveBetween(current.cell, neighbor)) {
                continue;
            }
            if (closed[static_cast<std::size_t>(neighbor)]) {
                continue;
            }

            const int tentativeG = gScore[static_cast<std::size_t>(current.cell)] + 1;
            if (tentativeG < gScore[static_cast<std::size_t>(neighbor)]) {
                gScore[static_cast<std::size_t>(neighbor)] = tentativeG;
                cameFrom[static_cast<std::size_t>(neighbor)] = current.cell;
                open.push({neighbor, tentativeG + heuristic(neighbor, goalCell)});
            }
        }
    }

    if (cameFrom[static_cast<std::size_t>(goalCell)] == -1) {
        return {};
    }

    std::vector<int> cells;
    for (int cell = goalCell; cell != -1;
         cell = cameFrom[static_cast<std::size_t>(cell)]) {
        cells.push_back(cell);
    }
    std::reverse(cells.begin(), cells.end());

    std::vector<Vec2> path;
    path.reserve(cells.size());
    for (int cell : cells) {
        path.push_back(maze.cellCenter(cell));
    }
    return path;
}

PlayerInput BotController::computeInput(float dt, const Tank &self, const Tank &target,
                                        const Maze &maze, const GameConfig &cfg,
                                        const std::vector<Bullet> &bullets)
{
    PlayerInput input;
    input.moveX = 0.0;
    input.moveY = 0.0;
    input.fire = false;

    const double step = dt > 0.0f ? static_cast<double>(dt) : 0.0;
    const std::vector<WallRect> &walls = maze.walls();

    int chosenSide = 0;
    Vec2 dodgeDir;
    if (findIncomingThreat(self, bullets, cfg, maze, dodgeSide_, chosenSide,
                           dodgeDir)) {
        dodgeSide_ = chosenSide;
        dodgeHoldTimer_ = kDodgeHoldSeconds;
        const Vec2 forward{std::cos(self.angle), std::sin(self.angle)};
        const double along = dot(forward, dodgeDir);
        if (std::fabs(along) >= kDodgeDriveProjection) {
            const double drive = along > 0.0 ? 1.0 : -1.0;
            const double moveClear = directionalClearance(
                self.pos, forward * drive, cfg.tankRadius, walls,
                maze.worldWidth(), maze.worldHeight(), kDodgeMoveProbe);
            if (moveClear > 0.0) {
                input.moveY = drive;
            } else {
                const double escape = std::atan2(dodgeDir.y, dodgeDir.x);
                const double diff = wrapAngle(escape - self.angle);
                if (diff > 0.02) {
                    input.moveX = 1.0;
                } else if (diff < -0.02) {
                    input.moveX = -1.0;
                }
                if (directionalClearance(self.pos, forward, cfg.tankRadius, walls,
                                         maze.worldWidth(), maze.worldHeight(),
                                         kDodgeMoveProbe) > 0.0) {
                    input.moveY = 1.0;
                } else if (directionalClearance(self.pos, Vec2{-forward.x, -forward.y},
                                                cfg.tankRadius, walls,
                                                maze.worldWidth(), maze.worldHeight(),
                                                kDodgeMoveProbe) > 0.0) {
                    input.moveY = -1.0;
                }
            }
        } else {
            const double escape = std::atan2(dodgeDir.y, dodgeDir.x);
            const double diff = wrapAngle(escape - self.angle);
            if (diff > 0.02) {
                input.moveX = 1.0;
            } else if (diff < -0.02) {
                input.moveX = -1.0;
            }
            if (directionalClearance(self.pos, forward, cfg.tankRadius, walls,
                                     maze.worldWidth(), maze.worldHeight(),
                                     kDodgeMoveProbe) > 0.0) {
                input.moveY = 1.0;
            } else if (directionalClearance(self.pos, Vec2{-forward.x, -forward.y},
                                            cfg.tankRadius, walls,
                                            maze.worldWidth(), maze.worldHeight(),
                                            kDodgeMoveProbe) > 0.0) {
                input.moveY = -1.0;
            }
        }
        if (input.moveX == 0.0) {
            const double aimError =
                wrapAngle(angleTo(self.pos, target.pos) - self.angle);
            if (segmentClear(self.pos, target.pos, cfg.bulletRadius, walls)
                && angleHasSafeMuzzle(self, self.angle, cfg, walls)
                && std::fabs(aimError) < kFireAimTolerance) {
                input.fire = true;
            }
        }
        return input;
    }
    if (dodgeHoldTimer_ > 0.0) {
        dodgeHoldTimer_ -= step;
        if (dodgeHoldTimer_ <= 0.0) {
            dodgeHoldTimer_ = 0.0;
            dodgeSide_ = 0;
        }
    }

    if (unstuckTimer_ > 0.0) {
        unstuckTimer_ -= step;
        input.moveX = unstuckTurn_;
        input.moveY = -1.0;
        if (unstuckTimer_ <= 0.0) {
            unstuckTimer_ = 0.0;
            stuckSampleTimer_ = 0.0;
            stuckAnchor_ = self.pos;
        }
        return input;
    }

    const int selfCell = maze.posToCell(self.pos);
    const int targetCell = maze.posToCell(target.pos);
    replanTimer_ += step;
    const bool cellsChanged = selfCell != lastSelfCell_ || targetCell != lastTargetCell_;
    if (lastSelfCell_ < 0 || cellsChanged || replanTimer_ >= kReplanIntervalSeconds) {
        path_ = findPath(maze, self.pos, target.pos);
        if (!path_.empty()) {
            // Already in the start cell; head for the next cell center.
            path_.erase(path_.begin());
        }
        pathIndex_ = 0;
        lastSelfCell_ = selfCell;
        lastTargetCell_ = targetCell;
        replanTimer_ = 0.0;
    }

    while (pathIndex_ < path_.size()
           && length(path_[pathIndex_] - self.pos) <= kWaypointReachDistance) {
        ++pathIndex_;
    }

    const bool lineOfSight = segmentClear(self.pos, target.pos, cfg.bulletRadius, walls);
    const double directAimError =
        wrapAngle(angleTo(self.pos, target.pos) - self.angle);
    const bool misaligned = std::fabs(directAimError) >= kFireAimTolerance;
    bool bankAiming = false;
    if (!lineOfSight || misaligned) {
        bankAimTimer_ -= step;
        if (!bankAimValid_ || bankAimTimer_ <= 0.0) {
            bankAimValid_ = findBankAimAngle(self, target, maze, cfg, bankAimAngle_);
            bankAimTimer_ = kBankAimRefreshSeconds;
        }
        bankAiming = !lineOfSight && bankAimValid_;
    } else {
        bankAimValid_ = false;
        bankAimTimer_ = 0.0;
    }

    const bool hasWaypoint = pathIndex_ < path_.size();
    const Vec2 movementGoal = hasWaypoint ? path_[pathIndex_] : target.pos;
    const double desired =
        bankAiming ? bankAimAngle_ : angleTo(self.pos, movementGoal);
    const double diff = wrapAngle(desired - self.angle);
    const double turnDeadband = bankAiming ? 0.02 : kTurnDeadband;

    if (diff < -turnDeadband) {
        input.moveX = -1.0; // turnLeft
    } else if (diff > turnDeadband) {
        input.moveX = 1.0; // turnRight
    }

    const double targetDistance = length(target.pos - self.pos);
    const bool wantsMove = !bankAiming && std::fabs(diff) < kForwardAngleLimit
                           && (hasWaypoint || targetDistance > cfg.tankRadius * 2.0);
    if (wantsMove) {
        input.moveY = 1.0;
    }

    if (lineOfSight) {
        const double aimError = wrapAngle(angleTo(self.pos, target.pos) - self.angle);
        if (angleHasSafeMuzzle(self, self.angle, cfg, walls)
            && std::fabs(aimError) < kFireAimTolerance) {
            input.fire = true;
        }
    } else if (bankAiming) {
        const double bankDiff = wrapAngle(bankAimAngle_ - self.angle);
        if (std::fabs(bankDiff) < kBankFireTolerance
            && angleHasSafeMuzzle(self, self.angle, cfg, walls)) {
            input.fire = true;
        }
    }

    if (wantsMove) {
        if (stuckSampleTimer_ <= 0.0) {
            stuckAnchor_ = self.pos;
            stuckSampleTimer_ = 0.0;
        }
        stuckSampleTimer_ += step;
        if (stuckSampleTimer_ >= kStuckSampleIntervalSeconds) {
            if (length(self.pos - stuckAnchor_) < kStuckMinMoveDistance) {
                unstuckTimer_ = kUnstuckDurationSeconds;
                unstuckTurn_ = diff >= 0.0 ? 1.0 : -1.0;
            }
            stuckAnchor_ = self.pos;
            stuckSampleTimer_ = 0.0;
        }
    } else {
        stuckSampleTimer_ = 0.0;
        stuckAnchor_ = self.pos;
    }

    return input;
}

void BotController::reset()
{
    path_.clear();
    pathIndex_ = 0;
    lastSelfCell_ = -1;
    lastTargetCell_ = -1;
    replanTimer_ = 0.0;
    stuckSampleTimer_ = 0.0;
    unstuckTimer_ = 0.0;
    unstuckTurn_ = 1.0;
    stuckAnchor_ = {};
    bankAimTimer_ = 0.0;
    bankAimAngle_ = 0.0;
    bankAimValid_ = false;
    dodgeSide_ = 0;
    dodgeHoldTimer_ = 0.0;
}

} // namespace tank::core
