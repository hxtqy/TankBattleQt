#include "ui/MainWindow.h"

#include <QEvent>
#include <QFont>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QPushButton>
#include <QStackedWidget>
#include <QString>
#include <QVBoxLayout>
#include <QWidget>

#include "core/GameConfig.h"
#include "render/GameCanvas.h"
#include "ui/SettingsDialog.h"

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , canvas_(new GameCanvas(this))
{
    setWindowTitle(QStringLiteral("Tank Battle - Qt C++ (Phase 2C MVP)"));
    resize(tank::core::WindowWidth, tank::core::WindowHeight);

    stack_ = new QStackedWidget(this);
    setCentralWidget(stack_);

    // Page 0: minimal main menu.
    menuPage_ = new QWidget(stack_);
    menuPage_->setFocusPolicy(Qt::StrongFocus);
    menuPage_->installEventFilter(this);
    auto *menuLayout = new QVBoxLayout(menuPage_);
    menuLayout->setContentsMargins(40, 40, 40, 40);
    menuLayout->setSpacing(14);
    menuLayout->addStretch(1);

    auto *title = new QLabel(QStringLiteral("Tank Battle / 坦克大战"), menuPage_);
    QFont titleFont = title->font();
    titleFont.setPointSize(28);
    titleFont.setBold(true);
    title->setFont(titleFont);
    title->setAlignment(Qt::AlignCenter);
    menuLayout->addWidget(title);

    auto *vsBotButton = new QPushButton(QStringLiteral("VsBot / 人机对战"), menuPage_);
    auto *local2PButton = new QPushButton(QStringLiteral("Local 2P / 双人对战"), menuPage_);
    auto *settingsButton = new QPushButton(QStringLiteral("Settings / 游戏设置"), menuPage_);
    auto *quitButton = new QPushButton(QStringLiteral("Quit / 退出"), menuPage_);

    for (QPushButton *button : {vsBotButton, local2PButton, settingsButton, quitButton}) {
        button->setMinimumWidth(260);
        button->setMinimumHeight(38);
        button->installEventFilter(this);
        menuLayout->addWidget(button, 0, Qt::AlignHCenter);
    }

    auto *hint = new QLabel(
        QStringLiteral("鼠标点击模式进入，或按 M 键直接开始（默认人机）\n"
                       "P1: Arrow keys + LMB/M    P2: W/A/S/D + Q    Esc pause    "
                       "R reset    F10 menu"),
        menuPage_);
    hint->setAlignment(Qt::AlignCenter);
    hint->setWordWrap(true);
    menuLayout->addWidget(hint);
    menuLayout->addStretch(1);

    // Page 1: thin top strip + game canvas.
    gamePage_ = new QWidget(stack_);
    auto *gameLayout = new QVBoxLayout(gamePage_);
    gameLayout->setContentsMargins(0, 0, 0, 0);
    gameLayout->setSpacing(0);

    auto *topBar = new QWidget(gamePage_);
    auto *topLayout = new QHBoxLayout(topBar);
    topLayout->setContentsMargins(8, 4, 8, 4);
    topLayout->setSpacing(8);

    auto *menuButton = new QPushButton(QStringLiteral("Menu"), topBar);
    auto *topSettingsButton = new QPushButton(QStringLiteral("Settings"), topBar);
    menuButton->setFocusPolicy(Qt::NoFocus);
    topSettingsButton->setFocusPolicy(Qt::NoFocus);
    topLayout->addWidget(menuButton);
    topLayout->addWidget(topSettingsButton);
    topLayout->addStretch(1);

    gameLayout->addWidget(topBar);
    gameLayout->addWidget(canvas_, 1);

    stack_->addWidget(menuPage_);
    stack_->addWidget(gamePage_);
    stack_->setCurrentWidget(menuPage_);

    connect(vsBotButton, &QPushButton::clicked, this,
            [this]() { startGame(tank::core::GameMode::VsBot); });
    connect(local2PButton, &QPushButton::clicked, this,
            [this]() { startGame(tank::core::GameMode::Local2P); });
    connect(settingsButton, &QPushButton::clicked, this, &MainWindow::openSettings);
    connect(quitButton, &QPushButton::clicked, this, &QWidget::close);
    connect(menuButton, &QPushButton::clicked, this, &MainWindow::showMenu);
    connect(topSettingsButton, &QPushButton::clicked, this, &MainWindow::openSettings);
    connect(canvas_, &GameCanvas::returnToMenuRequested, this, &MainWindow::showMenu);

    canvas_->applySettings(settings_.controls, settings_.fireCooldownMs, settings_.tankMaxHp);
    menuPage_->setFocus(Qt::OtherFocusReason);
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::KeyPress && stack_
        && stack_->currentWidget() == menuPage_) {
        auto *keyEvent = static_cast<QKeyEvent *>(event);
        if (!keyEvent->isAutoRepeat() && keyEvent->key() == Qt::Key_M) {
            startGame(lastMode_);
            return true;
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::showMenu()
{
    stack_->setCurrentWidget(menuPage_);
    menuPage_->setFocus(Qt::OtherFocusReason);
}

void MainWindow::startGame(tank::core::GameMode mode)
{
    lastMode_ = mode;
    canvas_->setMode(mode);
    canvas_->applySettings(settings_.controls, settings_.fireCooldownMs, settings_.tankMaxHp);
    stack_->setCurrentWidget(gamePage_);
    canvas_->setFocus(Qt::OtherFocusReason);
}

void MainWindow::openSettings()
{
    SettingsDialog dialog(settings_, this);
    if (dialog.exec() == QDialog::Accepted) {
        settings_ = dialog.settings();
        canvas_->applySettings(settings_.controls, settings_.fireCooldownMs,
                               settings_.tankMaxHp);
    }
}
