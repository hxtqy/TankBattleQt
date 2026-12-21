#pragma once

#include <QMainWindow>

class GameCanvas;

class MainWindow final : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

private:
    GameCanvas *canvas_ = nullptr;
};
