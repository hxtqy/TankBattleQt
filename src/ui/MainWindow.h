#pragma once

#include <QMainWindow>

#include "core/GameState.h"
#include "ui/ControlSettings.h"

class GameCanvas;
class QEvent;
class QStackedWidget;
class QWidget;

class MainWindow final : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void showMenu();
    void startGame(tank::core::GameMode mode);
    void openSettings();

    QStackedWidget *stack_ = nullptr;
    QWidget *menuPage_ = nullptr;
    QWidget *gamePage_ = nullptr;
    GameCanvas *canvas_ = nullptr;
    GameSettings settings_;
    tank::core::GameMode lastMode_ = tank::core::GameMode::VsBot;
};
