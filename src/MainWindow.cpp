#include "MainWindow.h"
#include "GameWidget.h"

#include <QAction>
#include <QKeySequence>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>

namespace dino {

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent) {
    setWindowTitle("Dino Run DX: Endless Extinction");
    resize(960, 540);

    m_gameWidget = new GameWidget(this);
    setCentralWidget(m_gameWidget);

    QMenu* gameMenu = menuBar()->addMenu("&Game");
    QAction* newRunAct = gameMenu->addAction("New Run");
    connect(newRunAct, &QAction::triggered, this, [this]() {
        m_gameWidget->engine().startNewRun();
        m_gameWidget->setFocus();
    });

    QAction* muteAct = gameMenu->addAction("Toggle Audio (M)");
    connect(muteAct, &QAction::triggered, this, [this]() {
        m_gameWidget->toggleMute();
        m_gameWidget->setFocus();
    });

    QAction* resetAct = gameMenu->addAction("Reset Saved DNA & High Score...");
    connect(resetAct, &QAction::triggered, this, [this]() {
        auto res = QMessageBox::question(
            this,
            "Reset Progress",
            "Reset all saved DNA, upgrades, and high scores?",
            QMessageBox::Yes | QMessageBox::No
        );
        if (res == QMessageBox::Yes) {
            m_gameWidget->resetProgress();
        }
        m_gameWidget->setFocus();
    });

    gameMenu->addSeparator();
    QAction* quitAct = gameMenu->addAction("Quit");
    quitAct->setShortcut(QKeySequence::Quit);
    connect(quitAct, &QAction::triggered, this, &QMainWindow::close);

    QMenu* viewMenu = menuBar()->addMenu("&View");
    QAction* fullAct = viewMenu->addAction("Toggle Fullscreen");
    fullAct->setShortcut(QKeySequence(Qt::Key_F11));
    connect(fullAct, &QAction::triggered, this, [this]() {
        if (isFullScreen()) {
            showNormal();
        } else {
            showFullScreen();
        }
        m_gameWidget->setFocus();
    });

    m_gameWidget->setFocus();
}

} // namespace dino
