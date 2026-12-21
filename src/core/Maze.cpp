#include "core/Maze.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <random>
#include <utility>
#include <vector>

namespace tank::core {
namespace {

constexpr std::uint8_t kNorth = 1u << 0;
constexpr std::uint8_t kEast = 1u << 1;
constexpr std::uint8_t kSouth = 1u << 2;
constexpr std::uint8_t kWest = 1u << 3;
constexpr std::uint8_t kAllWalls = kNorth | kEast | kSouth | kWest;

constexpr int kMinSpawnCellDistance = 4;

struct InteriorEdge {
    int firstCell = 0;
    int secondCell = 0;
    std::uint8_t firstWall = 0;
    std::uint8_t secondWall = 0;
};

} // namespace

Maze::Maze(std::uint32_t seed, int cols, int rows, double cellSize,
           double wallThickness, double loopRatio)
    : cols_(std::max(1, cols)),
      rows_(std::max(1, rows)),
      cellSize_(cellSize > 0.0 ? cellSize : MazeCellSize),
      wallThickness_(wallThickness > 0.0 ? wallThickness : MazeWallThickness),
      loopRatio_(std::clamp(loopRatio, 0.0, 1.0)),
      seed_(seed)
{
    generate();
}

void Maze::generate()
{
    const int cellCount = cols_ * rows_;
    cellWalls_.assign(static_cast<std::size_t>(cellCount), kAllWalls);
    std::mt19937 rng(seed_);

    // Randomized DFS spanning tree.
    const int dx[4] = {0, 1, 0, -1};
    const int dy[4] = {-1, 0, 1, 0};
    const std::uint8_t wallBit[4] = {kNorth, kEast, kSouth, kWest};
    const std::uint8_t oppositeBit[4] = {kSouth, kWest, kNorth, kEast};

    std::vector<char> visited(static_cast<std::size_t>(cellCount), 0);
    std::vector<int> stack;
    stack.reserve(static_cast<std::size_t>(cellCount));

    const int start = cellCount > 1 ? static_cast<int>(rng() % static_cast<std::uint32_t>(cellCount)) : 0;
    visited[static_cast<std::size_t>(start)] = 1;
    stack.push_back(start);

    std::array<int, 4> order{0, 1, 2, 3};
    while (!stack.empty()) {
        const int cell = stack.back();
        const int col = cell % cols_;
        const int row = cell / cols_;

        std::shuffle(order.begin(), order.end(), rng);
        bool advanced = false;
        for (const int direction : order) {
            const int nextCol = col + dx[direction];
            const int nextRow = row + dy[direction];
            if (nextCol < 0 || nextCol >= cols_ || nextRow < 0 || nextRow >= rows_) {
                continue;
            }
            const int nextCell = nextRow * cols_ + nextCol;
            if (visited[static_cast<std::size_t>(nextCell)]) {
                continue;
            }
            cellWalls_[static_cast<std::size_t>(cell)] &= static_cast<std::uint8_t>(~wallBit[direction]);
            cellWalls_[static_cast<std::size_t>(nextCell)] &= static_cast<std::uint8_t>(~oppositeBit[direction]);
            visited[static_cast<std::size_t>(nextCell)] = 1;
            stack.push_back(nextCell);
            advanced = true;
            break;
        }
        if (!advanced) {
            stack.pop_back();
        }
    }

    // Remove roughly loopRatio of the interior walls to create loops.
    std::vector<InteriorEdge> interiorEdges;
    interiorEdges.reserve(static_cast<std::size_t>(cols_ * (rows_ - 1) + rows_ * (cols_ - 1)));
    for (int row = 0; row < rows_; ++row) {
        for (int col = 0; col < cols_; ++col) {
            const int cell = row * cols_ + col;
            if (col + 1 < cols_) {
                interiorEdges.push_back({cell, cell + 1, kEast, kWest});
            }
            if (row + 1 < rows_) {
                interiorEdges.push_back({cell, cell + cols_, kSouth, kNorth});
            }
        }
    }

    std::shuffle(interiorEdges.begin(), interiorEdges.end(), rng);
    const std::size_t targetRemovals = static_cast<std::size_t>(
        std::llround(loopRatio_ * static_cast<double>(interiorEdges.size())));
    std::size_t removed = 0;
    for (const InteriorEdge &edge : interiorEdges) {
        if (removed >= targetRemovals) {
            break;
        }
        if ((cellWalls_[static_cast<std::size_t>(edge.firstCell)] & edge.firstWall) == 0) {
            continue;
        }
        cellWalls_[static_cast<std::size_t>(edge.firstCell)] &= static_cast<std::uint8_t>(~edge.firstWall);
        cellWalls_[static_cast<std::size_t>(edge.secondCell)] &= static_cast<std::uint8_t>(~edge.secondWall);
        ++removed;
    }

    // Build the wall rectangles: outer border first, then interior walls.
    walls_.clear();
    const double half = wallThickness_ * 0.5;
    const double width = worldWidth();
    const double height = worldHeight();

    walls_.push_back({-half, -half, wallThickness_, height + wallThickness_});
    walls_.push_back({width - half, -half, wallThickness_, height + wallThickness_});
    walls_.push_back({-half, -half, width + wallThickness_, wallThickness_});
    walls_.push_back({-half, height - half, width + wallThickness_, wallThickness_});

    for (int row = 0; row < rows_; ++row) {
        for (int col = 0; col < cols_; ++col) {
            const int cell = row * cols_ + col;
            const std::uint8_t mask = cellWalls_[static_cast<std::size_t>(cell)];
            if (col + 1 < cols_ && (mask & kEast) != 0) {
                const double x = static_cast<double>(col + 1) * cellSize_;
                walls_.push_back({x - half, static_cast<double>(row) * cellSize_ - half,
                                  wallThickness_, cellSize_ + wallThickness_});
            }
            if (row + 1 < rows_ && (mask & kSouth) != 0) {
                const double y = static_cast<double>(row + 1) * cellSize_;
                walls_.push_back({static_cast<double>(col) * cellSize_ - half, y - half,
                                  cellSize_ + wallThickness_, wallThickness_});
            }
        }
    }
}

Vec2 Maze::cellCenter(int cell) const
{
    const int cellCount = cols_ * rows_;
    if (cellCount <= 0) {
        return {};
    }
    cell = std::clamp(cell, 0, cellCount - 1);
    const int col = cell % cols_;
    const int row = cell / cols_;
    return Vec2{(static_cast<double>(col) + 0.5) * cellSize_,
                (static_cast<double>(row) + 0.5) * cellSize_};
}

int Maze::posToCell(const Vec2 &pos) const
{
    const int col = std::clamp(
        static_cast<int>(std::floor(pos.x / cellSize_)), 0, cols_ - 1);
    const int row = std::clamp(
        static_cast<int>(std::floor(pos.y / cellSize_)), 0, rows_ - 1);
    return row * cols_ + col;
}

bool Maze::canMoveBetween(int fromCell, int toCell) const
{
    const int cellCount = cols_ * rows_;
    if (fromCell < 0 || fromCell >= cellCount || toCell < 0 || toCell >= cellCount) {
        return false;
    }
    if (fromCell == toCell) {
        return true;
    }

    const int fromCol = fromCell % cols_;
    const int fromRow = fromCell / cols_;
    const int toCol = toCell % cols_;
    const int toRow = toCell / cols_;
    const std::uint8_t mask = cellWalls_[static_cast<std::size_t>(fromCell)];

    if (toRow == fromRow && toCol == fromCol + 1) {
        return (mask & kEast) == 0;
    }
    if (toRow == fromRow && toCol == fromCol - 1) {
        return (mask & kWest) == 0;
    }
    if (toCol == fromCol && toRow == fromRow + 1) {
        return (mask & kSouth) == 0;
    }
    if (toCol == fromCol && toRow == fromRow - 1) {
        return (mask & kNorth) == 0;
    }
    return false;
}

bool Maze::isFullyConnected() const
{
    const int cellCount = cols_ * rows_;
    if (cellCount <= 0
        || cellWalls_.size() != static_cast<std::size_t>(cellCount)) {
        return false;
    }

    std::vector<char> visited(static_cast<std::size_t>(cellCount), 0);
    std::vector<int> queue;
    queue.reserve(static_cast<std::size_t>(cellCount));
    visited[0] = 1;
    queue.push_back(0);

    for (std::size_t head = 0; head < queue.size(); ++head) {
        const int cell = queue[head];
        const int col = cell % cols_;
        const int row = cell / cols_;
        const std::uint8_t mask = cellWalls_[static_cast<std::size_t>(cell)];

        auto visit = [&](int neighbor) {
            if (!visited[static_cast<std::size_t>(neighbor)]) {
                visited[static_cast<std::size_t>(neighbor)] = 1;
                queue.push_back(neighbor);
            }
        };
        if ((mask & kEast) == 0 && col + 1 < cols_) {
            visit(cell + 1);
        }
        if ((mask & kWest) == 0 && col > 0) {
            visit(cell - 1);
        }
        if ((mask & kSouth) == 0 && row + 1 < rows_) {
            visit(cell + cols_);
        }
        if ((mask & kNorth) == 0 && row > 0) {
            visit(cell - cols_);
        }
    }

    return static_cast<int>(queue.size()) == cellCount;
}

std::pair<Vec2, Vec2> Maze::pickSpawnPair(std::uint32_t seed) const
{
    const int cellCount = cols_ * rows_;
    auto center = [this](int cell) {
        const int col = cell % cols_;
        const int row = cell / cols_;
        return Vec2{(static_cast<double>(col) + 0.5) * cellSize_,
                    (static_cast<double>(row) + 0.5) * cellSize_};
    };

    if (cellCount <= 1) {
        return {center(0), center(0)};
    }

    std::vector<std::pair<int, int>> candidates;
    int bestFirst = 0;
    int bestSecond = 1;
    int bestDistance = -1;
    for (int first = 0; first < cellCount; ++first) {
        for (int second = first + 1; second < cellCount; ++second) {
            const int distance = std::abs(first % cols_ - second % cols_)
                                 + std::abs(first / cols_ - second / cols_);
            if (distance > bestDistance) {
                bestDistance = distance;
                bestFirst = first;
                bestSecond = second;
            }
            if (distance >= kMinSpawnCellDistance) {
                candidates.emplace_back(first, second);
            }
        }
    }

    if (candidates.empty()) {
        // Grid too small to satisfy the distance requirement: use the farthest pair.
        return {center(bestFirst), center(bestSecond)};
    }

    std::mt19937 rng(seed);
    std::uniform_int_distribution<std::size_t> pick(0, candidates.size() - 1);
    const auto &chosen = candidates[pick(rng)];
    return {center(chosen.first), center(chosen.second)};
}

} // namespace tank::core
