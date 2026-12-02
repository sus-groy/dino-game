#include "PixelRenderer.h"
#include "PixelSprites.h"

#include <QFont>
#include <QLinearGradient>
#include <QPainter>
#include <QPolygonF>
#include <algorithm>
#include <cmath>

namespace dino {

namespace {

QColor mixColor(const QColor& a, const QColor& b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return QColor(
        static_cast<int>(a.red() + (b.red() - a.red()) * t),
        static_cast<int>(a.green() + (b.green() - a.green()) * t),
        static_cast<int>(a.blue() + (b.blue() - a.blue()) * t),
        static_cast<int>(a.alpha() + (b.alpha() - a.alpha()) * t)
    );
}

QFont pixelFont(int pxSize, bool bold = false) {
    QFont f("Monospace");
    f.setPixelSize(pxSize);
    f.setBold(bold);
    f.setStyleStrategy(QFont::NoAntialias);
    return f;
}

void drawShadowText(QPainter& p, int x, int y, const QString& text, const QColor& color, int pxSize = 9, bool bold = false) {
    p.setFont(pixelFont(pxSize, bold));
    p.setPen(QColor(14, 12, 18, 220));
    p.drawText(x + 1, y + 1, text);
    p.setPen(color);
    p.drawText(x, y, text);
}

void drawCenteredText(QPainter& p, const QRect& rect, const QString& text, const QColor& color, int pxSize = 9, bool bold = false) {
    p.setFont(pixelFont(pxSize, bold));
    p.setPen(QColor(14, 12, 18, 220));
    p.drawText(rect.translated(1, 1), Qt::AlignCenter, text);
    p.setPen(color);
    p.drawText(rect, Qt::AlignCenter, text);
}

} // namespace

PixelRenderer::PixelRenderer()
    : m_buffer(VIRTUAL_WIDTH, VIRTUAL_HEIGHT, QImage::Format_ARGB32_Premultiplied) {
}

const QImage& PixelRenderer::render(const GameEngine& engine, float elapsedTimeSec, bool muted) {
    m_hitboxes.clear();

    QPainter p(&m_buffer);
    p.setRenderHint(QPainter::Antialiasing, false);
    p.setRenderHint(QPainter::TextAntialiasing, false);

    float shake = engine.shakeAmount();
    float shakeX = (shake > 0.1f) ? std::sin(elapsedTimeSec * 67.0f) * shake : 0.0f;
    float shakeY = (shake > 0.1f) ? std::cos(elapsedTimeSec * 83.0f) * shake : 0.0f;

    float camX = engine.cameraX() + shakeX;
    float camY = engine.cameraY() + shakeY;
    float danger = engine.dangerFactor();
    BiomePalette pal = TerrainSystem::paletteAtDistance(engine.distanceMeters());

    drawBackground(p, engine, pal, danger, elapsedTimeSec);
    drawTerrain(p, engine, pal, camX, camY, danger, elapsedTimeSec);
    drawEntities(p, engine, camX, camY, danger, elapsedTimeSec);
    drawPlayer(p, engine, camX, camY, danger);
    drawDoomWall(p, engine, camX, camY, elapsedTimeSec);
    drawHud(p, engine, muted, elapsedTimeSec);

    if (engine.phase() != GamePhase::Playing) {
        drawOverlay(p, engine, elapsedTimeSec);
    }

    p.end();
    return m_buffer;
}

void PixelRenderer::drawBackground(QPainter& p, const GameEngine& engine, const BiomePalette& pal, float danger, float t) {
    // Sky gradient shifts toward blood-red when Wall of Doom approaches!
    QColor skyTop = mixColor(pal.skyTop, QColor(92, 10, 16), danger * 0.85f);
    QColor skyBot = mixColor(pal.skyBottom, QColor(218, 46, 28), danger * 0.82f);

    QLinearGradient skyGrad(0, 0, 0, VIRTUAL_HEIGHT);
    skyGrad.setColorAt(0.0, skyTop);
    skyGrad.setColorAt(0.75, skyBot);
    skyGrad.setColorAt(1.0, skyBot);
    p.fillRect(0, 0, VIRTUAL_WIDTH, VIRTUAL_HEIGHT, skyGrad);

    // Prehistoric Sun / Eclipse disc
    int sunX = 365 - static_cast<int>(std::fmod(engine.cameraX() * 0.015f, 420.0f));
    if (sunX < -40) sunX += 480;
    int sunY = 54;
    QColor sunColor = mixColor(QColor(255, 240, 178), QColor(255, 72, 32), danger);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(sunColor.red(), sunColor.green(), sunColor.blue(), 60));
    p.drawEllipse(sunX - 24, sunY - 24, 48, 48);
    p.setBrush(sunColor);
    p.drawEllipse(sunX - 15, sunY - 15, 30, 30);

    // Distant volcano/mountain parallax layer 1 (0.15x, subtle vertical parallax)
    float farParY = -engine.cameraY() * 0.14f;
    QColor farCol = mixColor(pal.farMountain, QColor(28, 10, 14), danger * 0.78f);
    p.setBrush(farCol);
    {
        QPolygonF poly;
        poly << QPointF(0, VIRTUAL_HEIGHT + 240);
        float scroll = engine.cameraX() * 0.14f;
        for (int sx = 0; sx <= VIRTUAL_WIDTH + 16; sx += 16) {
            float wx = static_cast<float>(sx) + scroll;
            float h = 112.0f + farParY + std::sin(wx * 0.012f) * 26.0f + std::cos(wx * 0.031f) * 14.0f;
            poly << QPointF(sx, h);
        }
        poly << QPointF(VIRTUAL_WIDTH + 16, VIRTUAL_HEIGHT + 240);
        p.drawPolygon(poly);
    }

    // Distant smoking volcanoes on the far ridge
    for (int v = -1; v <= 3; ++v) {
        float period = 240.0f;
        float vx = v * period - std::fmod(engine.cameraX() * 0.14f, period);
        if (vx < -60.0f) vx += period * 4.0f;
        QPolygonF cone;
        cone << QPointF(vx - 34, 158 + farParY) << QPointF(vx - 7, 88 + farParY)
             << QPointF(vx + 7, 88 + farParY) << QPointF(vx + 34, 158 + farParY);
        p.setBrush(farCol.darker(112));
        p.drawPolygon(cone);
        // Volcano plume
        p.setBrush(QColor(210, 120, 90, 90));
        int puffY = static_cast<int>(82 + farParY) - static_cast<int>(std::fmod(t * 14.0f + v * 7.0f, 18.0f));
        p.drawRect(static_cast<int>(vx) - 4, puffY, 8, 5);
        p.drawRect(static_cast<int>(vx) - 7, puffY - 6, 11, 5);
    }

    // Mid-ground mountain/jungle ridge layer 2 (0.32x)
    float midParY = -engine.cameraY() * 0.28f;
    QColor midCol = mixColor(pal.midMountain, QColor(18, 8, 10), danger * 0.85f);
    p.setBrush(midCol);
    {
        QPolygonF poly;
        poly << QPointF(0, VIRTUAL_HEIGHT + 240);
        float scroll = engine.cameraX() * 0.32f;
        for (int sx = 0; sx <= VIRTUAL_WIDTH + 12; sx += 12) {
            float wx = static_cast<float>(sx) + scroll;
            float h = 152.0f + midParY + std::sin(wx * 0.018f + 1.1f) * 20.0f + std::sin(wx * 0.047f) * 9.0f;
            poly << QPointF(sx, h);
        }
        poly << QPointF(VIRTUAL_WIDTH + 12, VIRTUAL_HEIGHT + 240);
        p.drawPolygon(poly);
    }
}

void PixelRenderer::drawTerrain(QPainter& p, const GameEngine& engine, const BiomePalette& pal, float camX, float camY, float danger, float t) {
    const auto& samples = engine.terrain().samples();
    if (samples.empty()) {
        return;
    }

    QColor topCol = mixColor(pal.groundTop, QColor(16, 10, 12), danger * 0.85f);
    QColor fillCol = mixColor(pal.groundFill, QColor(12, 8, 10), danger * 0.88f);
    QColor deepCol = mixColor(pal.groundDeep, QColor(8, 5, 8), danger * 0.90f);
    QColor dec1 = mixColor(pal.decorPrimary, QColor(12, 8, 10), danger * 0.85f);
    QColor dec2 = mixColor(pal.decorSecondary, QColor(28, 14, 14), danger * 0.78f);

    int startIdx = engine.terrain().startIndex();
    int minVisible = std::max(0, static_cast<int>(std::floor((camX - 24.0f) / TERRAIN_STEP)) - startIdx);
    int maxVisible = std::min(static_cast<int>(samples.size()) - 1, static_cast<int>(std::ceil((camX + VIRTUAL_WIDTH + 24.0f) / TERRAIN_STEP)) - startIdx);

    if (minVisible >= maxVisible) {
        return;
    }

    // Pass 1: Continuous Earth Body (seamless across cave entrances, bridges, and exits!)
    {
        int segStart = minVisible;
        while (segStart <= maxVisible) {
            if (samples[segStart].isPit) {
                int pitEnd = segStart;
                while (pitEnd <= maxVisible && samples[pitEnd].isPit) {
                    ++pitEnd;
                }
                float x0 = static_cast<float>(startIdx + segStart) * TERRAIN_STEP - camX;
                float x1 = static_cast<float>(startIdx + pitEnd) * TERRAIN_STEP - camX;
                QLinearGradient abyssGrad(0, VIRTUAL_HEIGHT - 45, 0, VIRTUAL_HEIGHT);
                abyssGrad.setColorAt(0.0, QColor(20, 8, 12, 0));
                abyssGrad.setColorAt(1.0, QColor(235, 72, 24, 180));
                p.fillRect(QRectF(x0, VIRTUAL_HEIGHT - 45, x1 - x0, 45), abyssGrad);
                segStart = pitEnd;
                continue;
            }

            int segEnd = segStart;
            while (segEnd <= maxVisible && !samples[segEnd].isPit) {
                ++segEnd;
            }

            auto earthTopY = [&](int idx) -> float {
                if (samples[idx].surfaceSolid || samples[idx].caves.empty()) {
                    return samples[idx].y;
                }
                return samples[idx].caves.front().floorY;
            };

            QPolygonF earthPoly;
            QPolygonF deepPoly;
            float firstX = static_cast<float>(startIdx + segStart) * TERRAIN_STEP - camX;
            float lastX = static_cast<float>(startIdx + segEnd - 1) * TERRAIN_STEP - camX;
            earthPoly << QPointF(firstX, VIRTUAL_HEIGHT + 900);
            deepPoly << QPointF(firstX, VIRTUAL_HEIGHT + 900);

            for (int i = segStart; i < segEnd; ++i) {
                float sx = static_cast<float>(startIdx + i) * TERRAIN_STEP - camX;
                float sy = earthTopY(i) - camY;
                earthPoly << QPointF(sx, sy);
                deepPoly << QPointF(sx, sy + 18.0f);
            }
            earthPoly << QPointF(lastX, VIRTUAL_HEIGHT + 900);
            deepPoly << QPointF(lastX, VIRTUAL_HEIGHT + 900);

            p.setPen(Qt::NoPen);
            p.setBrush(fillCol);
            p.drawPolygon(earthPoly);
            p.setBrush(deepCol);
            p.drawPolygon(deepPoly);

            segStart = segEnd;
        }
    }

    // Pass 2: Carve Out Multi-Branch Underground Cave Tunnels & Render Cave Floors/Lava
    {
        std::vector<int> visibleBranches;
        for (int i = minVisible; i <= maxVisible; ++i) {
            for (const auto& c : samples[i].caves) {
                if (std::find(visibleBranches.begin(), visibleBranches.end(), c.branchId) == visibleBranches.end()) {
                    visibleBranches.push_back(c.branchId);
                }
            }
        }

        auto findBranch = [&](int idx, int bid) -> const CaveLayer* {
            for (const auto& c : samples[idx].caves) {
                if (c.branchId == bid) return &c;
            }
            return nullptr;
        };

        QColor caveWallCol = mixColor(QColor(22, 16, 28), QColor(12, 6, 10), danger * 0.6f);
        QColor caveStoneCrust = mixColor(topCol, QColor(72, 62, 82), 0.72f);

        auto pointInsideOtherCave = [&](int idx, int bid, float y) -> bool {
            for (const auto& c : samples[idx].caves) {
                if (c.branchId != bid && y > c.ceilingY + 1.5f && y < c.floorY - 1.5f) {
                    return true;
                }
            }
            return false;
        };

        // Pass 2A: Carve ALL enclosed cave tunnels & background pillars first
        for (int bid : visibleBranches) {
            int i = minVisible;
            while (i <= maxVisible) {
                const CaveLayer* cStartLayer = findBranch(i, bid);
                if (!cStartLayer || cStartLayer->openTop) {
                    ++i;
                    continue;
                }
                int spanEnd = i;
                while (spanEnd <= maxVisible) {
                    const CaveLayer* cl = findBranch(spanEnd, bid);
                    if (!cl || cl->openTop) break;
                    ++spanEnd;
                }

                int drawStart = (i > minVisible && findBranch(i - 1, bid)) ? (i - 1) : i;
                int drawEnd = (spanEnd <= maxVisible && findBranch(spanEnd, bid)) ? (spanEnd + 1) : spanEnd;
                const CaveLayer* parentPrev = (drawStart == i && i > 0 && cStartLayer->parentBranchId != 0)
                                                  ? findBranch(i - 1, cStartLayer->parentBranchId)
                                                  : nullptr;

                QPolygonF tunnelPoly;
                if (parentPrev) {
                    float psx = static_cast<float>(startIdx + i - 1) * TERRAIN_STEP - camX;
                    tunnelPoly << QPointF(psx, parentPrev->ceilingY - camY - 1.0f);
                }
                for (int k = drawStart; k < drawEnd; ++k) {
                    const CaveLayer* cl = findBranch(k, bid);
                    float sx = static_cast<float>(startIdx + k) * TERRAIN_STEP - camX;
                    float cy = cl->openTop ? (samples[k].y + 4.0f) : cl->ceilingY;
                    tunnelPoly << QPointF(sx, cy - camY - 1.0f);
                }
                for (int k = drawEnd - 1; k >= drawStart; --k) {
                    const CaveLayer* cl = findBranch(k, bid);
                    float sx = static_cast<float>(startIdx + k) * TERRAIN_STEP - camX;
                    tunnelPoly << QPointF(sx, cl->floorY - camY + 2.0f);
                }
                if (parentPrev) {
                    float psx = static_cast<float>(startIdx + i - 1) * TERRAIN_STEP - camX;
                    tunnelPoly << QPointF(psx, parentPrev->floorY - camY + 2.0f);
                }
                p.setPen(Qt::NoPen);
                p.setBrush(caveWallCol);
                p.drawPolygon(tunnelPoly);

                p.setBrush(QColor(34, 26, 42, 150));
                for (int k = i; k < spanEnd; k += 6) {
                    const CaveLayer* cl = findBranch(k, bid);
                    float sx = static_cast<float>(startIdx + k) * TERRAIN_STEP - camX;
                    float topY = cl->ceilingY - camY;
                    float botY = cl->floorY - camY;
                    p.drawRect(static_cast<int>(sx), static_cast<int>(topY), 6, static_cast<int>(std::max(0.0f, botY - topY)));
                }

                i = spanEnd;
            }
        }

        // Pass 2B: Draw rock ceiling rims, floor crusts & cave lava only where not inside another tunnel
        for (int bid : visibleBranches) {
            int i = minVisible;
            while (i <= maxVisible) {
                const CaveLayer* cStartLayer = findBranch(i, bid);
                if (!cStartLayer) {
                    ++i;
                    continue;
                }

                if (!cStartLayer->openTop) {
                    int spanEnd = i;
                    while (spanEnd <= maxVisible) {
                        const CaveLayer* cl = findBranch(spanEnd, bid);
                        if (!cl || cl->openTop) break;
                        ++spanEnd;
                    }

                    int drawStart = (i > minVisible && findBranch(i - 1, bid)) ? (i - 1) : i;
                    int drawEnd = (spanEnd <= maxVisible && findBranch(spanEnd, bid)) ? (spanEnd + 1) : spanEnd;
                    const CaveLayer* parentPrev = (drawStart == i && i > 0 && cStartLayer->parentBranchId != 0)
                                                      ? findBranch(i - 1, cStartLayer->parentBranchId)
                                                      : nullptr;

                    p.setPen(Qt::NoPen);
                    p.setBrush(deepCol);
                    if (parentPrev && !pointInsideOtherCave(i, bid, cStartLayer->ceilingY - 1.0f)) {
                        float sx0 = static_cast<float>(startIdx + i - 1) * TERRAIN_STEP - camX;
                        float sx1 = static_cast<float>(startIdx + i) * TERRAIN_STEP - camX;
                        QPolygonF ceilRim;
                        ceilRim << QPointF(sx0, parentPrev->ceilingY - camY - 4.0f) << QPointF(sx1, cStartLayer->ceilingY - camY - 4.0f)
                                << QPointF(sx1, cStartLayer->ceilingY - camY + 1.0f) << QPointF(sx0, parentPrev->ceilingY - camY + 1.0f);
                        p.drawPolygon(ceilRim);
                    }
                    for (int k = i; k < spanEnd - 1; ++k) {
                        const CaveLayer* c0 = findBranch(k, bid);
                        const CaveLayer* c1 = findBranch(k + 1, bid);
                        if (pointInsideOtherCave(k, bid, c0->ceilingY - 1.0f) &&
                            pointInsideOtherCave(k + 1, bid, c1->ceilingY - 1.0f)) {
                            continue;
                        }
                        float sx0 = static_cast<float>(startIdx + k) * TERRAIN_STEP - camX;
                        float sx1 = static_cast<float>(startIdx + k + 1) * TERRAIN_STEP - camX;
                        QPolygonF ceilRim;
                        ceilRim << QPointF(sx0, c0->ceilingY - camY - 4.0f) << QPointF(sx1, c1->ceilingY - camY - 4.0f)
                                << QPointF(sx1, c1->ceilingY - camY + 1.0f) << QPointF(sx0, c0->ceilingY - camY + 1.0f);
                        p.drawPolygon(ceilRim);
                    }

                    if (parentPrev && !pointInsideOtherCave(i, bid, cStartLayer->floorY + 1.0f)) {
                        float sx0 = static_cast<float>(startIdx + i - 1) * TERRAIN_STEP - camX;
                        float sx1 = static_cast<float>(startIdx + i) * TERRAIN_STEP - camX;
                        QPolygonF crust;
                        crust << QPointF(sx0, parentPrev->floorY - camY) << QPointF(sx1, cStartLayer->floorY - camY)
                              << QPointF(sx1, cStartLayer->floorY - camY + 4.0f) << QPointF(sx0, parentPrev->floorY - camY + 4.0f);
                        p.setBrush(caveStoneCrust);
                        p.drawPolygon(crust);
                    }
                    for (int k = drawStart; k < drawEnd - 1; ++k) {
                        const CaveLayer* c0 = findBranch(k, bid);
                        const CaveLayer* c1 = findBranch(k + 1, bid);
                        if (pointInsideOtherCave(k, bid, c0->floorY + 1.0f) &&
                            pointInsideOtherCave(k + 1, bid, c1->floorY + 1.0f)) {
                            continue;
                        }
                        float sx0 = static_cast<float>(startIdx + k) * TERRAIN_STEP - camX;
                        float sy0 = c0->floorY - camY;
                        float sx1 = static_cast<float>(startIdx + k + 1) * TERRAIN_STEP - camX;
                        float sy1 = c1->floorY - camY;

                        if (c0->hasLava) {
                            p.setBrush(QColor(255, 90, 20, 85));
                            p.drawRect(static_cast<int>(sx0), static_cast<int>(sy0 - 5), static_cast<int>(TERRAIN_STEP + 1), 5);
                            QPolygonF lavaStrip;
                            lavaStrip << QPointF(sx0, sy0) << QPointF(sx1, sy1)
                                      << QPointF(sx1, sy1 + 7) << QPointF(sx0, sy0 + 7);
                            p.setBrush(QColor(235, 58, 18));
                            p.drawPolygon(lavaStrip);
                            QPolygonF lavaTop;
                            lavaTop << QPointF(sx0, sy0) << QPointF(sx1, sy1)
                                    << QPointF(sx1, sy1 + 2) << QPointF(sx0, sy0 + 2);
                            p.setBrush(QColor(255, 198, 52));
                            p.drawPolygon(lavaTop);
                        } else {
                            QPolygonF crust;
                            crust << QPointF(sx0, sy0) << QPointF(sx1, sy1)
                                  << QPointF(sx1, sy1 + 4) << QPointF(sx0, sy0 + 4);
                            p.setBrush(caveStoneCrust);
                            p.drawPolygon(crust);
                        }
                    }

                    i = spanEnd;
                } else {
                    int spanEnd = i;
                    while (spanEnd <= maxVisible) {
                        const CaveLayer* cl = findBranch(spanEnd, bid);
                        if (!cl || !cl->openTop) break;
                        ++spanEnd;
                    }
                    p.setPen(Qt::NoPen);
                    p.setBrush(mixColor(topCol, caveStoneCrust, 0.35f));
                    for (int k = i; k < spanEnd - 1; ++k) {
                        const CaveLayer* c0 = findBranch(k, bid);
                        const CaveLayer* c1 = findBranch(k + 1, bid);
                        float sx0 = static_cast<float>(startIdx + k) * TERRAIN_STEP - camX;
                        float sx1 = static_cast<float>(startIdx + k + 1) * TERRAIN_STEP - camX;
                        QPolygonF crust;
                        crust << QPointF(sx0, c0->floorY - camY) << QPointF(sx1, c1->floorY - camY)
                              << QPointF(sx1, c1->floorY - camY + 4.0f) << QPointF(sx0, c0->floorY - camY + 4.0f);
                        p.drawPolygon(crust);
                    }
                    i = spanEnd;
                }
            }
        }
    }

    // Pass 3: Surface Crust, Tar, Surface Lava & Surface Flora
    int segStart = minVisible;
    while (segStart <= maxVisible) {
        if (samples[segStart].isPit || !samples[segStart].surfaceSolid) {
            ++segStart;
            continue;
        }
        int segEnd = segStart;
        while (segEnd <= maxVisible && !samples[segEnd].isPit && samples[segEnd].surfaceSolid) {
            ++segEnd;
        }

        // Crust + Tar + Flora/Decor pass
        for (int i = segStart; i < segEnd - 1; ++i) {
            float sx0 = static_cast<float>(startIdx + i) * TERRAIN_STEP - camX;
            float sy0 = samples[i].y - camY;
            float sx1 = static_cast<float>(startIdx + i + 1) * TERRAIN_STEP - camX;
            float sy1 = samples[i + 1].y - camY;

            if (samples[i].hasLava) {
                // Glowing molten lava pool!
                p.setBrush(QColor(255, 90, 20, 75));
                p.drawRect(static_cast<int>(sx0), static_cast<int>(sy0 - 6), static_cast<int>(TERRAIN_STEP + 1), 6);
                QPolygonF lavaStrip;
                lavaStrip << QPointF(sx0, sy0 - 1) << QPointF(sx1, sy1 - 1)
                          << QPointF(sx1, sy1 + 8) << QPointF(sx0, sy0 + 8);
                p.setBrush(QColor(235, 58, 18));
                p.drawPolygon(lavaStrip);
                QPolygonF lavaTop;
                lavaTop << QPointF(sx0, sy0 - 1) << QPointF(sx1, sy1 - 1)
                        << QPointF(sx1, sy1 + 2) << QPointF(sx0, sy0 + 2);
                p.setBrush(QColor(255, 198, 52));
                p.drawPolygon(lavaTop);
                if (((i + static_cast<int>(t * 8.0f)) % 3) == 0) {
                    p.setBrush(QColor(255, 245, 150));
                    p.drawRect(static_cast<int>(sx0 + 2), static_cast<int>(sy0 - 3), 3, 2);
                }
            } else if (samples[i].hasTar) {
                QPolygonF tarStrip;
                tarStrip << QPointF(sx0, sy0 - 1) << QPointF(sx1, sy1 - 1)
                         << QPointF(sx1, sy1 + 7) << QPointF(sx0, sy0 + 7);
                p.setBrush(QColor(22, 18, 28));
                p.drawPolygon(tarStrip);
                // Bubbling tar highlight
                if (((i + static_cast<int>(t * 6.0f)) % 3) == 0) {
                    p.setBrush(QColor(68, 56, 86));
                    p.drawRect(static_cast<int>(sx0 + 2), static_cast<int>(sy0 - 2), 3, 2);
                }
            } else {
                QPolygonF crustStrip;
                crustStrip << QPointF(sx0, sy0) << QPointF(sx1, sy1)
                           << QPointF(sx1, sy1 + 4) << QPointF(sx0, sy0 + 4);
                p.setBrush(topCol);
                p.drawPolygon(crustStrip);

                int ix = static_cast<int>(std::round(sx0));
                int iy = static_cast<int>(std::round(sy0));
                if (samples[i].decorType == 1) {
                    if (pal.primaryKind == BiomeKind::Jungle) {
                        // Pixel fern/palm frond
                        p.setBrush(dec1);
                        p.drawRect(ix, iy - 8, 2, 8);
                        p.drawRect(ix - 4, iy - 10, 10, 3);
                        p.setBrush(dec2);
                        p.drawRect(ix - 2, iy - 12, 6, 2);
                    } else if (pal.primaryKind == BiomeKind::Canyon) {
                        // Saguaro cactus
                        p.setBrush(dec1);
                        p.drawRect(ix, iy - 11, 3, 11);
                        p.drawRect(ix - 3, iy - 8, 3, 2);
                        p.drawRect(ix - 3, iy - 10, 2, 3);
                        p.drawRect(ix + 3, iy - 7, 3, 2);
                        p.drawRect(ix + 4, iy - 9, 2, 3);
                    } else {
                        // Volcanic lava vent / basalt spire
                        p.setBrush(dec2);
                        p.drawRect(ix - 2, iy - 7, 6, 7);
                        p.setBrush(dec1);
                        p.drawRect(ix, iy - 9, 2, 3);
                    }
                } else if (samples[i].decorType == 2) {
                    p.setBrush(dec2);
                    p.drawRect(ix, iy - 3, 2, 3);
                    p.drawRect(ix + 3, iy - 2, 2, 2);
                }
            }
        }

        segStart = segEnd;
    }
}

void PixelRenderer::drawEntities(QPainter& p, const GameEngine& engine, float camX, float camY, float danger, float t) {
    const auto& sprites = PixelSprites::instance();
    bool silhouetteMode = danger > 0.42f;

    for (const auto& e : engine.entities().entities()) {
        int sx = static_cast<int>(std::round(e.x - camX));
        int sy = static_cast<int>(std::round(e.y - camY));

        if (e.kind == EntityKind::Meteor && e.warningTimer > 0.0f) {
            // Draw blinking red meteor warning reticle at top of sky!
            int warnX = std::clamp(sx - 22, 8, VIRTUAL_WIDTH - 18);
            bool blink = std::fmod(t * 16.0f, 2.0f) < 1.0f;
            p.setPen(Qt::NoPen);
            p.setBrush(blink ? QColor(255, 60, 40) : QColor(255, 190, 60));
            p.drawRect(warnX - 2, 22, 5, 8);
            p.drawRect(warnX - 2, 32, 5, 3);
            continue;
        }

        QImage sprite;
        int drawX = sx;
        int drawY = sy;

        switch (e.kind) {
        case EntityKind::Boulder:
            sprite = sprites.boulder();
            drawX = sx - sprite.width() / 2;
            drawY = sy - sprite.height() + 1;
            break;
        case EntityKind::Meteor:
            sprite = sprites.meteor();
            drawX = sx - sprite.width() / 2;
            drawY = sy - sprite.height() / 2;
            break;
        case EntityKind::Triceratops:
            sprite = sprites.triceratops(static_cast<int>(e.animPhase));
            drawX = sx - sprite.width() / 2;
            drawY = sy - sprite.height() + 5;
            break;
        case EntityKind::Pterosaur:
            sprite = sprites.pterosaur(static_cast<int>(e.animPhase));
            drawX = sx - sprite.width() / 2;
            drawY = sy - sprite.height() + 2;
            break;
        case EntityKind::PredatorDino: {
            sprite = sprites.predatorDino(static_cast<int>(e.animPhase));
            if (e.vx > 0.0f) {
                sprite = sprite.flipped(Qt::Horizontal);
            }
            constexpr float PRED_SCALE = 1.45f;
            int pw = static_cast<int>(std::round(static_cast<float>(sprite.width()) * PRED_SCALE));
            int ph = static_cast<int>(std::round(static_cast<float>(sprite.height()) * PRED_SCALE));
            QRect predRect(sx - pw / 2, sy - ph + 6, pw, ph);
            if (silhouetteMode) {
                p.drawImage(predRect, PixelSprites::toSilhouette(sprite, QColor(14, 8, 12)));
            } else {
                p.drawImage(predRect, sprite);
            }
            sprite = QImage(); // already drawn scaled
            break;
        }
        case EntityKind::Egg: {
            sprite = sprites.egg();
            int bob = static_cast<int>(std::round(std::sin(e.animPhase * 0.7f) * 2.0f));
            drawX = sx - sprite.width() / 2;
            drawY = sy - sprite.height() - 1 + bob;
            // Subtle aura glow around eggs
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(110, 255, 195, 55));
            p.drawEllipse(drawX - 2, drawY - 2, sprite.width() + 4, sprite.height() + 4);
            break;
        }
        case EntityKind::Critter:
            sprite = sprites.critter(static_cast<int>(e.animPhase));
            drawX = sx - sprite.width() / 2;
            drawY = sy - sprite.height() + 1;
            break;
        case EntityKind::Spike:
            sprite = sprites.spike();
            drawX = sx - sprite.width() / 2;
            drawY = sy - sprite.height();
            break;
        case EntityKind::Stalactite: {
            sprite = sprites.stalactite();
            drawX = sx - sprite.width() / 2;
            drawY = sy - sprite.height();
            // Surface stalactites connect up to an overhang rock column; cave stalactites hang from caveCeilingY
            if (!e.inCave) {
                int colH = std::max(0, drawY);
                if (colH > 0) {
                    p.setPen(Qt::NoPen);
                    p.setBrush(silhouetteMode ? QColor(14, 8, 12) : QColor(64, 58, 72));
                    p.drawRect(drawX, 0, sprite.width(), colH + 1);
                    p.setBrush(silhouetteMode ? QColor(14, 8, 12) : QColor(98, 90, 108));
                    p.drawRect(drawX + 2, 0, sprite.width() - 6, colH + 1);
                }
            }
            break;
        }
        }

        if (!sprite.isNull()) {
            if (silhouetteMode && e.kind != EntityKind::Meteor && e.kind != EntityKind::Egg) {
                p.drawImage(drawX, drawY, PixelSprites::toSilhouette(sprite, QColor(14, 8, 12)));
            } else {
                p.drawImage(drawX, drawY, sprite);
            }
        }
    }

    // Particles
    p.setPen(Qt::NoPen);
    for (const auto& pt : engine.entities().particles()) {
        int px = static_cast<int>(std::round(pt.x - camX));
        int py = static_cast<int>(std::round(pt.y - camY));
        QColor c = pt.color;
        c.setAlphaF(std::clamp(pt.life / pt.maxLife, 0.0f, 1.0f));
        p.setBrush(c);
        int sz = static_cast<int>(pt.size);
        p.drawRect(px, py, sz, sz);
    }

    // Floating "+DNA" / "BOUNCE!" texts
    for (const auto& ft : engine.entities().floatingTexts()) {
        int fx = static_cast<int>(std::round(ft.x - camX)) - 14;
        int fy = static_cast<int>(std::round(ft.y - camY));
        drawShadowText(p, fx, fy, ft.text, ft.color, 8, true);
    }
}

void PixelRenderer::drawPlayer(QPainter& p, const GameEngine& engine, float camX, float camY, float danger) {
    const PlayerState& pl = engine.player();
    // Stumble blink
    if (pl.stumbleTimer > 0.0f && static_cast<int>(pl.stumbleTimer * 24.0f) % 2 == 0) {
        return;
    }

    const auto& sprites = PixelSprites::instance();
    QImage sprite;
    if (pl.ducking) {
        sprite = sprites.raptorDuck(static_cast<int>(pl.runAnimPhase));
    } else if (!pl.grounded) {
        sprite = sprites.raptorJump();
    } else {
        sprite = sprites.raptorRun(static_cast<int>(pl.runAnimPhase));
    }

    constexpr float DINO_SCALE = 1.42f;
    int drawW = static_cast<int>(std::round(static_cast<float>(sprite.width()) * DINO_SCALE));
    int drawH = static_cast<int>(std::round(static_cast<float>(sprite.height()) * DINO_SCALE));
    int drawX = static_cast<int>(std::round(pl.x - camX)) - drawW / 2;
    int drawY = static_cast<int>(std::round(pl.y - camY)) - drawH + 5;

    if (pl.dashing || pl.boostGlowTimer > 0.0f) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 220, 90, 80));
        p.drawEllipse(drawX - 3, drawY - 2, drawW + 6, drawH + 3);
    }

    QRect destRect(drawX, drawY, drawW, drawH);
    if (danger > 0.55f) {
        p.drawImage(destRect, PixelSprites::toSilhouette(sprite, QColor(12, 8, 12)));
    } else {
        p.drawImage(destRect, sprite);
    }
}

void PixelRenderer::drawDoomWall(QPainter& p, const GameEngine& engine, float camX, float camY, float t) {
    if (engine.freeRunMode()) {
        return;
    }

    float wallScreenX = engine.doomX() - camX;
    if (wallScreenX < -40.0f) {
        // Subtle left-edge red warning glow even when Wall of Doom is slightly offscreen
        float danger = engine.dangerFactor();
        if (danger > 0.1f) {
            QLinearGradient glow(0, 0, 48, 0);
            glow.setColorAt(0.0, QColor(255, 50, 15, static_cast<int>(danger * 130)));
            glow.setColorAt(1.0, QColor(255, 50, 15, 0));
            p.fillRect(0, 0, 48, VIRTUAL_HEIGHT, glow);
        }
        return;
    }

    int wx = static_cast<int>(std::round(wallScreenX));
    // Solid churning ash & dark smoke body to the left of wx
    if (wx > 0) {
        QLinearGradient wallGrad(std::max(0, wx - 110), 0, wx + 8, 0);
        wallGrad.setColorAt(0.0, QColor(18, 10, 14));
        wallGrad.setColorAt(0.65, QColor(48, 18, 20));
        wallGrad.setColorAt(0.90, QColor(196, 46, 20));
        wallGrad.setColorAt(1.0, QColor(255, 168, 48));
        p.fillRect(0, 0, wx, VIRTUAL_HEIGHT, wallGrad);
    }

    // Churning pyroclastic billows along the front edge
    p.setPen(Qt::NoPen);
    for (int y = -16; y < VIRTUAL_HEIGHT + 16; y += 14) {
        float wave = std::sin(t * 7.5f + static_cast<float>(y) * 0.08f) * 8.0f +
                     std::cos(t * 11.0f - static_cast<float>(y) * 0.13f) * 5.0f;
        int bx = wx + static_cast<int>(wave);
        int by = y - static_cast<int>(camY * 0.2f) % 14;

        p.setBrush(QColor(255, 118, 28, 190));
        p.drawEllipse(bx - 12, by - 10, 22, 20);
        p.setBrush(QColor(255, 222, 96, 175));
        p.drawEllipse(bx - 6, by - 6, 11, 11);
        p.setBrush(QColor(32, 16, 18, 210));
        p.drawEllipse(bx - 22, by - 11, 20, 22);
    }

    // Flying sparks shooting forward out of the pyroclastic front
    for (int i = 0; i < 12; ++i) {
        float phase = std::fmod(t * 1.9f + i * 0.37f, 1.0f);
        int sx = wx + static_cast<int>(phase * 46.0f);
        int sy = static_cast<int>(std::fmod(i * 29.0f + t * 22.0f, static_cast<float>(VIRTUAL_HEIGHT)));
        p.setBrush(QColor(255, 210, 80, static_cast<int>((1.0f - phase) * 230)));
        p.drawRect(sx, sy, 2, 2);
    }
}

void PixelRenderer::drawHud(QPainter& p, const GameEngine& engine, bool muted, float t) {
    // Semi-transparent top bar backdrop
    p.fillRect(0, 0, VIRTUAL_WIDTH, 20, QColor(12, 10, 16, 130));

    QString distStr = QString("%1m").arg(static_cast<int>(engine.distanceMeters()));
    QString scoreStr = QString("SCR %1").arg(engine.score());
    QString bestStr = QString("BEST %1").arg(engine.bestScore());

    drawShadowText(p, 6, 13, distStr, QColor(255, 238, 160), 9, true);
    drawShadowText(p, 56, 13, scoreStr, QColor(240, 244, 248), 9, true);
    drawShadowText(p, 126, 13, bestStr, QColor(175, 195, 210), 8, false);

    // Biome name pill
    QString biomeName = QString::fromLatin1(TerrainSystem::biomeNameAtDistance(engine.distanceMeters()));
    drawShadowText(p, 198, 13, biomeName, QColor(150, 232, 185), 8, true);

    // HP hearts / pips
    for (int h = 0; h < engine.player().maxHp; ++h) {
        int hx = 288 + h * 11;
        int hy = 6;
        bool filled = h < engine.player().hp;
        p.fillRect(hx, hy, 8, 7, filled ? QColor(235, 58, 62) : QColor(42, 28, 34));
        p.setPen(filled ? QColor(255, 165, 165) : QColor(90, 65, 75));
        p.drawRect(hx, hy, 8, 7);
    }

    // Doom Surf bonus indicator!
    if (engine.isDoomSurfing()) {
        bool flash = std::fmod(t * 10.0f, 2.0f) < 1.0f;
        drawShadowText(p, 196, 30, "DOOM SURF! +BONUS", flash ? QColor(255, 230, 80) : QColor(255, 110, 45), 9, true);
    }

    // Stamina / Dash bar
    int barX = 326;
    int barY = 6;
    int barW = 54;
    int barH = 7;
    p.fillRect(barX, barY, barW, barH, QColor(28, 24, 34));
    int fillW = static_cast<int>((engine.player().stamina / 100.0f) * (barW - 2));
    p.fillRect(barX + 1, barY + 1, fillW, barH - 2,
               engine.player().dashing ? QColor(255, 235, 95) : QColor(85, 210, 255));
    p.setPen(QColor(190, 210, 225));
    p.drawRect(barX, barY, barW, barH);

    // DNA counter
    drawShadowText(p, 388, 13, QString("DNA:%1").arg(engine.totalDna()), QColor(132, 255, 192), 9, true);

    // Mute button hitbox
    QRect muteRect(444, 3, 32, 14);
    p.fillRect(muteRect, QColor(42, 38, 52, 200));
    p.setPen(QColor(150, 165, 185));
    p.drawRect(muteRect);
    drawCenteredText(p, muteRect, muted ? "MUTE" : "SFX", muted ? QColor(255, 115, 115) : QColor(170, 255, 175), 7, true);
    m_hitboxes.push_back({QRectF(muteRect), UiAction::ToggleMute});
}

void PixelRenderer::drawOverlay(QPainter& p, const GameEngine& engine, float t) {
    if (engine.phase() == GamePhase::Paused) {
        p.fillRect(0, 0, VIRTUAL_WIDTH, VIRTUAL_HEIGHT, QColor(10, 8, 14, 150));
        QRect card(135, 86, 210, 92);
        p.fillRect(card, QColor(28, 24, 36, 235));
        p.setPen(QColor(255, 185, 78));
        p.drawRect(card);
        drawCenteredText(p, QRect(135, 96, 210, 22), "PAUSED", QColor(255, 232, 145), 14, true);
        drawCenteredText(p, QRect(135, 124, 210, 16), "Press P or ESC to Resume", QColor(220, 225, 235), 8);
        drawCenteredText(p, QRect(135, 144, 210, 16), "Press R to Restart Run", QColor(175, 190, 205), 8);
        return;
    }

    // Title or GameOver card with DNA Upgrade Shop
    p.fillRect(0, 0, VIRTUAL_WIDTH, VIRTUAL_HEIGHT, QColor(10, 6, 12, 155));

    QRect panel(44, 28, 392, 220);
    p.fillRect(panel, QColor(24, 20, 32, 240));
    p.setPen(QColor(240, 120, 48));
    p.drawRect(panel);
    p.setPen(QColor(95, 55, 45));
    p.drawRect(panel.adjusted(2, 2, -2, -2));

    if (engine.phase() == GamePhase::Title) {
        drawCenteredText(p, QRect(44, 36, 392, 22), "DINO RUN DX: ENDLESS EXTINCTION", QColor(255, 214, 96), 13, true);
        drawCenteredText(p, QRect(44, 57, 392, 14), "Infinite Procedural Prehistoric World", QColor(168, 225, 205), 8);
    } else {
        drawCenteredText(p, QRect(44, 35, 392, 20), "EXTINCTION EVENT!", QColor(255, 96, 74), 13, true);
        drawCenteredText(p, QRect(44, 54, 392, 14), engine.deathReason(), QColor(255, 200, 160), 8, true);
        QString summary = QString("DIST: %1m   SCORE: %2   +%3 DNA")
                              .arg(static_cast<int>(engine.distanceMeters()))
                              .arg(engine.score())
                              .arg(engine.runDnaEarned());
        drawCenteredText(p, QRect(44, 69, 392, 14), summary, QColor(150, 255, 195), 8, true);
    }

    // DNA Upgrade Shop (4 slots)
    drawShadowText(p, 62, 95, QString("EVOLUTION DNA SHOP   [AVAILABLE DNA: %1]").arg(engine.totalDna()), QColor(130, 255, 185), 8, true);

    struct SlotMeta {
        const char* key;
        const char* name;
        int level;
        UiAction action;
    };
    const UpgradeLevels& u = engine.upgrades();
    const SlotMeta upgradeSlots[4] = {
        {"[1]", "SWIFTNESS", u.speed, UiAction::BuySpeed},
        {"[2]", "LEG POWER", u.jump, UiAction::BuyJump},
        {"[3]", "GRIP & DASH", u.accel, UiAction::BuyAccel},
        {"[4]", "METABOLISM", u.metabolism, UiAction::BuyMetabolism}
    };

    for (int i = 0; i < 4; ++i) {
        int col = i % 2;
        int row = i / 2;
        QRect box(60 + col * 184, 102 + row * 38, 174, 32);
        bool maxed = upgradeSlots[i].level >= UpgradeLevels::MAX_LEVEL;
        int cost = UpgradeLevels::costForLevel(upgradeSlots[i].level);
        bool canBuy = !maxed && engine.totalDna() >= cost;

        p.fillRect(box, canBuy ? QColor(36, 56, 48) : QColor(34, 30, 44));
        p.setPen(canBuy ? QColor(118, 240, 170) : QColor(90, 86, 108));
        p.drawRect(box);

        drawShadowText(p, box.x() + 6, box.y() + 12,
                       QString("%1 %2").arg(upgradeSlots[i].key).arg(upgradeSlots[i].name),
                       QColor(240, 244, 248), 8, true);

        // Level pips
        for (int pip = 0; pip < UpgradeLevels::MAX_LEVEL; ++pip) {
            QRect pr(box.x() + 7 + pip * 11, box.y() + 18, 8, 6);
            p.fillRect(pr, pip < upgradeSlots[i].level ? QColor(120, 255, 175) : QColor(58, 54, 72));
        }

        QString costText = maxed ? "MAX" : QString("%1 DNA").arg(cost);
        drawShadowText(p, box.x() + 114, box.y() + 24, costText,
                       maxed ? QColor(255, 215, 95) : (canBuy ? QColor(135, 255, 190) : QColor(150, 145, 165)),
                       8, true);

        m_hitboxes.push_back({QRectF(box), upgradeSlots[i].action});
    }

    // Controls hint strip
    drawCenteredText(p, QRect(50, 180, 380, 14),
                     "SPACE/UP: Jump   DOWN: Duck/Fast-Fall   LEFT/RIGHT: Pace   SHIFT: Dash",
                     QColor(196, 208, 224), 7);

    // Start Run button + Free Run toggle button
    QRect startBtn(96, 202, 164, 30);
    bool pulse = std::fmod(t * 3.0f, 2.0f) < 1.0f;
    p.fillRect(startBtn, QColor(214, 78, 36));
    p.setPen(pulse ? QColor(255, 232, 120) : QColor(255, 168, 92));
    p.drawRect(startBtn);
    drawCenteredText(p, startBtn,
                     engine.phase() == GamePhase::Title ? "RUN! [SPACE]" : "RUN AGAIN [SPACE]",
                     QColor(255, 250, 230), 9, true);
    m_hitboxes.push_back({QRectF(startBtn), UiAction::StartRun});

    QRect modeBtn(272, 202, 114, 30);
    bool freeRun = engine.freeRunMode();
    p.fillRect(modeBtn, freeRun ? QColor(42, 92, 116) : QColor(46, 40, 58));
    p.setPen(freeRun ? QColor(115, 225, 255) : QColor(130, 125, 150));
    p.drawRect(modeBtn);
    drawCenteredText(p, modeBtn, freeRun ? "MODE: FREE [F]" : "MODE: DOOM [F]",
                     freeRun ? QColor(175, 242, 255) : QColor(230, 220, 235), 8, true);
    m_hitboxes.push_back({QRectF(modeBtn), UiAction::ToggleFreeRun});
}

} // namespace dino
