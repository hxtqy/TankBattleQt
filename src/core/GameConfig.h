#pragma once

namespace tank::core {

inline constexpr int WindowWidth = 1280;
inline constexpr int WindowHeight = 800;

inline constexpr double FixedStepSeconds = 1.0 / 60.0;
inline constexpr double MaxFrameDtSeconds = 0.05;
inline constexpr double TurretRotationSpeedDegPerSecond = 120.0;

inline constexpr int TimerIntervalMs = 16;
inline constexpr int DefaultFireCooldownMs = 250;
inline constexpr int DefaultTankMaxHp = 100;

enum class GameKey {
    None,
    ArrowUp,
    ArrowDown,
    ArrowLeft,
    ArrowRight,
    W,
    A,
    S,
    D,
    Q,
    M,
    LeftMouse,
    Escape,
};

struct PlayerBindings {
    GameKey up;
    GameKey down;
    GameKey left;
    GameKey right;
    GameKey fire;
    GameKey fireFallback;
};

inline constexpr PlayerBindings DefaultP1Bindings{
    GameKey::ArrowUp,
    GameKey::ArrowDown,
    GameKey::ArrowLeft,
    GameKey::ArrowRight,
    GameKey::LeftMouse,
    GameKey::M,
};

inline constexpr PlayerBindings DefaultP2Bindings{
    GameKey::W,
    GameKey::S,
    GameKey::A,
    GameKey::D,
    GameKey::Q,
    GameKey::None,
};

// Maze
inline constexpr int MazeCols = 11;
inline constexpr int MazeRows = 7;
inline constexpr double MazeCellSize = 96.0;
inline constexpr double MazeWallThickness = 8.0;
inline constexpr double MazeLoopRatio = 0.2;

// Tank
inline constexpr double TankRadius = 16.0;
inline constexpr double TankBarrelLength = 24.0;
inline constexpr double TankSpeed = 160.0;       // pixels per second
inline constexpr double TankTurnRate = 3.2;      // radians per second

// Bullet
inline constexpr double BulletRadius = 4.0;
inline constexpr double BulletSpeed = 320.0;             // pixels per second
inline constexpr double BulletLifetimeSeconds = 8.0;
inline constexpr int BulletMaxBounces = 10;
inline constexpr double BulletSelfGraceSeconds = 0.12;
inline constexpr int BulletMaxActive = 5;

// Runtime simulation configuration. Defaults mirror the constants above so
// existing code and tests can use the same values while allowing overrides.
struct GameConfig {
    int mazeCols = MazeCols;
    int mazeRows = MazeRows;
    double mazeCellSize = MazeCellSize;
    double mazeWallThickness = MazeWallThickness;
    double mazeLoopRatio = MazeLoopRatio;

    double tankRadius = TankRadius;
    double tankBarrelLength = TankBarrelLength;
    double tankSpeed = TankSpeed;
    double tankTurnRate = TankTurnRate;
    int tankMaxHp = DefaultTankMaxHp;

    double bulletRadius = BulletRadius;
    double bulletSpeed = BulletSpeed;
    double bulletLifetimeSec = BulletLifetimeSeconds;
    int bulletMaxBounces = BulletMaxBounces;
    double bulletSelfGraceSec = BulletSelfGraceSeconds;

    double fireCooldownSec = static_cast<double>(DefaultFireCooldownMs) / 1000.0;
    int maxActiveBullets = BulletMaxActive;
};

} // namespace tank::core
