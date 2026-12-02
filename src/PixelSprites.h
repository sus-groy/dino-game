#pragma once

#include <QImage>

namespace dino {

class PixelSprites {
public:
    static const PixelSprites& instance();

    const QImage& raptorRun(int frame) const;
    const QImage& raptorJump() const { return m_raptorJump; }
    const QImage& raptorDuck(int frame) const;
    const QImage& triceratops(int frame) const;
    const QImage& pterosaur(int frame) const;
    const QImage& predatorDino(int frame) const;
    const QImage& boulder() const { return m_boulder; }
    const QImage& meteor() const { return m_meteor; }
    const QImage& egg() const { return m_egg; }
    const QImage& critter(int frame) const;
    const QImage& spike() const { return m_spike; }
    const QImage& stalactite() const { return m_stalactite; }

    // Converts a sprite into a high-contrast black silhouette for Wall-of-Doom tension
    static QImage toSilhouette(const QImage& src, const QColor& color);

private:
    PixelSprites();

    QImage m_raptorRun[2];
    QImage m_raptorJump;
    QImage m_raptorDuck[2];
    QImage m_trike[2];
    QImage m_ptero[2];
    QImage m_predator[2];
    QImage m_boulder;
    QImage m_meteor;
    QImage m_egg;
    QImage m_critter[2];
    QImage m_spike;
    QImage m_stalactite;
};

} // namespace dino
