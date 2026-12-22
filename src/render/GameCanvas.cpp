#include <QGraphicsDropShadowEffect>
#include "render/GameCanvas.h"

#include <QBrush>
#include <QColor>
#include <QFocusEvent>
#include <QFont>
#include <QFontMetrics>
#include <QFrame>
#include <QHBoxLayout>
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
const QColor kP1Body(49, 225, 213);
const QColor kP2Body(255, 169, 66);
const QColor kHudBackground(9, 16, 28, 242);
const QColor kHudBorder(45, 65, 90);
const QColor kTextPrimary(241, 245, 249);
const QColor kTextLight(203, 213, 225);
const QColor kOverlayDim(3, 7, 18, 155);
const QColor kKeyChipFill(39, 58, 79);
const QColor kKeyChipText(205, 236, 248);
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
    auto *shadow = new QGraphicsDropShadowEffect(card);
    shadow->setBlurRadius(1);
    shadow->setOffset(5, 7);
    shadow->setColor(QColor(3, 5, 12, 230));
    card->setGraphicsEffect(shadow);
    card->setObjectName(QStringLiteral("panel"));
    card->setStyleSheet(QStringLiteral(
        "#panel{background:#111928;border:2px solid #506281;border-top:5px solid #5ddfcb;}"));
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

struct CardDisplay {
    QString title;
    QString effect;
    bool cursed = false;
};

// Localized card copy. Numbers must stay in sync with applyCard() in GameState.h.
CardDisplay cardDisplay(core::CardId card)
{
    switch (card) {
    case core::CardId::SwiftTreads:
        return {QStringLiteral("迅捷履带"),
                QStringLiteral("移动速度 ×1.20，转向速度 ×1.20"), false};
    case core::CardId::HighVelocity:
        return {QStringLiteral("高速炮弹"),
                QStringLiteral("子弹速度 ×1.25"), false};
    case core::CardId::RapidFire:
        return {QStringLiteral("急速连射"),
                QStringLiteral("开火冷却 ×0.78"), false};
    case core::CardId::ExtraBounce:
        return {QStringLiteral("额外弹跳"),
                QStringLiteral("弹跳上限 +2"), false};
    case core::CardId::ExpandedMag:
        return {QStringLiteral("扩容弹匣"),
                QStringLiteral("同时在场子弹 +2"), false};
    case core::CardId::TwinBarrel:
        return {QStringLiteral("双管炮"),
                QStringLiteral("每次射出 2 发（左右各偏 0.10 弧度），开火冷却 ×1.15"), false};
    case core::CardId::WineFrenzy:
        return {QStringLiteral("酒诡·狂热"),
                QStringLiteral("开火冷却 ×0.72，子弹速度 ×1.15，理智 -30"), true};
    case core::CardId::AbyssArmor:
        return {QStringLiteral("酒诡·深渊护甲"),
                QStringLiteral("生命上限 +1，弹跳上限 +1，理智 -28"), true};
    }
    return {};
}

class DraftCardButton final : public QPushButton
{
public:
    explicit DraftCardButton(QWidget *parent)
        : QPushButton(parent)
    {
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::NoFocus);
        setMinimumSize(236, 294);
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(16, 14, 16, 14);
        layout->setSpacing(10);

        auto *topRow = new QHBoxLayout();
        topRow->setSpacing(8);
        badge_ = new QLabel(this);
        badge_->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        badge_->setFixedSize(38, 38);
        badge_->setAlignment(Qt::AlignCenter);
        badge_->setFont(uiFont(16, true));
        tag_ = new QLabel(this);
        tag_->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        tag_->setAlignment(Qt::AlignCenter);
        tag_->setFont(uiFont(15, true));
        tag_->setMinimumHeight(26);
        topRow->addWidget(badge_);
        topRow->addStretch(1);
        topRow->addWidget(tag_);
        layout->addLayout(topRow);
        layout->addSpacing(97);

        title_ = new QLabel(this);
        title_->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        title_->setAlignment(Qt::AlignCenter);
        title_->setWordWrap(true);
        title_->setFont(uiFont(22, true));
        layout->addWidget(title_);

        effect_ = new QLabel(this);
        effect_->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        effect_->setAlignment(Qt::AlignCenter);
        effect_->setWordWrap(true);
        effect_->setFont(uiFont(16, true));
        effect_->setMinimumHeight(74);
        layout->addWidget(effect_, 1);
    }

    void setCard(int index, core::CardId id)
    {
        id_ = id;
        const auto display = cardDisplay(id);
        const bool cursed = display.cursed;
        setAccessibleName(display.title + display.effect);
        update();
        badge_->setText(QString::number(index + 1));
        badge_->setStyleSheet(
            QStringLiteral(
                "background-color: %1; color: #ffffff; border:2px solid #fff1bd;border-radius:5px;"
                " font-size: 21px; font-weight: bold;")
                .arg(cursed ? QStringLiteral("#9d204b") : QStringLiteral("#0f766e")));

        tag_->setText(cursed ? QStringLiteral("酒诡") : QStringLiteral("强化"));
        tag_->setStyleSheet(
            QStringLiteral("background-color: %1; color: #ffffff; border-radius: 6px;"
                           " padding: 2px 10px; font-size: 15px; font-weight: bold;")
                .arg(cursed ? QStringLiteral("#af214b") : QStringLiteral("#134e4a")));

        title_->setText(display.title);
        title_->setStyleSheet(QStringLiteral("color: %1; background: transparent;")
            .arg(cursed ? QStringLiteral("#fce7f3") : QStringLiteral("#f0fdfa")));

        auto copy = display.effect.toHtmlEscaped();
        if (cursed) {
            const auto cost = copy.lastIndexOf(QStringLiteral("理智"));
            if (cost >= 0)
                copy = copy.left(cost) +
                       QStringLiteral("<br><b style='color:#ffac76;font-size:19px'>%1</b>")
                           .arg(copy.mid(cost));
        } else if (id == core::CardId::SwiftTreads) {
            copy.replace(QStringLiteral("，"), QStringLiteral("，<br>"));
        }
        effect_->setTextFormat(Qt::RichText);
        effect_->setText(copy);
        effect_->setStyleSheet(QStringLiteral("color: %1; background: transparent;")
            .arg(cursed ? QStringLiteral("#f5d0fe") : QStringLiteral("#cbd5e1")));
    }

  protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const bool pact = core::isCursedCard(id_);
        QColor edge(pact ? "#e9b86b" : "#5cded1"), ink("#080b18");
        QRect panel = rect().adjusted(3, 3, -4, -7);
        p.fillRect(panel.translated(0, 5), ink);
        p.setBrush(QColor(pact ? "#2a1426" : "#102532"));
        p.setPen(QPen(underMouse() ? QColor("#fff3b0") : edge, underMouse() ? 4 : 2));
        p.drawRect(panel);
        p.setClipRect(panel.adjusted(3, 3, -3, -3));
        QPoint center(width() / 2, 90 + (isDown() ? 3 : 0));
        QRadialGradient halo(center, 152);
        halo.setColorAt(0, QColor(pact ? "#e44473" : "#1c9299"));
        halo.setColorAt(1, QColor(pact ? "#29132c" : "#112034"));
        p.fillRect(QRect(0, 0, width(), 151), halo);
        p.save();
        p.setClipRect(QRect(7, 7, width() - 14, 144));
        p.translate(center);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 240, 181, 24));
        for (int i = 0; i < 24; ++i) {
            p.rotate(15);
            p.drawPolygon(QPolygon{{0, 0}, {-8, 215}, {i % 3 ? 12 : 30, 215}});
        }
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(edge, 1, Qt::DashLine));
        p.drawEllipse(QPoint(), 54, 54);
        p.setPen(QPen(ink, 4, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
        p.setBrush(edge);
        using Id = core::CardId;
        switch (id_) {
        case Id::WineFrenzy:
            p.drawPolygon(QPolygon{{-29, -30},
                                   {29, -30},
                                   {22, -2},
                                   {4, 12},
                                   {4, 32},
                                   {19, 37},
                                   {19, 41},
                                   {-19, 41},
                                   {-19, 37},
                                   {-4, 32},
                                   {-4, 12},
                                   {-22, -2}});
            p.setBrush(QColor("#ad174b"));
            p.drawPolygon(QPolygon{{-22, -20}, {22, -20}, {16, -4}, {0, 6}, {-16, -4}});
            p.fillRect(-14, -17, 7, 10, Qt::white);
            break;
        case Id::AbyssArmor:
            p.drawPolygon(QPolygon{{-36, -25}, {0, -40}, {36, -25}, {29, 14}, {0, 43}, {-29, 14}});
            p.setBrush(QColor("#601938"));
            p.drawPolygon(QPolygon{{-26, -19}, {0, -28}, {26, -19}, {21, 11}, {0, 31}, {-21, 11}});
            p.setBrush(QColor("#ff7195"));
            p.drawPolygon(QPolygon{{-18, -1}, {0, -13}, {18, -1}, {0, 11}});
            p.setBrush(ink);
            p.drawEllipse(QPoint(0, -1), 4, 9);
            break;
        case Id::SwiftTreads:
            p.rotate(-16);
            p.drawRoundedRect(-46, -15, 92, 36, 16, 16);
            for (int x : {-26, 0, 26})
                p.drawEllipse(QPoint(x, 3), 9, 9);
            for (int x : {-36, -13, 10})
                p.fillRect(x, -26, 15, 5, Qt::white);
            break;
        case Id::ExtraBounce:
            p.setPen(QPen(edge, 7));
            p.drawPolyline(QPolygon{{-44, 26}, {-13, -28}, {13, 23}, {39, -15}});
            p.fillRect(-35, -39, 44, 5, Qt::white);
            p.fillRect(-5, 32, 42, 5, Qt::white);
            p.drawEllipse(QPoint(39, -15), 6, 6);
            break;
        default: {
            const int n = id_ == Id::TwinBarrel ? 2 : id_ == Id::HighVelocity ? 1 : 3;
            p.rotate(id_ == Id::ExpandedMag ? 0 : 35);
            for (int j = 0; j < n; ++j) {
                p.save();
                p.translate(24 * j - 12 * (n - 1), 0);
                if (id_ == Id::TwinBarrel) {
                    p.drawRect(-8, -30, 16, 66);
                    p.drawRect(-10, -37, 20, 14);
                } else {
                    p.drawPolygon(QPolygon{{-10, 25}, {-10, -15}, {0, -33}, {10, -15}, {10, 25}});
                    p.fillRect(-9, 12, 18, 10, QColor("#ffbb57"));
                }
                p.fillRect(-6, -14, 4, 24, Qt::white);
                if (id_ == Id::RapidFire || n == 1)
                    p.fillRect(-2, 29, 4, 16, edge);
                p.restore();
            }
        }
        }
        p.restore();
        p.fillRect(6, 150, width() - 12, 2, edge);
    }

private:
  core::CardId id_ = core::CardId::SwiftTreads;
  QLabel *badge_ = nullptr;
  QLabel *tag_ = nullptr;
  QLabel *title_ = nullptr;
  QLabel *effect_ = nullptr;
};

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
        fx_ = {};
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
        advanceAfterRound();
    });
    connect(outcomeMenuButton, &QPushButton::clicked, this, [this]() {
        emit returnToMenuRequested();
        setFocus(Qt::OtherFocusReason);
    });

    // 3-pick-1 draft overlay shown between rounds in Feast mode.
    draftCard_ = createOverlayCard(this);
    draftCard_->setObjectName(QStringLiteral("draftCard"));
    auto *draftLayout = new QVBoxLayout(draftCard_);
    draftLayout->setContentsMargins(28, 24, 28, 24);
    draftLayout->setSpacing(16);

    draftTitle_ = new QLabel(QStringLiteral("玩家 1 选择追赶强化"), draftCard_);
    draftTitle_->setAlignment(Qt::AlignCenter);
    draftTitle_->setFont(uiFont(30, true));
    QPalette draftTitlePalette = draftTitle_->palette();
    draftTitlePalette.setColor(QPalette::WindowText, QColor(245, 235, 255));
    draftTitle_->setPalette(draftTitlePalette);
    draftLayout->addWidget(draftTitle_);

    auto *draftNote = new QLabel(QStringLiteral("理智低于 60 时开火触发后座位移"), draftCard_);
    draftNote->setAlignment(Qt::AlignCenter);
    draftNote->setFont(uiFont(15, true));
    draftNote->setWordWrap(true);
    QPalette draftNotePalette = draftNote->palette();
    draftNotePalette.setColor(QPalette::WindowText, QColor(148, 163, 184));
    draftNote->setPalette(draftNotePalette);
    draftLayout->addWidget(draftNote);

    auto *draftRow = new QHBoxLayout();
    draftRow->setSpacing(16);
    for (int i = 0; i < 3; ++i) {
        auto *button = new DraftCardButton(draftCard_);
        draftButtons_[i] = button;
        draftRow->addWidget(button, 1);
        connect(button, &QPushButton::clicked, this, [this, i]() { chooseDraftCard(i); });
    }
    draftLayout->addLayout(draftRow);

    draftSkipButton_ = makeOverlayButton(QStringLiteral("跳过强化"), draftCard_);
    draftSkipButton_->setMinimumWidth(200);
    connect(draftSkipButton_, &QPushButton::clicked, this, [this]() { skipPendingDraft(); });
    draftLayout->addWidget(draftSkipButton_, 0, Qt::AlignHCenter);
    draftCard_->setFixedWidth(860);

    updateOverlayGeometry();
    updateOverlayCards();
}

void GameCanvas::setMode(core::GameMode mode)
{
    hideDraftOverlay();
    fx_ = {};
    world_.setMode(mode);
    heldKeys_.clear();
    mouseLeftDown_ = false;
    accumulatorSeconds_ = 0.0;
    updateOverlayCards();
    update();
}

void GameCanvas::setRuleSet(core::RuleSet ruleSet)
{
    hideDraftOverlay();
    fx_ = {};
    world_.setRuleSet(ruleSet);
    heldKeys_.clear();
    mouseLeftDown_ = false;
    accumulatorSeconds_ = 0.0;
    updateOverlayCards();
    update();
}

void GameCanvas::dismissDraftOverlay()
{
    fx_ = {};
    hideDraftOverlay();
    updateOverlayCards();
    update();
}

void GameCanvas::applySettings(const ControlSettings &settings, int fireCooldownMs,
                               int tankMaxHp)
{
    hideDraftOverlay();
    controls_ = settings;
    world_.updateRules(static_cast<float>(fireCooldownMs) / 1000.0f, tankMaxHp);
    fx_ = {};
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
    painter.save();
    painter.setClipRect(QRect(0, int(kHudHeight), width(), height() - int(kHudHeight)));
    painter.translate(17 * fx_.shake * sin(fx_.time * 119), 14 * fx_.shake * cos(fx_.time * 146));
    painter.drawPixmap(0, 0, mazeCache_);
    painter.setPen(Qt::NoPen);
    for (const auto &m : fx_.scars) {
        const auto c = worldToScreen(m.point);
        const double radius = 18 * mazeScale_;
        QRadialGradient stain(c, radius);
        stain.setColorAt(0, QColor(2, 2, 6, int(17 * m.life)));
        stain.setColorAt(.68, QColor(5, 3, 6, int(10 * m.life)));
        stain.setColorAt(1, Qt::transparent);
        painter.setBrush(stain);
        painter.drawEllipse(c, radius, radius);
    }
    drawSanityEdgeTint(painter);

    drawTank(painter, world_.tank(core::PlayerId::Player1));
    drawTank(painter, world_.tank(core::PlayerId::Player2));
    for (const core::Bullet &bullet : world_.bullets()) {
        drawBullet(painter, bullet);
    }
    drawExplosions(painter);
    painter.restore();
    drawHud(painter);

    if (world_.paused() || world_.hasPendingDraft() ||
        world_.roundOutcome() != core::RoundOutcome::None) {
        painter.fillRect(rect(), kOverlayDim);
    }
}

void GameCanvas::keyPressEvent(QKeyEvent *event)
{
    if (event->isAutoRepeat()) {
        event->accept();
        return;
    }

    if (draftCard_ && draftCard_->isVisible()) {
        if (event->key() >= Qt::Key_1 && event->key() <= Qt::Key_3) {
            chooseDraftCard(event->key() - Qt::Key_1);
            event->accept();
            return;
        }
        if (event->key() == Qt::Key_R) {
            hideDraftOverlay();
            fx_ = {};
            world_.resetRound();
            updateOverlayCards();
            update();
            event->accept();
            return;
        }
        if (event->key() == Qt::Key_F10) {
            hideDraftOverlay();
            emit returnToMenuRequested();
            event->accept();
            return;
        }
        // Enter/Space/Esc and gameplay keys are inert while choosing a card.
        event->accept();
        return;
    }

    if (event->key() == Qt::Key_F1) {
        hideDraftOverlay();
        fx_ = {};
        world_.setMode(core::GameMode::VsBot);
        accumulatorSeconds_ = 0.0;
        updateOverlayCards();
        update();
        event->accept();
        return;
    }

    if (event->key() == Qt::Key_F2) {
        hideDraftOverlay();
        fx_ = {};
        world_.setMode(core::GameMode::Local2P);
        accumulatorSeconds_ = 0.0;
        updateOverlayCards();
        update();
        event->accept();
        return;
    }

    if (event->key() == Qt::Key_F10) {
        hideDraftOverlay();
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
        hideDraftOverlay();
        fx_ = {};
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
            advanceAfterRound();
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
    if (draftCard_ && draftCard_->isVisible()) {
        event->accept();
        return;
    }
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
    if (isVisible() && !world_.paused() && !world_.hasPendingDraft()
        && world_.roundOutcome() == core::RoundOutcome::None) {
        world_.togglePause();
        updateOverlayCards();
    }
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
    const bool drafting = draftCard_ && draftCard_->isVisible();
    if (!isVisible() || world_.paused() || drafting || world_.hasPendingDraft()
        || world_.roundOutcome() != core::RoundOutcome::None) {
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

    if ((draftCard_ && draftCard_->isVisible()) || world_.hasPendingDraft()
        || world_.roundOutcome() != core::RoundOutcome::None) {
        return input;
    }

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
    if (world_.roundOutcome() != core::RoundOutcome::None || world_.hasPendingDraft()
        || (draftCard_ && draftCard_->isVisible())) {
        return;
    }
    const core::PlayerInput p1 = playerInput(core::PlayerId::Player1);
    const core::PlayerInput p2 = playerInput(core::PlayerId::Player2);
    const auto &a = world_.tank(core::PlayerId::Player1);
    const auto &b = world_.tank(core::PlayerId::Player2);
    const double before[]{a.fireCooldownSec, b.fireCooldownSec};
    world_.step(fixedDt, p1, p2);
    if (!isVisible())
        return;
    fx_.time += fixedDt;
    fx_.shake = std::max(0., fx_.shake - fixedDt);
    for (int i = 0; i < 2; ++i) {
        auto &kick = fx_.recoil[i];
        kick = (i ? b : a).fireCooldownSec > before[i] ? .12 : std::max(0., kick - fixedDt);
    }
    auto &marks = fx_.scars;
    for (auto &m : marks)
        m.life -= fixedDt;
    marks.erase(
        std::remove_if(marks.begin(), marks.end(), [](const Scorch &m) { return m.life <= 0; }),
        marks.end());
    // The core ages existing blasts before creating new ones at age zero.
    for (const auto &e : world_.explosions())
        if (e.ageSeconds == 0) {
            marks.push_back({e.position, 10.});
            fx_.shake = .19;
        }
}

void GameCanvas::updateOverlayCards()
{
    if (!pauseCard_ || !outcomeCard_) {
        return;
    }

    if (draftCard_ && draftCard_->isVisible() && !world_.hasPendingDraft()) {
        hideDraftOverlay();
    }
    const bool drafting = draftCard_ && draftCard_->isVisible();

    const bool paused = world_.paused();
    const core::RoundOutcome outcome = world_.roundOutcome();
    const bool hasOutcome = outcome != core::RoundOutcome::None;

    pauseCard_->setVisible(paused && !drafting);
    outcomeCard_->setVisible(!paused && hasOutcome && !drafting);

    if (!paused && hasOutcome && !drafting) {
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
            color = world_.mode() == core::GameMode::VsBot ? QColor("#ff6073") : kP2Body;
            break;
        case core::RoundOutcome::Draw:
            title = QStringLiteral("平局");
            break;
        case core::RoundOutcome::None:
            break;
        }
        outcomeTitle_->setText(title);
        const auto style = QStringLiteral("color:%1").arg(color.name());
        if (outcomeTitle_->styleSheet() != style)
            outcomeTitle_->setStyleSheet(style);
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
    place(draftCard_);
}

void GameCanvas::showDraftOverlay()
{
    if (!draftCard_ || !draftTitle_ || !world_.hasPendingDraft()) {
        hideDraftOverlay();
        return;
    }

    heldKeys_.clear();
    mouseLeftDown_ = false;
    accumulatorSeconds_ = 0.0;

    const bool winnerPact = world_.draftStage() == core::DraftStage::WinnerPact;
    draftCard_->setStyleSheet(winnerPact
                                  ? QStringLiteral("#draftCard{background:#190e20;border:2px solid "
                                                   "#deb274;border-top:5px solid #eb587b;}")
                                  : QStringLiteral("#draftCard{background:#0f1928;border:2px solid "
                                                   "#4a7789;border-top:5px solid #60ead6;}"));
    const QString playerName = world_.pendingDraftPlayer() == core::PlayerId::Player1
        ? QStringLiteral("玩家 1")
        : QStringLiteral("玩家 2");
    draftTitle_->setText(winnerPact
        ? QStringLiteral("%1 酒诡加码？").arg(playerName)
        : QStringLiteral("%1 选择追赶强化").arg(playerName));
    if (draftSkipButton_) {
        draftSkipButton_->setText(winnerPact
            ? QStringLiteral("保持理智（跳过）")
            : QStringLiteral("跳过强化"));
    }

    const std::vector<core::CardId> &choices = world_.draftChoices();
    for (int i = 0; i < 3; ++i) {
        auto *button = static_cast<DraftCardButton *>(draftButtons_[i]);
        if (button == nullptr) {
            continue;
        }
        if (static_cast<std::size_t>(i) < choices.size()) {
            button->setCard(i, choices[static_cast<std::size_t>(i)]);
            button->show();
        } else {
            button->hide();
        }
    }

    draftCard_->adjustSize();
    updateOverlayGeometry();
    draftCard_->show();
    draftCard_->raise();
    updateOverlayCards();
    update();
}

void GameCanvas::hideDraftOverlay()
{
    if (draftCard_) {
        draftCard_->hide();
    }
    heldKeys_.clear();
    mouseLeftDown_ = false;
    accumulatorSeconds_ = 0.0;
}

void GameCanvas::chooseDraftCard(int index)
{
    if (!world_.hasPendingDraft()) {
        hideDraftOverlay();
        return;
    }
    const std::vector<core::CardId> &choices = world_.draftChoices();
    if (index < 0 || static_cast<std::size_t>(index) >= choices.size()) {
        return;
    }
    if (!world_.selectDraftCard(choices[static_cast<std::size_t>(index)])) {
        return;
    }
    if (world_.hasPendingDraft()) {
        // Scheme B Local2P: LoserNormal -> WinnerPact refreshes in place.
        showDraftOverlay();
        setFocus(Qt::OtherFocusReason);
        return;
    }
    fx_ = {};
    hideDraftOverlay();
    updateOverlayCards();
    update();
    setFocus(Qt::OtherFocusReason);
}

void GameCanvas::skipPendingDraft()
{
    if (!world_.hasPendingDraft()) {
        hideDraftOverlay();
        return;
    }
    if (!world_.skipDraft()) {
        return;
    }
    if (world_.hasPendingDraft()) {
        // Scheme B Local2P: LoserNormal -> WinnerPact refreshes in place.
        showDraftOverlay();
        setFocus(Qt::OtherFocusReason);
        return;
    }
    fx_ = {};
    hideDraftOverlay();
    updateOverlayCards();
    update();
    setFocus(Qt::OtherFocusReason);
}

void GameCanvas::advanceAfterRound()
{
    if (world_.roundOutcome() == core::RoundOutcome::None) {
        return;
    }
    if (world_.hasPendingDraft()) {
        // Do not resetRound here: the pending 3-pick-1 draft needs the locked
        // round and its choices first.
        showDraftOverlay();
        setFocus(Qt::OtherFocusReason);
        return;
    }
    fx_ = {};
    world_.resetRound();
    accumulatorSeconds_ = 0.0;
    heldKeys_.clear();
    mouseLeftDown_ = false;
    updateOverlayCards();
    update();
    setFocus(Qt::OtherFocusReason);
}

bool GameCanvas::mazeCacheCurrent() const
{
    if (mazeCache_.isNull() || mazeCache_.size() != size() * devicePixelRatioF() ||
        mazeCache_.devicePixelRatio() != devicePixelRatioF() || cachedRules_ != world_.ruleSet()) {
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

    mazeCache_ = QPixmap(size() * devicePixelRatioF());
    mazeCache_.setDevicePixelRatio(devicePixelRatioF());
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
    const bool feast = world_.ruleSet() == core::RuleSet::Feast;
    cachedRules_ = world_.ruleSet();
    QColor trim(feast ? "#e3af66" : "#54d4d5");
    painter.setPen(QPen(trim.darker(190), 2));
    painter.drawRect(field.adjusted(-7, -7, 7, 7));
    for (int sx : {-1, 1})
        for (int sy : {-1, 1}) {
            QPointF c = field.center() +
                        QPointF(sx * (field.width() / 2 + 7), sy * (field.height() / 2 + 7));
            painter.setPen(QPen(trim, 4));
            painter.drawLine(c, c - QPointF(sx * 24, 0));
            painter.drawLine(c, c - QPointF(0, sy * 24));
        }
    painter.setClipRect(field);
    painter.translate(mazeOffset_);
    painter.scale(mazeScale_, mazeScale_);
    const double tile = world_.config().mazeCellSize / 2;
    quint32 seed = maze.seed();
    auto sample = [&]() {
        seed = seed * 1664525u + 1013904223u;
        return double(seed >> 8) / 16777216.;
    };
    for (double y = 0; y < worldHeight; y += tile)
        for (double x = 0; x < worldWidth; x += tile) {
            QColor base = feast ? QColor("#2b1c32") : kPlayfield;
            painter.fillRect(QRectF(x, y, tile, tile), base.lighter(98 + int(sample() * 19)));
            painter.setPen(QPen(QColor(0, 0, 0, 95), 1));
            painter.drawLine(QPointF(x, y + tile), QPointF(x, y));
            painter.drawLine(QPointF(x, y), QPointF(x + tile, y));
            painter.setPen(QColor(218, 238, 248, 27));
            painter.drawLine(QPointF(x + 1, y + 1), QPointF(x + tile - 1, y + 1));
            painter.drawLine(QPointF(x + 1, y + 1), QPointF(x + 1, y + tile - 1));
            painter.fillRect(QRectF(x + 4, y + 4, 2, 2), QColor(215, 230, 255, 45));
            for (int j = 0; j < 21; ++j) {
                QPointF a(x + tile * sample(), y + tile * sample());
                painter.drawLine(a, a + QPointF(j ? 0.6 : 5, j ? 0 : -2));
            }
        }
    if (feast) {
        painter.save();
        painter.translate(worldWidth / 2, worldHeight / 2);
        painter.setPen(QPen(QColor(255, 164, 112, 48), 2));
        for (int r : {94, 154, 162})
            painter.drawEllipse(QPoint(), r, r);
        for (int i = 0; i < 12; ++i) {
            painter.drawLine(0, 136, 0, 154);
            painter.drawLine(0, 135, 117, -67);
            painter.drawEllipse(QPoint(0, 119), 5, 5);
            painter.rotate(30);
        }
        painter.restore();
    }
    QColor face(feast ? "#986278" : "#66829b");
    QColor lip(feast ? "#f5bd8c" : "#c0deec");
    for (const auto &a : maze.walls())
        painter.fillRect(QRectF(a.x + 3, a.y + 4, a.w, a.h), QColor(0, 0, 0, 130));
    for (const auto &a : maze.walls()) {
        const QRectF wall(a.x, a.y, a.w, a.h);
        painter.fillRect(wall, face.darker(215));
        painter.fillRect(wall.adjusted(0, 0, -1, -2), face);
        painter.setPen(QPen(lip, 1.2));
        painter.drawLine(wall.topLeft(), wall.topRight());
        painter.drawLine(wall.topLeft(), wall.bottomLeft());
        const bool horizontal = a.w > a.h;
        const double len = std::max(a.w, a.h);
        for (double t = 3; t < len; t += 22) {
            painter.setPen(QPen(face.darker(175), 1.2));
            if (horizontal)
                painter.drawLine(QPointF(a.x + t, a.y + 1), QPointF(a.x + t, a.y + a.h - 1));
            else
                painter.drawLine(QPointF(a.x + 1, a.y + t), QPointF(a.x + a.w - 1, a.y + t));
        }
        painter.setPen(QPen(lip, 1.5));
        if (horizontal)
            painter.drawLine(wall.topRight(), wall.bottomRight());
        else
            painter.drawLine(wall.bottomLeft(), wall.bottomRight());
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
    const bool bot = !isPlayer1 && world_.mode() == core::GameMode::VsBot;
    const QColor c = isPlayer1 ? kP1Body : bot ? QColor("#ff5367") : kP2Body;
    const QColor ink("#080f1c");
    const double kick = fx_.recoil[isPlayer1 ? 0 : 1] / 0.12;
    painter.save();
    painter.translate(worldToScreen(tank.pos));
    painter.scale(mazeScale_, mazeScale_);
    painter.setPen(Qt::NoPen);
    for (int i = 0; i < 3; ++i) {
        painter.setBrush(QColor(0, 0, 0, 58));
        painter.drawEllipse(QPointF(1, 2), 16. - i, 16. - i);
    }
    painter.rotate(tank.angle * 180 / kPi);
    painter.setPen(QPen(ink, 1.6));
    for (int side : {-1, 1}) {
        painter.setBrush(c.darker(220));
        painter.drawRoundedRect(QRectF(-10, side * 10 - 3, 20, 6), 2, 2);
        for (int x = -8; x <= 8; x += 4)
            painter.fillRect(x, side * 10 - 2, 2, 4, c.lighter(125));
    }
    painter.setBrush(c);
    painter.drawPolygon(
        QPolygonF{{-13, -6}, {-8, -9}, {7, -9}, {14, -4}, {14, 4}, {7, 9}, {-8, 9}, {-13, 6}});
    painter.fillRect(-10, -7, 17, 2, c.lighter(150));
    painter.fillRect(-10, 5, 17, 2, c.darker(155));
    for (int y : {-4, 1})
        painter.fillRect(-12, y, 4, 3, ink);
    if (bot)
        for (int y : {-4, 0, 4})
            painter.fillRect(-11, y, 2, 2, QColor("#ffc552"));
    painter.save();
    painter.translate(-3 * kick * kick, 0);
    painter.setBrush(c.darker(132));
    painter.drawRect(QRectF(6, -3, 16, 6));
    painter.fillRect(8, -2, 13, 2, c.lighter(155));
    painter.fillRect(19, -4, 5, 8, ink);
    painter.fillRect(20, -3, 3, 6, c);
    painter.fillRect(23, -2, 1, 4, Qt::white);
    if (kick > .48) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(255, 209, 83, int(255 * kick)));
        painter.drawPolygon(QPolygonF{{24, 0}, {30, -7}, {29, -2}, {41, 0}, {29, 2}, {30, 7}});
        painter.setBrush(Qt::white);
        painter.drawEllipse(QPointF(27, 0), 5, 2);
    }
    painter.restore();
    painter.setBrush(c.darker(145));
    if (isPlayer1)
        painter.drawEllipse(QPointF(), 7, 7);
    else if (bot)
        painter.drawPolygon(QPolygonF{{-8, 0}, {-4, -7}, {5, -7}, {9, 0}, {5, 7}, {-4, 7}});
    else
        painter.drawRoundedRect(QRectF(-7, -7, 15, 14), 3, 3);
    painter.setBrush(bot ? ink : c.lighter(128));
    painter.drawEllipse(QPointF(-1, -1), 4, 4);
    if (bot)
        painter.fillRect(-2, -2, 6, 3, QColor("#ff6677"));
    else
        painter.fillRect(-3, -4, 4, 2, Qt::white);
    painter.restore();
}

void GameCanvas::drawBullet(QPainter &painter, const core::Bullet &bullet) const
{
    if (!bullet.alive) {
        return;
    }

    const bool fromPlayer1 = bullet.ownerId == world_.tank(core::PlayerId::Player1).id;
    QColor color = fromPlayer1                              ? kP1Body
                   : world_.mode() == core::GameMode::VsBot ? QColor("#ff5066")
                                                            : kP2Body;
    QPointF c = worldToScreen(bullet.pos);
    double r = bullet.radius * mazeScale_;
    QPointF v(bullet.vel.x, bullet.vel.y);
    QPointF tail = c - v * (r * 4 / std::max(1., std::hypot(v.x(), v.y())));
    QLinearGradient trail(c, tail);
    trail.setColorAt(0, color);
    trail.setColorAt(1, Qt::transparent);
    painter.setPen(QPen(QBrush(trail), r * 1.3));
    painter.drawLine(c, tail);
    painter.setPen(Qt::NoPen);
    QRadialGradient glow(c, r * 2.6);
    glow.setColorAt(0, Qt::white);
    glow.setColorAt(.36, color);
    glow.setColorAt(1, Qt::transparent);
    painter.setBrush(glow);
    painter.drawEllipse(c, r * 2.6, r * 2.6);
    painter.setBrush(Qt::white);
    painter.drawEllipse(c, r * .7, r * .7);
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

        auto c = worldToScreen(explosion.position);
        painter.save();
        painter.translate(c);
        painter.setPen(QPen(QColor(255, 134, 44, alpha), 3));
        painter.setBrush(Qt::NoBrush);
        painter.drawEllipse(QPointF(), radius, radius);
        painter.setBrush(QColor(255, 247, 184, int(255 * std::max(0., 1 - 3 * progress))));
        painter.setPen(Qt::NoPen);
        painter.drawEllipse(QPointF(), radius * .95, radius * .95);
        for (int i = 0; i < 13; ++i) {
            painter.rotate(360. / 13);
            painter.setPen(QPen(QColor(255, 212, 98, alpha), 2));
            painter.drawLine(QPointF(radius * .75, 0), QPointF(radius * (1.3 + (i % 3) * .26), 0));
        }
        painter.restore();
    }
}

void GameCanvas::drawSanityEdgeTint(QPainter &painter) const
{
    if (world_.ruleSet() != core::RuleSet::Feast) {
        return;
    }

    float maxDistortion = 0.0f;
    for (core::PlayerId id : {core::PlayerId::Player1, core::PlayerId::Player2}) {
        if (world_.tank(id).alive) {
            maxDistortion = std::max(maxDistortion, world_.distortionLevel(id));
        }
    }
    if (!(maxDistortion > 0.0f)) {
        return;
    }

    const double fieldWidth = world_.maze().worldWidth() * mazeScale_;
    const double fieldHeight = world_.maze().worldHeight() * mazeScale_;
    if (!(fieldWidth > 0.0) || !(fieldHeight > 0.0)) {
        return;
    }
    const QRectF field(mazeOffset_.x(), mazeOffset_.y(), fieldWidth, fieldHeight);
    painter.save();
    painter.setClipRect(field);
    const double pulse = .86 + .14 * sin(fx_.time * 5);
    QColor tint(155, 28, 99, int(144 * maxDistortion * pulse));
    for (int i = 0; i < 4; ++i) {
        bool horizontal = i < 2;
        QPointF edge = i % 2 ? field.bottomRight() : field.topLeft();
        QPointF dir = horizontal ? QPointF(0, 42) : QPointF(42, 0);
        QLinearGradient fade(edge, edge + dir * (i % 2 ? -1 : 1));
        fade.setColorAt(0, tint);
        fade.setColorAt(1, Qt::transparent);
        painter.fillRect(field, fade);
    }
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(QColor(255, 65, 127, int(255 * maxDistortion * pulse)), 4));
    painter.drawRect(field);
    painter.restore();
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

    const double margin = 18.0;
    const double centerWidth = 220.0;
    painter.setPen(QPen(kHudBorder, 1));
    painter.setBrush(QColor("#101b2c"));
    painter.drawRoundedRect(QRectF(w / 2 - 96, 1, 192, h - 2), 5, 5);
    const double sectionWidth = std::max(220.0, (w - centerWidth) * 0.5 - margin);
    const double leftX = margin;
    const double rightX = w - margin - sectionWidth;

    auto drawSection = [&](double x, const core::Tank &tank, const QString &name,
                           const QColor &accent, bool showChips, bool isP1) {
        const double sectionRight = x + sectionWidth;
        const auto player = isP1 ? core::PlayerId::Player1 : core::PlayerId::Player2;
        const int maxActive = std::max(1, world_.config().maxActiveBullets +
                                              world_.playerModifiers(player).bonusMaxBullets);
        QLinearGradient plate(0, 0, 0, h);
        plate.setColorAt(0, QColor("#223449"));
        plate.setColorAt(1, QColor("#101927"));
        painter.setPen(QPen(kHudBorder, 1));
        painter.setBrush(plate);
        painter.drawRect(QRectF(x - 9, 1, sectionWidth + 16, h - 2));
        painter.fillRect(QRectF(x - 10, 2, 4, h - 4), accent);
        painter.fillRect(QRectF(x, 2, sectionWidth * .37, 2), accent);

        painter.setFont(uiFont(16, true));
        painter.setPen(accent);
        painter.drawText(QRectF(x, 4.0, 160.0, 26.0),
                         Qt::AlignLeft | Qt::AlignVCenter, name);

        if (world_.ruleSet() == core::RuleSet::Feast) {
            const core::PlayerId pid =
                isP1 ? core::PlayerId::Player1 : core::PlayerId::Player2;
            const int sanity = world_.playerSanity(pid);
            const QString sanityText = QStringLiteral("理智 %1").arg(sanity);
            const QFont sanityFont = uiFont(15, true);
            painter.setFont(sanityFont);
            const QFontMetrics sanityMetrics(sanityFont);
            const double sanityW =
                static_cast<double>(sanityMetrics.horizontalAdvance(sanityText)) + 20.0;
            const QRectF sanityBadge(x + 92.0, 5.0, sanityW, 22.0);
            QColor fill("#392639");
            QColor border("#b28b5b");
            QColor textColor("#ffdf99");
            if (sanity < 30) {
                fill = QColor(76, 20, 52);
                border = QColor(219, 39, 119);
                textColor = QColor(253, 164, 175);
            } else if (sanity < 60) {
                fill = QColor(66, 46, 14);
                border = QColor(217, 119, 6);
                textColor = QColor(253, 224, 71);
            }
            painter.setPen(QPen(border, 1.2));
            painter.setBrush(fill);
            painter.drawRoundedRect(sanityBadge, 11.0, 11.0);
            painter.setPen(textColor);
            painter.drawText(sanityBadge, Qt::AlignCenter, sanityText);
        }

        painter.setFont(uiFont(15, true));
        painter.setPen(kTextLight);
        painter.drawText(QRectF(sectionRight - 150.0, 6.0, 48.0, 24.0),
                         Qt::AlignRight | Qt::AlignVCenter, QStringLiteral("得分"));
        painter.setFont(uiFont(32, true));
        painter.setPen(kTextPrimary);
        painter.drawText(QRectF(sectionRight - 96.0, 0.0, 96.0, 34.0),
                         Qt::AlignRight | Qt::AlignVCenter,
                         QString::number(isP1 ? world_.scores()[0] : world_.scores()[1]));

        const double rowY = 33.0;
        const double rowH = 22.0;
        const double blockY = rowY + 3.0;
        double cursor = x;

        painter.setFont(uiFont(15, true));
        painter.setPen(kTextLight);
        painter.drawText(QRectF(cursor, rowY, 40.0, rowH),
                         Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("生命"));
        cursor += 44.0;

        const int maxHp = std::max(1, tank.maxHp);
        const double blockW = std::min(16., (sectionWidth - 202) * .56 / maxHp - 3);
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

        const double slotW = std::min(10., (sectionWidth - 202) * .44 / maxActive - 3);
        for (int i = 0; i < maxActive; ++i) {
            const QRectF slot(cursor + i * (slotW + 3.0), blockY, slotW, 16.0);
            if (i < tank.activeBullets) {
                painter.setPen(Qt::NoPen);
                painter.setBrush(accent);
                painter.fillRect(slot.adjusted(-2, -2, 2, 2),
                                 QColor(accent.red(), accent.green(), accent.blue(), 48));
                painter.drawRoundedRect(slot, 3.0, 3.0);
                painter.fillRect(slot.adjusted(1, 2, -1, -11), Qt::white);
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
        const double chipY = 58.0;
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
                painter.setPen(QPen(QColor(92, 134, 155), 1.2));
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
                vsBot ? QColor("#ff6073") : kP2Body, !vsBot, false);

    const double cx = w * 0.5;
    const QString modeText = vsBot ? QStringLiteral("人机对战") : QStringLiteral("双人对战");
    const bool feast = world_.ruleSet() == core::RuleSet::Feast;
    const QFont modeFont = uiFont(16, true);
    painter.setFont(modeFont);
    const QFontMetrics modeMetrics(modeFont);
    const double badgeW = std::max(
        96.0, static_cast<double>(modeMetrics.horizontalAdvance(modeText)) + 24.0);
    double badgeLeft = cx - badgeW * 0.5;
    double pillW = 0.0;
    if (feast) {
        const QFont pillFont = uiFont(15, true);
        const QFontMetrics pillMetrics(pillFont);
        pillW = static_cast<double>(
                    pillMetrics.horizontalAdvance(QStringLiteral("狂宴"))) + 24.0;
        badgeLeft = cx - (badgeW + 6.0 + pillW) * 0.5;
    }
    const QRectF badge(badgeLeft, 5.0, badgeW, 26.0);
    painter.setPen(QPen(QColor(92, 134, 155), 1.5));
    painter.setBrush(kKeyChipFill);
    painter.drawRoundedRect(badge, 6.0, 6.0);
    painter.setPen(kKeyChipText);
    painter.drawText(badge, Qt::AlignCenter, modeText);

    if (feast) {
        const QRectF pill(badgeLeft + badgeW + 6.0, 5.0, pillW, 26.0);
        painter.setPen(QPen(QColor(234, 176, 98), 1.5));
        painter.setBrush(QColor(122, 34, 68));
        painter.drawRoundedRect(pill, 13.0, 13.0);
        painter.setFont(uiFont(15, true));
        painter.setPen(QColor(245, 235, 255));
        painter.drawText(pill, Qt::AlignCenter, QStringLiteral("狂宴"));
    }

    painter.setFont(uiFont(26, true));
    painter.setPen(kTextPrimary);
    painter.drawText(QRectF(cx - 50.0, 32.0, 100.0, 28.0), Qt::AlignCenter,
                     QStringLiteral("VS"));

    painter.setFont(uiFont(15, true));
    painter.setPen(QColor("#abc5d6"));
    painter.drawText(QRectF(cx - 100.0, 60.0, 200.0, 22.0), Qt::AlignCenter,
                     QStringLiteral("FPS %1 · %2 ms")
                         .arg(fps_, 0, 'f', 0)
                         .arg(frameTimeMs_, 0, 'f', 0));
}
