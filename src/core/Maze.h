#pragma once

#include <cstdint>
#include <utility>
#include <vector>

#include "core/GameConfig.h"
#include "core/Vec2.h"

namespace tank::core {

// Pure C++17 maze: randomized DFS over a cols x rows cell grid, then removal of
// roughly loopRatio of the interior walls. The maze always stays connected.
// Cells are cellSize pixels; walls are wallThickness thick and centered on the
// cell boundaries, with the outer walls centered on the playfield edge
// ([0, worldWidth()] x [0, worldHeight()]).
class Maze final {
public:
    explicit Maze(std::uint32_t seed = 0,
                  int cols = MazeCols,
                  int rows = MazeRows,
                  double cellSize = MazeCellSize,
                  double wallThickness = MazeWallThickness,
                  double loopRatio = MazeLoopRatio);

    std::uint32_t seed() const { return seed_; }
    int cols() const { return cols_; }
    int rows() const { return rows_; }
    double cellSize() const { return cellSize_; }
    double wallThickness() const { return wallThickness_; }
    double loopRatio() const { return loopRatio_; }
    double worldWidth() const { return static_cast<double>(cols_) * cellSize_; }
    double worldHeight() const { return static_cast<double>(rows_) * cellSize_; }

    const std::vector<WallRect> &walls() const { return walls_; }

    // Grid helpers for pathfinding/controllers.
    Vec2 cellCenter(int cell) const;
    int posToCell(const Vec2 &pos) const;
    bool canMoveBetween(int fromCell, int toCell) const;

    // True when every cell is reachable from every other cell through open
    // passages (BFS over the cell grid).
    bool isFullyConnected() const;

    // Picks two spawn positions at cell centers whose Manhattan distance is at
    // least kMinSpawnCellDistance cells. Deterministic for a given seed.
    std::pair<Vec2, Vec2> pickSpawnPair(std::uint32_t seed) const;

private:
    void generate();

    int cols_ = MazeCols;
    int rows_ = MazeRows;
    double cellSize_ = MazeCellSize;
    double wallThickness_ = MazeWallThickness;
    double loopRatio_ = MazeLoopRatio;
    std::uint32_t seed_ = 0;

    // Bitmask per cell (index = row * cols + col): which sides are walls.
    std::vector<std::uint8_t> cellWalls_;
    std::vector<WallRect> walls_;
};

} // namespace tank::core
