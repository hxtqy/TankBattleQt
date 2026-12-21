#include "render/GameCanvas.h"

#include <QBrush>
#include <QColor>
#include <QFocusEvent>
#include <QFont>
#include <QFontMetrics>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QRectF>
#include <QString>
#include <QtGlobal>

#include <algorithm>
#include <cmath>

namespace {

const QColor kBackground(13, 21, 33);
const QColor kGrid(27, 43, 62);
const QColor kPanelFill(14, 25, 40, 238);
const QColor kPanelBorder(45, 65, 90);
const QColor kTextPrimary(241, 245, 249);
const QColor kTextSecondary(148, 163, 184);
const QColor kAccentCyan(56, 189, 248);
const QColor kAccentAmber(251, 191, 36);
const QColor kPillIdleFill(20, 33, 50);
const QColor kPillIdleBorder(51, 65, 85);
const QColor kPillIdleText(148, 163, 184);

QFont uiFont(int pixelSize, bool bold = false)
{
    QFont font(QStringLiteral("Microsoft YaHei UI"));
    font.setPixelSize(pixelSize);
    font.setBold(bold);
    return font;
}

QFont monoFont(int pixelSize, bool bold = false)
{
    QFont font(QStringLiteral("Consolas"));
    font.setPixelSize(pixelSize);
    font.setBold(bold);
    font.setStyleHint(QFont::Monospace);
    return font;
}

QPoint mousePosition(const QMouseEvent *event)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    return event->position().toPoint();
#else
    return event->localPos().toPoint();
#endif
}

void drawPill(QPainter &painter, qreal &x, qreal y, const QString &label,
              bool active, const QColor &accent)
{
    const QFont font = uiFont(12, true);
    painter.setFont(font);
    const QFontMetrics metrics(font);
    const qreal width = std::max<qreal>(38.0, metrics.horizontalAdvance(label) + 22.0);
    const QRectF rect(x, y, width, 28.0);

    if (active) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(accent);
    } else {
        painter.setPen(QPen(kPillIdleBorder, 1.0));
        painter.setBrush(kPillIdleFill);
    }
    painter.drawRoundedRect(rect, 7.0, 7.0);

    painter.setPen(active ? QColor(8, 15, 24) : kPillIdleText);
    painter.drawText(rect, Qt::AlignCenter, label);
    x += width + 8.0;
}

} // namespace

GameCanvas::GameCanvas(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("gameCanvas"));
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    setAttribute(Qt::WA_OpaquePaintEvent, true);

    frameTimer_.setTimerType(Qt::PreciseTimer);
    connect(&frameTimer_, &QTimer::timeout, this, &GameCanvas::onFrameTick);
    frameClock_.start();
    frameTimer_.start(tank::core::TimerIntervalMs);
}

void GameCanvas::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::TextAntialiasing, true);

    drawBackground(painter);
    drawTank(painter);
    drawHud(painter);
    if (paused_) {
        drawPauseOverlay(painter);
    }
}

void GameCanvas::keyPressEvent(QKeyEvent *event)
{
    if (event->isAutoRepeat()) {
        event->accept();
        return;
    }

    if (event->key() == Qt::Key_Escape) {
        paused_ = !paused_;
        accumulatorSeconds_ = 0.0;
        update();
        event->accept();
        return;
    }

    heldKeys_.insert(event->key());
    update();
    event->accept();
}

void GameCanvas::keyReleaseEvent(QKeyEvent *event)
{
    if (event->isAutoRepeat()) {
        event->accept();
        return;
    }

    if (event->key() != Qt::Key_Escape) {
        heldKeys_.remove(event->key());
    }
    update();
    event->accept();
}

void GameCanvas::mousePressEvent(QMouseEvent *event)
{
    setFocus(Qt::MouseFocusReason);
    mousePos_ = mousePosition(event);
    mouseInside_ = rect().contains(mousePos_);

    if (event->button() == Qt::LeftButton) {
        mouseLeftDown_ = true;
    }
    update();
    event->accept();
}

void GameCanvas::mouseReleaseEvent(QMouseEvent *event)
{
    mousePos_ = mousePosition(event);
    mouseInside_ = rect().contains(mousePos_);

    if (event->button() == Qt::LeftButton) {
        mouseLeftDown_ = false;
    }
    update();
    event->accept();
}

void GameCanvas::mouseMoveEvent(QMouseEvent *event)
{
    mousePos_ = mousePosition(event);
    mouseInside_ = rect().contains(mousePos_);
    update();
    event->accept();
}

void GameCanvas::leaveEvent(QEvent *event)
{
    mouseInside_ = false;
    update();
    QWidget::leaveEvent(event);
}

void GameCanvas::focusOutEvent(QFocusEvent *event)
{
    heldKeys_.clear();
    mouseLeftDown_ = false;
    accumulatorSeconds_ = 0.0;
    update();
    QWidget::focusOutEvent(event);
}

void GameCanvas::onFrameTick()
{
    const double rawDt = static_cast<double>(frameClock_.nsecsElapsed()) / 1000000000.0;
    frameClock_.restart();

    frameTimeMs_ = rawDt * 1000.0;
    fps_ = rawDt > 0.000001 ? 1.0 / rawDt : 0.0;

    const double simulationDt = std::clamp(rawDt, 0.0, tank::core::MaxFrameDtSeconds);
    if (paused_) {
        accumulatorSeconds_ = 0.0;
    } else {
        accumulatorSeconds_ += simulationDt;
        while (accumulatorSeconds_ >= tank::core::FixedStepSeconds) {
            stepSimulation(tank::core::FixedStepSeconds);
            accumulatorSeconds_ -= tank::core::FixedStepSeconds;
        }
    }

    update();
}

void GameCanvas::stepSimulation(double fixedDt)
{
    const tank::core::InputState p1 = player1Input();
    const tank::core::InputState p2 = player2Input();
    const bool rotateLeft = p1.left || p2.left;
    const bool rotateRight = p1.right || p2.right;
    const int direction = (rotateRight ? 1 : 0) - (rotateLeft ? 1 : 0);

    if (direction == 0) {
        return;
    }

    turretAngleDeg_ += static_cast<double>(direction)
        * tank::core::TurretRotationSpeedDegPerSecond * fixedDt;
    if (turretAngleDeg_ >= 360.0) {
        turretAngleDeg_ -= 360.0;
    } else if (turretAngleDeg_ < 0.0) {
        turretAngleDeg_ += 360.0;
    }
}

tank::core::InputState GameCanvas::player1Input() const
{
    tank::core::InputState state;
    state.up = heldKeys_.contains(Qt::Key_Up);
    state.down = heldKeys_.contains(Qt::Key_Down);
    state.left = heldKeys_.contains(Qt::Key_Left);
    state.right = heldKeys_.contains(Qt::Key_Right);
    state.fire = mouseLeftDown_ || heldKeys_.contains(Qt::Key_M);
    return state;
}

tank::core::InputState GameCanvas::player2Input() const
{
    tank::core::InputState state;
    state.up = heldKeys_.contains(Qt::Key_W);
    state.down = heldKeys_.contains(Qt::Key_S);
    state.left = heldKeys_.contains(Qt::Key_A);
    state.right = heldKeys_.contains(Qt::Key_D);
    state.fire = heldKeys_.contains(Qt::Key_Q);
    return state;
}

void GameCanvas::drawBackground(QPainter &painter) const
{
    painter.fillRect(rect(), kBackground);

    painter.setPen(QPen(kGrid, 1.0));
    constexpr int gridSpacing = 40;
    for (int x = 0; x <= width(); x += gridSpacing) {
        painter.drawLine(x, 0, x, height());
    }
    for (int y = 0; y <= height(); y += gridSpacing) {
        painter.drawLine(0, y, width(), y);
    }
}

void GameCanvas::drawTank(QPainter &painter) const
{
    const QPointF center(width() * 0.5, height() * 0.5 - 22.0);
    const qreal scale = std::clamp(
        std::min(width() / 1280.0, height() / 800.0), 0.65, 1.15);

    painter.save();
    painter.translate(center);
    painter.rotate(turretAngleDeg_);
    painter.scale(scale, scale);

    // Treads
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(8, 14, 22));
    painter.drawRoundedRect(QRectF(-66, -57, 132, 27), 9.0, 9.0);
    painter.drawRoundedRect(QRectF(-66, 30, 132, 27), 9.0, 9.0);

    painter.setPen(QPen(QColor(45, 62, 82), 2.0));
    for (int x = -54; x <= 54; x += 12) {
        painter.drawLine(QPointF(x, -54), QPointF(x, -33));
        painter.drawLine(QPointF(x, 33), QPointF(x, 54));
    }

    // Chassis
    painter.setPen(QPen(QColor(125, 211, 252), 2.5));
    painter.setBrush(QColor(31, 58, 77));
    painter.drawRoundedRect(QRectF(-50, -38, 100, 76), 14.0, 14.0);

    // Barrel
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(147, 197, 253));
    painter.drawRoundedRect(QRectF(22, -8, 96, 16), 5.0, 5.0);
    painter.setBrush(QColor(30, 41, 59));
    painter.drawRoundedRect(QRectF(104, -11, 16, 22), 4.0, 4.0);

    // Turret
    painter.setPen(QPen(QColor(186, 230, 253), 2.0));
    painter.setBrush(QColor(42, 77, 99));
    painter.drawEllipse(QPointF(0, 0), 34.0, 34.0);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(125, 211, 252));
    painter.drawEllipse(QPointF(0, 0), 10.0, 10.0);

    painter.restore();
}

void GameCanvas::drawHud(QPainter &painter) const
{
    const int margin = 28;
    const int panelHeight = 146;
    const QRectF hud(margin, height() - margin - panelHeight,
                     width() - 2.0 * margin, panelHeight);

    // Left title and mixed-language status banner.
    painter.setPen(kTextPrimary);
    painter.setFont(uiFont(25, true));
    painter.drawText(QPointF(margin, 48.0), QStringLiteral("坦克大战 · Tank Battle"));

    const QString statusText = paused_
        ? QStringLiteral("状态 Status: 已暂停 Paused")
        : QStringLiteral("状态 Status: 运行中 Running");
    painter.setFont(uiFont(13));
    painter.setPen(kTextSecondary);
    painter.drawText(
        QPointF(margin, 74.0),
        QStringLiteral("Phase 0 冒烟测试 · Smoke Test Harness   |   %1").arg(statusText));

    // FPS / frame-time panel in the top-right corner.
    const QRectF fpsBox(width() - margin - 192.0, 24.0, 192.0, 60.0);
    painter.setPen(QPen(kPanelBorder, 1.2));
    painter.setBrush(QColor(15, 25, 40, 232));
    painter.drawRoundedRect(fpsBox, 10.0, 10.0);

    painter.setFont(monoFont(13, true));
    painter.setPen(kAccentCyan);
    painter.drawText(fpsBox.adjusted(12.0, 7.0, -12.0, -29.0),
                     Qt::AlignLeft | Qt::AlignVCenter,
                     QStringLiteral("FPS %1").arg(fps_, 0, 'f', 1));
    painter.setPen(QColor(203, 213, 225));
    painter.drawText(fpsBox.adjusted(12.0, 29.0, -12.0, -7.0),
                     Qt::AlignLeft | Qt::AlignVCenter,
                     QStringLiteral("FRAME %1 ms").arg(frameTimeMs_, 0, 'f', 2));

    // Bottom input HUD panel.
    painter.setPen(QPen(kPanelBorder, 1.2));
    painter.setBrush(kPanelFill);
    painter.drawRoundedRect(hud, 14.0, 14.0);

    const tank::core::InputState p1 = player1Input();
    const tank::core::InputState p2 = player2Input();
    const qreal columnWidth = hud.width() / 2.0;
    const qreal leftX = hud.left() + 22.0;
    const qreal rightX = hud.left() + columnWidth + 22.0;
    const qreal pillY = hud.top() + 48.0;

    painter.setFont(uiFont(13, true));
    painter.setPen(kAccentCyan);
    painter.drawText(QPointF(leftX, hud.top() + 30.0),
                     QStringLiteral("P1  ·  Arrow Keys  +  LMB / M"));
    painter.setPen(kAccentAmber);
    painter.drawText(QPointF(rightX, hud.top() + 30.0),
                     QStringLiteral("P2  ·  W S A D  +  Q"));

    qreal x = leftX;
    drawPill(painter, x, pillY, QStringLiteral("UP"), p1.up, kAccentCyan);
    drawPill(painter, x, pillY, QStringLiteral("DOWN"), p1.down, kAccentCyan);
    drawPill(painter, x, pillY, QStringLiteral("LEFT"), p1.left, kAccentCyan);
    drawPill(painter, x, pillY, QStringLiteral("RIGHT"), p1.right, kAccentCyan);
    drawPill(painter, x, pillY, QStringLiteral("LMB"), mouseLeftDown_, kAccentCyan);
    drawPill(painter, x, pillY, QStringLiteral("M"), heldKeys_.contains(Qt::Key_M),
             kAccentCyan);

    x = rightX;
    drawPill(painter, x, pillY, QStringLiteral("W"), p2.up, kAccentAmber);
    drawPill(painter, x, pillY, QStringLiteral("S"), p2.down, kAccentAmber);
    drawPill(painter, x, pillY, QStringLiteral("A"), p2.left, kAccentAmber);
    drawPill(painter, x, pillY, QStringLiteral("D"), p2.right, kAccentAmber);
    drawPill(painter, x, pillY, QStringLiteral("Q"), p2.fire, kAccentAmber);

    // Footer separator and live cursor feedback.
    painter.setPen(QPen(QColor(34, 52, 74), 1.0));
    painter.drawLine(QPointF(hud.left() + 22.0, hud.top() + 96.0),
                     QPointF(hud.right() - 22.0, hud.top() + 96.0));

    painter.setFont(uiFont(12));
    painter.setPen(kTextSecondary);
    const QString lmbText = mouseLeftDown_ ? QStringLiteral("DOWN") : QStringLiteral("UP");
    const QString cursorText = mouseInside_
        ? QStringLiteral("光标 Cursor: (%1, %2)   |   LMB: %3")
              .arg(mousePos_.x())
              .arg(mousePos_.y())
              .arg(lmbText)
        : QStringLiteral("光标 Cursor: outside   |   LMB: %1").arg(lmbText);
    painter.drawText(QPointF(hud.left() + 22.0, hud.top() + 128.0), cursorText);

    const QString hintText = paused_
        ? QStringLiteral("Esc 恢复 Resume")
        : QStringLiteral("Left/Right · A/D 旋转 Rotate   |   Esc 暂停 Pause");
    painter.drawText(QRectF(hud.left(), hud.top() + 106.0, hud.width() - 22.0, 26.0),
                     Qt::AlignRight | Qt::AlignVCenter, hintText);
}

void GameCanvas::drawPauseOverlay(QPainter &painter) const
{
    painter.fillRect(rect(), QColor(3, 7, 18, 188));

    painter.setFont(uiFont(54, true));
    painter.setPen(kTextPrimary);
    painter.drawText(rect(), Qt::AlignCenter, QStringLiteral("PAUSED"));

    painter.setFont(uiFont(16));
    painter.setPen(QColor(191, 219, 254));
    painter.drawText(QRectF(0.0, height() / 2.0 + 38.0, width(), 36.0),
                     Qt::AlignHCenter | Qt::AlignTop,
                     QStringLiteral("已暂停 · Press Esc to resume"));
}
