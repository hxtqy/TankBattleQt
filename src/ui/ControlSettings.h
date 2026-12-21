#pragma once

#include <QtCore/qnamespace.h>

#include "core/GameConfig.h"

// Bare Qt::Key values (int) for both local players' controls.
struct ControlSettings {
    int p1MoveUp = Qt::Key_Up;
    int p1MoveDown = Qt::Key_Down;
    int p1RotateLeft = Qt::Key_Left;
    int p1RotateRight = Qt::Key_Right;
    int p1Fire = Qt::Key_M;
    bool p1LmbFire = true;

    int p2MoveUp = Qt::Key_W;
    int p2MoveDown = Qt::Key_S;
    int p2RotateLeft = Qt::Key_A;
    int p2RotateRight = Qt::Key_D;
    int p2Fire = Qt::Key_Q;
};

// Runtime rule settings edited by SettingsDialog.
struct GameSettings {
    ControlSettings controls;
    int fireCooldownMs = tank::core::DefaultFireCooldownMs;
    int tankMaxHp = tank::core::DefaultTankMaxHp;
};
