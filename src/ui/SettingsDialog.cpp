#include "ui/SettingsDialog.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QKeySequenceEdit>
#include <QMessageBox>
#include <QSpinBox>
#include <QString>
#include <QtGlobal>

namespace {

int keyFromSequence(const QKeySequence &sequence)
{
    if (sequence.isEmpty()) {
        return 0;
    }
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    return static_cast<int>(sequence[0].key());
#else
    return sequence[0] & ~Qt::KeyboardModifierMask;
#endif
}

QKeySequenceEdit *makeKeyEdit(int key, QWidget *parent)
{
    return new QKeySequenceEdit(QKeySequence(key), parent);
}

void addControlRows(QFormLayout *form, const QString &prefix, int up, int down,
                    int left, int right, int fire,
                    QKeySequenceEdit *&upEdit, QKeySequenceEdit *&downEdit,
                    QKeySequenceEdit *&leftEdit, QKeySequenceEdit *&rightEdit,
                    QKeySequenceEdit *&fireEdit, QWidget *parent)
{
    upEdit = makeKeyEdit(up, parent);
    downEdit = makeKeyEdit(down, parent);
    leftEdit = makeKeyEdit(left, parent);
    rightEdit = makeKeyEdit(right, parent);
    fireEdit = makeKeyEdit(fire, parent);

    form->addRow(prefix + QStringLiteral(" Move Up"), upEdit);
    form->addRow(prefix + QStringLiteral(" Move Down"), downEdit);
    form->addRow(prefix + QStringLiteral(" Rotate Left"), leftEdit);
    form->addRow(prefix + QStringLiteral(" Rotate Right"), rightEdit);
    form->addRow(prefix + QStringLiteral(" Fire"), fireEdit);
}

} // namespace

SettingsDialog::SettingsDialog(const GameSettings &current, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("Settings / 游戏设置"));

    auto *form = new QFormLayout(this);

    addControlRows(form, QStringLiteral("P1"),
                   current.controls.p1MoveUp, current.controls.p1MoveDown,
                   current.controls.p1RotateLeft, current.controls.p1RotateRight,
                   current.controls.p1Fire,
                   p1UpEdit_, p1DownEdit_, p1LeftEdit_, p1RightEdit_, p1FireEdit_,
                   this);

    p1LmbFireCheck_ = new QCheckBox(QStringLiteral("Enable P1 LMB fire"), this);
    p1LmbFireCheck_->setChecked(current.controls.p1LmbFire);
    form->addRow(QStringLiteral("P1 Mouse Fire"), p1LmbFireCheck_);

    addControlRows(form, QStringLiteral("P2"),
                   current.controls.p2MoveUp, current.controls.p2MoveDown,
                   current.controls.p2RotateLeft, current.controls.p2RotateRight,
                   current.controls.p2Fire,
                   p2UpEdit_, p2DownEdit_, p2LeftEdit_, p2RightEdit_, p2FireEdit_,
                   this);

    fireCooldownSpin_ = new QSpinBox(this);
    fireCooldownSpin_->setRange(50, 2000);
    fireCooldownSpin_->setSingleStep(10);
    fireCooldownSpin_->setSuffix(QStringLiteral(" ms"));
    fireCooldownSpin_->setValue(current.fireCooldownMs);
    form->addRow(QStringLiteral("Fire Interval"), fireCooldownSpin_);

    tankMaxHpSpin_ = new QSpinBox(this);
    tankMaxHpSpin_->setRange(1, 10);
    tankMaxHpSpin_->setSuffix(QStringLiteral(" hits"));
    tankMaxHpSpin_->setValue(current.tankMaxHp);
    form->addRow(QStringLiteral("Tank Hits To Kill"), tankMaxHpSpin_);

    auto *buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &SettingsDialog::onAccept);
    connect(buttons, &QDialogButtonBox::rejected, this, &SettingsDialog::reject);
    form->addRow(buttons);
}

GameSettings SettingsDialog::settings() const
{
    GameSettings result;
    result.controls.p1MoveUp = keyFromSequence(p1UpEdit_->keySequence());
    result.controls.p1MoveDown = keyFromSequence(p1DownEdit_->keySequence());
    result.controls.p1RotateLeft = keyFromSequence(p1LeftEdit_->keySequence());
    result.controls.p1RotateRight = keyFromSequence(p1RightEdit_->keySequence());
    result.controls.p1Fire = keyFromSequence(p1FireEdit_->keySequence());
    result.controls.p1LmbFire = p1LmbFireCheck_->isChecked();

    result.controls.p2MoveUp = keyFromSequence(p2UpEdit_->keySequence());
    result.controls.p2MoveDown = keyFromSequence(p2DownEdit_->keySequence());
    result.controls.p2RotateLeft = keyFromSequence(p2LeftEdit_->keySequence());
    result.controls.p2RotateRight = keyFromSequence(p2RightEdit_->keySequence());
    result.controls.p2Fire = keyFromSequence(p2FireEdit_->keySequence());

    result.fireCooldownMs = fireCooldownSpin_->value();
    result.tankMaxHp = tankMaxHpSpin_->value();
    return result;
}

void SettingsDialog::onAccept()
{
    const QKeySequenceEdit *edits[] = {
        p1UpEdit_, p1DownEdit_, p1LeftEdit_, p1RightEdit_, p1FireEdit_,
        p2UpEdit_, p2DownEdit_, p2LeftEdit_, p2RightEdit_, p2FireEdit_,
    };
    for (const QKeySequenceEdit *edit : edits) {
        if (edit->keySequence().isEmpty()) {
            QMessageBox::warning(
                this, QStringLiteral("Settings / 游戏设置"),
                QStringLiteral("Every key binding must be set; empty keys are not allowed."));
            return;
        }
    }
    accept();
}
