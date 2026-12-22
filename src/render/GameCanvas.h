#pragma once

#include <QElapsedTimer>
#include <QPointF>
#include <QPixmap>
#include <QSet>
#include <QTimer>
#include <QWidget>

#include <cstdint>
#include <vector>

#include "core/GameWorld.h"
#include "ui/ControlSettings.h"

class QFocusEvent;
class QKeyEvent;
class QLabel;
class QMouseEvent;
class QPainter;
class QPaintEvent;
class QPushButton;
class QResizeEvent;

class GameCanvas final : public QWidget
{
    Q_OBJECT

public:
    explicit GameCanvas(QWidget *parent = nullptr);

    void setMode(tank::core::GameMode mode);
    void setRuleSet(tank::core::RuleSet ruleSet);
    void applySettings(const ControlSettings &settings, int fireCooldownMs, int tankMaxHp);
    void dismissDraftOverlay();

signals:
    void returnToMenuRequested();

protected:
    void paintEvent(QPaintEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void keyReleaseEvent(QKeyEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void focusOutEvent(QFocusEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private slots:
    void onFrameTick();

private:
    tank::core::PlayerInput playerInput(tank::core::PlayerId player) const;
    void stepSimulation(double fixedDt);

    bool mazeCacheCurrent() const;
    void rebuildMazeCache();
    QPointF worldToScreen(const tank::core::Vec2 &point) const;
    void drawFieldEffects(QPainter &p) const;
    void drawFeedback(QPainter &p) const;
    void drawTank(QPainter &painter, const tank::core::Tank &tank) const;
    void drawBullet(QPainter &painter, const tank::core::Bullet &bullet) const;
    void drawExplosions(QPainter &painter) const;
    void drawHud(QPainter &painter) const;
    void drawSanityEdgeTint(QPainter &painter) const;
    void updateOverlayCards();
    void updateOverlayGeometry();
    void showDraftOverlay();
    void hideDraftOverlay();
    void chooseDraftCard(int index);
    void skipPendingDraft();
    void advanceAfterRound();

    tank::core::GameWorld world_;
    QElapsedTimer frameClock_;
    QTimer frameTimer_;
    ControlSettings controls_;
    QSet<int> heldKeys_;
    bool mouseLeftDown_ = false;
    double accumulatorSeconds_ = 0.0;
    double fps_ = 0.0;
    double frameTimeMs_ = 0.0;

    struct Scorch {
        tank::core::Vec2 point;
        double life;
    };
    struct Notice {
        tank::core::Vec2 point;
        QString text;
        QColor color;
        double life = 1;
    };
    struct Effects {
        std::vector<Notice> notices;
        std::vector<Scorch> scars;
        double recoil[2]{};
        double shake = 0;
        double time = 0;
    } fx_;
    tank::core::RuleSet cachedRules_ = tank::core::RuleSet::Classic;
    QPixmap mazeCache_;
    double mazeScale_ = 1.0;
    QPointF mazeOffset_{0.0, 0.0};
    std::uint32_t cachedMazeSeed_ = 0;
    std::vector<tank::core::WallRect> cachedWalls_;

    QWidget *pauseCard_ = nullptr;
    QWidget *outcomeCard_ = nullptr;
    QLabel *outcomeTitle_ = nullptr;
    QWidget *draftCard_ = nullptr;
    QLabel *draftTitle_ = nullptr;
    QPushButton *draftSkipButton_ = nullptr;
    QPushButton *draftButtons_[3] = {nullptr, nullptr, nullptr};
};
