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

const QColor kMaroon("#e0f9ff");
const QColor kMutedGlyph("#9facc4");
const QColor kListeningBlue("#5efee0");
const QColor kNoteOrange("#ffbe6a");
constexpr int kDialogWidth = 668;
constexpr int kDialogHeight = 402;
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
        gradient.setColorAt(0.0, QColor("#435573"));
        gradient.setColorAt(0.55, QColor("#273950"));
        gradient.setColorAt(1.0, QColor("#162238"));
        painter.setBrush(gradient);
        painter.setPen(
            QPen(listening_ ? kListeningBlue : QColor("#667995"), listening_ ? 3.2 : 1.4));
        painter.drawRoundedRect(capRect, 9.0, 9.0);

        painter.setPen(QPen(QColor(255, 255, 255, 90), 1.0));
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
    setStyleSheet(QStringLiteral(
        "QCheckBox{color:#cce1ef;}QSpinBox{background:#0d1625;color:#8cf3dd;border:1px solid "
        "#466782;padding-left:6px;}"
        "QPushButton{background:#26384e;color:#f6fbff;border:2px solid #51647c;border-bottom:4px "
        "solid #090f19;}"
        "QPushButton:hover{border-color:#5edae2;} QPushButton:pressed{background:#102436;}"));
    setFixedSize(kDialogWidth, kDialogHeight);

    p1Up_ = makeKeyCap(current.controls.p1MoveUp, 156, 54);
    p1Left_ = makeKeyCap(current.controls.p1RotateLeft, 252, 54);
    p1Down_ = makeKeyCap(current.controls.p1MoveDown, 348, 54);
    p1Right_ = makeKeyCap(current.controls.p1RotateRight, 444, 54);
    p1Fire_ = makeKeyCap(current.controls.p1Fire, 540, 54);

    p1LmbFireCheck_ = new QCheckBox(QStringLiteral("允许鼠标左键开火"), this);
    p1LmbFireCheck_->setGeometry(45, 198, 260, 32);
    p1LmbFireCheck_->setFont(uiFont(15, true));
    p1LmbFireCheck_->setChecked(current.controls.p1LmbFire);

    p2Up_ = makeKeyCap(current.controls.p2MoveUp, 156, 124);
    p2Left_ = makeKeyCap(current.controls.p2RotateLeft, 252, 124);
    p2Down_ = makeKeyCap(current.controls.p2MoveDown, 348, 124);
    p2Right_ = makeKeyCap(current.controls.p2RotateRight, 444, 124);
    p2Fire_ = makeKeyCap(current.controls.p2Fire, 540, 124);

    fireCooldownSpin_ = new QSpinBox(this);
    fireCooldownSpin_->setGeometry(150, 241, 130, 32);
    fireCooldownSpin_->setFont(uiFont(15, true));
    fireCooldownSpin_->setRange(50, 2000);
    fireCooldownSpin_->setSingleStep(10);
    fireCooldownSpin_->setSuffix(QStringLiteral(" 毫秒"));
    fireCooldownSpin_->setValue(current.fireCooldownMs);

    tankMaxHpSpin_ = new QSpinBox(this);
    tankMaxHpSpin_->setGeometry(460, 241, 130, 32);
    tankMaxHpSpin_->setFont(uiFont(15, true));
    tankMaxHpSpin_->setRange(1, 10);
    tankMaxHpSpin_->setSuffix(QStringLiteral(" 发击毁"));
    tankMaxHpSpin_->setValue(current.tankMaxHp);

    auto *restoreButton = new QPushButton(QStringLiteral("恢复默认设置"), this);
    restoreButton->setGeometry(28, 338, 156, 38);
    restoreButton->setFont(uiFont(18, true));
    restoreButton->setAutoDefault(false);

    auto *okButton = new QPushButton(QStringLiteral("确定"), this);
    okButton->setGeometry(436, 338, 92, 38);
    okButton->setFont(uiFont(18, true));
    okButton->setDefault(true);
    okButton->setStyleSheet(QStringLiteral(
        "QPushButton { background-color: #e0aa3e; color: #2f2208; font-weight: bold; "
        "border: 1px solid #8a641f; border-radius: 4px; padding: 4px 12px; }"
        "QPushButton:hover { background-color: #efbf55; }"));

    auto *cancelButton = new QPushButton(QStringLiteral("取消"), this);
    cancelButton->setGeometry(540, 338, 92, 38);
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

    painter.fillRect(rect(), QColor("#101929"));
    painter.fillRect(0, 0, width(), 4, QColor("#52dfce"));
    painter.setFont(uiFont(16, true));
    painter.setPen(QColor("#acbfd9"));
    const QStringList labels{QStringLiteral("上"), QStringLiteral("左"), QStringLiteral("下"),
                             QStringLiteral("右"), QStringLiteral("开火")};
    for (int i = 0; i < labels.size(); ++i)
        painter.drawText(QRect(156 + 96 * i, 17, 56, 30), Qt::AlignCenter, labels[i]);
    for (int player = 0; player < 2; ++player) {
        QColor accent(player ? "#ffaf59" : "#52dfce");
        painter.fillRect(24, 50 + 70 * player, 620, 62, QColor("#19263a"));
        painter.fillRect(24, 50 + 70 * player, 4, 62, accent);
        painter.setPen(accent);
        painter.setFont(uiFont(18, true));
        painter.drawText(QRect(34, 50 + 70 * player, 100, 62), Qt::AlignCenter,
                         QStringLiteral("玩家 %1").arg(player + 1));
    }
    painter.setFont(uiFont(15, true));
    painter.setPen(kMaroon);
    painter.drawText(QRect(45, 241, 102, 32), Qt::AlignVCenter, QStringLiteral("连发间隔"));
    painter.drawText(QRect(345, 241, 110, 32), Qt::AlignVCenter, QStringLiteral("击毁中弹数"));
    painter.setPen(hasUnboundKeys() ? kNoteOrange : QColor("#a5bed3"));
    painter.drawText(QRect(20, 284, width() - 40, 40), Qt::AlignCenter,
                     hasUnboundKeys() ? QStringLiteral("有按键未绑定，将显示为「无」")
                                      : QStringLiteral("点击想修改的按键图示就可以开始修改"));
}
