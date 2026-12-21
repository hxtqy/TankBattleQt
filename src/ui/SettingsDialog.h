#pragma once

#include <QDialog>
#include <QList>

#include "ui/ControlSettings.h"

class KeyCapButton;
class QCheckBox;
class QEvent;
class QPaintEvent;
class QSpinBox;

class SettingsDialog final : public QDialog
{
    Q_OBJECT

public:
    explicit SettingsDialog(const GameSettings &current, QWidget *parent = nullptr);

    GameSettings settings() const;

protected:
    void paintEvent(QPaintEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    KeyCapButton *makeKeyCap(int key, int x, int y);
    QList<KeyCapButton *> keyCaps() const;
    void startListening(KeyCapButton *button);
    void stopListening();
    void assignKey(KeyCapButton *button, int key);
    void resetDefaults();
    bool hasUnboundKeys() const;

    KeyCapButton *p1Up_ = nullptr;
    KeyCapButton *p1Left_ = nullptr;
    KeyCapButton *p1Down_ = nullptr;
    KeyCapButton *p1Right_ = nullptr;
    KeyCapButton *p1Fire_ = nullptr;

    KeyCapButton *p2Up_ = nullptr;
    KeyCapButton *p2Left_ = nullptr;
    KeyCapButton *p2Down_ = nullptr;
    KeyCapButton *p2Right_ = nullptr;
    KeyCapButton *p2Fire_ = nullptr;

    QCheckBox *p1LmbFireCheck_ = nullptr;
    QSpinBox *fireCooldownSpin_ = nullptr;
    QSpinBox *tankMaxHpSpin_ = nullptr;
    KeyCapButton *activeKeyCap_ = nullptr;
};
