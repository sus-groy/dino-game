#pragma once

#include "GameEngine.h"
#include "PixelRenderer.h"
#include "RetroAudio.h"

#include <QElapsedTimer>
#include <QRectF>
#include <QTimer>
#include <QWidget>

namespace dino {

class GameWidget : public QWidget {
    Q_OBJECT
public:
    explicit GameWidget(QWidget* parent = nullptr);
    ~GameWidget() override;

    GameEngine& engine() { return m_engine; }
    void toggleMute();
    void resetProgress();

protected:
    void paintEvent(QPaintEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;

private slots:
    void onTick();

private:
    QRectF computeTargetRect() const;
    void handleUiAction(UiAction action);
    void dispatchEngineAudio();

    GameEngine m_engine;
    PixelRenderer m_renderer;
    RetroAudio m_audio;

    QTimer m_timer;
    QElapsedTimer m_clock;
    float m_elapsedSec = 0.0f;

    InputState m_input;
};

} // namespace dino
