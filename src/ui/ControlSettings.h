#pragma once

#include <QKeySequence>
#include <QString>
#include <QtCore/qnamespace.h>

#include "core/GameConfig.h"

inline QString keyDisplayName(int key)
{
    if (key == 0) {
        return QStringLiteral("无");
    }
    switch (key) {
    case Qt::Key_Up:
        return QStringLiteral("↑");
    case Qt::Key_Down:
        return QStringLiteral("↓");
    case Qt::Key_Left:
        return QStringLiteral("←");
    case Qt::Key_Right:
        return QStringLiteral("→");
    case Qt::Key_Space:
        return QStringLiteral("空格");
    case Qt::Key_Return:
    case Qt::Key_Enter:
        return QStringLiteral("回车");
    case Qt::Key_Tab:
        return QStringLiteral("Tab");
    default:
        break;
    }
    const QKeySequence sequence(key);
    const QString text = sequence.toString(QKeySequence::NativeText);
    return text.isEmpty() ? QStringLiteral("?") : text;
}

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
