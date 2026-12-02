#pragma once

#include <QColor>
#include <cstdint>
#include <deque>
#include <random>
#include <vector>

namespace dino {

constexpr int VIRTUAL_WIDTH = 480;
constexpr int VIRTUAL_HEIGHT = 270;
constexpr float TERRAIN_STEP = 8.0f;
constexpr float PIXELS_PER_METER = 16.0f;

enum class BiomeKind {
    Jungle = 0,
    Canyon = 1,
    Volcanic = 2
};

struct BiomePalette {
    QColor skyTop;
    QColor skyBottom;
    QColor farMountain;
    QColor midMountain;
    QColor groundTop;
    QColor groundFill;
    QColor groundDeep;
    QColor decorPrimary;
    QColor decorSecondary;
    BiomeKind primaryKind = BiomeKind::Jungle;
    float meteorIntensity = 0.25f;
};

struct CaveLayer {
    float ceilingY = 0.0f;
    float floorY = 0.0f;
    float floorSlope = 0.0f;
    bool hasLava = false;
    bool openTop = false; // true at entrance/exit openings open to the sky
    int branchId = 0;
    int parentBranchId = 0; // connects seamlessly across branch forks
};

struct TerrainSample {
    float y = 205.0f;
    bool hasTar = false;
    bool hasLava = false;
    bool isPit = false;
    bool surfaceSolid = true; // false in cave entrance/exit openings
    uint8_t decorType = 0;    // 0 = none, 1 = tall flora/rock, 2 = small tuft/pebble

    std::vector<CaveLayer> caves; // ordered top-to-bottom (0 = highest, back = deepest)
};

struct TerrainQuery {
    float y = 205.0f;
    float slope = 0.0f; // dy/dx in screen coords (+ means downhill, - means uphill)
    bool hasTar = false;
    bool hasLava = false;
    bool isPit = false;

    bool hasCave = false;
    bool surfaceSolid = true;
    std::vector<CaveLayer> caves;
};

enum class SegmentEventKind {
    None,
    SpawnBoulder,
    SpawnTriceratops,
    SpawnPterosaur,
    SpawnPredatorDino,
    SpawnEgg,
    SpawnCritter,
    SpawnSpike,
    SpawnStalactite
};

struct TerrainSpawnHint {
    float worldX = 0.0f;
    float groundY = 205.0f;
    SegmentEventKind kind = SegmentEventKind::None;
    bool inCave = false;
    int caveBranchId = 0;
};

class TerrainSystem {
public:
    TerrainSystem();

    void reset(uint32_t seed = 0xD1A0BEEF);
    void ensureGeneratedUpTo(float maxWorldX);
    void pruneBefore(float minWorldX);

    TerrainQuery queryAt(float worldX) const;
    const std::deque<TerrainSample>& samples() const { return m_samples; }
    int startIndex() const { return m_startIndex; }
    float startWorldX() const { return static_cast<float>(m_startIndex) * TERRAIN_STEP; }
    float endWorldX() const { return static_cast<float>(m_startIndex + static_cast<int>(m_samples.size()) - 1) * TERRAIN_STEP; }

    std::vector<TerrainSpawnHint> consumeSpawnHints();

    static BiomePalette paletteAtDistance(float meters);
    static const char* biomeNameAtDistance(float meters);

private:
    enum class ChunkPattern {
        FlatLands,
        GentleRoll,
        DownhillRush,
        UphillClimb,
        MountainClimb,
        CliffDrop,
        PlateauRidge,
        TarFlat,
        LavaPool,
        AbyssPit,
        CraterDip,
        CaveSystem
    };

    void generateNextChunk();
    void generateCaveChunk();
    void appendSample(float y, bool hasTar, bool hasLava, bool isPit, uint8_t decor);
    float randFloat(float lo, float hi);
    int randInt(int lo, int hi);

    std::mt19937 m_rng;
    std::deque<TerrainSample> m_samples;
    int m_startIndex = 0;
    float m_cursorY = 206.0f;
    int m_chunksGenerated = 0;
    std::vector<TerrainSpawnHint> m_pendingSpawns;
};

} // namespace dino
