#include "render/GameCanvas.h"

#include <QBrush>
#include <QColor>
#include <QFocusEvent>
#include <QFont>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QPointF>
#include <QRectF>
#include <QString>
#include <QtGlobal>

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "core/Bullet.h"
#include "core/GameConfig.h"
#include "core/GameState.h"
#include "core/Maze.h"
#include "core/Tank.h"
#include "core/Vec2.h"

namespace core = tank::core;

namespace {

const QColor kBackground(13, 21, 33);
const QColor kPlayfield(19, 30, 46);
const QColor kWallFill(71, 90, 118);
const QColor kWallBorder(132, 160, 196);
const QColor kP1Body(56, 189, 248);
const QColor kP2Body(251, 146, 60);
const QColor kP1Bullet(186, 230, 253);
const QColor kP2Bullet(254, 215, 170);
const QColor kExplosion(251, 191, 36);
const QColor kHudBackground(9, 16, 28, 240);
const QColor kHudBorder(45, 65, 90);
const QColor kTextPrimary(241, 245, 249);
const QColor kTextMuted(148, 163, 184);
const QColor kOverlay(3, 7, 18, 190);

constexpr double kHudHeight = 50.0;
constexpr double kMazeMargin = 16.0;
constexpr double kPi = 3.14159265358979323846;

} // namespace

GameCanvas::GameCanvas(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("gameCanvas"));
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_OpaquePaintEvent, true);

    frameTimer_.setTimerType(Qt::PreciseTimer);
    connect(&frameTimer_, &QTimer::timeout, this, &GameCanvas::onFrameTick);
    frameClock_.start();
    frameTimer_.start(core::TimerIntervalMs);
}

void GameCanvas::setMode(core::GameMode mode)
{
    world_.setMode(mode);
    heldKeys_.clear();
    mouseLeftDown_ = false;
    accumulatorSeconds_ = 0.0;
    update();
}

void GameCanvas::applySettings(const ControlSettings &settings, int fireCooldownMs,
                               int tankMaxHp)
{
    controls_ = settings;
    world_.updateRules(static_cast<float>(fireCooldownMs) / 1000.0f, tankMaxHp);
    world_.resetMatch();
    heldKeys_.clear();
    mouseLeftDown_ = false;
    accumulatorSeconds_ = 0.0;
    update();
}

void GameCanvas::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::TextAntialiasing, true);

    if (!mazeCacheCurrent()) {
        rebuildMazeCache();
    }
    painter.drawPixmap(0, 0, mazeCache_);

    drawTank(painter, world_.tank(core::PlayerId::Player1));
    drawTank(painter, world_.tank(core::PlayerId::Player2));
    for (const core::Bullet &bullet : world_.bullets()) {
        drawBullet(painter, bullet);
    }
    drawExplosions(painter);
    drawHud(painter);
    drawOverlay(painter);
}

void GameCanvas::keyPressEvent(QKeyEvent *event)
{
    if (event->isAutoRepeat()) {
        event->accept();
        return;
    }

    if (event->key() == Qt::Key_F1) {
        world_.setMode(core::GameMode::VsBot);
        accumulatorSeconds_ = 0.0;
        update();
        event->accept();
        return;
    }

    if (event->key() == Qt::Key_F2) {
        world_.setMode(core::GameMode::Local2P);
        accumulatorSeconds_ = 0.0;
        update();
        event->accept();
        return;
    }

    if (event->key() == Qt::Key_F10) {
        emit returnToMenuRequested();
        event->accept();
        return;
    }

    if (event->key() == Qt::Key_Escape) {
        world_.togglePause();
        accumulatorSeconds_ = 0.0;
        update();
        event->accept();
        return;
    }

    if (event->key() == Qt::Key_R) {
        world_.resetRound();
        accumulatorSeconds_ = 0.0;
        update();
        event->accept();
        return;
    }

    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter
        || event->key() == Qt::Key_Space) {
        if (world_.roundOutcome() != core::RoundOutcome::None) {
            world_.resetRound();
            accumulatorSeconds_ = 0.0;
            update();
            event->accept();
            return;
        }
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

    heldKeys_.remove(event->key());
    update();
    event->accept();
}

void GameCanvas::mousePressEvent(QMouseEvent *event)
{
    setFocus(Qt::MouseFocusReason);
    if (event->button() == Qt::LeftButton) {
        mouseLeftDown_ = true;
    }
    update();
    event->accept();
}

void GameCanvas::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        mouseLeftDown_ = false;
    }
    update();
    event->accept();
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

    const double simulationDt = std::clamp(rawDt, 0.0, core::MaxFrameDtSeconds);
    if (world_.paused()) {
        accumulatorSeconds_ = 0.0;
    } else {
        accumulatorSeconds_ += simulationDt;
        while (accumulatorSeconds_ >= core::FixedStepSeconds) {
            stepSimulation(core::FixedStepSeconds);
            accumulatorSeconds_ -= core::FixedStepSeconds;
        }
    }

    update();
}

core::PlayerInput GameCanvas::playerInput(core::PlayerId player) const
{
    core::PlayerInput input;
    input.player = player;

    if (player == core::PlayerId::Player1) {
        // Tank::applyMovement: moveX steers, moveY is throttle.
        input.moveX = (heldKeys_.contains(controls_.p1RotateRight) ? 1.0 : 0.0)
                      - (heldKeys_.contains(controls_.p1RotateLeft) ? 1.0 : 0.0);
        input.moveY = (heldKeys_.contains(controls_.p1MoveUp) ? 1.0 : 0.0)
                      - (heldKeys_.contains(controls_.p1MoveDown) ? 1.0 : 0.0);
        input.fire = (controls_.p1LmbFire && mouseLeftDown_)
                     || heldKeys_.contains(controls_.p1Fire);
    } else {
        input.moveX = (heldKeys_.contains(controls_.p2RotateRight) ? 1.0 : 0.0)
                      - (heldKeys_.contains(controls_.p2RotateLeft) ? 1.0 : 0.0);
        input.moveY = (heldKeys_.contains(controls_.p2MoveUp) ? 1.0 : 0.0)
                      - (heldKeys_.contains(controls_.p2MoveDown) ? 1.0 : 0.0);
        input.fire = heldKeys_.contains(controls_.p2Fire);
    }

    return input;
}

void GameCanvas::stepSimulation(double fixedDt)
{
    const core::PlayerInput p1 = playerInput(core::PlayerId::Player1);
    const core::PlayerInput p2 = playerInput(core::PlayerId::Player2);
    world_.step(fixedDt, p1, p2);
}

bool GameCanvas::mazeCacheCurrent() const
{
    if (mazeCache_.isNull() || mazeCache_.size() != size()) {
        return false;
    }

    const core::Maze &maze = world_.maze();
    if (maze.seed() != cachedMazeSeed_) {
        return false;
    }

    const std::vector<core::WallRect> &walls = maze.walls();
    if (walls.size() != cachedWalls_.size()) {
        return false;
    }
    for (std::size_t i = 0; i < walls.size(); ++i) {
        const core::WallRect &a = walls[i];
        const core::WallRect &b = cachedWalls_[i];
        if (a.x != b.x || a.y != b.y || a.w != b.w || a.h != b.h) {
            return false;
        }
    }
    return true;
}

void GameCanvas::rebuildMazeCache()
{
    if (width() <= 0 || height() <= 0) {
        mazeCache_ = QPixmap();
        return;
    }

    mazeCache_ = QPixmap(size());
    mazeCache_.fill(kBackground);

    QPainter painter(&mazeCache_);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const core::Maze &maze = world_.maze();
    const double worldWidth = std::max(1.0, maze.worldWidth());
    const double worldHeight = std::max(1.0, maze.worldHeight());
    const double availableWidth = std::max(
        1.0, static_cast<double>(width()) - 2.0 * kMazeMargin);
    const double availableHeight = std::max(
        1.0, static_cast<double>(height()) - kHudHeight - 2.0 * kMazeMargin);

    mazeScale_ = std::min(availableWidth / worldWidth, availableHeight / worldHeight);
    if (!(mazeScale_ > 0.0) || !std::isfinite(mazeScale_)) {
        mazeScale_ = 1.0;
    }

    mazeOffset_ = QPointF(
        (static_cast<double>(width()) - worldWidth * mazeScale_) * 0.5,
        kHudHeight
            + (static_cast<double>(height()) - kHudHeight - worldHeight * mazeScale_) * 0.5);

    const QRectF field(mazeOffset_.x(), mazeOffset_.y(),
                       worldWidth * mazeScale_, worldHeight * mazeScale_);
    painter.fillRect(field, kPlayfield);

    painter.setPen(QPen(kWallBorder, 1.0));
    painter.setBrush(kWallFill);
    for (const core::WallRect &wall : maze.walls()) {
        const QRectF rect(mazeOffset_.x() + wall.x * mazeScale_,
                          mazeOffset_.y() + wall.y * mazeScale_,
                          wall.w * mazeScale_, wall.h * mazeScale_);
        painter.drawRect(rect);
    }

    cachedMazeSeed_ = maze.seed();
    cachedWalls_ = maze.walls();
}

QPointF GameCanvas::worldToScreen(const core::Vec2 &point) const
{
    return QPointF(mazeOffset_.x() + point.x * mazeScale_,
                   mazeOffset_.y() + point.y * mazeScale_);
}

void GameCanvas::drawTank(QPainter &painter, const core::Tank &tank) const
{
    if (!tank.alive) {
        return;
    }

    const bool isPlayer1 = tank.id == world_.tank(core::PlayerId::Player1).id;
    const QColor body = isPlayer1 ? kP1Body : kP2Body;
    const double radius = world_.config().tankRadius * mazeScale_;
    const double barrelLength = world_.config().tankBarrelLength * mazeScale_;

    painter.save();
    painter.translate(worldToScreen(tank.pos));
    painter.rotate(tank.angle * 180.0 / kPi);

    painter.setPen(QPen(body.darker(150), std::max(1.0, radius * 0.12)));
    painter.setBrush(QColor(body.red(), body.green(), body.blue(), 95));
    painter.drawEllipse(QPointF(0.0, 0.0), radius, radius);

    painter.setPen(QPen(body.lighter(125), std::max(2.0, radius * 0.32),
                        Qt::SolidLine, Qt::RoundCap));
    painter.drawLine(QPointF(0.0, 0.0), QPointF(barrelLength, 0.0));

    painter.setPen(Qt::NoPen);
    painter.setBrush(body);
    painter.drawEllipse(QPointF(0.0, 0.0), std::max(2.0, radius * 0.34),
                        std::max(2.0, radius * 0.34));

    painter.restore();
}

void GameCanvas::drawBullet(QPainter &painter, const core::Bullet &bullet) const
{
    if (!bullet.alive) {
        return;
    }

    const bool fromPlayer1 = bullet.ownerId == world_.tank(core::PlayerId::Player1).id;
    const QColor color = fromPlayer1 ? kP1Bullet : kP2Bullet;
    const double radius = std::max(2.0, bullet.radius * mazeScale_);

    painter.setPen(Qt::NoPen);
    painter.setBrush(color);
    painter.drawEllipse(worldToScreen(bullet.pos), radius, radius);
}

void GameCanvas::drawExplosions(QPainter &painter) const
{
    for (const core::ExplosionEffect &explosion : world_.explosions()) {
        const double duration = explosion.durationSeconds > 1e-9
            ? explosion.durationSeconds
            : 0.4;
        const double progress = std::clamp(explosion.ageSeconds / duration, 0.0, 1.0);
        const double radius = std::max(
            1.0, explosion.radius * mazeScale_ * (0.25 + 0.75 * progress));
        const int alpha = static_cast<int>(200.0 * (1.0 - progress));

        QColor fill = kExplosion;
        fill.setAlpha(alpha);
        QColor outline = kExplosion;
        outline.setAlpha(alpha);

        painter.setPen(QPen(outline, 2.0));
        painter.setBrush(fill);
        painter.drawEllipse(worldToScreen(explosion.position), radius, radius);
    }
}

void GameCanvas::drawHud(QPainter &painter) const
{
    painter.setPen(Qt::NoPen);
    painter.setBrush(kHudBackground);
    painter.drawRect(QRectF(0.0, 0.0, static_cast<double>(width()), kHudHeight));

    painter.setPen(QPen(kHudBorder, 1.0));
    painter.drawLine(QPointF(0.0, kHudHeight),
                     QPointF(static_cast<double>(width()), kHudHeight));

    const core::Tank &p1 = world_.tank(core::PlayerId::Player1);
    const core::Tank &p2 = world_.tank(core::PlayerId::Player2);
    const int maxActive = world_.config().maxActiveBullets;
    const bool vsBot = world_.mode() == core::GameMode::VsBot;
    const QString p2Label = vsBot ? QStringLiteral("P2 BOT") : QStringLiteral("P2");

    QFont statsFont(QStringLiteral("Consolas"));
    statsFont.setPixelSize(12);
    statsFont.setBold(true);
    painter.setFont(statsFont);

    const double gap = 12.0;
    const double fpsWidth = 200.0;
    const double statsTop = 5.0;
    const double statsHeight = 18.0;
    const double columnWidth =
        (static_cast<double>(width()) - 2.0 * gap - fpsWidth) * 0.5;

    painter.setPen(kP1Body);
    painter.drawText(QRectF(gap, statsTop, columnWidth, statsHeight),
                     Qt::AlignLeft | Qt::AlignVCenter,
                     QStringLiteral("P1  HP %1/%2  AMMO %3/%4  SCORE %5")
                         .arg(p1.hp)
                         .arg(p1.maxHp)
                         .arg(p1.activeBullets)
                         .arg(maxActive)
                         .arg(world_.scores()[0]));

    painter.setPen(kP2Body);
    const QString p2Text =
        p2Label
        + QStringLiteral("  HP %1/%2  AMMO %3/%4  SCORE %5")
              .arg(p2.hp)
              .arg(p2.maxHp)
              .arg(p2.activeBullets)
              .arg(maxActive)
              .arg(world_.scores()[1]);
    painter.drawText(QRectF(gap + columnWidth, statsTop, columnWidth, statsHeight),
                     Qt::AlignLeft | Qt::AlignVCenter, p2Text);

    painter.setPen(kTextMuted);
    painter.drawText(
        QRectF(static_cast<double>(width()) - gap - fpsWidth, statsTop,
               fpsWidth, statsHeight),
        Qt::AlignRight | Qt::AlignVCenter,
        QStringLiteral("FPS %1  %2 ms").arg(fps_, 0, 'f', 1).arg(frameTimeMs_, 0, 'f', 2));

    QFont hintFont(QStringLiteral("Microsoft YaHei UI"));
    hintFont.setPixelSize(11);
    painter.setFont(hintFont);
    painter.setPen(kTextMuted);
    const QString modeLabel = vsBot ? QStringLiteral("VsBot") : QStringLiteral("Local2P");
    painter.drawText(
        QRectF(gap, 26.0, static_cast<double>(width()) - 2.0 * gap, 18.0),
        Qt::AlignLeft | Qt::AlignVCenter,
        QStringLiteral("Mode: %1 (F1/F2 switch)   |   P1: Up/Down move, Left/Right rotate, "
                       "LMB/M fire   |   P2: W/S move, A/D rotate, Q fire   |   Esc pause   |   "
                       "R reset   |   Enter/Space next round   |   F10 menu")
            .arg(modeLabel));
}

void GameCanvas::drawOverlay(QPainter &painter) const
{
    QString title;
    QString subtitle;
    QColor titleColor = kTextPrimary;

    if (world_.paused()) {
        title = QStringLiteral("PAUSED");
        subtitle = QStringLiteral("Press Esc to resume  ·  F10 menu");
    } else if (world_.roundOutcome() != core::RoundOutcome::None) {
        switch (world_.roundOutcome()) {
        case core::RoundOutcome::Player1Wins:
            title = QStringLiteral("P1 WINS");
            titleColor = kP1Body;
            break;
        case core::RoundOutcome::Player2Wins:
            title = QStringLiteral("P2 WINS");
            titleColor = kP2Body;
            break;
        case core::RoundOutcome::Draw:
            title = QStringLiteral("DRAW");
            break;
        case core::RoundOutcome::None:
            return;
        }
        subtitle = QStringLiteral("Press Enter or Space for next round  ·  R to reset");
    } else {
        return;
    }

    painter.fillRect(rect(), kOverlay);

    QFont titleFont(QStringLiteral("Microsoft YaHei UI"));
    titleFont.setPixelSize(48);
    titleFont.setBold(true);
    painter.setFont(titleFont);
    painter.setPen(titleColor);
    painter.drawText(QRectF(0.0, height() * 0.5 - 58.0, static_cast<double>(width()), 62.0),
                     Qt::AlignCenter, title);

    QFont subtitleFont(QStringLiteral("Microsoft YaHei UI"));
    subtitleFont.setPixelSize(14);
    painter.setFont(subtitleFont);
    painter.setPen(QColor(203, 213, 225));
    painter.drawText(QRectF(0.0, height() * 0.5 + 8.0, static_cast<double>(width()), 32.0),
                     Qt::AlignCenter, subtitle);
}
