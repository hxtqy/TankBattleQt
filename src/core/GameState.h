#pragma once

#include "core/Vec2.h"

namespace tank::core {

enum class GameScreen {
    MainMenu,
    Playing,
    Settings,
    GameOver,
};

enum class GameMode {
    Local2P,
    VsBot,
};

struct InputState {
    bool up = false;
    bool down = false;
    bool left = false;
    bool right = false;
    bool fire = false;
};

struct FrameInput {
    InputState player1;
    InputState player2;
    bool mouseLeftDown = false;
    int mouseX = 0;
    int mouseY = 0;
    bool mouseInsideCanvas = false;
    bool paused = false;
};

enum class PlayerId {
    Player1,
    Player2,
};

enum class RoundOutcome {
    None,
    Player1Wins,
    Player2Wins,
    Draw,
};

struct PlayerInput {
    PlayerId player = PlayerId::Player1;
    double moveX = 0.0;
    double moveY = 0.0;
    double aimRadians = 0.0;
    bool fire = false;
};

struct ExplosionEffect {
    Vec2 position;
    double radius = 0.0;
    double ageSeconds = 0.0;
    double durationSeconds = 0.4;
};

} // namespace tank::core
