#include "ui/SettingsDialog.h"

#include <QApplication>
#include <QCheckBox>
#include <QColor>
#include <QCoreApplication>
#include <QEvent>
#include <QFont>
#include <QKeyEvent>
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
const QColor kMutedGlyph(120, 116, 108);
const QColor kListeningBlue(30, 144, 255);
const QColor kNoteOrange(176, 86, 0);

constexpr int kDialogWidth = 840;
constexpr int kDialogHeight = 660;
constexpr int kKeySize = 56;

QFont uiFont(int pixelSize, bool bold)
{
    QFont font(QStringLiteral("Microsoft YaHei UI"));
    font.setPixelSize(pixelSize);
    font.setBold(bold);
    return font;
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
        painter.setBrush(QColor(58, 58, 58, 90));
        painter.drawRoundedRect(QRectF(2.0, 4.0, width() - 4.0, height() - 5.0),
                                9.0, 9.0);

        const QRectF capRect(1.5, 0.5, width() - 3.0, height() - 5.0);
        QLinearGradient gradient(0.0, 0.0, 0.0, capRect.height());
        gradient.setColorAt(0.0, QColor(252, 251, 247));
        gradient.setColorAt(0.55, QColor(237, 235, 228));
        gradient.setColorAt(1.0, QColor(209, 205, 194));
        painter.setBrush(gradient);
        painter.setPen(QPen(listening_ ? kListeningBlue : QColor(84, 82, 78),
                            listening_ ? 3.2 : 1.4));
        painter.drawRoundedRect(capRect, 9.0, 9.0);

        painter.setPen(QPen(QColor(255, 255, 255, 200), 1.0));
        painter.drawLine(QPointF(capRect.left() + 9.0, capRect.top() + 4.0),
                         QPointF(capRect.right() - 9.0, capRect.top() + 4.0));

        const QString label = keyDisplayName(key_);
        painter.setFont(uiFont(label.size() > 1 ? 15 : 22, true));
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
    setWindowTitle(QStringLiteral("按键设置"));
    setModal(true);
    setFixedSize(kDialogWidth, kDialogHeight);

    p1Up_ = makeKeyCap(current.controls.p1MoveUp, 128, 84);
    p1Left_ = makeKeyCap(current.controls.p1RotateLeft, 64, 148);
    p1Down_ = makeKeyCap(current.controls.p1MoveDown, 128, 148);
    p1Right_ = makeKeyCap(current.controls.p1RotateRight, 192, 148);
    p1Fire_ = makeKeyCap(current.controls.p1Fire, 330, 118);

    p1LmbFireCheck_ = new QCheckBox(QStringLiteral("允许鼠标左键开火"), this);
    p1LmbFireCheck_->setGeometry(470, 132, 260, 32);
    p1LmbFireCheck_->setFont(uiFont(15, true));
    p1LmbFireCheck_->setChecked(current.controls.p1LmbFire);

    p2Up_ = makeKeyCap(current.controls.p2MoveUp, 128, 304);
    p2Left_ = makeKeyCap(current.controls.p2RotateLeft, 64, 368);
    p2Down_ = makeKeyCap(current.controls.p2MoveDown, 128, 368);
    p2Right_ = makeKeyCap(current.controls.p2RotateRight, 192, 368);
    p2Fire_ = makeKeyCap(current.controls.p2Fire, 330, 338);

    fireCooldownSpin_ = new QSpinBox(this);
    fireCooldownSpin_->setGeometry(188, 474, 130, 32);
    fireCooldownSpin_->setFont(uiFont(15, true));
    fireCooldownSpin_->setRange(50, 2000);
    fireCooldownSpin_->setSingleStep(10);
    fireCooldownSpin_->setSuffix(QStringLiteral(" 毫秒"));
    fireCooldownSpin_->setValue(current.fireCooldownMs);

    tankMaxHpSpin_ = new QSpinBox(this);
    tankMaxHpSpin_->setGeometry(498, 474, 130, 32);
    tankMaxHpSpin_->setFont(uiFont(15, true));
    tankMaxHpSpin_->setRange(1, 10);
    tankMaxHpSpin_->setSuffix(QStringLiteral(" 发击毁"));
    tankMaxHpSpin_->setValue(current.tankMaxHp);

    auto *restoreButton = new QPushButton(QStringLiteral("恢复默认设置"), this);
    restoreButton->setGeometry(44, 592, 156, 38);
    restoreButton->setFont(uiFont(18, true));
    restoreButton->setAutoDefault(false);

    auto *okButton = new QPushButton(QStringLiteral("确定"), this);
    okButton->setGeometry(606, 592, 92, 38);
    okButton->setFont(uiFont(18, true));
    okButton->setDefault(true);
    okButton->setStyleSheet(QStringLiteral(
        "QPushButton { background-color: #e0aa3e; color: #2f2208; font-weight: bold; "
        "border: 1px solid #8a641f; border-radius: 4px; padding: 4px 12px; }"
        "QPushButton:hover { background-color: #efbf55; }"));

    auto *cancelButton = new QPushButton(QStringLiteral("取消"), this);
    cancelButton->setGeometry(710, 592, 92, 38);
    cancelButton->setFont(uiFont(18, true));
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
    painter.drawLine(QPointF(48.0, 252.0), QPointF(width() - 48.0, 252.0));

    painter.setFont(uiFont(18, true));
    painter.setPen(kMaroon);
    painter.drawText(QRectF(48.0, 44.0, 200.0, 28.0),
                     Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("玩家 1"));
    painter.drawText(QRectF(48.0, 264.0, 200.0, 28.0),
                     Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("玩家 2"));

    auto capRect = [](KeyCapButton *cap) { return QRectF(cap->geometry()); };
    auto upLabelRect = [&](KeyCapButton *cap) {
        const QRectF rect = capRect(cap);
        return QRectF(rect.right() + 22.0, rect.center().y() - 14.0, 32.0, 28.0);
    };
    auto leftLabelRect = [&](KeyCapButton *cap) {
        const QRectF rect = capRect(cap);
        return QRectF(rect.left() - 40.0, rect.center().y() - 14.0, 28.0, 28.0);
    };
    auto downLabelRect = [&](KeyCapButton *cap) {
        const QRectF rect = capRect(cap);
        return QRectF(rect.center().x() - 16.0, rect.bottom() + 10.0, 32.0, 28.0);
    };
    auto rightLabelRect = [&](KeyCapButton *cap) {
        const QRectF rect = capRect(cap);
        return QRectF(rect.right() + 14.0, rect.center().y() - 14.0, 32.0, 28.0);
    };
    auto fireLabelRect = [&](KeyCapButton *cap) {
        const QRectF rect = capRect(cap);
        return QRectF(rect.right() + 14.0, rect.center().y() - 14.0, 52.0, 28.0);
    };

    auto capRightMid = [&](KeyCapButton *cap) {
        const QRectF rect = capRect(cap);
        return QPointF(rect.right() + 1.0, rect.center().y());
    };
    auto capLeftMid = [&](KeyCapButton *cap) {
        const QRectF rect = capRect(cap);
        return QPointF(rect.left() - 1.0, rect.center().y());
    };
    auto capBottomMid = [&](KeyCapButton *cap) {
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
        painter.setPen(QPen(kMaroon, 1.2));
        painter.drawLine(a, b);
        painter.setPen(Qt::NoPen);
        painter.setBrush(kMaroon);
        painter.drawEllipse(a, 2.4, 2.4);
        painter.drawEllipse(b, 2.4, 2.4);
    };

    const QRectF p1UpLabel = upLabelRect(p1Up_);
    const QRectF p1LeftLabel = leftLabelRect(p1Left_);
    const QRectF p1DownLabel = downLabelRect(p1Down_);
    const QRectF p1RightLabel = rightLabelRect(p1Right_);
    const QRectF p1FireLabel = fireLabelRect(p1Fire_);

    const QRectF p2UpLabel = upLabelRect(p2Up_);
    const QRectF p2LeftLabel = leftLabelRect(p2Left_);
    const QRectF p2DownLabel = downLabelRect(p2Down_);
    const QRectF p2RightLabel = rightLabelRect(p2Right_);
    const QRectF p2FireLabel = fireLabelRect(p2Fire_);

    connector(capRightMid(p1Up_), labelLeftMid(p1UpLabel));
    connector(capLeftMid(p1Left_), labelRightMid(p1LeftLabel));
    connector(capBottomMid(p1Down_), labelTopMid(p1DownLabel));
    connector(capRightMid(p1Right_), labelLeftMid(p1RightLabel));
    connector(capRightMid(p1Fire_), labelLeftMid(p1FireLabel));

    connector(capRightMid(p2Up_), labelLeftMid(p2UpLabel));
    connector(capLeftMid(p2Left_), labelRightMid(p2LeftLabel));
    connector(capBottomMid(p2Down_), labelTopMid(p2DownLabel));
    connector(capRightMid(p2Right_), labelLeftMid(p2RightLabel));
    connector(capRightMid(p2Fire_), labelLeftMid(p2FireLabel));

    painter.setFont(uiFont(17, true));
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

    painter.setFont(uiFont(15, true));
    painter.setPen(kMaroon);
    painter.drawText(QRectF(70.0, 474.0, 110.0, 32.0),
                     Qt::AlignRight | Qt::AlignVCenter, QStringLiteral("连发间隔"));
    painter.drawText(QRectF(360.0, 474.0, 130.0, 32.0),
                     Qt::AlignRight | Qt::AlignVCenter, QStringLiteral("击毁中弹数"));

    if (hasUnboundKeys()) {
        painter.setFont(uiFont(15, true));
        painter.setPen(kNoteOrange);
        painter.drawText(QRectF(60.0, 522.0, width() - 120.0, 30.0),
                         Qt::AlignCenter, QStringLiteral("有按键未绑定，将显示为「无」"));
    }

    painter.setFont(uiFont(15, true));
    painter.setPen(QColor(84, 58, 38));
    painter.drawText(QRectF(220.0, 592.0, 360.0, 38.0), Qt::AlignCenter,
                     QStringLiteral("点击想修改的按键图示就可以开始修改"));
}
