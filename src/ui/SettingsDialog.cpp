#include "ui/SettingsDialog.h"

#include <QApplication>
#include <QCheckBox>
#include <QColor>
#include <QCoreApplication>
#include <QEvent>
#include <QFont>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLinearGradient>
#include <QList>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QPointF>
#include <QPushButton>
#include <QRectF>
#include <QSpinBox>
#include <QString>
#include <QtGlobal>

#include <functional>

namespace {

const QColor kMaroon(122, 24, 24);
const QColor kPanel(228, 225, 211);
const QColor kOuterFrame(62, 64, 68);
const QColor kMutedGlyph(150, 146, 136);
const QColor kListeningBlue(30, 144, 255);
const QColor kNoteOrange(194, 106, 0);

constexpr int kDialogWidth = 760;
constexpr int kDialogHeight = 560;
constexpr int kKeySize = 50;

QString keyLabel(int key)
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
        return QStringLiteral("Space");
    case Qt::Key_Return:
    case Qt::Key_Enter:
        return QStringLiteral("Enter");
    case Qt::Key_Tab:
        return QStringLiteral("Tab");
    default:
        break;
    }
    const QKeySequence sequence(key);
    const QString text = sequence.toString(QKeySequence::NativeText);
    return text.isEmpty() ? QStringLiteral("?") : text;
}

} // namespace

class KeyCapButton final : public QWidget
{
public:
    explicit KeyCapButton(int key, QWidget *parent = nullptr)
        : QWidget(parent)
        , key_(key)
    {
        setFixedSize(kKeySize, kKeySize);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::NoFocus);
    }

    int key() const { return key_; }

    void setKey(int key)
    {
        key_ = key;
        update();
    }

    void setListening(bool listening)
    {
        if (listening_ != listening) {
            listening_ = listening;
            update();
        }
    }

    std::function<void(KeyCapButton *)> onActivated;

protected:
    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton && onActivated) {
            onActivated(this);
            event->accept();
            return;
        }
        QWidget::mousePressEvent(event);
    }

    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setRenderHint(QPainter::TextAntialiasing, true);

        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(58, 58, 58, 85));
        painter.drawRoundedRect(QRectF(2.0, 4.0, width() - 4.0, height() - 5.0),
                                8.0, 8.0);

        const QRectF capRect(1.5, 0.5, width() - 3.0, height() - 5.0);
        QLinearGradient gradient(0.0, 0.0, 0.0, capRect.height());
        gradient.setColorAt(0.0, QColor(252, 251, 247));
        gradient.setColorAt(0.55, QColor(237, 235, 228));
        gradient.setColorAt(1.0, QColor(209, 205, 194));
        painter.setBrush(gradient);
        painter.setPen(QPen(listening_ ? kListeningBlue : QColor(84, 82, 78),
                            listening_ ? 3.0 : 1.3));
        painter.drawRoundedRect(capRect, 8.0, 8.0);

        painter.setPen(QPen(QColor(255, 255, 255, 200), 1.0));
        painter.drawLine(QPointF(capRect.left() + 8.0, capRect.top() + 4.0),
                         QPointF(capRect.right() - 8.0, capRect.top() + 4.0));

        const QString label = keyLabel(key_);
        QFont font(QStringLiteral("Microsoft YaHei UI"));
        font.setBold(true);
        font.setPixelSize(label.size() > 1 ? 12 : 20);
        painter.setFont(font);
        painter.setPen(key_ == 0 ? kMutedGlyph : kMaroon);
        painter.drawText(capRect, Qt::AlignCenter, label);
    }

private:
    int key_ = 0;
    bool listening_ = false;
};

SettingsDialog::SettingsDialog(const GameSettings &current, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("Settings / 游戏设置"));
    setModal(true);
    setFixedSize(kDialogWidth, kDialogHeight);

    p1Up_ = makeKeyCap(current.controls.p1MoveUp, 128, 72);
    p1Left_ = makeKeyCap(current.controls.p1RotateLeft, 70, 130);
    p1Down_ = makeKeyCap(current.controls.p1MoveDown, 128, 130);
    p1Right_ = makeKeyCap(current.controls.p1RotateRight, 186, 130);
    p1Fire_ = makeKeyCap(current.controls.p1Fire, 310, 105);

    p1LmbFireCheck_ = new QCheckBox(QStringLiteral("鼠标左键开火"), this);
    p1LmbFireCheck_->setGeometry(450, 118, 220, 26);
    p1LmbFireCheck_->setChecked(current.controls.p1LmbFire);

    p2Up_ = makeKeyCap(current.controls.p2MoveUp, 128, 262);
    p2Left_ = makeKeyCap(current.controls.p2RotateLeft, 70, 320);
    p2Down_ = makeKeyCap(current.controls.p2MoveDown, 128, 320);
    p2Right_ = makeKeyCap(current.controls.p2RotateRight, 186, 320);
    p2Fire_ = makeKeyCap(current.controls.p2Fire, 310, 295);

    fireCooldownSpin_ = new QSpinBox(this);
    fireCooldownSpin_->setRange(50, 2000);
    fireCooldownSpin_->setSingleStep(10);
    fireCooldownSpin_->setSuffix(QStringLiteral(" ms"));
    fireCooldownSpin_->setValue(current.fireCooldownMs);
    fireCooldownSpin_->setGeometry(164, 408, 110, 28);

    tankMaxHpSpin_ = new QSpinBox(this);
    tankMaxHpSpin_->setRange(1, 10);
    tankMaxHpSpin_->setSuffix(QStringLiteral(" 发"));
    tankMaxHpSpin_->setValue(current.tankMaxHp);
    tankMaxHpSpin_->setGeometry(436, 408, 110, 28);

    auto *restoreButton = new QPushButton(QStringLiteral("恢复默认设置"), this);
    restoreButton->setGeometry(44, 492, 140, 34);
    restoreButton->setAutoDefault(false);

    auto *okButton = new QPushButton(QStringLiteral("确定"), this);
    okButton->setGeometry(534, 492, 88, 34);
    okButton->setDefault(true);
    okButton->setStyleSheet(QStringLiteral(
        "QPushButton { background-color: #e0aa3e; color: #2f2208; font-weight: bold; "
        "border: 1px solid #8a641f; border-radius: 4px; padding: 4px 12px; }"
        "QPushButton:hover { background-color: #efbf55; }"));

    auto *cancelButton = new QPushButton(QStringLiteral("取消"), this);
    cancelButton->setGeometry(632, 492, 88, 34);
    cancelButton->setAutoDefault(false);

    connect(restoreButton, &QPushButton::clicked, this, &SettingsDialog::resetDefaults);
    connect(okButton, &QPushButton::clicked, this, &QDialog::accept);
    connect(cancelButton, &QPushButton::clicked, this, &QDialog::reject);
    connect(this, &QDialog::finished, this, [this](int) { stopListening(); });
}

KeyCapButton *SettingsDialog::makeKeyCap(int key, int x, int y)
{
    auto *cap = new KeyCapButton(key, this);
    cap->setGeometry(x, y, kKeySize, kKeySize);
    cap->onActivated = [this](KeyCapButton *button) { startListening(button); };
    return cap;
}

QList<KeyCapButton *> SettingsDialog::keyCaps() const
{
    return {p1Up_, p1Down_, p1Left_, p1Right_, p1Fire_,
            p2Up_, p2Down_, p2Left_, p2Right_, p2Fire_};
}

void SettingsDialog::startListening(KeyCapButton *button)
{
    if (!button || activeKeyCap_ == button) {
        return;
    }
    if (activeKeyCap_) {
        activeKeyCap_->setListening(false);
    }
    activeKeyCap_ = button;
    activeKeyCap_->setListening(true);
    if (QCoreApplication *app = QApplication::instance()) {
        app->removeEventFilter(this);
        app->installEventFilter(this);
    }
}

void SettingsDialog::stopListening()
{
    if (activeKeyCap_) {
        activeKeyCap_->setListening(false);
        activeKeyCap_ = nullptr;
    }
    if (QCoreApplication *app = QApplication::instance()) {
        app->removeEventFilter(this);
    }
}

void SettingsDialog::assignKey(KeyCapButton *button, int key)
{
    if (!button || key == 0) {
        return;
    }
    const QList<KeyCapButton *> caps = keyCaps();
    for (KeyCapButton *cap : caps) {
        if (cap != button && cap->key() == key) {
            cap->setKey(0);
        }
    }
    button->setKey(key);
    update();
}

bool SettingsDialog::eventFilter(QObject *watched, QEvent *event)
{
    if (!activeKeyCap_) {
        return QDialog::eventFilter(watched, event);
    }

    if (event->type() == QEvent::KeyPress) {
        auto *keyEvent = static_cast<QKeyEvent *>(event);
        const int key = keyEvent->key();
        if (key == Qt::Key_Escape) {
            stopListening();
            return true;
        }
        if (key == Qt::Key_Shift || key == Qt::Key_Control || key == Qt::Key_Alt
            || key == Qt::Key_Meta || key == Qt::Key_AltGr
            || key == Qt::Key_Super_L || key == Qt::Key_Super_R) {
            return true;
        }
        if (key != 0) {
            KeyCapButton *target = activeKeyCap_;
            assignKey(target, key);
            stopListening();
        }
        return true;
    }

    if (event->type() == QEvent::KeyRelease) {
        return true;
    }

    return QDialog::eventFilter(watched, event);
}

bool SettingsDialog::hasUnboundKeys() const
{
    for (KeyCapButton *cap : keyCaps()) {
        if (cap->key() == 0) {
            return true;
        }
    }
    return false;
}

void SettingsDialog::resetDefaults()
{
    stopListening();
    const GameSettings defaults;
    p1Up_->setKey(defaults.controls.p1MoveUp);
    p1Down_->setKey(defaults.controls.p1MoveDown);
    p1Left_->setKey(defaults.controls.p1RotateLeft);
    p1Right_->setKey(defaults.controls.p1RotateRight);
    p1Fire_->setKey(defaults.controls.p1Fire);
    p1LmbFireCheck_->setChecked(defaults.controls.p1LmbFire);

    p2Up_->setKey(defaults.controls.p2MoveUp);
    p2Down_->setKey(defaults.controls.p2MoveDown);
    p2Left_->setKey(defaults.controls.p2RotateLeft);
    p2Right_->setKey(defaults.controls.p2RotateRight);
    p2Fire_->setKey(defaults.controls.p2Fire);

    fireCooldownSpin_->setValue(defaults.fireCooldownMs);
    tankMaxHpSpin_->setValue(defaults.tankMaxHp);
    update();
}

GameSettings SettingsDialog::settings() const
{
    GameSettings result;
    result.controls.p1MoveUp = p1Up_->key();
    result.controls.p1MoveDown = p1Down_->key();
    result.controls.p1RotateLeft = p1Left_->key();
    result.controls.p1RotateRight = p1Right_->key();
    result.controls.p1Fire = p1Fire_->key();
    result.controls.p1LmbFire = p1LmbFireCheck_->isChecked();

    result.controls.p2MoveUp = p2Up_->key();
    result.controls.p2MoveDown = p2Down_->key();
    result.controls.p2RotateLeft = p2Left_->key();
    result.controls.p2RotateRight = p2Right_->key();
    result.controls.p2Fire = p2Fire_->key();

    result.fireCooldownMs = fireCooldownSpin_->value();
    result.tankMaxHp = tankMaxHpSpin_->value();
    return result;
}

void SettingsDialog::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::TextAntialiasing, true);

    painter.fillRect(rect(), kOuterFrame);
    const QRectF panel(14.0, 14.0, width() - 28.0, height() - 28.0);
    painter.setPen(QPen(QColor(46, 47, 50), 2.0));
    painter.setBrush(kPanel);
    painter.drawRoundedRect(panel, 8.0, 8.0);

    painter.setPen(QPen(kMaroon, 1.2));
    painter.drawLine(QPointF(46.0, 224.0), QPointF(width() - 46.0, 224.0));

    QFont titleFont(QStringLiteral("Microsoft YaHei UI"));
    titleFont.setPixelSize(15);
    titleFont.setBold(true);
    painter.setFont(titleFont);
    painter.setPen(kMaroon);
    painter.drawText(QRectF(46.0, 42.0, 160.0, 24.0),
                     Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("P1 玩家 1"));
    painter.drawText(QRectF(46.0, 232.0, 160.0, 24.0),
                     Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("P2 玩家 2"));

    const QRectF p1UpLabel(204.0, 87.0, 24.0, 20.0);
    const QRectF p1LeftLabel(30.0, 145.0, 24.0, 20.0);
    const QRectF p1DownLabel(141.0, 190.0, 24.0, 20.0);
    const QRectF p1RightLabel(252.0, 145.0, 24.0, 20.0);
    const QRectF p1FireLabel(378.0, 118.0, 44.0, 24.0);

    const QRectF p2UpLabel(204.0, 277.0, 24.0, 20.0);
    const QRectF p2LeftLabel(30.0, 335.0, 24.0, 20.0);
    const QRectF p2DownLabel(141.0, 380.0, 24.0, 20.0);
    const QRectF p2RightLabel(252.0, 335.0, 24.0, 20.0);
    const QRectF p2FireLabel(378.0, 308.0, 44.0, 24.0);

    auto capRect = [](KeyCapButton *cap) { return QRectF(cap->geometry()); };
    auto rightMid = [&](KeyCapButton *cap) {
        const QRectF rect = capRect(cap);
        return QPointF(rect.right() + 1.0, rect.center().y());
    };
    auto leftMid = [&](KeyCapButton *cap) {
        const QRectF rect = capRect(cap);
        return QPointF(rect.left() - 1.0, rect.center().y());
    };
    auto bottomMid = [&](KeyCapButton *cap) {
        const QRectF rect = capRect(cap);
        return QPointF(rect.center().x(), rect.bottom() + 1.0);
    };
    auto labelLeftMid = [](const QRectF &rect) {
        return QPointF(rect.left(), rect.center().y());
    };
    auto labelRightMid = [](const QRectF &rect) {
        return QPointF(rect.right(), rect.center().y());
    };
    auto labelTopMid = [](const QRectF &rect) {
        return QPointF(rect.center().x(), rect.top());
    };

    auto connector = [&](const QPointF &a, const QPointF &b) {
        painter.setPen(QPen(kMaroon, 1.15));
        painter.drawLine(a, b);
        painter.setPen(Qt::NoPen);
        painter.setBrush(kMaroon);
        painter.drawEllipse(a, 2.2, 2.2);
        painter.drawEllipse(b, 2.2, 2.2);
    };

    connector(rightMid(p1Up_), labelLeftMid(p1UpLabel));
    connector(leftMid(p1Left_), labelRightMid(p1LeftLabel));
    connector(bottomMid(p1Down_), labelTopMid(p1DownLabel));
    connector(rightMid(p1Right_), labelLeftMid(p1RightLabel));
    connector(rightMid(p1Fire_), labelLeftMid(p1FireLabel));

    connector(rightMid(p2Up_), labelLeftMid(p2UpLabel));
    connector(leftMid(p2Left_), labelRightMid(p2LeftLabel));
    connector(bottomMid(p2Down_), labelTopMid(p2DownLabel));
    connector(rightMid(p2Right_), labelLeftMid(p2RightLabel));
    connector(rightMid(p2Fire_), labelLeftMid(p2FireLabel));

    QFont labelFont(QStringLiteral("Microsoft YaHei UI"));
    labelFont.setPixelSize(14);
    labelFont.setBold(true);
    painter.setFont(labelFont);
    painter.setPen(kMaroon);
    auto drawLabel = [&](const QRectF &rect, const QString &text) {
        painter.drawText(rect, Qt::AlignCenter, text);
    };

    drawLabel(p1UpLabel, QStringLiteral("上"));
    drawLabel(p1LeftLabel, QStringLiteral("左"));
    drawLabel(p1DownLabel, QStringLiteral("下"));
    drawLabel(p1RightLabel, QStringLiteral("右"));
    drawLabel(p1FireLabel, QStringLiteral("开火"));

    drawLabel(p2UpLabel, QStringLiteral("上"));
    drawLabel(p2LeftLabel, QStringLiteral("左"));
    drawLabel(p2DownLabel, QStringLiteral("下"));
    drawLabel(p2RightLabel, QStringLiteral("右"));
    drawLabel(p2FireLabel, QStringLiteral("开火"));

    QFont ruleFont(QStringLiteral("Microsoft YaHei UI"));
    ruleFont.setPixelSize(12);
    ruleFont.setBold(true);
    painter.setFont(ruleFont);
    painter.setPen(kMaroon);
    painter.drawText(QRectF(54.0, 406.0, 102.0, 30.0),
                     Qt::AlignRight | Qt::AlignVCenter, QStringLiteral("连发间隔"));
    painter.drawText(QRectF(312.0, 406.0, 110.0, 30.0),
                     Qt::AlignRight | Qt::AlignVCenter, QStringLiteral("击毁中弹数"));

    if (hasUnboundKeys()) {
        QFont noteFont(QStringLiteral("Microsoft YaHei UI"));
        noteFont.setPixelSize(11);
        noteFont.setBold(true);
        painter.setFont(noteFont);
        painter.setPen(kNoteOrange);
        painter.drawText(QRectF(548.0, 406.0, 176.0, 30.0),
                         Qt::AlignRight | Qt::AlignVCenter,
                         QStringLiteral("存在未绑定按键（无）"));
    }

    QFont hintFont(QStringLiteral("Microsoft YaHei UI"));
    hintFont.setPixelSize(11);
    painter.setFont(hintFont);
    painter.setPen(QColor(96, 68, 48));
    painter.drawText(QRectF(190.0, 492.0, 336.0, 34.0), Qt::AlignCenter,
                     QStringLiteral("点击想修改的按键图示就可以开始修改"));
}
