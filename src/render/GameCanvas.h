#pragma once

#include <QElapsedTimer>
#include <QPoint>
#include <QSet>
#include <QTimer>
#include <QWidget>

#include "core/GameConfig.h"
#include "core/GameState.h"

class QFocusEvent;
class QKeyEvent;
class QMouseEvent;
class QPainter;
class QPaintEvent;

class GameCanvas final : public QWidget
{
    Q_OBJECT

public:
    explicit GameCanvas(QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void keyReleaseEvent(QKeyEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void focusOutEvent(QFocusEvent *event) override;

private slots:
    void onFrameTick();

private:
    void stepSimulation(double fixedDt);
    tank::core::InputState player1Input() const;
    tank::core::InputState player2Input() const;

    void drawBackground(QPainter &painter) const;
    void drawTank(QPainter &painter) const;
    void drawHud(QPainter &painter) const;
    void drawPauseOverlay(QPainter &painter) const;

    QElapsedTimer frameClock_;
    QTimer frameTimer_;
    QSet<int> heldKeys_;
    QPoint mousePos_{-1, -1};
    bool mouseInside_ = false;
    bool mouseLeftDown_ = false;
    bool paused_ = false;
    double turretAngleDeg_ = 0.0;
    double accumulatorSeconds_ = 0.0;
    double fps_ = 0.0;
    double frameTimeMs_ = 0.0;
};
