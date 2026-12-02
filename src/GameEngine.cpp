#include "GameEngine.h"

#include <QSettings>
#include <algorithm>
#include <chrono>
#include <cmath>

namespace dino {

namespace {
constexpr float GRAVITY = 780.0f;
constexpr float FAST_FALL_GRAVITY = 1520.0f;
constexpr float START_PLAYER_X = 90.0f;
constexpr float START_DOOM_X = -150.0f;
} // namespace

GameEngine::GameEngine() {
    m_terrain.reset(0xD1A0BEEF);
    m_terrain.ensureGeneratedUpTo(START_PLAYER_X + 750.0f);
    TerrainQuery q = m_terrain.queryAt(START_PLAYER_X);
    m_player.x = START_PLAYER_X;
    m_player.y = q.y;
    m_cameraX = m_player.x - 150.0f;
    m_cameraY = 0.0f;
}

void GameEngine::loadProgress() {
    QSettings s("DinoLab", "DinoRunDXEndless");
    m_totalDna = s.value("dna", 0).toInt();
    m_bestScore = s.value("bestScore", 0).toInt();
    m_bestDistanceMeters = s.value("bestDistance", 0.0f).toFloat();
    m_upgrades.speed = std::clamp(s.value("upg_speed", 0).toInt(), 0, UpgradeLevels::MAX_LEVEL);
    m_upgrades.jump = std::clamp(s.value("upg_jump", 0).toInt(), 0, UpgradeLevels::MAX_LEVEL);
    m_upgrades.accel = std::clamp(s.value("upg_accel", 0).toInt(), 0, UpgradeLevels::MAX_LEVEL);
    m_upgrades.metabolism = std::clamp(s.value("upg_metabolism", 0).toInt(), 0, UpgradeLevels::MAX_LEVEL);
}

void GameEngine::saveProgress() const {
    QSettings s("DinoLab", "DinoRunDXEndless");
    s.setValue("dna", m_totalDna);
    s.setValue("bestScore", m_bestScore);
    s.setValue("bestDistance", m_bestDistanceMeters);
    s.setValue("upg_speed", m_upgrades.speed);
    s.setValue("upg_jump", m_upgrades.jump);
    s.setValue("upg_accel", m_upgrades.accel);
    s.setValue("upg_metabolism", m_upgrades.metabolism);
}

void GameEngine::resetSavedProgress() {
    m_totalDna = 0;
    m_bestScore = 0;
    m_bestDistanceMeters = 0.0f;
    m_upgrades = {};
    saveProgress();
}

bool GameEngine::buyUpgrade(int slotIndex) {
    int* target = nullptr;
    switch (slotIndex) {
    case 0: target = &m_upgrades.speed; break;
    case 1: target = &m_upgrades.jump; break;
    case 2: target = &m_upgrades.accel; break;
    case 3: target = &m_upgrades.metabolism; break;
    default: return false;
    }
    if (*target >= UpgradeLevels::MAX_LEVEL) {
        return false;
    }
    int cost = UpgradeLevels::costForLevel(*target);
    if (m_totalDna < cost) {
        return false;
    }
    m_totalDna -= cost;
    ++(*target);
    return true;
}

void GameEngine::startNewRun(uint32_t seed) {
    if (seed == 0) {
        auto now = static_cast<uint64_t>(
            std::chrono::steady_clock::now().time_since_epoch().count()
        );
        seed = static_cast<uint32_t>(now ^ (m_runCounter++ * 2654435761u));
        if (seed == 0) seed = 1337u;
    }

    m_terrain.reset(seed);
    m_entities.reset(seed ^ 0x9E3779B9u);

    m_player = PlayerState{};
    m_player.x = START_PLAYER_X;
    m_terrain.ensureGeneratedUpTo(m_player.x + 800.0f);
    TerrainQuery q = m_terrain.queryAt(m_player.x);
    m_player.y = q.y;
    m_player.vx = maxCruiseSpeed() * 0.85f;
    m_player.grounded = true;

    m_entities.spawnFromHints(m_terrain.consumeSpawnHints(), m_player.x, m_terrain);

    m_doomX = START_DOOM_X;
    m_cameraX = m_player.x - 150.0f;
    m_cameraY = 0.0f;
    m_shakeAmount = 0.0f;
    m_distanceMeters = 0.0f;
    m_lastMilestoneMeters = 0.0f;
    m_bonusScoreFloat = 0.0f;
    m_score = 0;
    m_runDnaEarned = 0;
    m_deathReason.clear();
    m_events = {};
    m_phase = GamePhase::Playing;
}

void GameEngine::togglePause() {
    if (m_phase == GamePhase::Playing) {
        m_phase = GamePhase::Paused;
    } else if (m_phase == GamePhase::Paused) {
        m_phase = GamePhase::Playing;
    }
}

void GameEngine::returnToTitle() {
    m_phase = GamePhase::Title;
}

float GameEngine::maxCruiseSpeed() const {
    return 188.0f + static_cast<float>(m_upgrades.speed) * 14.0f;
}

float GameEngine::jumpImpulse() const {
    return 295.0f + static_cast<float>(m_upgrades.jump) * 16.0f;
}

float GameEngine::baseAccel() const {
    return 280.0f + static_cast<float>(m_upgrades.accel) * 32.0f;
}

float GameEngine::dangerFactor() const {
    if (m_freeRunMode) {
        return 0.0f;
    }
    float gap = m_player.x - m_doomX;
    return std::clamp(1.0f - (gap - 24.0f) / 165.0f, 0.0f, 1.0f);
}

bool GameEngine::isDoomSurfing() const {
    if (m_freeRunMode || m_phase != GamePhase::Playing) {
        return false;
    }
    float gap = m_player.x - m_doomX;
    return gap > 10.0f && gap < 86.0f;
}

void GameEngine::update(float dt, const InputState& input) {
    if (m_phase != GamePhase::Playing) {
        return;
    }
    dt = std::clamp(dt, 0.0f, 0.05f);

    updatePlayerPhysics(dt, input);
    if (m_phase != GamePhase::Playing) {
        return;
    }

    // Generate terrain well ahead of camera and prune far behind Wall of Doom
    m_terrain.ensureGeneratedUpTo(m_player.x + 860.0f);
    m_entities.spawnFromHints(m_terrain.consumeSpawnHints(), m_player.x, m_terrain);
    m_terrain.pruneBefore(std::min(m_doomX, m_cameraX) - 240.0f);

    m_entities.update(dt, m_terrain, m_player.x, m_cameraY, m_doomX, m_distanceMeters);
    if (m_entities.consumeMeteorImpactSound()) {
        m_events.meteorImpact = true;
        m_shakeAmount = std::max(m_shakeAmount, 3.5f);
    }

    resolveEntityCollisions();
    if (m_phase != GamePhase::Playing) {
        return;
    }

    updateDoomWall(dt);

    // Distance, milestone DNA, and Doom Surf bonus
    float newDist = std::max(m_distanceMeters, (m_player.x - START_PLAYER_X) / PIXELS_PER_METER);
    m_distanceMeters = newDist;
    while (m_distanceMeters - m_lastMilestoneMeters >= 25.0f) {
        m_lastMilestoneMeters += 25.0f;
        int dnaGain = 1 + (m_upgrades.metabolism / 2);
        m_totalDna += dnaGain;
        m_runDnaEarned += dnaGain;
    }

    if (isDoomSurfing()) {
        m_bonusScoreFloat += 35.0f * dt;
    }
    m_score = static_cast<int>(m_distanceMeters * 10.0f + m_bonusScoreFloat);
    if (m_score > m_bestScore) {
        m_bestScore = m_score;
    }
    if (m_distanceMeters > m_bestDistanceMeters) {
        m_bestDistanceMeters = m_distanceMeters;
    }

    // Smooth camera tracking with slight speed lead
    float speedLead = std::clamp((m_player.vx - 160.0f) * 0.18f, -15.0f, 40.0f);
    float targetCamX = m_player.x - 145.0f + speedLead;
    m_cameraX += (targetCamX - m_cameraX) * std::min(1.0f, dt * 10.0f);

    float targetCamY = std::clamp(m_player.y - 188.0f, -560.0f, 620.0f);
    m_cameraY += (targetCamY - m_cameraY) * std::min(1.0f, dt * 8.0f);

    m_shakeAmount = std::max(0.0f, m_shakeAmount - dt * 12.0f);
    if (!m_freeRunMode) {
        float d = dangerFactor();
        if (d > 0.5f) {
            m_shakeAmount = std::max(m_shakeAmount, (d - 0.5f) * 3.0f);
        }
    }
}

void GameEngine::updatePlayerPhysics(float dt, const InputState& input) {
    m_player.stumbleTimer = std::max(0.0f, m_player.stumbleTimer - dt);
    m_player.boostGlowTimer = std::max(0.0f, m_player.boostGlowTimer - dt);

    if (input.jumpPressedThisFrame) {
        m_player.jumpBufferTimer = 0.11f;
    } else {
        m_player.jumpBufferTimer = std::max(0.0f, m_player.jumpBufferTimer - dt);
    }

    if (m_player.grounded) {
        m_player.coyoteTimer = 0.10f;
    } else {
        m_player.coyoteTimer = std::max(0.0f, m_player.coyoteTimer - dt);
    }

    m_player.ducking = input.duck;

    // Dash / Sprint mechanic
    bool wantsDash = input.dash && m_player.stamina > 8.0f && m_player.stumbleTimer <= 0.0f;
    if (wantsDash) {
        if (!m_player.dashing) {
            m_events.dashed = true;
        }
        m_player.dashing = true;
        m_player.stamina = std::max(0.0f, m_player.stamina - 42.0f * dt);
    } else {
        m_player.dashing = false;
        m_player.stamina = std::min(100.0f, m_player.stamina + 16.0f * dt);
    }

    // Horizontal target & acceleration
    TerrainQuery groundNow = m_terrain.queryAt(m_player.x);
    float cruise = maxCruiseSpeed() + std::min(55.0f, m_distanceMeters * 0.03f);
    float targetVx = cruise;

    if (input.right) {
        targetVx = cruise * 1.15f;
    } else if (input.left) {
        targetVx = std::max(82.0f, cruise * 0.52f);
    }
    if (m_player.dashing) {
        targetVx += 72.0f + static_cast<float>(m_upgrades.accel) * 8.0f;
    }
    if (m_player.ducking && m_player.grounded) {
        targetVx *= 0.90f;
    }
    if (m_player.stumbleTimer > 0.0f) {
        targetVx *= 0.62f;
    }

    auto findPlayerCave = [](const TerrainQuery& q, float refY, int preferredId) -> const CaveLayer* {
        if (q.caves.empty()) return nullptr;
        // 1. Stay locked on the current cave branch as long as it exists here (never teleport away!)
        if (preferredId != 0) {
            for (const auto& c : q.caves) {
                if (c.branchId == preferredId) {
                    return &c;
                }
            }
            // 2. Branch ended (fork or merge): pick child/merged branch whose vertical corridor contains refY
            const CaveLayer* best = nullptr;
            float bestScore = 1e9f;
            for (const auto& c : q.caves) {
                if (c.parentBranchId == preferredId || (refY >= c.ceilingY - 18.0f && refY <= c.floorY + 24.0f)) {
                    float dist = std::fabs(c.floorY - refY);
                    if (dist < bestScore) {
                        bestScore = dist;
                        best = &c;
                    }
                }
            }
            return best; // nullptr if we exited onto the surface above deeper branches!
        }

        // Entering from surface: only enter a branch whose opening/corridor is near refY
        for (const auto& c : q.caves) {
            if (c.openTop && refY >= c.ceilingY - 18.0f && refY <= c.floorY + 28.0f) {
                return &c;
            }
        }
        return nullptr;
    };

    const CaveLayer* caveNow = m_player.inCave ? findPlayerCave(groundNow, m_player.y, m_player.caveBranchId) : nullptr;
    float activeSlope = caveNow ? caveNow->floorSlope : groundNow.slope;
    bool activeHasTar = m_player.inCave ? false : groundNow.hasTar;
    bool activeHasLava = caveNow ? caveNow->hasLava : groundNow.hasLava;
    bool activeSolidNow = m_player.inCave ? (caveNow != nullptr) : (!groundNow.isPit && groundNow.surfaceSolid);

    float accelRate = baseAccel() * (m_player.grounded ? 1.0f : 0.65f);
    if (m_player.vx < targetVx) {
        m_player.vx = std::min(targetVx, m_player.vx + accelRate * dt);
    } else if (!m_player.grounded || activeSlope <= 0.02f) {
        // Only damp down toward targetVx if not riding a downhill slope!
        m_player.vx = std::max(targetVx, m_player.vx - accelRate * 0.65f * dt);
    }

    // Slope momentum, tar pit drag, and lava burn when grounded
    if (m_player.grounded && activeSolidNow) {
        if (activeSlope > 0.02f) {
            // Downhill speed surge!
            m_player.vx += activeSlope * 520.0f * dt;
        } else if (activeSlope < -0.02f) {
            // Uphill resistance
            m_player.vx += activeSlope * 185.0f * dt;
        }
        if (activeHasTar) {
            float tarCap = 80.0f + static_cast<float>(m_upgrades.accel) * 8.0f;
            if (m_player.vx > tarCap) {
                m_player.vx = std::max(tarCap, m_player.vx - 520.0f * dt);
            }
            if (std::fmod(m_player.runAnimPhase, 0.5f) < dt * 10.0f) {
                m_entities.spawnParticles(m_player.x, m_player.y, 1, QColor(24, 22, 28), 18.0f, 52.0f, 0.28f, 2.0f, true);
            }
        }
        if (activeHasLava && m_player.stumbleTimer <= 0.0f) {
            applyDamage(1, "INCINERATED IN LAVA POOL");
            if (m_phase != GamePhase::Playing) return;
            m_player.vx = std::max(65.0f, m_player.vx * 0.45f);
            m_player.vy = -215.0f;
            m_player.grounded = false;
            m_player.stumbleTimer = 0.55f;
            m_shakeAmount = std::max(m_shakeAmount, 5.0f);
            m_events.hitHazard = true;
            m_entities.spawnParticles(m_player.x, m_player.y - 2.0f, 14, QColor(255, 115, 25), 35.0f, 115.0f, 0.42f, 2.5f, true);
            m_entities.spawnFloatingText(m_player.x, m_player.y - 18.0f, "LAVA! -1 HP", QColor(255, 130, 40));
        }
    }

    float absoluteMaxVx = maxCruiseSpeed() + 145.0f;
    m_player.vx = std::clamp(m_player.vx, 58.0f, absoluteMaxVx);

    // Jump trigger (with coyote time + jump buffer)
    if (m_player.jumpBufferTimer > 0.0f && m_player.coyoteTimer > 0.0f) {
        m_player.vy = -jumpImpulse();
        m_player.grounded = false;
        m_player.coyoteTimer = 0.0f;
        m_player.jumpBufferTimer = 0.0f;
        m_events.jumped = true;
        m_entities.spawnParticles(m_player.x, m_player.y, 5, QColor(210, 195, 165), 20.0f, 65.0f, 0.28f, 2.0f, true);
    }

    // Variable jump cut + fast fall when ducking in mid-air
    if (!m_player.grounded) {
        if (!input.jumpHeld && m_player.vy < -95.0f) {
            m_player.vy += GRAVITY * 1.45f * dt;
        }
        float g = input.duck ? FAST_FALL_GRAVITY : GRAVITY;
        m_player.vy += g * dt;
    }

    // Integrate position
    float prevY = m_player.y;
    m_player.x += m_player.vx * dt;
    m_player.y += m_player.vy * dt;

    // Cave entry / exit layer transition & multi-branch terrain collision
    TerrainQuery groundNext = m_terrain.queryAt(m_player.x);
    const CaveLayer* activeCave = nullptr;

    if (!m_player.inCave) {
        if (groundNext.hasCave && !groundNext.surfaceSolid && !groundNext.caves.empty()) {
            // Enter cave if running into a downward entrance or dropping well below surface level;
            // jumping high over the opening keeps you on the surface!
            bool downwardMouth = groundNext.caves.front().floorSlope > 0.05f;
            if ((m_player.grounded && downwardMouth) || m_player.y > groundNext.y + 14.0f) {
                activeCave = findPlayerCave(groundNext, m_player.y, 0);
                if (activeCave) {
                    m_player.inCave = true;
                    m_player.caveBranchId = activeCave->branchId;
                }
            }
        }
    } else {
        activeCave = findPlayerCave(groundNext, m_player.y, m_player.caveBranchId);
        if (!activeCave) {
            m_player.inCave = false;
            m_player.caveBranchId = 0;
            if (!groundNext.isPit && groundNext.surfaceSolid && m_player.y > groundNext.y && m_player.y <= groundNext.y + 32.0f) {
                m_player.y = groundNext.y;
                m_player.vy = std::min(0.0f, m_player.vy);
            }
        } else {
            m_player.caveBranchId = activeCave->branchId;
            if (activeCave->openTop && m_player.y <= groundNext.y + 12.0f && !groundNext.surfaceSolid) {
                // Emerged onto Ground Level at a branch exit!
                m_player.inCave = false;
                m_player.caveBranchId = 0;
                m_player.y = std::min(m_player.y, groundNext.y);
                m_player.vy = std::min(0.0f, m_player.vy);
                activeCave = nullptr;
            } else if (!activeCave->openTop) {
                // Prevent jumping upward through the branch ceiling
                float pHeight = m_player.ducking ? 15.0f : 28.0f;
                if (m_player.y - pHeight < activeCave->ceilingY) {
                    m_player.y = activeCave->ceilingY + pHeight;
                    if (m_player.vy < 0.0f) {
                        m_player.vy = 0.0f;
                    }
                }
            }
        }
    }

    bool activeSolidNext = m_player.inCave ? (activeCave != nullptr) : (!groundNext.isPit && groundNext.surfaceSolid);
    float targetGroundY = (m_player.inCave && activeCave) ? activeCave->floorY : groundNext.y;

    if (activeSolidNext) {
        if (m_player.grounded) {
            // Stay glued to gentle/downhill slopes unless we walked off a steep cliff drop
            if (targetGroundY - prevY <= 12.0f) {
                m_player.y = targetGroundY;
                m_player.vy = 0.0f;
            } else {
                m_player.grounded = false;
            }
        } else {
            // Landing check: inside caves there is no abyss below floorY, so never fall through the floor
            bool canLand = m_player.inCave
                ? (m_player.vy >= 0.0f && m_player.y >= targetGroundY)
                : (m_player.vy >= 0.0f && m_player.y >= targetGroundY && prevY <= targetGroundY + 14.0f);
            if (canLand) {
                m_player.y = targetGroundY;
                m_player.vy = 0.0f;
                m_player.grounded = true;
                m_events.landed = true;
                m_entities.spawnParticles(m_player.x, m_player.y, 4, QColor(200, 185, 155), 18.0f, 55.0f, 0.24f, 2.0f, true);
            } else if (m_player.inCave && m_player.y > targetGroundY) {
                m_player.y = targetGroundY;
            } else if (!m_player.inCave && m_player.y > targetGroundY + 18.0f) {
                bool pitBehind = m_terrain.queryAt(m_player.x - 14.0f).isPit || m_terrain.queryAt(m_player.x - 6.0f).isPit;
                if (pitBehind) {
                    // Fell into a pit and struck the far cliff wall below surface level!
                    triggerGameOver("FELL INTO PREHISTORIC ABYSS");
                    return;
                } else {
                    m_player.y = targetGroundY;
                    m_player.vy = std::min(0.0f, m_player.vy);
                    m_player.grounded = true;
                }
            }
        }
    } else {
        m_player.grounded = false;
        if (groundNext.isPit && (m_player.y > m_cameraY + VIRTUAL_HEIGHT - 8.0f || m_player.y > 840.0f)) {
            triggerGameOver("FELL INTO PREHISTORIC ABYSS");
            return;
        }
    }

    // Run animation & dust/dash particles
    m_player.runAnimPhase += dt * (m_player.vx * 0.065f);
    if (m_player.dashing && std::fmod(m_player.runAnimPhase, 0.6f) < dt * 12.0f) {
        m_entities.spawnParticles(m_player.x - 8.0f, m_player.y - 6.0f, 1, QColor(255, 220, 110), 15.0f, 45.0f, 0.22f, 2.0f, false);
    }
}

void GameEngine::updateDoomWall(float dt) {
    if (m_freeRunMode) {
        m_doomX = -9999.0f;
        return;
    }

    // Base Wall of Doom speed ramps steadily with distance
    float baseDoomSpeed = 148.0f + std::min(96.0f, m_distanceMeters * 0.058f);
    float gap = m_player.x - m_doomX;

    // Gentle rubber-banding if far ahead so the threat stays exciting
    if (gap > 340.0f) {
        baseDoomSpeed += (gap - 340.0f) * 0.35f;
    }

    m_doomX += baseDoomSpeed * dt;

    if (m_player.x - 9.0f <= m_doomX) {
        triggerGameOver("CONSUMED BY THE WALL OF DOOM");
    }
}

void GameEngine::resolveEntityCollisions() {
    QRectF pBox = m_player.hitbox();

    for (auto& e : m_entities.entities()) {
        if (!e.alive || e.hitHandled) {
            continue;
        }
        if (e.kind == EntityKind::Meteor && (e.warningTimer > 0.0f || m_player.inCave)) {
            continue;
        }

        QRectF eBox = e.hitbox();
        if (!pBox.intersects(eBox)) {
            continue;
        }

        switch (e.kind) {
        case EntityKind::Egg:
        case EntityKind::Critter: {
            e.alive = false;
            e.hitHandled = true;
            int dnaGain = (e.kind == EntityKind::Egg ? 5 : 3) + m_upgrades.metabolism * 2;
            m_totalDna += dnaGain;
            m_runDnaEarned += dnaGain;
            m_bonusScoreFloat += (e.kind == EntityKind::Egg) ? 50.0f : 35.0f;

            // Speed burst + stamina + HP heal!
            float boost = 34.0f + static_cast<float>(m_upgrades.metabolism) * 7.0f;
            m_player.vx = std::min(maxCruiseSpeed() + 140.0f, m_player.vx + boost);
            m_player.stamina = std::min(100.0f, m_player.stamina + 30.0f);
            if (m_player.hp < m_player.maxHp) {
                ++m_player.hp;
            }
            m_player.boostGlowTimer = 0.55f;
            m_events.ate = true;

            QColor col = (e.kind == EntityKind::Egg) ? QColor(140, 255, 190) : QColor(255, 235, 110);
            m_entities.spawnParticles(e.x, e.y - 6.0f, 8, col, 30.0f, 85.0f, 0.38f, 2.0f, true);
            m_entities.spawnFloatingText(e.x, e.y - 16.0f, QString("+%1 DNA").arg(dnaGain), col);
            break;
        }

        case EntityKind::Boulder: {
            e.hitHandled = true;
            if (m_player.dashing || m_player.vx > maxCruiseSpeed() + 55.0f) {
                // Smash right through the boulder at high speed!
                e.alive = false;
                m_bonusScoreFloat += 40.0f;
                m_shakeAmount = std::max(m_shakeAmount, 3.0f);
                m_entities.spawnParticles(e.x, e.y - 6.0f, 12, QColor(145, 130, 120), 45.0f, 120.0f, 0.45f, 3.0f, true);
                m_entities.spawnFloatingText(e.x, e.y - 16.0f, "SMASH!", QColor(255, 210, 90));
                m_events.bounced = true;
            } else {
                m_player.vx = std::max(70.0f, m_player.vx * 0.48f);
                m_player.stumbleTimer = 0.45f;
                m_shakeAmount = std::max(m_shakeAmount, 4.0f);
                m_entities.spawnParticles(e.x, e.y - 6.0f, 8, QColor(145, 130, 120), 30.0f, 90.0f, 0.35f, 2.0f, true);
                m_events.hitHazard = true;
            }
            break;
        }

        case EntityKind::Triceratops: {
            e.hitHandled = true;
            // Landing on its back bounces the player upward cleanly!
            bool stomping = (m_player.vy > 0.0f) && (m_player.y - m_player.vy * 0.03f <= e.y - e.height * 0.48f);
            if (stomping) {
                m_player.vy = -jumpImpulse() * 0.88f;
                m_player.grounded = false;
                m_player.vx = std::min(maxCruiseSpeed() + 110.0f, m_player.vx + 28.0f);
                m_bonusScoreFloat += 60.0f;
                m_entities.spawnParticles(e.x, e.y - e.height, 8, QColor(255, 230, 120), 30.0f, 85.0f, 0.35f, 2.0f, true);
                m_entities.spawnFloatingText(e.x, e.y - e.height - 8.0f, "BOUNCE!", QColor(255, 230, 120));
                m_events.bounced = true;
            } else {
                applyDamage(1, "TRAMPLED BY TRICERATOPS");
                m_player.vx = std::max(60.0f, m_player.vx * 0.40f);
                m_player.vy = -140.0f;
                m_player.grounded = false;
                m_player.stumbleTimer = 0.55f;
                m_shakeAmount = std::max(m_shakeAmount, 5.5f);
                m_events.hitHazard = true;
            }
            break;
        }

        case EntityKind::PredatorDino: {
            e.hitHandled = true;
            applyDamage(1, "MAULED BY PREDATOR DINO");
            m_player.vx = std::max(58.0f, m_player.vx * 0.38f);
            m_player.vy = -160.0f;
            m_player.grounded = false;
            m_player.stumbleTimer = 0.65f;
            m_shakeAmount = std::max(m_shakeAmount, 6.0f);
            m_entities.spawnParticles(e.x, e.y - 16.0f, 12, QColor(235, 70, 55), 35.0f, 110.0f, 0.42f, 2.5f, true);
            m_events.hitHazard = true;
            break;
        }

        case EntityKind::Pterosaur: {
            e.hitHandled = true;
            applyDamage(1, "STRUCK BY PTEROSAUR");
            m_player.vx = std::max(72.0f, m_player.vx * 0.55f);
            m_player.stumbleTimer = 0.45f;
            m_shakeAmount = std::max(m_shakeAmount, 4.0f);
            m_entities.spawnParticles(e.x, e.y, 7, QColor(190, 150, 120), 25.0f, 80.0f, 0.35f, 2.0f, true);
            m_events.hitHazard = true;
            break;
        }

        case EntityKind::Spike:
        case EntityKind::Stalactite: {
            e.hitHandled = true;
            applyDamage(1, "IMPALED BY CAVE SPIKES");
            m_player.vx = std::max(64.0f, m_player.vx * 0.45f);
            m_player.vy = (e.kind == EntityKind::Spike) ? -155.0f : 35.0f;
            m_player.grounded = false;
            m_player.stumbleTimer = 0.50f;
            m_shakeAmount = std::max(m_shakeAmount, 4.5f);
            m_entities.spawnParticles(e.x, e.y - 6.0f, 9, QColor(185, 165, 155), 30.0f, 95.0f, 0.35f, 2.0f, true);
            m_events.hitHazard = true;
            break;
        }

        case EntityKind::Meteor: {
            e.alive = false;
            e.hitHandled = true;
            applyDamage(1, "CRUSHED BY METEOR");
            m_player.vx = std::max(65.0f, m_player.vx * 0.42f);
            m_player.vy = -120.0f;
            m_player.grounded = false;
            m_player.stumbleTimer = 0.65f;
            m_shakeAmount = std::max(m_shakeAmount, 6.5f);
            m_entities.spawnParticles(e.x, e.y, 16, QColor(255, 110, 30), 45.0f, 140.0f, 0.48f, 3.0f, true);
            m_events.meteorImpact = true;
            m_events.hitHazard = true;
            break;
        }
        }
    }
}

void GameEngine::applyDamage(int amount, const QString& fatalReason) {
    if (m_phase != GamePhase::Playing || m_player.stumbleTimer > 0.0f) {
        return;
    }
    m_player.hp = std::max(0, m_player.hp - amount);
    m_entities.spawnFloatingText(m_player.x, m_player.y - 26.0f, QString("-%1 HP").arg(amount), QColor(255, 78, 72));
    if (m_player.hp <= 0) {
        triggerGameOver(fatalReason);
    }
}

void GameEngine::triggerGameOver(const QString& reason) {
    m_phase = GamePhase::GameOver;
    m_deathReason = reason;
    m_events.died = true;
    m_shakeAmount = 8.0f;
    saveProgress();
}

} // namespace dino
