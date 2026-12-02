#include "GameWidget.h"

#include <QFocusEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <algorithm>

namespace dino {

GameWidget::GameWidget(QWidget* parent)
    : QWidget(parent) {
    setFocusPolicy(Qt::StrongFocus);
    setMinimumSize(480, 270);
    setAttribute(Qt::WA_OpaquePaintEvent);

    m_engine.loadProgress();

    m_clock.start();
    connect(&m_timer, &QTimer::timeout, this, &GameWidget::onTick);
    m_timer.start(16); // ~60 FPS
}

GameWidget::~GameWidget() {
    m_engine.saveProgress();
}

void GameWidget::toggleMute() {
    m_audio.setMuted(!m_audio.isMuted());
    update();
}

void GameWidget::resetProgress() {
    m_engine.resetSavedProgress();
    update();
}

QRectF GameWidget::computeTargetRect() const {
    float w = static_cast<float>(width());
    float h = static_cast<float>(height());
    float targetAspect = static_cast<float>(VIRTUAL_WIDTH) / static_cast<float>(VIRTUAL_HEIGHT);
    float currentAspect = w / std::max(1.0f, h);

    if (currentAspect > targetAspect) {
        float drawW = h * targetAspect;
        float offsetX = (w - drawW) * 0.5f;
        return QRectF(offsetX, 0.0f, drawW, h);
    } else {
        float drawH = w / targetAspect;
        float offsetY = (h - drawH) * 0.5f;
        return QRectF(0.0f, offsetY, w, drawH);
    }
}

void GameWidget::onTick() {
    float dt = static_cast<float>(m_clock.restart()) / 1000.0f;
    dt = std::clamp(dt, 0.001f, 0.05f);
    m_elapsedSec += dt;

    if (m_engine.phase() == GamePhase::Playing) {
        m_engine.update(dt, m_input);
        m_input.jumpPressedThisFrame = false;
        dispatchEngineAudio();
    } else {
        m_input.jumpPressedThisFrame = false;
    }

    m_audio.setPlaying(m_engine.phase() == GamePhase::Playing, m_engine.dangerFactor());
    update();
}

void GameWidget::dispatchEngineAudio() {
    EngineEvents ev = m_engine.consumeEvents();
    if (ev.jumped) m_audio.playCue(AudioCue::Jump);
    if (ev.landed) m_audio.playCue(AudioCue::Land);
    if (ev.ate) m_audio.playCue(AudioCue::Eat);
    if (ev.bounced) m_audio.playCue(AudioCue::DinoBounce);
    if (ev.hitHazard) m_audio.playCue(AudioCue::BoulderHit);
    if (ev.meteorImpact) m_audio.playCue(AudioCue::MeteorImpact);
    if (ev.dashed) m_audio.playCue(AudioCue::Dash);
    if (ev.died) m_audio.playCue(AudioCue::GameOver);
}

void GameWidget::paintEvent(QPaintEvent*) {
    const QImage& frame = m_renderer.render(m_engine, m_elapsedSec, m_audio.isMuted());
    QPainter p(this);
    p.fillRect(rect(), QColor(10, 8, 12));
    p.setRenderHint(QPainter::SmoothPixmapTransform, false);
    p.drawImage(computeTargetRect(), frame);
}

void GameWidget::handleUiAction(UiAction action) {
    switch (action) {
    case UiAction::StartRun:
        m_engine.startNewRun();
        break;
    case UiAction::BuySpeed:
        if (m_engine.buyUpgrade(0)) {
            m_engine.saveProgress();
            m_audio.playCue(AudioCue::UpgradeBuy);
        }
        break;
    case UiAction::BuyJump:
        if (m_engine.buyUpgrade(1)) {
            m_engine.saveProgress();
            m_audio.playCue(AudioCue::UpgradeBuy);
        }
        break;
    case UiAction::BuyAccel:
        if (m_engine.buyUpgrade(2)) {
            m_engine.saveProgress();
            m_audio.playCue(AudioCue::UpgradeBuy);
        }
        break;
    case UiAction::BuyMetabolism:
        if (m_engine.buyUpgrade(3)) {
            m_engine.saveProgress();
            m_audio.playCue(AudioCue::UpgradeBuy);
        }
        break;
    case UiAction::ToggleFreeRun:
        m_engine.setFreeRunMode(!m_engine.freeRunMode());
        break;
    case UiAction::ToggleMute:
        toggleMute();
        break;
    case UiAction::TogglePause:
        m_engine.togglePause();
        break;
    case UiAction::None:
        break;
    }
    update();
}

void GameWidget::keyPressEvent(QKeyEvent* event) {
    if (event->isAutoRepeat()) {
        return;
    }

    int key = event->key();
    if (key == Qt::Key_M) {
        toggleMute();
        return;
    }

    if (m_engine.phase() == GamePhase::Title || m_engine.phase() == GamePhase::GameOver) {
        switch (key) {
        case Qt::Key_Space:
        case Qt::Key_Return:
        case Qt::Key_Enter:
            handleUiAction(UiAction::StartRun);
            return;
        case Qt::Key_1:
            handleUiAction(UiAction::BuySpeed);
            return;
        case Qt::Key_2:
            handleUiAction(UiAction::BuyJump);
            return;
        case Qt::Key_3:
            handleUiAction(UiAction::BuyAccel);
            return;
        case Qt::Key_4:
            handleUiAction(UiAction::BuyMetabolism);
            return;
        case Qt::Key_F:
            handleUiAction(UiAction::ToggleFreeRun);
            return;
        default:
            break;
        }
    }

    if (key == Qt::Key_P || key == Qt::Key_Escape) {
        m_engine.togglePause();
        update();
        return;
    }

    if (key == Qt::Key_R && (m_engine.phase() == GamePhase::Paused || m_engine.phase() == GamePhase::GameOver)) {
        m_engine.startNewRun();
        update();
        return;
    }

    switch (key) {
    case Qt::Key_Left:
    case Qt::Key_A:
        m_input.left = true;
        break;
    case Qt::Key_Right:
    case Qt::Key_D:
        m_input.right = true;
        break;
    case Qt::Key_Up:
    case Qt::Key_W:
    case Qt::Key_Space:
        m_input.jumpHeld = true;
        m_input.jumpPressedThisFrame = true;
        break;
    case Qt::Key_Down:
    case Qt::Key_S:
        m_input.duck = true;
        break;
    case Qt::Key_Shift:
    case Qt::Key_K:
        m_input.dash = true;
        break;
    default:
        QWidget::keyPressEvent(event);
        break;
    }
}

void GameWidget::keyReleaseEvent(QKeyEvent* event) {
    if (event->isAutoRepeat()) {
        return;
    }
    switch (event->key()) {
    case Qt::Key_Left:
    case Qt::Key_A:
        m_input.left = false;
        break;
    case Qt::Key_Right:
    case Qt::Key_D:
        m_input.right = false;
        break;
    case Qt::Key_Up:
    case Qt::Key_W:
    case Qt::Key_Space:
        m_input.jumpHeld = false;
        break;
    case Qt::Key_Down:
    case Qt::Key_S:
        m_input.duck = false;
        break;
    case Qt::Key_Shift:
    case Qt::Key_K:
        m_input.dash = false;
        break;
    default:
        QWidget::keyReleaseEvent(event);
        break;
    }
}

void GameWidget::mousePressEvent(QMouseEvent* event) {
    if (event->button() != Qt::LeftButton) {
        return;
    }
    QRectF target = computeTargetRect();
    if (!target.contains(event->position())) {
        return;
    }
    float vx = static_cast<float>((event->position().x() - target.x()) / target.width()) * static_cast<float>(VIRTUAL_WIDTH);
    float vy = static_cast<float>((event->position().y() - target.y()) / target.height()) * static_cast<float>(VIRTUAL_HEIGHT);
    QPointF vPt(vx, vy);

    for (const auto& hb : m_renderer.uiHitboxes()) {
        if (hb.virtualRect.contains(vPt)) {
            handleUiAction(hb.action);
            return;
        }
    }
}

void GameWidget::focusOutEvent(QFocusEvent*) {
    m_input = {};
}

} // namespace dino
