#include "ui/MainWindow.h"

#include <QColor>
#include <QButtonGroup>
#include <QDialog>
#include <QEvent>
#include <QFont>
#include <QFontMetrics>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QList>
#include <QPalette>
#include <QPushButton>
#include <QStackedWidget>
#include <QString>
#include <QVBoxLayout>
#include <QWidget>

#include <algorithm>

#include "core/GameConfig.h"
#include "render/GameCanvas.h"
#include "ui/SettingsDialog.h"

namespace {

QFont uiFont(int pixelSize, bool bold)
{
    QFont font(QStringLiteral("Microsoft YaHei UI"));
    font.setPixelSize(pixelSize);
    font.setBold(bold);
    return font;
}

QLabel *makeKeyCard(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setAlignment(Qt::AlignCenter);
    const QFont font = uiFont(18, true);
    label->setFont(font);
    const QFontMetrics metrics(font);
    const int width = std::max(72, metrics.horizontalAdvance(text) + 28);
    label->setMinimumSize(width, 40);
    label->setFrameStyle(QFrame::Box | QFrame::Plain);
    label->setLineWidth(2);
    QPalette palette = label->palette();
    palette.setColor(QPalette::Window, QColor(228, 225, 211));
    palette.setColor(QPalette::WindowText, QColor(122, 24, 24));
    label->setPalette(palette);
    label->setAutoFillBackground(true);
    return label;
}

QLabel *makeActionLabel(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setFont(uiFont(18, true));
    return label;
}

QLabel *makeSectionLabel(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setFont(uiFont(20, true));
    QPalette palette = label->palette();
    palette.setColor(QPalette::WindowText, QColor(122, 24, 24));
    label->setPalette(palette);
    return label;
}

QWidget *makeBindingRow(const QString &action, const QList<int> &keys, QWidget *parent)
{
    auto *row = new QWidget(parent);
    auto *layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    auto *label = makeActionLabel(action, row);
    label->setMinimumWidth(78);
    layout->addWidget(label);
    for (int key : keys) {
        layout->addWidget(makeKeyCard(keyDisplayName(key), row));
    }
    layout->addStretch(1);
    return row;
}

void showHelpDialog(QWidget *parent, const ControlSettings &controls)
{
    QDialog dialog(parent);
    dialog.setWindowTitle(QStringLiteral("操作说明"));
    dialog.setModal(true);
    dialog.setMinimumWidth(640);

    auto *layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(28, 24, 28, 24);
    layout->setSpacing(16);

    auto *title = new QLabel(QStringLiteral("操作说明"), &dialog);
    title->setAlignment(Qt::AlignCenter);
    title->setFont(uiFont(28, true));
    layout->addWidget(title);

    auto *columns = new QHBoxLayout();
    columns->setSpacing(28);

    auto *p1Column = new QVBoxLayout();
    p1Column->setSpacing(8);
    p1Column->addWidget(makeSectionLabel(QStringLiteral("玩家 1"), &dialog));
    p1Column->addWidget(makeBindingRow(
        QStringLiteral("移动"), {controls.p1MoveUp, controls.p1MoveDown}, &dialog));
    p1Column->addWidget(makeBindingRow(
        QStringLiteral("旋转"), {controls.p1RotateLeft, controls.p1RotateRight}, &dialog));
    p1Column->addWidget(makeBindingRow(
        QStringLiteral("开火"), {controls.p1Fire}, &dialog));
    if (controls.p1LmbFire) {
        auto *mouseRow = makeBindingRow(QStringLiteral("鼠标开火"), {}, &dialog);
        auto *rowLayout = static_cast<QHBoxLayout *>(mouseRow->layout());
        rowLayout->insertWidget(1, makeKeyCard(QStringLiteral("鼠标左键"), mouseRow));
        p1Column->addWidget(mouseRow);
    }
    p1Column->addStretch(1);

    auto *p2Column = new QVBoxLayout();
    p2Column->setSpacing(8);
    p2Column->addWidget(makeSectionLabel(QStringLiteral("玩家 2"), &dialog));
    p2Column->addWidget(makeBindingRow(
        QStringLiteral("移动"), {controls.p2MoveUp, controls.p2MoveDown}, &dialog));
    p2Column->addWidget(makeBindingRow(
        QStringLiteral("旋转"), {controls.p2RotateLeft, controls.p2RotateRight}, &dialog));
    p2Column->addWidget(makeBindingRow(
        QStringLiteral("开火"), {controls.p2Fire}, &dialog));
    p2Column->addStretch(1);

    columns->addLayout(p1Column, 1);
    columns->addLayout(p2Column, 1);
    layout->addLayout(columns);

    auto *globalHeader = makeSectionLabel(QStringLiteral("全局按键"), &dialog);
    layout->addWidget(globalHeader);

    auto *globalGrid = new QGridLayout();
    globalGrid->setHorizontalSpacing(28);
    globalGrid->setVerticalSpacing(8);
    globalGrid->addWidget(makeBindingRow(
        QStringLiteral("暂停"), {Qt::Key_Escape}, &dialog), 0, 0);
    globalGrid->addWidget(makeBindingRow(
        QStringLiteral("重开"), {Qt::Key_R}, &dialog), 0, 1);
    globalGrid->addWidget(makeBindingRow(
        QStringLiteral("下一局"), {Qt::Key_Return, Qt::Key_Space}, &dialog), 1, 0);
    globalGrid->addWidget(makeBindingRow(
        QStringLiteral("返回菜单"), {Qt::Key_F10}, &dialog), 1, 1);
    layout->addLayout(globalGrid);

    auto *okButton = new QPushButton(QStringLiteral("我知道了"), &dialog);
    okButton->setFont(uiFont(20, true));
    okButton->setMinimumHeight(46);
    okButton->setMinimumWidth(220);
    okButton->setDefault(true);
    QObject::connect(okButton, &QPushButton::clicked, &dialog, &QDialog::accept);
    layout->addWidget(okButton, 0, Qt::AlignHCenter);

    dialog.adjustSize();
    dialog.exec();
}

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , canvas_(new GameCanvas(this))
{
    setWindowTitle(QStringLiteral("坦克大战"));
    setMinimumSize(1080, 720);
    resize(tank::core::WindowWidth, tank::core::WindowHeight);

    stack_ = new QStackedWidget(this);
    setCentralWidget(stack_);

    // Page 0: main menu.
    menuPage_ = new QWidget(stack_);
    menuPage_->setFocusPolicy(Qt::StrongFocus);
    menuPage_->installEventFilter(this);
    auto *menuLayout = new QVBoxLayout(menuPage_);
    menuLayout->setContentsMargins(48, 36, 48, 36);
    menuLayout->setSpacing(12);
    menuLayout->addStretch(1);

    auto *title = new QLabel(QStringLiteral("坦克大战"), menuPage_);
    title->setFont(uiFont(46, true));
    title->setAlignment(Qt::AlignCenter);
    menuLayout->addWidget(title);

    // Rule set toggle: one exclusive checkable row, Classic selected by default.
    auto *ruleRow = new QHBoxLayout();
    ruleRow->setSpacing(16);
    ruleRow->addStretch(1);
    auto *classicButton = new QPushButton(QStringLiteral("经典模式"), menuPage_);
    auto *feastButton = new QPushButton(QStringLiteral("狂宴模式"), menuPage_);
    auto *ruleGroup = new QButtonGroup(menuPage_);
    ruleGroup->setExclusive(true);
    ruleGroup->addButton(classicButton);
    ruleGroup->addButton(feastButton);

    const QString ruleButtonStyle = QStringLiteral(
        "QPushButton { min-height: 42px; min-width: 190px; font-size: 18px; font-weight: bold;"
        " color: #7a1818; background: #e4e1d3; border: 2px solid #7a1818;"
        " border-radius: 8px; padding: 6px 18px; }"
        "QPushButton:checked { color: #fff7e0; background: #7a1818;"
        " border: 2px solid #d4a017; }");
    for (QPushButton *button : {classicButton, feastButton}) {
        button->setCheckable(true);
        button->setFont(uiFont(18, true));
        button->setStyleSheet(ruleButtonStyle);
        button->setFocusPolicy(Qt::StrongFocus);
        button->installEventFilter(this);
        ruleRow->addWidget(button);
    }
    ruleRow->addStretch(1);
    classicButton->setChecked(true);
    menuLayout->addLayout(ruleRow);

    ruleSubtitle_ = new QLabel(menuPage_);
    ruleSubtitle_->setAlignment(Qt::AlignCenter);
    ruleSubtitle_->setFont(uiFont(16, true));
    ruleSubtitle_->setWordWrap(true);
    QPalette subtitlePalette = ruleSubtitle_->palette();
    subtitlePalette.setColor(QPalette::WindowText, QColor(40, 52, 72));
    ruleSubtitle_->setPalette(subtitlePalette);
    menuLayout->addWidget(ruleSubtitle_);

    connect(classicButton, &QPushButton::clicked, this, [this]() {
        ruleSet_ = tank::core::RuleSet::Classic;
        updateRuleSubtitle();
    });
    connect(feastButton, &QPushButton::clicked, this, [this]() {
        ruleSet_ = tank::core::RuleSet::Feast;
        updateRuleSubtitle();
    });

    auto *vsBotButton = new QPushButton(QStringLiteral("人机对战"), menuPage_);
    auto *local2PButton = new QPushButton(QStringLiteral("双人对战"), menuPage_);
    auto *helpButton = new QPushButton(QStringLiteral("操作说明"), menuPage_);
    auto *settingsButton = new QPushButton(QStringLiteral("按键设置"), menuPage_);
    auto *quitButton = new QPushButton(QStringLiteral("退出游戏"), menuPage_);

    for (QPushButton *button : {vsBotButton, local2PButton, helpButton, settingsButton, quitButton}) {
        button->setMinimumWidth(320);
        button->setMinimumHeight(54);
        button->setFont(uiFont(22, true));
        button->installEventFilter(this);
        menuLayout->addWidget(button, 0, Qt::AlignHCenter);
    }

    menuHint_ = new QLabel(menuPage_);
    menuHint_->setAlignment(Qt::AlignCenter);
    menuHint_->setWordWrap(true);
    menuHint_->setFont(uiFont(18, true));
    menuHint_->setContentsMargins(18, 10, 18, 10);
    QPalette hintPalette = menuHint_->palette();
    hintPalette.setColor(QPalette::Window, QColor(255, 244, 196));
    hintPalette.setColor(QPalette::WindowText, QColor(60, 40, 10));
    menuHint_->setPalette(hintPalette);
    menuHint_->setAutoFillBackground(true);
    menuLayout->addWidget(menuHint_);
    menuLayout->addStretch(1);

    // Page 1: thin top strip + game canvas.
    gamePage_ = new QWidget(stack_);
    auto *gameLayout = new QVBoxLayout(gamePage_);
    gameLayout->setContentsMargins(0, 0, 0, 0);
    gameLayout->setSpacing(0);

    auto *topBar = new QWidget(gamePage_);
    auto *topLayout = new QHBoxLayout(topBar);
    topLayout->setContentsMargins(10, 6, 10, 6);
    topLayout->setSpacing(10);

    auto *menuButton = new QPushButton(QStringLiteral("返回菜单"), topBar);
    auto *topSettingsButton = new QPushButton(QStringLiteral("按键设置"), topBar);
    auto *topHelpButton = new QPushButton(QStringLiteral("操作说明"), topBar);
    for (QPushButton *button : {menuButton, topSettingsButton, topHelpButton}) {
        button->setFocusPolicy(Qt::NoFocus);
        button->setMinimumHeight(38);
        button->setMinimumWidth(120);
        button->setFont(uiFont(16, true));
    }
    topLayout->addWidget(menuButton);
    topLayout->addWidget(topSettingsButton);
    topLayout->addWidget(topHelpButton);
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
    connect(helpButton, &QPushButton::clicked, this, &MainWindow::openHelp);
    connect(settingsButton, &QPushButton::clicked, this, &MainWindow::openSettings);
    connect(quitButton, &QPushButton::clicked, this, &QWidget::close);
    connect(menuButton, &QPushButton::clicked, this, &MainWindow::showMenu);
    connect(topSettingsButton, &QPushButton::clicked, this, &MainWindow::openSettings);
    connect(topHelpButton, &QPushButton::clicked, this, &MainWindow::openHelp);
    connect(canvas_, &GameCanvas::returnToMenuRequested, this, &MainWindow::showMenu);

    canvas_->applySettings(settings_.controls, settings_.fireCooldownMs, settings_.tankMaxHp);
    updateRuleSubtitle();
    updateMenuHint();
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

void MainWindow::updateMenuHint()
{
    if (!menuHint_) {
        return;
    }
    const QString modeName = lastMode_ == tank::core::GameMode::VsBot
        ? QStringLiteral("人机对战")
        : QStringLiteral("双人对战");
    menuHint_->setText(
        QStringLiteral("点击模式开战，或按 M 键直接开始（当前默认：%1）").arg(modeName));
}

void MainWindow::updateRuleSubtitle()
{
    if (!ruleSubtitle_) {
        return;
    }
    ruleSubtitle_->setText(ruleSet_ == tank::core::RuleSet::Feast
        ? QStringLiteral("回合结束 3 选 1 强化卡，含理智值与「酒诡」契约")
        : QStringLiteral("标准坦克对战（纯竞技）"));
}

void MainWindow::restorePageFocus()
{
    if (stack_->currentWidget() == menuPage_) {
        menuPage_->setFocus(Qt::OtherFocusReason);
    } else {
        canvas_->setFocus(Qt::OtherFocusReason);
    }
}

void MainWindow::showMenu()
{
    canvas_->dismissDraftOverlay();
    stack_->setCurrentWidget(menuPage_);
    updateMenuHint();
    menuPage_->setFocus(Qt::OtherFocusReason);
}

void MainWindow::startGame(tank::core::GameMode mode)
{
    lastMode_ = mode;
    updateMenuHint();
    canvas_->setMode(mode);
    canvas_->setRuleSet(ruleSet_);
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
    restorePageFocus();
}

void MainWindow::openHelp()
{
    showHelpDialog(this, settings_.controls);
    restorePageFocus();
}
