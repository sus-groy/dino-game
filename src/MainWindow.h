#pragma once

#include <QMainWindow>

namespace dino {

class GameWidget;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

private:
    GameWidget* m_gameWidget = nullptr;
};

} // namespace dino
