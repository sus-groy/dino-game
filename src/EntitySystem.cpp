#include "EntitySystem.h"

#include <algorithm>
#include <cmath>

namespace dino {

EntitySystem::EntitySystem() {
    reset();
}

void EntitySystem::reset(uint32_t seed) {
    m_rng.seed(seed);
    m_entities.clear();
    m_particles.clear();
    m_floatingTexts.clear();
    m_meteorCooldown = 3.0f;
    m_meteorImpactThisTick = false;
}

void EntitySystem::spawnFromHints(const std::vector<TerrainSpawnHint>& hints, float playerX, const TerrainSystem& terrain) {
    for (const auto& h : hints) {
        if (h.worldX < playerX + 180.0f) {
            continue;
        }

        TerrainQuery q = terrain.queryAt(h.worldX);
        float activeSlope = q.slope;
        float exactGroundY = q.y;
        bool validGround = !q.isPit && q.surfaceSolid;

        if (h.inCave) {
            validGround = false;
            for (const auto& c : q.caves) {
                if ((h.caveBranchId != 0 && c.branchId == h.caveBranchId) ||
                    (h.caveBranchId == 0 && !c.openTop)) {
                    activeSlope = c.floorSlope;
                    exactGroundY = c.floorY;
                    validGround = !c.openTop;
                    break;
                }
            }
        }

        bool isObstacleOrMob = (h.kind == SegmentEventKind::SpawnBoulder ||
                                h.kind == SegmentEventKind::SpawnTriceratops ||
                                h.kind == SegmentEventKind::SpawnPterosaur ||
                                h.kind == SegmentEventKind::SpawnPredatorDino ||
                                h.kind == SegmentEventKind::SpawnSpike ||
                                h.kind == SegmentEventKind::SpawnStalactite);

        if (isObstacleOrMob && (!validGround || std::fabs(activeSlope) > 0.16f)) {
            continue; // Never place obstacles or hostile mobs on slopes or invalid ground
        }

        WorldEntity e;
        e.x = h.worldX;
        e.y = (h.kind == SegmentEventKind::SpawnEgg && h.groundY < exactGroundY) ? h.groundY : exactGroundY;
        e.inCave = h.inCave;
        e.caveBranchId = h.caveBranchId;
        switch (h.kind) {
        case SegmentEventKind::SpawnBoulder:
            e.kind = EntityKind::Boulder;
            e.width = 16.0f;
            e.height = 14.0f;
            break;
        case SegmentEventKind::SpawnTriceratops:
            e.kind = EntityKind::Triceratops;
            e.width = 28.0f;
            e.height = 18.0f;
            e.vx = -42.0f;
            break;
        case SegmentEventKind::SpawnPterosaur:
            e.kind = EntityKind::Pterosaur;
            e.width = 22.0f;
            e.height = 12.0f;
            e.y = exactGroundY - 17.0f; // standing dino hits it, ducking dino passes cleanly underneath!
            e.vx = -54.0f;
            break;
        case SegmentEventKind::SpawnPredatorDino:
            e.kind = EntityKind::PredatorDino;
            e.width = 28.0f;
            e.height = 35.0f; // noticeably larger than our 20x28 dino!
            e.vx = -48.0f;
            break;
        case SegmentEventKind::SpawnEgg:
            e.kind = EntityKind::Egg;
            e.width = 11.0f;
            e.height = 13.0f;
            break;
        case SegmentEventKind::SpawnCritter:
            e.kind = EntityKind::Critter;
            e.width = 12.0f;
            e.height = 9.0f;
            e.vx = 18.0f;
            break;
        case SegmentEventKind::SpawnSpike:
            e.kind = EntityKind::Spike;
            e.width = 14.0f;
            e.height = 16.0f;
            break;
        case SegmentEventKind::SpawnStalactite:
            e.kind = EntityKind::Stalactite;
            e.width = 18.0f;
            e.height = 24.0f;
            e.y = h.inCave ? h.groundY : (exactGroundY - 15.0f);
            break;
        case SegmentEventKind::None:
            continue;
        }
        m_entities.push_back(e);
    }
}

void EntitySystem::tryScheduleMeteor(float dt, const TerrainSystem& terrain, float playerX, float cameraY, float distMeters) {
    if (distMeters < 95.0f) {
        return; // Keep the opening ~10 seconds meteor-free
    }
    m_meteorCooldown -= dt;
    if (m_meteorCooldown > 0.0f) {
        return;
    }

    BiomePalette pal = TerrainSystem::paletteAtDistance(distMeters);
    float freqScale = (0.55f + pal.meteorIntensity * 0.95f + std::min(0.6f, distMeters / 1600.0f)) * 0.5f;

    std::uniform_real_distribution<float> cdDist(1.4f, 3.3f);
    m_meteorCooldown = cdDist(m_rng) / freqScale;

    std::uniform_real_distribution<float> aheadDist(150.0f, 360.0f);
    WorldEntity meteor;
    meteor.kind = EntityKind::Meteor;
    meteor.x = playerX + aheadDist(m_rng);
    float surfY = terrain.queryAt(meteor.x).y;
    meteor.y = std::min(cameraY - 24.0f, surfY - 230.0f);
    meteor.vx = -65.0f;
    meteor.vy = 215.0f;
    meteor.width = 14.0f;
    meteor.height = 14.0f;
    meteor.warningTimer = 0.55f;
    m_entities.push_back(meteor);
}

void EntitySystem::update(float dt, const TerrainSystem& terrain, float playerX, float cameraY, float doomX, float distMeters) {
    tryScheduleMeteor(dt, terrain, playerX, cameraY, distMeters);

    auto findCaveFloor = [](const TerrainQuery& q, const WorldEntity& e, bool& found) -> float {
        for (const auto& c : q.caves) {
            if (e.caveBranchId != 0 && c.branchId == e.caveBranchId) {
                found = true;
                return c.floorY;
            }
        }
        if (!q.caves.empty()) {
            const CaveLayer* best = &q.caves.front();
            float bestDist = std::fabs(best->floorY - e.y);
            for (const auto& c : q.caves) {
                float d = std::fabs(c.floorY - e.y);
                if (d < bestDist) {
                    bestDist = d;
                    best = &c;
                }
            }
            found = true;
            return best->floorY;
        }
        found = false;
        return q.y;
    };

    for (auto& e : m_entities) {
        if (!e.alive) {
            continue;
        }
        e.animPhase += dt * 7.5f;

        switch (e.kind) {
        case EntityKind::Boulder:
            {
                TerrainQuery q = terrain.queryAt(e.x);
                if (e.inCave) {
                    bool ok = false;
                    float fy = findCaveFloor(q, e, ok);
                    if (!ok) e.alive = false;
                    else e.y = fy;
                } else if (q.isPit || !q.surfaceSolid) {
                    e.alive = false;
                } else {
                    e.y = q.y;
                }
            }
            break;

        case EntityKind::Triceratops: {
            e.x += e.vx * dt;
            TerrainQuery q = terrain.queryAt(e.x);
            if (q.isPit || !q.surfaceSolid || std::fabs(q.slope) > 0.22f) {
                e.vx = -e.vx;
                e.x += e.vx * dt * 2.0f;
            } else {
                e.y = q.y;
                e.vy = 0.0f;
            }
            break;
        }

        case EntityKind::PredatorDino: {
            e.x += e.vx * dt;
            TerrainQuery q = terrain.queryAt(e.x);
            if (e.inCave) {
                bool ok = false;
                float fy = e.y;
                for (const auto& c : q.caves) {
                    if ((e.caveBranchId != 0 && c.branchId == e.caveBranchId) ||
                        (e.caveBranchId == 0 && !c.openTop)) {
                        if (!c.openTop && std::fabs(c.floorSlope) <= 0.22f) {
                            fy = c.floorY;
                            ok = true;
                        }
                        break;
                    }
                }
                if (!ok) {
                    e.vx = -e.vx;
                    e.x += e.vx * dt * 2.0f;
                } else {
                    e.y = fy;
                }
            } else if (q.isPit || !q.surfaceSolid || std::fabs(q.slope) > 0.22f) {
                e.vx = -e.vx;
                e.x += e.vx * dt * 2.0f;
            } else {
                e.y = q.y;
            }
            break;
        }

        case EntityKind::Pterosaur: {
            e.x += e.vx * dt;
            e.y += std::sin(e.animPhase * 0.9f) * 14.0f * dt;
            break;
        }

        case EntityKind::Critter: {
            e.x += e.vx * dt;
            TerrainQuery q = terrain.queryAt(e.x);
            if (e.inCave) {
                bool ok = false;
                float fy = findCaveFloor(q, e, ok);
                if (!ok) {
                    e.vx = -e.vx;
                    e.x += e.vx * dt * 2.0f;
                } else {
                    e.y = fy;
                }
            } else if (q.isPit || !q.surfaceSolid) {
                e.vx = -e.vx;
                e.x += e.vx * dt * 2.0f;
            } else {
                e.y = q.y;
            }
            break;
        }

        case EntityKind::Egg:
        case EntityKind::Stalactite:
            break;

        case EntityKind::Spike: {
            TerrainQuery q = terrain.queryAt(e.x);
            if (e.inCave) {
                bool ok = false;
                float fy = findCaveFloor(q, e, ok);
                if (!ok) e.alive = false;
                else e.y = fy;
            } else if (q.isPit || !q.surfaceSolid) {
                e.alive = false;
            } else {
                e.y = q.y;
            }
            break;
        }

        case EntityKind::Meteor: {
            if (e.warningTimer > 0.0f) {
                e.warningTimer -= dt;
                break;
            }
            e.x += e.vx * dt;
            e.y += e.vy * dt;

            // Trail fire particles
            if (std::fmod(e.animPhase, 0.35f) < dt * 7.5f) {
                spawnParticles(e.x, e.y - 6.0f, 1, QColor(255, 130, 36), 10.0f, 35.0f, 0.25f, 2.0f, false);
            }

            TerrainQuery q = terrain.queryAt(e.x);
            if (!q.isPit && q.surfaceSolid && e.y >= q.y) {
                // Impact!
                e.alive = false;
                m_meteorImpactThisTick = true;
                spawnParticles(e.x, q.y - 2.0f, 14, QColor(255, 120, 30), 40.0f, 130.0f, 0.45f, 3.0f, true);
                spawnParticles(e.x, q.y - 2.0f, 8, QColor(110, 95, 90), 25.0f, 85.0f, 0.55f, 2.0f, true);
            } else if (e.y > 820.0f) {
                e.alive = false;
            }
            break;
        }
        }

        if (e.x < std::max(doomX - 110.0f, playerX - 600.0f) || e.x > playerX + 3600.0f) {
            e.alive = false;
        }
    }

    m_entities.erase(
        std::remove_if(m_entities.begin(), m_entities.end(), [](const WorldEntity& e) { return !e.alive; }),
        m_entities.end()
    );

    for (auto& p : m_particles) {
        p.life -= dt;
        p.x += p.vx * dt;
        p.y += p.vy * dt;
        if (p.gravity) {
            p.vy += 280.0f * dt;
        }
    }
    m_particles.erase(
        std::remove_if(m_particles.begin(), m_particles.end(), [](const Particle& p) { return p.life <= 0.0f; }),
        m_particles.end()
    );

    for (auto& ft : m_floatingTexts) {
        ft.life -= dt;
        ft.y += ft.vy * dt;
    }
    m_floatingTexts.erase(
        std::remove_if(m_floatingTexts.begin(), m_floatingTexts.end(), [](const FloatingText& f) { return f.life <= 0.0f; }),
        m_floatingTexts.end()
    );
}

void EntitySystem::spawnParticles(float x, float y, int count, const QColor& color, float speedMin, float speedMax, float life, float size, bool gravity) {
    std::uniform_real_distribution<float> angDist(-3.14159f, 0.0f);
    std::uniform_real_distribution<float> spdDist(speedMin, speedMax);
    std::uniform_real_distribution<float> lifeDist(life * 0.65f, life * 1.15f);

    for (int i = 0; i < count; ++i) {
        float ang = angDist(m_rng);
        float spd = spdDist(m_rng);
        Particle p;
        p.x = x;
        p.y = y;
        p.vx = std::cos(ang) * spd;
        p.vy = std::sin(ang) * spd;
        p.maxLife = lifeDist(m_rng);
        p.life = p.maxLife;
        p.size = size;
        p.color = color;
        p.gravity = gravity;
        m_particles.push_back(p);
    }
}

void EntitySystem::spawnFloatingText(float x, float y, const QString& text, const QColor& color) {
    FloatingText ft;
    ft.x = x;
    ft.y = y;
    ft.text = text;
    ft.color = color;
    m_floatingTexts.push_back(ft);
}

} // namespace dino
