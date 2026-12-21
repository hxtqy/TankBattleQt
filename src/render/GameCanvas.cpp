#include "render/GameCanvas.h"

#include <QBrush>
#include <QColor>
#include <QFocusEvent>
#include <QFont>
#include <QFontMetrics>
#include <QFrame>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPalette>
#include <QPen>
#include <QPointF>
#include <QPushButton>
#include <QRectF>
#include <QResizeEvent>
#include <QString>
#include <QVBoxLayout>
#include <QWidget>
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
const QColor kHudBackground(9, 16, 28, 242);
const QColor kHudBorder(45, 65, 90);
const QColor kTextPrimary(241, 245, 249);
const QColor kTextLight(203, 213, 225);
const QColor kOverlayDim(3, 7, 18, 155);
const QColor kKeyChipFill(228, 225, 211);
const QColor kKeyChipText(122, 24, 24);
const QColor kKeyChipUnbound(110, 106, 100);

constexpr double kHudHeight = 84.0;
constexpr double kMazeMargin = 16.0;
constexpr double kPi = 3.14159265358979323846;

QFont uiFont(int pixelSize, bool bold = false)
{
    QFont font(QStringLiteral("Microsoft YaHei UI"));
    font.setPixelSize(pixelSize);
    font.setBold(bold);
    return font;
}

QFrame *createOverlayCard(QWidget *parent)
{
    auto *card = new QFrame(parent);
    card->setFrameStyle(QFrame::StyledPanel | QFrame::Plain);
    card->setLineWidth(2);
    card->setAutoFillBackground(true);
    QPalette palette = card->palette();
    palette.setColor(QPalette::Window, QColor(15, 23, 38));
    palette.setColor(QPalette::WindowText, QColor(241, 245, 249));
    card->setPalette(palette);
    card->hide();
    return card;
}

QPushButton *makeOverlayButton(const QString &text, QWidget *parent)
{
    auto *button = new QPushButton(text, parent);
    button->setFont(uiFont(20, true));
    button->setMinimumHeight(48);
    button->setMinimumWidth(220);
    return button;
}

QLabel *makeOverlayTitle(QWidget *parent)
{
    auto *label = new QLabel(parent);
    label->setAlignment(Qt::AlignCenter);
    label->setFont(uiFont(36, true));
    return label;
}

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

    pauseCard_ = createOverlayCard(this);
    auto *pauseLayout = new QVBoxLayout(pauseCard_);
    pauseLayout->setContentsMargins(28, 24, 28, 24);
    pauseLayout->setSpacing(14);

    auto *pauseTitle = makeOverlayTitle(pauseCard_);
    pauseTitle->setText(QStringLiteral("已暂停"));
    pauseLayout->addWidget(pauseTitle);

    auto *resumeButton = makeOverlayButton(QStringLiteral("继续游戏"), pauseCard_);
    auto *restartButton = makeOverlayButton(QStringLiteral("重新开局"), pauseCard_);
    auto *pauseMenuButton = makeOverlayButton(QStringLiteral("返回菜单"), pauseCard_);
    pauseLayout->addWidget(resumeButton, 0, Qt::AlignHCenter);
    pauseLayout->addWidget(restartButton, 0, Qt::AlignHCenter);
    pauseLayout->addWidget(pauseMenuButton, 0, Qt::AlignHCenter);
    pauseCard_->setMinimumWidth(380);

    connect(resumeButton, &QPushButton::clicked, this, [this]() {
        if (world_.paused()) {
            world_.togglePause();
        }
        accumulatorSeconds_ = 0.0;
        updateOverlayCards();
        update();
        setFocus(Qt::OtherFocusReason);
    });
    connect(restartButton, &QPushButton::clicked, this, [this]() {
        if (world_.paused()) {
            world_.togglePause();
        }
        world_.resetRound();
        accumulatorSeconds_ = 0.0;
        heldKeys_.clear();
        mouseLeftDown_ = false;
        updateOverlayCards();
        update();
        setFocus(Qt::OtherFocusReason);
    });
    connect(pauseMenuButton, &QPushButton::clicked, this, [this]() {
        emit returnToMenuRequested();
        setFocus(Qt::OtherFocusReason);
    });

    outcomeCard_ = createOverlayCard(this);
    auto *outcomeLayout = new QVBoxLayout(outcomeCard_);
    outcomeLayout->setContentsMargins(28, 24, 28, 24);
    outcomeLayout->setSpacing(14);

    outcomeTitle_ = makeOverlayTitle(outcomeCard_);
    outcomeLayout->addWidget(outcomeTitle_);

    auto *nextButton = makeOverlayButton(QStringLiteral("下一局"), outcomeCard_);
    auto *outcomeMenuButton = makeOverlayButton(QStringLiteral("返回菜单"), outcomeCard_);
    outcomeLayout->addWidget(nextButton, 0, Qt::AlignHCenter);
    outcomeLayout->addWidget(outcomeMenuButton, 0, Qt::AlignHCenter);
    outcomeCard_->setMinimumWidth(380);

    connect(nextButton, &QPushButton::clicked, this, [this]() {
        world_.resetRound();
        accumulatorSeconds_ = 0.0;
        heldKeys_.clear();
        mouseLeftDown_ = false;
        updateOverlayCards();
        update();
        setFocus(Qt::OtherFocusReason);
    });
    connect(outcomeMenuButton, &QPushButton::clicked, this, [this]() {
        emit returnToMenuRequested();
        setFocus(Qt::OtherFocusReason);
    });

    updateOverlayGeometry();
    updateOverlayCards();
}

void GameCanvas::setMode(core::GameMode mode)
{
    world_.setMode(mode);
    heldKeys_.clear();
    mouseLeftDown_ = false;
    accumulatorSeconds_ = 0.0;
    updateOverlayCards();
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
    updateOverlayCards();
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

    if (world_.paused() || world_.roundOutcome() != core::RoundOutcome::None) {
        painter.fillRect(rect(), kOverlayDim);
    }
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
        updateOverlayCards();
        update();
        event->accept();
        return;
    }

    if (event->key() == Qt::Key_F2) {
        world_.setMode(core::GameMode::Local2P);
        accumulatorSeconds_ = 0.0;
        updateOverlayCards();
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
        updateOverlayCards();
        update();
        event->accept();
        return;
    }

    if (event->key() == Qt::Key_R) {
        world_.resetRound();
        accumulatorSeconds_ = 0.0;
        updateOverlayCards();
        update();
        event->accept();
        return;
    }

    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter
        || event->key() == Qt::Key_Space) {
        if (world_.roundOutcome() != core::RoundOutcome::None) {
            world_.resetRound();
            accumulatorSeconds_ = 0.0;
            updateOverlayCards();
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

void GameCanvas::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    updateOverlayGeometry();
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

    updateOverlayCards();
    update();
}

core::PlayerInput GameCanvas::playerInput(core::PlayerId player) const
{
    core::PlayerInput input;
    input.player = player;

    auto isHeld = [this](int boundKey) {
        return boundKey != 0 && heldKeys_.contains(boundKey);
    };

    if (player == core::PlayerId::Player1) {
        // Tank::applyMovement: moveX steers, moveY is throttle.
        input.moveX = (isHeld(controls_.p1RotateRight) ? 1.0 : 0.0)
                      - (isHeld(controls_.p1RotateLeft) ? 1.0 : 0.0);
        input.moveY = (isHeld(controls_.p1MoveUp) ? 1.0 : 0.0)
                      - (isHeld(controls_.p1MoveDown) ? 1.0 : 0.0);
        input.fire = (controls_.p1LmbFire && mouseLeftDown_)
                     || isHeld(controls_.p1Fire);
    } else {
        input.moveX = (isHeld(controls_.p2RotateRight) ? 1.0 : 0.0)
                      - (isHeld(controls_.p2RotateLeft) ? 1.0 : 0.0);
        input.moveY = (isHeld(controls_.p2MoveUp) ? 1.0 : 0.0)
                      - (isHeld(controls_.p2MoveDown) ? 1.0 : 0.0);
        input.fire = isHeld(controls_.p2Fire);
    }

    return input;
}

void GameCanvas::stepSimulation(double fixedDt)
{
    const core::PlayerInput p1 = playerInput(core::PlayerId::Player1);
    const core::PlayerInput p2 = playerInput(core::PlayerId::Player2);
    world_.step(fixedDt, p1, p2);
}

void GameCanvas::updateOverlayCards()
{
    if (!pauseCard_ || !outcomeCard_) {
        return;
    }

    const bool paused = world_.paused();
    const core::RoundOutcome outcome = world_.roundOutcome();
    const bool hasOutcome = outcome != core::RoundOutcome::None;

    pauseCard_->setVisible(paused);
    outcomeCard_->setVisible(!paused && hasOutcome);

    if (!paused && hasOutcome) {
        QString title;
        QColor color = kTextPrimary;
        switch (outcome) {
        case core::RoundOutcome::Player1Wins:
            title = QStringLiteral("玩家 1 胜");
            color = kP1Body;
            break;
        case core::RoundOutcome::Player2Wins:
            if (world_.mode() == core::GameMode::VsBot) {
                title = QStringLiteral("人机获胜");
            } else {
                title = QStringLiteral("玩家 2 胜");
            }
            color = kP2Body;
            break;
        case core::RoundOutcome::Draw:
            title = QStringLiteral("平局");
            break;
        case core::RoundOutcome::None:
            break;
        }
        outcomeTitle_->setText(title);
        QPalette palette = outcomeTitle_->palette();
        palette.setColor(QPalette::WindowText, color);
        outcomeTitle_->setPalette(palette);
        updateOverlayGeometry();
    }
}

void GameCanvas::updateOverlayGeometry()
{
    auto place = [this](QWidget *card) {
        if (!card) {
            return;
        }
        card->adjustSize();
        const int x = (width() - card->width()) / 2;
        const int y = (height() - card->height()) / 2;
        card->move(x, y);
    };
    place(pauseCard_);
    place(outcomeCard_);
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
    const double w = static_cast<double>(width());
    const double h = kHudHeight;

    painter.setPen(Qt::NoPen);
    painter.setBrush(kHudBackground);
    painter.drawRect(QRectF(0.0, 0.0, w, h));
    painter.setPen(QPen(kHudBorder, 1.0));
    painter.drawLine(QPointF(0.0, h), QPointF(w, h));

    const core::Tank &p1 = world_.tank(core::PlayerId::Player1);
    const core::Tank &p2 = world_.tank(core::PlayerId::Player2);
    const bool vsBot = world_.mode() == core::GameMode::VsBot;
    const int maxActive = std::max(1, world_.config().maxActiveBullets);

    const double margin = 14.0;
    const double centerWidth = 220.0;
    const double sectionWidth = std::max(220.0, (w - centerWidth) * 0.5 - margin);
    const double leftX = margin;
    const double rightX = w - margin - sectionWidth;

    auto drawSection = [&](double x, const core::Tank &tank, const QString &name,
                           const QColor &accent, bool showChips, bool isP1) {
        const double sectionRight = x + sectionWidth;

        painter.setFont(uiFont(16, true));
        painter.setPen(accent);
        painter.drawText(QRectF(x, 4.0, 160.0, 26.0),
                         Qt::AlignLeft | Qt::AlignVCenter, name);

        painter.setFont(uiFont(15, true));
        painter.setPen(kTextLight);
        painter.drawText(QRectF(sectionRight - 150.0, 6.0, 48.0, 24.0),
                         Qt::AlignRight | Qt::AlignVCenter, QStringLiteral("得分"));
        painter.setFont(uiFont(32, true));
        painter.setPen(kTextPrimary);
        painter.drawText(QRectF(sectionRight - 96.0, 0.0, 96.0, 34.0),
                         Qt::AlignRight | Qt::AlignVCenter,
                         QString::number(isP1 ? world_.scores()[0] : world_.scores()[1]));

        const double rowY = 38.0;
        const double rowH = 22.0;
        const double blockY = rowY + 3.0;
        double cursor = x;

        painter.setFont(uiFont(15, true));
        painter.setPen(kTextLight);
        painter.drawText(QRectF(cursor, rowY, 40.0, rowH),
                         Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("生命"));
        cursor += 44.0;

        const int maxHp = std::max(1, tank.maxHp);
        const double blockW = 10.0;
        const double blockGap = 3.0;
        for (int i = 0; i < maxHp; ++i) {
            const QRectF block(cursor + i * (blockW + blockGap), blockY, blockW, 16.0);
            if (i < tank.hp) {
                painter.setPen(Qt::NoPen);
                painter.setBrush(accent);
                painter.drawRoundedRect(block, 2.0, 2.0);
            } else {
                painter.setPen(QPen(accent, 1.5));
                painter.setBrush(Qt::NoBrush);
                painter.drawRoundedRect(block, 2.0, 2.0);
            }
        }
        cursor += maxHp * (blockW + blockGap) + 4.0;
        painter.setFont(uiFont(15, true));
        painter.setPen(kTextPrimary);
        painter.drawText(QRectF(cursor, rowY, 48.0, rowH),
                         Qt::AlignLeft | Qt::AlignVCenter,
                         QStringLiteral("%1/%2").arg(tank.hp).arg(tank.maxHp));
        cursor += 52.0;

        painter.setFont(uiFont(15, true));
        painter.setPen(kTextLight);
        painter.drawText(QRectF(cursor, rowY, 40.0, rowH),
                         Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("子弹"));
        cursor += 44.0;

        const double slotW = 9.0;
        for (int i = 0; i < maxActive; ++i) {
            const QRectF slot(cursor + i * (slotW + 3.0), blockY, slotW, 16.0);
            if (i < tank.activeBullets) {
                painter.setPen(Qt::NoPen);
                painter.setBrush(accent);
                painter.drawRoundedRect(slot, 3.0, 3.0);
            } else {
                painter.setPen(QPen(accent, 1.5));
                painter.setBrush(Qt::NoBrush);
                painter.drawRoundedRect(slot, 3.0, 3.0);
            }
        }
        cursor += maxActive * (slotW + 3.0) + 4.0;
        painter.setPen(kTextPrimary);
        painter.drawText(QRectF(cursor, rowY, 48.0, rowH),
                         Qt::AlignLeft | Qt::AlignVCenter,
                         QStringLiteral("%1/%2").arg(tank.activeBullets).arg(maxActive));

        if (!showChips) {
            return;
        }

        int keys[5];
        if (isP1) {
            keys[0] = controls_.p1MoveUp;
            keys[1] = controls_.p1MoveDown;
            keys[2] = controls_.p1RotateLeft;
            keys[3] = controls_.p1RotateRight;
            keys[4] = controls_.p1Fire;
        } else {
            keys[0] = controls_.p2MoveUp;
            keys[1] = controls_.p2MoveDown;
            keys[2] = controls_.p2RotateLeft;
            keys[3] = controls_.p2RotateRight;
            keys[4] = controls_.p2Fire;
        }

        const QFont chipFont = uiFont(15, true);
        painter.setFont(chipFont);
        const QFontMetrics metrics(chipFont);
        double chipX = x;
        const double chipY = 60.0;
        const double chipH = 21.0;
        for (int key : keys) {
            const QString text = keyDisplayName(key);
            const double chipW = std::max(
                26.0, static_cast<double>(metrics.horizontalAdvance(text)) + 14.0);
            const QRectF chip(chipX, chipY, chipW, chipH);
            if (key == 0) {
                painter.setPen(QPen(QColor(120, 116, 108), 1.0));
                painter.setBrush(QColor(210, 206, 196));
                painter.drawRoundedRect(chip, 5.0, 5.0);
                painter.setPen(kKeyChipUnbound);
            } else {
                painter.setPen(QPen(QColor(122, 24, 24), 1.2));
                painter.setBrush(kKeyChipFill);
                painter.drawRoundedRect(chip, 5.0, 5.0);
                painter.setPen(kKeyChipText);
            }
            painter.drawText(chip, Qt::AlignCenter, text);
            chipX += chipW + 6.0;
        }
    };

    drawSection(leftX, p1, QStringLiteral("玩家 1"), kP1Body, true, true);
    drawSection(rightX, p2, vsBot ? QStringLiteral("人机") : QStringLiteral("玩家 2"),
                kP2Body, !vsBot, false);

    const double cx = w * 0.5;
    const QString modeText = vsBot ? QStringLiteral("人机对战") : QStringLiteral("双人对战");
    const QFont modeFont = uiFont(16, true);
    painter.setFont(modeFont);
    const QFontMetrics modeMetrics(modeFont);
    const double badgeW = std::max(
        96.0, static_cast<double>(modeMetrics.horizontalAdvance(modeText)) + 24.0);
    const QRectF badge(cx - badgeW * 0.5, 5.0, badgeW, 26.0);
    painter.setPen(QPen(QColor(122, 24, 24), 1.5));
    painter.setBrush(kKeyChipFill);
    painter.drawRoundedRect(badge, 6.0, 6.0);
    painter.setPen(kKeyChipText);
    painter.drawText(badge, Qt::AlignCenter, modeText);

    painter.setFont(uiFont(26, true));
    painter.setPen(kTextPrimary);
    painter.drawText(QRectF(cx - 50.0, 32.0, 100.0, 28.0), Qt::AlignCenter,
                     QStringLiteral("VS"));

    painter.setFont(uiFont(15, true));
    painter.setPen(QColor(253, 224, 71));
    painter.drawText(QRectF(cx - 100.0, 60.0, 200.0, 22.0), Qt::AlignCenter,
                     QStringLiteral("FPS %1 · %2 ms")
                         .arg(fps_, 0, 'f', 0)
                         .arg(frameTimeMs_, 0, 'f', 0));
}
