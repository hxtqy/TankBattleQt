#pragma once

#include <QMainWindow>

#include "core/GameState.h"
#include "ui/ControlSettings.h"

class GameCanvas;
class QStackedWidget;
class QWidget;

class MainWindow final : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

private:
    void showMenu();
    void startGame(tank::core::GameMode mode);
    void openSettings();

    QStackedWidget *stack_ = nullptr;
    QWidget *menuPage_ = nullptr;
    QWidget *gamePage_ = nullptr;
    GameCanvas *canvas_ = nullptr;
    GameSettings settings_;
};
