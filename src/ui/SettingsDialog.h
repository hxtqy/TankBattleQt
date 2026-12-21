#pragma once

#include <QDialog>

#include "ui/ControlSettings.h"

class QCheckBox;
class QKeySequenceEdit;
class QSpinBox;

class SettingsDialog final : public QDialog
{
    Q_OBJECT

public:
    explicit SettingsDialog(const GameSettings &current, QWidget *parent = nullptr);

    GameSettings settings() const;

private slots:
    void onAccept();

private:
    QKeySequenceEdit *p1UpEdit_ = nullptr;
    QKeySequenceEdit *p1DownEdit_ = nullptr;
    QKeySequenceEdit *p1LeftEdit_ = nullptr;
    QKeySequenceEdit *p1RightEdit_ = nullptr;
    QKeySequenceEdit *p1FireEdit_ = nullptr;

    QKeySequenceEdit *p2UpEdit_ = nullptr;
    QKeySequenceEdit *p2DownEdit_ = nullptr;
    QKeySequenceEdit *p2LeftEdit_ = nullptr;
    QKeySequenceEdit *p2RightEdit_ = nullptr;
    QKeySequenceEdit *p2FireEdit_ = nullptr;

    QCheckBox *p1LmbFireCheck_ = nullptr;
    QSpinBox *fireCooldownSpin_ = nullptr;
    QSpinBox *tankMaxHpSpin_ = nullptr;
};
