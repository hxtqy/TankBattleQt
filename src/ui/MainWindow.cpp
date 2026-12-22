#include <QPainter>
#include <QPainterPath>
#include <QTimer>
#include <cmath>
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

// The title scene uses a small integer grid for chunky, mirrored armour plates.
class Hangar final : public QWidget
{
  public:
    explicit Hangar(QWidget *parent) : QWidget(parent)
    {
        auto *clock = new QTimer(this);
        connect(clock, &QTimer::timeout, this, [this] {
            if (isVisible()) {
                tick = (tick + 1) % 1800;
                update();
            }
        });
        clock->start(50);
    }
    bool feast = false;

  private:
    int tick = 0;
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        const QColor accent(feast ? "#ff668d" : "#48eddc");
        QLinearGradient sky(0, 0, 0, height());
        sky.setColorAt(0, QColor("#080b19"));
        sky.setColorAt(.52, QColor(feast ? "#652441" : "#18425b"));
        sky.setColorAt(.78, QColor("#101626"));
        sky.setColorAt(1, QColor("#080c16"));
        p.fillRect(rect(), sky);
        const int horizon = height()*2/3;
        p.save();
        p.setRenderHint(QPainter::Antialiasing);
        const QPointF sun(width()*.5,height()*.40);
        const double radius = height()*.31;
        QRadialGradient glow(sun,radius*1.6);
        glow.setColorAt(0,feast ? QColor(255,52,99,160) : QColor(13,205,212,146));
        glow.setColorAt(1,Qt::transparent);
        p.fillRect(rect(),glow);
        p.setPen(QPen(accent,1));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(sun,radius,radius);
        for (int side : {-1,1}) {
            const QPointF origin(width()*(.5+.28*side),horizon);
            QLinearGradient ray(origin,QPointF(origin.x(),0));
            ray.setColorAt(0,QColor(255,204,133,83));
            ray.setColorAt(1,Qt::transparent);
            p.setBrush(ray);
            p.setPen(Qt::NoPen);
            double sweep=width()*.06*sin(tick*.025+side);
            p.drawPolygon(QPolygonF{origin,{origin.x()+side*78+sweep,0},
                                     {origin.x()+side*245+sweep,0}});
        }
        p.restore();
        p.setPen(QColor(185, 235, 255, 13));
        for (int x = width() / 2 % 42; x < width(); x += 42)
            p.drawLine(x, 0, x, height());
        for (int y = 0; y < height(); y += 42)
            p.drawLine(0, y, width(), y);
        const QPoint center(width() / 2, height() / 2);
        p.setPen(QPen(QColor(220, 237, 255, 32), 2, Qt::DashLine));
        for (int r : {288, 302, 384})
            p.drawEllipse(center, r, r);
        for (int i = 0; i < width() / 24 + 1; ++i) {
            const int h = 25 + (i * 73 + i * i * 7) % 116, x = i * 24, y = height() * 2 / 3 - h;
            p.fillRect(x, y, 24, h + 80, QColor("#111929"));
            for (int j = 8; j < h; j += 14)
                if ((i + j) % 3)
                    p.fillRect(x + 4, y + j, 8, 3, QColor(242, 179, 114, 80));
        }
        p.fillRect(0, height() * 2 / 3, width(), height() / 3 + 2, QColor("#0a101d"));
        p.save();
        p.setClipRect(0,horizon,width(),height()-horizon);
        for(int side : {-1,1}) {
            QRadialGradient neon(QPointF(width()*(.5+.39*side),horizon),height()*.4);
            neon.setColorAt(0,side<0 ? QColor(0,233,211,79) : QColor(255,96,64,83));
            neon.setColorAt(1,Qt::transparent);
            p.fillRect(rect(),neon);
        }
        p.setPen(QColor(159,213,238,32));
        for(int i=-17;i<=17;++i)
            p.drawLine(width()/2+i*45,horizon,width()/2+i*112,height());
        for(int i=0;i<11;++i) p.drawLine(0,horizon+3*i*i,width(),horizon+3*i*i);
        p.restore();
        for (int side : {1, -1}) {
            p.save();
            p.translate(side == 1 ? 0 : width(), height() * 2 / 3);
            const double scale = (width() / 2. - 206) / 116;
            const double unit = std::min(scale, height() / 184.);
            p.scale(side * unit, unit);
            const QColor c(side == 1 ? "#39dbc9" : feast ? "#ff4573" : "#ff9844");
            const QColor ink("#070b15"), steel("#34435a");
            auto box = [&](int x, int y, int w, int h, QColor color) {
                p.fillRect(x, y, w, h, color);
            };
            p.rotate(-6);
            box(-2, -21, 82, 26, ink);
            box(1, -17, 76, 19, steel);
            for (int i = 0; i < 5; ++i) {
                int x = 4 + i * 15;
                box(x, -15, 13, 15, ink);
                box(x - 1, -13, 15, 11, ink);
                box(x + 2, -13, 9, 10, c.darker(225));
                box(x + 2, -13, 9, 2, c);
                box(x + 4, -10, 5, 5, ink);
            }
            for (int x = 0; x < 78; x += 6)
                box(x, 3, 4, 2, steel);
            box(-3, -32, 88, 15, ink);
            box(2, -37, 73, 9, ink);
            box(-2, -30, 84, 10, c.darker(190));
            box(0, -32, 78, 4, c);
            for (int x = 1; x < 72; x += 16) {
                box(x, -29, 14, 8, c.darker(135));
                box(x, -29, 14, 1, c.lighter(130));
                box(x + 2, -26, 2, 2, ink);
            }
            box(70, -29, 10, 5, ink);
            box(72, -28, 7, 3, QColor("#fff5c6"));
            box(13, -75, 1, 30, ink);
            box(12, -77, 3, 3, c);
            box(19, -63, 21, 9, ink);
            box(21, -61, 17, 3, c);
            box(7, -52, 55, 19, ink);
            box(13, -58, 41, 8, ink);
            box(10, -51, 48, 14, c.darker(145));
            box(15, -56, 37, 11, c);
            box(15, -56, 37, 2, c.lighter(140));
            box(10, -51, 30, 6, c);
            box(14, -47, 18, 8, ink);
            for (int x = 16; x < 32; x += 4)
                box(x, -46, 2, 6, steel);
            box(39, -51, 12, 9, ink);
            box(41, -49, 8, 4, QColor("#fff1ba"));
            QRadialGradient lamp(QPointF(75,-27),16);
            lamp.setColorAt(0,QColor(255,232,145,175));
            lamp.setColorAt(1,Qt::transparent);
            p.fillRect(QRectF(59,-43,32,32),lamp);
            p.translate(56, -44);
            p.rotate(-10);
            box(0, -5, 52, 11, ink);
            box(2, -3, 46, 6, steel);
            box(4, -3, 42, 2, c);
            box(0, -7, 12, 15, ink);
            box(2, -5, 8, 10, c.darker(155));
            box(43, -7, 15, 15, ink);
            box(45, -5, 10, 10, c);
            box(49, -5, 3, 10, steel);
            p.restore();
        }
        for (int i = 0; i < 94; ++i) {
            int x = (i * 379 + int(10 * std::sin(i + tick * kPiMenu / 180))) % width();
            int y = (i * 217 + height() * (1800 - tick) / 1800) % height();
            if (std::abs(x - center.x()) > 247)
                p.fillRect(x, y, 2 + i % 3, 2 + i % 2, i % 3 ? accent : QColor("#ffc775"));
        }
        p.setRenderHint(QPainter::Antialiasing);
        p.translate(width() / 2., height() / 2. - 170);
        p.shear(-.15, 0);
        QPainterPath logo;
        logo.addText(0, 0, uiFont(94, true), QStringLiteral("坦克大战"));
        logo.translate(-logo.boundingRect().center().x(), 0);
        p.setPen(QPen(QColor("#060911"), 12, Qt::SolidLine, Qt::SquareCap, Qt::RoundJoin));
        p.setBrush(accent);
        p.drawPath(logo.translated(0, 8));
        p.setPen(QPen(QColor("#080b14"), 6));
        p.drawPath(logo);
        QLinearGradient gold(0, -78, 0, 4);
        gold.setColorAt(0, QColor("#fffce4"));
        gold.setColorAt(.53, QColor("#ffe79c"));
        gold.setColorAt(.54, QColor("#ffc054"));
        gold.setColorAt(1, QColor("#ff8739"));
        p.fillPath(logo, gold);
        for (int i : {-1, 1})
            p.fillRect(i * 210 - 25, 27, 50, 3, accent);
    }
    static constexpr double kPiMenu = 3.141592653589793;
};

QLabel *makeKeyCard(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setAlignment(Qt::AlignCenter);
    const QFont font = uiFont(18, true);
    label->setFont(font);
    const QFontMetrics metrics(font);
    const int width = std::max(72, metrics.horizontalAdvance(text) + 28);
    label->setMinimumSize(width, 40);
    label->setStyleSheet(QStringLiteral("background:#22344a;color:#85efe3;border:2px solid "
                                        "#54637c;border-bottom:4px solid #050b16;"));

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
    label->setStyleSheet(QStringLiteral("color:#53ddca;"));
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
    dialog.setStyleSheet(QStringLiteral("QDialog {background:#101929;}"));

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
    auto *tips = new QLabel(QStringLiteral(
        "绿箱  生命 +1，满血时加一层护甲    ·    金箱  8 秒内弹量 +3，冷却 ×0.6"
        "\n狂宴  双管 → 四联 → 反射激光    ·    理智到 −180，下局避开红色雷圈"), &dialog);
    tips->setAlignment(Qt::AlignCenter);
    tips->setStyleSheet(QStringLiteral("color:#8fe9d8;font-size:14px;"));
    layout->addWidget(tips);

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
    setMinimumSize(960, 620);
    resize(tank::core::WindowWidth, tank::core::WindowHeight);

    stack_ = new QStackedWidget(this);
    setCentralWidget(stack_);

    // Page 0: main menu.
    setStyleSheet(QStringLiteral(R"(
        QMainWindow, QDialog { background:#0d1422; }
        QLabel,QCheckBox { color:#dfecf5; background:transparent; }
        QPushButton { background:#202e44;color:#f4f6fa;border:2px solid #455971;
          border-bottom:5px solid #080d18;border-radius:5px;padding:3px 10px; }
        QPushButton:hover,QPushButton:focus { background:#29445b;border-color:#56dfda;color:#ffffff; }
        QPushButton:pressed { background:#132438;border-top:5px solid #070e17;border-bottom:2px solid #5ddacc; }
        QPushButton#start {background:#ffc258;color:#211627;border-color:#ffe39a;border-bottom-color:#995030;}
        QPushButton#start:hover {background:#ffdf87;}
        QPushButton#start:pressed {background:#eda445;}
    )"));
    menuPage_ = new Hangar(stack_);
    menuPage_->setFocusPolicy(Qt::StrongFocus);
    menuPage_->installEventFilter(this);
    auto *menuLayout = new QVBoxLayout(menuPage_);
    menuLayout->setContentsMargins(48, 36, 48, 36);
    menuLayout->setSpacing(12);
    menuLayout->addStretch(1);

    menuLayout->addSpacing(148);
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
        "QPushButton {min-height:38px;min-width:180px;font-size:18px;font-weight:bold;}"
        "QPushButton:checked {background:#16424c;color:#89ffec;border-color:#44dccc;}"
        "QPushButton#feast:checked {background:#572139;color:#ffdeb1;border-color:#ff688b;}");
    feastButton->setObjectName(QStringLiteral("feast"));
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
    ruleSubtitle_->setWordWrap(false);
    ruleSubtitle_->setFixedSize(424, 32);
    ruleSubtitle_->setStyleSheet(
        QStringLiteral("color:#d7edf6; background:#112032; padding:3px 12px;"));
    menuLayout->addWidget(ruleSubtitle_, 0, Qt::AlignHCenter);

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

    auto *actions = new QHBoxLayout();
    actions->addStretch();
    vsBotButton->setObjectName(QStringLiteral("start"));
    for (QPushButton *button : {vsBotButton, local2PButton, helpButton, settingsButton, quitButton}) {
        bool primary = button == vsBotButton || button == local2PButton;
        button->setFixedSize(primary ? 424 : 136, primary ? 60 : 44);
        button->setFont(uiFont(primary ? 23 : 18, true));
        button->setCursor(Qt::PointingHandCursor);
        button->installEventFilter(this);
        if (primary)
            menuLayout->addWidget(button, 0, Qt::AlignHCenter);
        else
            actions->addWidget(button);
    }
    actions->addStretch();
    menuLayout->addLayout(actions);

    menuHint_ = new QLabel(menuPage_);
    menuHint_->setAlignment(Qt::AlignCenter);
    menuHint_->setWordWrap(true);
    menuHint_->setFont(uiFont(18, true));
    menuHint_->setContentsMargins(18, 10, 18, 10);
    menuHint_->setStyleSheet(QStringLiteral("color:#adbed3;"));
    menuLayout->addWidget(menuHint_);
    menuLayout->addStretch(1);

    // Page 1: thin top strip + game canvas.
    gamePage_ = new QWidget(stack_);
    auto *gameLayout = new QVBoxLayout(gamePage_);
    gameLayout->setContentsMargins(0, 0, 0, 0);
    gameLayout->setSpacing(0);

    auto *topBar = new QWidget(gamePage_);
    topBar->setObjectName(QStringLiteral("toolbar"));
    topBar->setStyleSheet(QStringLiteral("#toolbar{background-color:#0d1422;}"));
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
    topLayout->addStretch(1);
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
    static_cast<Hangar *>(menuPage_)->feast = ruleSet_ == tank::core::RuleSet::Feast;
    menuPage_->update();
    ruleSubtitle_->setText(ruleSet_ == tank::core::RuleSet::Feast
        ? QStringLiteral("败者追赶 · 胜者签约 · 理智 −180 开启地狱")
        : QStringLiteral("绿箱回血或加甲 · 金箱超频 8 秒"));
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
