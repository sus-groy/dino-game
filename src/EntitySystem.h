#pragma once

#include "TerrainSystem.h"

#include <QColor>
#include <QRectF>
#include <cstdint>
#include <random>
#include <vector>

namespace dino {

enum class EntityKind {
    Boulder,
    Meteor,
    Triceratops,
    Pterosaur,
    PredatorDino,
    Egg,
    Critter,
    Spike,
    Stalactite
};

struct WorldEntity {
    EntityKind kind = EntityKind::Boulder;
    float x = 0.0f;
    float y = 0.0f;      // bottom-center for ground entities, center for flying/meteors
    float vx = 0.0f;
    float vy = 0.0f;
    float width = 16.0f;
    float height = 16.0f;
    float animPhase = 0.0f;
    float warningTimer = 0.0f; // used by meteors before entering frame
    bool alive = true;
    bool hitHandled = false;   // avoids repeated collision triggers on same entity
    bool inCave = false;
    int caveBranchId = 0;

    QRectF hitbox() const {
        return QRectF(x - width * 0.5f, y - height, width, height);
    }
};

struct Particle {
    float x = 0.0f;
    float y = 0.0f;
    float vx = 0.0f;
    float vy = 0.0f;
    float life = 0.0f;
    float maxLife = 0.5f;
    float size = 2.0f;
    QColor color;
    bool gravity = true;
};

struct FloatingText {
    float x = 0.0f;
    float y = 0.0f;
    float vy = -22.0f;
    float life = 0.85f;
    QString text;
    QColor color;
};

class EntitySystem {
public:
    EntitySystem();

    void reset(uint32_t seed = 0xCAFEBABE);
    void spawnFromHints(const std::vector<TerrainSpawnHint>& hints, float playerX, const TerrainSystem& terrain);
    void update(float dt, const TerrainSystem& terrain, float playerX, float cameraY, float doomX, float distMeters);

    void spawnParticles(float x, float y, int count, const QColor& color, float speedMin, float speedMax, float life, float size = 2.0f, bool gravity = true);
    void spawnFloatingText(float x, float y, const QString& text, const QColor& color);

    std::vector<WorldEntity>& entities() { return m_entities; }
    const std::vector<WorldEntity>& entities() const { return m_entities; }
    const std::vector<Particle>& particles() const { return m_particles; }
    const std::vector<FloatingText>& floatingTexts() const { return m_floatingTexts; }

    bool consumeMeteorImpactSound() {
        bool v = m_meteorImpactThisTick;
        m_meteorImpactThisTick = false;
        return v;
    }

private:
    void tryScheduleMeteor(float dt, const TerrainSystem& terrain, float playerX, float cameraY, float distMeters);

    std::mt19937 m_rng;
    std::vector<WorldEntity> m_entities;
    std::vector<Particle> m_particles;
    std::vector<FloatingText> m_floatingTexts;
    float m_meteorCooldown = 3.2f;
    bool m_meteorImpactThisTick = false;
};

} // namespace dino
