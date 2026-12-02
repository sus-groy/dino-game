#pragma once

#include "EntitySystem.h"
#include "TerrainSystem.h"

#include <QRectF>
#include <QString>
#include <cstdint>

namespace dino {

enum class GamePhase {
    Title,
    Playing,
    Paused,
    GameOver
};

enum class AudioCue {
    Jump,
    Land,
    Eat,
    BoulderHit,
    DinoBounce,
    MeteorImpact,
    Dash,
    UpgradeBuy,
    GameOver
};

struct InputState {
    bool left = false;
    bool right = false;
    bool jumpHeld = false;
    bool jumpPressedThisFrame = false;
    bool duck = false;
    bool dash = false;
};

struct PlayerState {
    float x = 90.0f;
    float y = 200.0f;
    float vx = 165.0f;
    float vy = 0.0f;
    bool grounded = true;
    bool ducking = false;
    bool dashing = false;
    bool inCave = false;
    int caveBranchId = 0;
    int hp = 3;
    int maxHp = 3;
    float stamina = 100.0f;
    float coyoteTimer = 0.0f;
    float jumpBufferTimer = 0.0f;
    float stumbleTimer = 0.0f;
    float runAnimPhase = 0.0f;
    float boostGlowTimer = 0.0f;

    QRectF hitbox() const {
        float w = ducking ? 26.0f : 20.0f;
        float h = ducking ? 15.0f : 28.0f;
        return QRectF(x - w * 0.5f, y - h, w, h);
    }
};

struct UpgradeLevels {
    int speed = 0;      // 0..5: max cruise & sprint speed
    int jump = 0;       // 0..5: jump impulse & air hang
    int accel = 0;      // 0..5: acceleration & dash power
    int metabolism = 0; // 0..5: extra DNA & pickup speed burst

    static constexpr int MAX_LEVEL = 5;

    static int costForLevel(int currentLevel) {
        return 15 + currentLevel * 15;
    }
};

struct EngineEvents {
    bool jumped = false;
    bool landed = false;
    bool ate = false;
    bool hitHazard = false;
    bool bounced = false;
    bool meteorImpact = false;
    bool dashed = false;
    bool died = false;
};

class GameEngine {
public:
    GameEngine();

    void startNewRun(uint32_t seed = 0);
    void togglePause();
    void returnToTitle();
    void update(float dt, const InputState& input);

    bool buyUpgrade(int slotIndex); // 0=speed, 1=jump, 2=accel, 3=metabolism
    void loadProgress();
    void saveProgress() const;
    void resetSavedProgress();

    // State accessors
    GamePhase phase() const { return m_phase; }
    const PlayerState& player() const { return m_player; }
    const TerrainSystem& terrain() const { return m_terrain; }
    const EntitySystem& entities() const { return m_entities; }
    const UpgradeLevels& upgrades() const { return m_upgrades; }

    float cameraX() const { return m_cameraX; }
    float cameraY() const { return m_cameraY; }
    float shakeAmount() const { return m_shakeAmount; }
    float doomX() const { return m_doomX; }
    float dangerFactor() const; // 0..1 proximity to Wall of Doom
    bool isDoomSurfing() const;

    float distanceMeters() const { return m_distanceMeters; }
    int score() const { return m_score; }
    int bestScore() const { return m_bestScore; }
    float bestDistanceMeters() const { return m_bestDistanceMeters; }
    int totalDna() const { return m_totalDna; }
    int runDnaEarned() const { return m_runDnaEarned; }
    const QString& deathReason() const { return m_deathReason; }
    bool freeRunMode() const { return m_freeRunMode; }
    void setFreeRunMode(bool enabled) { m_freeRunMode = enabled; }

    EngineEvents consumeEvents() {
        EngineEvents out = m_events;
        m_events = {};
        return out;
    }

    // Helpers for tests
    void addDnaForTest(int amount) { m_totalDna += amount; }
    void healForTest() { m_player.hp = m_player.maxHp; }

private:
    void updatePlayerPhysics(float dt, const InputState& input);
    void updateDoomWall(float dt);
    void resolveEntityCollisions();
    void applyDamage(int amount, const QString& fatalReason);
    void triggerGameOver(const QString& reason);

    float maxCruiseSpeed() const;
    float jumpImpulse() const;
    float baseAccel() const;

    GamePhase m_phase = GamePhase::Title;
    PlayerState m_player;
    TerrainSystem m_terrain;
    EntitySystem m_entities;
    UpgradeLevels m_upgrades;

    float m_cameraX = 0.0f;
    float m_cameraY = 0.0f;
    float m_shakeAmount = 0.0f;
    float m_doomX = -150.0f;
    float m_distanceMeters = 0.0f;
    float m_lastMilestoneMeters = 0.0f;
    float m_bonusScoreFloat = 0.0f;
    int m_score = 0;
    int m_bestScore = 0;
    float m_bestDistanceMeters = 0.0f;
    int m_totalDna = 0;
    int m_runDnaEarned = 0;
    uint32_t m_runCounter = 1;
    bool m_freeRunMode = false;
    QString m_deathReason;
    EngineEvents m_events;
};

} // namespace dino
