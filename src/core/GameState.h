#pragma once

namespace tank::core {

enum class GameScreen {
    MainMenu,
    Playing,
    Settings,
    GameOver,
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

} // namespace tank::core
