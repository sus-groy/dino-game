#pragma once

#include "GameEngine.h"

#include <QImage>
#include <QRectF>
#include <vector>

namespace dino {

enum class UiAction {
    None,
    StartRun,
    BuySpeed,
    BuyJump,
    BuyAccel,
    BuyMetabolism,
    ToggleFreeRun,
    ToggleMute,
    TogglePause
};

struct UiHitbox {
    QRectF virtualRect;
    UiAction action = UiAction::None;
};

class PixelRenderer {
public:
    PixelRenderer();

    const QImage& render(const GameEngine& engine, float elapsedTimeSec, bool muted);
    const std::vector<UiHitbox>& uiHitboxes() const { return m_hitboxes; }

private:
    void drawBackground(QPainter& p, const GameEngine& engine, const BiomePalette& pal, float danger, float t);
    void drawTerrain(QPainter& p, const GameEngine& engine, const BiomePalette& pal, float camX, float camY, float danger, float t);
    void drawEntities(QPainter& p, const GameEngine& engine, float camX, float camY, float danger, float t);
    void drawPlayer(QPainter& p, const GameEngine& engine, float camX, float camY, float danger);
    void drawDoomWall(QPainter& p, const GameEngine& engine, float camX, float camY, float t);
    void drawHud(QPainter& p, const GameEngine& engine, bool muted, float t);
    void drawOverlay(QPainter& p, const GameEngine& engine, float t);

    QImage m_buffer;
    std::vector<UiHitbox> m_hitboxes;
};

} // namespace dino
