#include "ui/MainWindow.h"

#include <QString>

#include "core/GameConfig.h"
#include "render/GameCanvas.h"

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , canvas_(new GameCanvas(this))
{
    setWindowTitle(QStringLiteral("Tank Battle - Qt C++ (Phase 0 Smoke Test)"));
    resize(tank::core::WindowWidth, tank::core::WindowHeight);
    setCentralWidget(canvas_);
    canvas_->setFocus(Qt::OtherFocusReason);
}
