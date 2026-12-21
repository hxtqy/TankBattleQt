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

} // namespace tank::core
