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
                                        const Maze &maze, const GameConfig &cfg)
{
    PlayerInput input;
    input.moveX = 0.0;
    input.moveY = 0.0;
    input.fire = false;

    const double step = dt > 0.0f ? static_cast<double>(dt) : 0.0;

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

    const bool hasWaypoint = pathIndex_ < path_.size();
    const Vec2 movementGoal = hasWaypoint ? path_[pathIndex_] : target.pos;
    const double desired = angleTo(self.pos, movementGoal);
    const double diff = wrapAngle(desired - self.angle);

    if (diff < -kTurnDeadband) {
        input.moveX = -1.0; // turnLeft
    } else if (diff > kTurnDeadband) {
        input.moveX = 1.0; // turnRight
    }

    const double targetDistance = length(target.pos - self.pos);
    const bool wantsMove = std::fabs(diff) < kForwardAngleLimit
                           && (hasWaypoint || targetDistance > cfg.tankRadius * 2.0);
    if (wantsMove) {
        input.moveY = 1.0;
    }

    const double aimError = wrapAngle(angleTo(self.pos, target.pos) - self.angle);
    const bool lineOfSight = segmentClear(self.pos, target.pos, cfg.bulletRadius, maze.walls());
    const double requiredClearance = cfg.tankBarrelLength + cfg.bulletRadius + 6.0;
    const double aheadDistance =
        std::max(cfg.tankBarrelLength + kAheadExtraDistance, requiredClearance);
    const Vec2 ahead = self.pos
        + Vec2{std::cos(self.angle), std::sin(self.angle)} * aheadDistance;
    const bool muzzleClear = segmentClear(self.pos, ahead, cfg.bulletRadius, maze.walls());
    if (lineOfSight && muzzleClear && std::fabs(aimError) < kFireAimTolerance) {
        input.fire = true;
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
}

} // namespace tank::core
